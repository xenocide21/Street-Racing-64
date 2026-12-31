/*
 * The N64's graphics chips, as far as the game uses them, for a web page.
 *
 * The game talks to libdragon (rdpq, rspq) and Tiny3D exactly as on the console; this file answers in their place. The state of the
 * RDP is kept here, triangles are moved, lit and clipped the way Tiny3D's microcode does it, and everything becomes one list of
 * vertices and one of draws a picture, which page/gl.js hands to WebGL. The shaders there work out each pixel the way the RDP does.
 *
 * Sprites and fonts are the console's own files, read as they are (their numbers are big-endian).
 */
#include <libdragon.h>
#include <t3d/t3d.h>
#include <emscripten.h>
#include "utils.h"
#include <malloc.h>
#include "rdpq_font_internal.h"

#define W 320
#define H 240

EM_JS(void, js_texture, (int id, int w, int h, const uint8_t *rgba, int levels), { Module.gl.texture(id, w, h, rgba, levels); });
EM_JS(void, js_texture_free, (int id), { Module.gl.free(id); });
EM_JS(void, js_picture, (int target, const void *vert, int nvert, const void *draw, int ndraw), { Module.gl.picture(target, vert, nvert, draw, ndraw); });
EM_JS(void, js_show, (int target), { Module.gl.show(target); });

/* ---------------------------------------------------------------- what goes to the page */
typedef struct { float x, y, z, w, s, t; uint8_t c[4]; } vert_t;
enum { D_BLEND = 1, D_FOG = 2, D_ZTEST = 4, D_ZWRITE = 8, D_SQUARE = 16, D_BAYER = 32, D_BILINEAR = 64, D_MIP = 128, D_FLAT2D = 256, D_CLEARZ = 512, D_FILL = 1024, D_SWRAP = 1 << 12, D_SMIRROR = 1 << 13, D_TWRAP = 1 << 14, D_TMIRROR = 1 << 15 /* bits 16 to 23: the alpha to reach */ };
typedef struct { uint32_t first, count, comb_lo, comb_hi, flags; int32_t tex; uint32_t prim, env, fog; int32_t sc[4]; float size[2], off[2], clamp[4]; int32_t levels; } draw_t;       /* 22 words; page/gl.js reads them */
_Static_assert(sizeof(draw_t) == 88 && sizeof(vert_t) == 28, "page/gl.js expects these");
/* The version for computers may show more than the console's 320 x 240: finer (fine: things may stand between two pixels), and further to both sides
   (wide: how many times as wide; what lies flat over the scene stays in the middle, or moves to the sides with web_side). In the browser demo both stay as they are here */
static float wide = 1; static bool fine;
EMSCRIPTEN_KEEPALIVE void web_look(float w, int f) { wide = w; fine = f; }
float web_margin(void) { return (wide - 1) * W / 2; }
#define LEFT (W * (1 - wide) / 2)
#define RIGHT (W * (1 + wide) / 2)
static vert_t *vb; static int nv, cap_v; static draw_t *db; static int nd, cap_d;

/* ---------------------------------------------------------------- the RDP's state */
typedef struct { int id; uint16_t w, h; uint8_t levels, wrap; float s0, t0, clamp[4]; } tile_t;     /* wrap: D_SWRAP... >> 12 */
static struct {
    uint64_t som, comb; uint32_t blender; bool fog, fill;
    uint32_t prim, env, fogc; color_t fillc; uint8_t threshold; int32_t sc[4]; tile_t tile; bool to_depth; float shift;
} S;
static uint32_t pack(color_t c) { return c.r | c.g << 8 | c.b << 16 | (uint32_t)c.a << 24; }
static uint32_t swap32(uint32_t v) { return __builtin_bswap32(v); }      /* a packed colour, red highest, to one with red lowest */

static vert_t *room(int n) { if (nv + n > cap_v) { cap_v = (nv + n) * 2; vb = realloc(vb, cap_v * sizeof *vb); } vert_t *v = vb + nv; nv += n; return v; }

static void draw(int n, uint32_t extra, bool textured)
{
    draw_t d = { .first = nv - n, .count = n, .flags = extra, .prim = S.prim, .env = S.env, .fog = S.fogc, .tex = 0 };
    for (int k = 0; k < 4; k++) d.sc[k] = S.sc[k];
    if (S.fill) { d.flags |= D_FILL; d.prim = pack(S.fillc); d.env = d.fog = 0; }
    else {
        d.comb_lo = S.comb; d.comb_hi = S.comb >> 32;
        if (S.blender) d.flags |= D_BLEND;
        if (S.fog) d.flags |= D_FOG;
        if (S.som & SOM_Z_COMPARE) d.flags |= D_ZTEST;
        if (S.som & SOM_Z_WRITE) d.flags |= D_ZWRITE;
        const uint64_t di = S.som & SOM_RGBDITHER_MASK; if (di == SOM_RGBDITHER_SQUARE) d.flags |= D_SQUARE; else if (di == SOM_RGBDITHER_BAYER) d.flags |= D_BAYER;
        if ((S.som & SOM_SAMPLE_MASK) != SOM_SAMPLE_POINT) d.flags |= D_BILINEAR;
        if (S.som & SOM_ALPHACOMPARE_THRESHOLD) d.flags |= (uint32_t)S.threshold << 16;
        if (textured) {
            const tile_t *t = &S.tile; d.tex = t->id; d.size[0] = t->w; d.size[1] = t->h; d.off[0] = t->s0; d.off[1] = t->t0; memcpy(d.clamp, t->clamp, sizeof d.clamp); d.levels = t->levels;
            d.flags |= (uint32_t)t->wrap << 12; if (t->levels > 1 && (S.som & SOM_TEXTURE_LOD)) d.flags |= D_MIP;
        }
    }
    if (nd) { draw_t *p = &db[nd - 1]; if (p->first + p->count == d.first && !memcmp(&p->comb_lo, &d.comb_lo, sizeof d - 8)) { p->count += n; return; } }
    if (nd == cap_d) { cap_d = cap_d * 2 + 256; db = realloc(db, cap_d * sizeof *db); }
    db[nd++] = d;
}

/* ---------------------------------------------------------------- display lists: a command is carried out, or written down */
struct rspq_block_s { uint32_t *w; int n, cap; };
static rspq_block_t *rec;
enum { C_STANDARD, C_SOM, C_COMBINER, C_BLENDER, C_FOGMODE, C_PRIM, C_ENV, C_FOGCOLOR, C_THRESHOLD, C_FILLMODE, C_FILLCOLOR, C_SCISSOR, C_TOIMAGE, C_RECT, C_TRI, C_TILE, C_TILESIZE, C_TEXRECT, C_RUN,
       C_MATRIX, C_PUSH, C_POP, C_VERTS, C_STRIP, C_QUADS, C_AMBIENT, C_LIGHT, C_LIGHTS, C_FOGRANGE, C_FOGON, C_FLAGS, C_OFFSET, C_FX, C_SHIFT };
