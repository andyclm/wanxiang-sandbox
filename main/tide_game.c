#include "tide_game.h"
#include <stddef.h>

typedef struct {
    uint32_t tag, part, speed, view;
    TideWorld world;
    uint32_t checksum;
} Save;
enum { LEGACY_SIZE=5796, LEGACY_TAG=0x41544c01, ATLAS_TAG=0x41544c02 };
_Static_assert(offsetof(TideWorld,life)+20==LEGACY_SIZE, "v1 prefix changed");
_Static_assert(sizeof(Save)==7668, "review v2 schema after layout changes");
_Static_assert(sizeof(Save) <= SAVE_LIMIT, "save buffer too small");
static TideGame g;
// Only used during load or historical inspection. Never copy the live map
// to a task stack. Saving while viewing history always records the live world.
static Save inspect;
const int tide_rates[SPEED_COUNT] = {1,4,12,0};
const int menu_order[MENU_SIZE] = { TRACK, NEWS, KINGDOMS, JOURNAL, COMPARE, HELP,
    RAIN, PLANT, ERUPT, FLOOD, IGNITE, FOUND, REROLL, BACK };
int menu_next(int cursor,int dir){
    for(int i=0;i<MENU_SIZE;i++)if(menu_order[i]==cursor)
        return menu_order[(i+dir+MENU_SIZE)%MENU_SIZE];
    return TRACK;
}
static const TideWorld *visible(void)
{
    return g.page==PAST && !g.row ? &inspect.world : &g.world;
}

static int clamp(int x,int max){return x<0?0:x>max?max:x;}
static void frame_site(int pos){
    g.watch=pos;
    g.left=clamp(pos%W*SCALE+2-60,120);
    g.top=clamp(pos/W*SCALE+2-70,140);
    g.dwell=0;
    g.linger=0;
}

// Hold one subject through the entire job. A newly declared war may
// interrupt an idle shot, but avoid rapid cuts during fast-forward.
static void follow(bool entering) {
    const TideWorld *w=&g.world;
    int best=-1,score=-1;
    bool busy=false,battle=false;
    for(int id=1;id<=K;id++){
        const Nation *n=&w->nation[id];
        const Activity *a=&w->jobs[id-1];
        if(!n->area)continue;
        if(a->march && n->target==g.watch)busy=battle=true;
        if(a->work && a->site==g.watch)busy=true;
        int value=a->march?100-a->march:a->work?50-a->work:1;
        int pos=a->march?n->target:a->work?a->site:n->capital;
        if(!entering && pos==g.watch)continue;
        if(value>score){best=pos;score=value;}
    }
    if(best<0)return;
    if(!entering){
        if(busy)g.linger=1120;
        if(g.dwell<1800)return;
        if((score<90 || battle) && g.linger && g.dwell<8000)return;
        if(score==1 && g.dwell<6200)return;
    }
    frame_site(best);
}

#ifdef __wasm__
static uint8_t scratch[SAVE_LIMIT];
void *game_scratch(void) { return scratch; }
// Read-only controls and map legend for the desktop page.
int game_info(int key) {
    if(key==0)return g.page;
    if(key>=1 && key<=K){
        int total=0;
        const TideWorld *w=visible();
        for(int i=0;i<N;i++)total+=owner(w,i)==key;
        return total;
    }
    if(key==7)return g.paused;
    if(key==8)return g.quiet;
    if(key==9)return g.view;
    if(key==10)return g.speed;
    if(key==11)return g.world.year;
    if(key==12)return g.cursor;
    if(key==13)return g.row;
    if(key==14)return (int)(uintptr_t)life_name(life_current(&g.world));
    if(key==15)return life_current(&g.world)->age;
    if(key==16)return (int)(uintptr_t)life_activity(life_current(&g.world));
    if(key==17)return g.world.life.selected;
    if(key==18)return life_current(&g.world)->generation;
    if(key==19)return life_current(&g.world)->dead;
    if(key==20)return life_child(&g.world)!=0;
    if(key==21)return g.world.era.trades;
    if(key==22)return wild_count(&g.world,SHEEP)+wild_count(&g.world,COW);
    if(key==23)return g.world.era.ports;
    if(key==24){
        extern const uint16_t *portrait_image(const Resident *);
        return (int)(uintptr_t)portrait_image(life_current(&g.world));
    }
    if(key==25)return (int)(uintptr_t)life_role(life_current(&g.world));
    if(key==26)return life_current(&g.world)->nation;
    if(key==27)return (int)(uintptr_t)life_event(life_current(&g.world)->log[0].type);
    if(key==28)return life_current(&g.world)->log[0].age;
    return 0;
}
#endif

