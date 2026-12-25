#include "tide_model.h"

static int adjust(int v) { return v<0?0:v>255?255:v; }
static int absolute(int a){return a<0?-a:a;}
static uint32_t hash(uint32_t x){
    x ^= x>>16; x *= 0x7feb352du; x ^= x>>15; x *= 0x846ca68bu;
    return x ^ (x>>16);
}

static int noise(int x,int y,int step,uint32_t seed){
    uint32_t start=seed+(uint32_t)(x/step+79*(y/step));
    int a=hash(start)%256, b=hash(start+1)%256, c=hash(start+79)%256, d=hash(start+80)%256;
    int u=x%step,v=y%step;
    return ((a*(step-u)+b*u)*(step-v)+(c*(step-u)+d*u)*v)/(step*step)-128;
}

static int soil(const TideWorld *w,int i){
    int h=w->height[i];
    if(h<SEA_LEVEL)return SEA;
    if(h>191)return MOUNTAIN;
    int trees=noise(i%W,i/W,5,w->seed+435)+noise(i%W,i/W,2,w->seed+11)/2;
    return trees>22 && h>=103?FOREST:PLAIN;
}
// Trace from a ridge toward one coast. Prefer lower adjacent ground, but
// alternate the bend when a long diagonal starts to resemble a canal.
static void watercourse(TideWorld *w,int start,int dx,int dy){
    int x=start%W,y=start/W,dir=0,run=0;
    for(int k=0;k<48;k++){
        int i=at(x,y);
        if(!valid(x,y) || tile(w,i)==SEA || tile(w,i)==VOLCANO)break;
        put(w,i,RIVER,0);
        int best=1000,next=0;
        for(int a=-1;a<=1;a++){
            int u=x+dx+(dy?a:0),v=y+dy+(dx?a:0);
            if(!valid(u,v))continue;
            int cost=w->height[at(u,v)] + (int)rnd(w,32);
            if(dir==a && run>1)cost+=80;
            if(dir*a<0)cost+=10;
            if(cost<best){best=cost;next=a;}
        }
        run=next==dir?run+1:1;
        dir=next;
        x+=dx+(dy?dir:0);y+=dy+(dx?dir:0);
        if(k>3 && valid(x,y) && tile(w,at(x,y))==RIVER)break;
    }
}
static void rivers(TideWorld *w){
    for(int j=0;j<3;j++){
        int x=(j==0?13:j==1?34:22)+(int)rnd(w,7)-3;
        int y=H/2+(int)rnd(w,7)-3;
        int pos=at(x,y);
        for(int k=0;k<18;k++){
            int u=x+(int)rnd(w,9)-4;
            int i=at(u,y+(int)rnd(w,9)-4);
            if(w->height[i]>w->height[pos])pos=i;
        }
        watercourse(w,pos,0,j==2?-1:1);
        if(j!=2)watercourse(w,pos,j==1?1:-1,0);
    }
}

void land_init(TideWorld *w){
    for(int i=0;i<N;i++){
        int x=i%W, y=i/W, u=x-23,v=y-27;
        int h=167-(u*u*11+v*v*8)/64+noise(x,y,10,w->seed)*5/8+
              noise(x,y,5,w->seed+72)/3+noise(x,y,2,w->seed+367)/7;
        int edge=23-absolute(u);
        if(27-absolute(v)<edge)edge=27-absolute(v);
        if(edge<3)h-=(3-edge)*15;
        w->height[i]=adjust(h);
    }
    int lo=-48,hi=48;
    while(hi-lo>1){
        int d=(lo+hi)/2,land=0;
        for(int i=0;i<N;i++)if(w->height[i]+d>=SEA_LEVEL)land++;
        if(land<1550)lo=d;else hi=d;
    }
    for(int i=0;i<N;i++){
        w->height[i]=adjust(w->height[i]+lo);
        put(w,i,soil(w,i),0);
    }
    rivers(w);
}
enum { DRY_SPELL = ACTION_COUNT };
static void disturbance(TideWorld *w,int i,int kind){
    int x=i%W,y=i/W,r=kind==ERUPT?4:kind==FLOOD?5:6;
    int changed=0;
    for(int v=-r;v<=r;v++)for(int u=-r;u<=r;u++){
        int rr=u*u+v*v;
        if(!valid(x+u,y+v) || rr>r*r-(int)rnd(w,r)) continue;
        int j=at(x+u,y+v),t=tile(w,j),id=owner(w,j),a=w->height[j];
        if(kind==ERUPT){
            if(rr<10){
                w->height[j]=adjust(202-rr*7);
                put(w,j,rr==0?VOLCANO:LAVA,0);
            } else if(a>=SEA_LEVEL && t!=RIVER) put(w,j,FIRE,0);
            else if(t==SEA)w->height[j]=adjust((a+87)/2);
        } else if(kind==FLOOD){
            if(a<SEA_LEVEL || a>195)continue;
            w->height[j]=adjust(a-26+(int)rnd(w,8));
            if(w->height[j]<SEA_LEVEL)put(w,j,SEA,0);
            else if(rr<12)put(w,j,RIVER,0);
            else if(t==DRY || t==ASH)put(w,j,PLAIN,0);
        } else if(kind==IGNITE){
            if(t!=PLAIN && t!=FARM && t!=FOREST && t!=DRY && t!=VILLAGE)continue;
            if(rr>10 && rnd(w,3)>0)continue;
            put(w,j,FIRE,0);
        } else if(kind==DRY_SPELL){
            if(t==FOREST || t==FARM || t==RIVER || t==PLAIN || t==VILLAGE)put(w,j,DRY,0);
            else continue;
        } else {
            if(t==DRY || t==FIRE || t==ASH || t==RUIN || t==PLAIN)
                put(w,j,kind==PLANT || rnd(w,3)==0?FOREST:PLAIN,id);
            else continue;
        }
        ++changed;
    }
    static const int msg[]={RECOVER,GREEN,BURST,TIDE_UP,BURN};
    if(changed)report(w,kind==DRY_SPELL?DROUGHT:msg[kind],i,0,0);
}