static void run(int op, const uint32_t *a);
static void cmd(int op, const void *arg, int bytes)
{
    const int n = (bytes + 3) / 4;
    if (!rec) { run(op, arg); return; }
    if (rec->n + n + 1 > rec->cap) { rec->cap = (rec->n + n + 1) * 2; rec->w = realloc(rec->w, rec->cap * 4); }
    rec->w[rec->n] = op | n << 8; if (bytes) memcpy(rec->w + rec->n + 1, arg, bytes); rec->n += n + 1;
}
#define CMD(op, ...) do { const uint32_t a_[] = { __VA_ARGS__ }; cmd(op, a_, sizeof a_); } while (0)
static inline uint32_t fu(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static inline float uf(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

void rspq_block_begin_reuse(rspq_block_t *b) { assertf(!rec, "a display list in a display list"); rec = b ? b : calloc(1, sizeof *rec); rec->n = 0; }
rspq_block_t *rspq_block_end(void) { rspq_block_t *b = rec; rec = NULL; if (b->n) { b->w = realloc(b->w, b->n * 4); b->cap = b->n; } return b; }
void rspq_wait(void) {}
void free_uncached(void *p) { free(p); }
void rspq_block_free(rspq_block_t *b) { if (b) { free(b->w); free(b); } }
void rspq_block_run(rspq_block_t *b) { CMD(C_RUN, (uint32_t)b); }
static void play(const rspq_block_t *b) { for (int k = 0; k < b->n; k += (b->w[k] >> 8) + 1) run(b->w[k] & 255, b->w + k + 1); }

/* the queues are there so that the console's processor need not wait: here a command is done when it is given, and their order is the same */
struct rspq_queue_s { int unused; };
rspq_queue_t *rspq_queue_create(void) { return calloc(1, sizeof(rspq_queue_t)); }
void rspq_queue_clear(rspq_queue_t *q) { }
void rspq_queue_switch(rspq_queue_t *q) { }
void rspq_queue_run(rspq_queue_t *q) { }
void rspq_flush(void) { }
void rspq_next_buffer(void) { }
volatile uint32_t *rspq_cur_pointer, *rspq_cur_sentinel;
uint32_t T3D_RSP_ID;

/* ---------------------------------------------------------------- rdpq: modes and colours */
void rdpq_init(void) { S.sc[2] = W; S.sc[3] = H; }
void rdpq_mode_begin(void) { }
void rdpq_mode_end(void) { }
void rdpq_sync_pipe(void) { }
void rdpq_sync_tile(void) { }
void rdpq_sync_load(void) { }
void rdpq_set_mode_standard(void) { cmd(C_STANDARD, NULL, 0); }
void __rdpq_set_mode_fill(void) { cmd(C_FILLMODE, NULL, 0); }
void __rdpq_fixup_mode(uint32_t id, uint32_t w0, uint32_t w1)
{
    if (id == RDPQ_CMD_SET_COMBINE_MODE_2PASS) CMD(C_COMBINER, w1, w0 | 1u << 31);
    else if (id == RDPQ_CMD_SET_BLENDING_MODE) CMD(C_BLENDER, w1);
    else if (id == RDPQ_CMD_SET_FOG_MODE) CMD(C_FOGMODE, w1 != 0);
}
void __rdpq_fixup_mode3(uint32_t id, uint32_t w0, uint32_t w1, uint32_t w2) { CMD(C_SOM, w0 & 4, w1, w2); }
extern inline void __rdpq_mode_change_som(uint64_t mask, uint64_t val);
void __rdpq_fixup_mode4(uint32_t id, uint32_t w0, uint32_t w1, uint32_t w2, uint32_t w3) { CMD(C_COMBINER, w1, w0); }
void __rdpq_write8(uint32_t id, uint32_t a, uint32_t b) { if (id == RDPQ_CMD_SET_PRIM_COLOR) CMD(C_PRIM, swap32(b)); }       /* and the addresses of pictures, which have their own way here */
void __rdpq_write8_syncchange(uint32_t id, uint32_t a, uint32_t b, uint32_t sync)
{
    switch (id) {
    case RDPQ_CMD_SET_PRIM_COLOR_COMPONENT: if (!(a >> 16)) CMD(C_PRIM, swap32(b)); break;
    case RDPQ_CMD_SET_FILL_COLOR: CMD(C_FILLCOLOR, b); break;
    case RDPQ_CMD_SET_ENV_COLOR: CMD(C_ENV, swap32(b)); break;
    case RDPQ_CMD_SET_FOG_COLOR: CMD(C_FOGCOLOR, swap32(b)); break;
    case RDPQ_CMD_SET_BLEND_COLOR: CMD(C_THRESHOLD, b & 255); break;
    case RDPQ_CMD_SET_TILE_SIZE: CMD(C_TILESIZE, a >> 12 & 0xfff, a & 0xfff); break;
    }
}
void __rdpq_fixup_write8_syncchange(uint32_t id, uint32_t a, uint32_t b, uint32_t sync) { __rdpq_write8_syncchange(id, a, b, sync); }
void __rdpq_set_fill_color(uint32_t c) { CMD(C_FILLCOLOR, c); }
void __rdpq_set_scissor(uint32_t w0, uint32_t w1) { CMD(C_SCISSOR, (w0 >> 12 & 0xfff) / 4, (w0 & 0xfff) / 4, ((w1 >> 12 & 0xfff) + 3) / 4, ((w1 & 0xfff) + 3) / 4); }

/* ---------------------------------------------------------------- pictures */
#define PICTURES 3
static uint16_t pixels[PICTURES][4]; static surface_t picture[PICTURES], depth; static int next_picture; static uint32_t looked_up;
EM_JS(void, js_clean, (int on), { Module.gl.clean(on); });
void display_init(resolution_t r, bitdepth_t b, uint32_t n, gamma_t g, filter_options_t f)
{
    for (int k = 0; k < PICTURES; k++) picture[k] = surface_make_linear(pixels[k], FMT_RGBA16, W, H);
    static uint16_t z[4]; depth = surface_make_linear(z, FMT_RGBA16, W, H); js_clean(f == FILTERS_DEDITHER || f == FILTERS_RESAMPLE_ANTIALIAS_DEDITHER);
}
uint32_t display_get_width(void) { return W; }
uint32_t display_get_height(void) { return H; }
surface_t *display_get_zbuf(void) { return &depth; }
void web_wait_for_turn(void);           /* sys.c */
surface_t *display_get(void) { web_wait_for_turn(); surface_t *s = &picture[next_picture]; next_picture = (next_picture + 1) % PICTURES; return s; }
static int picture_of(const void *buffer) { for (int k = 0; k < PICTURES; k++) if (buffer == pixels[k]) return k; return -1; }
void display_show(surface_t *s) { js_show(picture_of(s->buffer)); }
static int target;
static bool solid_yet;          /* something with depth was drawn in this picture */
void rdpq_attach(const surface_t *s, const surface_t *z) { target = picture_of(s->buffer); nv = nd = 0; solid_yet = false; S.sc[0] = S.sc[1] = 0; S.sc[2] = W; S.sc[3] = H; S.to_depth = false; S.shift = 0; }
void rdpq_detach_cb(void (*cb)(void *), void *arg) { js_picture(target, vb, nv, db, nd); if (cb) cb(arg); }
void rdpq_set_color_image(const surface_t *s) { CMD(C_TOIMAGE, s->buffer == depth.buffer); }

/* ---------------------------------------------------------------- flat things */
/* The RDP draws a pixel of a rectangle if its top left corner is inside; WebGL goes by its middle */
void web_side(int side) { const float to = side * (wide - 1) * W / 2; CMD(C_SHIFT, fu(to)); }      /* what is drawn flat from here on belongs to the left or right edge of a wide picture */
static void corner(vert_t *v, float x, float y, float s, float t, const uint8_t *c) { *v = (vert_t){ (x + S.shift - W / 2) / (W / 2 * wide), 1 - y / (H / 2), 0, 1, s, t }; if (c) memcpy(v->c, c, 4); }
static void rect(float x0, float y0, float x1, float y1, float s0, float t0, float s1, float t1, bool textured)
{
    if (x1 <= x0 || y1 <= y0) return; vert_t *v = room(6);
    corner(v, x0, y0, s0, t0, NULL); corner(v + 1, x1, y0, s1, t0, NULL); corner(v + 2, x0, y1, s0, t1, NULL); v[3] = v[2]; v[4] = v[1]; corner(v + 5, x1, y1, s1, t1, NULL);
    draw(6, D_FLAT2D, textured);
}
static void fill_rect(const float *q)
{
    if (fine || wide > 1) { const bool all = q[0] <= 0 && q[2] >= W; rect(all ? LEFT : q[0], q[1], all ? RIGHT : q[2], q[3], 0, 0, 0, 0, false); return; }
    rect(ceilf(q[0]), ceilf(q[1]), ceilf(q[2]), ceilf(q[3]), 0, 0, 0, 0, false);
}
void __rdpq_fill_rectangle(uint32_t w0, uint32_t w1) { const float q[4] = { (w1 >> 12 & 0xfff) / 4.0f, (w1 & 0xfff) / 4.0f, (w0 >> 12 & 0xfff) / 4.0f, (w0 & 0xfff) / 4.0f }; cmd(C_RECT, q, sizeof q); }
void __rdpq_fill_rectangle_offline(int32_t x0, int32_t y0, int32_t x1, int32_t y1) { const float q[4] = { MAX(x0, 0) / 4.0f, MAX(y0, 0) / 4.0f, MAX(x1, 0) / 4.0f, MAX(y1, 0) / 4.0f }; cmd(C_RECT, q, sizeof q); }

/* a piece of the texture, s0 to s1 and t0 to t1, over a rectangle of the screen */
static void tex_rect(const float *q)
{
    float x0 = q[0], y0 = q[1], x1 = q[2], y1 = q[3]; const float s0 = q[4], t0 = q[5], ds = (q[6] - s0) / (x1 - x0), dt = (q[7] - t0) / (y1 - y0);
    if (x0 > x1 || y0 > y1) return;
    if (S.tile.id < 0 && wide > 1 && x0 <= 0 && x1 >= W) { S.tile.clamp[0] = LEFT; S.tile.clamp[2] = RIGHT - 1; rect(LEFT, y0, RIGHT, y1, s0 + (LEFT - x0) * ds, t0, s0 + (RIGHT - x0) * ds, q[7], true); return; }        /* the last picture, seen again */
    if (fine) { rect(x0, y0, x1, y1, s0, t0, q[6], q[7], true); return; }
    const float X0 = ceilf(x0), Y0 = ceilf(y0), X1 = ceilf(x1), Y1 = ceilf(y1);
    #define AT_S(x) (s0 + ((x) - .5f - x0) * ds)
    #define AT_T(y) (t0 + ((y) - .5f - y0) * dt)
    rect(X0, Y0, X1, Y1, AT_S(X0), AT_T(Y0), AT_S(X1), AT_T(Y1), true);
}

const rdpq_trifmt_t TRIFMT_FILL = { .pos_offset = 0, .shade_offset = -1, .tex_offset = -1, .z_offset = -1 }, TRIFMT_SHADE = { .pos_offset = 0, .shade_offset = 2, .tex_offset = -1, .z_offset = -1 };
void rdpq_triangle(const rdpq_trifmt_t *f, const float *a, const float *b, const float *c)
{
    const float *p[3] = { a, b, c }; float q[18]; for (int k = 0; k < 3; k++) { q[k * 6] = p[k][0]; q[k * 6 + 1] = p[k][1]; for (int i = 0; i < 4; i++) q[k * 6 + 2 + i] = f->shade_offset >= 0 ? p[k][f->shade_offset + i] : 1; }
    cmd(C_TRI, q, sizeof q);
}
static void tri_2d(const float *q)
{
    const bool shaded = q[2] < 1;           /* the sky: from edge to edge */
    vert_t *v = room(3);
    for (int k = 0; k < 3; k++, q += 6) { uint8_t c[4]; for (int i = 0; i < 4; i++) c[i] = CLAMP(q[2 + i], 0, 1) * 255; const float h = fine ? 0 : .5f, x = shaded && q[0] <= 0 ? LEFT : shaded && q[0] >= W ? RIGHT : q[0] + h; corner(&v[k], x, q[1] + h, 0, 0, c); }
    draw(3, D_FLAT2D, false);
}

/* ---------------------------------------------------------------- sprites */
typedef struct { sprite_t s; int id; uint8_t levels; uint16_t w, h; } image_t;
static int ids;
static uint16_t b16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static uint32_t b32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint8_t up5(int v) { return v << 3 | v >> 2; }
static void rgba16(uint8_t *o, uint16_t c) { o[0] = up5(c >> 11 & 31); o[1] = up5(c >> 6 & 31); o[2] = up5(c >> 1 & 31); o[3] = c & 1 ? 255 : 0; }
static void ia16(uint8_t *o, uint16_t c) { o[0] = o[1] = o[2] = c >> 8; o[3] = c; }

static void decode(uint8_t *o, const uint8_t *p, int fmt, int w, int h, const uint8_t *pal, bool pal_ia)
{
    const int stride = TEX_FORMAT_PIX2BYTES(fmt, w);
    for (int y = 0; y < h; y++, p += stride) for (int x = 0; x < w; x++, o += 4) {
        const int four = p[x >> 1] >> (x & 1 ? 0 : 4) & 15; int v;
        switch (fmt) {
        case FMT_CI4: case FMT_CI8: { const uint16_t c = b16(pal + 2 * (fmt == FMT_CI4 ? four : p[x])); if (pal_ia) ia16(o, c); else rgba16(o, c); break; }
        case FMT_RGBA16: rgba16(o, b16(p + x * 2)); break;
        case FMT_RGBA32: memcpy(o, p + x * 4, 4); break;
        case FMT_IA16: ia16(o, b16(p + x * 2)); break;
        case FMT_IA8: v = p[x] >> 4; o[0] = o[1] = o[2] = v * 17; o[3] = (p[x] & 15) * 17; break;
        case FMT_IA4: v = four >> 1; o[0] = o[1] = o[2] = v << 5 | v << 2 | v >> 1; o[3] = four & 1 ? 255 : 0; break;
        case FMT_I8: o[0] = o[1] = o[2] = o[3] = p[x]; break;
        case FMT_I4: o[0] = o[1] = o[2] = o[3] = four * 17; break;
        default: assertf(0, "a picture of format %d", fmt);
        }
    }
}

/* the parts of a sprite file: levels of the picture, one after the other, each half as large */
typedef struct { const uint8_t *file, *pal; int fmt, levels; struct { const uint8_t *p; int w, h; } level[8]; } parts_t;
static parts_t take_apart(const void *file)
{
    const uint8_t *f = file; const int w = b16(f), h = b16(f + 2), flags = f[5], fmt = flags & SPRITE_FLAGS_TEXFORMAT;
    parts_t p = { .file = f, .fmt = fmt, .levels = 1, .level = { { f + 8, w, h } } };
    if (flags & SPRITE_FLAGS_EXT) {
        const uint8_t *x = f + 8 + ROUND_UP(TEX_FORMAT_PIX2BYTES(fmt, w) * h, 8); assertf(b16(x + 2) == 6, "a sprite of version %d", b16(x + 2)); const uint32_t pal = b32(x + 4); if (pal) p.pal = f + pal;
        for (int k = 0; k < 6; k++) { const uint8_t *l = x + 8 + k * 8; if (!b16(l)) break; p.level[p.levels].p = f + (b32(l + 4) & 0xffffff); p.level[p.levels].w = b16(l); p.level[p.levels].h = b16(l + 2); p.levels++; }
    }
    return p;
}
static int texture_from(const parts_t *p, const uint8_t *pal, bool pal_ia)
{
    int n = 0; for (int k = 0; k < p->levels; k++) n += p->level[k].w * p->level[k].h * 4;
    uint8_t *px = malloc(n), *o = px; for (int k = 0; k < p->levels; k++) { decode(o, p->level[k].p, p->fmt, p->level[k].w, p->level[k].h, pal, pal_ia); o += p->level[k].w * p->level[k].h * 4; }
    const int id = ++ids; js_texture(id, p->level[0].w, p->level[0].h, px, p->levels); free(px); return id;
}
sprite_t *sprite_load_buf(void *buf, int n)
{
    static struct { void *buf; image_t *i; } kept[32]; int k = 0;            /* a world's map is loaded into the same place again and again */
    while (k < 31 && kept[k].buf && kept[k].buf != buf) k++;
    if (kept[k].i) js_texture_free(kept[k].i->id); else kept[k].i = calloc(1, sizeof(image_t));
    const parts_t p = take_apart(buf); image_t *i = kept[k].i; kept[k].buf = buf;
    *i = (image_t){ .s = { .width = p.level[0].w, .height = p.level[0].h }, .id = texture_from(&p, p.pal, false), .levels = p.levels, .w = p.level[0].w, .h = p.level[0].h }; return &i->s;
}
#ifdef SR_PC
EM_JS(void, js_better, (int id, const char *name), { Module.better(id, UTF8ToString(name)); });
#endif
sprite_t *sprite_load(const char *fn)
{
    void *f = asset_load(fn, NULL); const parts_t p = take_apart(f); image_t *i = calloc(1, sizeof *i);
    *i = (image_t){ .s = { .width = p.level[0].w, .height = p.level[0].h }, .id = texture_from(&p, p.pal, false), .levels = p.levels, .w = p.level[0].w, .h = p.level[0].h }; free(f);
#ifdef SR_PC
    js_better(i->id, fn);
#endif
    return &i->s;
}
void sprite_free(sprite_t *s) { js_texture_free(((image_t *)s)->id); free(s); }

int rdpq_sprite_upload(rdpq_tile_t tile, sprite_t *s, const rdpq_texparms_t *p)
{
    const image_t *i = (image_t *)s; tile_t t = { .id = i->id, .w = i->w, .h = i->h, .levels = i->levels, .clamp = { 0, 0, i->w - 1, i->h - 1 } };
    if (p) {
        t.wrap = (p->s.repeats > 1) | (p->s.mirror ? 2 : 0) | (p->t.repeats > 1 ? 4 : 0) | (p->t.mirror ? 8 : 0); t.s0 = p->s.translate; t.t0 = p->t.translate;
    }
    cmd(C_TILE, &t, sizeof t); return 0;
}

static void blit(const tile_t *whole, float x0, float y0, const rdpq_blitparms_t *q)
{
    static const rdpq_blitparms_t none = { 0 }; if (!q) q = &none;
    const int w = q->width ? q->width : whole->w, h = q->height ? q->height : whole->h; const float kx = q->scale_x ? q->scale_x : 1, ky = q->scale_y ? q->scale_y : 1;
    tile_t t = *whole; t.wrap = 0; t.s0 = t.t0 = 0; t.levels = 1; t.clamp[0] = q->s0; t.clamp[1] = q->t0; t.clamp[2] = q->s0 + w - 1; t.clamp[3] = q->t0 + h - 1; cmd(C_TILE, &t, sizeof t);
    x0 -= q->cx * kx; y0 -= q->cy * ky; float r[8] = { x0, y0, x0 + w * kx, y0 + h * ky, q->s0, q->t0, q->s0 + w, q->t0 + h };
    if (q->flip_x) { r[4] = q->s0 + w - 1; r[6] = q->s0 - 1; }
    if (q->flip_y) { r[5] = q->t0 + h - 1; r[7] = q->t0 - 1; }
    cmd(C_TEXRECT, r, sizeof r);
}
void rdpq_sprite_blit(sprite_t *s, float x0, float y0, const rdpq_blitparms_t *q) { const image_t *i = (image_t *)s; const tile_t t = { .id = i->id, .w = i->w, .h = i->h }; blit(&t, x0, y0, q); }
#define LOOKED_UP (-1)          /* this tile's texture: the picture that rdpq_set_lookup_address() named last */
void rdpq_tex_blit(const surface_t *s, float x0, float y0, const rdpq_blitparms_t *q) { const tile_t t = { .id = LOOKED_UP, .w = s->width, .h = s->height }; blit(&t, x0, y0, q); }
void web_lookup(const void *buffer) { looked_up = picture_of(buffer); }

uint32_t __utf8_decode(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s; const int c = *p++; int n = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3; uint32_t v = n == 0 ? c : c & (0x3f >> n);
    while (n-- && *p) v = v << 6 | (*p++ & 63);
    *s = (const char *)p; return v;
}

/* ---------------------------------------------------------------- fonts: libdragon lays out the text (rdpq_paragraph.c), the letters are drawn here */
typedef struct { rdpq_font_t f; int *layer; struct { int w, h; } *size; int sharp, cw, ch, up, left; } face_t;      /* layer: a texture for each palette of each atlas */
extern inline void __rdpq_font_glyph_metrics(const rdpq_font_t *fnt, int16_t index, float *xadvance, int8_t *xoff, int8_t *xoff2, bool *has_kerning, uint8_t *atlas_id);
#ifdef SR_PC
/* The letters once more, from the font files, as fine as the screen is: a grid of cells, one for each letter, with a pixel to spare on every side */
EM_JS(void, js_font, (int id, const char *name, int size, int w, int h, const int *cells, int n), { Module.font(id, UTF8ToString(name), size, w, h, Array.from(HEAP32.subarray(cells >> 2, (cells >> 2) + n * 3))); });
#define ACROSS 16
static void sharpen(face_t *o, const char *name)
{
    rdpq_font_t *f = &o->f; int left = 0, up = 0, right = 0, down = 0;
    for (unsigned k = 0; k < f->num_glyphs; k++) { const glyph_t *g = &f->glyphs[k]; left = MIN(left, g->xoff); up = MIN(up, g->yoff); right = MAX(right, g->xoff2); down = MAX(down, g->yoff2); }
    o->left = left - 1; o->up = up - 1; o->cw = right - left + 2; o->ch = down - up + 2; o->sharp = ++ids; int *cell = calloc(f->num_glyphs * 3, 4), n = 0;
    for (unsigned r = 0; r < f->num_ranges; r++) for (unsigned c = f->ranges[r].first_codepoint; c < f->ranges[r].first_codepoint + f->ranges[r].num_codepoints; c++) { const int g = __rdpq_font_glyph(f, c); if (g < 0 || g >= f->num_glyphs || n >= f->num_glyphs) continue; cell[n * 3] = c; cell[n * 3 + 1] = g % ACROSS * o->cw - o->left; cell[n++ * 3 + 2] = g / ACROSS * o->ch - o->up; }
    js_font(o->sharp, name, f->point_size, ACROSS * o->cw, (f->num_glyphs + ACROSS - 1) / ACROSS * o->ch, cell, n); free(cell);
}
#else
#define ACROSS 1
#endif
static color_t bcolor(const uint8_t *p) { return RGBA32(p[0], p[1], p[2], p[3]); }
rdpq_font_t *rdpq_font_load(const char *fn)
{
    const uint8_t *b = asset_load(fn, NULL); assertf(!memcmp(b, FONT_MAGIC, 3) && b[3] == 11, "%s: mkfont is of another version than web/", fn);
    face_t *o = calloc(1, sizeof *o); rdpq_font_t *f = &o->f; memcpy(f->magic, FONT_MAGIC_OWNED, 3); f->version = b[3];
    #define U32(m) f->m = b32(b + offsetof(rdpq_font_t, m))
    #define U16(m) f->m = b16(b + offsetof(rdpq_font_t, m))
    U32(flags); U32(point_size); U32(ascent); U32(descent); U32(line_gap); U32(space_width); U16(ellipsis_width); U16(ellipsis_glyph); U16(ellipsis_reps); U16(ellipsis_advance);
    U32(num_ranges); U32(num_glyphs); U32(num_atlases); U32(num_kerning);
    #define PART(m) (b + b32(b + offsetof(rdpq_font_t, m)))
    #define HAS(m) (b32(b + offsetof(rdpq_font_t, m)) != 0)
    f->builtin_style.color = bcolor(b + offsetof(rdpq_font_t, builtin_style)); f->builtin_style.outline_color = bcolor(b + offsetof(rdpq_font_t, builtin_style) + 4); f->num_styles = 1; f->styles = &f->builtin_style;
    const uint8_t *p = PART(ranges); f->ranges = malloc(f->num_ranges * sizeof(range_t)); for (unsigned k = 0; k < f->num_ranges; k++, p += 12) f->ranges[k] = (range_t){ b32(p), b32(p + 4), (int32_t)b32(p + 8) };
    if (HAS(sparse_range)) {
        p = PART(sparse_range); sparse_range_t *s = f->sparse_range = malloc(sizeof *s); s->seed = b32(p); s->r = b32(p + 4); s->m = b32(p + 8); const uint8_t *g = b + b32(p + 12), *v = b + b32(p + 16);
        s->g = malloc(s->r * 2); s->values = malloc(s->m * 2); for (unsigned k = 0; k < s->r; k++) s->g[k] = b16(g + k * 2); for (unsigned k = 0; k < s->m; k++) s->values[k] = b16(v + k * 2);
    }
    f->glyphs = malloc(f->num_glyphs * sizeof(glyph_t)); memcpy(f->glyphs, PART(glyphs), f->num_glyphs * sizeof(glyph_t));
    for (unsigned k = 0; k < f->num_glyphs; k++) { const uint8_t v = ((uint8_t *)&f->glyphs[k])[7]; f->glyphs[k].natlas = v >> 2; f->glyphs[k].ntile = v & 3; }
    if (HAS(glyphs_kranges)) { p = PART(glyphs_kranges); f->glyphs_kranges = malloc(f->num_glyphs * 4); for (unsigned k = 0; k < f->num_glyphs; k++, p += 4) f->glyphs_kranges[k] = (glyph_krange_t){ b16(p), b16(p + 2) }; }
    if (f->num_kerning) { p = PART(kerning); f->kerning = malloc(f->num_kerning * sizeof(kerning_t)); for (unsigned k = 0; k < f->num_kerning; k++, p += 3) { f->kerning[k].glyph2 = b16(p); f->kerning[k].kerning = (int8_t)p[2]; } }
    const int type = f->flags & FONT_FLAG_TYPE_MASK; assertf(type == FONT_TYPE_MONO_OUTLINE || type == FONT_TYPE_ALIASED_OUTLINE, "a font of kind %d", type);
    o->layer = calloc(f->num_atlases * 2, sizeof(int)); o->size = calloc(f->num_atlases, sizeof *o->size); p = PART(atlases);
    for (unsigned k = 0; k < f->num_atlases; k++, p += 12) {
        const parts_t a = take_apart(b + b32(p)); o->size[k].w = a.level[0].w; o->size[k].h = a.level[0].h;
        if (type == FONT_TYPE_MONO_OUTLINE) for (int l = 0; l < 2; l++) o->layer[k * 2 + l] = texture_from(&a, a.pal + l * 32, true); else o->layer[k * 2] = texture_from(&a, NULL, false);
    }
#ifdef SR_PC
    sharpen(o, fn);
#endif
    free((void *)b); return f;
}
void rdpq_font_style(rdpq_font_t *f, uint8_t id, const rdpq_fontstyle_t *s)
{
    if (id >= f->num_styles) { style_t *n = calloc(256, sizeof(style_t)); memcpy(n, f->styles, f->num_styles * sizeof(style_t)); f->styles = n; f->num_styles = 256; }
    f->styles[id].color = s->color; f->styles[id].outline_color = s->outline_color;
}
static uint32_t rotl(uint32_t x, int k) { return x << k | x >> (-k & 31); }
static uint32_t phf_round32(uint32_t k, uint32_t h) { k = rotl(k * 0xcc9e2d51, 15) * 0x1b873593; return rotl(h ^ k, 13) * 5 + 0xe6546b64; }
static uint32_t phf_mix32(uint32_t h) { h ^= h >> 16; h *= 0x85ebca6b; h ^= h >> 13; h *= 0xc2b2ae35; return h ^ h >> 16; }
int16_t __rdpq_font_glyph(const rdpq_font_t *f, uint32_t c)
{
    for (unsigned k = 0; k < f->num_ranges; k++) {
        const range_t *r = &f->ranges[k]; if (c < r->first_codepoint || c >= r->first_codepoint + r->num_codepoints) continue;
        if (r->first_glyph >= 0) return r->first_glyph + c - r->first_codepoint;
        const sparse_range_t *s = f->sparse_range; const uint32_t d = s->g[(uint64_t)phf_mix32(phf_round32(c, s->seed)) * s->r >> 32];
        return s->values[(uint64_t)phf_mix32(phf_round32(c, phf_round32(d, s->seed))) * s->m >> 32];
    }
    return -1;
}
float __rdpq_font_kerning(const rdpq_font_t *f, int16_t a, int16_t b)
{
    int l = f->glyphs_kranges[a].kerning_lo, r = f->glyphs_kranges[a].kerning_hi;
    while (l <= r) { const int m = (l + r) / 2, g = f->kerning[m].glyph2; if (g == b) return f->kerning[m].kerning * (f->point_size / 127.0f); if (g < b) l = m + 1; else r = m - 1; }
    return 0;
}
int rdpq_font_render_paragraph(const rdpq_font_t *f, const rdpq_paragraph_char_t *ch, float x0, float y0)
{
    const face_t *o = (const face_t *)f; const uint8_t font = ch->font_id; int n = 0, at = -1, style = -1;
    rdpq_set_mode_standard(); rdpq_mode_combiner(RDPQ_COMBINER1((PRIM, ENV, TEX0, ENV), (TEX0, 0, PRIM, 0))); rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    for (; ch->font_id == font; ch++, n++) {
        const glyph_t *g = &f->glyphs[ch->glyph];
        if (fine && o->sharp) {
            const int w = ACROSS * o->cw, h = (f->num_glyphs + ACROSS - 1) / ACROSS * o->ch; if (!n) { const tile_t t = { .id = o->sharp, .w = w, .h = h, .levels = 1, .clamp = { 0, 0, w - 1, h - 1 } }; cmd(C_TILE, &t, sizeof t); rdpq_mode_filter(FILTER_BILINEAR); }
            if (ch->style_id != style) { style = ch->style_id; rdpq_set_prim_color(f->styles[style].color); rdpq_set_env_color(f->styles[style].outline_color); }
            if (g->xoff2 == g->xoff) continue;
            const float s = ch->glyph % ACROSS * o->cw, t = ch->glyph / ACROSS * o->ch, x = x0 + ch->x + o->left, y = y0 + ch->y + o->up, l = MAX(0, g->xoff - 1 - o->left), r = MIN(o->cw, g->xoff2 + 1 - o->left), u = MAX(0, g->yoff - 1 - o->up), d = MIN(o->ch, g->yoff2 + 1 - o->up), q[8] = { x + l, y + u, x + r, y + d, s + l, t + u, s + r, t + d };
            cmd(C_TEXRECT, q, sizeof q); continue;
        }
        const int l = g->natlas * 2 + g->ntile;
        if (l != at) { at = l; const int w = o->size[g->natlas].w, h = o->size[g->natlas].h; const tile_t t = { .id = o->layer[l], .w = w, .h = h, .levels = 1, .clamp = { 0, 0, w - 1, h - 1 } }; cmd(C_TILE, &t, sizeof t); }
        if (ch->style_id != style) { style = ch->style_id; rdpq_set_prim_color(f->styles[style].color); rdpq_set_env_color(f->styles[style].outline_color); }
        const float x = x0 + ch->x + g->xoff, y = y0 + ch->y + g->yoff, w = g->xoff2 - g->xoff, h = g->yoff2 - g->yoff, q[8] = { x, y, x + w, y + h, g->s, g->t, g->s + w, g->t + h };
        cmd(C_TEXRECT, q, sizeof q);
    }
    return n;
}

/* ---------------------------------------------------------------- Tiny3D */
typedef struct { float x, y, z, w, s, t; uint8_t c[4], out; } tv_t;             /* in clip space, x and y as in the viewport */
static tv_t cache[72];
typedef float mat_t[4][4];
static mat_t stack[8], mv, proj, mvp; static int sp; static float nrm[3][3];
static struct { int nlight; float ambient[4], col[7][4], dir[7][3]; bool fog; float fog_near, fog_k; uint32_t flags; float offset; int fx; float fx0, fx1; } T;
#define CLOSER 4
static T3DViewport *view; static float deep[2], map_x[2], map_y[2];           /* the viewport's place in the picture: a scale and a shift */

static void from_fp(mat_t o, const T3DMat4FP *m) { for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) o[y][x] = m->m[y].i[x] + m->m[y].f[x] * (1 / 65536.0f); }
static void mul(mat_t o, mat_t a, mat_t b) { mat_t r; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) r[j][i] = a[0][i] * b[j][0] + a[1][i] * b[j][1] + a[2][i] * b[j][2] + a[3][i] * b[j][3]; memcpy(o, r, sizeof r); }
static void matrix_ready(void)
{
    mul(mvp, proj, mv);
    for (int k = 0; k < 3; k++) { const float l = 1 / sqrtf(mv[k][0] * mv[k][0] + mv[k][1] * mv[k][1] + mv[k][2] * mv[k][2] + 1e-20f); for (int i = 0; i < 3; i++) nrm[k][i] = mv[k][i] * l; }
}
void t3d_init(T3DInitParams p) { }
void t3d_matrix_set(const T3DMat4FP *m, bool times) { CMD(C_MATRIX, (uint32_t)m, times); }
void t3d_matrix_push_pos(int n) { CMD(C_PUSH, n); }
void t3d_matrix_pop(int n) { CMD(C_POP, n); }
void t3d_vert_load(const T3DVertPacked *v, uint32_t at, uint32_t n) { CMD(C_VERTS, (uint32_t)v, at, n); }
void t3d_tri_draw_strip_and_sync(int16_t *idx, int n) { CMD(C_STRIP, (uint32_t)idx, n); }
void t3d_quad_draw_unindexed(uint32_t at, uint32_t n) { CMD(C_QUADS, at, n); }
void t3d_indexbuffer_convert(int16_t *idx, int n) { }           /* only the microcode needs addresses */
void t3d_state_set_drawflags(enum T3DDrawFlags f) { CMD(C_FLAGS, f); }
void t3d_state_set_depth_offset(int16_t o) { CMD(C_OFFSET, fu(o / 16383.0f)); }
void t3d_state_set_vertex_fx(enum T3DVertexFX f, int16_t a, int16_t b) { CMD(C_FX, f, fu(a * 16), fu(b * -16)); }
void t3d_light_set_count(int n) { CMD(C_LIGHTS, n); }
void t3d_light_set_ambient(const uint8_t *c) { CMD(C_AMBIENT, fu(c[0] / 255.0f), fu(c[1] / 255.0f), fu(c[2] / 255.0f)); }
void t3d_light_set_directional(int k, const uint8_t *c, const T3DVec3 *dir)
{
    T3DVec3 d; t3d_mat3_mul_vec3(&d, &view->matCamera, dir); t3d_vec3_norm(&d);
    CMD(C_LIGHT, k, fu(c[0] / 255.0f), fu(c[1] / 255.0f), fu(c[2] / 255.0f), fu(d.v[0] * .992f), fu(d.v[1] * .992f), fu(d.v[2] * .992f));
}
void web_fog(bool on) { CMD(C_FOGON, on); }
void t3d_fog_set_range(float near, float far)
{
    const float a = -view->matProj.m[2][2], b = view->matProj.m[3][2], n = a * near + b, f = a * far + b; CMD(C_FOGRANGE, fu(n), fu(255 / (f - n)));
}
void t3d_frame_start(void)
{
    rdpq_mode_begin(); rdpq_set_mode_standard(); rdpq_mode_antialias(AA_STANDARD); rdpq_mode_zbuf(true, true); rdpq_mode_persp(true); rdpq_mode_filter(FILTER_BILINEAR); rdpq_mode_dithering(DITHER_SQUARE_SQUARE); rdpq_mode_fog(0); rdpq_mode_end();
}
void t3d_viewport_attach(T3DViewport *v)
{
    view = v; rdpq_set_scissor(v->offset[0], v->offset[1], v->offset[0] + v->size[0], v->offset[1] + v->size[1]);
    map_x[0] = v->size[0] / (float)W; map_x[1] = (v->offset[0] + v->size[0] * .5f) / (W / 2) - 1; map_y[0] = v->size[1] / (float)H; map_y[1] = 1 - (v->offset[1] + v->size[1] * .5f) / (H / 2);
    { const float a = -v->matProj.m[2][2], b = v->matProj.m[3][2], n = -b / (1 + a) / CLOSER, f = b / (1 - a); deep[0] = (f + n) / (f - n); deep[1] = -2 * f * n / (f - n); }
    memcpy(proj, v->matProj.m, sizeof proj); memcpy(mv, v->matCamera.m, sizeof mv); memcpy(stack[sp], mv, sizeof mv); matrix_ready();
}
void t3d_viewport_set_perspective(T3DViewport *v, float fov, float aspect, float near, float far) { t3d_viewport_set_w_normalize(v, near, far); t3d_mat4_perspective(&v->matProj, fov, aspect * wide, near, far); v->_isCamProjDirty = true; }
void t3d_viewport_look_at(T3DViewport *v, const T3DVec3 *eye, const T3DVec3 *at, const T3DVec3 *up)
{
    t3d_mat4_look_at(&v->matCamera, eye, at, up); t3d_mat4_mul(&v->matCamProj, &v->matProj, &v->matCamera); t3d_mat4_to_frustum(&v->viewFrustum, &v->matCamProj); v->_isCamProjDirty = false;
}
void t3d_viewport_calc_viewspace_pos(T3DViewport *v, T3DVec3 *o, const T3DVec3 *p)
{
    T3DVec4 q; if (!v) v = view; if (v->_isCamProjDirty) { t3d_mat4_mul(&v->matCamProj, &v->matProj, &v->matCamera); v->_isCamProjDirty = false; }
    t3d_mat4_mul_vec3(&q, &v->matCamProj, p); if (!q.v[3]) return;
    o->v[0] = q.v[0] / q.v[3] * (v->size[0] / 2) * wide + v->size[0] / 2 + v->offset[0]; o->v[1] = q.v[1] / q.v[3] * -(v->size[1] / 2) + v->size[1] / 2 + v->offset[1]; o->v[2] = q.v[2] / q.v[3];
}

