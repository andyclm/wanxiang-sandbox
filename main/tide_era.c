#include "tide_model.h"

_Static_assert(sizeof(EraState)<=620, "civilisation save exceeds budget");
_Static_assert(N<=4096 && K<16, "census encoding");

enum { KING_COUNT=24, MAX_GOLD=999, MAX_KNOWLEDGE=999, FORT_KNOWLEDGE=32, STEAM_KNOWLEDGE=165 };

const char *era_title(int type){
    static const char *const titles[]={
        "builds a castle","industrializes","crowns a king","sees a coup","loses a town",
        "finds ruins","opens a port","opens a route","profits at sea","faces pirates"
    };
    _Static_assert(sizeof titles / sizeof titles[0] == ERA_EVENT_END-ERA_CASTLE,"event labels");
    return type>=ERA_CASTLE && type<ERA_EVENT_END ? titles[type-ERA_CASTLE] : "";
}

const char *era_stage(int stage){
    static const char *const names[]={"Huts","Castles","Industry"};
    return (unsigned)stage<ERA_STAGES?names[stage]:"";
}

const char *era_king(int king){
    static const char *const names[KING_COUNT]={
        "Alden","Orin","Leif","Galen","Otto","Dorian","Bram","Cyrus",
        "Auden","Toren","Ivo","Lucan","Edric","Ronan","Felix","Oren",
        "Hugo","Cedric","Silas","Evren","Jasper","Soren","Leon","Elias"
    };
    if(king>=128 && king<128+16*LIFE_COUNT){
        Resident ruler={.family=(king-128)/16,.generation=1+king%16};
        return life_name(&ruler);
    }
    return (unsigned)king<KING_COUNT?names[king]:"";
}

static int cap(int value,int upper){
    return value<0?0:value>upper?upper:value;
}

// An independent, stateless draw. Ships and successions don't advance the
// terrain RNG, and switching views never affects simulation outcomes.
static unsigned lot(const TideWorld *w,unsigned salt){
    unsigned t=w->seed ^ (salt*0x9e3779b9u+w->year*0x4ff1u);
    t=(t^(t>>16))*0x7feb352du;
    return t^(t>>15);
}

static void count_event(uint32_t *v){
    if(*v<UINT32_MAX)++*v;
}

static void crown(TideWorld *w,int id,bool dynasty){
    Court *c=&w->era.court[id];
    if(dynasty){
        c->dynasty=cap(c->dynasty+1,UINT16_MAX);
        c->generation=0;
    }
    c->generation=cap(c->generation+1,UINT16_MAX);
    unsigned roll=lot(w,id+13u*c->dynasty+47u*c->generation);
    int king=roll%KING_COUNT;
    c->king=(c->king==king)?(king+1)%KING_COUNT:king;
    c->term=21+(roll>>8)%26;
    c->reign=0;
}

void era_abdicate(TideWorld *w,int id){
    if(id<1 || id>K || !w->nation[id].area)return;
    crown(w,id,false);
    report(w,ERA_HEIR,w->nation[id].capital,id,0);
}

int era_power(const TideWorld *w,int id){
    const Court *c=&w->era.court[id];
    return c->stage*6+cap(c->gold/5,12)-c->unrest/15;
}

