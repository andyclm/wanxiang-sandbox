#include "tide_model.h"

static int priority(int event) {
    switch(event){
    case CONQUEST: case FALL: case ERA_RELIC: return 6;
    case REVOLT: case NEW_NATION: case ERA_STEAM: case ERA_COUP: return 5;
    case ERA_CASTLE: case ERA_ROUTE: case ERA_PIRATE: case BURST: case WAR: return 4;
    case NEW_TOWN: case CAPITAL: case ERA_PORT: case ERA_TRADE: return 3;
    case BEGIN: return 0;
    default:return 1;
    }
}

void report(TideWorld *w, int type, int pos, int a, int b)
{
    for (int j = LOG_SIZE - 1; j > 0; --j) w->log[j] = w->log[j-1];
    w->log[0] = (Report){ w->year, (uint16_t)pos, (uint8_t)type, (uint8_t)a, (uint8_t)b, {0} };
    Gazette *d=&w->news[0];
    if(type==NEW_TOWN || type==CAPITAL)d->builds++;
    if(type==WAR)d->wars++;
    if(type==FALL || type==CONQUEST)d->falls++;
    if(type==ERA_TRADE)d->trades++;
    if(type==BURN || type==BURST || type==DROUGHT || type==TIDE_UP)d->calamities++;
    if(priority(type)>=priority(d->headline.type))d->headline=w->log[0];
    if (w->reports < UINT32_MAX) ++w->reports;
}

void world_upgrade(TideWorld *w)
{
    w->news[0].start=w->year;
    era_init(w);
    wild_init(w);
    life_init(w);
}

void world_init(TideWorld *w, uint32_t seed)
{
    __builtin_memset(w, 0, sizeof *w);
    w->seed = w->rng = seed ? seed : 1u;
    land_init(w);
    civ_init(w);
    world_upgrade(w);
    report(w, BEGIN, at(W/2,H/2), 0, 0);
}

void world_step(TideWorld *w)
{
    ++w->year;
    if(w->year-w->news[0].start>=10){
        w->news[1]=w->news[0];
        w->news[0]=(Gazette){.start=w->year};
    }
    land_step(w);
    civ_step(w);
    era_step(w);
    wild_step(w);
    life_step(w);
    for(int i=0;i<LIFE_COUNT;i++)
        for(int j=0;j<LIFE_DEPTH;j++){
            const Resident *p=&w->life.family[i][j];
            if(p->generation && !p->age && !p->dead)w->news[0].births++;
        }
}

bool world_apply(TideWorld *w, int action, int pos)
{
    if ((unsigned)pos >= N || (unsigned)action >= ACTION_COUNT) return false;
    uint32_t before = w->reports;
    if (action == FOUND) {
        if (!civ_found(w,pos)) return false;
        civ_reconcile(w);era_reconcile(w);wild_reconcile(w);
        return true;
    }
    land_apply(w, action, pos);
    civ_reconcile(w);era_reconcile(w);wild_reconcile(w);
    return w->reports != before;
}
