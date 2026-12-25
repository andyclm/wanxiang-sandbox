#include "tide_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void periods(void){
    TideWorld w={0};
    assert(wild_light(&w,0)==WILD_DAY && wild_season(&w)==SPRING);
    for(int i=0;i<4;i++){
        w.year=i*SEASON_YEARS;
        assert(wild_season(&w)==i);
    }
    w.year=4*SEASON_YEARS;assert(wild_season(&w)==SPRING);
    w.year=9;assert(wild_light(&w,799)==WILD_DAY);
    w.year=10;assert(wild_light(&w,0)==WILD_DUSK);
    w.year=14;assert(wild_light(&w,0)==WILD_NIGHT);
    w.year=20;assert(wild_light(&w,0)==WILD_DAWN);
    w.year=LIGHT_YEARS;assert(wild_light(&w,0)==WILD_DAY);
}

static void pasture(void){
    TideWorld w={.year=1};
    put(&w,0,PLAIN,0);
    w.wild.animal[0]=(Animal){0,0,COW,5,2,0};
    wild_step(&w);
    assert(w.wild.bites==1 && (w.wild.animal[0].flags&GRAZING));
    for(w.year=2;w.year<=6;w.year++)wild_step(&w);
    assert(w.wild.bites==1);
    wild_step(&w);
    assert(w.wild.bites==2 && wild_valid(&w));
    put(&w,0,SEA,0);wild_reconcile(&w);
    assert(wild_count(&w,COW)==0 && wild_valid(&w));

    w.year=48;
    w.nation[1]=(Nation){.area=45,.age=22,.capital=at(5,5)};
    put(&w,0,FARM,1);
    w.wild.animal[0]=(Animal){0,0,SHEEP,6,2,0};
    wild_step(&w);
    assert(wild_ranches(&w)==1 && w.wild.animal[0].flags&FED);
    put(&w,0,FARM,2);wild_reconcile(&w);
    assert(!wild_ranches(&w) && wild_valid(&w));
}

static void hunting(void){
    TideWorld w={.year=1};
    // Three habitable cells keep this pack in contact with its prey.
    put(&w,0,PLAIN,0);put(&w,1,FOREST,0);put(&w,W,FOREST,0);
    w.wild.animal[0]=(Animal){0,0,SHEEP,8,2,0};
    w.wild.animal[1]=(Animal){1,1,WOLF,7,4,0};
    w.wild.animal[2]=(Animal){W,W,WOLF,6,7,0};
    wild_step(&w);
    assert(w.wild.hunted==1 && !wild_count(&w,SHEEP));
    assert(!w.wild.animal[1].hunger && !w.wild.animal[2].hunger && wild_valid(&w));
    w.wild.animal[2].from=N;assert(!wild_valid(&w));
    w.wild.animal[2].from=W;w.wild.animal[1].kind=4;assert(!wild_valid(&w));
    w.wild.animal[1].kind=WOLF;w.wild.grazed[0]=N+1;assert(!wild_valid(&w));
    w.wild.grazed[0]=0;w.wild.ranch[0]=N+1;assert(!wild_valid(&w));
}

static void long_run(void){
    TideWorld w={.seed=715,.rng=715};
    for(int i=0;i<N;i++)put(&w,i,(i%7)?PLAIN:FOREST,0);
    wild_init(&w);
    assert(wild_valid(&w) && wild_count(&w,SHEEP) && wild_count(&w,COW) && wild_count(&w,WOLF));
    TideWorld replay=w;
    for(int y=1;y<=800;y++){
        replay.year=w.year=y;
        wild_step(&w);wild_step(&replay);
        assert(wild_valid(&w) && !memcmp(&w,&replay,sizeof w));
        assert(w.rng==715);
    }
    assert(w.wild.born && w.wild.hunted && w.wild.bites);
    printf("Tide wildlife: PASS (%u births, %u hunts, %u grazings in 800 years)\n",
           (unsigned)w.wild.born,(unsigned)w.wild.hunted,(unsigned)w.wild.bites);
}

int main(void){
    periods();
    pasture();
    hunting();
    long_run();
    return 0;
}
