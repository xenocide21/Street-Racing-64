#include <math.h>
#include <string.h>
#include "front.h"
#include "awards.h"
#include "city.h"
#include "demo.h"
#include "extras.h"
#include "game.h"
#include "derby.h"
#include "hud.h"
#include "netplay.h"
#include "opx_protocol.h"
#include "pads.h"
#include "sound.h"
#include "special.h"
#include "cup.h"
#include "track.h"
#include "ui.h"

#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))
#define DARK RGBA32(6, 8, 20, 205)
static const color_t GOLD = { 255, 206, 70, 255 }, LIT = { 255, 206, 70, 70 };

static int row; static float idle, age, shown_t = 9;
static struct { int cls, tier, race, veh; } pick = { CLASS_STREET, DEMO ? TIER_C : TIER_B, 0, 0 };          /* the lobby's: race is 0..13 of the set, veh counts those of the class and tier */

bool front_has_game(void) { return me.story.met || me.races || me.cash; }
float front_idle(void) { return idle; }
static bool skipped = true; bool front_skipped(void) { return skipped; }
void front_reveal(bool film) { hud_forget(); game_front(FRONT_TITLE); game.fade = 0; shown_t = film ? 0 : 3.2f; skipped = !film; idle = age = 0; }

/* ---------------------------------------------------------------- the scene behind it */
void front_place(car_t *car) { place_car(car, 3.2f, 196, 3.14159f); }

void front_camera(const car_t *car, float time, camera_t *cam)
{
    /* the title goes round the car; with a menu on the left, the car stands on the right */
    const bool menu = game.page != FRONT_TITLE; const float a = car->h + (menu ? .55f + .22f * sinf(time * .22f) : .5f + .75f * sinf(time * .13f)), r = menu ? 7.4f : 7.8f, s = sinf(a), c = cosf(a), side = menu ? 2.1f : 0;
    *cam = (camera_t){ car->x + s * r, car->y + (menu ? 1.5f : 1.05f) + .3f * sinf(time * .19f), car->z + c * r, car->x - c * side, car->y + (menu ? .8f : 1.5f), car->z + s * side, .95f, 0 };
}

/* ---------------------------------------------------------------- the lobby's lists */
static int lot(int *list) { int n = 0; for (int v = 0; v < NUM_VEHICLES; v++) if (vehicle_class(v) == pick.cls && VEHICLES[v].tier == pick.tier) list[n++] = v; return n; }
int front_vehicle(void) { int l[NUM_VEHICLES], n = lot(l); return l[pick.veh % n]; }
#define QUICK_RACES SET_ALL        /* and one more, a demolition derby and the endurance races, for who plays alone */
#define QUICK_ALONE (1 + SET_ENDURO)
int front_race(void)
{
    if (pick.race >= QUICK_RACES) { if (game.online) pick.race = 0; else if (pick.race > QUICK_RACES) return ENDURO_EVENT + race_set(pick.cls, pick.tier) * SET_ENDURO + pick.race - QUICK_RACES - 1; else { derby_event(&EVENTS[DUEL], pick.cls, pick.tier, .5f); return DUEL; } }
    static const struct { int first, each; } OF[] = { { 0, SET_RACES }, { TRACK_EVENT, SET_SPONSORS }, { HILL_EVENT, SET_HILLS }, { HWAY_EVENT, SET_HWAY }, { AIR_EVENT, SET_AIR }, { HILL_SPONSOR, SET_SPONSORS }, { AIR_SPONSOR, SET_SPONSORS }, { HWAY_SPEED, 1 }, { RALLY_EVENT, SET_SPONSORS } };
    int k = 0, r = pick.race; while (r >= OF[k].each) r -= OF[k++].each;
    return OF[k].first + race_set(pick.cls, pick.tier) * OF[k].each + r;
}
static bool not_here(void) { return DEMO && (pick.tier != TIER_C || demo_locked(front_race())); }
static int turn(int v, int d, int n) { return (v + d + n) % n; }

void front_lobby(void) { if (game.online) row = netplay.host ? (row == 4 ? 4 : 0) : row == 4 ? 4 : 3; }

/* ---------------------------------------------------------------- menus */
#define SCAN_MS 1500
static int lobbies(void) { const int n = net_lobby_count(); return n > 4 ? 4 : n; }
enum { M_CONTINUE, M_NEW, M_QUICK, M_NET, M_AWARDS, M_OPTIONS, M_FULL, PC_ONLY(M_RECORDINGS, M_QUIT,) M_ITEMS };
static int menu_items(int *item) { int n = 0; if (front_has_game()) item[n++] = M_CONTINUE; item[n++] = M_NEW; item[n++] = M_QUICK; if (net_present()) item[n++] = M_NET; if (front_has_game()) item[n++] = M_AWARDS; PC_ONLY(item[n++] = M_RECORDINGS;) item[n++] = M_OPTIONS; if (DEMO) item[n++] = M_FULL; PC_ONLY(item[n++] = M_QUIT;) return n; }
static int row_of(int what) { int item[M_ITEMS], n = menu_items(item); for (int k = 0; k < n; k++) if (item[k] == what) return k; return 0; }
static void go(int page, int at) { game.page = page; row = at; idle = 0; sound_play(SND_CHECK); }

