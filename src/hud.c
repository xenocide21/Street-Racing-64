#include <libdragon.h>
#include <math.h>
#include <malloc.h>
#include <string.h>
#include "opx_protocol.h"
#include "pads.h"
#include "city.h"
#include "hud.h"
#include "render.h"
#include "traffic.h"
#include "bench.h"
#include "game.h"
#include "ui.h"
#include "front.h"
#include "campaign.h"

static sprite_t *tach, *dial, *glow; sprite_t *hud_map;

void hud_init(void)
{
    static const char *const FILE_[3] = { "rom:/fonts/small.font64", "rom:/fonts/big.font64", "rom:/fonts/head.font64" };
    for (int k = 0; k < 3; k++) {
        rdpq_font_t *f = rdpq_font_load(FILE_[k]);
        const color_t C[6] = { { 240, 246, 255, 255 }, { 90, 200, 255, 255 }, { 150, 160, 184, 255 }, { 255, 206, 70, 255 }, { 255, 80, 80, 255 }, { 110, 255, 140, 255 } };
        for (int s = 0; s < 6; s++) rdpq_font_style(f, s, &(rdpq_fontstyle_t){ .color = C[s], .outline_color = RGBA32(4, 6, 16, 255) });
        rdpq_text_register_font(F_SMALL + k, f);
    }
    tach = sprite_load("rom:/gfx/tach.sprite"); dial = sprite_load("rom:/gfx/boost.sprite"); glow = sprite_load("rom:/gfx/glow.sprite"); ui_init();
}

#ifdef TEXT_CHECK       /* for tests: says once which lines of a picture run into each other or off the screen */
static struct { float x0, y0, x1, y1; char s[61]; } lines[64]; static int nline;
static struct { uint32_t magic, n; char s[12000]; } texts __attribute__((aligned(16))) = { 0x54585453, 0 };       /* tools/run.js prints it at the end */
static void text_check(const rdpq_paragraph_t *p, int font, float x, float y, const char *s)
{
    static uint32_t told[256]; static int ntold; if (nline == 64) return;
    const float x0 = x + p->bbox.x0, x1 = x + p->bbox.x1, y0 = y - (font == F_BIG ? 15 : font == F_HEAD ? 10 : 6), y1 = y + 1;
    for (int k = -1; k < nline; k++) {
        const char *o = k < 0 ? "THE EDGE" : lines[k].s;
        if (k < 0 ? x0 >= 8 && x1 <= 312 && y0 >= 6 && y1 <= 234 : x0 + 1 >= lines[k].x1 || x1 - 1 <= lines[k].x0 || y0 >= lines[k].y1 || y1 <= lines[k].y0) continue;
        uint32_t h = 5381; for (const char *c = s; *c; c++) h = h * 33 + (*c >= '0' && *c <= '9' ? '0' : *c); for (const char *c = o; *c; c++) h = h * 33 + (*c >= '0' && *c <= '9' ? '0' : *c);
        int t = 0; while (t < ntold && told[t] != h) t++;
        if (t < ntold || ntold == 256) continue;
        told[ntold++] = h; if (texts.n < sizeof texts.s - 250) { texts.n += sprintf(texts.s + texts.n, "mode %d page %d: \"%s\" (%.0f,%.0f-%.0f,%.0f) meets \"%s\"\n", game.mode, game.page, s, x0, y0, x1, y1, o); data_cache_hit_writeback(&texts, sizeof texts); }
    }
    lines[nline].x0 = x0; lines[nline].y0 = y0; lines[nline].x1 = x1; lines[nline].y1 = y1; strcpy(lines[nline].s, s); nline++;
}
#endif

/* Display lists that are no longer drawn are freed a few frames later, when nothing can still be reading them. (rdpq_call_deferred
   counts one signal from the RSP per call; two in a row can count as one in the emulator, and then nothing is ever freed.) */