static uint32_t check(const void *src,size_t n)
{
    const uint8_t *p = src;
    uint32_t x = 2166136261u;
    for (size_t i = 0; i < n; ++i) x = (x ^ p[i]) * 16777619u;
    return x;
}

void game_init(uint32_t seed)
{
    __builtin_memset(&g,0,sizeof g);
    g.battery = -1;
    world_init(&g.world, seed);
    g.pos = g.world.nation[1].area ? g.world.nation[1].capital : at(W/2,H/2);
    g.focus = g.world.log[0];
}

uint32_t game_save(void *dst, uint32_t capacity)
{
    if (!dst || capacity < sizeof(Save)) return 0;
    const uint32_t header[] = {ATLAS_TAG, g.part, (uint32_t)g.speed, (uint32_t)g.view};
    _Static_assert(sizeof header == offsetof(Save, world), "header size mismatch");
    uint8_t *out = dst;
    __builtin_memcpy(out, header, sizeof header);
    __builtin_memcpy(out + sizeof header, &g.world, sizeof g.world);
    const uint32_t sum = check(out,offsetof(Save,checksum));
    __builtin_memcpy(out + offsetof(Save,checksum), &sum, sizeof sum);
    return sizeof(Save);
}

static bool valid_world(const TideWorld *w,bool legacy)
{
    if (!w->seed || !w->rng || !w->reports) return false;
    for (int i=0;i<N;i++) if (tile(w,i)>=TILE_COUNT || owner(w,i)>K) return false;
    for (int i=1;i<=K;i++) {
        const Nation *n = &w->nation[i];
        const Activity *a=&w->jobs[i-1];
        if (a->work>WORK_YEARS || a->march>WITHDRAW ||
            a->site>=N || a->source>=N || a->muster>=N || a->guard>=N)return false;
        if (n->area>N || n->towns>N || (n->area && n->capital>=N) ||
            (n->foe && (n->target>=N || n->foe>K))) return false;
    }
    for (int j=0;j<LOG_SIZE;j++) {
        const Report *r = &w->log[j];
        if (r->type>=(legacy?ORIGINAL_EVENTS:EVENT_COUNT) || r->pos>=N || r->a>K || r->b>K) return false;
    }
    if(legacy)return true;
    for(int j=0;j<2;j++){
        const Report *r=&w->news[j].headline;
        if(r->type>=EVENT_COUNT || r->pos>=N || r->a>K || r->b>K)return false;
    }
    return life_valid(w) && wild_valid(w) && era_valid(w);
}

uint32_t game_load(const void *src, uint32_t len)
{
    bool legacy = len==LEGACY_SIZE;
    if (!src || (!legacy && len!=sizeof(Save)) || g.page==PAST) return 0;
    uint32_t checksum;
    __builtin_memcpy(&checksum,(const uint8_t*)src+len-4,4);
    if(checksum!=check(src,len-4))return 0;
    __builtin_memset(&inspect,0,sizeof inspect);
    __builtin_memcpy(&inspect,src,len-4);
    if (inspect.tag!=(legacy?LEGACY_TAG:ATLAS_TAG) || inspect.part>=YEAR_MS ||
        inspect.speed>=(legacy?3:SPEED_COUNT) || inspect.view>=(legacy?4:VIEW_COUNT) ||
        !valid_world(&inspect.world,legacy))return 0;
    if(legacy)world_upgrade(&inspect.world);
    __builtin_memset(&g,0,sizeof g);
    g.world = inspect.world;
    g.focus = g.world.log[0];
    g.pos = g.focus.pos;
    g.part = inspect.part;
    g.view = (int)inspect.view;
    g.speed = (int)inspect.speed;
    g.battery = -1;
    if(g.view==CLOSE_UP)follow(true);
    return 1;
}

void game_status(int battery_percent, int save_error)
{
    g.battery = battery_percent;
    g.save_error = save_error != 0;
}

int game_save_requested(void)
{
    bool pending = g.pending;
    g.pending = false;
    return pending;
}

static uint32_t reduce(uint32_t t,uint32_t dt) { return t > dt ? t - dt : 0; }