/* the options, also those of the pause menu, which has two more: what L and D-pad up do is there for the layout that steers with them */
enum { O_MUSIC, O_FX, O_SPEED, O_PAD, O_SKILL, O_PINKS, O_POLICE, O_STEREO, O_PERF, O_BENCH, PC_ONLY(O_PC,) O_ITEMS };
static const char *const SKILL_SAYS[NUM_SKILLS] = { "RIVALS GIVE YOU ROOM", "A FAIR FIGHT", "FASTER, AND THEY BLOCK", "FLAT OUT, AND THEY SHOVE" };
bool front_perf; static bool in_pause, in_race;
static int option_items(int *item)
{
    int n = 0; for (int k = O_MUSIC; k <= O_POLICE; k++) item[n++] = k;
    if (in_pause) { if (me.ride[me.cur].stereo) item[n++] = O_STEREO; item[n++] = O_PERF; }
    if (!in_race && !DEMO) item[n++] = O_BENCH; PC_ONLY(item[n++] = O_PC;)
    return n;
}
static int option_on(void) { int item[O_ITEMS]; option_items(item); return item[row]; }
static bool step_options(int dx, int dy)         /* true: something to save was changed */
{
    int item[O_ITEMS]; const int n = option_items(item);
    if (dy) { row = turn(row, dy, n); sound_play(SND_MOVE); }
    const int what = item[row]; if (!dx || what == O_BENCH PC_ONLY(|| what == O_PC)) return false;
    switch (what) {
    case O_SPEED: me.set.mph ^= 1; break;
    case O_PAD: me.set.dpad ^= 1; break;
    case O_PINKS: me.set.pinks ^= 1; break;
    case O_POLICE: me.set.no_police ^= 1; break;
    case O_SKILL: me.set.skill += dx; break;
    case O_STEREO: me.radio ^= 1; break;
    case O_PERF: front_perf = !front_perf; sound_play(SND_MOVE); return false;
    default: { uint8_t *v = what == O_FX ? &me.set.quiet_fx : &me.set.quiet_music; int to = *v - dx; if (to < 0 || to > 10) return false; *v = to; }
    }
    sound_levels(1 - me.set.quiet_music * .1f, 1 - me.set.quiet_fx * .1f); sound_play(SND_MOVE); return true;
}

front_does_t front_step(joypad_buttons_t p, int dx, int dy, float dt)
{
    static bool changed; age += dt; shown_t += dt; idle = p.raw || dx || dy ? 0 : idle + dt;
    switch (game.page) {
    case FRONT_TITLE: {
        /* for those who press buttons to see what happens */
        static int far; const joypad_buttons_t was = p; const bool next[] = { was.d_up, was.d_up, was.d_down, was.d_down, was.d_left, was.d_right, was.d_left, was.d_right, was.b, was.a };
        if (p.raw && !DEMO) { far = next[far] ? far + 1 : p.d_up ? 1 + (far == 2) : 0; if (far == COUNT(next)) { far = 0; skipped = true; go(FRONT_EXTRAS, 0); sound_play(SND_WIN); break; } }
        if (p.start || p.a) skipped = true, far = 0, go(FRONT_MENU, 0);
        break; }
    case FRONT_EXTRAS:
        if (dy) { row = turn(row, dy, NUM_EXTRAS); sound_play(SND_MOVE); }
        if (p.a) { extras_switch(row); sound_play(extra_on(row) ? SND_GO : SND_CHECK); } else if (p.b || p.start) go(FRONT_TITLE, 0);
        break;
    case FRONT_AWARDS:
        awards_move(dx, dy); if (p.b || p.a || p.start) go(FRONT_MENU, row_of(M_AWARDS));
        break;
    case FRONT_MENU: {
        int item[M_ITEMS], n = menu_items(item); if (dy) { row = turn(row, dy, n); sound_play(SND_MOVE); }
        if (p.b) { go(FRONT_TITLE, 0); break; }
        if (!p.a && !p.start) break;
        if (item[row] == M_CONTINUE) { sound_play(SND_GO); return FRONT_PLAY; }
        if (item[row] == M_NEW) { if (front_has_game()) go(FRONT_ERASE, 0); else { sound_play(SND_GO); return FRONT_NEW; } }
        else if (item[row] == M_QUICK) { sound_play(SND_CHECK); row = 0; return FRONT_ENTER_LOBBY; }
        else if (DEMO && item[row] == M_FULL) demo_ask(ASK_GAME);
        else if (item[row] == M_AWARDS) { awards_open(); go(FRONT_AWARDS, 0); }
        PC_ONLY(else if (item[row] == M_RECORDINGS) pc_page(PAGE_PC_RECORDINGS); else if (item[row] == M_QUIT) pc_quit(); else if (item[row] == M_NET && !pc_connected()) pc_page(PAGE_PC_NETCART);) else if (item[row] == M_NET) { extras_off(); go(FRONT_NET, 0); netplay_do(NC_SCAN, SCAN_MS); }
        else { changed = false; go(FRONT_OPTIONS, 0); }
        break; }
    case FRONT_ERASE:
        if (dy) { row ^= 1; sound_play(SND_MOVE); }
        if (p.b || (p.a && !row)) go(FRONT_MENU, 0); else if (p.a) { sound_play(SND_GO); return FRONT_NEW; }
        break;
    case FRONT_OPTIONS:
        in_pause = in_race = false; changed |= step_options(dx, dy); PC_ONLY(if (p.a && option_on() == O_PC) { pc_page(PAGE_PC_SETTINGS); break; }) if (p.b || p.a || p.start) { if (changed) save_store(); if (option_on() == O_BENCH && !p.b) { sound_play(SND_GO); return FRONT_BENCH; } go(FRONT_MENU, row_of(M_OPTIONS)); }
        break;
    case FRONT_NET: {
        const int found = lobbies(), state = net_state(); if (row >= 2 + found) row = 1;
        if (state == NS_HOSTING || state == NS_LOBBY || netplay.on) { go(FRONT_SEATS, 0); break; }
        if (dy) { row = turn(row, dy, 2 + found); sound_play(SND_MOVE); }
        static float again; again = row == 1 && !netplay_doing() ? again + dt : 0;         /* looks again while FIND A GAME is picked */
        if (netplay_doing()) break;
        if (again > 2) netplay_do(NC_SCAN, SCAN_MS);
        if (p.b) { go(FRONT_MENU, row_of(M_NET)); break; }
        if (!p.a && !p.start) break;
        sound_play(SND_CHECK); if (row == 0) netplay_do(NC_HOST, NET_MAX_NODES); else if (row == 1) netplay_do(NC_SCAN, SCAN_MS); else netplay_do(NC_JOIN, row - 2);
        break; }
    case FRONT_SEATS: {
        /* NetCart's own lobby: who is in is settled here, the races in the lobby after it */
        const int state = net_state(); if (netplay.on) {
            if (netplay.mode == NM_NONE) break;            /* a guest hears from the host what it will be */
            sound_play(SND_GO); if (netplay.mode == NM_CITY) return FRONT_PLAY;
            row = net_is_host() ? 0 : 3; return FRONT_ENTER_LOBBY;
        }
        if (netplay_doing()) break;
        if (state != NS_HOSTING && state != NS_LOBBY) { go(FRONT_NET, 0); break; }
        if (p.b) { sound_play(SND_MOVE); netplay_do(NC_LEAVE, 0); break; }
        const unsigned in = net_peers(), ready = net_ready_mask();
        if (state == NS_LOBBY) { if (net_node() >= 0 && !(ready >> net_node() & 1)) netplay_do(NC_READY, 1); }        /* a guest has nothing to decide yet */
        else if (dy) { row ^= 1; sound_play(SND_MOVE); }
        else if (p.start || p.a) { const bool ok = (in & (in - 1)) && (in & ready) == in; sound_play(ok ? SND_CHECK : SND_NO); if (ok) { netplay.mode = row ? NM_RACES : NM_CITY; netplay_do(NC_START, 0); } }
        break; }
    case FRONT_LOBBY: {
        int l[NUM_VEHICLES];
        if (game.online) {
            const int low = netplay.host ? 0 : 3;         /* the host picks the race, everyone their vehicle */
            if (!netplay.host && (pick.cls != netplay.pick.cls || pick.tier != netplay.pick.tier) && netplay.pick.tier) { pick.cls = netplay.pick.cls; pick.tier = netplay.pick.tier; pick.veh = 0; netplay.ready = false; }
            if (!netplay.host) pick.race = netplay.pick.race;
            if (row < low) row = low;
            if (dy) { row = low + turn(row - low, dy, 5 - low); sound_play(SND_MOVE); }
            if (dx && row == 3) netplay.ready = false;
        }
        else if (dy) { row = turn(row, dy, 5); sound_play(SND_MOVE); }
        if (dx && row < 4) {
            sound_play(SND_MOVE);
            if (row == 0) { pick.cls = pick.cls == CLASS_HEAVY ? CLASS_STREET : CLASS_HEAVY; pick.veh = 0; } else if (row == 1) { pick.tier = TIER_C + turn(pick.tier - TIER_C, dx, 4); pick.veh = 0; }
            else if (row == 2) pick.race = turn(pick.race, dx, QUICK_RACES + (game.online ? 0 : QUICK_ALONE)); else pick.veh = turn(pick.veh, dx, lot(l));
        }
        if (game.online) {
            netplay.pick = (netpick_t){ pick.cls, pick.tier, pick.race };
            if (p.start || (p.a && row == 4)) {
                if (!netplay.host) { netplay.ready ^= 1; sound_play(SND_CHECK); }
                else if (netplay_all_ready()) netplay_start(front_race(), 15); else sound_play(SND_NO);
            } else if (p.a) { row++; sound_play(SND_MOVE); }
            else if (p.b && !netplay_doing()) { sound_play(SND_CHECK); netplay_do(netplay.host ? NC_END_GAME : NC_LEAVE, 0); }
            break;
        }
        if (DEMO && (p.start || (p.a && row == 4)) && not_here()) { demo_ask(ASK_QUICK); break; }
        if (p.start || (p.a && row == 4)) { sound_play(SND_GO); return FRONT_RACE; }
        if (p.a) { row++; sound_play(SND_MOVE); } else if (p.b) { sound_play(SND_CHECK); row = row_of(M_QUICK); return FRONT_LEAVE_LOBBY; }
        break; }
    }
    return FRONT_STAY;
}