void land_apply(TideWorld *w,int a,int i){disturbance(w,i,a);}

void land_step(TideWorld *w){
    int y=(int)(w->year%120);
    int sea=y<30 || y>=90?1:-1;
    // Long-term isostatic rebound counteracts repeated lava deposits and
    // flooding. Retain a moving shoreline even after thousands of years.
    if(!y){
        int ocean=0;
        for(int i=0;i<N;i++)ocean+=tile(w,i)==SEA;
        w->land_state[0]=ocean<940?1u:ocean>1360?2u:0u;
    }
    bool shift=w->year%2==0;
    if(!shift && w->year%13==0 && w->land_state[0]){
        sea=w->land_state[0]==1?-1:1;
        shift=true;
    }
    int event=-1;
    for(int i=0;i<N;i++){
        int t=tile(w,i),a=w->height[i];
        if(shift && ((sea<0 && a>15) || (sea>0 && a<220))){
            w->height[i]=a+sea;
            if(a==SEA_LEVEL-1 && sea>0 && t==SEA){put(w,i,PLAIN,0);event=i;}
            if(a==SEA_LEVEL && sea<0){put(w,i,SEA,0);event=i;}
        }
        if(t!=tile(w,i))continue;
        if(t==LAVA && !rnd(w,7))put(w,i,ASH,0);
        if(t==VOLCANO && !rnd(w,27))put(w,i,MOUNTAIN,0);
        if(t==FIRE && !rnd(w,3)){
            int j=i+(rnd(w,2)?1:-1);
            if(j>=0 && j<N && j/W==i/W && tile(w,j)==FOREST)put(w,j,FIRE,0);
            put(w,i,ASH,0);
        }
        if((t==ASH || t==DRY || t==RUIN) && !rnd(w,18))put(w,i,a>191?MOUNTAIN:PLAIN,0);
        if(t==PLAIN && !rnd(w,80)){
            int sign=rnd(w,2)?1:-1;
            int j=i+sign*(rnd(w,2)?1:W);
            if(j>=0 && j<N && absolute(j%W-i%W)<2 && (tile(w,j)==RIVER || tile(w,j)==FOREST || !rnd(w,8)))
                put(w,i,FOREST,owner(w,i));
        }
        if(t==FOREST && !rnd(w,228))put(w,i,PLAIN,owner(w,i));
    }
    if(event>=0 && y%30==0)report(w,sea>0?TIDE_DOWN:TIDE_UP,event,0,0);
    if(w->year%29==17){
        for(int i=0;i<N;i++)if(tile(w,i)==RIVER && rnd(w,10)!=0)
            put(w,i,w->height[i]>191?MOUNTAIN:PLAIN,0);
        rivers(w);
        for(int i=N/2;i<N;i++)if(tile(w,i)==RIVER){report(w,DELTA,i,0,0);break;}
    }
    if(w->year%13==8){
        static const int weather[]={IGNITE,DRY_SPELL,ERUPT,RAIN,FLOOD,PLANT};
        int kind=weather[(w->year/13)%6];
        for(int j=0;j<64;j++){
            int i=rnd(w,N),t=tile(w,i);
            if((kind==ERUPT && t==SEA && w->height[i]>55) || (kind!=ERUPT && t==FOREST)){
                disturbance(w,i,kind);break;
            }
        }
    }
}
