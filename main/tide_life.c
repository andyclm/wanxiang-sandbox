#include "tide_model.h"

_Static_assert(sizeof(LifeState) <= 960, "resident save budget exceeded");

// At least 25 years between generations and at most 74 years of life leave
// one full generation of history even when three generations overlap.
enum { GENERATIONS = 65532, MAX_AGE = 74 };
static int next_generation(int generation) {
    return generation == GENERATIONS ? 1 : generation + 1;
}

static int slot(int generation) {
    return (generation - 1) % LIFE_DEPTH;
}

const Resident *life_person(const TideWorld *w, int family) {
    const LifeState *s = &w->life;
    if ((unsigned)family >= LIFE_COUNT) return 0;
    if (s->archived && s->selected == family) return &s->archive;
    return &s->family[family][s->head[family]];
}

const Resident *life_current(const TideWorld *w) {
    return life_person(w, w->life.selected);
}

const Resident *life_parent(const TideWorld *w) {
    const Resident *p = life_current(w);
    if (w->life.archived) return 0;
    int previous = p->generation == 1 ? GENERATIONS : p->generation - 1;
    const Resident *q = &w->life.family[p->family][slot(previous)];
    return q->generation == previous ? q : 0;
}

// Follow the child directly while alive. After a very long unattended run,
// resume with the youngest adult descendant (or the surviving minor).
static const Resident *descendant(const TideWorld *w, const Resident *p) {
    const Resident *branch = w->life.family[p->family], *best = 0;
    if (p != &w->life.archive) {
        int generation = p->generation;
        for (int i = 1; i < LIFE_DEPTH; ++i) {
            generation = next_generation(generation);
            const Resident *q = &branch[slot(generation)];
            if (q->generation != generation) break;
            if (!q->dead) return q;
        }
        return 0;
    }
    for (int i = 0; i < LIFE_DEPTH; ++i) {
        const Resident *q = &branch[i];
        if (!q->generation || q->dead) continue;
        if (!best || best->age < 16 || (q->age >= 16 && q->age < best->age)) best = q;
    }
    return best;
}

const Resident *life_child(const TideWorld *w) {
    return descendant(w, life_current(w));
}

bool life_select(TideWorld *w, int family) {
    if ((unsigned)family >= LIFE_COUNT) return false;
    LifeState *s = &w->life;
    s->tracking = 1;
    if (s->selected == family) return true;
    if (life_current(w)->dead) {
        const Resident *child = life_child(w);
        if (child) s->head[s->selected] = slot(child->generation);
    }
    s->selected = family;
    s->archived = 0;
    return true;
}

static bool follow_relative(TideWorld *w, const Resident *p) {
    if (!p) return false;
    w->life.head[p->family] = slot(p->generation);
    w->life.tracking = 1;
    w->life.archived = 0;
    return true;
}

bool life_follow_child(TideWorld *w) {
    return follow_relative(w, life_child(w));
}

bool life_follow_parent(TideWorld *w) {
    return follow_relative(w, life_parent(w));
}

const char *life_name(const Resident *p) {
    // The family colour identifies the line. Each has its own 16-name cycle.
    static const char names[LIFE_COUNT][16][7] = {
        {"Kai", "Lia", "Mae", "Reed", "Finn", "Joss", "Rio", "Ari",
         "Kit", "Gray", "Lee", "Remy", "Pip", "Beck", "Ren", "Skye"},
        {"Sage", "Jade", "Wren", "Nia", "Rain", "Rue", "Indy", "Blair",
         "Jude", "Asa", "Rory", "Lux", "Robin", "Jai", "Sid", "Brook"},
        {"Drew", "Max", "Shay", "Zia", "Ray", "Lane", "Rin", "Blake",
         "Eden", "Jin", "Rey", "Arden", "Vale", "Glen", "Shiloh", "Sam"},
        {"Avery", "Jean", "Toby", "Cory", "Paz", "Joel", "Rumi", "Aster",
         "Rae", "Mika", "Jules", "Kerry", "Theo", "Cruz", "Moss", "Quinn"},
        {"Noor", "Rye", "Fox", "Alex", "Briar", "Reese", "Toni", "Tess",
         "Ashby", "Tate", "Casey", "Ariel", "Ivy", "Ezra", "Lark", "Ellis"},
        {"Riley", "Rex", "Emery", "Noel", "Cleo", "Sasha", "Dell", "Jody",
         "Kei", "Echo", "Teal", "Frost", "Oak", "Cove", "Wynn", "Nova"}
    };
    return names[p->family][(p->generation - 1 + p->family * 3) % 16];
}