void game_tick(uint32_t delta_ms)
{
    // A lost browser tab or sleeping host must not enqueue hours of work.
    if (delta_ms > 3000u) delta_ms = 3000u;
    g.notice_ms = reduce(g.notice_ms,delta_ms);
    if (!g.notice_ms) g.notice = NONE;
    if (g.paused || g.page != MAP) return;
    g.ms += delta_ms;
    g.dwell += delta_ms;
    g.linger=reduce(g.linger,delta_ms);
    g.event_ms = reduce(g.event_ms,delta_ms);
    if(g.speed==SLOW){
        unsigned units=delta_ms+(unsigned)g.fraction;
        g.fraction=(int)(units%4);
        g.part+=units/4;
    }else g.part += delta_ms * tide_rates[g.speed];
    while (g.part >= YEAR_MS) {
        world_step(&g.world);
        g.part -= YEAR_MS;
    }
    if(g.view==CLOSE_UP)follow(false);
    // Even at 12x each headline stays visible for at least 1.6 seconds.
    const Report *r = &g.world.log[0];
    if (g.view==WILD) {
        int i=0;
        while(i<LOG_SIZE && (unsigned)i<g.world.reports && g.world.log[i].type>=NEW_NATION)++i;
        if(i>=LOG_SIZE || (unsigned)i>=g.world.reports)return;
        r=&g.world.log[i];
    }
    if (!g.event_ms && (r->year!=g.focus.year || r->type!=g.focus.type || r->pos!=g.focus.pos)) {
        g.focus = *r;
        g.event_ms = 1600;
    }
}

static void notice(int what)
{
    g.notice = what;
    g.notice_ms = 1650;
}

static void intervene(void)
{
    if (!world_apply(&g.world,g.cursor,g.pos)) {
        notice(g.cursor == FOUND ? NO_NEW : INVALID);
        return;
    }
    g.focus = g.world.log[0];
    g.event_ms = 2400;
    if(g.view==CLOSE_UP)frame_site(g.pos);
    g.page = MAP;
    g.pending = true;
    g.quiet = false;
    g.notice = NONE;
}

void game_point(int x,int y)
{
    if ((unsigned)x >= W*SCALE || y<TOP || y>=TOP+H*SCALE) return;
    if (g.page!=MAP && g.page!=TARGET && g.page!=MENU) return;
    if(g.view==FOLLOW)return;
    if(g.view==CLOSE_UP && g.page!=TARGET){
        x=g.left+x/2;
        y=TOP+g.top+(y-TOP)/2;
    }
    g.pos = at(x/SCALE,(y-TOP)/SCALE);
    g.pointed = true;
    g.notice = NONE;
    if (g.page==TARGET) intervene();
    else { g.page = MENU; g.cursor = 0; }
}

static void navigate(int dir)
{
    int x = g.pos%W, y = g.pos/W;
    switch(g.stage) {
    case 0: x=((x/8+dir+6)%6)*8+4; break;
    case 1: y=((y/8+dir+7)%7)*8+4; break;
    case 2: x=(x/8)*8+(x+dir+8)%8; break;
    case 3: y=(y/8)*8+(y+dir+8)%8; break;
    }
    g.pos = at(x,y);
}

static void track_resident(void){
    if(g.view!=FOLLOW){g.speed=SLOW;g.fraction=0;}
    g.view=FOLLOW;
    g.paused=false;
    g.page=MAP;
    g.quiet=false;
    g.notice=NONE;
    g.pending=true;
}
static void leave_track(void){
    g.view=GEO;
    if(g.speed==SLOW)g.speed=0;
    g.quiet=false;
    g.page=MAP;
}
static void show_bio(void){
    g.page=BIO;
    g.row=life_current(&g.world)->dead && life_child(&g.world)?DESCEND:RESUME_LIFE;
}
static int available(int item){
    return (item!=DESCEND || life_child(&g.world)) &&
           (item!=ANCESTOR || life_parent(&g.world));
}