#define KEEP_FRAMES 6
static struct { rspq_block_t *b[64]; int n; } bin[KEEP_FRAMES]; static int bin_now;
static void drop(rspq_block_t *b) { typeof(bin[0]) *q = &bin[bin_now]; assertf(q->n < 64, "too many texts dropped in a frame"); q->b[q->n++] = b; }
void hud_frame(void)
{
#ifdef TEXT_CHECK
    nline = 0;
#endif
    bin_now = (bin_now + 1) % KEEP_FRAMES; typeof(bin[0]) *q = &bin[bin_now];
    while (q->n) rspq_block_free(q->b[--q->n]);
}

/* Laying out a line of text costs far more than drawing it, and sending its letters one by one is not free either.
   So layouts are kept until they go unused, and one that stays in place is recorded as a display list. */
#define KEPT 48
static struct { rdpq_paragraph_t *p; rspq_block_t *b; uint32_t used; float x, y; uint8_t font, style, align; char s[61]; } kept[KEPT];
/* The texts come and go in small pieces, and after an hour there was memory enough but no 90 KB of it in one place. So at every
   change of scene all that can be made again is given back, before anything large is loaded. Takes a frame or so; not while a list is recorded. */
void hud_forget(void)
{
    rspq_wait();
    for (int f = 0; f < KEEP_FRAMES; f++) while (bin[f].n) rspq_block_free(bin[f].b[--bin[f].n]);
    for (int k = 0; k < KEPT; k++) { if (kept[k].b) rspq_block_free(kept[k].b); if (kept[k].p) rdpq_paragraph_free(kept[k].p); }
    memset(kept, 0, sizeof kept); render_forget(); front_forget(); ui_forget(); campaign_forget();
}
/* While a picture is drawn nothing can be given back: its commands are not on their way yet. So whoever finds no room goes without, and
   gets it a picture later, from hud_make_room(). Not again and again: if there is still none, a second passes before the next try */
static bool crowded; static uint32_t cleared;
bool hud_room(int bytes) { void *volatile room = malloc(bytes); free(room); if (!room && TICKS_SINCE(cleared) > TICKS_FROM_MS(1000)) crowded = true; return room; }
void hud_make_room(void) { if (crowded) { crowded = false; cleared = TICKS_READ(); hud_forget(); } }
void hud_text(int font, int style, int align, float x, float y, const char *s)
{
    static uint32_t now; now++; int k = 0, old = 0;
    if (!*s) return;
    s = pads_hint(s); PC_ONLY(pc_beside(align == ALIGN_LEFT ? x + 40 : align == ALIGN_RIGHT ? x - 40 : x);) HOT_TEXT(font, align, x, y, s);
    for (; k < KEPT; k++) {
        if (kept[k].p && kept[k].font == font && kept[k].style == style && kept[k].align == align && !strcmp(kept[k].s, s)) break;
        if (!kept[k].p || (kept[old].p && kept[k].used < kept[old].used)) old = k;
    }
    x = align == ALIGN_CENTER ? x - 150 : align == ALIGN_RIGHT ? x - 300 : x;
    bool again = k < KEPT && kept[k].x == x && kept[k].y == y;            /* the same as the last time it was drawn */
    if (k == KEPT) {
        k = old; int n = strlen(s); if (n > 60) n = 60;
        if (kept[k].p) rdpq_paragraph_free(kept[k].p);
        kept[k].font = font; kept[k].style = style; kept[k].align = align; memcpy(kept[k].s, s, n); kept[k].s[n] = 0;
        kept[k].p = rdpq_paragraph_build(&(rdpq_textparms_t){ .style_id = style, .align = align, .width = align == ALIGN_LEFT ? 290 : 300 }, font, kept[k].s, &n);
    }
    kept[k].used = now; kept[k].x = x; kept[k].y = y;
#ifdef TEXT_CHECK
    text_check(kept[k].p, font, x, y, kept[k].s);
#endif
    if (!again && kept[k].b) { drop(kept[k].b); kept[k].b = NULL; }
    if (again && !kept[k].b) { render_aside(true); rspq_block_begin(); rdpq_paragraph_render(kept[k].p, x, y); kept[k].b = rspq_block_end(); render_aside(false); }
    if (kept[k].b) rspq_block_run(kept[k].b); else rdpq_paragraph_render(kept[k].p, x, y);
}

