#include <math.h>
#include <string.h>
#include "pads.h"
#include "bench.h"
#include "derby_show.h"
#include "bowl.h"
#include "enduro.h"
#include "pits_show.h"
#include "campaign.h"
#include "cup.h"
#include "city.h"
#include "demo.h"
#include "extras.h"
#include "game.h"
#include "finds.h"
#include "home.h"
#include "hud.h"
#include "nav.h"
#include "netplay.h"
#include "render.h"
#include "special.h"
#include "police_show.h"
#include "track.h"
#include "traffic.h"
#include "ui.h"
#include "front.h"

#define DARK RGBA32(6, 8, 20, 215)
static const color_t GOLD = { 255, 206, 70, 255 };
static const char *const PLACE[] = { "", "1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "7TH", "8TH" };
static sprite_t *icons[7], *badges;
static void load_icons(void) { static const char *const N[7] = { "rom:/gfx/icons.sprite", "rom:/gfx/icons2.sprite", "rom:/gfx/icons3.sprite", "rom:/gfx/icons4.sprite", "rom:/gfx/icons5.sprite", "rom:/gfx/icons6.sprite", "rom:/gfx/icons7.sprite" }; if (!icons[0]) for (int k = 0; k < 7; k++) icons[k] = sprite_load(N[k]); }
void ui_init(void) { load_icons(); badges = sprite_load("rom:/gfx/badges.sprite"); }        /* what stays for good comes first, below all that comes and goes */

static const char *clock_(char *b, float t) { if (t <= 0) return "--:--.-"; int d = t * 100 + .5f; sprintf(b, "%d:%02d.%02d", d / 6000, d / 100 % 60, d % 100); return b; }
const char *ui_clock(char *b, float t) { return clock_(b, t); }
/* rdpq reads $ as an escape, so it is doubled */
const char *ui_money(char *b, int v) { if (v >= 1000000) sprintf(b, "$$%d,%03d,%03d", v / 1000000, v / 1000 % 1000, v % 1000); else if (v >= 1000) sprintf(b, "$$%d,%03d", v / 1000, v % 1000); else sprintf(b, "$$%d", v); return b; }

const char *ui_rank(float r) { return r >= 82 ? "S" : r >= 66 ? "A" : r >= 50 ? "B" : r >= 32 ? "C" : "D"; }

/* the medals: bronze, silver, gold. A small round one, and the three times in a line, those that are won in their colors */
static const color_t METAL[NUM_MEDALS] = { { 74, 84, 122, 255 }, { 205, 130, 74, 255 }, { 200, 210, 226, 255 }, { 255, 206, 70, 255 } };
static void medal_dot(float x, float y, medal_t m) { hud_box(x - 2, y - 3, x + 2, y + 3, METAL[m]); hud_box(x - 3, y - 2, x + 3, y + 2, METAL[m]); }
static void medal_line(int event, float t, float cx, float y)
{
    char b[24], c[16]; const medal_t have = race_medal(event, t);
    for (int m = MEDAL_BRONZE; m <= MEDAL_GOLD; m++) {
        const float x = cx + (m - MEDAL_SILVER) * 86 - 27; hud_flat(); medal_dot(x, y - 3, m <= have ? m : MEDAL_NONE);
        sprintf(b, "%s", clock_(c, race_medal_time(event, m))); hud_text(F_SMALL, m <= have ? S_WHITE : S_DIM, ALIGN_LEFT, x + 8, y, b);
    }
}

static void icon(int which, float x, float y, float size, color_t c)
{
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER1((0, 0, 0, PRIM), (TEX0, 0, PRIM, 0))); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_mode_filter(FILTER_BILINEAR); rdpq_set_prim_color(c);
    rdpq_sprite_blit(icons[which >> 2], x - size / 2, y - size / 2, &(rdpq_blitparms_t){ .s0 = (which & 1) * 32, .t0 = (which >> 1 & 1) * 32, .width = 32, .height = 32, .scale_x = size / 32, .scale_y = size / 32 });
}

void ui_badge(int make, float x, float y)
{
   
    rdpq_set_mode_standard(); rdpq_mode_alphacompare(100);
    rdpq_sprite_blit(badges, x, y, &(rdpq_blitparms_t){ .s0 = make % 5 * 32, .t0 = make / 5 * 32, .width = 32, .height = 32 });
}

/* What the game has to say while driving stands in the corner at the top left, in small letters, so that the road over the car stays free.
   say adds to it, broken into lines; say_card shows it */
#define SAY_WIDE 20
static struct { char text[SAY_WIDE + 1]; uint8_t style; } said[12]; static int nsaid;
static void say(int style, const char *s)
{
    s = pads_hint(s);           /* with the names that will stand there, to break the lines in the right places */
    while (*s == ' ') s++;
    while (*s && nsaid < 12) {
        int n = strlen(s); if (n > SAY_WIDE) { n = SAY_WIDE; while (n > 0 && s[n] != ' ') n--; if (!n) n = SAY_WIDE; }
        const char *next = s + n, *two = strstr(s, "  "); if (two && two > s && two - s <= n) { n = two - s; next = two; }          /* two spaces: a new line */
        memcpy(said[nsaid].text, s, n); said[nsaid].text[n] = 0; said[nsaid++].style = style; for (s = next; *s == ' '; ) s++;
    }
}

static float say_y = 18;         /* in a race it stands below the board */
static void say_card(color_t c)
{
    int wide = 0; for (int k = 0; k < nsaid; k++) { const int n = strlen(said[k].text); if (n > wide) wide = n; }
    if (nsaid) { hud_flat(); hud_box(14, say_y, 24 + wide * 6, say_y + 8 + nsaid * 10, RGBA32(6, 8, 20, 170)); hud_box(14, say_y, 24 + wide * 6, say_y + 1, c); }
    for (int k = 0; k < nsaid; k++) hud_text(F_SMALL, said[k].style, ALIGN_LEFT, 19, say_y + 12 + k * 10, said[k].text);
    nsaid = 0;
}

/* the arrow that shows the way: flat on an imaginary table, seen from behind */
static void arrow(float aim, float cx, float cy)
{
    static const float P[7][2] = { { 0, 1.05f }, { -.86f, .02f }, { .86f, .02f }, { -.36f, .10f }, { .36f, .10f }, { -.36f, -.85f }, { .36f, -.85f } };
    float s = sinf(aim), c = cosf(aim), v[7][2]; hud_flat();
    for (int pass = 0; pass < 3; pass++) {
        for (int k = 0; k < 7; k++) {
            float g = pass == 0 ? 1.16f : 1, px = P[k][0] * g, py = P[k][1] * g, x = px * c - py * s, y = px * s + py * c, w = 1 / (1 + y * .22f);
            v[k][0] = cx + x * 14 * w; v[k][1] = cy - y * 8.5f * w + (pass ? pass == 1 ? 2 : 0 : 1);
        }
        rdpq_set_prim_color(pass == 0 ? RGBA32(4, 6, 16, 190) : pass == 1 ? RGBA32(170, 90, 0, 255) : RGBA32(255, 196, 50, 255));
        rdpq_triangle(&TRIFMT_FILL, v[0], v[1], v[2]); rdpq_triangle(&TRIFMT_FILL, v[3], v[4], v[5]); rdpq_triangle(&TRIFMT_FILL, v[4], v[6], v[5]);
    }
}

/* ---------------------------------------------------------------- on the maps */
typedef struct { float x, y, s, s0, t0, x1, y1; } mapview_t;    /* screen corner, px per map px, first map px, far corner */
static bool on_map(const mapview_t *m, float wx, float wz, float *x, float *y, float edge)
{
    *x = m->x + ((wx - streets.x0) / MAP_M - m->s0) * m->s; *y = m->y + ((wz - streets.z0) / MAP_M - m->t0) * m->s;
    return *x > m->x + edge && *y > m->y + edge && *x < m->x1 - edge && *y < m->y1 - edge;
}

