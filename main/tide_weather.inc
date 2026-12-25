// Included after the map brushes in tide_art.c. Recolour terrain first,
// before roads and flags. Light the finished scene before the camera zoom.
static int weather_phase(const TideWorld *w,unsigned part){
    return (int)(w->year%SEASON_YEARS)*32+(int)part*32/YEAR_MS;
}

static int weather_weight(const TideWorld *w,unsigned part,int season){
    int now=wild_season(w);
    // Let snow thaw over the first three years each spring. A new world
    // opens in full bloom, with no preceding winter.
    if(w->year<SEASON_YEARS)return season==SPRING?32:0;
    int t=imin(32,weather_phase(w,part)/3);
    return now==season?t:now==(season+1)%4?32-t:0;
}

static void weather_ground(const TideWorld *w,int mode,unsigned part){
    if(mode==REALM)return;
    int snow=weather_weight(w,part,WINTER),gold=weather_weight(w,part,AUTUMN);
    int bloom=weather_weight(w,part,SPRING);
    for(int i=0;i<N;i++){
        int t=tile(w,i);
        if(t!=PLAIN && t!=FOREST && t!=FARM && t!=MOUNTAIN && t!=DRY)continue;
        int x=px(i),y=py(i),a=noise(i);
        if(snow || gold){
            // Preserve water, river highlights and stone. The tree palette
            // keeps its shaded underside across copper leaves and snow.
            static const Ink rust[]={C(f49830),C(d9582c),C(ffbc44),C(ee7140)};
            Ink leaf=rust[a%4];
            int cover=imin(32,snow*(24+w->height[i]/16)/32);
            for(int row=-2;row<=2;row++){
                Ink *dst=frame+(y+row)*SW+x-2;
                for(int col=0;col<5;col++){
                    Ink c=dst[col];
                    int g=(c>>6)&31;
                    if(g<=(c>>11) || g<=(c&31))continue;
                    bool tree=c==C(185e4c) || c==C(277952) || c==C(248052) ||
                              c==C(419752) || c==C(568e51);
                    if(gold){
                        Ink warm=tree?leaf:C(ffba54);
                        if(tree && g<16)warm=C(903f28);
                        c=mix(c,warm,tree?gold*7/8:gold*9/16);
                    }
                    if(snow){
                        Ink frost=tree?C(b8deee):C(f4fafc);
                        int coat=tree?cover/2:cover*7/8;
                        if(tree && g<16){frost=C(26586a);coat=cover*3/4;}
                        c=mix(c,frost,coat);
                    }
                    dst[col]=c;
                }
            }
            if(t==FOREST && snow>(a%13)+10){
                int u=x+(a%3)-1,v=y+1+(a%2);
                p(u,v-4,WHITE);h(u-1,v-3,2,C(dcf7ff));
                if(snow>24)h(u-2,v-2,2,WHITE);
            }
        }
        if(t==PLAIN && w->height[i]>99 && a%7==1 && bloom>(a>>8)%32){
            p(x,y,C(2f9456));p(x+1,y,C(65b34b));
            h(x-1,y-1,2,(a&1)?C(ff7290):C(ffdf57));p(x,y-2,WHITE);
        }else if(t==FOREST && a%11==0 && bloom>(a>>8)%32){
            h(x-1,y-2,3,C(ff84a6));h(x-2,y-1,4,C(ffadbb));p(x,y-2,WHITE);
        }
    }
    // Short stubble where the herd has eaten. Regrowth is model time.
    for(int j=0;j<GRAZED_CAP && !snow;j++){
        int i=w->wild.grazed[j]-1;
        if(i<0)continue;
        int x=px(i),y=py(i);
        h(x-1,y,3,C(b49e54));p(x,y-1,C(ffe69a));p(x+1,y,C(919340));
    }
}

static void weather_ranch(int x,int y,int id){
    Ink post=C(733e2a),rail=C(ffce80);
    oval(x,y,7,3,C(85ad4e));
    for(int s=-1;s<=1;s+=2){
        int v=y+s*3;
        h(x-7,v,15,post);h(x-7,v-1,15,rail);
        for(int u=-7;u<=7;u+=7){
            box(x+u,v-2,2,4,post);
            box(x+u,v-2,1,3,C(d4934e));p(x+u,v-2,MILK);
        }
    }
    h(x-2,y+2,6,C(85ad4e));h(x-2,y+3,6,C(85ad4e));
    box(x-7,y-9,1,7,post);
    box(x-6,y-9,5,3,banner[id]);h(x-6,y-9,4,MILK);
    // A trussed bale by the open gate.
    box(x+2,y-2,4,3,C(c77921));h(x+2,y-2,4,SUN);box(x+3,y-2,1,3,DEEP);
}

