// Panels are drawn at native resolution after map zoom.
#define INK_BLUE C(173b43)
#define WATER C(62d4bc)
static void heading(const char *s){
    int edge=120-width(s)/2-12;
    mid(120,37,s,SUN);
    h(25,45,edge-25,C(3b6461));h(240-edge,45,edge-25,C(3b6461));
    star(22,45,2,SUN);star(218,45,2,SUN);
}

static void badge(int x,int y,const Resident *r,int size){
    int d=16*size;
    pill(x-1,y-1,d+2,d+2,5,mix(family_colour(r->family),DEEP,13));
    pill(x,y,d,d,5,C(194555));
    portrait(x,y,r,size);
}

static void cast_page(const TideGame *g){
    const TideWorld *w=&g->world;
    panel(7,26,226,268);
    heading("Follow a Life");
    for(int i=0;i<LIFE_COUNT;i++){
        const Resident *r=life_person(w,i);
        int y=63+33*i;bool mark=i==g->row;
        if(mark)pill(14,y-3,212,31,5,SUN);
        else if(i)h(18,y-4,204,C(23474c));
        Ink fg=mark?DEEP:MILK,secondary=mark?C(824123):MUTED;
        portrait(17,y+4,r,1);
        text(36,y+4,life_name(r),fg);
        number(r->age<10?102:93,y+4,r->age,secondary);
        text(117,y+4,r->dead?"Dead":life_role(r),fg);
        text(222-width(name[r->nation]),y+4,name[r->nation],
             mark?DEEP:mix(banner[r->nation],MILK,16));
    }
    mid(120,267,"Press OK to follow",MUTED);
}

static int age_at(int x,int y,unsigned age,Ink c){
    return number(text(x,y,"Age ",c),y,age,c);
}
static void identity(int x,int y,const Resident *r){
    int j=text(x,y,life_name(r),MILK);
    age_at(j+11,y,r->age,SUN);
}
static void timeline_entry(int x,int y,const LifeEvent *entry,bool focus){
    age_at(x,y,entry->age,focus?SUN:MUTED);
    int k=entry->type;
    Ink c=k==LIFE_KILLED || k==LIFE_LOST?CORAL:k==LIFE_FOUNDED || k==LIFE_COMMAND?SUN:MILK;
    text(x+58,y,life_event(k),c);
}

static void biography(const TideGame *g){
    const TideWorld *w=&g->world;
    const Resident *r=life_current(w),*child=life_child(w),*parent=life_parent(w);
    panel(7,26,226,268);
    badge(21,41,r,3);
    identity(81,36,r);
    text(81,55,life_role(r),WATER);
    text(81,74,name[r->nation],MUTED);
    number(text(129,74,"Gen ",MUTED),74,r->generation,MUTED);
    h(21,99,198,C(3a6161));
    for(int j=0;j<3 && j<r->count;j++){
        int y=108+19*j;
        star(20,y+8,2,j?MUTED:SUN);
        timeline_entry(29,y,&r->log[j],j==0);
    }
    static const char *const act[BIO_SIZE]={"Resume","Life Story","Follow Heir","View Parent","Switch Life","Map"};
    for(int j=0;j<BIO_SIZE;j++){
        bool off=(j==DESCEND && !child)||(j==ANCESTOR && !parent);
        int xx=67+106*(j%2),yy=178+28*(j/2);
        if(j==g->row)pill(xx-52,yy-4,104,24,4,SUN);
        mid(xx,yy,act[j],j==g->row?DEEP:off?C(577177):MILK);
    }
    const Resident *kin=g->row==DESCEND?child:g->row==ANCESTOR?parent:0;
    if(kin){
        int x=text(24,264,g->row==DESCEND?"Heir":"Parent",MUTED);
        x=text(x+10,264,life_name(kin),SUN);
        age_at(x+10,264,kin->age,MILK);
    }else mid(120,264,r->dead?"This life has ended":"Press OK to select",MUTED);
}

static void chronicle(const TideGame *g){
    const Resident *r=life_current(&g->world);
    panel(7,26,226,268);
    heading("Life Story");
    identity(26,62,r);
    text(217-width(life_role(r)),62,life_role(r),WATER);
    if(r->count>1)box(20,95,1,(r->count-1)*19,C(397070));
    for(int j=0;j<r->count;j++){
        int y=87+j*19;
        if(j==g->row)pill(26,y-1,200,18,4,INK_BLUE);
        star(20,y+8,j==g->row?3:2,j==g->row?SUN:WATER);
        timeline_entry(31,y,&r->log[r->count-1-j],j==g->row);
    }
    if(r->count<8 && !r->dead)mid(120,249,"More to come",MUTED);
}

