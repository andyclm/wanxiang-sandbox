// A named resident's sprite and their portrait share hair and scarf colours.
static Ink family_colour(int i){
    static const Ink silk[LIFE_COUNT]={C(ff7758),C(50bbff),C(ffbf44),C(c190ff),C(4ee0b6),C(fb8cc0)};
    return silk[i];
}
static Ink hair_colour(const Resident *r){
    static const Ink hair[LIFE_COUNT]={C(6f3425),C(303541),C(aa4b29),C(532837),C(784322),C(37304e)};
    return r->age>=60?C(c9c6b9):hair[r->family];
}
static void portrait(int x,int y,const Resident *r,int s){
    // Pixel-art bust, 16 by 16. Hair ornaments are inherited down the family.
    Ink dark=C(291f29),hair=hair_colour(r),coat=family_colour(r->family);
    Ink face=C(ffcb93),cheek=C(e38858);
    if(r->dead)coat=C(88aca5);
    #define PIX(a,b,c,d,k) box(x+(a)*s,y+(b)*s,(c)*s,(d)*s,(k))
    PIX(3,3,10,9,dark);PIX(2,5,12,5,dark);PIX(5,11,6,4,dark);
    PIX(3,5,10,5,hair);PIX(4,2,8,3,dark);PIX(5,1,6,2,dark);
    PIX(4,3,8,4,hair);PIX(5,2,6,3,hair);PIX(5,3,4,1,mix(hair,WHITE,9));
    PIX(5,6,7,5,face);PIX(6,10,5,2,face);PIX(4,8,1,2,cheek);
    PIX(5,6,2,1,hair);PIX(10,5,2,1,face);
    PIX(7,7,1,2,dark);PIX(10,7,1,2,dark);PIX(6,9,1,1,cheek);
    PIX(11,9,1,1,cheek);PIX(8,10,2,1,C(a95039));
    PIX(4,12,8,1,dark);PIX(3,13,10,3,dark);PIX(4,14,8,2,coat);
    PIX(5,13,6,1,coat);PIX(7,13,3,1,MILK);PIX(8,14,1,2,GOLD);
    if(r->sex){PIX(2,3,2,3,hair);PIX(3,4,2,2,coat);PIX(4,4,1,1,SUN);}
    if(r->age<5){PIX(4,11,3,2,MILK);PIX(6,12,6,1,MILK);PIX(7,13,2,1,MILK);}
    else if(r->role>=LIFE_SOLDIER && r->role<=LIFE_GENERAL){
        PIX(3,4,10,2,C(48788d));PIX(5,2,7,2,C(87b4ba));PIX(7,1,2,3,coat);
        PIX(3,5,10,1,C(e7e3be));PIX(7,4,2,2,SUN);
    }else if(r->role==LIFE_RULER){
        PIX(4,3,9,2,GOLD);PIX(4,1,2,3,SUN);PIX(8,0,1,3,SUN);PIX(11,1,2,3,SUN);PIX(8,3,1,2,C(c94630));
    }else if(r->age>=60){PIX(7,10,4,1,MILK);PIX(8,11,2,2,C(d5cebf));}
    #undef PIX
}

static void resident_xy(const Resident *r,int part,int *x,int *y){
    int a=r->from,b=r->pos,dx=px(b)-px(a),dy=py(b)-py(a);
    if(ab(dx)+ab(dy)>40)part=YEAR_MS;
    *x=imax(6,imin(233,px(a)+dx*part/YEAR_MS));
    *y=imax(37,imin(294,py(a)+dy*part/YEAR_MS+6));
}

