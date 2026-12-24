#include <math.h>
#include "city.h"
#include "game.h"
#include "hud.h"
#include "nav.h"
#include "ui.h"

#define DARK RGBA32(6, 8, 20, 215)
static const color_t CYAN = { 90, 200, 255, 255 }, GOLD = { 255, 206, 70, 255 };
static const char *const PLACE[] = { "", "1ST", "2ND", "3RD", "4TH" };
static sprite_t *icons;

static const char *clock_(char *b, float t) { if (t <= 0) return "--:--.-"; int d = t * 100 + .5f; sprintf(b, "%d:%02d.%02d", d / 6000, d / 100 % 60, d % 100); return b; }
/* rdpq reads $ as an escape, so it is doubled */
static const char *money(char *b, int v) { if (v >= 1000) sprintf(b, "$$%d,%03d", v / 1000, v % 1000); else sprintf(b, "$$%d", v); return b; }

static void icon(int which, float x, float y, float size, color_t c)
{
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER1((0, 0, 0, PRIM), (TEX0, 0, PRIM, 0))); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_mode_filter(FILTER_BILINEAR); rdpq_set_prim_color(c);
    rdpq_sprite_blit(icons, x - size / 2, y - size / 2, &(rdpq_blitparms_t){ .s0 = (which & 1) * 32, .t0 = (which >> 1) * 32, .width = 32, .height = 32, .scale_x = size / 32, .scale_y = size / 32 });
}

/* the arrow that shows the way: flat on an imaginary table, seen from behind */
static void arrow(float aim, float cx, float cy)
{
    static const float P[7][2] = { { 0, 1.05f }, { -.86f, .02f }, { .86f, .02f }, { -.36f, .10f }, { .36f, .10f }, { -.36f, -.85f }, { .36f, -.85f } };
    float s = sinf(aim), c = cosf(aim), v[7][2]; hud_flat();
    for (int pass = 0; pass < 3; pass++) {
        for (int k = 0; k < 7; k++) {
            float g = pass == 0 ? 1.16f : 1, px = P[k][0] * g, py = P[k][1] * g, x = px * c - py * s, y = px * s + py * c, w = 1 / (1 + y * .22f);
            v[k][0] = cx + x * 21 * w; v[k][1] = cy - y * 12.5f * w + (pass == 0 ? 2 : pass == 1 ? 3 : 0);
        }
        rdpq_set_prim_color(pass == 0 ? RGBA32(4, 6, 16, 190) : pass == 1 ? RGBA32(170, 90, 0, 255) : RGBA32(255, 196, 50, 255));
        rdpq_triangle(&TRIFMT_FILL, v[0], v[1], v[2]); rdpq_triangle(&TRIFMT_FILL, v[3], v[4], v[5]); rdpq_triangle(&TRIFMT_FILL, v[4], v[6], v[5]);
    }
}

/* ---------------------------------------------------------------- on the maps */
typedef struct { float x, y, s, s0, t0, x1, y1; } mapview_t;    /* screen corner, px per map px, first map px, far corner */
static bool on_map(const mapview_t *m, float wx, float wz, float *x, float *y, float edge)
{
    *x = m->x + ((wx - streets.x0) / 3 - m->s0) * m->s; *y = m->y + ((wz - streets.z0) / 3 - m->t0) * m->s;
    return *x > m->x + edge && *y > m->y + edge && *x < m->x1 - edge && *y < m->y1 - edge;
}

static void draw_route(const mapview_t *m, bool racing)
{
    float x, y; hud_flat(); rdpq_set_prim_color(RGBA32(255, 196, 50, 255));
    int n = racing ? race.n - 10 : nav.n;
    for (int k = racing ? race.r[0].at / PATH_STEP : 0; k < n; k += racing ? 2 : 1)
        if (on_map(m, racing ? race.x[k] : nav.p[k][0], racing ? race.z[k] : nav.p[k][1], &x, &y, 1)) rdpq_fill_rectangle(x - 1, y - 1, x + 1, y + 1);
}