// Two 98-pixel columns. Keep precise counts as long as each label allows.
static void facts(int col,int y,const char *label,uint32_t total){
    int x=16+110*col;
    int left=text(x,y,label,MUTED),right=x+98;
    const char *unit="";
    int digits=1;
    for(uint32_t n=total;n>9;n/=10)digits++;
    if(left+4+digits*9>right){
        if(total>=1000000000u){total/=1000000000u;unit="B";}
        else if(total>=1000000u){total/=1000000u;unit="M";}
        else if(total>=1000u){total/=1000u;unit="K";}
        digits=total>=100?3:total>=10?2:1;
    }
    x=number(right-width(unit)-digits*9,y,total,SUN);
    text(x,y,unit,SUN);
}
static void paper(const TideGame *g){
    const TideWorld *w=&g->world;
    panel(7,26,226,268);
    heading("World News");
    for(int j=0;j<3;j++){
        int x=55+65*j;
        if(j==g->row)pill(x-28,60,56,22,4,SUN);
        mid(x,63,j==0?"Now":j==1?"Past":"Stats",j==g->row?DEEP:MUTED);
    }
    h(20,92,200,C(3a6161));
    if(g->row==2){
        const EraState *e=&w->era;
        facts(0,105,"Livestock",wild_count(w,COW)+wild_count(w,SHEEP));
        facts(1,105,"Wolves",wild_count(w,WOLF));
        facts(0,134,"Ranches",wild_ranches(w));facts(1,134,"Hunts",w->wild.hunted);
        facts(0,163,"Ports",e->ports);facts(1,163,"Routes",e->routes);
        facts(0,192,"Trades",e->trades);facts(1,192,"Raids",e->raids);
        facts(0,221,"Ruins",e->ruins);facts(1,221,"Finds",e->discoveries);
        mid(120,262,"Trades and finds to date",MUTED);
    }else{
        const Gazette *d=&w->news[g->row];
        if(g->row && !d->start && !d->headline.type){
            mid(120,151,"Past issues after 10 years",MILK);return;
        }
        uint32_t end=g->row?w->news[0].start-1:w->year;
        int u=21;
        if(d->start==end)number(text(u,103,"Year ",MUTED),103,end,SUN);
        else{
            // Exact year ranges can still fit at the end of a long-running world.
            if(d->start<10000000u && end<10000000u)u=text(u,103,"Years ",MUTED);
            u=number(u,103,d->start,SUN);
            u=text(u,103," - ",MUTED);
            number(u,103,end,SUN);
        }
        pill(19,128,202,31,5,INK_BLUE);
        star(32,143,3,SUN);
        if(!d->headline.type && d->start)text(46,135,"No news yet",MILK);
        else event_text(&d->headline,46,135);
        facts(0,174,"Towns",d->builds);facts(1,174,"Wars",d->wars);
        facts(0,201,"Fallen",d->falls);facts(1,201,"Trades",d->trades);
        facts(0,228,"Births",d->births);facts(1,228,"Crises",d->calamities);
        mid(120,262,"New issue every 10 years",MUTED);
    }
}
static void court_page(const TideGame *g){
    const TideWorld *w=&g->world;
    int id=g->row+1;
    const Court *c=&w->era.court[id];
    const Nation *n=&w->nation[id];
    panel(7,26,226,268);heading("Kingdoms");
    for(int i=1;i<=K;i++){
        int x=32+(i-1)*35;
        int y=i==id?65:69;
        pill(x-12,y,24,14,3,w->nation[i].area?banner[i]:C(365359));
        if(i==id)h(x-10,y+18,21,SUN);
    }
    mid(120,92,name[id],n->area?mix(banner[id],MILK,14):MUTED);
    if(!n->area){
        mid(120,162,"No lands held",MILK);mid(120,258,"UP/DOWN to browse",MUTED);return;
    }
    mid(65,113,"Ruler",MUTED);mid(175,113,"Era",MUTED);
    mid(65,132,era_king(c->king),MILK);mid(175,132,era_stage(c->stage),SUN);
    h(20,153,200,C(3a6161));
    facts(0,159,"Dynasty",c->dynasty);facts(1,159,"Reign",c->reign);
    facts(0,182,"Towns",n->towns);facts(1,182,"Gold",c->gold);
    facts(0,205,"Cargo",c->arrivals);facts(1,205,"Unrest",c->unrest);
    if(n->foe){
        int u=text(59,232,"Attacking",CORAL);text(u+8,232,name[n->foe],MILK);
    }else mid(120,232,c->port<N?"Port open":"No port yet",MUTED);
    mid(120,262,"Press OK to visit capital",SUN);
}

static void follow_card(const TideGame *g){
    const TideWorld *w=&g->world;
    const Resident *r=life_current(w);
    int x,y;
    resident_xy(r,(int)g->part,&x,&y);
    int top=y>267?25:224;
    pill(5,top,230,72,7,C(548381));pill(6,top+1,228,70,6,DEEP);
    badge(14,top+9,r,2);
    identity(54,top+6,r);
    text(225-width(name[r->nation]),top+6,name[r->nation],MUTED);
    text(54,top+26,life_role(r),WATER);
    text(225-width(life_activity(r)),top+26,life_activity(r),r->dead?CORAL:MILK);
    h(16,top+46,208,C(3a6161));
    int row=top+50;
    if(g->save_error)mid(120,row,"Save failed",CORAL);
    else if(g->notice==SAVED)mid(120,row,"World saved",SUN);
    else if(g->paused)mid(120,row,"Hold UP to resume",SUN);
    else if(r->dead)mid(120,row,life_child(w)?"Press OK to see the heir":"Press OK for the story",SUN);
    else if(r->count){
        star(20,row+8,2,SUN);
        timeline_entry(29,row,&r->log[0],false);
    }
}
