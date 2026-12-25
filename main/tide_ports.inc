// Settlements, landmarks and shipping. Included once by tide_art.c.
static void royal_flag(int x,int y,int id){
    Ink c=banner[id];
    int wave=tri(tick/2+id,2)/2;
    box(x,y-9,1,10,DEEP);p(x,y-10,SUN);
    box(x+1,y-9,7,6,DEEP);box(x+1,y-8,6,4,c);
    box(x+1,y-8,2,4,mix(c,WHITE,12));
    box(x+7,y-9+wave,2,5,DEEP);box(x+6,y-8+wave,2,3,c);
    p(x+4,y-7,WHITE);
}

static void thatch(int x,int y,int id){
    Ink edge=C(55382b);
    oval(x+1,y+1,5,2,C(68613e));
    box(x-4,y-3,9,6,edge);
    box(x-3,y-2,7,4,C(c47840));box(x-3,y-2,5,4,C(f7ca76));
    box(x-1,y-1,2,4,edge);p(x+2,y-1,SUN);
    h(x-5,y-2,11,edge);
    for(int j=0;j<4;j++){
        h(x-5+j,y-3-j,11-2*j,edge);
        h(x-4+j,y-3-j,9-2*j,C(b46d30));
        h(x-4+j,y-3-j,6-j,C(f3b44d));
    }
    h(x-1,y-7,3,edge);p(x,y-8,edge);
    for(int i=-3;i<=3;i+=2){
        p(x+i,y-2,C(ea9b36));p(x+i+1,y-4,SUN);
    }
    h(x-2,y-5,3,C(fff3a0));h(x-3,y-1,2,banner[id]);
}

static void mill(int x,int y,int id,bool capital){
    const Ink edge=C(253848),steel=C(759398),brick=C(be553f);
    int span=capital?8:6;
    oval(x+1,y+2,span,2,C(505c49));
    for(int k=0;k<(capital?2:1);k++){
        int u=x-span+1+4*k,v=y-11-k*3;
        box(u-1,v,4,y-v,edge);box(u,v+1,2,y-v-1,brick);
        h(u-1,v,4,edge);h(u,v+1,2,SUN);h(u,v+4,2,MILK);
        for(int j=0;j<2;j++){
            int f=(tick/2+id+5*j+3*k)%10;
            int a=u-f/2,b=v-2-f/2,size=1+f/5;
            oval(a,b,size,size-1,f<5?C(758288):C(afc1b9));
            h(a-1,b-size+1,2,f<5?C(afc1b9):C(dce2c9));
        }
    }
    box(x-span,y-5,span*2+1,8,edge);
    box(x-span+1,y-4,span*2-1,6,C(b65e41));
    h(x-span+1,y+1,span*2-1,steel);
    int base=x+span;
    for(int u=base;u>x-span+2;u-=5){
        for(int j=0;j<5;j++){
            box(u-j,y-9+j,1,5-j,edge);p(u-j,y-8+j,C(aed6d0));
        }
        box(u-3,y-3,3,4,edge);
        box(u-3,y-3,2,3,(tick/7+u+id)%9?SUN:C(ff944a));
        h(u-3,y-3,2,WHITE);
    }
    box(x-2,y-2,5,5,edge);box(x-1,y-1,3,4,steel);p(x+1,y+1,GOLD);
    h(x-span+1,y,3,banner[id]);
    if(capital)royal_flag(x+2,y-8,id);
}

static void era_fort(const TideWorld *w,int x,int y,int id,int size,bool capital){
    const Court *c=&w->era.court[id];
    if(c->stage==ERA_HUTS){
        if(size)thatch(x-4,y-3,id);
        thatch(x+(size?2:0),y,id);
        if(capital)royal_flag(x,y-7,id);
    }else if(c->stage==ERA_INDUSTRY && (capital || size)){
        mill(x,y,id,capital);
    }else fort(x,y,id,capital?2:size,capital);
}