static void others_on_map(const mapview_t *m, float half);
static void draw_route(const mapview_t *m, bool racing)
{
    float x, y; hud_flat(); rdpq_set_prim_color(RGBA32(255, 196, 50, 255));
    int n = racing ? race.end / PATH_STEP : nav.n; if (racing && n > race.n) n = race.n; if (racing && EVENTS[race.event].type == RT_CIRCUIT) { int lap = race.lap_len / PATH_STEP + 1, from = race.r[0].at / PATH_STEP; if (n > from + lap) n = from + lap; }
    for (int k = racing ? race.r[0].at / PATH_STEP : 0; k < n; k += racing ? 2 : 1)
        if (on_map(m, racing ? race.x[k] : nav.p[k][0], racing ? race.z[k] : nav.p[k][1], &x, &y, 1)) rdpq_fill_rectangle(x - 1, y - 1, x + 1, y + 1);
}

static int way_to(void) { return game.area == WORLD_CITY ? WORLD_HILLS : game.area == WORLD_HIGHWAY ? WORLD_AIRPORT : WORLD_CITY; }        /* where the place BRIDGE leads */
static void draw_place(const mapview_t *m, int k, float size, bool keep)
{
    if (places[k].gone) return;
    float x, y; bool in = on_map(m, places[k].x, places[k].z, &x, &y, size / 2);
    if (!in && !keep) return;
    x = CLAMP(x, m->x + size / 2, m->x1 - size / 2); y = CLAMP(y, m->y + size / 2, m->y1 - size / 2);
    hud_flat(); hud_box(x - size / 2, y - size / 2, x + size / 2, y + size / 2, RGBA32(6, 8, 20, 230)); icon(places[k].icon, x, y, size, places[k].event >= 0 && !game_may_enter(places[k].event) ? RGBA32(150, 156, 184, 255) : k == BRIDGE && game_closed(way_to()) ? RGBA32(255, 80, 90, 255) : places[k].color);
}

/* where one can hide, and in a chase where they are */
static void cops_on_map(const mapview_t *m, float half, float size)
{
    if (!cops_about()) return; float x, y; hud_flat(); const spot_t *s; const int n = police_spots(&s);
    if ((cops_chase() && game.mode != G_RACE) || game.mode == G_MAP) for (int k = 0; k < n; k++) if (on_map(m, s[k].x, s[k].z, &x, &y, 3)) { const color_t c = police_spot_rest(k) > 0 ? RGBA32(130, 90, 100, 255) : RGBA32(70, 255, 190, 255); hud_box(x - size / 2 - 1, y - size / 2 - 1, x + size / 2 + 1, y + size / 2 + 1, RGBA32(6, 8, 20, 230)); hud_box(x - size / 2, y - size / 2, x + size / 2, y + size / 2, c); hud_box(x - size / 2 + 1, y - size / 2 + 2, x + size / 2 - 1, y + size / 2, RGBA32(10, 30, 40, 255)); }
    for (int k = 0; k < MAX_COPS; k++) { const cop_t *q = &police.cop[k]; if (q->on && on_map(m, q->c.x, q->c.z, &x, &y, 2)) hud_box(x - half, y - half, x + half, y + half, q->out ? RGBA32(110, 110, 120, 255) : q->siren && (get_ticks_ms() / 180 + k) & 1 ? RGBA32(255, 50, 60, 255) : RGBA32(70, 120, 255, 255)); }
}

void ui_minimap(int x, int y, int size, int s0, int t0)
{
    load_icons();
    mapview_t m = { x, y, 1, s0, t0, x + size, y + size };
    if (game.mode == G_RACE && derby.on) {        /* wrecks grey, the others in the color of their health */
        hud_flat(); for (int k = DERBY_CARS; k-- > 1; ) { const derby_car_t *q = &derby.car[k]; const float left = q->hp / q->t.health; float a, b; if (on_map(&m, q->c->x, q->c->z, &a, &b, 2)) hud_box(a - 2, b - 2, a + 2, b + 2, q->out ? RGBA32(110, 110, 120, 255) : left > .5f ? RGBA32(90, 230, 110, 255) : left > .25f ? RGBA32(255, 196, 50, 255) : RGBA32(255, 70, 60, 255)); }
        return;
    }
    if (game.mode == G_RACE) {
        draw_route(&m, true);
        for (int k = 1; k < race.nr; k++) { float a, b; if (on_map(&m, race.r[k].c->x, race.r[k].c->z, &a, &b, 2)) hud_box(a - 2, b - 2, a + 2, b + 2, race_field.on && race.r[k].human ? netplay_color(netplay_seat(race.r[k].id)) : RGBA32(70, 230, 255, 255)); }
        cops_on_map(&m, 2, 5); others_on_map(&m, 2); return;
    }
    if (game.mode != G_FREE) return;
    if (game.arrow) draw_route(&m, false);
    for (int k = 0; k < game.places; k++) draw_place(&m, k, 10, k == game.target);
    cops_on_map(&m, 2, 5);
    others_on_map(&m, 2);
    float a, b, rx, rz; if (traffic_find_rival(&rx, &rz) && on_map(&m, rx, rz, &a, &b, 2)) { hud_flat(); hud_box(a - 3, b - 3, a + 3, b + 3, RGBA32(255, 60, 60, 255)); }
}

/* ---------------------------------------------------------------- the city map */
static int place_facts(int k, char *b)          /* what is to be known about a place; gives the style */
{
    char t[24], c[24]; const place_t *p = &places[k]; int style = S_WHITE;
    if (special.on && special.kind == SP_RALLY && special.area != game.area && k == special_way()) { sprintf(b, "THE WAY TO THE DIRT RALLY   ENDS IN %d:%02d", (int)special.left / 60, (int)special.left % 60); return S_GOLD; }
    if (DEMO && demo_place(k)) { sprintf(b, "%s" DEMO_SAYS, k == RACEWAY ? "THE SPONSORS' OWN RACES: " : k == DERBY_PLACE ? "EIGHT CARS IN A RING: " : k == CUP_PLACE ? "TOURNAMENTS: " : k != BRIDGE ? "DRIFT EVENTS ARE " : game.area == WORLD_HIGHWAY ? "DRAG STRIP AND SPEEDWAY: " : "MORE ROADS, RACES AND A RALLY PARK: "); return S_GOLD; }
    if (p->event == BOSS) {
        const chapter_t *c = &CHAPTER[campaign_chapter()];
        if (game_may_enter(BOSS)) sprintf(b, "%s", c->taunt); else { sprintf(b, "%s ONLY RACES %s OF TIER %s", c->boss, c->cls == CLASS_HEAVY ? "HEAVY VEHICLES" : "VEHICLES", c->tier == TIER_S ? "S" : c->tier == TIER_A ? "A OR UP" : c->tier == TIER_B ? "B OR UP" : "C OR UP"); style = S_RED; }
    } else if (p->event >= 0) {
        const event_t *e = &EVENTS[p->event]; float best = *best_of(p->event); int place = *place_of(p->event);
        if (me.rep < e->need && campaign_opens(p->event)) { sprintf(b, "OPEN FOR YOUR CHAPTER. WIN %s   %s", ui_money(c, e->prize), place ? PLACE[place] : ""); style = S_GOLD; }
        else if (me.rep < e->need) { sprintf(b, "OPENS AT %d REP. YOU HAVE %ld", e->need, (long)me.rep); style = S_RED; }
        else if (race_scored(e) && best > 0) sprintf(b, "WIN %s   BEST %d   %s", ui_money(c, e->prize), (int)best, PLACE[place]);
        else { const medal_t m = race_medal(p->event, best); sprintf(b, "WIN %s   BEST %s   %s%s%s", ui_money(c, e->prize), clock_(t, best), place ? PLACE[place] : m ? "" : "NOT RACED YET", place && m ? ", " : "", m ? MEDAL_NAME[m] : ""); }
    } else if (k == SPECIAL_PLACE) strcpy(b, special_what());
    else if (k == RACEWAY) { sprintf(b, "%s SPONSOR RACES   WON %d OF %d", race_rule(game_sponsor(0)), game_won(game_sponsor(0), SET_SPONSORS), SET_SPONSORS); }
    else if (k == RALLY_PLACE) { const int e = RALLY_EVENT + game.set * SET_SPONSORS; sprintf(b, "%s SPONSOR RALLIES, ALL DIRT   WON %d OF %d", race_rule(e), game_won(e, SET_SPONSORS), SET_SPONSORS); }
    else if (k == DERBY_PLACE) sprintf(b, "EIGHT CARS IN A RING, %s   WON %d OF %d", game_tier(), bowl_won(), BOWL_DERBIES);
    else if (k == CUP_PLACE) sprintf(b, "TOURNAMENTS FOR %s   WON %d OF %d", game_tier(), cup_won(), CUP_CUPS);
    else if (k == ENDURO_PLACE) sprintf(b, "PIT STOPS, NEW TIRES, FUEL   WON %d OF %d", game_won(enduro_event(0), SET_ENDURO), SET_ENDURO);
    else if (k == HOME) { int n = 0; for (int v = 0; v < NUM_VEHICLES; v++) n += me.ride[v].own; sprintf(b, "%d OF %d VEHICLES. PICK ONE TO DRIVE", n, NUM_VEHICLES); }
    else if (k == BRIDGE && game_closed(way_to())) { const int ch = game_closed(way_to()); sprintf(b, "CLOSED UNTIL YOU BEAT %s, CHAPTER %d", CHAPTER[ch - 1].boss, ch); style = S_RED; }
    else if (k == BRIDGE) sprintf(b, "%s", game.area == WORLD_AIRPORT ? "THE RING AROUND THE CITY" : game.area == WORLD_HIGHWAY ? "DRAG STRIP, SPEEDWAY AND RUNWAYS. ALL YOURS" : game.area == WORLD_HILLS ? "THE CITY, AND THE SR64 RACEWAY" : "MORE ROADS, RACES AND SHOPS. AND A GARAGE");
    else if (k == WAY_WEST || k == WAY_EAST) sprintf(b, "%s", game.area == WORLD_CITY ? "THE RING AROUND THE CITY. LONG, FAST RACES" : k == WAY_WEST ? "INTO THE CITY FROM THE WEST" : "INTO THE CITY, CLOSE TO THE BRIDGE");
    else sprintf(b, "%s", SHOPS[p->shop].about);
    return style;
}