void game_input(int key)
{
    if ((unsigned)key > 5) return;
    int dir = key==0 ? -1 : 1;
    g.notice = NONE;
    if (g.page==MAP) {
        if (key==0) {
            if(g.view==FOLLOW){leave_track();return;}
            static const int next[]={CLOSE_UP,WILD,GEO,REALM};
            g.view=next[g.view];
            if(g.view==CLOSE_UP)follow(true);
            notice(LOOK);
        }
        if (key==1) { g.speed=(g.speed+1)%SPEED_COUNT;g.fraction=0; notice(SPEED); }
        if (key==2) {
            if(g.view==FOLLOW)show_bio();
            else {g.page=MENU;g.cursor=TRACK;g.pointed=false;}
        }
        if (key==3) g.paused = !g.paused;
        if (key==4) g.quiet = !g.quiet;
        if (key==5) { g.pending=true; notice(SAVED); }
        return;
    }
    if (key==5) {
        if(g.page==CHRONICLE){show_bio();return;}
        if(g.page==BIO){g.page=MAP;return;}
        if(g.page==CAST && g.view==FOLLOW){show_bio();return;}
        if (g.page==TARGET && g.stage>0) --g.stage;
        else if (g.page==MENU) g.page=MAP;
        else { g.page=MENU; g.pointed=false; }
        return;
    }
    if (key>2) return;
    switch (g.page) {
    case MENU:
        if (key!=2) g.cursor=menu_next(g.cursor,dir);
        else if(g.cursor==TRACK){g.page=CAST;g.row=g.world.life.selected;}
        else if(g.cursor==NEWS){g.page=PAPER;g.row=0;}
        else if(g.cursor==KINGDOMS){g.page=COURTS;g.row=0;}
        else if (g.cursor<ACTION_COUNT) {
            if (g.pointed) intervene();
            else { g.page=TARGET; g.stage=0; }
        } else if (g.cursor==JOURNAL) { g.page=BOOK; g.row=0; }
        else if (g.cursor==COMPARE) {
            world_init(&inspect.world,g.world.seed);
            g.page=PAST; g.row=0;
        } else if (g.cursor==REROLL) { g.page=RESET; g.row=0; }
        else if (g.cursor==HELP) g.page=GUIDE;
        else g.page=MAP;
        break;
    case CAST:
        if(key!=2)g.row=(g.row+dir+LIFE_COUNT)%LIFE_COUNT;
        else {life_select(&g.world,g.row);track_resident();}
        break;
    case BIO:
        if(key!=2){
            do {g.row=(g.row+dir+BIO_SIZE)%BIO_SIZE;}while(!available(g.row));
        }else if(g.row==RESUME_LIFE)g.page=MAP;
        else if(g.row==TIMELINE){g.page=CHRONICLE;g.row=0;}
        else if(g.row==DESCEND){if(life_follow_child(&g.world))track_resident();}
        else if(g.row==ANCESTOR){if(life_follow_parent(&g.world))show_bio();}
        else if(g.row==CHANGE_FAMILY){g.page=CAST;g.row=g.world.life.selected;}
        else leave_track();
        break;
    case CHRONICLE:
        if(key==2)show_bio();
        else {int n=life_current(&g.world)->count;if(n)g.row=(g.row+dir+n)%n;}
        break;
    case PAPER:
        if(key==2){g.page=MAP;g.quiet=false;}
        else g.row=(g.row+dir+3)%3;
        break;
    case COURTS:
        if(key!=2)g.row=(g.row+dir+K)%K;
        else if(g.world.nation[g.row+1].area){
            g.view=CLOSE_UP;g.page=MAP;g.quiet=false;
            frame_site(g.world.nation[g.row+1].capital);
        }
        break;
    case GUIDE:
        if(key==2)g.page=MENU;
        break;
    case BOOK: {
        int n=g.world.reports < LOG_SIZE ? (int)g.world.reports : LOG_SIZE;
        if (key!=2) g.row=(g.row+dir+n)%n;
        else {
            g.focus=g.world.log[g.row]; g.pos=g.focus.pos;
            if(g.view==CLOSE_UP)frame_site(g.pos);
            g.event_ms=3600; g.page=MAP; g.quiet=false;
        }
        break;
    }
    case PAST:
        if (key!=2) g.row^=1;
        else g.page=MAP;
        break;
    case TARGET:
        if (key!=2) navigate(dir);
        else if (g.stage<3) ++g.stage;
        else intervene();
        break;
    case RESET:
        if (key!=2) g.row^=1;
        else if (g.row) {
            int battery=g.battery;
            bool error=g.save_error;
            uint32_t seed=g.world.seed*1664525u+1013904223u+g.ms;
            game_init(seed);
            game_status(battery,error);
            g.pending=true;
        } else g.page=MAP;
        break;
    }
}

const uint16_t *game_draw(void)
{
    return tide_render(&g,visible());
}