static void old_stones(int x,int y,int index){
    const Ink edge=C(63544d);
    h(x-4,y+1,9,C(7a6a47));h(x-3,y,7,C(b99e74));
    for(int k=-1;k<=1;k+=2){
        int u=x+k*3,v=y-3+k;
        box(u-1,v,3,y-v+1,edge);box(u-1,v,2,y-v,C(eac394));
        h(u-1,v-1,3,edge);h(u-1,v,2,MILK);p(u,v+1,C(9a835a));
    }
    h(x-2,y-5,4,edge);h(x-2,y-5,3,C(c6ac7d));
    h(x-2,y,3,C(5d9048));p(x+2,y-3,C(5d9048));
    if(tri(tick/2+index*3,14)>11)star(x,y-3,1,SUN);
}

// Beacons sit on owned ground. The jetty projects exactly one tile to
// the berth, including when the ship approaches from above or below.
static void wharf(const Court *c,int id,int mode){
    int x=px(c->port),y=py(c->port),u=px(c->berth),v=py(c->berth);
    if(mode==REALM){
        oval(u,v,3,3,DEEP);oval(u,v,2,2,banner[id]);p(u,v,WHITE);return;
    }
    int a=(x==u),b=(y==v);
    line(x-a,y-b,u-a,v-b,C(573d32));
    line(x+a,y+b,u+a,v+b,C(573d32));
    line(x,y,u,v,C(efa850));p(u,v,WHITE);
    h(x-3,y+1,7,DEEP);box(x-2,y-6,5,7,DEEP);
    box(x-1,y-5,3,6,MILK);h(x-1,y-3,3,banner[id]);
    h(x-3,y-6,7,DEEP);h(x-2,y-7,5,banner[id]);p(x,y-8,DEEP);
    p(x,y-5,tri(tick+id,5)>2?GOLD:WHITE);p(x,y,DEEP);
}

static void dhow(int x,int y,int dir,int id,bool pirate,int phase){
    const Ink edge=C(242c3a),sail=pirate?C(3b3846):C(fff8dc);
    const Ink flag=pirate?CORAL:banner[id];
    int rise=tri(phase,5)/4;
    h(x-5,y+2,11,C(1c6b7a));h(x-3,y+3,7,C(73dcd3));
    p(x-dir*(6+phase%3),y+2,MILK);
    p(x-dir*(7+(phase+1)%4),y,WHITE);
    y-=rise;
    // Mast, pennant, canvas and a smaller jib on the bow.
    box(x,y-12,1,13,edge);
    for(int j=1;j<=4;j++){
        p(x-j*dir,y-12+(j==4?rise:0),edge);
        p(x-j*dir,y-11+(j==4?rise:0),flag);
    }
    for(int j=0;j<7;j++){
        int a=1+imin(4,j),u=x-dir*a;
        line(x,y-10+j,u,y-10+j,edge);
        if(j)line(x-dir,y-10+j,u+dir,y-10+j,sail);
        if(j>1)p(u+dir,y-10+j,pirate?C(685966):C(d5d4ae));
        if(j>=2){
            line(x+dir,y-10+j,x+dir*(j-1),y-10+j,edge);
            if(j>2)line(x+dir,y-10+j,x+dir*(j-2),y-10+j,pirate?C(9e3941):WHITE);
        }
    }
    h(x-5,y-3,11,edge);
    if(pirate){
        int sx=x-2*dir;
        box(sx-1,y-8,3,3,WHITE);p(sx,y-5,WHITE);
        p(sx-1,y-7,edge);p(sx+1,y-7,edge);
    }else{
        p(x-2*dir,y-7,flag);p(x-2*dir,y-6,flag);p(x-3*dir,y-6,flag);
    }
    h(x-6,y-2,13,edge);h(x-5,y-1,11,edge);h(x-4,y,9,edge);h(x-3,y+1,7,edge);
    h(x-4,y-1,9,pirate?CORAL:C(dd8045));h(x-3,y,5,C(965239));
    h(x-3,y-1,3,SUN);p(x+6*dir,y-3,edge);p(x+4*dir,y-1,MILK);
}