static void draw_place(const mapview_t *m, int k, float size, bool keep)
{
    float x, y; bool in = on_map(m, places[k].x, places[k].z, &x, &y, size / 2);
    if (!in && !keep) return;
    x = CLAMP(x, m->x + size / 2, m->x1 - size / 2); y = CLAMP(y, m->y + size / 2, m->y1 - size / 2);
    hud_flat(); hud_box(x - size / 2, y - size / 2, x + size / 2, y + size / 2, RGBA32(6, 8, 20, 230)); icon(places[k].icon, x, y, size, places[k].color);
}

void ui_minimap(int x, int y, int size, int s0, int t0)
{
    if (!icons) icons = sprite_load("rom:/gfx/icons.sprite");
    mapview_t m = { x, y, 1, s0, t0, x + size, y + size };
    if (game.mode == G_RACE) {
        draw_route(&m, true);
        for (int k = 1; k < RACERS; k++) { float a, b; if (on_map(&m, race.r[k].c->x, race.r[k].c->z, &a, &b, 2)) hud_box(a - 2, b - 2, a + 2, b + 2, RGBA32(70, 230, 255, 255)); }
        return;
    }
    if (game.mode != G_FREE) return;
    if (game.arrow) draw_route(&m, false);
    for (int k = 0; k < NUM_PLACES; k++) draw_place(&m, k, 10, k == game.target);
}

/* ---------------------------------------------------------------- the city map */
static void place_facts(int k, float y)
{
    char b[80], t[24], c[24]; const place_t *p = &places[k];
    if (p->event >= 0) {
        const event_t *e = &EVENTS[p->event];
        sprintf(b, "WIN %s   BEST %s   %s", money(c, e->prize), clock_(t, me.best[p->event]), me.place[p->event] ? PLACE[me.place[p->event]] : "NOT RACED YET");
    } else sprintf(b, "PARTS THAT CHANGE HOW YOUR CAR DRIVES");
    hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, y, b);
}

static void map_screen(const car_t *c)
{
    char b[80]; hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 225));
    /* the part of the picture that has streets in it, 6 px around */
    const int s0 = (streets.xs[0] - streets.x0) / 3 - 6, t0 = (streets.zs[0] - streets.z0) / 3 - 6, w = (streets.xs[streets.nx - 1] - streets.xs[0]) / 3 + 12, h = (streets.zs[streets.nz - 1] - streets.zs[0]) / 3 + 12;
    const float S = .72f, X = 160 - w * S / 2, Y = 26; mapview_t m = { X, Y, S, s0, t0, X + w * S, Y + h * S };
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER1((TEX0, 0, PRIM, 0), (TEX0, 0, PRIM, 0))); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_mode_filter(FILTER_BILINEAR); rdpq_set_prim_color(RGBA32(90, 140, 215, 255));
    rdpq_sprite_blit(hud_map, X, Y, &(rdpq_blitparms_t){ .s0 = s0, .t0 = t0, .width = w, .height = h, .scale_x = S, .scale_y = S });
    draw_route(&m, false);
    for (int k = 0; k < NUM_PLACES; k++) if (k != game.cursor) draw_place(&m, k, 13, true);
    float x, y; on_map(&m, places[game.cursor].x, places[game.cursor].z, &x, &y, 0); hud_flat(); hud_box(x - 13, y - 13, x + 13, y + 13, places[game.cursor].color); draw_place(&m, game.cursor, 22, true);
    on_map(&m, c->x, c->z, &x, &y, 0); float s = sinf(c->h), k = cosf(c->h); hud_flat(); rdpq_set_prim_color(RGBA32(255, 70, 90, 255));
    rdpq_triangle(&TRIFMT_FILL, (float[]){ x + s * 7, y + k * 7 }, (float[]){ x - s * 4 + k * 4, y - k * 4 - s * 4 }, (float[]){ x - s * 4 - k * 4, y - k * 4 + s * 4 });
    hud_text(F_HEAD, S_BLUE, ALIGN_LEFT, 18, 22, "CITY MAP"); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 22, money(b, me.cash));
    const place_t *p = &places[game.cursor];
    int far = nav.left; sprintf(b, "%s  -  %s  -  %d M", p->name, p->what, far - far % 10); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 210, b);
    place_facts(game.cursor, 220);
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 231, game.target == game.cursor ? "A: ARROW OFF    STICK: NEXT    B: BACK" : "A: SHOW ME THE WAY    STICK: NEXT    B: BACK");
}

