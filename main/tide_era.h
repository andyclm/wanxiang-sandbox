// Included by tide_model.h after the TideWorld forward declaration.
#pragma once

enum { ERA_CASTLE = 19, ERA_STEAM, ERA_HEIR, ERA_COUP, ERA_RUIN, ERA_RELIC,
       ERA_PORT, ERA_ROUTE, ERA_TRADE, ERA_PIRATE, ERA_EVENT_END };
enum { ERA_HUTS, ERA_FORTS, ERA_INDUSTRY, ERA_STAGES };
enum { SEA_LANES = 4, SEA_STEPS = 128, RUIN_SITES = 12, ERA_TOWNS = 48 };

typedef struct {
    uint16_t capital, dynasty, generation, gold, knowledge;
    uint16_t port, berth; // Owned shore and adjacent sea cell. N means no port.
    uint8_t stage, king, reign, term, unrest, arrivals;
} Court;

typedef struct {
    uint8_t from, to, length, step; // length==0 if idle. step in [0,length].
    uint8_t back, pirate, loot, landed;
    uint8_t path[SEA_STEPS / 4]; // Four 2-bit cardinal directions per byte.
} SeaLane;

typedef struct {
    uint32_t year;
    uint16_t pos;
    uint8_t founder, finder; // 0 founder is unused, 0 finder is still unexplored.
} RuinSite;

typedef struct {
    Court court[K+1];
    SeaLane lane[SEA_LANES];
    RuinSite ruin[RUIN_SITES];
    uint32_t trades, raids, discoveries, coups;
    uint16_t towns[ERA_TOWNS]; // Last census, owner in high 4 bits and position in low 12.
    uint8_t ports, routes, ruins; // Active ports, lanes and unexplored ruins.
    uint8_t harbors; // Bit mask of nations that have built their first port.
} EraState;

void era_abdicate(TideWorld *w, int id);
void era_init(TideWorld *w);
void era_step(TideWorld *w);
void era_reconcile(TideWorld *w);
bool era_valid(const TideWorld *w);
int era_power(const TideWorld *w, int id);
const char *era_title(int type);
const char *era_stage(int stage);
const char *era_king(int king);
// Map cells at which this year's voyage starts and ends (negative when idle).
int era_ship(const TideWorld *w, int lane, bool next);
int era_leg_end(const SeaLane *lane);
int era_course(const SeaLane *lane, int pos, int step);
