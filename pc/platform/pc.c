/* The mouse, the clock and the switches of the version for computers: what src/pc.h promises the game. */
#include <libdragon.h>
#include <emscripten.h>
#include <math.h>
#include <string.h>
#include "car.h"
#include "cine.h"
#include "front.h"
#include "game.h"
#include "hud.h"
#include "utils.h"
#include "rdpq_font_internal.h"

EM_JS(void, js_mouse, (float *to), { Module.host.mouse(HEAPF32, to >> 2); });          /* x, y in the game's 320 x 240, moved, clicks, right clicks, steps of the wheel, on the picture */
EM_JS(void, js_cursor, (int over, int menu), { Module.host.cursor(!!over, !!menu); });
EM_JS(void, js_page, (int which), { Module.host.page(which); });
EM_JS(void, js_quit, (void), { Module.host.quit(); });
EM_JS(int, js_connected, (void), { return Module.host.connected() ? 1 : 0; });

/* ---------------------------------------------------------------- time */
float THIRTIETHS = 1; static int detail = 100, pictures = 60;        /* pictures a second, 0: as many as the screen shows */
EMSCRIPTEN_KEEPALIVE void pc_set(int fps, int much) { pictures = fps; detail = much; }
int pc_detail(void) { return detail; }
float web_limit(void) { return pictures ? pictures : 1000; }
/* pictures come evenly, even if this loop does not: near what one should last, that is what it lasts */
float pc_time(float dt)
{
    static float usual = 1 / 60.0f; const float is = pictures ? 1.0f / pictures : usual;
    if (dt > 1 / 400.0f && dt < .05f) usual += (dt - usual) * .02f;
    if (fabsf(dt - is) < is * .3f) dt = is;
    THIRTIETHS = CLAMP(dt * 30, .1f, 1); return dt;
}
float pc_step(float dt) { const int n = dt * 120 + .5f; return fmaxf(dt / (n < 1 ? 1 : n), 1e-5f); }

/* ---------------------------------------------------------------- the mouse */
enum { K_UP = 1, K_DOWN = 2, K_LEFT = 4, K_RIGHT = 8, K_OK = 16, K_BACK = 32, K_BRAKE = 64, K_NITRO = 128, K_MAP = 256, K_VIEW = 512, K_BEHIND = 1024, K_ACT = 2048, K_STEREO = 4096, K_Z = 16384, K_R = 32768, K_PAUSE = 65536, K_TRIAL = 131072, K_HORN = 262144 };      /* as in web/platform/sys.c */
enum { Z_LINE, Z_VALUE, Z_PRESS, Z_SPOT };
typedef struct { float x0, y0, x1, y1; uint8_t kind, way; bool click; int k, now, keys, *to; } zone_t;
#define ZONES 160
static zone_t zone[2][ZONES]; static int zones[2], page;        /* those of the picture before, and of the one being drawn */
static float mx = -1, my = -1; static bool inside, menu;
static struct { bool on, click; int k, way, after, tries, was; } goal;       /* on its way to line k; after: the keys to press there */

static void add(zone_t z) { if (zones[page] < ZONES) zone[page][zones[page]++] = z; }
static bool holds(const zone_t *z) { return inside && mx >= z->x0 && mx < z->x1 && my >= z->y0 && my < z->y1; }
void pc_hot(float x0, float y0, float x1, float y1, int way, int k, int now, bool click) { add((zone_t){ x0, y0, x1, y1, Z_LINE, way, click, k, now }); }
void pc_hot_value(float x0, float y0, float x1, float y1, int k, int now) { add((zone_t){ x0, y0, x1, y1, Z_VALUE, HOT_DOWN, true, k, now }); }
void pc_hot_press(float x0, float y0, float x1, float y1, int which)
{
    static const int KEY[] = { 0, K_OK, K_BACK, K_PAUSE, K_LEFT, K_RIGHT, K_UP, K_DOWN, K_R, K_Z, K_VIEW, K_MAP, K_ACT };
    add((zone_t){ x0, y0, x1, y1, Z_PRESS, .keys = KEY[which] });
}
void pc_hot_spot(float x, float y, float r, int *to, int value) { add((zone_t){ x - r, y - r, x + r, y + r, Z_SPOT, .k = value, .to = to }); }

