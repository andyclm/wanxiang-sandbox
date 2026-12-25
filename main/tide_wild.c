#include "tide_model.h"

_Static_assert(sizeof(WildState)<=350, "Wildlife save budget");
enum { BITES_PER_YEAR=8, REGROW=GRAZED_CAP/BITES_PER_YEAR, WOLF_LIMIT=6, HERD_LIMIT=11 };

// These are long artistic cycles. A literal day or winter every simulation
// year would be invisible at normal speed and flicker during fast-forward.
int wild_season(const TideWorld *w){
    return (int)(w->year/SEASON_YEARS%4);
}

int wild_light(const TideWorld *w,unsigned part){
    unsigned t=w->year%LIGHT_YEARS*800+part;
    return t<8000?WILD_DAY:t<11200?WILD_DUSK:t<16000?WILD_NIGHT:WILD_DAWN;
}

int wild_count(const TideWorld *w,int kind){
    int n=0;
    for(int j=0;j<ANIMAL_CAP;j++)n+=w->wild.animal[j].kind==kind;
    return n;
}

int wild_ranches(const TideWorld *w){
    int n=0;
    for(int j=0;j<K;j++)n+=w->wild.ranch[j]!=0;
    return n;
}

// Local deterministic choices keep the previous terrain and civ RNG stream.
static uint32_t choice(const TideWorld *w,unsigned key){
    uint32_t s=(w->seed+0x5cb933abu)^(w->year*0x9e3779b1u+key*0x571f2du);
    s^=s>>16;
    s*=0x7feb352du;
    return s^(s>>15);
}

static int dist(int i,int j){
    int x=i%W-j%W,y=i/W-j/W;
    return x*x+y*y;
}

static bool meadow(int t){
    return t==PLAIN || t==FARM;
}

static bool habitat(int t){
    return meadow(t) || t==FOREST;
}

static bool in_pen(const TideWorld *w,int i){
    int id=owner(w,i);
    return id && w->wild.ranch[id-1] && dist(i,w->wild.ranch[id-1]-1)<=5;
}

static bool occupied(const WildState *s,int i){
    for(int k=0;k<ANIMAL_CAP;k++)if(s->animal[k].kind && s->animal[k].pos==i)return true;
    return false;
}

// A five-pixel cell is narrower than a full grown animal or the eaves of
// a house. Keep a loose herd spacing, leaving the town square to people.
static bool crowded(const TideWorld *w,int i,const Animal *self){
    for(int k=0;k<ANIMAL_CAP;k++){
        const Animal *b=w->wild.animal+k;
        if(b!=self && b->kind && dist(i,b->pos)<4)return true;
    }
    for(int v=-1;v<=2;v++)for(int u=-2;u<=2;u++){
        int x=i%W+u,y=i/W+v;
        if(!valid(x,y))continue;
        int t=tile(w,at(x,y));
        if(t==VILLAGE || t==CITY)return true;
    }
    return false;
}

static bool green(const WildState *s,int i){
    for(int k=0;k<GRAZED_CAP;k++)if(s->grazed[k]==i+1)return false;
    return true;
}

bool wild_valid(const TideWorld *w){
    const WildState *s=&w->wild;
    for(int j=0;j<K;j++){
        int i=s->ranch[j]-1;
        if(i>=0 && (i>=N || owner(w,i)!=j+1 || tile(w,i)!=FARM || !w->nation[j+1].area))return false;
    }
    for(int j=0;j<GRAZED_CAP;j++)if(s->grazed[j]>N)return false;
    for(int j=0;j<ANIMAL_CAP;j++){
        const Animal *a=s->animal+j;
        if(a->kind>WOLF || a->pos>=N || a->from>=N || a->flags>31 || a->age>48 || a->hunger>24)return false;
        if(!a->kind)continue;
        if(!habitat(tile(w,a->pos)) || !habitat(tile(w,a->from)) || dist(a->pos,a->from)>2)return false;
        for(int k=0;k<j;k++)if(s->animal[k].kind && s->animal[k].pos==a->pos)return false;
    }
    return true;
}

void wild_reconcile(TideWorld *w){
    WildState *s=&w->wild;
    for(int id=1;id<=K;id++){
        int i=s->ranch[id-1]-1;
        if(i>=0 && (owner(w,i)!=id || tile(w,i)!=FARM || !w->nation[id].area))
            s->ranch[id-1]=0;
    }
    for(int j=0;j<ANIMAL_CAP;j++){
        Animal *a=s->animal+j;
        if(!a->kind)continue;
        if(!habitat(tile(w,a->pos)))*a=(Animal){0};
        else if(!habitat(tile(w,a->from)))a->from=a->pos;
    }
    for(int j=0;j<GRAZED_CAP;j++)
        if(s->grazed[j] && !meadow(tile(w,s->grazed[j]-1)))s->grazed[j]=0;
}