static void weather_animal(const Animal *a,unsigned part,int phase){
    int x=px(a->from)+(px(a->pos)-px(a->from))*(int)part/YEAR_MS;
    int y=py(a->from)+(py(a->pos)-py(a->from))*(int)part/YEAR_MS+2;
    int dir=(a->flags&FACING_LEFT)?-1:1;
    bool wolf=a->kind==WOLF,cow=a->kind==COW;
    bool running=a->flags&(FLEEING|CHASING);
    bool nibble=!wolf && (a->flags&(GRAZING|FED)) && part>380;
    int stride=a->from==a->pos?0:(phase/(running?1:2))&1;
    Ink ink=C(352c34),warm=C(ac562b),wool=C(fffde7);
    Ink coat=wolf?C(657089):cow?warm:wool;
    oval(x,y,4,1,C(526343));
    if(a->age<3){
        h(x-2,y-1,5,ink);h(x-2,y-2,5,coat);h(x-1,y-3,3,coat);
        p(x+2*dir,y-3,ink);p(x+3*dir,y-2,ink);
        p(x-dir,y-stride,ink);p(x+dir,y,ink);
        return;
    }
    // Feet, stepped back, belly, tail and head silhouettes face the walk.
    int left=x-2-stride,right=x+2+stride;
    box(left,y-2,1,3,ink);box(right,y-2,1,3-stride,ink);
    if(running)y-=stride;
    box(x-3,y-4,7,3,ink);
    h(x-2,y-5,5,ink);box(x-2,y-4,5,2,coat);
    int muzzle=x+dir*4,head=y-(nibble?2:4);
    if(wolf){
        h(x-3,y-3,6,coat);h(x-2,y-4,4,C(b4bcca));
        p(x-dir*4,y-4,ink);p(x-dir*5,y-5,ink);p(x-dir*4,y-5,C(8c98aa));
        p(x+dir*2,head-2,ink);p(muzzle,head-2,ink);
        box(muzzle-1,head-1,3,3,ink);h(muzzle-1,head,3,coat);
        h(muzzle-1,head+1,3,MILK);p(muzzle,head,GOLD);p(muzzle+dir*2,head+1,ink);
    }else if(cow){
        p(x-dir*4,y-3,ink);p(x-dir*4,y-2+stride,ink);
        h(x-2,y-4,5,wool);p(x-1,y-4,warm);p(x-1,y-3,wool);
        h(muzzle-2,head-1,5,ink);p(muzzle+2,head-2,MILK);p(muzzle-2,head-2,MILK);
        box(muzzle-1,head-1,3,3,warm);p(muzzle,head-1,wool);p(muzzle+dir,head,ink);
        h(muzzle-1,head+1,3,C(ffb993));p(muzzle+dir*2,head+1,ink);
    }else{
        h(x-2,y-5,5,wool);p(x,y-6,wool);p(x-dir*3,y-3,wool);
        h(x-2,y-2,5,C(edd99f));p(x-dir*3,y-4,wool);
        box(muzzle-2,head-1,4,3,ink);
        h(muzzle-2,head-2,3,wool);p(muzzle,head,WHITE);
    }
    if(nibble){
        p(muzzle+dir*2,y,C(509d32));p(muzzle+dir*3,y-1,C(69b32d));p(muzzle+dir*3,y,SUN);
    }
}

static void weather_herds(const TideWorld *w,int mode,unsigned part){
    if(mode==GEO)for(int id=1;id<=K;id++){
        int i=w->wild.ranch[id-1]-1;
        if(i>=0)weather_ranch(px(i),py(i),id);
    }
    int beat=(int)(w->year%4)*10+(int)part/80;
    for(int k=0;k<ANIMAL_CAP;k++){
        const Animal *a=&w->wild.animal[k];
        if(!a->kind)continue;
        weather_animal(a,part,beat+k*3);
    }
}

// One RGB565 channel table per frame keeps the map pass cheap.
// Cool the shadows more than the highlights. The political view stays true
// to the six banner colours and does not run this pass.
static void weather_light(int dark,int rose,int sunrise,int margin){
    if(!dark && !rose)return;
    Ink red[32],green[64],blue[32];
    for(int i=0;i<32;i++){
        int r=i-((i*18-32)*dark+512)/1024;
        int b=i+((148-i*6)*dark+512)/1024;
        red[i]=(Ink)(imin(31,r+((2*i+18)*rose+64)/128)<<11);
        blue[i]=(Ink)imin(31,b-(i*rose+64)/128);
    }
    for(int i=0;i<64;i++){
        int g=i-((i*16-96)*dark+512)/1024;
        green[i]=(Ink)(imin(63,g+(i*rose+128)/256)<<5);
    }
    for(int row=-margin;row<H*SCALE+margin;row++){
        Ink *dst=frame+(TOP+row)*SW;
        int count=rose*12*imax(0,H*SCALE-row)/(H*SCALE);
        for(int x=0;x<SW;x++){
            Ink c=dst[x];
            dst[x]=red[c>>11]|green[(c>>5)&63]|blue[c&31];
        }
        for(int j=0;j<count;j++){
            int x=sunrise?SW-j-1:j;
            dst[x]=mix(dst[x],C(ffbe63),(count-j)/13);
        }
    }
}