const char *life_role(const Resident *p) {
    static const char *const names[LIFE_ROLES] = {
        "Baby", "Child", "Farmer", "Logger", "Builder", "Soldier", "Officer", "General", "Ruler", "Elder"
    };
    return names[p->role];
}

const char *life_activity(const Resident *p) {
    static const char *const names[LIFE_ACTS] = {
        "Sleeping", "Playing", "Learning", "Farming", "Logging", "Building",
        "Marrying", "Parenting", "Training", "On patrol", "Marching", "In battle",
        "Governing", "Retired", "Fleeing", "Going home", "Fallen", "Died"
    };
    return names[p->activity];
}

const char *life_event(int type) {
    static const char *const names[LIFE_EVENTS] = {
        "Born", "Learned a trade", "First harvest", "Cut timber", "Built a home", "Got married",
        "Had a son", "Had a daughter", "Joined the army", "First battle", "Made officer", "Made general",
        "Founded a realm", "Moved house", "Homeland fell", "Left the army", "Fell in battle", "Died of old age"
    };
    return (unsigned)type < LIFE_EVENTS ? names[type] : "";
}

// Birth, family and career milestones outlast routine entries.
static int importance(int type) {
    switch (type) {
    case LIFE_SCHOOL: case LIFE_MOVED: case LIFE_RETIRED: return 0;
    case LIFE_HARVEST: case LIFE_LUMBER: case LIFE_SKIRMISH: return 1;
    case LIFE_HOUSE: case LIFE_PROMOTION: case LIFE_LOST: return 2;
    default: return 3;
    }
}

static bool recorded(const Resident *p, int type) {
    for (int i = 0; i < p->count; ++i) if (p->log[i].type == type) return true;
    return false;
}

static void remember(Resident *p, int type) {
    int index = p->count;
    if (index == LIFE_LOG) {
        index = LIFE_LOG - 2; // keep the birth entry
        for (int i = index - 1; i >= 0; --i)
            if (importance(p->log[i].type) < importance(p->log[index].type)) index = i;
        if (importance(type) < importance(p->log[index].type)) return;
    } else {
        ++p->count;
    }
    for (int i = index; i > 0; --i) p->log[i] = p->log[i - 1];
    p->log[0] = (LifeEvent){p->age, type};
}

// All personal choices depend only on the seed, family and generation.
// Watching a different resident never changes the outcome of the simulation.
static uint32_t traits(const TideWorld *w, const Resident *p) {
    uint32_t x = w->seed + p->family * 0x9e3779b9u + p->generation * 0x7f4a7c15u;
    x = (x ^ (x >> 16)) * 0x85ebca6bu;
    return x ^ (x >> 13);
}

static int parenthood(unsigned talent) {
    return 25 + (talent >> 8) % 4;
}

static int distance2(int a, int b) {
    int dx = a % W - b % W, dy = a / W - b / W;
    return dx * dx + dy * dy;
}

static bool town(int t) {
    return t == VILLAGE || t == CITY;
}

static bool arable(int t) {
    return t == FARM || t == PLAIN || t == FOREST || t == RUIN;
}

// Prefer an intact village of the original nation, then nearby refuge. Old
// saves can be upgraded immediately after a disaster, before the next census.
static int refuge(const TideWorld *w, int home, int nation) {
    int best = home, cost = 30000;
    for (int i = 0; i < N; ++i) {
        int t = tile(w, i);
        if (!town(t) && !arable(t)) continue;
        int d = distance2(i, home) + (town(t) ? 0 : 8000) + (owner(w, i) == nation ? 0 : 120);
        if (d < cost) { best = i; cost = d; }
    }
    return best;
}