/* The whole map, all areas joined at their gates (tools/world_map.py). Its picture is only in memory while it is looked at */
static sprite_t *whole; static int whole_idle;
void ui_forget(void) { if (whole) sprite_free(whole); whole = NULL; }
static void whole_map(const car_t *c)
{
    static const struct { const char *name; int16_t x, y; uint8_t style; } AREA[] = {
        { "THE CITY", 107, 178, S_BLUE }, { "SR64 RACEWAY", 262, 178, S_RED }, { "THE HILLSIDE", 52, 354, S_GREEN }, { "THE HIGHWAY", 104, 299, S_GOLD }, { "THE AIRPORT", 256, 20, S_WHITE } };
    static const struct { const char *name; int16_t x, y; } MARK[] = { { "SPEEDWAY", 71, 57 }, { "DRAG STRIP", 238, 52 }, { "TERMINAL", 107, 95 }, { "RED BRIDGE", 164, 304 }, { "RALLY PARK", 68, 397 } };
    const int from[] = { game.set * SET_RACES, game_sponsor(0), HILL_EVENT + game.set * SET_HILLS, HWAY_EVENT + game.set * SET_HWAY, AIR_EVENT + game.set * SET_AIR }, of[] = { SET_RACES, SET_SPONSORS, SET_HILLS, SET_HWAY, SET_AIR };
    if (!whole) { if (!hud_room(80 << 10)) { hud_flat(); hud_box(0, 0, 320, 240, RGBA32(8, 10, 24, 255)); return; } whole = sprite_load("rom:/gfx/worldmap.sprite"); }       /* 70 KB and a little to spare */
    whole_idle = 0; const int top = game.whole_y; char b[48];
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER_TEX); rdpq_sprite_blit(whole, 0, 0, &(rdpq_blitparms_t){ .t0 = top, .height = 240 });
    #define SEEN(y) ((y) - top > 6 && (y) - top < 226)
    for (int k = 0; k < 5; k++) if (SEEN(MARK[k].y)) hud_text(F_SMALL, S_DIM, ALIGN_CENTER, MARK[k].x, MARK[k].y - top, MARK[k].name);
    for (int k = 0; k < 5; k++) if (SEEN(AREA[k].y)) {
        hud_text(F_HEAD, (k == 2 && game_closed(WORLD_HILLS)) || (k == 4 && game_closed(WORLD_AIRPORT)) ? S_DIM : AREA[k].style, ALIGN_CENTER, AREA[k].x, AREA[k].y - top, AREA[k].name);
        const int ch = k == 2 ? game_closed(WORLD_HILLS) : k == 4 ? game_closed(WORLD_AIRPORT) : 0;
        if (DEMO && k != 0 && k != 3) strcpy(b, DEMO_SAYS); else if (ch) sprintf(b, "BEAT %s TO OPEN", CHAPTER[ch - 1].boss); else { const int n = k == 2 || k == 4 ? SET_SPONSORS : k == 3, more = (k == 2 ? HILL_SPONSOR : k == 4 ? AIR_SPONSOR : HWAY_SPEED) + game.set * n, far = k == 2 ? SET_SPONSORS : k == 4 ? SET_ENDURO : 0; sprintf(b, "WON %d/%d", game_won(from[k], of[k]) + game_won(more, n) + game_won((k == 2 ? RALLY_EVENT : ENDURO_EVENT) + game.set * far, far), of[k] + n + far); }
        if (SEEN(AREA[k].y + 10)) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, AREA[k].x, AREA[k].y + 10 - top, b);
    }
    float x, y; hud_flat();
    if (game.online) for (int s = 0; s < NET_MAX_NODES; s++) { const car_t *o = netplay_car(s); if (!o) continue; game_whole(o->x, o->z, &x, &y); hud_box(x - 3, y - top - 3, x + 3, y - top + 3, RGBA32(6, 8, 20, 255)); hud_box(x - 2, y - top - 2, x + 2, y - top + 2, netplay_color(s)); }
    game_whole(c->x, c->z, &x, &y); y -= top; const float s = game.area == WORLD_HILLS ? -cosf(c->h) : sinf(c->h), k = game.area == WORLD_HILLS ? sinf(c->h) : cosf(c->h);
    for (int p = 0; p < 2; p++) {       /* an arrow with a dark rim */
        const float q = p ? 1 : 1.5f; rdpq_set_prim_color(p ? RGBA32(255, 255, 255, 255) : RGBA32(200, 20, 60, 255));
        rdpq_triangle(&TRIFMT_FILL, (float[]){ x + s * 7 * q, y + k * 7 * q }, (float[]){ x - s * 4 * q + k * 5 * q, y - k * 4 * q - s * 5 * q }, (float[]){ x - s * 4 * q - k * 5 * q, y - k * 4 * q + s * 5 * q });
    }
    hud_box(0, 227, 320, 240, RGBA32(6, 8, 20, 200)); hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 236, "STICK: UP AND DOWN    B: BACK TO THIS AREA");
}