/* ---------------------------------------------------------------- pictures */
static sprite_t *sign; static int unseen;             /* the logo, and for how many frames nobody has drawn it */
void front_frame(void) { if (sign && ++unseen > 8) { sprite_free(sign); sign = NULL; } }        /* it takes 90 KB, which a race can use better */
void front_forget(void) { if (sign) sprite_free(sign); sign = NULL; }
static void logo(float x, float y, float scale)
{
    if (!sign) { if (!hud_room(96 << 10)) return; sign = sprite_load("rom:/gfx/logo.sprite"); }        /* better no logo than no game */
    const sprite_t *s = sign; unseen = 0;
    rdpq_set_mode_standard(); rdpq_mode_alphacompare(40); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_mode_filter(scale == 1 ? FILTER_POINT : FILTER_BILINEAR);
    rdpq_sprite_blit(sign, x - s->width * scale / 2, y, &(rdpq_blitparms_t){ .scale_x = scale, .scale_y = scale });
}

static void line(float x, float y, const char *s, bool on)
{
    hud_flat(); if (on) { hud_box(x - 10, y - 13, x + 122 + (x > 30) * 60, y + 5, LIT); hud_box(x - 10, y - 13, x - 8, y + 5, GOLD); }
    hud_text(F_HEAD, on ? S_GOLD : S_WHITE, ALIGN_LEFT, x, y, s);
}