// Search only this year's reachable area. Civilians stay inside their
// borders. A column can ford a river, but cannot stop on the water.
static void travel(const TideWorld *w, Resident *p, int goal, int speed) {
    p->target = goal;
    if (p->pos == goal) return;
    enum { RADIUS = 5, SIDE = RADIUS * 2 + 1, CENTER = SIDE * SIDE / 2 };
    if (speed > RADIUS) speed = RADIUS;
    uint8_t queue[SIDE * SIDE], seen[SIDE * SIDE] = {0};
    int origin = p->pos, best = origin, cost = distance2(origin, goal);
    int head = 0, tail = 1;
    queue[0] = CENTER;
    seen[CENTER] = 1;
    for (int step = 0; step < speed; ++step) {
        int end = tail;
        while (head < end) {
            static const int delta[] = {1, -1, SIDE, -SIDE};
            int here = queue[head++];
            for (int a = 0; a < 4; ++a) {
                int k = here + delta[a];
                if (seen[k]) continue;
                int x = origin % W + k % SIDE - RADIUS, y = origin / W + k / SIDE - RADIUS;
                if (!valid(x, y)) continue;
                int j = at(x, y), t = tile(w, j);
                if (t == RIVER) {
                    if (seen[here] == 2) continue;
                    seen[k] = 2;
                } else {
                    if (!town(t) && !arable(t)) continue;
                    if (owner(w, j) && owner(w, j) != p->nation && j != goal) continue;
                    seen[k] = 1;
                    int d = distance2(j, goal);
                    if (d < cost) { best = j; cost = d; }
                }
                queue[tail++] = k;
            }
        }
        if (!cost) break;
    }
    p->pos = best;
}

// Pick an actual field, woodlot or path near home. Keep the same goal for
// several years so workers can arrive before starting a different task.
static int workplace(const TideWorld *w, const Resident *p, int kind) {
    int best = p->home, score = -1;
    for (int y = p->home / W - 4; y <= p->home / W + 4; ++y) {
        for (int x = p->home % W - 4; x <= p->home % W + 4; ++x) {
            if (!valid(x, y)) continue;
            int j = at(x, y), t = tile(w, j);
            if (owner(w, j) != p->nation || !arable(t)) continue;
            if (kind == FOREST && t != FOREST) continue;
            if (kind == FARM && t != FARM && t != PLAIN) continue;
            int value = (j * 17 + p->family * 7 + p->age / 3 * 23) % 31;
            if (kind == t) value += 35;
            if (kind == FOREST) value += 100 - distance2(j, p->pos) * 4;
            if (value > score) { best = j; score = value; }
        }
    }
    return best;
}

static Resident newborn(const TideWorld *w, int family, int generation, int home) {
    Resident p = {
        .family = family, .generation = generation, .nation = owner(w, home),
        .home = home, .pos = home, .from = home, .target = home
    };
    p.sex = traits(w, &p) & 1;
    remember(&p, LIFE_BIRTH);
    return p;
}

void life_init(TideWorld *w) {
    LifeState *s = &w->life;
    *s = (LifeState){0};
    static const uint8_t ages[LIFE_COUNT] = {0, 6, 11, 14, 17, 21};
    for (int f = 0; f < LIFE_COUNT; ++f) {
        int id = 1 + f % 4;
        int home = w->nation[id].capital;
        if (!w->nation[id].area || !town(tile(w, home))) home = refuge(w, at(W/2, H/2), id);
        Resident *p = &s->family[f][0];
        *p = newborn(w, f, 1, home);
        if (ages[f] >= 7) { p->age = 7; remember(p, LIFE_SCHOOL); }
        if (ages[f] >= 21) { p->age = 21; remember(p, LIFE_HOUSE); }
        p->age = ages[f];
        if (!p->age) continue;
        p->role = p->age < 12 ? LIFE_CHILD : p->age < 16 ? LIFE_FARMER : LIFE_WOODCUTTER;
        p->activity = p->age < 7 ? LIFE_PLAY : p->age < 12 ? LIFE_LEARN :
                      p->age < 16 ? LIFE_TILL : LIFE_CHOP;
        int site = workplace(w, p, p->activity == LIFE_CHOP ? FOREST : FARM);
        if (site == p->home) site = workplace(w, p, -1);
        p->from = p->pos = p->target = site;
    }
}