static void ranches(TideWorld *w){
    // After the first harvest, fence one field clear of busy town centres.
    // Stagger the surveys so there is at most one map search in a year.
    int id=1+w->year%K;
    if(w->wild.ranch[id-1] || w->nation[id].age<8 || w->nation[id].area<32)return;
    int best=0,site=-1;
    for(int i=0;i<N;i++){
        if(tile(w,i)!=FARM || owner(w,i)!=id || dist(i,w->nation[id].capital)<10)continue;
        int score=0;
        for(int v=-2;v<=2;v++)for(int u=-2;u<=2;u++){
            int x=i%W+u,y=i/W+v;
            if(!valid(x,y))continue;
            int k=at(x,y),t=tile(w,k);
            if(t==CITY || t==VILLAGE)score-=64;
            if(meadow(t) && owner(w,k)==id)score+=2;
            if(t==RIVER)score++;
        }
        if(score>best){best=score;site=i;}
    }
    if(site>=0)w->wild.ranch[id-1]=site+1;
}

static bool add_animal(WildState *s,int kind,int i,int age){
    for(int j=0;j<ANIMAL_CAP;j++)if(!s->animal[j].kind){
        s->animal[j]=(Animal){i,i,kind,age,0,i%2?FACING_LEFT:0};
        return true;
    }
    return false;
}

// Start in small groups. Occasional immigrants can recolonize after a
// catastrophe, but only on suitable land, and wolves need a prey base.
static void migrate(TideWorld *w,int kind,int group,int key){
    int first=choice(w,key)%N,centre=-1;
    for(int k=0;k<N;k++){
        int i=(first+k*53)%N;
        if((kind==WOLF?tile(w,i)!=FOREST:!meadow(tile(w,i))) || crowded(w,i,0))continue;
        centre=i;break;
    }
    if(centre<0)return;
    add_animal(&w->wild,kind,centre,7);
    int offset=choice(w,centre)%25;
    for(int k=0;k<25 && group>1;k++){
        int j=(offset+k*7)%25,x=centre%W+j%5-2,y=centre/W+j/5-2;
        if(!valid(x,y))continue;
        int i=at(x,y);
        if(!habitat(tile(w,i)) || crowded(w,i,0))continue;
        if(add_animal(&w->wild,kind,i,4+k%8))--group;
    }
}

void wild_init(TideWorld *w){
    __builtin_memset(&w->wild,0,sizeof w->wild);
    for(int k=0;k<3;k++){
        migrate(w,COW,3,k*3);
        migrate(w,SHEEP,3,k*3+1);
        if(k<2 && wild_count(w,COW)+wild_count(w,SHEEP)>=4)migrate(w,WOLF,2,k*3+2);
    }
}

// A zero kind requests either grazing species.
static Animal *nearest(WildState *s,const Animal *a,int kind,int range){
    Animal *found=0;
    for(int j=0;j<ANIMAL_CAP;j++){
        Animal *b=s->animal+j;
        if(b==a || !b->kind || (kind?b->kind!=kind:b->kind==WOLF))continue;
        int d=dist(a->pos,b->pos);
        if(d<=range){found=b;range=d-1;}
    }
    return found;
}

static void wander(TideWorld *w,Animal *a,int index){
    WildState *s=&w->wild;
    int start=a->pos,best=-10000,to=start;
    bool wolf=a->kind==WOLF;
    Animal *friend=nearest(s,a,a->kind,100);
    Animal *threat=wolf?0:nearest(s,a,WOLF,10);
    Animal *prey=wolf && a->hunger>=5?nearest(s,a,0,225):0;
    int id=owner(w,start),pen=id?s->ranch[id-1]-1:-1;
    if(pen>=0 && dist(pen,start)>25)pen=-1;
    uint32_t salt=choice(w,index);
    a->flags&=FACING_LEFT;
    if(prey)a->flags|=CHASING;
    if(threat && !in_pen(w,start))a->flags|=FLEEING;
    for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++){
        int x=start%W+u,y=start/W+v;
        if(!valid(x,y))continue;
        int i=at(x,y),t=tile(w,i);
        if(!habitat(t) || (i!=start && occupied(s,i)))continue;
        if(u && v && !habitat(tile(w,start+u)) && !habitat(tile(w,start+v*W)))continue;
        int score=(int)((salt>>((v*3+u+4)*3))&31u);
        if(i==a->from)score-=10;
        if(!prey && crowded(w,i,a))score-=50;
        if(friend){
            int d=dist(i,friend->pos);
            score+=d<4?-12:d<10?6:-d/2;
        }
        if(wolf){
            if(prey)score-=dist(i,prey->pos)*7;
            if(in_pen(w,i))score-=120;
        }else{
            if(meadow(t))score+=a->hunger>=3 && green(s,i)?26:7;
            if(pen>=0)score-=dist(i,pen);
            if(threat)score+=dist(i,threat->pos)*4;
            if(in_pen(w,i))score+=threat?90:5;
        }
        if(score>best){best=score;to=i;}
    }
    if(to%W<start%W)a->flags|=FACING_LEFT;
    if(to%W>start%W)a->flags&=~FACING_LEFT;
    a->from=start;
    a->pos=to;
}