static void options(float x0, float x1, float y, float each)
{
    static const char *const N[] = { "MUSIC", "EFFECTS", "SPEED IN", "CONTROLS", "DIFFICULTY", "RIVAL PINK SLIPS", "POLICE", "STEREO", "FRAME COUNTER", "BENCHMARK" PC_ONLY(, "PICTURE, KEYS, SOUND" ) }; int item[O_ITEMS]; const int n = option_items(item);
    for (int k = 0; k < n; k++) {
        const bool on = k == row; const int what = item[k]; const float v = y + k * each; hud_flat(); hud_box(x0, v - each / 2 + 2, x1, v + each / 2 - 1, on ? LIT : RGBA32(30, 36, 62, 170)); PC_ONLY(if (what == O_BENCH || what == O_PC) HOT(x0, v - each / 2, x1, v + each / 2, k, row); else HOT_VALUE(x0, v - each / 2, x1, v + each / 2, k, row);)
        if (what <= O_FX) { const int full = 10 - (what == O_FX ? me.set.quiet_fx : me.set.quiet_music); for (int b = 0; b < 10; b++) hud_box(x1 - 68 + b * 6, v - 3 - b * .4f, x1 - 64 + b * 6, v + 4, b < full ? GOLD : RGBA32(74, 84, 122, 255)); }
        else if (what == O_BENCH) hud_text(F_SMALL, on ? S_GOLD : S_DIM, ALIGN_RIGHT, x1 - 8, v + 3, "A: START"); PC_ONLY(else if (what == O_PC) hud_text(F_SMALL, on ? S_GOLD : S_DIM, ALIGN_RIGHT, x1 - 8, v + 3, "MORE..");)
        else hud_text(F_SMALL, S_GOLD, ALIGN_RIGHT, x1 - 8, v + 3, what == O_SPEED ? me.set.mph ? "MPH" : "KM/H" : what == O_PAD ? me.set.dpad ? "D-PAD" : "STANDARD" : what == O_SKILL ? SKILL_NAME[set_skill(&me.set)] : (what == O_PINKS ? me.set.pinks : what == O_POLICE ? !me.set.no_police : what == O_STEREO ? me.radio : front_perf) ? "ON" : "OFF");
        hud_text(F_SMALL, on ? S_GOLD : S_WHITE, ALIGN_LEFT, x0 + 6, v + 3, N[what]);
    }
}

/* the way a race goes, from above */
static void route(const event_t *e, float cx, float cy, float half)
{
    if (e->type == RT_DERBY) {          /* the ring, and everybody in it */
        hud_flat(); for (int k = 0; k < 40; k++) { const float a = k * .15708f; rdpq_set_prim_color(k / 2 & 1 ? RGBA32(240, 236, 230, 255) : RGBA32(230, 60, 50, 255)); rdpq_fill_rectangle(cx + sinf(a) * half * .92f - 1, cy + cosf(a) * half * .6f - 1, cx + sinf(a) * half * .92f + 2, cy + cosf(a) * half * .6f + 2); }
        for (int k = 0; k < DERBY_CARS; k++) { const float a = k * .7854f, x = cx + sinf(a) * half * .55f, y = cy + cosf(a) * half * .34f; hud_box(x - 2, y - 2, x + 2, y + 2, k ? RGBA32(90, 230, 110, 255) : GOLD); }
        return;
    }
    if (e->layout) { ui_layout(e->layout, cx, cy, half / 360); return; }
    const float w = streets.xs[streets.nx - 1], S = half / 400, oy = (streets.zs[0] + streets.zs[streets.nz - 1]) / 2; (void)w;
    hud_flat(); rdpq_set_prim_color(RGBA32(64, 84, 140, 255));
    for (int k = 0; k < streets.nx; k++) rdpq_fill_rectangle(cx + streets.xs[k] * S, cy + (streets.zs[0] - oy) * S, cx + streets.xs[k] * S + 1, cy + (streets.zs[streets.nz - 1] - oy) * S + 1);
    for (int k = 0; k < streets.nz; k++) rdpq_fill_rectangle(cx + streets.xs[0] * S, cy + (streets.zs[k] - oy) * S, cx + streets.xs[streets.nx - 1] * S + 1, cy + (streets.zs[k] - oy) * S + 1);
    rdpq_set_prim_color(GOLD);
    #define AT(k, a, b) const float a = cx + streets.xs[(int)e->at[(k) % e->n][0]] * S, b = cy + (streets.zs[(int)e->at[(k) % e->n][1]] - oy) * S
    for (int k = 0; k < e->n - (e->type != RT_CIRCUIT); k++) { AT(k, x0, y0); AT(k + 1, x1, y1); rdpq_fill_rectangle(fminf(x0, x1) - .5f, fminf(y0, y1) - .5f, fmaxf(x0, x1) + 1.5f, fmaxf(y0, y1) + 1.5f); }
    AT(0, sx, sy); rdpq_set_prim_color(RGBA32(255, 80, 90, 255)); rdpq_fill_rectangle(sx - 2, sy - 2, sx + 3, sy + 3);
}

/* who is here, and what they are doing */
static void players(float x0, float y0, float x1)
{
    hud_flat(); hud_box(x0, y0, x1, y0 + 14 + 4 * 18, DARK); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, x0 + 6, y0 + 10, "PLAYERS");
    for (int s = 0; s < NET_MAX_NODES; s++) {
        const netplayer_t *p = &netplay.player[s]; const float y = y0 + 21 + s * 18; hud_flat(); hud_box(x0 + 6, y - 6, x0 + 9, y + 9, p->here ? netplay_color(s) : RGBA32(60, 66, 90, 255));
        hud_text(F_SMALL, p->here ? s == netplay.seat ? S_GOLD : S_WHITE : S_DIM, ALIGN_LEFT, x0 + 13, y, p->here ? p->name : "BOT"); if (!p->here) continue;
        hud_text(F_SMALL, S_DIM, ALIGN_LEFT, x0 + 13, y + 8, VEHICLES[p->veh].model);
        hud_text(F_SMALL, p->racing ? S_BLUE : p->ready || !s ? S_GREEN : S_DIM, ALIGN_RIGHT, x1 - 5, y + 8, p->racing ? "RACING" : !s ? "HOST" : p->ready ? "READY" : "...");
    }
}

