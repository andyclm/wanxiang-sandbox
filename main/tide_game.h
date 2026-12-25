#pragma once
#include "tide_model.h"

// One serial caller. The device and offline browser use the same simulation,
// input events, save format and 240 x 320 RGB565 framebuffer.
void game_init(uint32_t seed);
uint32_t game_load(const void *src, uint32_t len);
uint32_t game_save(void *dst, uint32_t capacity);
void game_tick(uint32_t delta_ms);
void game_input(int key);
void game_point(int x, int y);
void game_status(int battery_percent, int save_error);
int game_save_requested(void);
const uint16_t *game_draw(void);

enum { MAP, MENU, TARGET, BOOK, PAST, RESET, GUIDE, CAST, BIO, CHRONICLE, PAPER, COURTS };
enum { GEO, REALM, WILD, CLOSE_UP, FOLLOW, VIEW_COUNT };
enum { JOURNAL = ACTION_COUNT, COMPARE, REROLL, HELP, BACK, TRACK, NEWS, KINGDOMS, MENU_SIZE };
enum { NONE, SAVED, INVALID, NO_NEW, LOOK, SPEED };
enum { YEAR_MS = 800, SAVE_LIMIT = 7980, TOP = 20, SCALE = 5 };
typedef struct {
    TideWorld world;
    uint32_t ms, part, notice_ms, event_ms, dwell, linger;
    int speed, page, cursor, stage, view, pos, row, battery, notice;
    int watch, left, top, fraction;
    bool quiet, paused, save_error, pending, pointed;
    Report focus;
} TideGame;

const uint16_t *tide_render(const TideGame *g, const TideWorld *shown);
enum { SLOW = 3, SPEED_COUNT = 4 };
enum { RESUME_LIFE, TIMELINE, DESCEND, ANCESTOR, CHANGE_FAMILY, LEAVE_LIFE, BIO_SIZE };
extern const int tide_rates[SPEED_COUNT];
extern const int menu_order[MENU_SIZE];
int menu_next(int cursor,int dir);
#ifdef __wasm__
void *game_scratch(void);
int game_info(int key);
#endif
