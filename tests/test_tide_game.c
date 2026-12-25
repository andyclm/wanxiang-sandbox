#include "tide_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Observe all retained state through the same bytes used by NVS and WASM.
static uint8_t a[SAVE_LIMIT], b[SAVE_LIMIT];
static uint32_t len;
static TideWorld saved(void) {
    TideWorld world;
    uint32_t size=game_save(b,sizeof b);
    assert(size==sizeof world+20 && size<=sizeof b);
    memcpy(&world,b+16,sizeof world);
    return world;
}
static void snap(void){
    len=game_save(a,sizeof a);
    assert(len && len<=SAVE_LIMIT);
}
static void unchanged(void){
    assert(game_save(b,sizeof b)==len && !memcmp(a,b,len));
}
static uint32_t hash(void){
    const uint16_t *p=game_draw();
    uint32_t value=1;
    for(int i=0;i<240*320;i++)value=value*31u+p[i];
    return value;
}
static void menu(int item) {
    game_input(2);
    for(int k=TRACK;k!=item;k=menu_next(k,1))game_input(1);
    game_input(2);
}
// Hiding the controls must reveal scenery, not extrude the map's edge row
// through the entire former HUD. Exercise both cameras and all map layers.
static void fullscreen_edges(void){
    const int views[]={GEO,CLOSE_UP,REALM,WILD,FOLLOW};
    enum { WIDTH=W*SCALE, BOTTOM=TOP+H*SCALE };
    for(int v=0;v<VIEW_COUNT;v++){
        game_init(715);
        if(views[v]==FOLLOW){menu(TRACK);game_input(2);game_input(1);}
        else for(int n=0;n<v;n++)game_input(0);
        for(int year=1;year<=57;year++){
            game_tick(YEAR_MS);
            if(year!=7 && year!=15 && year!=57)continue;
            snap();
            uint32_t normal=hash();
            game_input(4);
            uint32_t hidden=hash();
            const uint16_t *pixels=game_draw();
            int top=0,bottom=0;
            for(int y=0;y<TOP;y++){
                top+=memcmp(pixels+y*WIDTH,pixels+TOP*WIDTH,WIDTH*sizeof *pixels)!=0;
                bottom+=memcmp(pixels+(BOTTOM+y)*WIDTH,pixels+(BOTTOM-1)*WIDTH,
                               WIDTH*sizeof *pixels)!=0;
            }
            assert(top && bottom && hidden!=normal);
            game_input(4);assert(hash()==normal);
            game_input(4);assert(hash()==hidden);
            game_input(4);unchanged();
        }
    }
}
static void lineage_controls(void){
    game_init(715);
    game_input(2);game_input(2);uint32_t list=hash();
    game_input(1);assert(hash()!=list);game_input(0);game_input(2);
    snap();assert(game_save_requested());uint32_t portrait=hash();
    game_tick(3000);assert(saved().year==0);
    game_tick(200);TideWorld w=saved();assert(w.year==1 && life_current(&w)->age==1);
    assert(hash()!=portrait);
    game_input(1);
    for(int t=0;t<75;t++)game_tick(YEAR_MS);
    w=saved();assert(life_current(&w)->dead && life_child(&w));
    snap();game_init(20);assert(game_load(a,len));unchanged();
    game_input(2);uint32_t card=hash();game_input(0);game_input(2);
    assert(hash()!=card);game_tick(3000);unchanged();
    game_input(2);game_input(2);
    w=saved();assert(life_current(&w)->generation==2 && !life_current(&w)->dead);
    assert(game_save_requested());game_input(0);
    menu(NEWS);uint32_t news=hash();game_input(1);assert(hash()!=news);
    game_input(1);assert(hash()!=news);game_input(2);
    menu(KINGDOMS);uint32_t court=hash();game_input(1);assert(hash()!=court);
    game_input(5);game_input(5);
    game_init(715);game_input(2);game_input(2);game_input(1);game_input(2);
    w=saved();assert(w.life.selected==1);
    game_input(2);game_input(5);game_tick(1200);assert(saved().year==0);
}
int main(void) {
    fullscreen_edges();
    lineage_controls();
    game_init(715);game_status(-1,0);
    snap();
    assert(saved().year==0);
    assert(game_save(NULL,sizeof a)==0 && game_save(a,len-1)==0);
    assert(!game_load(NULL,len) && !game_load(a,len-1));
    for(uint32_t j=0;j<len;j+=29){
        a[j]^=1;
        assert(!game_load(a,len));a[j]^=1;
    }
    unchanged();
    uint32_t geo=hash();
    assert(geo && hash()==geo);unchanged();
    game_input(0);uint32_t close=hash();game_input(0);
    uint32_t realm=hash();game_input(0);
    assert(close!=geo && close!=realm);
    assert(realm!=geo && realm!=hash() && geo!=hash());game_input(0);
    unchanged();
    game_tick(YEAR_MS-1);assert(saved().year==0);
    game_tick(1);assert(saved().year==1);
    game_input(1);game_tick(YEAR_MS);assert(saved().year==5);
    game_input(1);game_tick(YEAR_MS);assert(saved().year==17);
    game_input(1);snap();
    game_input(3);uint32_t paused=hash();game_tick(2000);unchanged();
    assert(hash()==paused);game_input(3);
    game_input(5);assert(game_save_requested() && !game_save_requested());
    game_tick(2000);assert(game_load(a,len));unchanged();
    // Browsing early terrain and event history must not rewind the save.
    menu(COMPARE);uint32_t first=hash();game_tick(2100);unchanged();
    game_input(1);assert(hash()!=first);unchanged();game_input(2);
    menu(JOURNAL);game_input(0);game_input(2);hash();unchanged();
    menu(HELP);uint32_t guide=hash();game_tick(1500);assert(hash()==guide);
    game_input(2);assert(hash()!=guide);game_input(5);unchanged();
    menu(REROLL);game_input(2);unchanged();
    menu(REROLL);game_input(1);game_input(2);
    assert(saved().seed!=715 && saved().year==0 && game_save_requested());
    game_init(715);
    TideWorld pre=saved();
    int i=pre.nation[1].capital;
    game_point(-1,TOP);game_point(0,300);
    game_point(i%W*5+2,TOP+i/W*5+2);
    for(int k=RAIN;k!=ERUPT;k=menu_next(k,1))game_input(1);
    game_input(2);assert(game_save_requested());
    assert(memcmp(pre.cell,saved().cell,N)!=0);
    snap();game_init(1);assert(game_load(a,len));unchanged();
    game_init(715);menu(ERUPT);
    for(int j=0;j<4;j++){game_input(0);game_input(1);hash();game_input(2);}
    assert(game_save_requested());
    game_tick(YEAR_MS);assert(saved().year==1);
    game_init(715);game_input(0);
    game_tick(2400);snap();uint32_t work=hash();assert(saved().jobs[0].work==3);
    game_tick(400);assert(hash()!=work);
    game_init(1234);assert(game_load(a,len));unchanged();
    assert(saved().jobs[0].work==3);game_tick(1600);assert(saved().jobs[0].work==5);
    // Exercise all pages, edge targeting, repeated intervention and saving.
    uint32_t x=0x1234abcd;
    for(int n=0;n<1200;n++){
        x=x*1664525u+1013904223u;
        game_tick((x>>16)%2319);
        if(n%11==0)game_point((n%2)*239,n%3?20:299);
        game_input((int)(x>>24)%8-1);game_status(n%102-1,n%127==0);
        if(n%3==0)assert(hash());
        if(n%71==0){
            snap();game_init(123);assert(game_load(a,len));unchanged();
        }
    }
    printf("Atlas game: PASS (%u byte saves, controls, time, all map layers, corruption)\n",len);
    return 0;
}