static void net_page(void)
{
    char b[48]; if (game.page == FRONT_NET) hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 22, 92, "NETCART");
    if (game.page == FRONT_SEATS) {
        const unsigned in = net_peers(), ready = net_ready_mask(); const bool host = net_is_host(); int n = 0;
        static net_player_t who[NET_MAX_NODES]; static float seen; if (age - seen > .5f || age < seen) { seen = age; for (int s = 0; s < NET_MAX_NODES; s++) net_player(s, &who[s]); }
        for (int s = 0; s < NET_MAX_NODES; s++) {
            const bool here = in >> s & 1; const float y = 88 + s * 16; n += here; hud_flat(); hud_box(18, y - 9, 154, y + 5, RGBA32(30, 36, 62, 170)); hud_box(18, y - 9, 20, y + 5, here ? netplay_color(s) : RGBA32(60, 66, 90, 255));
            snprintf(b, sizeof b, "%s", here && who[s].present ? who[s].name : here ? "..." : "FREE"); for (char *c = b; *c; c++) if (*c == '$' || *c == '^') *c = ' ';
            hud_text(F_SMALL, here ? s == net_node() ? S_GOLD : S_WHITE : S_DIM, ALIGN_LEFT, 26, y, b); if (here && !s) hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 150, y, "HOST");
        }
        const bool all = n > 1 && (in & ready) == in;
        if (!host) hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 22, 160, "WAITING FOR THE HOST");
        else {
            line(28, 164, "CAMPAIGN", row == 0); line(28, 184, "QUICK RACES", row == 1); HOT(18, 151, 154, 170, 0, row); HOT(18, 171, 154, 190, 1, row);
            hud_text(F_SMALL, all ? S_GREEN : S_BLUE, ALIGN_LEFT, 22, 203, !all ? "WAITING FOR PLAYERS" : row ? "PICK RACES FROM A MENU" : "EVERYONE IN YOUR CITY");
        }
        hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, 219, "B: LEAVE");
    } else {
        const int doing = netplay_doing(); static int found; if (doing != NC_SCAN) found = lobbies(); line(28, 114, "HOST A GAME", row == 0); line(28, 134, "FIND A GAME", row == 1); HOT(18, 101, 154, 120, 0, row); HOT(18, 121, 154, 140, 1, row);
        static net_lobby_t l[4]; static float seen; if (doing != NC_SCAN && (age - seen > .5f || age < seen)) { seen = age; for (int k = 0; k < found; k++) net_lobby(k, &l[k]); }
        for (int k = 0; k < found; k++) {
            const float y = 152 + k * 12; const bool on = row == k + 2; HOT(18, y - 8, 154, y + 4, k + 2, row); if (on) { hud_flat(); hud_box(18, y - 8, 154, y + 3, LIT); }
            snprintf(b, sizeof b, "%s", l[k].name); for (char *c = b; *c; c++) if (*c == '$' || *c == '^') *c = ' ';
            hud_text(F_SMALL, on ? S_GOLD : S_WHITE, ALIGN_LEFT, 28, y, b); sprintf(b, l[k].in_game ? "PLAYING" : "%d/%d", l[k].players, l[k].max_players); hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 150, y, b);
        }
        if (found && (!doing || doing == NC_SCAN)) { } else if (doing == NC_SCAN) hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 28, 152, "LOOKING..."); else if (doing) hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 28, 202, "ONE MOMENT..."); else if (!found) hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 28, 152, "NO GAMES FOUND YET");
        hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, 219, "A: CHOOSE    B: BACK");
    }
    if (netplay.say_t > 0) hud_text(F_SMALL, S_RED, ALIGN_LEFT, 22, game.page == FRONT_SEATS ? 150 : 205, netplay.say);
}

static void lobby(void)
{
    static const char *const N[] = { "CLASS", "TIER", "RACE", "VEHICLE" }, *const TYPE[] = { "SPRINT", "CIRCUIT", "DRAG", "DRIFT", "DUEL", "SPEED TRAPS", "DERBY" }; char b[64];
    const event_t *e = &EVENTS[front_race()]; const vehicle_t *v = &VEHICLES[front_vehicle()];
    hud_flat(); hud_box(12, 12, 160, 228, DARK); hud_box(12, 12, 160, 14, GOLD); hud_box(226, 12, 308, 96, DARK);
    hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 20, 32, game.online ? "NETCART RACE" : "QUICKPLAY"); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, 43, game.online ? netplay.host ? "YOU PICK THE RACE" : "THE HOST PICKS THE RACE" : "STOCK VEHICLES, ANY RACE");
    char tier[4] = { " CBAS"[pick.tier], 0 }; const char *const now[] = { pick.cls == CLASS_HEAVY ? "HEAVY" : "STREET", tier, e->name, v->model };
    for (int k = 0; k < 4; k++) {
        const bool on = k == row; const float y = 62 + k * 28; HOT_VALUE(16, y - 8, 156, y + 16, k, row); hud_flat(); hud_box(16, y - 8, 156, y + 16, on ? LIT : RGBA32(30, 36, 62, 170)); if (on) hud_box(16, y - 8, 18, y + 16, GOLD);
        hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 24, y, N[k]); hud_text(F_SMALL, on ? S_GOLD : S_WHITE, ALIGN_LEFT, 24, y + 11, now[k]); if (on) hud_text(F_SMALL, S_GOLD, ALIGN_RIGHT, 152, y, "<  >"); else if (game.online && !netplay.host && k < 3) hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 152, y, "HOST");
    }
    if (e->type == RT_DERBY) strcpy(b, "8 CARS, ONE WINNER"); else if (e->type == RT_DRIFT) sprintf(b, "DRIFT, %d TO WIN", race_target(e, 0, game_skill())); else if (e->type == RT_CIRCUIT) sprintf(b, e->pits ? "ENDURANCE, %d %s" : "CIRCUIT, %d %s", e->laps, e->laps == 1 ? "LAP" : "LAPS"); else if (e->type == RT_DRAG) sprintf(b, "DRAG, %s MILE", e->dist > 402 ? "HALF" : e->dist ? "EIGHTH" : "QUARTER"); else if (e->type == RT_SPEED) sprintf(b, "SPEED TRAPS, %d TO WIN", race_target(e, 0, game_skill())); else sprintf(b, "%s", TYPE[e->type]);
    hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 20, 180, b); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 20, 190, (const char *[]){ [IN_CITY] = "IN THE CITY", [AT_RACEWAY] = "AT THE RACEWAY", [ON_HILLS] = "ON THE HILLSIDE", [ON_HIGHWAY] = "ON THE HIGHWAY", [AT_AIRPORT] = "AT THE AIRPORT", [AT_DERBY] = "AT THE RUST BOWL", [AT_RALLY] = "AT THE RALLY PARK", [AT_DRIFT] = EVENTS[front_race()].layout ? drift_place(EVENTS[front_race()].layout) : "" }[race_venue(front_race())]);
    route(e, 267, 54, 36); HOT(18, 199, 150, 217, 4, row);
    if (game.online) {
        const bool all = netplay_all_ready(); line(28, 212, !netplay.host ? netplay.ready ? "READY!" : "READY?" : all ? "START RACE" : "WAITING", row == 4); players(186, 142, 308);
        if (netplay.say_t > 0) hud_text(F_SMALL, S_RED, ALIGN_LEFT, 20, 198, netplay.say);
        return;
    }
    line(28, 212, not_here() ? "FULL GAME" : "START RACE", row == 4);
    sprintf(b, "%s %s", MAKE_NAME[v->make], v->model); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 302, 214, b); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 302, 225, v->body);
}

