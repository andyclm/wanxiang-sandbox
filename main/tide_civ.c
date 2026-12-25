#include "tide_model.h"

static bool settled(int t){return t==VILLAGE || t==CITY;}
static bool arable(int t){return t==PLAIN || t==FOREST || t==RUIN || t==FARM;}
static int distance2(int a,int b){
    int dx=a%W-b%W,dy=a/W-b/W;
    return dx*dx+dy*dy;
}

static int yield_at(const TideWorld *w,int i){
    int score=0;
    for(int y=i/W-1;y<=i/W+1;y++)for(int x=i%W-1;x<=i%W+1;x++){
        if(!valid(x,y))continue;
        int t=tile(w,at(x,y));
        score+=t==RIVER?7:t==FARM?6:t==SEA?1:t==FOREST?3:t==PLAIN?2:0;
    }
    return score;
}

static void claim(TideWorld *w,int i,int id) {
    int t=tile(w,i);
    if(t==FOREST && rnd(w,3)==0)t=PLAIN;
    if((t==PLAIN || t==RUIN) && yield_at(w,i)>18 && !rnd(w,5))t=FARM;
    put(w,i,t,id);
}

static int free_id(const TideWorld *w){
    for(int i=1;i<=K;i++)if(!w->nation[i].area)return i;
    return 0;
}

static void settle(TideWorld *w,int id,int pos,int old){
    Nation *n=&w->nation[id];
    w->jobs[id-1]=(Activity){0};
    *n=(Nation){.area=1,.capital=pos,.towns=1,.strength=22};
    put(w,pos,VILLAGE,id);
    for(int y=pos/W-3;y<=pos/W+3;y++)for(int x=pos%W-3;x<=pos%W+3;x++){
        if(!valid(x,y))continue;
        int j=at(x,y);
        if(j==pos || distance2(j,pos)>10 || (owner(w,j) && owner(w,j)!=old))continue;
        if(old && w->nation[old].capital==j)continue;
        if(arable(tile(w,j)) || (old && settled(tile(w,j)))){
            claim(w,j,id);++n->area;
        }
    }
    if(w->year || old)report(w,old?REVOLT:NEW_NATION,pos,id,old);
}

bool civ_found(TideWorld *w,int pos){
    int id=free_id(w);
    if(!id || !arable(tile(w,pos)) || owner(w,pos))return false;
    settle(w,id,pos,0);
    return true;
}

static void colonize(TideWorld *w,int id){
    int best=-1,score=-100000;
    for(int i=0;i<N;i++){
        if(!arable(tile(w,i)) || owner(w,i))continue;
        int d=600;
        for(int k=1;k<=K;k++){
            if(!w->nation[k].area)continue;
            int near=distance2(i,w->nation[k].capital);
            if(near<d)d=near;
        }
        int s=yield_at(w,i)*4+d/3+(int)rnd(w,28);
        if(i%W<4 || i%W>=W-4 || i/W<5 || i/W>=H-4)s-=140;
        if(s>score){best=i;score=s;}
    }
    if(best>=0)settle(w,id,best,0);
}

void civ_init(TideWorld *w){
    for(int id=1;id<=4;id++)colonize(w,id);
}

static void lose(TideWorld *w,int id,int by){
    Nation *n=&w->nation[id];
    int cap=n->capital;
    for(int j=0;j<N;j++)if(owner(w,j)==id){
        int t=tile(w,j);
        if(!by && settled(t))t=RUIN;
        if(!by && t==FARM)t=PLAIN;
        put(w,j,t,by);
    }
    for(int k=1;k<=K;k++)if(w->nation[k].foe==id)w->nation[k].foe=0;
    w->jobs[id-1]=(Activity){0};
    *n=(Nation){0};
    if(by)report(w,CONQUEST,cap,by,id);
    else report(w,FALL,cap,id,0);
}