static uint8_t byte_of(float v) { return v <= 0 ? 0 : v >= 255 ? 255 : (int)v; }
static void vertex(tv_t *o, const int16_t *p, uint16_t n, uint32_t rgba, const int16_t *st)
{
    const float X = p[0], Y = p[1], Z = p[2]; float light[3] = { 1, 1, 1 };
    o->x = mvp[0][0] * X + mvp[1][0] * Y + mvp[2][0] * Z + mvp[3][0]; o->y = mvp[0][1] * X + mvp[1][1] * Y + mvp[2][1] * Z + mvp[3][1];
    o->z = mvp[0][2] * X + mvp[1][2] * Y + mvp[2][2] * Z + mvp[3][2]; o->w = mvp[0][3] * X + mvp[1][3] * Y + mvp[2][3] * Z + mvp[3][3];
    o->s = st[0] / 32.0f; o->t = st[1] / 32.0f;
    const bool lit = !(T.flags & T3D_FLAG_NO_LIGHT);
    if (lit || T.fx == T3D_VERTEX_FX_SPHERICAL_UV) {
        const float a = (int16_t)(n & 0xF800) / 32768.0f, b = (int16_t)((n & 0x07E0) << 5) / 32768.0f, c = (int16_t)((n & 0x1F) << 11) / 32768.0f;
        const float N[3] = { nrm[0][0] * a + nrm[1][0] * b + nrm[2][0] * c, nrm[0][1] * a + nrm[1][1] * b + nrm[2][1] * c, nrm[0][2] * a + nrm[1][2] * b + nrm[2][2] * c };
        if (lit) {
            memcpy(light, T.ambient, 12);
            for (int k = 0; k < T.nlight; k++) { const float d = N[0] * T.dir[k][0] + N[1] * T.dir[k][1] + N[2] * T.dir[k][2]; if (d > 0) for (int i = 0; i < 3; i++) light[i] += T.col[k][i] * d; }
        }
        if (T.fx == T3D_VERTEX_FX_SPHERICAL_UV) {
            /* the shine moves with the place on the screen as well: see VertexFX_Spherical in Tiny3D */
            const float iw = o->w > 1e-3f ? 1 / o->w : 0, px = CLAMP(o->x * iw, -1, 1) * .6445f, py = CLAMP(-o->y * iw, -1, 1) * .6445f * view->size[1] / view->size[0];
            o->s = (N[0] * T.fx0 + T.fx0 + px * N[2] * T.fx0) / 32; o->t = (N[1] * T.fx1 + T.fx0 + py * N[2] * T.fx0) / 32;
        }
    }
    o->c[0] = byte_of((rgba >> 24) * fminf(light[0], 1)); o->c[1] = byte_of((rgba >> 16 & 255) * fminf(light[1], 1)); o->c[2] = byte_of((rgba >> 8 & 255) * fminf(light[2], 1));
    o->c[3] = T.fog ? byte_of(255 - (o->z - T.fog_near) * T.fog_k) : rgba & 255;
    o->out = (o->x < -o->w) | (o->x > o->w) << 1 | (o->y < -o->w) << 2 | (o->y > o->w) << 3 | (o->z > o->w) << 4 | (o->w <= 0) << 5;
}

