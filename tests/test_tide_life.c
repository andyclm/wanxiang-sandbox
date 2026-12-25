#include "tide_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned events[LIFE_EVENTS];

static void inspect(const TideWorld *w) {
    assert(life_valid(w));
    for (int f = 0; f < LIFE_COUNT; ++f) {
        const Resident *head = life_person(w, f);
        assert(head && head->family == f && head->generation);
        if (!w->life.tracking || f != w->life.selected) assert(!head->dead);
        for (int j = 0; j < LIFE_DEPTH; ++j) {
            const Resident *p = &w->life.family[f][j];
            if (!p->generation) continue;
            assert(*life_name(p) && *life_role(p) && *life_activity(p));
            assert(p->log[p->count - 1].type == LIFE_BIRTH);
            for (int i = 0; i < p->count; ++i) {
                const LifeEvent *event = &p->log[i];
                assert(*life_event(event->type) && event->age <= p->age);
                if (event->age == p->age) ++events[event->type];
            }
            if (p->dead) {
                assert(p->pos == p->from);
                assert(p->log[0].type == LIFE_KILLED || p->log[0].type == LIFE_OLD_AGE);
                continue;
            }
            int t = tile(w, p->pos);
            assert(t == CITY || t == VILLAGE || t == FARM || t == PLAIN || t == FOREST || t == RUIN);
            if (p->role == LIFE_RULER) {
                assert(p->nation && w->nation[p->nation].area);
                assert(p->home == w->nation[p->nation].capital);
                assert(!strcmp(life_name(p), era_king(w->era.court[p->nation].king)));
                if (p->log[0].type == LIFE_FOUNDED && p->age == p->log[0].age) {
                    assert(p->pos == p->home && owner(w, p->pos) == p->nation);
                    assert(tile(w, p->pos) == VILLAGE);
                }
            }
            if (p->activity == LIFE_FIGHT) {
                bool war = false;
                for (int k = 1; k <= K; ++k) {
                    if (w->jobs[k - 1].march < CLASH || w->jobs[k - 1].march >= RESOLVE) continue;
                    if (k == p->nation || w->nation[k].foe == p->nation) war = true;
                }
                assert(war);
            }
        }
    }
}

static void first_life(void) {
    TideWorld w;
    world_init(&w, 715);
    inspect(&w);
    assert(!w.life.tracking && life_select(&w, 0) && w.life.tracking);
    assert(!life_parent(&w) && !life_child(&w));
    assert(!life_follow_parent(&w) && !life_follow_child(&w));
    assert(!life_person(&w, -1) && !life_select(&w, LIFE_COUNT));
    for (int f = 0; f < LIFE_COUNT; ++f)
        for (int j = 0; j < f; ++j)
            assert(strcmp(life_name(life_person(&w, f)), life_name(life_person(&w, j))));
    const Resident *p = life_current(&w);
    assert(p->age == 0 && p->generation == 1 && p->pos == p->home);
    const char *name = life_name(p);
    unsigned moved = 0, born = 0, milestones[LIFE_EVENTS] = {0};
    while (!p->dead) {
        int before = p->pos;
        world_step(&w);
        inspect(&w);
        assert(p == life_current(&w) && p->age == w.year && w.year <= 74);
        assert(!strcmp(life_name(p), name));
        if (!p->dead) assert(p->from == before);
        if (p->pos != before) ++moved;
        for (int i = 0; i < p->count; ++i) milestones[p->log[i].type] = 1;
        const Resident *child = life_child(&w);
        if (child && !born) {
            born = w.year;
            assert(child->age == 0 && child->generation == 2 && child->home == p->home);
            assert(p->log[0].type == (child->sex ? LIFE_DAUGHTER : LIFE_SON));
            assert(life_follow_child(&w) && life_current(&w) == child);
            assert(life_parent(&w) == p && life_follow_parent(&w));
        }
        if (child) assert(child->age == w.year - born);
    }
    assert(moved > 12 && milestones[LIFE_SCHOOL] && milestones[LIFE_HARVEST]);
    assert(milestones[LIFE_LUMBER] && milestones[LIFE_HOUSE] && milestones[LIFE_MARRIAGE]);
    assert(milestones[LIFE_ENLIST] && milestones[LIFE_PROMOTION] && milestones[LIFE_COMMAND]);
    assert(born && life_child(&w)->age >= 16);
    Resident deceased = *p, adult = *life_child(&w);
    assert(life_select(&w, 0) && life_current(&w)->dead);
    assert(life_follow_child(&w) && !memcmp(life_current(&w), &adult, sizeof adult));
    assert(life_follow_parent(&w) && life_current(&w) == p);
    TideWorld corrupt = w;
    corrupt.life.family[0][1].generation = 0;
    assert(!life_valid(&corrupt));
    for (int year = 0; year < 450; ++year) {
        world_step(&w);
        assert(!memcmp(&deceased, life_current(&w), sizeof deceased));
        assert(life_child(&w) && !life_child(&w)->dead);
    }
    assert(w.life.archived && life_select(&w, 0));
    assert(!memcmp(&deceased, life_current(&w), sizeof deceased));
    TideWorld changed = w;
    assert(life_select(&changed, 1) && !life_person(&changed, 0)->dead);
    assert(life_follow_child(&w) && life_current(&w)->generation > 10);
    assert(!life_current(&w)->dead && !w.life.archived);
}