static void courts(TideWorld *w,bool year){
    for(int id=1;id<=K;id++){
        const Nation *n=&w->nation[id];
        Court *c=&w->era.court[id];
        // A conquest and a secession can reuse the same id in one tick.
        if(!n->area || !c->generation || (year && !n->age)){
            w->era.harbors&=~(1u<<id);
            *c=(Court){.dynasty=c->dynasty,.capital=N,.port=N,.berth=N};
            if(!n->area)continue;
            c->capital=n->capital;
            c->knowledge=cap(2*n->age,MAX_KNOWLEDGE);
            if(c->knowledge>=FORT_KNOWLEDGE)c->stage=ERA_FORTS;
            if(c->knowledge>=STEAM_KNOWLEDGE)c->stage=ERA_INDUSTRY;
            crown(w,id,true);
            continue;
        }
        if(!year){c->capital=n->capital;continue;}
        int unrest=c->unrest + (c->capital!=n->capital?24:0);
        c->capital=n->capital;
        c->reign=cap(c->reign+1,255);
        // Long wars, a displaced capital and distant towns strain the crown.
        unrest+=n->foe?3:n->area>215?0:-1;
        if(n->area>420 && !(w->year%2))unrest++;
        if(n->towns>3 && !c->gold && !(w->year%4))unrest++;
        if(c->gold && (n->foe || !(w->year%8))){
            --c->gold;
            unrest-=n->foe?1:3;
        }
        c->unrest=cap(unrest,100);
        // A named resident's death is handled by life_step.
        if(c->king<128){
            if(c->unrest>=75 && c->reign>=9){
                crown(w,id,true);
                c->gold/=2;
                c->unrest=12;
                count_event(&w->era.coups);
                report(w,ERA_COUP,c->capital,id,0);
            }else if(c->reign>=c->term)era_abdicate(w,id);
        }
        int gain=1+(tile(w,c->capital)==CITY)+(n->towns>=3)+(n->towns>=7);
        c->knowledge=cap(c->knowledge+gain,MAX_KNOWLEDGE);
        if(c->stage==ERA_HUTS && c->knowledge>=FORT_KNOWLEDGE){
            c->stage=ERA_FORTS;
            report(w,ERA_CASTLE,c->capital,id,0);
        }else if(c->stage==ERA_FORTS && c->knowledge>=STEAM_KNOWLEDGE){
            c->stage=ERA_INDUSTRY;
            report(w,ERA_STEAM,c->capital,id,0);
        }
    }
}

static bool town(int t){return t==CITY || t==VILLAGE;}

static void record_ruin(TideWorld *w,int pos,int id){
    RuinSite *slot=w->era.ruin;
    for(int i=0;i<RUIN_SITES;i++){
        RuinSite *site=&w->era.ruin[i];
        if(site->founder && site->pos==pos)return;
        if(!site->founder)slot=site;
        else if(slot->founder && ((!slot->finder && site->finder) ||
                (!!site->finder==!!slot->finder && site->year<slot->year)))slot=site;
    }
    *slot=(RuinSite){w->year,(uint16_t)pos,(uint8_t)id,0};
    report(w,ERA_RUIN,pos,id,0);
}

// Remember the old foundations even after ash cools or grass covers a ruin.
// A later kingdom may excavate the site once its surveyors reach the area.
static void archaeology(TideWorld *w){
    EraState *e=&w->era;
    for(int j=0;j<ERA_TOWNS && e->towns[j];j++){
        int pos=e->towns[j]&4095;
        if(!town(tile(w,pos)))record_ruin(w,pos,e->towns[j]>>12);
    }
    int n=0;
    for(int i=0;i<N && n<ERA_TOWNS;i++){
        if(town(tile(w,i)) && owner(w,i))e->towns[n++]=i|(owner(w,i)<<12);
    }
    if(n<ERA_TOWNS)e->towns[n]=0;
    e->ruins=0;
    for(int j=0;j<RUIN_SITES;j++){
        RuinSite *site=&e->ruin[j];
        if(!site->founder || site->finder)continue;
        int pos=site->pos,t=tile(w,pos);
        ++e->ruins;
        if(w->year-site->year<10 || t==SEA || t==RIVER || t==LAVA ||
           t==FIRE || t==VOLCANO || t==MOUNTAIN)continue;
        int id=owner(w,pos);
        for(int dy=-2;dy<=2 && !id;dy++)for(int dx=-2;dx<=2;dx++){
            int x=pos%W+dx,y=pos/W+dy;
            if(dx*dx+dy*dy>5 || !valid(x,y))continue;
            int i=at(x,y);
            if(town(tile(w,i)) && owner(w,i)){id=owner(w,i);break;}
        }
        if(!id || !w->nation[id].area)continue;
        site->finder=id;
        e->ruins--;
        count_event(&e->discoveries);
        Court *c=&e->court[id];
        c->knowledge=cap(c->knowledge+18,MAX_KNOWLEDGE);
        c->gold=cap(c->gold+5,MAX_GOLD);
        report(w,ERA_RELIC,pos,id,site->founder);
    }
}