static void map_screen(const car_t *c)
{
    if (game.whole) { whole_map(c); return; }
    char b[80]; hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 225));
    /* the part of the picture that has streets in it, 6 px around */
    const bool air = streets.airport, way = streets.highway || air, hills = !streets.nx && !way;
    const int s0 = way ? 0 : hills ? 6 : (streets.xs[0] - streets.x0) / 3 - 6, t0 = way ? 0 : hills ? 20 : (streets.zs[0] - streets.z0) / 3 - 6, w = way ? 320 : hills ? 356 : (streets.xs[streets.nx - 1] - streets.xs[0]) / 3 + 12, h = air ? 230 : way ? 256 : hills ? 242 : (streets.zs[streets.nz - 1] - streets.zs[0]) / 3 + 22;
    const float S = way ? .66f : hills ? .72f : .7f, X = 160 - w * S / 2, Y = air ? 36 : 26; mapview_t m = { X, Y, S, s0, t0, X + w * S, Y + h * S };
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER1((TEX0, 0, PRIM, 0), (TEX0, 0, PRIM, 0))); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_mode_filter(FILTER_BILINEAR); rdpq_set_prim_color(RGBA32(90, 140, 215, 255));
    rdpq_sprite_blit(hud_map, X, Y, &(rdpq_blitparms_t){ .s0 = s0, .t0 = t0, .width = w, .height = h, .scale_x = S, .scale_y = S });
    draw_route(&m, false); cops_on_map(&m, 2.5f, 5);
    for (int k = 0; k < game.places; k++) if (k != game.cursor) draw_place(&m, k, 13, true); PC_ONLY(for (int k = 0; k < game.places; k++) { float a, b; if (!places[k].gone && on_map(&m, places[k].x, places[k].z, &a, &b, 7)) HOT_SPOT(a, b, 7, &game.cursor, k); })
    hud_flat(); for (int k = 0; k < game.places; k++) if (k != game.cursor && !places[k].gone && race_trial(places[k].event)) {        /* and the medals, on their corners */
        float a, b; const medal_t have = race_medal(places[k].event, *best_of(places[k].event)); if (have && on_map(&m, places[k].x, places[k].z, &a, &b, 7)) medal_dot(a + 5, b + 5, have);
    }
    float x, y; on_map(&m, places[game.cursor].x, places[game.cursor].z, &x, &y, 0); hud_flat(); hud_box(x - 13, y - 13, x + 13, y + 13, places[game.cursor].color); draw_place(&m, game.cursor, 22, true); others_on_map(&m, 3);
    on_map(&m, c->x, c->z, &x, &y, 0); float s = sinf(c->h), k = cosf(c->h); hud_flat(); rdpq_set_prim_color(RGBA32(255, 70, 90, 255));
    rdpq_triangle(&TRIFMT_FILL, (float[]){ x + s * 7, y + k * 7 }, (float[]){ x - s * 4 + k * 4, y - k * 4 - s * 4 }, (float[]){ x - s * 4 - k * 4, y - k * 4 + s * 4 });
    hud_text(F_HEAD, S_BLUE, ALIGN_LEFT, 18, 22, air ? "AIRPORT" : way ? "HIGHWAY" : hills ? "HILLSIDE" : "CITY MAP"); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 22, ui_money(b, me.cash));
    sprintf(b, "REP %ld   RANK %s", (long)me.rep, ui_rank(me.rank)); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 176, 13, b); sprintf(b, "LOOKS %d   PERF %d", score_looks(&me.ride[me.cur]), game_perf()); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 176, 22, b);
    const place_t *p = &places[game.cursor];
    int far = nav.left; if (p->event >= 0) sprintf(b, "%s - %s %s - %d M", p->name, race_rule(p->event), p->what, far - far % 10); else sprintf(b, "%s - %s - %d M", p->name, p->what, far - far % 10); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 210, b);
    { char f[80]; const int style = place_facts(game.cursor, f); hud_text(F_SMALL, style, ALIGN_CENTER, 160, 220, f); }
    if (!way) sprintf(b, "CASH %d/%d", hills ? finds_hill_cash() : finds_cash(), hills ? NUM_HILL_CASH : DEMO ? DEMO_CASH : NUM_CASH);
    if (!way) hud_text(F_SMALL, S_GREEN, ALIGN_LEFT, 8, 40, b);
    if (!hills && !way) { sprintf(b, "TIPS %d/%d", finds_tips(), NUM_TIPS); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 8, 50, b); }
    hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 8, 66, game_tier()); int won = 0; for (int k = 0; k < game_races(); k++) won += *place_of(game_race(k)) == 1; sprintf(b, "WON %d/%d", won, game_races()); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 8, 76, b); { int of = 0, got = 0; for (int k = 0; k < game_races(); k++) { int m; got += game_medals(game_race(k), 1, &m); of += m; } if (of) { sprintf(b, "MEDALS %d/%d", got, of); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 8, 86, b); } }
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 231, pads_text(pads_on() ? game.target == game.cursor ? "A: ARROW OFF   Z: ALL   R: CAMPAIGN   B: BACK" : "A: SHOW WAY   Z: ALL   R: CAMPAIGN   B: BACK"
        : game.target == game.cursor ? "A: ARROW OFF   Z: WHOLE MAP   R: CAMPAIGN   B: BACK" : "A: SHOW WAY   Z: WHOLE MAP   R: CAMPAIGN   B: BACK", false));
}

/* ---------------------------------------------------------------- racing */
/* the rev bar of a drag race: change up, or launch, while the needle is in the green */
static void rev_bar(const car_t *c)
{
    const float X = 90, W = 140, Y = 196; bool grid = race.state == RACE_GRID || contest_waits(); float t = CLAMP(c->rpm / game.spec.redline, 0, 1.05f) / 1.05f, a = (grid ? LAUNCH_LO : .86f) / 1.05f, b = (grid ? LAUNCH_HI : .975f) / 1.05f; bool in = t >= a && t <= b;
    hud_flat(); hud_box(X - 2, Y - 2, X + W + 2, Y + 12, RGBA32(6, 8, 20, 215)); hud_box(X + W * a, Y, X + W * b, Y + 10, RGBA32(40, 150, 70, 255));
    hud_box(X, Y + 3, X + W * t, Y + 7, in ? RGBA32(110, 255, 140, 255) : t > b ? RGBA32(255, 80, 80, 255) : RGBA32(90, 200, 255, 255));
    hud_text(F_SMALL, in ? S_GREEN : S_WHITE, ALIGN_CENTER, 160, Y + 22, pads_text(contest_waits() && race.clock >= 0 ? me.set.dpad ? "L OR Z: LAUNCH!" : "Z: LAUNCH!" : grid ? "HOLD THE REVS IN THE GREEN" : in ? me.set.dpad ? "L OR Z: SHIFT NOW" : "Z: SHIFT NOW" : me.set.dpad ? "L OR Z: SHIFT UP" : "Z: SHIFT UP", true));
    static const char *const CALL[] = { "", "PERFECT", "EARLY", "LATE" };
    if (c->call && c->call_t < .9f) hud_text(F_HEAD, c->call == CALL_PERFECT ? S_GREEN : S_RED, ALIGN_CENTER, 160, 74, CALL[c->call]);
}

/* the other players' names, over their cars */
static void name_tag(const car_t *c, const char *name, int seat)
{
    float x, y, far; if (!render_spot(c->x, c->y + 2.1f, c->z, &x, &y, &far) || far > 160 || x < 10 || x > 310 || y < 14 || y > 225) return;
    const int half = 3 * strlen(name) + 3; x = (int)x; y = (int)y;
    hud_flat(); hud_box(x - half, y - 8, x + half, y + 2, RGBA32(6, 8, 20, 130)); hud_box(x - half, y + 2, x + half, y + 3, netplay_color(seat));
    hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, x, y, name);
}

static void name_tags(void)
{
    if (!game.online) return;
    if (race_field.on && race.state != RACE_OFF) for (int k = 1; k < race.nr; k++) if (race.r[k].human && netplay_drives(race.r[k].id)) name_tag(race.r[k].c, race.r[k].name, netplay_seat(race.r[k].id));
    for (int s = 0; s < NET_MAX_NODES; s++) { const car_t *c = netplay_car(s); if (c) name_tag(c, netplay.player[s].name, s); }
}

/* where they are on a map */
static void others_on_map(const mapview_t *m, float half)
{
    if (game.online) for (int s = 0; s < NET_MAX_NODES; s++) { const car_t *c = netplay_car(s); float x, y; if (c && on_map(m, c->x, c->z, &x, &y, half)) { hud_flat(); hud_box(x - half - 1, y - half - 1, x + half + 1, y + half + 1, RGBA32(6, 8, 20, 255)); hud_box(x - half, y - half, x + half, y + half, netplay_color(s)); } }
}