/* ---------------------------------------------------------------- the performance shop */
static void bar(float y, const char *name, float now, float next, float lo, float hi)
{
    hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, y + 6, name); hud_flat();
    float a = CLAMP((now - lo) / (hi - lo), 0, 1), b = CLAMP((next - lo) / (hi - lo), 0, 1);
    hud_box(68, y, 156, y + 5, RGBA32(40, 46, 70, 255)); if (b > a) hud_box(68, y, 68 + 88 * b, y + 5, GOLD); hud_box(68, y, 68 + 88 * a, y + 5, CYAN);
}

static void shop_screen(void)
{
    char b[80]; hud_flat(); hud_box(12, 14, 166, 226, DARK); hud_box(12, 14, 166, 16, RGBA32(255, 60, 50, 255));
    hud_text(F_HEAD, S_RED, ALIGN_LEFT, 20, 32, "REDLINE"); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 158, 32, money(b, me.cash));
    for (int k = 0; k < NUM_PARTS; k++) {
        int y = 40 + k * 15, l = me.part[k]; bool sel = k == game.cursor;
        hud_flat(); if (sel) hud_box(16, y, 162, y + 13, RGBA32(60, 90, 160, 255));
        for (int q = 0; q < MAX_LEVEL; q++) hud_box(76 + q * 10, y + 4, 84 + q * 10, y + 9, q < l ? CYAN : RGBA32(70, 76, 100, 255));
        hud_text(F_SMALL, sel ? S_WHITE : S_DIM, ALIGN_LEFT, 20, y + 9, PARTS[k].name);
        bool can = l < MAX_LEVEL && me.cash >= PARTS[k].price[l]; hud_text(F_SMALL, l == MAX_LEVEL ? S_BLUE : can ? S_GREEN : S_RED, ALIGN_RIGHT, 158, y + 9, l == MAX_LEVEL ? "MAX" : money(b, PARTS[k].price[l]));
    }
    hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 20, 141, PARTS[game.cursor].line);
    const carspec_t *s = &game.spec, *n = &game.next, *lo = &CAR_TUNES[TUNE_STOCK], *hi = &CAR_TUNES[TUNE_MAX];
    bar(148, "POWER", s->torque * s->redline, n->torque * n->redline, lo->torque * lo->redline * .6f, hi->torque * hi->redline);
    bar(157, "GRIP", s->mu, n->mu, lo->mu * .7f, hi->mu); bar(166, "BRAKES", s->brake, n->brake, lo->brake * .7f, hi->brake);
    bar(175, "LIGHT", -s->mass, -n->mass, -lo->mass * 1.05f, -hi->mass); bar(184, "NITROUS", s->nitro, n->nitro, lo->nitro * .5f, hi->nitro);
    if (game.next100 < game.t100 - .04f) sprintf(b, "0-100 KM/H  %.1f > %.1f S", game.t100, game.next100); else sprintf(b, "0-100 KM/H  %.1f S", game.t100);
    hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 20, 203, b);
    hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 20, 218, game.saved ? "A: BUY    B: LEAVE" : "A: BUY  B: LEAVE  (NOT SAVED)");
}