void hud_box(float x0, float y0, float x1, float y1, color_t c) { PC_ONLY(pc_beside((x0 + x1) / 2);) rdpq_set_prim_color(c); rdpq_fill_rectangle(x0, y0, x1, y1); }
void hud_flat(void) { rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER_FLAT); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); }

/* a dial that fills the screen: the tachometer, or the boost gauge */
void hud_gauge(bool boost, float x, float y, float value, float red)
{
    const float k = boost ? 6.2f : 2.9f, half = (boost ? 16 : 36) * k, over = CLAMP((value / red - .8f) * 5, 0, 1); float a = boost ? 150 + 9.6f * fminf(25, value * 2.9f) : 135 + 30 * value, jig = over * .012f * ((rand() & 255) / 128.0f - 1); a = a * .0174533f + jig; const float ux = cosf(a), uy = sinf(a);
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER_TEX); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_mode_filter(FILTER_BILINEAR); rdpq_sprite_blit(boost ? dial : tach, x - half, y - half, &(rdpq_blitparms_t){ .scale_x = k, .scale_y = k, .filtering = true });
    hud_flat(); const float l = half * .84f, w = half * .05f; rdpq_set_prim_color(RGBA32(120, 16, 20, 150)); rdpq_triangle(&TRIFMT_FILL, (float[]){ x + ux * l + 3, y + uy * l + 5 }, (float[]){ x - uy * w + 3, y + ux * w + 5 }, (float[]){ x + uy * w + 3, y - ux * w + 5 });
    rdpq_set_prim_color(RGBA32(255, 90, 60, 255)); rdpq_triangle(&TRIFMT_FILL, (float[]){ x + ux * l, y + uy * l }, (float[]){ x - uy * w, y + ux * w }, (float[]){ x + uy * w, y - ux * w });
    hud_box(x - w * 1.5f, y - w * 1.5f, x + w * 1.5f, y + w * 1.5f, RGBA32(30, 32, 44, 255));
}

/* two headlights a long way off in the dark, p from 0 to 1 as they arrive */
void hud_headlights(float p)
{
    if (p <= 0) return;
    const float near = 1 / (1.02f - p * .98f), gap = 5.5f * near, size = .30f + .13f * near, y = 128 - 1.6f * near;
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER1((0, 0, 0, PRIM), (TEX0, 0, PRIM, 0))); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_mode_filter(FILTER_BILINEAR);
    for (int pass = 0; pass < 2; pass++) for (int s = -1; s <= 1; s += 2) {
        const float k = size * (pass ? 1 : 3.4f), x = 160 + s * gap; rdpq_set_prim_color(pass ? RGBA32(255, 250, 235, 255) : RGBA32(150, 170, 255, (int)(110 * fminf(1, p * 4))));
        rdpq_sprite_blit(glow, x - 16 * k, y - 16 * k, &(rdpq_blitparms_t){ .scale_x = k, .scale_y = k, .filtering = true });
    }
    hud_flat(); if (p > .9f) hud_box(0, 0, 320, 240, RGBA32(255, 250, 240, (int)((p - .9f) * 10 * 255)));
}

