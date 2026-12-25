#include "tide_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int seen[ERA_EVENT_END];

static void inspect(const TideWorld *w){
    assert(era_valid(w));
    for(int i=0;i<LOG_SIZE && (unsigned)i<w->reports;i++){
        const Report *r=&w->log[i];
        if(r->type<ERA_CASTLE)continue;
        assert(r->type<ERA_EVENT_END && *era_title(r->type));
        assert(r->a && r->a<=K && r->b<=K && r->pos<N);
        ++seen[r->type];
    }
    for(int i=1;i<=K;i++){
        const Court *c=&w->era.court[i];
        if(!w->nation[i].area)continue;
        assert(*era_king(c->king) && *era_stage(c->stage));
        if(c->port<N){
            assert(owner(w,c->port)==i);
            assert(c->berth<N && tile(w,c->berth)==SEA);
        }
    }
    for(int i=0;i<SEA_LANES;i++){
        const SeaLane *s=&w->era.lane[i];
        if(!s->length){assert(era_ship(w,i,false)==-1);continue;}
        int p=w->era.court[s->from].berth;
        for(int j=0;j<=s->length;j++){
            assert((unsigned)p<N && tile(w,p)==SEA);
            if(j==s->step)assert(p==era_ship(w,i,false));
            if(j==era_leg_end(s))assert(p==era_ship(w,i,true));
            if(j==s->length)break;
            int n=era_course(s,p,j);
            assert(((n==p+1 || n==p-1) && p/W==n/W) || n==p+W || n==p-W);
            p=n;
        }
        assert(p==w->era.court[s->to].berth);
    }
}

static void islands(TideWorld *w){
    memset(w,0,sizeof *w);
    w->seed=w->rng=715;
    for(int id=1;id<=2;id++){
        int pos=at(id==1?7:39,20);
        w->nation[id]=(Nation){.age=3,.area=2,.towns=1,.capital=pos};
        put(w,pos,CITY,id);put(w,pos+W,PLAIN,id);
        w->height[pos]=w->height[pos+W]=110;
    }
    // A peninsula crosses the straight line between the ports.
    for(int y=13;y<29;y++){
        put(w,at(23,y),MOUNTAIN,0);w->height[at(23,y)]=220;
    }
    era_init(w);
    w->year=3;
    era_step(w);
    assert(w->era.ports==2 && w->era.routes==1);
    inspect(w);
}

static void check_trade(void){
    TideWorld w;
    islands(&w);
    SeaLane *s=&w.era.lane[0];
    assert(s->length>32);
    int from=s->from,to=s->to;
    int start=era_ship(&w,0,false),next=era_ship(&w,0,true);
    assert(start!=next);
    s->pirate=3;
    ++w.year;era_step(&w);
    assert(era_ship(&w,0,false)==next && s->loot && w.era.raids==1);
    while(!s->landed && w.year<30){
        ++w.year;era_step(&w);inspect(&w);
    }
    assert(s->landed && s->back && w.era.trades==1);
    assert(w.era.court[from].gold && w.era.court[to].gold);
    assert(w.era.court[to].arrivals==1);
    assert(era_ship(&w,0,false)==w.era.court[to].berth);
    ++w.year;era_step(&w);
    assert(!s->landed && era_leg_end(s)<s->step);
    // Replaying the same crossing without the stolen cargo yields more.
    TideWorld full=w,raided=w;
    full.era.lane[0].step=raided.era.lane[0].step=1;
    raided.era.lane[0].loot=1;
    ++full.year;era_step(&full);
    ++raided.year;era_step(&raided);
    assert(full.era.court[to].gold>raided.era.court[to].gold);
    assert(full.era.court[from].gold>raided.era.court[from].gold);
    w.nation[from].foe=to;
    era_reconcile(&w);
    assert(!w.era.routes && era_ship(&w,0,false)<0);
    islands(&w);
    s->step=s->length/2;
    assert(world_apply(&w,ERUPT,era_ship(&w,0,false)));
    assert(!w.era.routes && !w.era.trades);
    inspect(&w);
}