static void count(TideWorld *w){
    int towns[K+1]={0}, harvest[K+1]={0},land[K+1]={0},seat[K+1]={0};
    for(int i=0;i<N;i++){
        int id=owner(w,i),t=tile(w,i);
        if(!id)continue;
        land[id]++;
        if(t==FARM)harvest[id]+=4;
        if(settled(t)){towns[id]++;seat[id]=i;harvest[id]+=yield_at(w,i);}
    }
    for(int id=1;id<=K;id++){
        Nation *n=&w->nation[id];
        if(!n->area)continue;
        if(!towns[id]){lose(w,id,0);continue;}
        if(owner(w,n->capital)!=id || !settled(tile(w,n->capital))){
            n->capital=seat[id];report(w,CAPITAL,seat[id],id,0);
        }
        n->area=land[id];n->towns=towns[id];
        n->strength=harvest[id]/3+land[id]/3+10+era_power(w,id);
        if(n->age<65535)n->age++;
        if(n->cooldown)n->cooldown--;
    }
}

static const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
static int neighbor(int i,int a){
    int x=i%W+dx[a],y=i/W+dy[a];
    if(!valid(x,y))return -1;
    return at(x,y);
}

// Single-threaded bounded breadth first search. Only the touched cells need
// clearing. The last step of a military route may enter a foreign square.
int walk_path(const TideWorld *w,int id,int start,int end,uint16_t *path){
    static uint16_t queue[600];
    static uint8_t back[N];
    if((unsigned)start>=N || (unsigned)end>=N || !id || owner(w,start)!=id)return 0;
    int head=0,tail=1,length=0;
    queue[0]=start;
    back[start]=5;
    while(head<tail){
        int i=queue[head++];
        if(i==end){
            for(int j=i;;){
                if(length==PATH_CAP){length=0;break;}
                path[length++]=j;
                if(j==start)break;
                j=neighbor(j,back[j]-1);
            }
            for(int j=0;j<length/2;j++){
                uint16_t temp=path[j];path[j]=path[length-j-1];path[length-j-1]=temp;
            }
            break;
        }
        for(int a=0;a<4;a++){
            int j=neighbor(i,a);
            if(j<0 || back[j] || tail>=600)continue;
            int t=tile(w,j);
            if(t==RIVER){
                if(tile(w,i)==RIVER)continue;
            }else if((!settled(t) && !arable(t)) || (j!=end && owner(w,j)!=id))continue;
            back[j]=1+(a+2)%4;
            queue[tail++]=(uint16_t)j;
        }
    }
    for(int j=0;j<tail;j++)back[queue[j]]=0;
    return length;
}

// Civilian errands favour fields, then lumber. Vary the destination without
// touching the world's simulation RNG or consuming bytes in a legacy save.
int work_place(const TideWorld *w,int id,int town,unsigned cycle){
    int best=-1,score=-1;
    for(int y=town/W-4;y<=town/W+4;y++)for(int x=town%W-4;x<=town%W+4;x++){
        if(!valid(x,y))continue;
        int j=at(x,y),d=distance2(town,j),t=tile(w,j);
        if(owner(w,j)!=id || d<4 || d>22 || !arable(t))continue;
        unsigned mix=(cycle*11939u+(unsigned)j*541u)*(0x809bd1u+(unsigned)town);
        int value=(int)((mix>>12)%30u)+d+(t==FOREST?16:t==FARM?20:0);
        if(value>score){best=j;score=value;}
    }
    return best;
}

static void stop_war(TideWorld *w,int id){
    w->nation[id].foe=0;
    w->jobs[id-1].march=0;
    w->nation[id].cooldown=10;
}

// Muster behind the border. A route is required on both banks before a
// clash may start. A tiny defending enclave can defend from its own town.
static int staging(const TideWorld *w,int id,int target){
    int best=-1,score=-1000;
    for(int v=-5;v<=5;v++)for(int u=-5;u<=5;u++){
        int x=target%W+u,y=target/W+v;
        if(!valid(x,y))continue;
        int i=at(x,y),d=u*u+v*v;
        if(owner(w,i)!=id || d>26)continue;
        int value=d>16?32-d:d;
        if(settled(tile(w,i)))value+=5;
        if(value<=score)continue;
        uint16_t path[PATH_CAP];
        int len=walk_path(w,id,i,target,path);
        if(len && len<=10){best=i;score=value;}
    }
    return best;
}