/* a race with others, being arranged; says whether the panel is taken */
static bool company(void)
{
    char b[64], names[48] = ""; const bool asked = netplay.asked.on, asking = netplay.asking.on; if (!game_together() || (!asked && !asking)) return false;
    const int e = asked ? netplay.asked.event : netplay.asking.event; const bool paid = asked ? netplay.asked.paid : netplay.asking.paid;
    if (asked) snprintf(b, sizeof b, netplay.asked.yes ? "RACING WITH %s" : "%s WANTS TO RACE", netplay.player[netplay.asked.lead].name);
    else {
        for (int s = 0; s < NET_MAX_NODES; s++) if ((netplay.asking.with & ~netplay.asking.no) >> s & 1) { if (names[0]) strncat(names, ", ", sizeof names - strlen(names) - 1); strncat(names, netplay.player[s].name, sizeof names - strlen(names) - 1); }
        snprintf(b, sizeof b, names[0] ? "ASKING %s" : "NOBODY JOINS", names);
    }
    if (strlen(b) > 36) b[36] = 0;
    say(S_WHITE, b); say(S_GOLD, EVENTS[e].name); say(paid ? S_GREEN : S_BLUE, paid ? "FOR MONEY AND REP" : "FRIENDLY: DIFFERENT CLASS OR TIER");
    say(S_WHITE, pads_text(asked ? netplay.asked.yes ? "WAITING FOR THE START" : "C RIGHT: JOIN    C LEFT: NO" : "C RIGHT: START NOW    C LEFT: CANCEL", true)); say_card(asked ? netplay_color(netplay.asked.lead) : GOLD);
    return true;
}

static void race_info(void)
{
    if (derby.on) { derby_info(); return; }
    char b[64], t[24]; const racer_t *p = &race.r[0]; const event_t *e = &EVENTS[race.event]; bool drift = race_scored(e);
    static float shown_gap[RACERS], next; if (race.clock > next || race.clock < next - 1) { next = race.clock + .4f; for (int k = 1; k < race.nr; k++) shown_gap[k] = (race_total(k) - race_total(0)) / fmaxf(12, p->c->speed); }
    if (game.trial) {           /* instead of the others: the times to beat, and how it went at the last checkpoint */
        hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 18, 30, "TIME TRIAL");
        for (int m = MEDAL_GOLD; m > MEDAL_NONE; m--) { const float y = 44 + (MEDAL_GOLD - m) * 11, to = race_medal_time(race.event, m); const bool can = (p->finish ? p->finish : race.clock) < to + .005f; hud_flat(); medal_dot(22, y - 3, can ? m : MEDAL_NONE); hud_text(F_SMALL, can ? S_WHITE : S_DIM, ALIGN_LEFT, 30, y, clock_(t, to)); }
        if (game.split_t > 0) { sprintf(b, "%+.2f", game.split); hud_text(F_HEAD, game.split <= 0 ? S_GREEN : S_RED, ALIGN_LEFT, 18, 84, b); }
    } else {
    sprintf(b, "%d", p->place); hud_text(F_BIG, p->place == 1 ? S_GOLD : S_WHITE, ALIGN_LEFT, 18, 34, b); hud_text(F_HEAD, S_DIM, ALIGN_LEFT, 33, 34, !drift && race.nr == 2 ? "/2" : "/4");
    board_t row[RACERS]; const int rows = race_board(row);         /* in a drift event, with the scores to beat */
    for (int q = 0; q < rows; q++) {
        const int k = row[q].k; const racer_t *r = k >= 0 ? &race.r[k] : NULL;
        if (race_timed(e)) sprintf(b, "%s  %.2f", row[q].name, fmaxf(0, -row[q].score / 100)); else if (drift) sprintf(b, "%s  %d", row[q].name, (int)row[q].score); else if (!k || race.state == RACE_GRID) sprintf(b, "%d %s", q + 1, row[q].name); else if (r->finish) sprintf(b, "%d %s  IN", q + 1, row[q].name); else if (pits.on && pits.car[k].state >= PIT_BOX && pits.car[k].state < PIT_LEAVING) sprintf(b, "%d %s  PIT", q + 1, row[q].name); else if (pits.on && fabsf(race_total(k) - race_total(0)) > race.lap_len) { const int laps = (race_total(k) - race_total(0)) / race.lap_len; sprintf(b, "%d %s %+d LAP%s", q + 1, row[q].name, laps, abs(laps) > 1 ? "S" : ""); } else sprintf(b, "%d %s %+.1f", q + 1, row[q].name, shown_gap[k]);
        hud_text(F_SMALL, k ? S_WHITE : S_GOLD, ALIGN_LEFT, 18, 46 + q * 10, b);
    }
    }
    const bool timed = e->type == RT_DRIFT; float time = timed ? race_time(e) - fmaxf(0, race.clock) : fmaxf(0, race.clock);
    int d = fmaxf(0, time) * 10; sprintf(b, "%d:%02d.%d", d / 600, d / 10 % 60, d % 10); hud_text(F_HEAD, timed && time < 10 ? S_RED : S_WHITE, ALIGN_RIGHT, 302, 28, b);
    float best = race.event == DUEL || race.event == BOSS || race.event == SPECIAL ? 0 : *best_of(race.event); if (best > 0) { if (drift) sprintf(b, "BEST %d", (int)best); else sprintf(b, "BEST %s", clock_(t, best)); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 302, 38, b); }
    int left = race_to_go(0); if (left < 0) left = 0;
    sprintf(b, "%d M TO GO", left - left % 10); if (e->type != RT_OUTRUN && !(race.state == RACE_GRID && race.clock < -3)) hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 302, 48, b);
    if (e->type == RT_CIRCUIT) { sprintf(b, "LAP %d/%d", race.lap, e->laps); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 64, b); }
    if (race_drag(e)) { PC_ONLY(pc_sides(false);) rev_bar(p->c); PC_ONLY(pc_sides(true);) }
    if (pits.on) pits_info();
    if (e->type == RT_SPEED) {
        sprintf(b, "TRAP %d/%d", race.passed < race.ncheck ? race.passed + 1 : race.ncheck, race.ncheck); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 64, b);
        if (race.trap > 0 && race.clock < race.trap_at + 2) { sprintf(b, "%d", (int)race.trap); hud_text(F_HEAD, S_GREEN, ALIGN_CENTER, 160, 56, b); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 66, "KM/H THROUGH THE TRAP"); }
    }
    if (e->type == RT_TEST && race.state != RACE_DONE) return;           /* it has a light of its own */
    if (race.hold) hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 58, "WAITING FOR PLAYERS");
    else if (race.state == RACE_DONE && race.clock > p->finish + 1) hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 58, "WAITING FOR THE OTHERS");
    else if (race.state == RACE_GRID) {
        int n = ceilf(-race.clock); if (n > 3) hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 58, race.event == DUEL || race.event == BOSS ? e->rival[0] : e->name); else { sprintf(b, "%d", n); hud_text(F_BIG, S_GOLD, ALIGN_CENTER, 160, 62, b); }
    } else if (race.clock < 1) hud_text(F_BIG, S_GREEN, ALIGN_CENTER, 160, 62, "GO!");
    else if (race.wrong_way) hud_text(F_HEAD, S_RED, ALIGN_CENTER, 160, 58, "WRONG WAY");
}

static const char *wrecks_paid(void)         /* what is on top of the prize at the Rust Bowl */
{
    static char b[64]; char t[24]; const int n = derby.car[0].kills, first = game.bonus >= EVENTS[race.event].bonus && game.place == 1;
    sprintf(b, first ? "FIRST WIN BONUS%s: %s INCLUDED" : "%s%s INCLUDED", first ? n ? " AND WRECKS" : "" : n == 1 ? "FOR A WRECK: " : "FOR YOUR WRECKS: ", ui_money(t, game.bonus)); return b;
}

