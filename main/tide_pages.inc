// Panels are drawn at native resolution after map zoom. All text uses the
// same generated font as the map, including family names and royal titles.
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
static int ordinal(int x,int y,unsigned n,const char *suffix,Ink ink){
    return text(number(x,y,n,ink),y,suffix,ink);
}
static void cast_page(const TideGame *g){
    const TideWorld *w=&g->world;
    panel(7,26,226,268);
    heading("选择一生");
    for(int i=0;i<LIFE_COUNT;i++){
        const Resident *r=life_person(w,i);
        int y=63+33*i;bool mark=i==g->row;
        if(mark)pill(14,y-3,212,31,5,SUN);
        else if(i)h(18,y-4,204,C(23474c));
        Ink fg=mark?DEEP:MILK,secondary=mark?C(824123):MUTED;
        portrait(22,y+4,r,1);
        text(46,y+4,life_name(r),fg);
        ordinal(87,y+4,r->age,"岁",secondary);
        text(130,y+4,r->dead?"已故":life_role(r),fg);
        mid(194,y+4,name[r->nation],mark?DEEP:mix(banner[r->nation],MILK,16));
    }
    mid(120,267,"按确定，跟随他的脚步",MUTED);
}

static void identity(int x,int y,const Resident *r){
    int j=text(x,y,life_name(r),MILK);
    ordinal(j+10,y,r->age,"岁",SUN);
    text(x+88,y,life_role(r),WATER);
}
static void timeline_entry(int x,int y,const LifeEvent *entry,bool focus){
    int u=ordinal(x,y,entry->age,"岁",focus?SUN:MUTED);
    (void)u;
    int k=entry->type;
    Ink c=k==LIFE_KILLED || k==LIFE_LOST?CORAL:k==LIFE_FOUNDED || k==LIFE_COMMAND?SUN:MILK;
    text(x+47,y,life_event(k),c);
}
static void biography(const TideGame *g){
    const TideWorld *w=&g->world;
    const Resident *r=life_current(w),*child=life_child(w),*parent=life_parent(w);
    panel(7,26,226,268);
    badge(21,41,r,3);
    identity(83,42,r);
    int x=text(83,66,name[r->nation],MUTED);
    ordinal(x+12,66,r->generation,"代",MUTED);
    h(21,99,198,C(3a6161));
    for(int j=0;j<3 && j<r->count;j++){
        int y=108+19*j;
        star(28,y+8,2,j?MUTED:SUN);
        timeline_entry(40,y,&r->log[j],j==0);
    }
    static const char *const act[BIO_SIZE]={"继续跟随","一生年谱","跟随后人","回看上代","更换人物","返回地图"};
    for(int j=0;j<BIO_SIZE;j++){
        bool off=(j==DESCEND && !child)||(j==ANCESTOR && !parent);
        int xx=71+98*(j%2),yy=178+28*(j/2);
        if(j==g->row)pill(xx-46,yy-4,92,24,4,SUN);
        mid(xx,yy,act[j],j==g->row?DEEP:off?C(577177):MILK);
    }
    if(g->row==DESCEND && child){
        int j=text(33,264,"后人",MUTED);
        j=text(j+12,264,life_name(child),SUN);
        ordinal(j+10,264,child->age,"岁",MILK);
    }else if(g->row==ANCESTOR && parent){
        text(58,264,"上代",MUTED);text(109,264,life_name(parent),SUN);
    }else mid(120,264,r->dead?"岁月流转，家族仍在":"上下选择，按确定查看",MUTED);
}

static void chronicle(const TideGame *g){
    const Resident *r=life_current(&g->world);
    panel(7,26,226,268);
    heading("一生年谱");
    identity(58,62,r);
    if(r->count>1)box(38,95,1,(r->count-1)*19,C(397070));
    for(int j=0;j<r->count;j++){
        int y=87+j*19;
        if(j==g->row)pill(47,y-1,160,18,4,INK_BLUE);
        star(38,y+8,j==g->row?3:2,j==g->row?SUN:WATER);
        timeline_entry(61,y,&r->log[r->count-1-j],j==g->row);
    }
    if(r->count<7)mid(120,249,"新经历会写入年谱",MUTED);
}