/* ---------------------------------------------------------------- racing */
static void race_info(void)
{
    char b[64], t[24]; const racer_t *p = &race.r[0];
    static float shown_gap[RACERS], next; if (race.clock > next || race.clock < next - 1) { next = race.clock + .4f; for (int k = 1; k < RACERS; k++) shown_gap[k] = (race.r[k].at - p->at) / fmaxf(12, p->c->speed); }
    sprintf(b, "%d", p->place); hud_text(F_BIG, p->place == 1 ? S_GOLD : S_WHITE, ALIGN_LEFT, 18, 34, b); hud_text(F_HEAD, S_DIM, ALIGN_LEFT, 33, 34, "/4");
    for (int q = 1; q <= RACERS; q++) for (int k = 0; k < RACERS; k++) if (race.r[k].place == q) {
        float gap = shown_gap[k];
        if (k == 0 || race.state == RACE_GRID) sprintf(b, "%d %s", q, k ? EVENTS[race.event].rival[k - 1] : "YOU"); else if (race.r[k].finish) sprintf(b, "%d %s  IN", q, EVENTS[race.event].rival[k - 1]); else sprintf(b, "%d %s %+.1f", q, EVENTS[race.event].rival[k - 1], gap);
        hud_text(F_SMALL, k ? S_WHITE : S_GOLD, ALIGN_LEFT, 18, 36 + q * 10, b);
    }
    int d = fmaxf(0, race.clock) * 10; sprintf(b, "%d:%02d.%d", d / 600, d / 10 % 60, d % 10); hud_text(F_HEAD, S_WHITE, ALIGN_RIGHT, 302, 28, b);
    if (me.best[race.event] > 0) { sprintf(b, "BEST %s", clock_(t, me.best[race.event])); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 302, 38, b); }
    int left = race.end - p->at; if (left < 0) left = 0;
    sprintf(b, "%d M TO GO", left - left % 10); hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 302, 48, b);
    if (race.state == RACE_GRID) {
        int n = ceilf(-race.clock); if (n > 3) hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 100, EVENTS[race.event].name); else { sprintf(b, "%d", n); hud_text(F_BIG, S_GOLD, ALIGN_CENTER, 160, 104, b); }
    } else if (race.clock < 1) hud_text(F_BIG, S_GREEN, ALIGN_CENTER, 160, 104, "GO!");
    else if (race.wrong_way) hud_text(F_HEAD, S_RED, ALIGN_CENTER, 160, 100, "WRONG WAY");
}

static void results(void)
{
    char b[64], t[24]; hud_flat(); hud_box(60, 44, 260, 196, DARK); hud_box(60, 44, 260, 46, GOLD);
    hud_text(F_BIG, game.place == 1 ? S_GOLD : S_WHITE, ALIGN_CENTER, 160, 72, game.place == 1 ? "YOU WIN!" : PLACE[game.place]); hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 84, EVENTS[race.event].name);
    for (int k = 0; k < RACERS; k++) {
        const racer_t *r = &race.r[k]; int y = 86 + r->place * 13, st = k ? S_WHITE : S_GOLD;
        hud_text(F_SMALL, st, ALIGN_LEFT, 82, y, PLACE[r->place]); hud_text(F_SMALL, st, ALIGN_LEFT, 116, y, k ? EVENTS[race.event].rival[k - 1] : "YOU"); hud_text(F_SMALL, st, ALIGN_RIGHT, 240, y, r->finish ? clock_(t, r->finish) : "RACING");
    }
    int count = game.prize * fminf(1, game.shown * .8f); char m[24]; sprintf(b, "PRIZE %s", money(m, count)); hud_text(F_HEAD, S_GREEN, ALIGN_CENTER, 160, 160, b);
    hud_text(F_SMALL, game.saved ? S_GOLD : S_RED, ALIGN_CENTER, 160, 173, !game.saved ? "NOT SAVED: NO SAVE CHIP" : game.best ? "NEW BEST TIME" : "");
    if (game.shown > 1) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 187, "A: CONTINUE    B: RACE AGAIN");
}

bool ui_draw(const car_t *c, bool paused)
{
    char b[80], t[24];
    if (!icons) icons = sprite_load("rom:/gfx/icons.sprite");
    if (paused) return false;
    switch (game.mode) {
    case G_MAP: map_screen(c); return true;
    case G_SHOP: shop_screen(); return true;
    case G_RESULTS: results(); return true;
    case G_RACE: race_info(); break;
    case G_FREE:
        hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 28, money(b, me.cash));
        if (game.near >= 0) {
            const place_t *p = &places[game.near];
            hud_flat(); hud_box(44, 56, 276, 102, DARK); hud_box(44, 56, 276, 58, p->color);
            hud_text(F_HEAD, S_WHITE, ALIGN_CENTER, 160, 73, p->name); place_facts(game.near, 84); sprintf(b, "C RIGHT: %s", p->event >= 0 ? "RACE" : "GO IN"); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 96, b);
        }
        break;
    }
    (void)t;
    if (game.arrow) {
        arrow(game.aim, 160, 34);
        if (game.mode == G_FREE) { int far = nav.left; sprintf(b, "%s  %d M", places[game.target].name, far - far % 10); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 58, b); }
    }
    return false;
}

void ui_fade(void)
{
    if (game.fade <= 0.01f) return;
    hud_flat(); hud_box(0, 0, 320, 240, RGBA32(0, 0, 0, (int)(game.fade * 255)));
}