static void trial_results(void)
{
    const int e = race.event; const float now = race.r[0].finish, best = *best_of(e); const medal_t m = race_medal(e, now); char b[64], t[24]; static const uint8_t STYLE[NUM_MEDALS] = { S_WHITE, S_GOLD, S_WHITE, S_GOLD };
    hud_flat(); hud_box(28, 38, 292, 206, DARK); hud_box(28, 38, 292, 40, METAL[m]);
    hud_text(F_HEAD, STYLE[m], ALIGN_CENTER, 160, 62, m ? MEDAL_NAME[m] : "TIME TRIAL"); if (m) { hud_flat(); medal_dot(110, 58, m); medal_dot(210, 58, m); }
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 76, EVENTS[e].name); hud_text(F_BIG, S_WHITE, ALIGN_CENTER, 160, 104, clock_(t, now));
    if (game.best) strcpy(b, "YOUR BEST TIME SO FAR"); else sprintf(b, "%.2f S BEHIND YOUR BEST, %s", now - best, clock_(t, best));
    hud_text(F_SMALL, game.best ? S_GREEN : S_BLUE, ALIGN_CENTER, 160, 119, b); medal_line(e, best, 160, 138);
    const medal_t have = race_medal(e, best);
    if (have < MEDAL_GOLD) { sprintf(b, "%s IS %.2f S AWAY", MEDAL_NAME[have + 1], best - race_medal_time(e, have + 1)); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 154, b); }
    if (game.medal) { sprintf(b, "%s   +%d REP", ui_money(t, game.medal_pays * fminf(1, game.shown * .8f)), game.rep_medal); hud_text(F_HEAD, S_GREEN, ALIGN_CENTER, 160, 175, b); }
    if (!game.saved) hud_text(F_SMALL, S_RED, ALIGN_CENTER, 160, 187, "NOT SAVED: NO SAVE CHIP");
    if (game.shown > 1) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 199, "A: CONTINUE    B: TRY AGAIN");
}
static const char *behind(int laps, char *b) { sprintf(b, "-%d LAP%s", laps, laps > 1 ? "S" : ""); return b; }

static void results(void)
{
    if (game.trial) { trial_results(); return; }
    if (cup.on) { cup_results(); return; }
    const event_t *e = &EVENTS[race.event]; bool drift = race_scored(e);
    const int w = derby.on ? 118 : 100; char b[64], t[24]; hud_flat(); hud_box(160 - w, 38, 160 + w, 206, DARK); hud_box(160 - w, 38, 160 + w, 40, GOLD);
    hud_text(F_BIG, game.place == 1 ? S_GOLD : S_WHITE, ALIGN_CENTER, 160, 66, game.place == 1 ? "YOU WIN!" : PLACE[game.place]); hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 78, e->name);
    board_t row[RACERS]; const int rows = derby.on ? 0 : race_board(row); if (derby.on) derby_results();
    for (int q = 0; q < rows; q++) {
        const int k = row[q].k, y = 93 + q * 13, st = k ? S_WHITE : S_GOLD; const float in = k >= 0 ? race.r[k].finish : 1;
        hud_text(F_SMALL, st, ALIGN_LEFT, 82, y, PLACE[q + 1]); hud_text(F_SMALL, st, ALIGN_LEFT, 116, y, row[q].name);
        if (race_timed(e)) sprintf(b, in ? "%.2f" : "%.2f...", fmaxf(0, -row[q].score / 100)); else if (drift) sprintf(b, in ? "%d" : "%d...", (int)row[q].score);
        hud_text(F_SMALL, st, ALIGN_RIGHT, 240, y, drift ? b : in && pits.on && k >= 0 && race.r[k].full < e->laps ? behind(e->laps - race.r[k].full, t) : in ? clock_(t, in) : "RACING");
    }
    if (game.friendly) { hud_text(F_HEAD, S_BLUE, ALIGN_CENTER, 160, 164, "FRIENDLY RACE"); if (game.shown > 1) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 199, "A: CONTINUE"); return; }
    if (game.quick) { if (game.shown > 1) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 199, game_cut_off() ? "A: CONTINUE" : game.online ? "A: BACK TO THE LOBBY" : "A: BACK TO THE LOBBY    B: RACE AGAIN"); return; }
    if (race.event == SPECIAL || (race.event == DUEL && special.pinks)) { special_results(); return; }
    int count = (game.prize + game.bonus + game.deal + game.medal_pays) * fminf(1, game.shown * .8f); char m[24]; sprintf(b, "%s   +%d REP", ui_money(m, count), game.rep + game.rep_medal); hud_text(F_HEAD, S_GREEN, ALIGN_CENTER, 160, 152, b);
    hud_text(F_SMALL, game.saved ? S_GOLD : S_RED, ALIGN_CENTER, 160, 164, !game.saved ? "NOT SAVED: NO SAVE CHIP" : game.deal ? "PAID IN FULL: YOUR SPONSOR DEAL" : game.bowl && game.bonus ? wrecks_paid() : game.bonus ? "SPONSOR BONUS INCLUDED" : game.best ? drift ? "NEW BEST SCORE" : "NEW BEST TIME" : "");
    sprintf(b, "REP %ld   DRIVER RANK %s (%d)", (long)me.rep, ui_rank(me.rank), (int)me.rank); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 176, b);
    if (game.note_t > 0) hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 187, game.note);
    else if (game.medal) { sprintf(b, "%s MEDAL TIME: %s INCLUDED", MEDAL_NAME[game.medal], ui_money(m, game.medal_pays)); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 187, b); }
    if (game.shown > 1) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 199, (race.event == DUEL && !game.bowl) || (race.event == BOSS && game.place == 1) || game.joined ? "A: CONTINUE" : "A: CONTINUE    B: RACE AGAIN");
}

/* ---------------------------------------------------------------- the raceway: its races, and the way round */
void ui_layout(int layout, float X, float Y, float S)
{
    const layout_t *l = &LAYOUTS[layout]; hud_flat();
    if (l->hills) S *= .78f;            /* the hillside is a larger place, and the highway goes round all of it */
    if (l->highway) S *= .44f;
    if (l->airport) S *= .44f;
    if (l->rally) S *= 1.15f;
    if (l->drift) {                     /* one line, and where it runs: brighter the higher it is */
        const int s = l->part[0] - 1, n = layout_points(layout, s); float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f, x, z, y = layout_begins(layout);
        for (int k = 0; k < n; k++) { layout_point(layout, s, k, &x, &z); x0 = fminf(x0, x); x1 = fmaxf(x1, x); z0 = fminf(z0, z); z1 = fmaxf(z1, z); }
        const float W = 340 * S * .82f, scale = fminf(W * 2 / (x1 - x0), 560 * S / (z1 - z0));
        for (int k = 0; k < n; k++) {
            layout_point(layout, s, k, &x, &z); y = drift_surface(x, y, z).y; const int q = y * 14; const float px = X + (x - (x0 + x1) / 2) * scale, py = Y + (z - (z0 + z1) / 2) * scale;
            rdpq_set_prim_color(RGBA32(255 - q / 2, 150 + q / 2, 60 + q, 255)); rdpq_fill_rectangle(px - 1, py - 1, px + 2, py + 2);
        }
        layout_point(layout, s, 0, &x, &z); const float px = X + (x - (x0 + x1) / 2) * scale, py = Y + (z - (z0 + z1) / 2) * scale; hud_box(px - 2, py - 2, px + 3, py + 3, RGBA32(255, 90, 90, 255)); return;
    }
    for (int pass = 0; pass < 2; pass++) for (int s = 0; s < layout_sections(layout); s++) if (track_uses(layout, s) == pass) {
        rdpq_set_prim_color(pass ? RGBA32(255, 206, 70, 255) : RGBA32(74, 84, 122, 255)); int n = layout_points(layout, s);
        for (int k = 0; k < n; k += pass ? 2 : 3) { float x, z; layout_point(layout, s, k, &x, &z); x = X + x * S * .82f; z = Y + z * S; rdpq_fill_rectangle(x - 1, z - 1, x + 1 + pass, z + 1 + pass); }
    }
    if (layout_net(layout) >= 0) {      /* a dot where it starts */
        const int s = (l->part[0] < 0 ? -l->part[0] : l->part[0]) - 1; float x, z; layout_point(layout, s, l->part[0] < 0 ? layout_points(layout, s) - 1 : 0, &x, &z); x = X + x * S * .82f; z = Y + z * S;
        hud_box(x - 2, z - 2, x + 3, z + 3, RGBA32(255, 90, 90, 255)); return;
    }
    float d = l->part[0] < 0 ? -1 : 1, x, z; layout_line(layout, &x, &z); x = X + x * S * .82f; z = Y + z * S;
    hud_box(x - 1, z - 4, x + 1, z + 5, RGBA32(255, 255, 255, 255)); rdpq_set_prim_color(RGBA32(255, 90, 90, 255)); rdpq_triangle(&TRIFMT_FILL, (float[]){ x + d * 13, z + 8 }, (float[]){ x + d * 5, z + 4 }, (float[]){ x + d * 5, z + 12 });
}