void front_draw(void)
{
    if (game.page == FRONT_LOBBY) { lobby(); return; }
    if (game.page == FRONT_AWARDS) { awards_draw(); return; }
    if (game.page == FRONT_TITLE) {
        /* after the film: the logo comes down out of a flash onto black, then the city comes up behind it */
        const float t = shown_t, slam = CLAMP(t / .16f, 0, 1), ring = t > .16f && t < .8f ? (.8f - t) * 7 : 0, black = CLAMP((3.0f - t) / 1.5f, 0, 1);
        if (black > .01f) { hud_flat(); hud_box(0, 0, 320, 240, RGBA32(0, 0, 0, (int)(black * 255))); }
        const float k = 1 + 2.2f * (1 - slam) * (1 - slam); logo(160 + ring * sinf(t * 95), 74 - 46 * k + ring * cosf(t * 81), k);
        const float sweep = (t - .9f) * 420 - 30; if (sweep > -30 && sweep < 330) { hud_flat(); for (int q = 0; q < 6; q++) hud_box(sweep + q * 3, 30, sweep + q * 3 + 3, 118, RGBA32(255, 255, 255, 18 + 12 * (q < 3 ? q : 5 - q))); }
        if (t < .5f) { hud_flat(); hud_box(0, 0, 320, 240, RGBA32(255, 252, 244, (int)(255 * (1 - t / .5f)))); }
        if (t > 1.0f && t < 6.5f) hud_text(F_HEAD, S_BLUE, ALIGN_CENTER, 160, 142, "THE CITY IS YOURS.");
        const float p = .5f + .5f * sinf(age * 4); if (t > 3 && p > .12f) hud_text(F_HEAD, p > .55f ? S_GOLD : S_WHITE, ALIGN_CENTER, 160, 200, "PRESS START");
        hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 304, 228, "V" VERSION); return;
    }
    hud_flat(); hud_box(12, 12, 160, 228, DARK); hud_box(12, 12, 160, 14, GOLD); logo(86, 20, .5f);
    if (game.page == FRONT_MENU) {
        static const char *const N[] = { "CONTINUE", "NEW GAME", "QUICKPLAY", "NETCART", "ACHIEVEMENTS", "OPTIONS", "FULL GAME" PC_ONLY(, "RECORDINGS", "QUIT") }; int item[M_ITEMS], n = menu_items(item); char b[64];
        for (int k = 0; k < n; k++) line(28, PICK((n > 7 ? 82 : n > 6 ? 84 : 92) + k * (n > 7 ? 14.4f : n > 6 ? 15.6f : 19), (n > 4 ? 92 : 96) + k * (n > 5 ? 19 : n > 4 ? 22 : 24)), N[item[k]], k == row); PC_ONLY(for (int k = 0; k < n; k++) { const float y = (n > 7 ? 82 : n > 6 ? 84 : 92) + k * (n > 7 ? 14.4f : n > 6 ? 15.6f : 19); HOT(18, y - 12, 150, y + (n > 6 ? 3.6f : 7), k, row); })
        const char *say = "PICK A RACE AND GO"; if (item[row] == M_NET) say = "RACE WITH UP TO 3 OTHERS"; else if (item[row] == M_AWARDS) say = "WHAT YOU HAVE DONE"; else if (item[row] == M_CONTINUE) { sprintf(b, "CHAPTER %d   REP %ld", me.story.chapter < 8 ? me.story.chapter + 1 : 8, (long)me.rep); say = b; } else if (item[row] == M_NEW) say = "START FROM NOTHING"; else if (item[row] == M_FULL) say = "ALL OF IT, TO DOWNLOAD"; else if (item[row] == M_OPTIONS) say = "SOUND, CONTROLS, RIVALS"; PC_ONLY(else if (item[row] == M_RECORDINGS) say = "YOUR VIDEOS AND CLIPS"; else if (item[row] == M_QUIT) say = "SEE YOU ON THE STREET";)
        hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 22, 202, say); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, 219, "A: CHOOSE    B: BACK");
    } else if (game.page == FRONT_NET || game.page == FRONT_SEATS) net_page();
    else if (game.page == FRONT_EXTRAS) {
        hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 22, 90, "YOU FOUND IT!");
        for (int k = 0; k < NUM_EXTRAS; k++) { const float y = 104 + k * 13; HOT(16, y - 9, 156, y + 4, k, row); if (k == row) { hud_flat(); hud_box(16, y - 8, 156, y + 4, LIT); } hud_text(F_SMALL, k == row ? S_GOLD : S_WHITE, ALIGN_LEFT, 22, y, EXTRA_NAME[k][0]); hud_text(F_SMALL, extra_on(k) ? S_GREEN : S_DIM, ALIGN_RIGHT, 152, y, extra_on(k) ? "ON" : "OFF"); }
        hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 22, 200, EXTRA_NAME[row][1]); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, 211, "NOTHING IS SAVED NOW"); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, 222, "A: SWITCH    B: BACK");
    } else if (game.page == FRONT_ERASE) {
        hud_text(F_HEAD, S_RED, ALIGN_LEFT, 22, 96, "NEW GAME?"); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 22, 112, "IT REPLACES YOUR SAVE:"); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 22, 123, "VEHICLES, MONEY, REP"); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 22, 134, "AND CAMPAIGN ARE GONE.");
        line(28, 164, "KEEP MY SAVE", row == 0); line(28, 188, "START AGAIN", row == 1); HOT(18, 151, 150, 170, 0, row); HOT(18, 175, 150, 194, 1, row);
    } else { hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 22, 92, "OPTIONS"); options(16, 156, PC ? 103 : 104, PC ? 11.6f : 13.2f); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 22, 208, option_on() == O_SKILL ? SKILL_SAYS[set_skill(&me.set)] : option_on() == O_POLICE ? me.set.no_police ? "NOBODY STOPS YOU" : "SPEED OR RACE, AND THEY COME" : option_on() == O_PINKS ? me.set.pinks ? "RIVALS RACE FOR CARS" : "RIVALS RACE FOR CASH" : option_on() != O_PAD ? "" : me.set.dpad ? pads_on() ? "THE D-PAD STEERS TOO" : "D-PAD STEERS, L DRIFTS" : "THE STICK STEERS"); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, 219, "B: BACK"); }
}