static void disasters_and_validation(void) {
    TideWorld w;
    world_init(&w, 715);
    int home = life_current(&w)->home;
    assert(world_apply(&w, ERUPT, home));
    world_step(&w);
    inspect(&w);
    assert(life_current(&w)->home != home);
    assert(life_current(&w)->activity == LIFE_FLEE);
    LifeState good = w.life;
    w.life.selected = LIFE_COUNT;
    assert(!life_valid(&w));
    w.life = good;
    w.life.head[0] = LIFE_DEPTH;
    assert(!life_valid(&w));
    w.life = good;
    w.life.family[0][0].pos = N;
    assert(!life_valid(&w));
    w.life = good;
    w.life.family[0][0].count = LIFE_LOG + 1;
    assert(!life_valid(&w));
    w.life = good;
    w.life.family[0][0].log[0].type = LIFE_EVENTS;
    assert(!life_valid(&w));
    w.life = good;
    w.life.archived = 1;
    assert(!life_valid(&w));
}

static void unattended(void) {
    TideWorld a, b;
    world_init(&a, 715);
    uint32_t before = a.rng;
    b = a;
    life_init(&b);
    for (int i = 0; i < 18; ++i) life_step(&b);
    assert(b.rng == before);
    b = a;
    for (int i = 0; i < 600; ++i) {
        if (!(i % 11)) assert(life_select(&b, i % LIFE_COUNT));
        if (life_child(&b)) assert(life_follow_child(&b));
        world_step(&a);
        world_step(&b);
        inspect(&a);
        assert(a.rng == b.rng && !memcmp(a.cell, b.cell, sizeof a.cell));
        assert(!memcmp(a.life.family, b.life.family, sizeof a.life.family));
    }
    assert(!a.life.tracking && !a.life.archived && life_current(&a)->generation > 10);
}

int main(void) {
    assert(sizeof(LifeState) <= 960);
    first_life();
    disasters_and_validation();
    unattended();
    int transfers = 0;
    for (unsigned seed = 1; seed <= 6; ++seed) {
        TideWorld w;
        world_init(&w, seed * 715);
        assert(life_select(&w, seed % LIFE_COUNT));
        for (int year = 0; year < 750; ++year) {
            if (year % 37 == 13) world_apply(&w, year % ACTION_COUNT, (year * 149 + 201) % N);
            world_step(&w);
            inspect(&w);
            if (!life_current(&w)->dead) continue;
            int generation = life_current(&w)->generation;
            assert(life_follow_child(&w));
            assert(life_current(&w)->generation > generation && !life_current(&w)->dead);
            ++transfers;
        }
    }
    assert(transfers >= 120 && events[LIFE_OLD_AGE] && events[LIFE_KILLED]);
    assert(events[LIFE_FOUNDED] && events[LIFE_SKIRMISH] && events[LIFE_SON] && events[LIFE_DAUGHTER]);
    printf("Residents: PASS (%d successions, %zu bytes, continuous family simulation)\n",
           transfers, sizeof(LifeState));
    return 0;
}