static void weather_glow(int x,int y,int r,int amount){
    for(int v=-r;v<=r;v++)for(int u=-r;u<=r;u++){
        int d=r*r-u*u-v*v;
        if(d<0 || (unsigned)(x+u)>=SW || (unsigned)(y+v)>=SH)continue;
        Ink *c=frame+(y+v)*SW+x+u;
        *c=mix(*c,C(ff9338),amount*d/(r*r));
    }
}

static void weather_lamps(const TideWorld *w,int mode,int dark,int beat){
    if(mode==GEO && dark>6)for(int id=1;id<=K;id++){
        int i=w->era.court[id].port;
        if(i>=N)continue;
        int x=px(i),y=py(i)-5;
        weather_glow(x,y,5,dark/3);
        h(x-1,y,3,SUN);p(x,y,WHITE);
    }
    for(int i=0;i<N;i++){
        int t=tile(w,i),x=px(i),y=py(i);
        if(t==FIRE || t==VOLCANO || t==LAVA){
            weather_glow(x,y-1,t==VOLCANO?7:4,dark/2);
            p(x,y-1,SUN);continue;
        }
        if(mode!=GEO || (t!=CITY && t!=VILLAGE) || !owner(w,i))continue;
        int id=owner(w,i);
        if(w->jobs[id-1].work && w->jobs[id-1].site==i)continue;
        bool cap=w->nation[id].capital==i;
        int a=noise(i);
        if(dark<4+a%8)continue;
        Ink lamp=tri(beat/2+a,9)>3?C(fff2a4):C(ffce59);
        int stage=w->era.court[id].stage;
        weather_glow(x,y,cap?11:8,dark/2);
        if(stage==ERA_HUTS){
            if(t==CITY){box(x-5,y-3,2,2,SUN);x+=2;}
            p(x+2,y-1,WHITE);box(x-1,y,2,2,lamp);
            h(x-2,y+2,4,C(ffb547));
            continue;
        }
        if(stage==ERA_INDUSTRY && (cap || t==CITY)){
            int span=cap?8:6;
            for(int u=span;u>2-span;u-=5)if(u>4 || u<=0){
                box(x+u-3,y-3,2,3,lamp);h(x+u-3,y-3,2,WHITE);
            }
            p(x+1,y+1,GOLD);h(x-1,y+2,3,SUN);
            continue;
        }
        box(x,y,2,2,lamp);p(x-2,y-1,GOLD);p(x+2,y-1,WHITE);
        h(x-1,y+2,4,C(ffb547));
        if(t==CITY || cap){
            int r=cap?6:4;
            for(int s=-1;s<=1;s+=2){
                box(x+r*s,y-4,1,2,C(ffe187));p(x+r*s,y-4,WHITE);
            }
        }
    }
}

static void weather_particles(const TideWorld *w,unsigned part,int dark,int beat){
    int gold=weather_weight(w,part,AUTUMN),snow=weather_weight(w,part,WINTER);
    if(gold)for(int i=0;i<N;i++){
        if(tile(w,i)!=FOREST)continue;
        int a=noise(i);
        if(a%512>=gold)continue;
        int phase=(beat+a)%20;
        int x=px(i)+phase/3+tri(phase,5)-2,y=py(i)+phase/2-4;
        p(x,y,(a&1)?C(ffad27):C(f16630));p(x+1,y-(phase%4<2),C(ffe282));
    }
    for(int j=0;j<snow*3;j++){
        int a=noise(17+j*73);
        int x=(a+beat/3+tri(a+beat/2,7))%SW;
        int y=TOP+(a/3+beat*(1+(a%3)))%(H*SCALE);
        if(j%13==0)star(x,y,1,C(e3f6ff));
        else p(x,y,(j&1)?WHITE:C(c9e9ff));
    }
    // A broken moon path across open water, with a few larger glints.
    if(dark>8)for(int j=0;j<78;j++){
        int a=noise(157+j*69),y=TOP+a%(H*SCALE);
        int x=SW/3+(a%55)-28+tri(a+beat/3,6);
        int i=at(x/SCALE,(y-TOP)/SCALE);
        if(tile(w,i)!=SEA || w->height[i]>78)continue;
        int shine=tri(a+beat/2,12);
        Ink col=mix(frame[y*SW+x],C(bbefff),dark*shine/24);
        h(x,y,1+(a%5),col);
        if(shine>=11 && j%6==0)star(x,y,1,C(d7f8ff));
    }
}

static void weather_draw(const TideWorld *w,int mode,unsigned part,int margin){
    if(mode==REALM)return;
    int light=wild_light(w,part);
    int dark=light==WILD_NIGHT?32:0,rose=0;
    if(light==WILD_DUSK || light==WILD_DAWN){
        int progress=((int)(w->year%LIGHT_YEARS)-(light==WILD_DAWN?20:10))*8+(int)part/100;
        dark=light==WILD_DAWN?32-progress:progress;
        rose=16-ab(16-progress);
    }
    int beat=(int)(w->year%3360)*10+(int)part/80;
    weather_herds(w,mode,part);
    weather_light(dark,rose,light==WILD_DAWN,margin);
    if(dark>0)weather_lamps(w,mode,dark,beat);
    weather_particles(w,part,dark,beat);
}