static void put(vert_t *v, const tv_t *p)
{
    /* nearer than the near plane is still drawn. In a finer picture that plane stands CLOSER: a wide one shows ground that runs past the camera, and depths that were held at the plane would put it in front of what lies on it */
    float z = fine ? deep[0] * p->w + deep[1] + T.offset / CLOSER * p->w : p->z + T.offset * p->w; if (z < -p->w) z = -p->w;
    *v = (vert_t){ p->x * map_x[0] + p->w * map_x[1], p->y * map_y[0] + p->w * map_y[1], z, p->w, p->s, p->t }; memcpy(v->c, p->c, 4);
}
static int emitted;             /* vertices since the last draw() */
static void triangle(const tv_t *a, const tv_t *b, const tv_t *c, bool turned)
{
    if (a->out & b->out & c->out) return;
    const uint32_t cull = T.flags & (T3D_FLAG_CULL_FRONT | T3D_FLAG_CULL_BACK);
    if (cull) {         /* which way round it is, without dividing: this holds behind the camera too */
        const float d = a->x * (b->y * c->w - c->y * b->w) - b->x * (a->y * c->w - c->y * a->w) + c->x * (a->y * b->w - b->y * a->w);
        if (((d < 0) != turned) == (cull == T3D_FLAG_CULL_BACK)) return;
    }
    #define GUARD 2.0f
    const tv_t *in[3] = { a, b, c }; bool clip = false; for (int k = 0; k < 3; k++) if (in[k]->w < 1 || fabsf(in[k]->x) > GUARD * in[k]->w || fabsf(in[k]->y) > GUARD * in[k]->w) clip = true;
    if (!clip) { vert_t *v = room(3); put(v, a); put(v + 1, b); put(v + 2, c); emitted += 3; return; }
    /* like the microcode: what sticks out far is cut, and colours and texture are worked out anew at the cuts */
    tv_t buf[2][12]; int n = 3, now = 0; for (int k = 0; k < 3; k++) buf[0][k] = *in[k];
    for (int plane = 0; plane < 5 && n; plane++) {
        const tv_t *p = buf[now]; tv_t *o = buf[now ^ 1]; int m = 0;
        #define DIST(v) (plane == 0 ? (v).w - .25f : plane == 1 ? GUARD * (v).w - (v).x : plane == 2 ? GUARD * (v).w + (v).x : plane == 3 ? GUARD * (v).w - (v).y : GUARD * (v).w + (v).y)
        for (int k = 0; k < n; k++) {
            const tv_t *u = &p[k], *v = &p[(k + 1) % n]; const float du = DIST(*u), dv = DIST(*v); if (du >= 0) o[m++] = *u;
            if ((du >= 0) != (dv >= 0)) { const float t = du / (du - dv); tv_t *q = &o[m++]; for (int i = 0; i < 6; i++) (&q->x)[i] = (&u->x)[i] + ((&v->x)[i] - (&u->x)[i]) * t; for (int i = 0; i < 4; i++) q->c[i] = u->c[i] + (v->c[i] - u->c[i]) * t; }
        }
        n = m; now ^= 1;
    }
    for (int k = 2; k < n; k++) { vert_t *v = room(3); put(v, &buf[now][0]); put(v + 1, &buf[now][k - 1]); put(v + 2, &buf[now][k]); emitted += 3; }
}
static void drawn(void) { if (emitted) draw(emitted, 0, T.flags & T3D_FLAG_TEXTURED); emitted = 0; }