static float width(const rdpq_font_t *f, const char *s, int n)
{
    float w = 0; for (int k = 0; k < n; k++) { if (s[k] == ' ') { w += f->space_width; continue; } const int16_t g = __rdpq_font_glyph(f, s[k]); if (g < 0) continue; float a; int8_t x, x2; bool kern; uint8_t at; __rdpq_font_glyph_metrics(f, g, &a, &x, &x2, &kern, &at); w += a; }
    return w;
}
/* "ENTER: CHOOSE    ESC: BACK": each of these with what follows it is a button */
void pc_hot_text(int font, int align, float x, float y, const char *s)
{
    static const struct { const char *name; int keys; } NAME[] = { { "ENTER:", K_OK }, { "ESC:", K_BACK }, { "SPACE:", K_BRAKE }, { "SHIFT:", K_NITRO }, { "R:", K_R }, { "Z:", K_Z }, { "M:", K_MAP }, { "V:", K_VIEW }, { "E:", K_ACT }, { "C:", K_BEHIND }, { "F:", K_TRIAL }, { "P:", K_PAUSE }, { "PRESS ENTER", K_OK } };
    if (!strchr(s, ':') && strncmp(s, "PRESS ", 6)) return;
    const int len = strlen(s); struct { int at, keys; } hit[6]; int n = 0;
    for (int k = 0; k < len && n < 6; k++) if (!k || s[k - 1] == ' ') for (unsigned q = 0; q < sizeof NAME / sizeof *NAME; q++) if (!strncmp(s + k, NAME[q].name, strlen(NAME[q].name))) { hit[n].at = k; hit[n++].keys = NAME[q].keys; break; }
    if (!n) return;
    const rdpq_font_t *f = rdpq_text_get_font(font); const float all = width(f, s, len), x0 = align == ALIGN_CENTER ? x - all / 2 : align == ALIGN_RIGHT ? x - all : x, up = font == F_SMALL ? 7 : 11;
    for (int k = 0; k < n; k++) {
        int end = k + 1 < n ? hit[k + 1].at : len; while (end > hit[k].at && s[end - 1] == ' ') end--;
        zone_t z = { x0 + width(f, s, hit[k].at) - 3, y - up - 1, x0 + width(f, s, end) + 3, y + 3, Z_PRESS, .keys = hit[k].keys }; if (holds(&z) && menu) { hud_flat(); hud_box(z.x0, z.y0, z.x1, z.y1, RGBA32(255, 206, 70, 80)); }
        z.y0 -= 2; z.y1 += 3; add(z);          /* easier to hit than it looks */
    }
}

/* ---------------------------------------------------------------- a wide picture */
void web_side(int side); static bool apart; static int side;
void pc_beside(float x) { const int to = !apart ? 0 : x < 112 ? -1 : x > 208 ? 1 : 0; if (to != side) web_side(side = to); }
void pc_sides(bool on) { apart = on; pc_beside(160); }

/* a new picture begins */
void pc_frame(void) { page ^= 1; zones[page] = 0; apart = false; side = 0; }

/* before the game reads its keys: what the mouse did becomes keys, each for one picture with one without between them */
void pc_input(int *kind, int *keys, int32_t *buttons, bool wheel)
{
    float m[7]; js_mouse(m); mx = m[0]; my = m[1]; inside = m[6] > 0; menu = !wheel;
    static bool gap; static int queue[4], queued; const zone_t *z = zone[page], *at = NULL; const int n = zones[page];
    for (int k = 0; k < n; k++) if (holds(&z[k]) && !(z[k].kind == Z_LINE && at && at->kind == Z_PRESS)) at = &z[k];
    js_cursor(at != NULL, menu || cine_on());
    #define PUSH(k) do { if (queued < 4) queue[queued++] = (k); } while (0)
    if (m[2] > 0 && at && menu) {        /* pointing chooses */
        if (at->kind == Z_LINE || at->kind == Z_VALUE) { if (!goal.on || !goal.click) goal = (typeof(goal)){ .on = true, .k = at->k, .way = at->way, .was = -999 }; }
        else if (at->kind == Z_SPOT) *at->to = at->k;
    }
    if (m[3] > 0) {
        if (!at) { int only = 0; for (int k = 0; k < n; k++) only |= z[k].kind == Z_PRESS && z[k].keys == K_OK ? 1 : z[k].kind == Z_PRESS ? 0 : 2; if (cine_on() || (menu && ((game.mode == G_FRONT && game.page == FRONT_TITLE) || only == 1))) PUSH(K_OK); }      /* a page that only wants to be read */
        else if (at->kind == Z_PRESS) PUSH(at->keys);
        else if (at->kind == Z_SPOT) { *at->to = at->k; PUSH(K_OK); }
        else goal = (typeof(goal)){ .on = true, .click = true, .k = at->k, .way = at->way, .was = -999, .after = at->kind == Z_VALUE ? mx < at->x0 + (at->x1 - at->x0) * .4f ? K_LEFT : K_RIGHT : at->click ? K_OK : 0 };
    }
    if (menu && m[4] > 0) { goal.on = false; PUSH(K_BACK); }
    if (menu && m[5]) { goal.on = false; PUSH(m[5] > 0 ? K_DOWN : K_UP); }
    if (gap) { gap = false; return; }
    int out = 0;
    if (queued) { out = queue[0]; for (int k = 1; k < queued; k++) queue[k - 1] = queue[k]; queued--; }
    else if (goal.on) {
        const zone_t *t = NULL; for (int k = 0; k < n; k++) if (z[k].kind <= Z_VALUE && z[k].way == goal.way && z[k].k == goal.k) t = &z[k];
        if (!t || !menu) goal.on = false;
        else if (t->now == goal.k) { out = goal.after; goal.on = false; }
        else if (t->now == goal.was && ++goal.tries > 3) goal.on = false;            /* something is in the way */
        else { if (t->now != goal.was) goal.tries = 0; goal.was = t->now; out = goal.way == HOT_ACROSS ? goal.k > t->now ? K_RIGHT : K_LEFT : goal.k > t->now ? K_DOWN : K_UP; }
    }
    if (out) { if (*kind != 3) *kind = 1; *keys |= out; gap = true; }
}

void pc_page(int which) { js_page(which); }
void pc_quit(void) { js_quit(); }
bool pc_connected(void) { return js_connected(); }