/* ---------------------------------------------------------------- pause */
static enum { P_MENU, P_CONTROLS, P_OPTIONS, P_AWARDS } leaf; static bool set_changed; static int stored;       /* 1: saved by hand just now, 2: no chip to save to */
/* driving about, in a race, and in a time trial */
static const char *const PAUSED[3][9] = { { "RESUME", "BACK ON THE ROAD", "SAVE GAME", "PHOTO MODE", "ACHIEVEMENTS", "CONTROLS", "OPTIONS", "BACK TO THE START", "TITLE SCREEN" }, { "RESUME", "BACK ON THE ROUTE", "PHOTO MODE", "CONTROLS", "OPTIONS", "LEAVE THE RACE" }, { "RESUME", "START AGAIN", "PHOTO MODE", "CONTROLS", "OPTIONS", "LEAVE THE TIME TRIAL" } };
static const uint8_t DOES[3][9] = { { PAUSE_RESUME, PAUSE_ROAD, 102, PAUSE_PHOTO, 103, 100, 101, PAUSE_START, PAUSE_TITLE }, { PAUSE_RESUME, PAUSE_ROUTE, PAUSE_PHOTO, 100, 101, PAUSE_LEAVE }, { PAUSE_RESUME, PAUSE_AGAIN, PAUSE_PHOTO, 100, 101, PAUSE_LEAVE } };

void pause_open(void) { leaf = P_MENU; row = 0; set_changed = false; stored = 0; }

pause_does_t pause_step(joypad_buttons_t p, int dx, int dy, bool racing)
{
    if (p.start) { if (set_changed) save_store(); return PAUSE_RESUME; }
    if (leaf == P_AWARDS) { awards_move(dx, dy); if (p.a || p.b) { leaf = P_MENU; row = 4; sound_play(SND_CHECK); } return PAUSE_STAY; }
    in_pause = true; in_race = racing;
    if (leaf == P_CONTROLS) { if (dx) { me.set.dpad ^= 1; set_changed = true; sound_play(SND_MOVE); } if (p.a || p.b) { leaf = P_MENU; sound_play(SND_MOVE); } return PAUSE_STAY; }
    if (leaf == P_OPTIONS) { set_changed |= step_options(dx, dy); PC_ONLY(if (p.a && option_on() == O_PC) { pc_page(PAGE_PC_SETTINGS); return PAUSE_STAY; }) if (p.a && option_on() == O_BENCH) { if (set_changed) game.saved = save_store(); sound_play(SND_CHECK); return PAUSE_BENCH; } if (p.a || p.b) { leaf = P_MENU; row = 0; sound_play(SND_MOVE); } return PAUSE_STAY; }
    if (dy) { row = turn(row, dy, racing ? 6 : 9); stored = 0; sound_play(SND_MOVE); }
    if (!p.a && !p.b) return PAUSE_STAY;
    int d = p.b ? PAUSE_RESUME : DOES[racing ? 1 + game.trial : 0][row]; if (d != 102) sound_play(SND_CHECK);
    if (d == 102) { game.saved = save_store(); stored = extras ? 3 : game.saved ? 1 : 2; set_changed = false; sound_play(game.saved ? SND_WIN : SND_NO); return PAUSE_STAY; }
    if (d == 103) { leaf = P_AWARDS; awards_open(); return PAUSE_STAY; }
    if (d >= 100) { leaf = d == 100 ? P_CONTROLS : P_OPTIONS; row = 0; return PAUSE_STAY; }
    if (set_changed || d == PAUSE_TITLE) game.saved = save_store();
    return d;
}