/* ---------------------------------------------------------------- carrying it out */
static void run(int op, const uint32_t *a)
{
    const float *f = (const float *)a;
    switch (op) {
    case C_STANDARD: S.som = SOM_RGBDITHER_NONE | SOM_ALPHADITHER_NONE; S.comb = RDPQ_COMBINER1((0, 0, 0, TEX0), (0, 0, 0, TEX0)); S.blender = 0; S.fog = S.fill = false; break;
    case C_SOM: if (a[0]) S.som = (S.som & (0xffffffff00000000ull | a[1])) | a[2]; else S.som = (S.som & ((uint64_t)a[1] << 32 | 0xffffffff)) | (uint64_t)a[2] << 32; break;
    case C_COMBINER: S.comb = a[0] | (uint64_t)a[1] << 32; break;
    case C_BLENDER: S.blender = a[0]; break;
    case C_FOGMODE: S.fog = a[0]; break;
    case C_PRIM: S.prim = a[0]; break;
    case C_ENV: S.env = a[0]; break;
    case C_FOGCOLOR: S.fogc = a[0]; break;
    case C_THRESHOLD: S.threshold = a[0]; break;
    case C_FILLMODE: S.fill = true; break;
    case C_FILLCOLOR: { uint8_t c[4]; rgba16(c, a[0] >> 16); S.fillc = RGBA32(c[0], c[1], c[2], 255); break; }
    case C_SCISSOR: for (int k = 0; k < 4; k++) S.sc[k] = a[k]; break;
    case C_TOIMAGE: S.to_depth = a[0]; break;
    case C_RECT: if (S.to_depth) { room(0); if (nd == cap_d) { cap_d = cap_d * 2 + 256; db = realloc(db, cap_d * sizeof *db); } db[nd++] = (draw_t){ .first = nv, .flags = D_CLEARZ }; } else fill_rect(f); break;
    case C_TRI: tri_2d(f); break;
    case C_TILE: memcpy(&S.tile, a, sizeof S.tile); if (S.tile.id == LOOKED_UP) S.tile.id = -1 - (int)looked_up; if (S.tile.levels > 1) S.som |= SOM_TEXTURE_LOD; else S.som &= ~(uint64_t)SOM_TEXTURE_LOD; break;
    case C_TILESIZE: S.tile.s0 = a[0] / 4.0f; S.tile.t0 = a[1] / 4.0f; break;
    case C_TEXRECT: tex_rect(f); break;
    case C_RUN: play((rspq_block_t *)a[0]); break;
    case C_MATRIX: { mat_t m; from_fp(m, (const T3DMat4FP *)a[0]); if (a[1]) mul(mv, stack[sp - 1], m); else memcpy(mv, m, sizeof mv); memcpy(stack[sp], mv, sizeof mv); matrix_ready(); break; }
    case C_PUSH: sp += a[0]; break;
    case C_POP: sp -= a[0]; memcpy(mv, stack[sp], sizeof mv); matrix_ready(); break;
    case C_VERTS: {
        const T3DVertPacked *v = (const T3DVertPacked *)a[0]; tv_t *o = &cache[a[1]];
        for (unsigned k = 0; k < a[2]; k += 2, v++) { vertex(o++, v->posA, v->normA, v->rgbaA, v->stA); vertex(o++, v->posB, v->normB, v->rgbaB, v->stB); }
        break;
    }
    case C_STRIP: {
        const int16_t *i = (const int16_t *)a[0]; const int n = a[1]; bool turn = false;
        for (int k = 0; k + 2 < n; ) { if (i[k + 2] < 0 || i[k + 1] < 0) { k += i[k + 1] < 0 ? 1 : 2; turn = false; continue; } triangle(&cache[i[k] & 0xfff], &cache[i[k + 1] & 0xfff], &cache[i[k + 2] & 0xfff], turn); turn = !turn; k++; }
        drawn(); break;
    }
    case C_QUADS: for (unsigned k = 0; k < a[1]; k++) { const tv_t *q = &cache[a[0] + k * 4]; triangle(q, q + 1, q + 2, false); triangle(q + 2, q + 1, q + 3, false); } drawn(); break;
    case C_AMBIENT: memcpy(T.ambient, a, 12); break;
    case C_LIGHT: memcpy(T.col[a[0]], a + 1, 12); memcpy(T.dir[a[0]], a + 4, 12); break;
    case C_LIGHTS: T.nlight = a[0]; break;
    case C_FOGRANGE: T.fog_near = f[0]; T.fog_k = f[1]; break;
    case C_FOGON: T.fog = a[0]; break;
    case C_FLAGS: T.flags = a[0]; break;
    case C_SHIFT: S.shift = f[0]; break;
    case C_OFFSET: T.offset = f[0]; break;
    case C_FX: T.fx = a[0]; T.fx0 = f[1]; T.fx1 = f[2]; break;
    }
}
