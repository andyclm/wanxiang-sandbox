#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { W = 48, H = 56, N = W*H, SEA_LEVEL = 88, K = 6, LOG_SIZE = 12 };
enum { SEA, PLAIN, FOREST, MOUNTAIN, RIVER, FARM, VILLAGE, CITY, RUIN, FIRE, LAVA, ASH, DRY, VOLCANO, TILE_COUNT };
enum { RAIN, PLANT, ERUPT, FLOOD, IGNITE, FOUND, ACTION_COUNT };
enum { BEGIN, GREEN, BURN, BURST, DELTA, DROUGHT, TIDE_UP, TIDE_DOWN, RECOVER,
       NEW_NATION, NEW_TOWN, CAPITAL, WAR, CONQUEST, REVOLT, FALL,
       BREAK_GROUND, ADVANCE, REPEL, ORIGINAL_EVENTS };
enum { WORK_YEARS=6, CLASH=4, RESOLVE=7, WITHDRAW=8, PATH_CAP=24 };
typedef struct {
    uint32_t year;
    uint16_t pos;
    uint8_t type, a, b; // a,b: nation ids; 0 when unused. a conquers b, a breaks away from b
    uint8_t reserved[3];
} Report;
typedef struct {
    uint16_t capital, age, area, towns;
    uint16_t target, foe, strength, cooldown;
} Nation;
// Previously reserved save bytes. A zero phase means idle, including legacy saves.
typedef struct {
    uint16_t site, source, muster, guard;
    uint8_t work, march;
} Activity;
typedef struct TideWorld TideWorld;
#include "tide_life.h"
#include "tide_era.h"
#include "tide_wild.h"
enum { EVENT_COUNT = ERA_EVENT_END };
typedef struct {
    uint32_t start;
    uint16_t builds, wars, falls, trades, births, calamities;
    Report headline;
} Gazette;
struct TideWorld {
    uint32_t seed, rng, year;
    uint8_t height[N], cell[N];
    Nation nation[K+1];  // 1..6; area==0 for inactive
    Report log[LOG_SIZE]; // newest first
    uint32_t reports;
    uint32_t land_state[16]; // available for terrain simulation
    Activity jobs[K];
    uint32_t reserved;
    // Version 1 ends immediately above. Never relocate that prefix.
    LifeState life;
    EraState era;
    WildState wild;
    Gazette news[2];
};
void world_upgrade(TideWorld *w);

static inline int tile(const TideWorld *w,int i) { return w->cell[i] & 31; }
static inline int owner(const TideWorld *w,int i) { return w->cell[i] >> 5; }
static inline void put(TideWorld *w,int i,int t,int id) { w->cell[i] = t | (id << 5); }
static inline bool valid(int x,int y) { return (unsigned)x < W && (unsigned)y < H; }
static inline int at(int x,int y) { return y*W+x; }
static inline uint32_t rnd(TideWorld *w,uint32_t n) {
    uint32_t s = w->rng; s ^= s<<13; s ^= s>>17; s ^= s<<5; w->rng = s;
    return s % n;
}
void report(TideWorld *w, int type, int pos, int a, int b);
void land_init(TideWorld *w);
void land_step(TideWorld *w);
void land_apply(TideWorld *w, int action, int pos);
void civ_init(TideWorld *w);
void civ_step(TideWorld *w);
void civ_reconcile(TideWorld *w);
int walk_path(const TideWorld *w, int id, int start, int end, uint16_t *path);
int work_place(const TideWorld *w, int id, int town, unsigned cycle);
bool civ_found(TideWorld *w, int pos);
void world_init(TideWorld *w, uint32_t seed);
void world_step(TideWorld *w);
bool world_apply(TideWorld *w, int action, int pos);