static int sea_neighbor(int pos,int d){
    static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    int x=pos%W+dx[d],y=pos/W+dy[d];
    return valid(x,y)?at(x,y):-1;
}

static int dist2(int a,int b){
    int x=a%W-b%W,y=a/W-b/W;
    return x*x+y*y;
}

static bool dock(const TideWorld *w,int id){
    const Court *c=&w->era.court[id];
    return c->port<N && c->berth<N && owner(w,c->port)==id &&
           tile(w,c->berth)==SEA && dist2(c->port,c->berth)==1;
}

static void ports(TideWorld *w,bool build){
    EraState *e=&w->era;
    bool needed[K+1]={false};
    int best[K+1]={0};
    e->ports=0;
    bool scan=false;
    for(int id=1;id<=K;id++){
        Court *c=&e->court[id];
        if(dock(w,id)){e->ports++;continue;}
        c->port=c->berth=N;
        if(build && w->nation[id].area && w->nation[id].age>=3){
            needed[id]=true;
            scan=true;
        }
    }
    if(!scan)return;
    // Prefer a deep berth and high ground, so routine tides seldom close it.
    for(int i=0;i<N;i++){
        int id=owner(w,i);
        if(!needed[id] || town(tile(w,i)))continue;
        Court *c=&e->court[id];
        for(int d=0;d<4;d++){
            int j=sea_neighbor(i,d);
            if(j<0 || tile(w,j)!=SEA)continue;
            int shore=w->height[i]-SEA_LEVEL,deep=SEA_LEVEL-w->height[j];
            int score=1000+9*cap(shore<deep?shore:deep,16)+5*cap(deep,18)+shore;
            score-=dist2(c->capital,i)/4;
            if(dist2(c->capital,i)<6)score-=20;
            for(int a=0;a<4;a++){
                int p=sea_neighbor(j,a);
                if(p>=0 && tile(w,p)==SEA)score+=12;
            }
            if(score<=best[id])continue;
            best[id]=score;
            c->port=i;c->berth=j;
        }
    }
    for(int id=1;id<=K;id++)if(best[id]){
        ++e->ports;
        const Court *c=&e->court[id];
        if(!(e->harbors&(1u<<id)))report(w,ERA_PORT,c->port,id,0);
        e->harbors|=1u<<id;
    }
}

int era_course(const SeaLane *lane,int pos,int step){
    int d=(lane->path[step/4]>>((step%4)*2))&3;
    return sea_neighbor(pos,d);
}

int era_leg_end(const SeaLane *lane){
    int pace=1+lane->length/14;
    if(lane->landed)return lane->step;
    return cap(lane->step+(lane->back?-pace:pace),lane->length);
}

int era_ship(const TideWorld *w,int lane,bool next){
    if((unsigned)lane>=SEA_LANES)return -1;
    const SeaLane *s=&w->era.lane[lane];
    if(!s->length)return -1;
    int end=next?era_leg_end(s):s->step;
    int pos=w->era.court[s->from].berth;
    for(int i=0;i<end;i++)pos=era_course(s,pos,i);
    return pos;
}

static bool navigable(const TideWorld *w,const SeaLane *s){
    if(!s->from || s->from>K || !s->to || s->to>K || s->from==s->to ||
        s->length>SEA_STEPS || s->length<5 || s->step>s->length ||
        s->back>1 || s->pirate>3 || s->landed>1 || s->loot>1)return false;
    if(s->landed && s->step!=(s->back?s->length:0))return false;
    int pos=w->era.court[s->from].berth;
    if(pos>=N || tile(w,pos)!=SEA)return false;
    for(int i=0;i<s->length;i++){
        pos=era_course(s,pos,i);
        if(pos<0 || tile(w,pos)!=SEA)return false;
    }
    return pos==w->era.court[s->to].berth;
}