/* the controls page for a controller on an OPX: its own names, and how far its pedals are down */
static void controls_opx(void)
{
    const bool soft = pads_pressure(), analog = pads_analog();
    char gas[24], brake[24], view[24], map[24], camp[48];
    const char *const south = pads_key(OPX_BTN_SOUTH), *const west = pads_key(OPX_BTN_WEST), *const select = pads_key(OPX_BTN_SELECT);
    sprintf(gas, soft ? "%s OR %s" : "%s", pads_key(OPX_BTN_R2), south); sprintf(brake, soft ? "%s OR %s" : "%s", pads_key(OPX_BTN_L2), west);
    sprintf(view, "%s/%s", pads_key(OPX_BTN_NORTH), pads_key(OPX_BTN_EAST)); sprintf(map, soft ? "%s" : "%s, %s", soft ? select : west, select); sprintf(camp, "CITY MAP. THERE, %s: CAMPAIGN", pads_key(OPX_BTN_R1));
    const char *const L[][2] = { { me.set.dpad ? "L STICK, D-PAD" : "L STICK", "STEER" }, { gas, analog ? "GAS, BY PRESSURE" : "GAS" }, { brake, analog ? "BRAKE / REVERSE, BY PRESSURE" : "BRAKE / REVERSE" }, { pads_key(OPX_BTN_L1), "HANDBRAKE. DRAG RACES: SHIFT UP" }, { pads_key(OPX_BTN_R1), "NITROUS" }, { pads_key(OPX_BTN_L3), "HORN" },
        { view, "CAMERA / LOOK BACK" }, { map, camp }, { soft ? "R STICK RIGHT" : south, "ENTER A PLACE, CHALLENGE A RIVAL" }, { "IN OPTIONS", "STEREO, FRAME COUNTER" } };
    char name[29]; snprintf(name, sizeof name, "%s", pads_name()); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 48, 76, name);
    for (int k = 0; k < COUNT(L); k++) { hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 48, 90 + k * 10, L[k][0]); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 134, 90 + k * 10, L[k][1]); }
    carinput_t in = { 0 }; pads_drive(&in); hud_flat();
    hud_box(74, 187, 164, 193, RGBA32(74, 84, 122, 255)); hud_box(210, 187, 300, 193, RGBA32(74, 84, 122, 255)); hud_box(74, 187, 74 + 90 * in.throttle, 193, GOLD); hud_box(210, 187, 210 + 90 * in.brake, 193, GOLD);
    hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 48, 193, "GAS"); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 172, 193, "BRAKE");
}

void pause_draw(bool racing)
{
    if (leaf == P_AWARDS) { awards_draw(); return; }
    hud_flat(); hud_box(38, 40, 306, 200, RGBA32(6, 8, 20, 215)); hud_box(38, 40, 306, 42, RGBA32(90, 200, 255, 255));
    hud_text(F_HEAD, S_BLUE, ALIGN_LEFT, 48, 62, leaf == P_CONTROLS ? "CONTROLS" : leaf == P_OPTIONS ? "OPTIONS" : "PAUSED"); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 300, 54, "V" VERSION);
    if (leaf == P_CONTROLS) {
        const bool pad = me.set.dpad;
        if (pads_on()) { controls_opx(); return; }
        const char *const L[][2] = { { pad ? "D-PAD, STICK" : "STICK", "STEER" }, { "A", "GAS" }, { "B", "BRAKE / REVERSE" }, { pad ? "L OR Z" : "Z", "HANDBRAKE. DRAG RACES: SHIFT UP" }, { "R", "NITROUS" }, { "C LEFT", "CITY MAP. THERE, R: CAMPAIGN" }, { "C RIGHT", "ENTER A PLACE, CHALLENGE A RIVAL" },
            { "C UP / DOWN", "CAMERA / LOOK BACK" }, { pad ? "OPTIONS" : "D-PAD UP", "STEREO ON OR OFF, IF FITTED" }, { pad ? "OPTIONS" : "L", "FRAME COUNTER" } };
        hud_flat(); hud_box(118, 66, 300, 80, LIT); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 209, 76, pad ? "<  LAYOUT: D-PAD  >" : "<  LAYOUT: STANDARD  >");
        for (int k = 0; k < COUNT(L); k++) { hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 48, 92 + k * 11, L[k][0]); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 122, 92 + k * 11, L[k][1]); }
        return;
    }
    if (leaf == P_OPTIONS) {
        options(60, 284, PC ? 73 : 74, PC ? 11.2f : 12.4f); if (option_on() == O_SKILL) hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 66, 195, in_race ? "COUNTS FROM THE NEXT RACE" : SKILL_SAYS[set_skill(&me.set)]); else if (option_on() == O_POLICE) hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 66, 195, me.set.no_police ? "NOBODY STOPS YOU" : "SPEED OR RACE IN THE STREETS, AND THEY COME"); else if (option_on() == O_PINKS) hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 66, 195, "BEAT A RIVAL, KEEP THE CAR. OR LOSE YOURS");
        return;
    }
    for (int k = 0; k < (racing ? 6 : 9); k++) line(64, racing ? 86 + k * 19 : 80 + k * 14.2f, racing && k == 5 && special_stakes(race.event) ? "LEAVE AND LOSE YOUR CAR" : racing && k == 5 && cup.on ? "GIVE UP THE CUP" : PAUSED[racing ? 1 + game.trial : 0][k], k == row); PC_ONLY(for (int k = 0; k < (racing ? 6 : 9); k++) { const float y = racing ? 86 + k * 19 : 80 + k * 14.2f; HOT(54, y - (racing ? 13 : 10), 246, y + (racing ? 6 : 4.2f), k, row); })
    if (stored) hud_text(F_SMALL, stored == 1 ? S_GOLD : S_RED, ALIGN_RIGHT, 298, 108, stored == 1 ? "GAME SAVED" : stored == 3 ? "NOT WITH THESE ON" : "NO SAVE CHIP");
}