static void graze(TideWorld *w,Animal *a,int *slots){
    if(a->hunger<3)return;
    bool winter=wild_season(w)==WINTER;
    if(in_pen(w,a->pos) && (winter || a->hunger>4)){
        a->flags|=FED; // farmers supplement pasture with stored hay
        a->hunger=0;
    } else if(*slots>0 && meadow(tile(w,a->pos)) && green(&w->wild,a->pos)){
        if(winter && a->hunger<6)return;
        int first=(w->year%REGROW)*BITES_PER_YEAR;
        w->wild.grazed[first+--*slots]=a->pos+1;
        if(w->wild.bites<UINT32_MAX)w->wild.bites++;
        a->flags|=GRAZING;
        a->hunger=0;
    }
}

static void hunt(TideWorld *w,Animal *a,int index){
    if(a->hunger<5)return;
    WildState *s=&w->wild;
    Animal *prey=nearest(s,a,0,2);
    if(!prey || in_pen(w,prey->pos))return;
    Animal *pack=nearest(s,a,WOLF,16);
    if(!pack && a->hunger<10 && choice(w,index)%3)return;
    *prey=(Animal){0};
    if(s->hunted<UINT32_MAX)s->hunted++;
    for(int j=0;j<ANIMAL_CAP;j++){
        Animal *b=s->animal+j;
        if(b->kind==WOLF && dist(a->pos,b->pos)<=16){
            b->hunger=0;
            b->flags|=FED;
        }
    }
}

static void breed(TideWorld *w,Animal *a,int index){
    int kind=a->kind;
    if(!kind || a->age<5 || a->hunger || wild_season(w)==WINTER)return;
    int chance=wild_season(w)==SPRING?4:8;
    if(kind!=WOLF && in_pen(w,a->pos))chance/=2;
    uint32_t roll=choice(w,index+83);
    if(roll%chance || wild_count(w,kind)>=(kind==WOLF?WOLF_LIMIT:HERD_LIMIT))return;
    Animal *mate=nearest(&w->wild,a,kind,16);
    if(!mate || mate->age<5 || mate->hunger>4)return;
    for(int k=0;k<9;k++){
        int j=((roll>>8)+k)%9,x=a->pos%W+j%3-1,y=a->pos/W+j/3-1;
        if(!valid(x,y))continue;
        int i=at(x,y);
        if(!habitat(tile(w,i)) || occupied(&w->wild,i))continue;
        if(add_animal(&w->wild,kind,i,0) && w->wild.born<UINT32_MAX)w->wild.born++;
        break;
    }
}

void wild_step(TideWorld *w){
    wild_reconcile(w);
    ranches(w);
    WildState *s=&w->wild;
    int slots=BITES_PER_YEAR,first=(w->year%REGROW)*BITES_PER_YEAR;
    for(int j=0;j<slots;j++)s->grazed[first+j]=0;
    for(int j=0;j<ANIMAL_CAP;j++){
        Animal *a=s->animal+j;
        if(!a->kind)continue;
        if(++a->age>48 || ++a->hunger>(a->kind==WOLF?24:12)){
            *a=(Animal){0};
            continue;
        }
        wander(w,a,j);
    }
    for(int j=0;j<ANIMAL_CAP;j++){
        Animal *a=s->animal+j;
        if(!a->kind)continue;
        if(a->kind==WOLF)hunt(w,a,j);
        else graze(w,a,&slots);
    }
    for(int j=0;j<ANIMAL_CAP;j++)breed(w,s->animal+j,j);
    if(w->year%7==0){
        int cows=wild_count(w,COW),sheep=wild_count(w,SHEEP);
        if(cows<4)migrate(w,COW,3,101);
        if(sheep<4)migrate(w,SHEEP,3,102);
        if(cows+sheep>=7 && wild_count(w,WOLF)<3)migrate(w,WOLF,2,103);
    }
}