static void facts(int x,int y,const char *label,uint32_t total){
    text(x,y,label,MUTED);
    x+=width(label)+7;
    if(total>=100000000u)ordinal(x,y,total/100000000u,"亿",SUN);
    else if(total>=10000u)ordinal(x,y,total/10000u,"万",SUN);
    else number(x,y,total,SUN);
}
static void paper(const TideGame *g){
    const TideWorld *w=&g->world;
    panel(7,26,226,268);
    heading("世界日报");
    for(int j=0;j<3;j++){
        int x=55+65*j;
        if(j==g->row)pill(x-28,60,56,22,4,SUN);
        mid(x,63,j==0?"本期":j==1?"上期":"山海",j==g->row?DEEP:MUTED);
    }
    h(20,92,200,C(3a6161));
    if(g->row==2){
        const EraState *e=&w->era;
        facts(23,105,"牛羊",wild_count(w,COW)+wild_count(w,SHEEP));
        facts(124,105,"狼群",wild_count(w,WOLF));
        facts(23,134,"牧场",wild_ranches(w));facts(124,134,"捕猎",w->wild.hunted);
        facts(23,163,"港口",e->ports);facts(124,163,"航线",e->routes);
        facts(23,192,"通商",e->trades);facts(124,192,"劫掠",e->raids);
        facts(23,221,"遗迹",e->ruins);facts(124,221,"发现",e->discoveries);
        mid(120,262,"通商与发现为累计次数",MUTED);
    }else{
        const Gazette *d=&w->news[g->row];
        if(g->row && !d->start && !d->headline.type){
            mid(120,151,"十年后可回顾上期",MILK);return;
        }
        int u=date_at(26,103,d->start,SUN);
        u=text(u+5,103,"至",MUTED);
        date_at(u+6,103,g->row?w->news[0].start-1:w->year,SUN);
        pill(19,128,202,31,5,INK_BLUE);
        star(32,143,3,SUN);event_text(&d->headline,46,135);
        facts(24,174,"新城",d->builds);facts(126,174,"战事",d->wars);
        facts(24,201,"亡国",d->falls);facts(126,201,"商船",d->trades);
        facts(24,228,"添丁",d->births);facts(126,228,"灾变",d->calamities);
        mid(120,262,"每十年汇总一次",MUTED);
    }
}
static void court_page(const TideGame *g){
    const TideWorld *w=&g->world;
    int id=g->row+1;
    const Court *c=&w->era.court[id];
    const Nation *n=&w->nation[id];
    panel(7,26,226,268);heading("列国志");
    for(int i=1;i<=K;i++){
        int x=32+(i-1)*35;
        int y=i==id?65:69;
        pill(x-12,y,24,14,3,w->nation[i].area?banner[i]:C(365359));
        if(i==id)h(x-10,y+18,21,SUN);
    }
    mid(120,99,name[id],n->area?mix(banner[id],MILK,14):MUTED);
    if(!n->area){mid(120,162,"此刻没有这个国家",MILK);mid(120,258,"上下键查看各国",MUTED);return;}
    text(25,128,"国君",MUTED);text(64,128,era_king(c->king),MILK);
    text(125,128,"时代",MUTED);text(164,128,era_stage(c->stage),SUN);
    facts(25,154,"王朝",c->dynasty);facts(125,154,"在位",c->reign);
    facts(25,180,"城镇",n->towns);facts(125,180,"国库",c->gold);
    facts(25,206,"交货",c->arrivals);facts(125,206,"民怨",c->unrest);
    if(n->foe){
        int u=text(58,232,"正在进攻",CORAL);text(u+8,232,name[n->foe],MILK);
    }else mid(120,232,c->port<N?"港口已建成":"尚无港口",MUTED);
    mid(120,262,"按确定前往都城",SUN);
}

static void follow_card(const TideGame *g){
    const TideWorld *w=&g->world;
    const Resident *r=life_current(w);
    int x,y;
    resident_xy(r,(int)g->part,&x,&y);
    int top=y>268?25:237;
    pill(5,top,230,59,7,C(548381));pill(6,top+1,228,57,6,DEEP);
    badge(16,top+13,r,2);
    identity(59,top+9,r);
    text(193,top+9,name[r->nation],MUTED);
    if(g->save_error)text(59,top+32,"存档失败",CORAL);
    else if(g->notice==SAVED)text(59,top+32,"已保存当前世界",SUN);
    else if(g->paused)text(59,top+32,"长按上键继续",SUN);
    else if(r->dead){
        text(59,top+32,life_activity(r),CORAL);
        text(101,top+32,life_child(w)?"确定跟随后人":"确定查看年谱",SUN);
    }else{
        int j=text(59,top+32,life_activity(r),WATER);
        if(r->count){
            j=ordinal(j+10,top+32,r->log[0].age,"岁",MUTED);
            text(j+6,top+32,life_event(r->log[0].type),MILK);
        }
    }
}