#define MW 62                                   /* minimap window, px; one px is MAP_M metres */
static void minimap(const car_t *c)
{
    const int X = 18, Y = 158; float px = (c->x - streets.x0) / MAP_M, pz = (c->z - streets.z0) / MAP_M;
    int s0 = (int)px - MW / 2, t0 = (int)pz - MW / 2;
    hud_flat(); hud_box(X - 1, Y - 1, X + MW + 1, Y + MW + 1, RGBA32(8, 10, 24, 150));
    int a = s0 < 0 ? 0 : s0, b = t0 < 0 ? 0 : t0, e = s0 + MW > hud_map->width ? hud_map->width : s0 + MW, f = t0 + MW > hud_map->height ? hud_map->height : t0 + MW;
    if (e > a && f > b) {
        rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER1((TEX0, 0, PRIM, 0), (TEX0, 0, PRIM, 0))); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_set_prim_color(RGBA32(110, 170, 235, 225));
        rdpq_sprite_blit(hud_map, X + a - s0, Y + b - t0, &(rdpq_blitparms_t){ .s0 = a, .t0 = b, .width = e - a, .height = f - b });
    }
    hud_flat(); float xz[MAX_TRAFFIC][2]; int n; traffic_positions(xz, &n);
    for (int k = 0; k < n; k++) {
        float x = X + (xz[k][0] - streets.x0) / MAP_M - s0, y = Y + (xz[k][1] - streets.z0) / MAP_M - t0;
        if (x > X + 1 && y > Y + 1 && x < X + MW - 1 && y < Y + MW - 1) hud_box(x - 1, y - 1, x + 1, y + 1, RGBA32(255, 190, 60, 255));
    }
    ui_minimap(X, Y, MW, s0, t0);
    hud_flat(); float s = sinf(c->h), k = cosf(c->h), x = X + px - s0, y = Y + pz - t0;
    rdpq_set_prim_color(RGBA32(255, 70, 90, 255));
    rdpq_triangle(&TRIFMT_FILL, (float[]){ x + s * 5, y + k * 5 }, (float[]){ x - s * 3 + k * 3, y - k * 3 - s * 3 }, (float[]){ x - s * 3 - k * 3, y - k * 3 + s * 3 });
}

void hud_photo(float t, bool hydro, bool dpad)
{
    if (t > 6) return;
    char l[48]; snprintf(l, sizeof l, "%s: DOORS, HOOD AND TRUNK", pads_on() ? pads_key(OPX_BTN_L1) : "L");
    rdpq_sync_pipe(); rdpq_set_scissor(0, 0, 320, 240); hud_flat(); hud_box(30, 164, 290, 222, RGBA32(6, 8, 20, 190)); hud_box(30, 164, 290, 166, RGBA32(90, 200, 255, 255));
    hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 178, pads_text("STICK: LOOK    C BUTTONS: MOVE", false));
    hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 190, pads_text("R / Z: UP AND DOWN    A: ZOOM", false));
    hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 202, dpad ? l : hydro ? "D-PAD: DOORS, HOOD, TRUNK, HYDRAULICS" : "D-PAD: DOORS, HOOD, TRUNK");
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 214, "B: BACK. THIS TEXT GOES AWAY");
}