static void raceway_screen(void)
{
    char b[80], t[24]; hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 228));
    hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 18, 24, places[game.rally ? RALLY_PLACE : RACEWAY].name); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 24, ui_money(b, me.cash));
    sprintf(b, "RACES FOR %s", race_rule(game_sponsor(0))); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 18, 42, b);
    for (int k = 0; k < SET_SPONSORS; k++) {
        const int id = game_sponsor(k), place = *place_of(id); const event_t *e = &EVENTS[id]; int y = 60 + k * 28; bool on = k == game.pick, open = game_may_enter(id); HOT(16, y - 10, 158, y + 14, k, game.pick);
        hud_flat(); hud_box(16, y - 10, 158, y + 14, on ? RGBA32(255, 206, 70, 70) : RGBA32(30, 36, 62, 170)); if (on) hud_box(16, y - 10, 18, y + 14, GOLD);
        hud_text(F_SMALL, on ? S_GOLD : open ? S_WHITE : S_DIM, ALIGN_LEFT, 22, y, e->name);
        if (DEMO) strcpy(b, DEMO_SAYS); else if (open) sprintf(b, "%s   %s", e->type == RT_DRIFT ? "DRIFT" : e->type == RT_SPRINT ? "SPRINT" : "CIRCUIT", ui_money(t, e->prize)); else sprintf(b, "OPENS AT %d REP", e->need);
        hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 22, y + 10, b); if (campaign_deal() == id) { hud_flat(); hud_box(118, y - 9, 157, y + 1, GOLD); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 137, y - 1, "DEAL"); } if (place) hud_text(F_SMALL, place == 1 ? S_GREEN : S_BLUE, ALIGN_RIGHT, 155, y + 10, PLACE[place]);
        const medal_t m = race_medal(id, *best_of(id)); if (m) { hud_flat(); medal_dot(151, y - 4, m); }
    }
    /* the layout: closed roads dark, open ones lit, with the way they run */
    const event_t *e = &EVENTS[game_sponsor(game.pick)]; const layout_t *l = &LAYOUTS[e->layout]; const float S = .178f, X = 236, Y = 98;
    hud_flat(); hud_box(164, 35, 306, 162, RGBA32(20, 26, 50, 200));
    ui_layout(e->layout, X, Y, S);
    hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 235, 46, l->name);
    hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 177, l->about); const bool trial = race_trial(e - EVENTS); if (trial) medal_line(e - EVENTS, *best_of(e - EVENTS), 160, 168);
    if (e->type == RT_DRIFT) sprintf(b, LAYOUTS[e->layout].open ? "DRIFT, %d TO WIN   WIN %s" : "DRIFT, ONE LAP, %d TO WIN   WIN %s", race_target(e, 0, game_skill()), ui_money(t, e->prize)); else if (e->type == RT_SPRINT) sprintf(b, "FROM ONE END TO THE OTHER   WIN %s", ui_money(t, e->prize)); else sprintf(b, "%d %s   WIN %s", e->laps, e->laps == 1 ? "LAP" : "LAPS", ui_money(t, e->prize));
    hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 189, b);
    if (DEMO) hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 201, "THE RACEWAY IS " DEMO_SAYS);
    else if (me.rep < e->need && !campaign_opens(e - EVENTS)) { sprintf(b, "OPENS AT %d REP. YOU HAVE %ld", e->need, (long)me.rep); hud_text(F_SMALL, S_RED, ALIGN_CENTER, 160, 201, b); }
    else if (*place_of(e - EVENTS) == 1) { float v = *best_of(e - EVENTS); char c[24]; if (e->type == RT_DRIFT) sprintf(c, "%d", (int)v); else clock_(c, v); sprintf(b, "SPONSOR BONUS PAID   BEST %s", c); hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 201, b); }
    else { sprintf(b, "SPONSOR BONUS FOR YOUR FIRST WIN: %s", ui_money(t, e->bonus)); hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 201, b); }
    /* the chapter's deal */
    const int id = e - EVENTS, looks = score_looks(&me.ride[me.cur]), want = CHAPTER[campaign_chapter()].looks; int style = S_GOLD; bool offer = false;
    if (campaign_deal_done()) { sprintf(b, "DEAL OF CHAPTER %d PAID. THE NEXT CHAPTER BRINGS ONE", campaign_chapter() + 1); if (campaign_won()) sprintf(b, "YOUR LAST DEAL IS PAID"); style = S_DIM; }
    else if (campaign_deal() == id) sprintf(b, "SIGNED: A WIN HERE PAYS %s", ui_money(t, campaign_deal_pays(id)));
    else if (looks < want) { sprintf(b, "FOR A DEAL THEY WANT %d LOOKS. YOU HAVE %d", want, looks); style = S_RED; }
    else { sprintf(b, "ONE DEAL A CHAPTER: SIGN, AND A WIN PAYS %s", ui_money(t, campaign_deal_pays(id))); offer = true; }
    hud_text(F_SMALL, style, ALIGN_CENTER, 160, 213, b);
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 228, pads_text(offer ? trial ? "A: RACE   Z: TIME TRIAL   R: SIGN DEAL   B: BACK" : "A: RACE    R: SIGN THE DEAL    B: BACK" : campaign_deal() == id ? trial ? "A: RACE   Z: TIME TRIAL   R: CALL IT OFF   B: BACK" : "A: RACE    R: CALL IT OFF    B: BACK" : trial ? "A: RACE    Z: TIME TRIAL    B: BACK" : "A: RACE    STICK: CHOOSE    B: BACK", false));
}

static void scanner_card(void) { say(scanner.good ? S_GREEN : S_RED, scanner.text); say_card(scanner.good ? RGBA32(90, 230, 110, 255) : (get_ticks_ms() / 200) & 1 ? RGBA32(255, 50, 60, 255) : RGBA32(70, 120, 255, 255)); }

/* what a street race brought: at the right, under the cash it goes to, while the player drives on */
static void race_done(void)
{
    const typeof(game.done) *d = &game.done; if (d->t <= 0) return;
    char b[40], m[24]; const bool won = d->place == 1; const float in = 8 - d->t, slide = fmaxf(0, 1 - in * 4) * 130 + fmaxf(0, 1 - d->t * 4) * 130, x1 = 306 + (int)slide, x0 = x1 - 112; const color_t c = won ? GOLD : !d->place ? RGBA32(255, 60, 60, 255) : RGBA32(90, 200, 255, 255);
    hud_flat(); hud_box(x0, 64, fminf(320, x1), d->cash || d->rep ? 121 : 98, RGBA32(6, 8, 20, 180)); hud_box(x0, 64, fminf(320, x1), 65, c); if (slide > 0) return;
    hud_text(F_HEAD, won ? S_GOLD : d->place ? S_WHITE : S_RED, ALIGN_RIGHT, 302, 78, won ? "YOU WIN!" : d->place ? PLACE[d->place] : "BUSTED"); snprintf(b, 19, "%s", d->name); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 302, 87, b);
    hud_text(F_SMALL, d->place ? S_BLUE : S_WHITE, ALIGN_RIGHT, 302, 96, d->more); if (!d->cash && !d->rep) return;
    sprintf(b, "+%s", ui_money(m, d->cash * fminf(1, in * .8f))); hud_text(F_HEAD, S_GREEN, ALIGN_RIGHT, 302, 109, b); sprintf(b, "+%d REP", d->rep); hud_text(F_SMALL, S_GREEN, ALIGN_RIGHT, 302, 118, b);
}