static int king_id(const Resident *p) {
    return 128 + 16 * p->family + (p->generation - 1) % 16;
}

static void die(TideWorld *w, Resident *p, bool battle) {
    if (p->role == LIFE_RULER && w->era.court[p->nation].king == king_id(p))
        era_abdicate(w, p->nation);
    p->dead = 1;
    p->from = p->target = p->pos;
    p->activity = battle ? LIFE_FALLEN : LIFE_DIED;
    remember(p, battle ? LIFE_KILLED : LIFE_OLD_AGE);
}

// A general must reach a real, unclaimed site before raising a new flag.
// civ_found is the only operation in this module that consumes world RNG.
static bool expedition(TideWorld *w, Resident *p) {
    int free = 0;
    for (int id = 1; id <= K; ++id) if (!w->nation[id].area) ++free;
    if (!free) return false;
    int site = -1, best = 256;
    for (int i = 0; i < N; ++i) {
        if (owner(w, i) || !arable(tile(w, i))) continue;
        int d = distance2(p->pos, i);
        if (d < best) { best = d; site = i; }
    }
    if (site < 0) return false;
    p->activity = LIFE_MARCH;
    travel(w, p, site, 5);
    if (p->pos != site || !civ_found(w, site)) return p->pos != p->from;
    era_reconcile(w);
    wild_reconcile(w);
    p->home = site;
    p->nation = owner(w, site);
    p->role = LIFE_RULER;
    p->activity = LIFE_GOVERN;
    w->era.court[p->nation].king = king_id(p);
    remember(p, LIFE_FOUNDED);
    return true;
}

static void service(TideWorld *w, Resident *p, unsigned talent, bool ambitious) {
    int id = p->nation;
    int army = w->nation[id].foe ? id : 0;
    if (!army) {
        for (int k = 1; k <= K; ++k)
            if (w->nation[k].foe == id) { army = k; break; }
    }
    bool veteran = recorded(p, LIFE_SKIRMISH);
    if (p->role == LIFE_SOLDIER && p->age >= (veteran ? 33 : 36)) {
        p->role = LIFE_OFFICER;
        remember(p, LIFE_PROMOTION);
    } else if (p->role == LIFE_OFFICER && (veteran || ambitious) && p->age >= 41) {
        p->role = LIFE_GENERAL;
        remember(p, LIFE_COMMAND);
    }
    if (army && w->jobs[army - 1].march < RESOLVE) {
        int target = w->nation[army].target;
        int phase = w->jobs[army - 1].march;
        travel(w, p, target, 5);
        p->activity = LIFE_MARCH;
        if (phase >= CLASH && distance2(p->pos, target) <= 2) {
            p->activity = LIFE_FIGHT;
            if (!veteran) remember(p, LIFE_SKIRMISH);
            unsigned risk = (talent ^ (w->year * 0x9e3779b9u)) % 6;
            if (phase == RESOLVE - 1 && p->age >= 44 && !risk) die(w, p, true);
        }
        return;
    }
    if (p->role == LIFE_GENERAL && p->age >= 45 && (ambitious || talent % 3 == 0)
        && expedition(w, p)) return;
    bool patrol = p->age % 4 < 2;
    p->activity = patrol ? LIFE_PATROL : LIFE_DRILL;
    travel(w, p, patrol ? workplace(w, p, -1) : p->home, 4);
}