static void cast_member(const Resident *r,int x,int y,int moment,bool chosen){
    int id=r->nation,dir=px(r->pos)<px(r->from)?-1:1;
    Ink rim=C(271e2d), silk=family_colour(r->family),hair=hair_colour(r);
    int a=r->activity,bob=tri(moment/2,2)/2;
    if(chosen){
        oval(x,y+1,7,3,C(594022));oval(x,y+1,6,2,SUN);oval(x,y+1,5,1,C(785734));
    }
    if(r->dead){
        box(x-4,y-1,9,2,rim);box(x-3,y-7,7,7,rim);box(x-2,y-8,5,7,C(d6d2b2));
        h(x-1,y-6,3,C(675e51));h(x-1,y-4,3,C(675e51));star(x+4,y-2,1,silk);
        return;
    }
    if(r->age<3){
        oval(x,y-1,5,2,rim);h(x-4,y-1,9,C(dca151));h(x-3,y,7,C(99563b));
        box(x-2,y-5-bob,5,4,rim);box(x-1,y-4-bob,3,3,C(ffcd97));p(x+1,y-4-bob,rim);
        h(x-3,y-2,7,MILK);h(x-3,y-1,2,silk);
        box(x-4,y-9,1,8,rim);h(x-4,y-9,8,rim);h(x-3,y-8,6,silk);
        p(x+2,y-7+bob,GOLD);p(x+2,y-6+bob,MILK);
    }else if(r->age<12){
        h(x-2,y,5,rim);box(x-2,y-5-bob,5,5,rim);box(x-1,y-4-bob,3,4,silk);
        box(x-2,y-8-bob,5,5,rim);box(x-1,y-7-bob,3,3,C(ffcc96));p(x+dir,y-6-bob,rim);
        h(x-2,y-8-bob,5,hair);p(x-2*dir,y-7-bob,silk);
        if(a==LIFE_LEARN){box(x+1,y-3,4,3,rim);h(x+2,y-3,2,MILK);}
        if(a==LIFE_PLAY){int u=tri(moment,6);oval(x+dir*4,y-u,1,1,GOLD);p(x+dir*4,y-u-1,WHITE);}
    }else{
        bool armed=r->role>=LIFE_SOLDIER && r->role<=LIFE_GENERAL;
        int job=armed?SPEAR:a==LIFE_TILL?SHEAF:a==LIFE_CHOP?PLANK:a==LIFE_BUILD?HAMMER:EMPTY_HAND;
        person(x,y,id,dir,moment,job,a==LIFE_FIGHT && tri(moment,5)<2);
        h(x-2,y-5,5,silk);p(x-2*dir,y-4,silk);
        if(!armed){
            if(r->role==LIFE_RULER){
                h(x-3,y-12,7,SUN);for(int k=-2;k<=2;k+=2)box(x+k,y-14,1,2,GOLD);
                p(x,y-12,C(d03438));
            }else if(a!=LIFE_TILL && a!=LIFE_CHOP && a!=LIFE_BUILD){
                box(x-2,y-12-bob,5,3,hair);h(x-2,y-10-bob,5,silk);
                if(r->sex)box(x-dir*3,y-11-bob,1,4,hair);
                if(r->age>=60)box(x+dir*4,y-6,1,7,C(583327));
            }
        }else if(r->role>=LIFE_OFFICER)h(x-2,y-15,4,GOLD);
    }
    int side=x>215?-1:1;
    if(chosen && a==LIFE_BUILD && r->age>=19 && r->age<=21){
        int at=x+side*11,level=(r->age-19)*10+moment%10;
        box(at-5,y-1,11,2,C(694333));h(at-4,y-1,9,C(e6b675));
        for(int k=-4;k<=4;k+=8){
            box(at+k,y-6,1,7,C(67442d));
            if(level>3)line(at+k,y-6,at,y-10,C(754126));
        }
        if(level>1)h(at-4,y-6,9,C(744629));
        if(level>7){int rows=imin(5,level-7);box(at-3,y-rows,7,rows,MILK);}
        if(level>11)box(at-1,y-3,2,3,rim);
        if(level>14)for(int j=0;j<imin(6,level-14);j++){
            h(at-6+j,y-5-j,13-2*j,rim);h(at-5+j,y-5-j,11-2*j,silk);
        }
        if(level>=20){star(at+3,y-10,2,SUN);p(at,y-10,MILK);}
    }
    if(a==LIFE_WED){
        person(x+side*9,y,id,-side,0,EMPTY_HAND,false);
        h(x+side*9-2,y-11,5,C(e64f48));h(x+side*9-3,y-12,7,MILK);
        h(x-2,y-11,5,C(e64f48));
        int yy=y-14-bob;
        h(x+4*side-2,yy,2,C(ff6258));h(x+4*side+1,yy,2,C(ff6258));
        h(x+4*side-1,yy+1,3,C(ff6258));p(x+4*side,yy+2,C(ff6258));
    }
    if(a==LIFE_RAISE){
        box(x+side*6-3,y-7-bob,7,7,rim);h(x+side*6-2,y-6-bob,5,MILK);
        box(x+side*6-2,y-5,5,5,rim);box(x+side*6-1,y-4,3,2,C(ffcf98));h(x+side*6-1,y-1,3,silk);
    }
}

static void track_camera(int x,int y,int margin){
    int left=imax(0,imin(160,x-40));
    int top=imax(0,imin(186,y-TOP-40))&~1;
    magnify(left,top,3,margin);
    int a=(x-left)*3+1,b=TOP+(y-TOP-top)*3-51+tri(tick/3,3);
    if(b<25)b=TOP+(y-TOP-top)*3+11;
    for(int i=0;i<6;i++){h(a-6+i,b+i,13-2*i,DEEP);h(a-5+i,b+i,11-2*i,SUN);}
}
static void cast_draw(const TideGame *g,const TideWorld *w,int part,int margin){
    const Resident *hero=life_current(w);
    int x,y,moment=(int)(w->year%40000u)*10+part/80;
    for(int i=0;i<LIFE_COUNT;i++){
        const Resident *r=life_person(w,i);
        if(!r || r->dead || (g->view==FOLLOW && r==hero))continue;
        if(g->view==FOLLOW && ab(px(hero->pos)-px(r->pos))<12 &&
           ab(py(hero->pos)-py(r->pos))<14)continue;
        resident_xy(r,part,&x,&y);
        cast_member(r,x,y,moment+i,false);
    }
    if(g->view==FOLLOW){
        resident_xy(hero,part,&x,&y);
        cast_member(hero,x,y,moment,true);
        track_camera(x,y,margin);
    }
}