// Use YEAR_MS fixed-point units per tile, keeping all bends in
// the original chart. Even at fast-forward no straight chord crosses land.
static void ship_xy(const uint16_t *path,int length,int progress,int back,int *x,int *y,int *dir){
    progress=imax(0,imin(length*YEAR_MS,progress));
    int i=imin(length-1,progress/YEAR_MS),f=progress-i*YEAR_MS;
    int u=px(path[i]),v=py(path[i]),dx=px(path[i+1])-u,dy=py(path[i+1])-v;
    *x=u+dx*f/YEAR_MS;*y=v+dy*f/YEAR_MS;
    if(!dx)dx=px(path[length])-px(path[0]);
    *dir=(dx<0?-1:1)*(back?-1:1);
}

static void ports_draw(const TideWorld *w,int mode,unsigned part){
    const EraState *e=&w->era;
    if(mode==GEO)for(int i=0;i<RUIN_SITES;i++){
        const RuinSite *s=&e->ruin[i];
        if(!s->founder || s->finder)continue;
        int t=tile(w,s->pos);
        if(t==RUIN || t==DRY || t==ASH || t==PLAIN || t==FOREST || t==FARM)
            old_stones(px(s->pos),py(s->pos),i);
    }
    for(int i=0;i<SEA_LANES;i++){
        const SeaLane *s=&e->lane[i];
        if(!s->length)continue;
        int pos=e->court[s->from].berth;
        Ink col=mode==REALM?mix(banner[s->from],WHITE,16):C(c3fce6);
        for(int j=0;j<s->length;j++){
            int next=era_course(s,pos,j);
            int x=(px(pos)+px(next))/2,y=(py(pos)+py(next))/2;
            p(x,y+1,C(156681));h(x,y,2,col);
            pos=next;
        }
    }
    for(int id=1;id<=K;id++)if(e->court[id].port<N)wharf(&e->court[id],id,mode);
    for(int i=0;i<SEA_LANES;i++){
        const SeaLane *s=&e->lane[i];
        if(!s->length)continue;
        int id=s->back?s->to:s->from;
        uint16_t path[SEA_STEPS+1];
        path[0]=e->court[s->from].berth;
        for(int j=0;j<s->length;j++)path[j+1]=era_course(s,path[j],j);
        int delta=era_leg_end(s)-s->step,phase=tick+3*i,x,y,dir;
        int progress=s->step*YEAR_MS+delta*(int)part;
        ship_xy(path,s->length,progress,s->back,&x,&y,&dir);
        if(mode==REALM){
            oval(x,y,3,2,DEEP);h(x-2,y,5,banner[id]);box(x,y-3,1,3,DEEP);
            h(x+1,y-3,3,s->pirate?CORAL:WHITE);
            continue;
        }
        if(s->pirate){
            // Intercept and then pass the merchant along the same waterway.
            int u,v,d;
            int meeting=s->step+(s->pirate-2)*delta;
            int raid=meeting*YEAR_MS+(meeting*YEAR_MS-progress)/2;
            ship_xy(path,s->length,raid,!s->back,&u,&v,&d);
            dhow(u,v,d,0,true,phase+2);
        }
        dhow(x,y,dir,id,false,phase);
        if(s->pirate==2 && part<400)star(x+dir*3,y-5,2+phase%3,SUN);
        if(s->landed){
            int offset=(int)part/100;
            oval(x+5,y-9-offset,2,3,C(904924));oval(x+5,y-9-offset,1,2,GOLD);
            p(x+5,y-10-offset,WHITE);star(x+1,y-11-offset,1,SUN);
        }
    }
}