void hud_draw(const car_t *c, const carspec_t *s, const hudinfo_t *i)
{
    char b[64];
    rdpq_sync_pipe();
    rdpq_set_scissor(0, 0, 320, 240);
    hud_map = world_map; PC_ONLY(pc_sides(!i->paused && (game.mode == G_FREE || game.mode == G_RACE));)
    if (ui_draw(c, i->paused, i->note_t > 0 ? i->note : NULL)) return;
    PC_ONLY(pc_sides(true);) minimap(c); PC_ONLY(pc_beside(264);)

    const float cx = 264, cy = 184;
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER_TEX); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_sprite_blit(tach, cx - 36, cy - 36, NULL);
    hud_flat();
    float a = (135 + 30 * c->rpm / 1000) * 0.0174533f, ux = cosf(a), uy = sinf(a);
    rdpq_set_prim_color(RGBA32(255, 90, 60, 255));
    rdpq_triangle(&TRIFMT_FILL, (float[]){ cx + ux * 30, cy + uy * 30 }, (float[]){ cx - uy * 2, cy + ux * 2 }, (float[]){ cx + uy * 2, cy - ux * 2 });
    if (game.psi > 0 && bench_scene() < 0) {        /* the turbo's own dial, beside it */
        const float bx = cx - 52, by = cy + 27, psi = game.boost * game.psi; a = (150 + 9.6f * fminf(25, psi)) * 0.0174533f; ux = cosf(a); uy = sinf(a);
        rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER_TEX); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY); rdpq_sprite_blit(dial, bx - 16, by - 16, NULL);
        hud_flat(); rdpq_set_prim_color(RGBA32(255, 235, 200, 255)); rdpq_triangle(&TRIFMT_FILL, (float[]){ bx + ux * 12, by + uy * 12 }, (float[]){ bx - uy * 1.6f, by + ux * 1.6f }, (float[]){ bx + uy * 1.6f, by - ux * 1.6f });
        sprintf(b, "%d", (int)(psi + .5f)); hud_text(F_SMALL, psi > 20 ? S_RED : S_GOLD, ALIGN_CENTER, bx, by + 13, b); hud_flat();
    }
    /* nitrous bar */
    hud_box(cx - 31, cy + 37, cx + 31, cy + 43, RGBA32(8, 10, 24, 170)); hud_box(cx - 30, cy + 38, cx - 30 + 60 * c->nitro, cy + 42, c->nitro_on ? RGBA32(200, 235, 255, 255) : RGBA32(60, 140, 255, 255));
    sprintf(b, "%d", (int)(c->speed * (me.set.mph ? 2.23694f : 3.6f) + 0.5f)); hud_text(F_BIG, S_WHITE, ALIGN_CENTER, cx, cy + 24, b);
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, cx, cy + 34, me.set.mph ? "MPH" : "KM/H");
    sprintf(b, "%s", c->gear == 0 ? "R" : (char[]){ '0' + c->gear, 0 }); hud_text(F_HEAD, c->rpm > s->redline * .92f ? S_RED : S_BLUE, ALIGN_CENTER, cx, cy + 5, b);

    const int drift_y = game.mode == G_RACE ? 94 : game.done.t > 0 ? 130 : 76;          /* at the side, not over the car */
    static float gone; if (c->lost) gone = 1.1f; else if (gone > 0) gone -= THIRTIETHS / 30;
    if (c->wreck > 0) hud_text(F_BIG, S_RED, ALIGN_CENTER, 160, 214, "WRECKED");
    else if (gone > 0) hud_text(F_SMALL, S_RED, ALIGN_RIGHT, 302, drift_y, "DRIFT LOST");
    else if (c->drift_score > 20 && c->drift_end < 2.2f) {
        hud_text(F_SMALL, S_GOLD, ALIGN_RIGHT, 302, drift_y, c->drift_end > 0 ? "NICE DRIFT" : "DRIFT");
        sprintf(b, "%d", (int)c->drift_score); hud_text(F_HEAD, S_WHITE, ALIGN_RIGHT, 302, drift_y + 13, b);
    }
    if (i->perf) {
        sprintf(b, "%.1f FPS  CPU %.1f  GRAPHICS %.1f MS", i->fps, i->cpu_ms, i->gpu_ms); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 18, 132, b);
        sprintf(b, "CHUNKS %d+%d  MESHES %d  SPRITES %d  DETAIL %d%%", rstats.chunks, rstats.reflected, rstats.meshes, rstats.sprites, (int)(rstats.detail * 100)); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 18, 142, b);
    }
    PC_ONLY(pc_sides(false);) if (i->paused) pause_draw(game.mode == G_RACE);
    if (bench_scene() >= 0) {
        sprintf(b, "BENCHMARK %d/%d", bench_scene() + 1, BENCH_ROWS); hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 34, b);
        hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 46, bench_row[bench_scene()].name);
    }
    if (bench_done()) {
        hud_flat(); hud_box(20, 40, 300, 194, RGBA32(6, 8, 20, 225)); hud_box(20, 40, 300, 42, RGBA32(255, 206, 70, 255));
        hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 60, "BENCHMARK");
        static const char *const H[] = { "FPS", "CPU", "MAX", "GPU", "MAX" }; static const int X[] = { 182, 210, 236, 264, 292 };
        for (int k = 0; k < 5; k++) hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, X[k], 76, H[k]);
        for (int r = 0; r < BENCH_ROWS; r++) {
            const bench_row_t *w = &bench_row[r]; const float v[5] = { w->fps, w->cpu, w->cpu_max, w->gpu, w->gpu_max }; int y = 87 + r * 10;
            hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 28, y, w->name);
            for (int k = 0; k < 5; k++) { sprintf(b, "%.1f", v[k]); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, X[k], y, b); }
        }
        hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 189, "TIMES IN MS.  START: BACK TO THE GAME");
    }
}