static void clear_lanes(TideWorld *w){
    EraState *e=&w->era;
    e->routes=0;
    for(int i=0;i<SEA_LANES;i++){
        SeaLane *s=&e->lane[i];
        if(!s->length)continue;
        if(!navigable(w,s) || w->nation[s->from].foe==s->to || w->nation[s->to].foe==s->from)
            *s=(SeaLane){0};
        else ++e->routes;
    }
}

// Chart at most one lane every three years. Each pass visits a sea cell
// once, even with several disconnected lakes. Only the packed course is
// persistent. Both the renderer and the trade model read that same course.
static bool chart(const TideWorld *w,SeaLane *s,bool deep){
    static uint16_t queue[N];
    static uint8_t prev[N];
    const EraState *e=&w->era;
    int rank[K+1]={0};
    for(int id=1;id<=K;id++){
        if(e->court[id].berth>=N)continue;
        rank[id]=100+lot(w,id+83)%20;
        for(int k=0;k<SEA_LANES;k++){
            const SeaLane *r=&e->lane[k];
            if(r->from==id || r->to==id)rank[id]-=25;
        }
    }
    // Begin each component at a less busy harbour, giving new nations
    // precedence over the return voyages already running between ports.
    int tail=0;
    for(;;){
        int a=0;
        for(int id=1;id<=K;id++){
            int sea=e->court[id].berth;
            if(sea<N && rank[id]>rank[a] && !prev[sea])a=id;
        }
        if(!a)break;
        int start=e->court[a].berth,head=tail;
        queue[tail++]=start;
        prev[start]=5;
        while(head<tail){
            int i=queue[head++];
            for(int d=0;d<4;d++){
                int j=sea_neighbor(i,d);
                if(j<0 || prev[j] || tile(w,j)!=SEA)continue;
                if(deep && w->height[j]>=SEA_LEVEL-8)continue;
                prev[j]=d+1;
                queue[tail++]=j;
            }
        }
        int b=0,count=0;
        for(int id=1;id<=K;id++){
            if(a==id || rank[id]<=rank[b] || w->nation[a].foe==id || w->nation[id].foe==a)continue;
            int end=e->court[id].berth;
            if(end>=N || !prev[end])continue;
            bool duplicate=false;
            for(int k=0;k<SEA_LANES;k++){
                const SeaLane *r=&e->lane[k];
                if((r->from==a && r->to==id) || (r->from==id && r->to==a))duplicate=true;
            }
            if(duplicate)continue;
            int n=0,i=end;
            while(prev[i]!=5 && n<=SEA_STEPS){
                i=sea_neighbor(i,(prev[i]+1)%4);
                ++n;
            }
            if(i==start && n>=5 && n<=SEA_STEPS){b=id;count=n;}
        }
        if(!b)continue;
        *s=(SeaLane){.from=a,.to=b,.length=count};
        for(int i=e->court[b].berth;i!=start;){
            int d=prev[i]-1;
            --count;
            s->path[count/4]|=d<<((count%4)*2);
            i=sea_neighbor(i,(d+2)%4);
        }
        break;
    }
    for(int i=0;i<tail;i++)prev[queue[i]]=0;
    return s->length!=0;
}

static void open_lane(TideWorld *w){
    EraState *e=&w->era;
    if(e->ports<2 || e->routes==SEA_LANES || 2*e->routes>=e->ports*(e->ports-1))return;
    int free=0;
    while(e->lane[free].length)++free;
    SeaLane *s=&e->lane[free];
    // Receding tide. Prefer a deeper crossing, unless narrow inlets
    // leave only the near-shore path.
    unsigned season=w->year%120u;
    bool falling=season<30 || season>=78;
    if(!(falling && chart(w,s,true)) && !chart(w,s,false))return;
    ++e->routes;
    if(!e->court[s->from].arrivals || !e->court[s->to].arrivals)
        report(w,ERA_ROUTE,e->court[s->from].port,s->from,s->to);
}