static void work(TideWorld *w, Resident *p, uint32_t talent) {
    int id = p->nation;
    const Activity *job = id ? &w->jobs[id - 1] : 0;
    if (p->age < 12) {
        p->role = p->age < 3 ? LIFE_INFANT : LIFE_CHILD;
        p->activity = p->age < 3 ? LIFE_NURSE : p->age < 7 ? LIFE_PLAY : LIFE_LEARN;
        travel(w, p, p->age < 3 || p->age % 2 ? p->home : workplace(w, p, -1), 2);
        return;
    }
    if (p->age >= 19 && p->age <= 21) {
        p->role = LIFE_BUILDER;
        p->activity = LIFE_BUILD;
        travel(w, p, p->home, 3);
        if (p->age == 21) remember(p, LIFE_HOUSE);
        return;
    }
    if (p->age > 21 && p->age < 30 && !recorded(p, LIFE_MARRIAGE)) {
        p->activity = LIFE_REST;
        travel(w, p, p->home, 3);
        return;
    }
    if (p->age >= 30 && job && job->work && distance2(job->site, p->home) <= 64) {
        p->role = LIFE_BUILDER;
        p->activity = LIFE_BUILD;
        travel(w, p, job->site, 3);
        return;
    }
    bool chop = p->age < 19 ? p->age >= 16 : (talent + p->age / 4) % 3 == 0;
    int site = workplace(w, p, chop ? FOREST : FARM);
    if (chop && site == p->home) {
        chop = false;
        site = workplace(w, p, FARM);
    }
    p->role = chop ? LIFE_WOODCUTTER : LIFE_FARMER;
    p->activity = chop ? LIFE_CHOP : LIFE_TILL;
    travel(w, p, site, 3);
    int milestone = chop ? LIFE_LUMBER : LIFE_HARVEST;
    if (site == p->home || p->pos != site || recorded(p, milestone)) return;
    remember(p, milestone);
    if (id && p->age < 19 && (!job->work || job->site != site) &&
        (chop || tile(w, site) == PLAIN)) {
        put(w, site, chop ? PLAIN : FARM, id);
        wild_reconcile(w);
    }
}

static void grow(TideWorld *w, Resident *p) {
    ++p->age;
    p->from = p->pos;
    unsigned talent = traits(w, p);
    int birth_age = parenthood(talent);
    bool founder = p->role == LIFE_RULER;
    if (founder && w->era.court[p->nation].king == king_id(p)) {
        p->home = w->nation[p->nation].capital;
    } else if (founder) {
        p->role = LIFE_ELDER;
        remember(p, LIFE_LOST);
    }
    bool displaced = !arable(tile(w, p->pos)) && !town(tile(w, p->pos));
    if (!town(tile(w, p->home))) {
        int site = refuge(w, p->home, p->nation);
        if (site != p->home) {
            p->home = site;
            displaced = true;
            remember(p, LIFE_MOVED);
        }
    }
    if (p->nation != owner(w, p->home)) {
        if (p->nation && !w->nation[p->nation].area && !recorded(p, LIFE_LOST))
            remember(p, LIFE_LOST);
        p->nation = owner(w, p->home);
    }
    if (displaced) p->target = p->pos = p->home;
    if (p->age >= 59 + (int)((talent >> 12) % 16)) {
        die(w, p, false);
        return;
    }
    if (p->age == 7) remember(p, LIFE_SCHOOL);
    if (p->age == birth_age - 3) {
        remember(p, LIFE_MARRIAGE);
        p->activity = LIFE_WED;
        travel(w, p, p->home, 3);
    } else if (p->age >= birth_age - 1 && p->age <= birth_age + 2) {
        p->activity = p->age == birth_age - 1 ? LIFE_REST : LIFE_RAISE;
        travel(w, p, p->home, 3);
    } else if (p->role == LIFE_RULER) {
        bool tour = p->age % 5 < 2;
        p->activity = tour ? LIFE_PATROL : LIFE_GOVERN;
        travel(w, p, tour ? workplace(w, p, -1) : p->home, 3);
    } else if (p->age >= 56 || p->role == LIFE_ELDER) {
        if (p->role >= LIFE_SOLDIER && p->role <= LIFE_GENERAL) remember(p, LIFE_RETIRED);
        p->role = LIFE_ELDER;
        p->activity = LIFE_RETIRE;
        travel(w, p, p->age % 4 ? p->home : workplace(w, p, -1), 3);
    } else {
        bool pioneer = !p->family && p->generation == 1;
        bool ambitious = pioneer || (talent >> 5) % 4 == 0;
        if (p->nation && p->age == birth_age + 3 && (ambitious || (talent & 4) || w->nation[p->nation].foe)) {
            p->role = LIFE_SOLDIER;
            remember(p, LIFE_ENLIST);
        }
        if (p->nation && p->role >= LIFE_SOLDIER) service(w, p, talent, ambitious);
        else work(w, p, talent);
    }
    if (displaced && !p->dead) p->activity = LIFE_FLEE;
}