bool ui_draw(const car_t *c, bool paused, const char *hint)
{
    char b[120], t[24];
    load_icons();
    if (whole && !(game.mode == G_MAP && game.whole) && ++whole_idle > 6) { sprite_free(whole); whole = NULL; }
    if (paused) return false;
    switch (game.mode) {
    case G_FRONT: front_draw(); return true;
    case G_MAP: map_screen(c); return true;
    case G_RACEWAY: raceway_screen(); return true;
    case G_BOWL: bowl_screen(); return true;
    case G_CUP: cup_screen(); return true;
    case G_ENDURO: enduro_screen(); return true;
    case G_HOME: home_draw(); return true;
    case G_STORY: campaign_draw(game.page); return true;
    case G_CARD: special_draw(); return true;
    case G_SHOP: shop_draw(); if (game.note_t > 0) {        /* beside the panel, on two lines */
            strcpy(b, game.note); char *two = strstr(b, ": "); if (two) { *two = 0; hud_text(F_SMALL, S_GOLD, ALIGN_RIGHT, 302, 72, two + 2); } hud_text(F_SMALL, S_GOLD, ALIGN_RIGHT, 302, 62, b);
        }
        return true;
    case G_RESULTS: results(); return true;
    case G_RACE: PC_ONLY(pc_sides(false);) name_tags(); PC_ONLY(pc_sides(true);) race_info(); if (!derby.on) special_hud(); cops_hud(); if (scanner.t > 0 && cops_about()) { say_y = 90; scanner_card(); say_y = 18; } if (game.online && netplay.say_t > 0) hud_text(F_SMALL, S_RED, ALIGN_CENTER, 160, 74, netplay.say); break;
    case G_FREE:
        if (bench_scene() >= 0 || bench_done()) break;
        hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 28, ui_money(b, me.cash));
        PC_ONLY(pc_sides(false);) name_tags(); PC_ONLY(pc_sides(true);) special_hud();
        cops_hud();
        race_done();
        if (scanner.t > 0) scanner_card();
        else if (company()) { }
        else if (game.near >= 0) {
            const place_t *p = &places[game.near];
            say(S_WHITE, p->name); const int style = place_facts(game.near, b); say(style == S_WHITE ? S_BLUE : style, b); sprintf(b, pads_text(game.near == SPECIAL_PLACE ? "%s   C RIGHT: HAVE A LOOK" : p->event < 0 ? "C RIGHT: GO IN" : DEMO && demo_place(game.near) ? "%s   C RIGHT: HAVE A LOOK" : game_may_enter(p->event) ? p->event != BOSS && netplay_beside(c) ? "%s   C RIGHT: RACE TOGETHER" : "%s   C RIGHT: RACE" : "%s", true), p->what);
            if (race_trial(p->event)) { const medal_t have = race_medal(p->event, *best_of(p->event)); char n[32]; if (have < MEDAL_GOLD) { sprintf(n, "%s AT %s", MEDAL_NAME[have + 1], clock_(t, race_medal_time(p->event, have + 1))); say(S_WHITE, n); } }
            say(S_GOLD, b); if (race_trial(p->event) && game_may_enter(p->event)) say(S_GOLD, "D-PAD DOWN:  TIME TRIAL"); say_card(p->color);
        } else if (game.duel) {
            sprintf(b, "%s WANTS TO RACE", EVENTS[DUEL].rival[0]); say(S_WHITE, b);
            const bool pinks = me.set.pinks && me.cur != V_TENSHI && !game.online && !extras; if (pinks) strcpy(b, pads_text("FOR PINK SLIPS   C RIGHT: RACE", true)); else sprintf(b, pads_text("WIN %s   C RIGHT: RACE", true), ui_money(t, EVENTS[DUEL].prize)); say(S_GOLD, b); say_card(RGBA32(255, 70, 70, 255));
        } else if (game.online && netplay.say_t > 0) { say(S_BLUE, netplay.say); say_card(RGBA32(90, 200, 255, 255)); }
        else if (game.note_t > 0) { say(S_GOLD, game.note); say_card(GOLD); }
        else if (cops_chase()) { }
        else if (game.tip_t > 0) {
            sprintf(b, "TIP %d OF %d", finds_tips(), NUM_TIPS); say(S_GOLD, b); sprintf(b, "%s ", pads_text(TIPS[game.tip][0], true)); strncat(b, pads_text(TIPS[game.tip][1], true), sizeof b - strlen(b) - 1); say(S_WHITE, b); say_card(GOLD);
        } else if (hint) { say(S_BLUE, pads_text(hint, false)); say_card(RGBA32(90, 200, 255, 255)); }
        sprintf(b, "%s   REP %ld", game_tier(), (long)me.rep); hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 302, 38, b);
        if (!campaign_won()) { int done, n = campaign_goals(&done); if (DEMO && campaign_chapter()) strcpy(b, "CHAPTER 2   FULL GAME"); else if (done < n) sprintf(b, "CHAPTER %d   %d/%d", campaign_chapter() + 1, done, n); else sprintf(b, "CHAPTER %d   BOSS", campaign_chapter() + 1); hud_text(F_SMALL, done < n ? S_WHITE : S_GOLD, ALIGN_RIGHT, 302, 48, b); }
        break;
    }
    (void)t;
    if (game.arrow) { PC_ONLY(pc_beside(160);)
        arrow(game.aim, 160, 27);
        if (game.mode == G_FREE) { int far = nav.left; sprintf(b, "%d M", far - far % 10); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 46, b); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 302, 58, game.hide ? "HIDING SPOT" : places[game.target].name); }
    }
    return false;
}

void ui_arrival(int world)
{
    static const struct { const char *name, *from; color_t c; } A[WORLDS] = { [WORLD_CITY] = { "DOWNTOWN", "BACK IN THE CITY", { 90, 200, 255, 255 } }, [WORLD_TRACK] = { "SR64 RACEWAY", "BACK IN THE CITY", { 90, 200, 255, 255 } },
        [WORLD_HILLS] = { "THE HILLSIDE", "ACROSS THE BRIDGE", { 120, 220, 150, 255 } }, [WORLD_HIGHWAY] = { "THE HIGHWAY", "ALL AROUND THE CITY", { 255, 190, 70, 255 } }, [WORLD_AIRPORT] = { "THE AIRPORT", "CLEARED FOR TAKEOFF", { 190, 150, 255, 255 } }, [WORLD_RALLY] = { "RALLY PARK", "MUDHOUND OFF-ROAD", { 240, 150, 70, 255 } }, [WORLD_DERBY] = { "THE RUST BOWL", "MUD, SCRAP AND GLORY", { 255, 140, 60, 255 } }, [WORLD_DRIFT] = { "", "", { 255, 70, 180, 255 } } };
    const bool drift = world == WORLD_DRIFT; const char *name = drift ? drift_place(game.heading) : A[world].name, *from = drift ? LAYOUTS[game.heading].name : A[world].from;
    rdpq_sync_pipe(); hud_flat(); hud_box(60, 131, 260, 132, A[world].c); hud_text(F_BIG, 0, 1, 160, 124, name); hud_text(F_SMALL, 2, 1, 160, 146, from);
}

void ui_fade(void)
{
    if (game.fade <= 0.01f) return;
    hud_flat(); hud_box(0, 0, 320, 240, RGBA32(0, 0, 0, (int)(game.fade * 255)));
}
