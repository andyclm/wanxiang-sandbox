#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct TideWorld TideWorld;

enum { LIFE_COUNT = 6, LIFE_DEPTH = 4, LIFE_LOG = 10 };
enum {
    LIFE_INFANT, LIFE_CHILD, LIFE_FARMER, LIFE_WOODCUTTER, LIFE_BUILDER,
    LIFE_SOLDIER, LIFE_OFFICER, LIFE_GENERAL, LIFE_RULER, LIFE_ELDER, LIFE_ROLES
};
enum {
    LIFE_NURSE, LIFE_PLAY, LIFE_LEARN, LIFE_TILL, LIFE_CHOP, LIFE_BUILD,
    LIFE_WED, LIFE_RAISE, LIFE_DRILL, LIFE_PATROL, LIFE_MARCH, LIFE_FIGHT,
    LIFE_GOVERN, LIFE_RETIRE, LIFE_FLEE, LIFE_REST, LIFE_FALLEN, LIFE_DIED, LIFE_ACTS
};
enum {
    LIFE_BIRTH, LIFE_SCHOOL, LIFE_HARVEST, LIFE_LUMBER, LIFE_HOUSE,
    LIFE_MARRIAGE, LIFE_SON, LIFE_DAUGHTER, LIFE_ENLIST, LIFE_SKIRMISH,
    LIFE_PROMOTION, LIFE_COMMAND, LIFE_FOUNDED, LIFE_MOVED, LIFE_LOST,
    LIFE_RETIRED, LIFE_KILLED, LIFE_OLD_AGE, LIFE_EVENTS
};

typedef struct {
    uint8_t age, type;
} LifeEvent;

typedef struct {
    uint16_t pos, from, home, target, generation; // one-based generation, 0 for unused slots
    uint8_t family, age, nation, role, activity, dead, count, sex; // sex 0 male, 1 female
    LifeEvent log[LIFE_LOG]; // newest first, birth retained even when full
} Resident;

typedef struct {
    Resident family[LIFE_COUNT][LIFE_DEPTH], archive;
    uint8_t head[LIFE_COUNT], selected, archived, tracking, reserved;
} LifeState;

void life_init(TideWorld *w);
void life_step(TideWorld *w);
bool life_valid(const TideWorld *w);

// Family indices are zero-based. The selected biography remains pinned after
// death until the player follows a descendant or selects another family.
const Resident *life_person(const TideWorld *w, int family);
const Resident *life_current(const TideWorld *w);
const Resident *life_child(const TideWorld *w); // null before birth
const Resident *life_parent(const TideWorld *w); // null outside retained history
bool life_select(TideWorld *w, int family);
bool life_follow_child(TideWorld *w);
bool life_follow_parent(TideWorld *w);

const char *life_name(const Resident *p);
const char *life_role(const Resident *p);
const char *life_activity(const Resident *p);
const char *life_event(int type);
