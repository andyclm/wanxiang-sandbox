#include "tide_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int seen[EVENT_COUNT];
static void inspect(const TideWorld *w){
    assert(w->seed && w->rng && w->reports);
    for(int i=0;i<N;i++){
        assert(tile(w,i)<TILE_COUNT && owner(w,i)<=K);
        if(tile(w,i)==SEA)assert(!owner(w,i));
    }
    for(int j=0;j<LOG_SIZE && (uint32_t)j<w->reports;j++){
        const Report *r=&w->log[j];
        assert(r->type<EVENT_COUNT && r->year<=w->year && r->a<=K && r->b<=K && r->pos<N);
        ++seen[r->type];
    }
    for(int id=1;id<=K;id++){
        const Nation *s=&w->nation[id];
        const Activity *a=&w->jobs[id-1];
        assert(s->area<=N && s->towns<=N);
        if(s->area)assert(s->capital<N);
        assert(a->work<=WORK_YEARS && a->march<=WITHDRAW);
        if(a->work){
            assert(a->site<N && a->source<N && s->area);
            assert(owner(w,a->site)==id && owner(w,a->source)==id);
        }
        assert((s->foe!=0)==(a->march!=0));
        if(s->foe){
            assert(s->foe<=K && s->target<N && a->muster<N && a->guard<N);
            assert(owner(w,a->muster)==id && owner(w,a->guard)==s->foe);
            assert(owner(w,s->target)==s->foe);
        }
    }
}

static void check_activity(void){
    TideWorld w={0};
    uint16_t path[PATH_CAP];
    put(&w,0,CITY,1);put(&w,2,FARM,1);
    assert(!walk_path(&w,1,0,2,path));
    put(&w,1,RIVER,0);
    assert(walk_path(&w,1,0,2,path)==3 && path[0]==0 && path[1]==1 && path[2]==2);
    put(&w,1,FIRE,0);assert(!walk_path(&w,1,0,2,path));
    world_init(&w,715);
    int cap=w.nation[1].capital;
    for(int t=1;t<=WORK_YEARS;t++){
        world_step(&w);
        assert(w.jobs[0].work==t && tile(&w,cap)==VILLAGE);
    }
    TideWorld disaster=w;
    assert(world_apply(&disaster,ERUPT,cap));
    assert(!disaster.jobs[0].work);
    world_step(&disaster);assert(tile(&disaster,cap)!=CITY);
    world_step(&w);assert(!w.jobs[0].work && tile(&w,cap)==CITY);
    int army=0;
    while(!army && w.year<150){
        world_step(&w);
        for(int i=1;i<=K;i++)if(w.jobs[i-1].march==1){army=i;break;}
    }
    assert(army);
    int target=w.nation[army].target,foe=w.nation[army].foe;
    disaster=w;assert(world_apply(&disaster,ERUPT,target));
    assert(!disaster.jobs[army-1].march && !disaster.nation[army].foe);
    // On this seed a revolt captures the assembly point of the first army.
    // It must break off instead of attacking through lost territory.
    int camp=w.jobs[army-1].muster;
    world_step(&w);assert(w.jobs[army-1].march==2);
    world_step(&w);
    assert(owner(&w,camp)!=army && owner(&w,target)==foe);
    assert(!w.jobs[army-1].march && !w.nation[army].foe);
    assert(w.log[0].type==REVOLT && w.log[0].b==army);
    army=0;
    while(!army && w.year<150){
        world_step(&w);
        for(int i=1;i<=K;i++)if(w.jobs[i-1].march==1){army=i;break;}
    }
    assert(army);
    target=w.nation[army].target;foe=w.nation[army].foe;
    for(int t=1;t<RESOLVE;t++){
        assert(w.jobs[army-1].march==t && owner(&w,target)==foe);
        world_step(&w);
    }
    assert(owner(&w,target)==army || w.jobs[army-1].march==RESOLVE);
}

int main(void){
    check_activity();
    TideWorld actual,expect;
    world_init(&actual,715);world_init(&expect,715);
    assert(!memcmp(&actual,&expect,sizeof actual));
    assert(!world_apply(&actual,-1,0) && !world_apply(&actual,0,N));
    for(int i=0;i<100;i++){
        world_step(&actual);world_step(&expect);
        assert(!memcmp(&actual,&expect,sizeof actual));
    }
    int changes=0, borders=0;
    world_init(&expect,715);
    for(int i=0;i<N;i++){
        if(actual.height[i]!=expect.height[i])changes++;
        if(owner(&actual,i)!=owner(&expect,i))borders++;
    }
    assert(changes>0 && borders>100);
    for(int seed=0;seed<8;seed++){
        world_init(&actual,seed*715u);inspect(&actual);
        for(int yr=1;yr<=800;yr++){
            world_step(&actual);inspect(&actual);assert(actual.year==(unsigned)yr);
            if(seed%2==1 && yr%29==0){
                world_apply(&actual,yr%ACTION_COUNT,(yr*181+seed*79)%N);
                inspect(&actual);
            }
        }
    }
    for(int i=0;i<EVENT_COUNT;i++)if(!seen[i])printf("No report in sample for event %d\n",i);
    assert(seen[NEW_TOWN] && seen[WAR] && seen[REVOLT] && seen[CONQUEST]);
    assert(seen[BREAK_GROUND] && seen[ADVANCE] && seen[REPEL]);
    assert(seen[DELTA] && seen[BURST] && seen[BURN]);
    printf("Atlas simulation: PASS (6400 years, %d altered elevations and %d changed owners in first century)\n",changes,borders);
    return 0;
}