static void check_history(void){
    TideWorld w;
    islands(&w);
    Court *c=&w.era.court[1];
    int old=c->king;
    c->term=21;c->reign=20;c->knowledge=31;
    ++w.year;era_step(&w);
    assert(c->king!=old && c->generation==2 && c->dynasty==1);
    assert(c->stage==ERA_FORTS && c->reign==0);
    c->knowledge=164;c->unrest=95;c->reign=10;c->gold=40;
    ++w.year;era_step(&w);
    assert(c->stage==ERA_INDUSTRY && c->dynasty==2 && c->generation==1);
    assert(w.era.coups==1 && c->gold==20 && c->unrest<40);
    int power=era_power(&w,1);
    c->gold=0;
    assert(era_power(&w,1)<power);
    Resident ruler={.family=2,.generation=21};
    c->king=128+16*ruler.family+(ruler.generation-1)%16;
    c->reign=c->term;
    ++w.year;era_step(&w);
    assert(!strcmp(era_king(c->king),life_name(&ruler)));
    era_abdicate(&w,1);
    assert(c->king<128 && c->generation==2);
    // A new kingdom recovers an older country's buried settlement.
    int site=w.nation[1].capital+1;
    put(&w,site,VILLAGE,2);
    w.year=8;era_step(&w);
    put(&w,site,RUIN,0);
    w.year=10;era_step(&w);
    assert(w.era.ruins==1 && !w.era.discoveries);
    w.year=18;era_step(&w);
    assert(w.era.ruins==1 && !w.era.discoveries);
    unsigned before=c->gold;
    w.year=20;era_step(&w);
    assert(!w.era.ruins && w.era.discoveries==1 && c->gold>=before+5);
    int found=0;
    for(int i=0;i<RUIN_SITES;i++){
        const RuinSite *r=&w.era.ruin[i];
        if(r->pos==site && r->founder==2 && r->finder==1)found++;
    }
    assert(found==1);
    inspect(&w);
}

static void check_corrupt(void){
    TideWorld w;
    islands(&w);
    TideWorld bad=w;
    bad.era.lane[0].from=K+1;
    assert(!era_valid(&bad));
    bad=w;bad.era.lane[0].length=SEA_STEPS+1;
    assert(!era_valid(&bad));
    bad=w;bad.era.court[1].berth=N;
    assert(!era_valid(&bad));
    bad=w;bad.era.court[1].king=255;
    assert(!era_valid(&bad));
    bad=w;bad.era.ruin[0].pos=N;
    assert(!era_valid(&bad));
    bad=w;bad.era.court[1].stage=ERA_STAGES;
    assert(!era_valid(&bad));
}

int main(void){
    check_trade();check_history();check_corrupt();
    memset(seen,0,sizeof seen);
    int maximum=0;
    for(int seed=1;seed<=4;seed++){
        TideWorld w;
        world_init(&w,715u*seed);inspect(&w);
        for(int y=1;y<=700;y++){
            world_step(&w);inspect(&w);
            if(seed==1 && y==120){
                assert(w.era.trades && w.era.raids && seen[ERA_CASTLE] && seen[ERA_STEAM]);
            }
            if(w.era.routes>maximum)maximum=w.era.routes;
            if(seed>1 && y%23==0){
                world_apply(&w,(y/23)%ACTION_COUNT,(y*179+seed)%N);inspect(&w);
            }
            if(y%67==0){
                TideWorld a=w,b=w;
                world_step(&a);
                world_step(&b);
                assert(!memcmp(&a,&b,sizeof a));
            }
        }
    }
    assert(maximum>=2);
    for(int i=ERA_CASTLE;i<ERA_EVENT_END;i++)assert(seen[i]);
    printf("Courts, archaeology and shipping: PASS (2800 years, peak %d routes)\n",maximum);
    return 0;
}