static bool mobilize(TideWorld *w,int id,int target){
    Nation *n=&w->nation[id];
    int foe=owner(w,target);
    if(!foe || foe==id || !w->nation[foe].area)return false;
    int start=staging(w,id,target),guard=staging(w,foe,target);
    if(start<0 || guard<0)return false;
    Activity *a=&w->jobs[id-1];
    a->muster=start;a->guard=guard;a->march=1;
    n->target=target;n->foe=foe;
    return true;
}

void civ_reconcile(TideWorld *w){
    uint16_t path[PATH_CAP];
    for(int id=1;id<=K;id++){
        Nation *n=&w->nation[id];
        Activity *a=&w->jobs[id-1];
        if(!n->area){*a=(Activity){0};continue;}
        if(a->work && (owner(w,a->site)!=id || owner(w,a->source)!=id ||
            (!arable(tile(w,a->site)) && tile(w,a->site)!=VILLAGE) ||
            !walk_path(w,id,a->source,a->site,path)))a->work=0;
        if(!n->foe){a->march=0;continue;}
        if(!a->march){
            // A campaign from an earlier save had a target but no march timer.
            if(owner(w,n->target)!=n->foe || !mobilize(w,id,n->target))stop_war(w,id);
        }else if(!w->nation[n->foe].area || owner(w,n->target)!=n->foe ||
                 !walk_path(w,id,a->muster,n->target,path) ||
                 !walk_path(w,n->foe,a->guard,n->target,path)){
            stop_war(w,id);
        }
    }
}

static void start_work(TideWorld *w,int id,int site,int source){
    uint16_t path[PATH_CAP];
    if(source<0 || source==site || !walk_path(w,id,source,site,path))return;
    Activity *a=&w->jobs[id-1];
    a->source=source;a->site=site;a->work=1;
    report(w,BREAK_GROUND,site,id,0);
}

// Grow coherent regions. Rivers can be crossed, but mountain ranges and
// open ocean separate settlements. Rank four sites in one pass for the C3.
static void frontier(TideWorld *w){
    int choice[K+1][4]={{0}}, best[K+1][4]={{0}},contact[K+1]={0};
    for(int i=0;i<N;i++){
        int id=owner(w,i);
        if(!id)continue;
        for(int a=0;a<4;a++){
            int j=neighbor(i,a);
            if(j>=0 && tile(w,j)==RIVER)j=neighbor(j,a);
            if(j<0 || owner(w,j)==id)continue;
            if(owner(w,j)){contact[id]=j+1;continue;}
            if(!arable(tile(w,j)))continue;
            int near=0;
            for(int b=0;b<4;b++){
                int k=neighbor(j,b);
                if(k>=0 && owner(w,k)==id)near++;
            }
            int value=1000+near*18+yield_at(w,j)+(int)rnd(w,62)-distance2(w->nation[id].capital,j)/4;
            if(value<=best[id][3])continue;
            int k=0;
            while(k<4 && choice[id][k]!=j+1)++k;
            if(k<4)continue;
            k=3;
            while(k>0 && best[id][k-1]<value){
                best[id][k]=best[id][k-1];
                choice[id][k]=choice[id][k-1];
                --k;
            }
            choice[id][k]=j+1;
            best[id][k]=value;
        }
    }
    for(int id=1;id<=K;id++){
        Nation *n=&w->nation[id];
        if(!n->area)continue;
        int limit=n->area<180 || n->towns>2?4:2;
        for(int k=0;k<limit;k++){
            int j=choice[id][k]-1;
            if(j>=0 && !owner(w,j))claim(w,j,id);
        }
        if(contact[id] && !n->foe && !n->cooldown && n->age>=12 && !rnd(w,6)){
            int target=contact[id]-1,foe=owner(w,target);
            if(!foe || id==foe || w->nation[foe].age<10)continue;
            if(w->nation[foe].foe==id || !mobilize(w,id,target))continue;
            report(w,WAR,target,id,foe);
        }
    }
}