static void voyage(TideWorld *w,int index){
    SeaLane *s=&w->era.lane[index];
    if(!s->length)return;
    if(s->landed){s->landed=0;return;}
    int from=s->back?s->to:s->from,to=s->back?s->from:s->to;
    Court *a=&w->era.court[from],*b=&w->era.court[to];
    int old=s->back?s->length-s->step:s->step;
    s->step=era_leg_end(s);
    int sailed=s->back?s->length-s->step:s->step;
    if(s->pirate){
        if(--s->pirate==2){
            s->loot=1;
            a->unrest=cap(a->unrest+9,100);
            count_event(&w->era.raids);
            report(w,ERA_PIRATE,era_ship(w,index,false),from,to);
        }
    }else if(old<s->length/3 && sailed>=s->length/3 &&
             lot(w,91+index)%12u<(unsigned)(5-a->stage)){
        s->pirate=3;
    }
    if(sailed<s->length)return;
    int profit=6+s->length/12+a->stage;
    if(s->loot)profit/=3;
    a->gold=cap(a->gold+profit,MAX_GOLD);
    b->gold=cap(b->gold+(profit+1)/2,MAX_GOLD);
    a->knowledge=cap(a->knowledge+profit,MAX_KNOWLEDGE);
    b->knowledge=cap(b->knowledge+profit/2,MAX_KNOWLEDGE);
    b->arrivals=cap(b->arrivals+1,255);
    s->back=!s->back;
    s->landed=1;
    s->pirate=s->loot=0;
    count_event(&w->era.trades);
    report(w,ERA_TRADE,b->port,from,to);
}

void era_reconcile(TideWorld *w){
    courts(w,false);
    ports(w,false);
    clear_lanes(w);
}

void era_init(TideWorld *w){
    __builtin_memset(&w->era,0,sizeof w->era);
    era_reconcile(w);
    archaeology(w);
}

void era_step(TideWorld *w){
    courts(w,true);
    if(!(w->year%2))archaeology(w);
    ports(w,w->year%3==0);
    clear_lanes(w);
    for(int i=0;i<SEA_LANES;i++)voyage(w,i);
    if(w->year%3==0)open_lane(w);
}

bool era_valid(const TideWorld *w){
    const EraState *e=&w->era;
    int docks=0,lanes=0,sites=0;
    if(e->harbors & ~((1u<<(K+1))-2u))return false;
    for(int id=1;id<=K;id++){
        const Court *c=&e->court[id];
        if(c->stage>=ERA_STAGES || c->gold>MAX_GOLD || c->knowledge>MAX_KNOWLEDGE ||
           c->unrest>100 || c->capital>N || c->port>N || c->berth>N ||
           (c->king>=KING_COUNT && (c->king<128 || c->king>=128+16*LIFE_COUNT)))return false;
        if(!w->nation[id].area){
            if((e->harbors&(1u<<id)) || c->generation || c->capital!=N || c->port!=N || c->berth!=N)return false;
            continue;
        }
        if(!c->generation || !c->dynasty || c->capital!=w->nation[id].capital ||
           c->term<21 || c->term>46)return false;
        if(c->port!=N || c->berth!=N){
            if(!(e->harbors&(1u<<id)) || !dock(w,id))return false;
            ++docks;
        }
    }
    for(int i=0;i<SEA_LANES;i++){
        const SeaLane *s=&e->lane[i];
        if(!s->length){
            if(s->from || s->to || s->step || s->back || s->pirate || s->loot || s->landed)return false;
            continue;
        }
        if(!navigable(w,s) || w->nation[s->from].foe==s->to || w->nation[s->to].foe==s->from)return false;
        for(int j=0;j<i;j++){
            const SeaLane *r=&e->lane[j];
            if((s->from==r->from && s->to==r->to) || (s->from==r->to && s->to==r->from))return false;
        }
        ++lanes;
    }
    for(int j=0;j<RUIN_SITES;j++){
        const RuinSite *site=&e->ruin[j];
        if(site->founder>K || site->finder>K || site->pos>=N || (!site->founder && site->finder))return false;
        if(site->founder && !site->finder)++sites;
    }
    for(int j=0;j<ERA_TOWNS;j++){
        int t=e->towns[j];
        if(t && (!(t>>12) || (t>>12)>K || (t&4095)>=N))return false;
    }
    return e->ports==docks && e->routes==lanes && e->ruins==sites;
}