static void bear_child(TideWorld *w, Resident *parent) {
    LifeState *s = &w->life;
    int family = parent->family, generation = next_generation(parent->generation);
    Resident *child = &s->family[family][slot(generation)];
    if (s->tracking && child == life_current(w)) {
        s->archive = *child;
        s->archived = 1;
    }
    *child = newborn(w, family, generation, parent->home);
    remember(parent, child->sex ? LIFE_DAUGHTER : LIFE_SON);
}

void life_step(TideWorld *w) {
    LifeState *s = &w->life;
    for (int f = 0; f < LIFE_COUNT; ++f) {
        // Defer the birth until all the older residents have had their turn.
        // The newborn then has age zero regardless of its position in the ring.
        Resident *parent = 0;
        for (int i = 0; i < LIFE_DEPTH; ++i) {
            Resident *p = &s->family[f][i];
            if (!p->generation || p->dead) continue;
            grow(w, p);
            if (p->age == parenthood(traits(w, p))) parent = p;
        }
        if (parent) bear_child(w, parent);
        const Resident *head = life_person(w, f);
        if (head->dead && (!s->tracking || f != s->selected)) {
            const Resident *child = descendant(w, head);
            if (child) s->head[f] = slot(child->generation);
        }
    }
}

static bool valid_person(const Resident *p, int f) {
    if (p->family != f || p->generation > GENERATIONS || p->age > MAX_AGE ||
        p->pos >= N || p->from >= N || p->target >= N || p->home >= N ||
        p->role >= LIFE_ROLES || p->activity >= LIFE_ACTS || p->nation > K ||
        p->sex > 1 || p->dead > 1 || !p->count || p->count > LIFE_LOG) return false;
    if (p->dead != (p->activity == LIFE_DIED || p->activity == LIFE_FALLEN)) return false;
    if (p->dead && (p->log[0].age != p->age ||
        p->log[0].type != (p->activity == LIFE_FALLEN ? LIFE_KILLED : LIFE_OLD_AGE))) return false;
    if (p->log[p->count - 1].type != LIFE_BIRTH || p->log[p->count - 1].age) return false;
    int last = p->age;
    for (int i = 0; i < p->count; ++i) {
        if (p->log[i].age > last || p->log[i].type >= LIFE_EVENTS) return false;
        last = p->log[i].age;
    }
    return true;
}

bool life_valid(const TideWorld *w) {
    const LifeState *s = &w->life;
    if (s->selected >= LIFE_COUNT || s->tracking > 1 || s->archived > s->tracking) return false;
    if (s->archived && (!s->archive.generation || !s->archive.dead ||
        !valid_person(&s->archive, s->selected))) return false;
    for (int f = 0; f < LIFE_COUNT; ++f) {
        if (s->head[f] >= LIFE_DEPTH || !s->family[f][s->head[f]].generation) return false;
        bool living = false;
        for (int i = 0; i < LIFE_DEPTH; ++i) {
            const Resident *p = &s->family[f][i];
            if (!p->generation) continue;
            if (i != slot(p->generation) || !valid_person(p, f)) return false;
            if (p->age >= parenthood(traits(w, p))) {
                int generation = next_generation(p->generation);
                if (s->family[f][slot(generation)].generation != generation) return false;
            }
            if (!p->dead) living = true;
        }
        if (!living) return false;
    }
    return true;
}