static void campaign(TideWorld *w,int id){
    Nation *n=&w->nation[id];
    if(!n->foe)return;
    Activity *a=&w->jobs[id-1];
    int foe=n->foe;
    const Nation *enemy=&w->nation[foe];
    int target=n->target;
    if(!enemy->area || owner(w,target)!=foe){stop_war(w,id);return;}
    if(a->march==WITHDRAW){stop_war(w,id);return;}
    if(a->march==RESOLVE){a->march=WITHDRAW;return;}
    if(a->march<RESOLVE-1){++a->march;return;}
    // No capture before both sides have arrived and traded blows.
    if(rnd(w,n->strength+enemy->strength+1)>=n->strength+enemy->strength/6){
        a->march=RESOLVE;
        report(w,REPEL,target,foe,id);
        return;
    }
    if(distance2(target,enemy->capital)<=5 || enemy->area<20){
        lose(w,foe,id);
        stop_war(w,id);
        return;
    }
    for(int i=0;i<N;i++)if(owner(w,i)==foe && distance2(i,target)<=9 && i!=enemy->capital){
        if(settled(tile(w,i)) && rnd(w,2)==0)put(w,i,RUIN,0);
        else put(w,i,tile(w,i),id);
    }
    report(w,ADVANCE,target,id,foe);
    int pos=-1,best=10000;
    for(int i=0;i<N;i++)if(owner(w,i)==foe && distance2(i,target)<=23){
        int d=distance2(i,enemy->capital);
        if(d<best){best=d;pos=i;}
    }
    if(pos<0 || !rnd(w,5) || !mobilize(w,id,pos))stop_war(w,id);
}

static void develop(TideWorld *w,int id){
    Nation *n=&w->nation[id];
    Activity *a=&w->jobs[id-1];
    if(a->work){
        if(a->work<WORK_YEARS){++a->work;return;}
        bool upgrade=tile(w,a->site)==VILLAGE;
        put(w,a->site,upgrade?CITY:VILLAGE,id);
        report(w,upgrade?CAPITAL:NEW_TOWN,a->site,id,0);
        a->work=0;
        return;
    }
    if(n->age>=id && tile(w,n->capital)==VILLAGE){
        start_work(w,id,n->capital,work_place(w,id,n->capital,w->year/4));
        if(a->work)return;
    }
    if((w->year+id)%4!=0)return;
    int candidate=-1,source=-1,quality=-1;
    int cities[48],total=0;
    for(int i=0;i<N;i++)if(owner(w,i)==id && settled(tile(w,i))){
        if(i!=n->capital && yield_at(w,i)<11 && !rnd(w,2)){
            put(w,i,RUIN,0);
            continue;
        }
        if(total<48)cities[total++]=i;
        if(i!=n->capital && tile(w,i)==VILLAGE && yield_at(w,i)>18 && !rnd(w,4)){
            start_work(w,id,i,work_place(w,id,i,w->year/4));
            if(a->work)return;
        }
    }
    if(n->towns>=1+n->area/54)return;
    for(int i=0;i<N;i++){
        if(owner(w,i)!=id || !arable(tile(w,i)))continue;
        int d=500,nearest=-1;
        for(int j=0;j<total;j++){
            int u=distance2(i,cities[j]);
            if(u<d){d=u;nearest=cities[j];}
        }
        if(d<26 || d>144)continue;
        int score=yield_at(w,i)+(int)rnd(w,10);
        if(score>quality){
            uint16_t path[PATH_CAP];
            if(walk_path(w,id,nearest,i,path)){
                quality=score;candidate=i;source=nearest;
            }
        }
    }
    if(candidate>=0)start_work(w,id,candidate,source);
}

static void splinter(TideWorld *w){
    int free=free_id(w);
    if(!free)return;
    int best=0,pos=-1;
    for(int i=0;i<N;i++){
        int id=owner(w,i);
        if(!id || !settled(tile(w,i)))continue;
        const Nation *n=&w->nation[id];
        if(n->age<30 || (n->area<120 && (n->area<85 || w->era.court[id].unrest<40)) || i==n->capital)continue;
        int score=distance2(i,n->capital)+n->area/2+w->era.court[id].unrest;
        if(score>best){best=score;pos=i;}
    }
    if(pos>=0)settle(w,free,pos,owner(w,pos));
}

void civ_step(TideWorld *w){
    count(w);
    civ_reconcile(w);
    int active=0;
    for(int id=1;id<=K;id++){
        if(w->nation[id].area){active++;develop(w,id);}
    }
    if(active<3)colonize(w,free_id(w));
    for(int id=1;id<=K;id++)campaign(w,id);
    frontier(w);
    if(w->year%34==7)splinter(w);
    civ_reconcile(w);
}
