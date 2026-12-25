#pragma once
// Included by tide_model.h after the TideWorld declaration.
enum { SPRING, SUMMER, AUTUMN, WINTER, SEASON_YEARS=16 };
enum { WILD_DAY, WILD_DUSK, WILD_NIGHT, WILD_DAWN, LIGHT_YEARS=24 };
enum { COW=1, SHEEP, WOLF, ANIMAL_CAP=28, GRAZED_CAP=48 };
enum { FACING_LEFT=1, GRAZING=2, CHASING=4, FLEEING=8, FED=16 };
typedef struct {
    uint16_t pos, from;
    uint8_t kind, age, hunger, flags;
} Animal;
typedef struct {
    Animal animal[ANIMAL_CAP];
    uint16_t grazed[GRAZED_CAP]; // positions + 1, grouped by year for grass regrowth
    uint16_t ranch[K];           // one pasture per nation, also position + 1
    uint32_t born, hunted, bites;
} WildState;

void wild_init(TideWorld *w);
void wild_step(TideWorld *w);
void wild_reconcile(TideWorld *w);
bool wild_valid(const TideWorld *w);
int wild_season(const TideWorld *w);
int wild_light(const TideWorld *w, unsigned part);
int wild_count(const TideWorld *w, int kind);
int wild_ranches(const TideWorld *w);
