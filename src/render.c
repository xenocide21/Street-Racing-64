#include <malloc.h>
#include <math.h>
#include "city.h"
#include "drift_deck.h"
#include "render.h"
#include "crew.h"
#include "rooster.h"
#include "garage.h"
#include "ui.h"

/*
 * How a frame is put together:
 *  1. sky and far skyline, and the same upside down below the horizon
 *  2. the city again, mirrored through the road plane, with the lamps as long streaks
 *  3. the road, blended over that: its texture's alpha says how wet each spot is
 *  4. everything solid, one material at a time; tyre marks, shadows, headlight beams
 *  5. cars, their paint mirroring the skyline and lit by the nearest street lamps
 *  6. glows and smoke
 * What to draw comes from a table of the chunks visible from each 24 m square of the
 * map (made by tools/gen_city.py), then the view frustum, then distance.
 */

#define BUFFERS   3
#define FAR_M     370.0f
#define ALOFT_M   300.0f
#define NEAR_M    0.8f
#define DETAIL_M  105.0f        /* lamps, trees and signals beyond this are left out */
#define HILLS_M   320.0f
#define MID_M     112.0f        /* and beyond this the ground is the simpler one, where a world has that */
#define MIRROR_M  115.0f
#define MAX_VIS   176
#define MAX_CARS  32
#define MAX_QUADS 400

rstats_t rstats;
static pack_t cars_pack;
#include "car_parts.h"
#include "car_sizes.h"
static sprite_t *spr[NUM_MATS], *spr_glow, *spr_smoke, *spr_beam, *spr_shadow, *spr_skyline, *spr_holo, *spr_icons[7];
typedef volatile uint32_t *cmds_t; static cmds_t mat_on[NUM_MATS][2], mat_mirror[NUM_MATS][2];
static T3DViewport vp;
#define MAX_CHUNKS 336
static uint8_t wet[MAX_CHUNKS];         /* each chunk's road: the rain runs off the hills */
static T3DMat4FP *mat_n[BUFFERS], *mat_m[BUFFERS], *mat_c[BUFFERS], *mat_id;
static T3DVertPacked *quads[BUFFERS];
static int fb, ncarmat, nquad;
static float detail = 1;         /* 1 is everything; eases down when the graphics chips fall behind */
static float sx, sz, eye_y;            /* the frame's origin, near the camera: keeps the RSP's fixed point exact */
static surface_t *cur, *last;
static struct { surface_t *to; uint32_t began; volatile bool busy; } job[BUFFERS];
static volatile uint32_t done_at, gpu_us;

static const color_t FOG = { 34, 26, 58, 255 };

typedef struct { const char *file; uint8_t kind, mirrored; } matdef_t;
enum { K_ROAD, K_WATER, K_SOLID, K_DECK, K_SHEET, K_FLAT, K_CUT, K_CAR };        /* deck: solid, and wins from the ground it lies on; sheet: solid, and drawn from both sides */
static const matdef_t DEF[NUM_MATS] = {
    [M_ROAD4] = { "road4", K_ROAD }, [M_ROAD2] = { "road2", K_ROAD }, [M_ASPH] = { "asph", K_ROAD }, [M_XWALK] = { "xwalk", K_ROAD }, [M_BAYS] = { "bays", K_ROAD },
    [M_WALK] = { "walk", K_SOLID }, [M_GRASS] = { "grass", K_SOLID }, [M_WATER] = { NULL, K_WATER },
    [M_OFFICE] = { "office", K_SOLID, 1 }, [M_GLASS] = { "glass", K_SOLID, 1 }, [M_APT] = { "apt", K_SOLID, 1 }, [M_BRICK] = { "brick", K_SOLID, 1 }, [M_CONC] = { "conc", K_SOLID, 1 },
    [M_SHOPA] = { "shopa", K_SOLID, 1 }, [M_SHOPB] = { "shopb", K_SOLID, 1 }, [M_SHOPC] = { "shopc", K_SOLID, 1 }, [M_NEONA] = { "neona", K_SOLID, 1 }, [M_NEONB] = { "neonb", K_SOLID, 1 },
    [M_BOARDA] = { "boarda", K_SOLID, 1 }, [M_BOARDB] = { "boardb", K_SOLID, 1 }, [M_BARRIER] = { "barrier", K_SHEET, 1 }, [M_FLAT] = { NULL, K_FLAT }, [M_TREE] = { "tree", K_CUT }, [M_GARAGE] = { "garage", K_SOLID, 1 },
    [M_DEALER] = { "dealer", K_SOLID, 1 }, [M_BODY] = { "body", K_SOLID, 1 }, [M_CHROMA] = { "chroma", K_SOLID, 1 }, [M_BASSLINE] = { "bassline", K_SOLID, 1 },
    [M_TRACK] = { "track", K_DECK }, [M_KERB] = { "kerb", K_DECK }, [M_STAND] = { "stand", K_SOLID }, [M_SPONA] = { "spona", K_SOLID }, [M_SPONB] = { "sponb", K_SOLID }, [M_SPONC] = { "sponc", K_SOLID }, [M_TUNER] = { "tuner", K_SOLID, 1 }, [M_HOME] = { "home", K_SOLID, 1 }, [M_BANNER] = { "banner", K_SOLID, 1 },
    [M_COTTAGE] = { "cottage", K_SOLID, 1 }, [M_TILES] = { "tiles", K_SHEET, 1 }, [M_STONE] = { "stone", K_SHEET, 1 }, [M_PINE] = { "pine", K_CUT }, [M_PEAK] = { "peak", K_SOLID, 1 }, [M_VISTA] = { "vista", K_SOLID, 1 }, [M_VINE] = { "vine", K_SOLID, 1 },
    [M_LACQUER] = { "lacquer", K_SOLID, 1 }, [M_OWL] = { "owl", K_SOLID, 1 }, [M_BARN] = { "barn", K_SOLID, 1 }, [M_HWAY] = { "hway", K_ROAD }, [M_SIGNS] = { "signs", K_SOLID, 1 }, [M_WAYS] = { "ways", K_SOLID, 1 },
    [M_APRON] = { "apron", K_ROAD }, [M_TERMINAL] = { "terminal", K_SOLID, 1 }, [M_HANGAR] = { "hangar", K_SOLID, 1 }, [M_AIRSIGNS] = { "airsigns", K_SOLID, 1 }, [M_PLANE] = { "plane", K_SOLID, 1 },
    [M_PARK] = { "park", K_SOLID, 1 }, [M_CRATE] = { "crate", K_SOLID, 1 }, [M_DIRT] = { "dirt", K_SOLID }, [M_RUSTBOWL] = { "rustbowl", K_SOLID, 1 }, [M_RALLY] = { "rally", K_SOLID, 1 }, [M_CUPHALL] = { "cuphall", K_SOLID, 1 }, [M_PARKING] = { "parking", K_SOLID, 1 }, [M_YARDSIGN] = { "yardsign", K_SOLID, 1 }, [M_WARES] = { "wares", K_SOLID, 1 },
    [M_PAINT] = { "env", K_CAR }, [M_WINDOW] = { "env", K_CAR }, [M_PARTS] = { "parts", K_CAR },
    [M_LAMPS] = { "lamps", K_CAR }, [M_CARBON] = { "carbon", K_CAR }, [M_RIMSA] = { "rimsa", K_CAR }, [M_RIMSB] = { "rimsb", K_CAR },
};
/* reflective ground first (over the mirrored city), then near-to-far solids */
static const uint8_t ORDER[] = { M_TRACK, M_KERB, M_WATER, M_HWAY, M_ROAD4, M_ROAD2, M_ASPH, M_XWALK, M_BAYS, M_APRON, M_WALK, M_GRASS, M_DIRT, M_FLAT, M_SHOPA, M_SHOPB, M_SHOPC, M_OFFICE, M_GLASS, M_APT, M_BRICK, M_CONC,
                                 M_BARRIER, M_NEONA, M_NEONB, M_BOARDA, M_BOARDB, M_GARAGE, M_DEALER, M_BODY, M_CHROMA, M_BASSLINE, M_STAND, M_SPONA, M_SPONB, M_SPONC, M_TUNER, M_HOME, M_RUSTBOWL, M_RALLY, M_CUPHALL, M_PARKING, M_YARDSIGN, M_WARES, M_BANNER, M_STONE, M_COTTAGE, M_TILES,
                                 M_PEAK, M_VISTA, M_VINE, M_LACQUER, M_OWL, M_BARN, M_SIGNS, M_WAYS, M_TERMINAL, M_HANGAR, M_AIRSIGNS, M_PLANE, M_CRATE, M_PARK, M_TREE, M_PINE };

static sprite_t *tex(const char *name) { char b[48]; sprintf(b, "rom:/gfx/%s.sprite", name); return sprite_load(b); }

static void texture(sprite_t *s, bool mirror_s)
{
    rdpq_sprite_upload(TILE0, s, &(rdpq_texparms_t){ .s = { .repeats = REPEAT_INFINITE, .mirror = mirror_s }, .t = { .repeats = REPEAT_INFINITE } });
}

/* seen from both sides */
#define CULL_NONE(m) (DEF[m].kind == K_SHEET || DEF[m].kind == K_FLAT || DEF[m].kind == K_CUT)
/* the full render mode of a material, as a display list */
/* Recorded as a list of commands for the RSP, not as a block: a block's RDP commands lie in a small buffer of their own, and for each of those
   the RSP stands still until the RDP has begun with the one before. This way they go into the same large buffer as the triangles. */
void rspq_block_run_rsp(int nesting_level);          /* libdragon's own, for lists like these: it forgets what it knew of the RDP */
static cmds_t cmds_begin(void) { rspq_queue_switch(rspq_queue_create()); return rspq_cur_pointer; }
static void cmds_end(void) { rspq_write(0, 4 /* RET */, 7 << 2); rspq_queue_switch(NULL); }
static void cmds_run(cmds_t c) { rspq_write(0, 3 /* CALL */, PhysicalAddr(c), 7 << 2); rspq_block_run_rsp(0); }
/* next: right after a material with the same render mode, only what differs */
#define MODE_OF(m) (DEF[m].kind == K_DECK || DEF[m].kind == K_SHEET ? K_SOLID : DEF[m].kind)
static cmds_t material(int m, bool mirror, bool next)
{
    int kind = DEF[m].kind;
    uint32_t cull = CULL_NONE(m) ? 0 : mirror ? T3D_FLAG_CULL_FRONT : T3D_FLAG_CULL_BACK;
    cmds_t c = cmds_begin();
    rdpq_sync_pipe(); rdpq_sync_tile(); rdpq_sync_load();
    if (!next) {
    rdpq_set_mode_standard();
    rdpq_mode_begin();
        rdpq_mode_antialias(AA_REDUCED);
        rdpq_mode_zbuf(true, true);
        rdpq_mode_persp(true);
        rdpq_mode_dithering(DITHER_SQUARE_NONE);
        rdpq_mode_filter(FILTER_BILINEAR);
        rdpq_mode_fog(RDPQ_FOG_STANDARD);
        switch (kind) {
        case K_ROAD:                /* primitive alpha: how wet; at 0 nothing shines through */
            rdpq_mode_combiner(RDPQ_COMBINER1((TEX0, 0, SHADE, 0), (TEX0, 1, PRIM, 1)));
            rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
            break;
        case K_WATER:
            rdpq_mode_combiner(RDPQ_COMBINER1((0, 0, 0, SHADE), (0, 0, 0, PRIM)));
            rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
            break;
        case K_FLAT: rdpq_mode_combiner(RDPQ_COMBINER1((0, 0, 0, SHADE), (0, 0, 0, 1))); break;
        case K_CUT:
            rdpq_mode_combiner(RDPQ_COMBINER1((TEX0, 0, SHADE, 0), (0, 0, 0, TEX0)));
            rdpq_mode_alphacompare(100);
            break;
        default: rdpq_mode_combiner(RDPQ_COMBINER1((TEX0, 0, SHADE, 0), (0, 0, 0, 1))); break;
        }
    rdpq_mode_end();
    }
    if (kind == K_WATER) rdpq_set_prim_color(RGBA32(0, 0, 0, 120));
    if (spr[m]) texture(spr[m], m == M_ROAD4 || m == M_ROAD2 || m == M_HWAY);
    t3d_state_set_depth_offset(kind == K_DECK ? -12 : 0);
    t3d_state_set_drawflags(T3D_FLAG_DEPTH | T3D_FLAG_SHADED | T3D_FLAG_NO_LIGHT | (spr[m] ? T3D_FLAG_TEXTURED : 0) | cull);
    cmds_end(); return c;
}

#define MAX_SMOKE 80
#define MAX_SKID  56
static struct { float x, y, z, vx, vy, vz, size, life, max; color_t c; } smoke[MAX_SMOKE];
static struct { float x0, y0, z0, x1, y1, z1, dx, dy, dz, a; } skid[2][MAX_SKID];
static int smoke_at, skid_at[2];
static struct { float x, y, z; bool down; } pen[2];

static void matrices(int which); static void cars_load(void);

/* The picture in a frame buffer, slightly enlarged. Cutting it into texture-memory tiles is slow, so the commands are
   recorded once, at the start (tens of KB: later they would sit in the middle of what comes and goes), for whatever BLUR_SLOT points at when they run. */
#define BLUR_SLOT 1
static rspq_block_t *blur_from(surface_t *from)
{
    static rspq_block_t *b;
    if (!b) {
        surface_t any = surface_make_placeholder_linear(BLUR_SLOT, FMT_RGBA16, 320, 240);
        render_aside(true); rspq_block_begin();
        rdpq_tex_blit(&any, 160, 126, &(rdpq_blitparms_t){ .cx = 160, .cy = 126, .scale_x = 1.045f, .scale_y = 1.045f, .filtering = true });
        b = rspq_block_end(); render_aside(false);
    }
    if (from) rdpq_set_lookup_address(BLUR_SLOT, from->buffer);
    return b;
}

void render_init(void)
{
    vp = t3d_viewport_create_buffered(BUFFERS);
    vp.guardBandScale = 2;
    for (int m = 0; m < NUM_MATS; m++) if (DEF[m].file) spr[m] = tex(DEF[m].file);
    blur_from(NULL); spr_glow = tex("glow"); spr_smoke = tex("smoke"); spr_beam = tex("beam"); spr_shadow = tex("shadow"); spr_skyline = tex("skyline"); spr_holo = tex("holo"); spr_icons[0] = tex("icons"); spr_icons[1] = tex("icons2"); spr_icons[2] = tex("icons3"); spr_icons[3] = tex("icons4"); spr_icons[4] = tex("icons5"); spr_icons[5] = tex("icons6"); spr_icons[6] = tex("icons7");
    for (int m = 0; m < NUM_MATS; m++) {
        if (DEF[m].kind == K_CAR) continue;
        for (int next = 0; next < 2; next++) { mat_on[m][next] = material(m, false, next); if (DEF[m].mirrored) mat_mirror[m][next] = material(m, true, next); }
    }
    cars_load();
    mat_id = malloc_uncached(sizeof(T3DMat4FP)); t3d_mat4fp_identity(mat_id);
    for (int b = 0; b < BUFFERS; b++) {
        mat_c[b] = malloc_uncached(sizeof(T3DMat4FP) * MAX_CARS * 6);
        quads[b] = malloc_uncached(sizeof(T3DVertPacked) * 2 * MAX_QUADS);
    }
    matrices(WORLD_HALL); matrices(WORLD_CITY); matrices(WORLD_TRACK); render_world(WORLD_CITY);
}

/* Each world keeps its own matrices, so changing worlds never has to wait for the frames under way. */
static void matrices(int which)
{
    world_use(which);
    const float one[3] = { 1, 1, 1 }, q[4] = { 0, 0, 0, 1 }, o[3] = { 0, 0, 0 };
    const int n = city.p.nchunk; assertf(n <= MAX_CHUNKS, "too many chunks");
    for (int k = 0; k < city.p.nmesh; k++) if (CULL_NONE(city.p.mesh[k].mat)) city.p.side[k].any = true;       /* these are seen from the back, too */
    for (int c = 0; c < n; c++) {
        const float *t = city.p.chunk[c].flip;
        for (int b = 0; b < BUFFERS; b++) {
            t3d_mat4fp_from_srt(&city.mat[0][b][c], one, q, o);       /* and mirrored: y becomes 2 * (the plane's height there) - y */
            t3d_mat4_to_fixed_3x4(&city.mat[1][b][c], &(T3DMat4){ { { 1, 2 * t[0], 0, 0 }, { 0, -1, 0, 0 }, { 0, 2 * t[1], 1, 0 }, { 0, 0, 0, 1 } } });
        }
    }
}

void render_world(int which)
{
    if (!city_here(which)) {
        /* a few pictures with only the name of the place, until none of the old area is on its way to the screen any more */
        for (int k = 0; k < BUFFERS + 1; k++) { render_blank(); ui_arrival(which); render_end(); mixer_try_play(); }
        city_fetch(which);
        for (int w = 0; w < WORLDS; w++) if (w != WORLD_HALL && city_here(w)) matrices(w);
        last = NULL;
    }
    world_use(which);
    for (int b = 0; b < BUFFERS; b++) { mat_n[b] = city.mat[0][b]; mat_m[b] = city.mat[1][b]; }
    for (int c = 0; c < city.p.nchunk; c++) { const float *t = city.p.chunk[c].flip; wet[c] = 255 * CLAMP(1.30f - sqrtf(t[0] * t[0] + t[1] * t[1]) * 8, .15f, 1); if (streets.floors && city_ceiling(city.p.chunk[c].org[0], city.p.chunk[c].org[1] + 1, 30) < 100) wet[c] = 150; }        /* a garage is damp at most */
    memset(skid, 0, sizeof skid); memset(smoke, 0, sizeof smoke);
}

/* ---------------------------------------------------------------- smoke and tyre marks */
void fx_smoke(float x, float y, float z, float vx, float vy, float vz, float size, float life, color_t c)
{
    smoke[smoke_at] = (typeof(smoke[0])){ x, y, z, vx, vy, vz, size, life, life, c };
    smoke_at = (smoke_at + 1) % MAX_SMOKE;
}

void fx_skid(int w, float x, float y, float z, float dx, float dz, float s)
{
    if (s <= 0.05f) { pen[w].down = false; return; }
    if (!pen[w].down) { pen[w].x = x; pen[w].y = city_surface(x, y, z).y - grass_below(x, z); pen[w].z = z; pen[w].down = true; return; }
    float ex = x - pen[w].x, ez = z - pen[w].z;
    if (ex * ex + ez * ez < 1.2f) return;
    ground_t g = city_surface(x, y, z); g.y -= grass_below(x, z);
    skid[w][skid_at[w]] = (typeof(skid[0][0])){ pen[w].x, pen[w].y, pen[w].z, x, g.y, z, dx * 0.12f, (g.gx * dx + g.gz * dz) * 0.12f, dz * 0.12f, s };
    skid_at[w] = (skid_at[w] + 1) % MAX_SKID; pen[w].x = x; pen[w].y = g.y; pen[w].z = z;
}

void fx_step(float dt)
{
    for (int k = 0; k < MAX_SMOKE; k++) {
        if (smoke[k].life <= 0) continue;
        smoke[k].life -= dt; smoke[k].x += smoke[k].vx * dt; smoke[k].y += smoke[k].vy * dt; smoke[k].z += smoke[k].vz * dt;
        if (smoke[k].c.a == 255) { smoke[k].vy -= 14 * dt; continue; }         /* a spark: it falls, and stays small */
        smoke[k].size += dt * 1.6f; smoke[k].vx *= 1 - 1.6f * dt; smoke[k].vz *= 1 - 1.6f * dt;
    }
}

/* ---------------------------------------------------------------- loose quads, built fresh each frame */
static float eye_x, eye_y, eye_z, look_x, look_y, look_z;       /* the camera of the frame under way */
static inline void qv(int16_t *p, float x, float y, float z) { p[0] = (x - sx) * UNITS; p[1] = y * UNITS; p[2] = (z - sz) * UNITS; }

/* corners: bottom left, bottom right, top left, top right */
static void quad_part(const float c[4][3], int w, int t0, int t1, uint32_t rgba)
{
    if (nquad >= MAX_QUADS) return;
    T3DVertPacked *v = &quads[fb][nquad++ * 2];
    for (int k = 0; k < 2; k++) {
        qv(v[k].posA, c[k * 2][0], c[k * 2][1], c[k * 2][2]); qv(v[k].posB, c[k * 2 + 1][0], c[k * 2 + 1][1], c[k * 2 + 1][2]);
        v[k].normA = v[k].normB = 0; v[k].rgbaA = v[k].rgbaB = rgba;
        v[k].stA[0] = 0; v[k].stB[0] = w * 32; v[k].stA[1] = v[k].stB[1] = (k ? t1 : t0) * 32;
    }
}
static void quad(const float c[4][3], int w, int h, uint32_t rgba) { quad_part(c, w, h, 0, rgba); }

static void quads_flush(int from)
{
    for (int k = from; k < nquad; k += 16) {
        int n = nquad - k > 16 ? 16 : nquad - k;
        t3d_vert_load(&quads[fb][k * 2], 0, n * 4);
        t3d_quad_draw_unindexed(0, n);
    }
    t3d_tri_sync();
}

/* blended quads over the scene: the sprite's brightness is the coverage, the vertex colour the colour */
static void quads_mode(sprite_t *s, bool ztest, int offset)
{
    rdpq_sync_pipe();
    rdpq_set_mode_standard();
    rdpq_mode_begin();
        rdpq_mode_zbuf(ztest, false);
        rdpq_mode_persp(true);
        rdpq_mode_dithering(DITHER_SQUARE_NONE);
        rdpq_mode_filter(FILTER_BILINEAR);
        rdpq_mode_combiner(s ? RDPQ_COMBINER1((0, 0, 0, SHADE), (TEX0, 0, SHADE, 0)) : RDPQ_COMBINER1((0, 0, 0, SHADE), (0, 0, 0, SHADE)));
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_end();
    if (s) rdpq_sprite_upload(TILE0, s, NULL);
    t3d_fog_set_enabled(false);
    t3d_state_set_depth_offset(offset);
    t3d_state_set_drawflags((ztest ? T3D_FLAG_DEPTH : 0) | T3D_FLAG_SHADED | T3D_FLAG_NO_LIGHT | (s ? T3D_FLAG_TEXTURED : 0));
    t3d_matrix_set(mat_id, true);
}
static void quads_done(void) { t3d_fog_set_enabled(true); t3d_state_set_depth_offset(0); }

/* a glow's colour; a signal's is worked out from the time */
static void glow_rgb(const glow_t *g, int *r, int *gr, int *b)
{
    if (g->kind < 3) { *r = g->r; *gr = g->g; *b = g->b; return; }
    int s = signal_at(g->r, g->g, g->kind == 4); *r = s == SIGNAL_GO ? 60 : 255; *gr = s == SIGNAL_GO ? 255 : s == SIGNAL_AMBER ? 170 : 50; *b = s == SIGNAL_GO ? 150 : 40;
}

static float crx, crz, cfx, cfy, cfz;           /* camera right and forward */
static uint32_t rgba(int r, int g, int b, float a) { int i = a * 255; return r << 24 | g << 16 | b << 8 | (i < 0 ? 0 : i > 255 ? 255 : i); }

static void billboard(float x, float y, float z, float w, float h, uint32_t c, int tw)
{
    /* the busiest quad of all, so it works in whole world units straight away */
    if (nquad >= MAX_QUADS) return;
    T3DVertPacked *v = &quads[fb][nquad++ * 2];
    int X = (x - sx) * UNITS, Y = y * UNITS, Z = (z - sz) * UNITS, a = crx * w * UNITS, b = crz * w * UNITS, e = h * UNITS, t = tw * 32;
    for (int k = 0; k < 2; k++, e = -e, t = 0) {
        v[k] = (T3DVertPacked){ .posA = { X - a, Y - e, Z - b }, .rgbaA = c, .stA = { 0, t }, .posB = { X + a, Y - e, Z + b }, .rgbaB = c, .stB = { tw * 32, t } };
    }
}

/* ---------------------------------------------------------------- holograms */
static const holo_t *holos; static int nholo;
void render_holos(const holo_t *h, int n) { holos = h; nholo = n; }

/* an upright panel from (ax, az) to (bx, bz), its foot and its top each with their own colour */
static void panel(float ax, float az, float bx, float bz, float y0, float y1, float u0, float u1, float v0, float v1, uint32_t foot, uint32_t top)
{
    if (nquad >= MAX_QUADS) return;
    T3DVertPacked *v = &quads[fb][nquad++ * 2];
    for (int k = 0; k < 2; k++) {
        float y = k ? y1 : y0; qv(v[k].posA, ax, y, az); qv(v[k].posB, bx, y, bz);
        v[k].normA = v[k].normB = 0; v[k].rgbaA = v[k].rgbaB = k ? top : foot;
        v[k].stA[0] = u0 * 32; v[k].stB[0] = u1 * 32; v[k].stA[1] = v[k].stB[1] = (k ? v0 : v1) * 32;
    }
}

static void draw_holos(const camera_t *cam, float time)
{
    if (!nholo) return;
    int q0 = nquad; float scroll = fmodf(time * 9, 32);
    /* only those before the camera, and how high the ground is at them: most of them stay where they are from picture to picture */
    #define MAX_SEEN 192
    static struct { float x, z, g; int world; } foot[MAX_SEEN]; static uint8_t seen[MAX_SEEN]; int ns = 0;
    for (int k = 0; k < nholo && k < MAX_SEEN; k++) {
        const holo_t *h = &holos[k]; if ((h->x - cam->x) * crz - (h->z - cam->z) * crx < -12 - h->half) continue;
        if (h->y) foot[k].g = h->y, foot[k].world = -1; else if (foot[k].world != world_now || foot[k].x != h->x || foot[k].z != h->z) { foot[k].world = world_now; foot[k].x = h->x; foot[k].z = h->z; foot[k].g = city_height(h->x, h->z); }
        seen[ns++] = k;
    }
    #define DIST2(h) ((h->x - cam->x) * (h->x - cam->x) + (h->z - cam->z) * (h->z - cam->z))
    #define COL(a) rgba(h->r, h->g, h->b, a)
    float ring[13][2]; for (int s = 0; s < 13; s++) { const float a = s * .5236f + time * .5f; ring[s][0] = sinf(a); ring[s][1] = cosf(a); }
    for (int i = 0; i < ns; i++) {
        const int k = seen[i]; const holo_t *h = &holos[k]; const float d2 = DIST2(h), rx = h->h ? cosf(h->h) : 1, rz = h->h ? -sinf(h->h) : 0, g = foot[k].g, tall = h->low ? .42f : 1;
        if (h->kind == HOLO_PLACE) {
            float thin = CLAMP((sqrtf(d2) - 5) / 13, .16f, 1);          /* standing in it, you want to see out */
            if (d2 < 150 * 150) for (int s = 0; s < 12; s++) {
                const float R = 3.3f, *a = ring[s], *b = ring[s + 1];
                panel(h->x + a[0] * R, h->z + a[1] * R, h->x + b[0] * R, h->z + b[1] * R, g + .05f, g + 2.5f, 0, 32, scroll, scroll + 40, COL(.78f * thin), COL(0));
            }
            if (d2 > 12 * 12) panel(h->x - crx * .5f, h->z - crz * .5f, h->x + crx * .5f, h->z + crz * .5f, g + 6.4f, g + 46, 0, 8, 0, 8, COL(.42f), COL(0));      /* seen from streets away */
        } else if (h->kind == HOLO_FIND && d2 < 120 * 120) {            /* a small ring at its foot, which spreads when it is picked up */
            float R = 1.1f + 5 * h->half, a = .85f * (1 - h->half);
            for (int s = 0; s < 6; s++) { float p = s * 1.0472f - time, q = p + 1.0472f; panel(h->x + sinf(p) * R, h->z + cosf(p) * R, h->x + sinf(q) * R, h->z + cosf(q) * R, g + .15f, g + .95f, 0, 32, scroll, scroll + 16, COL(a), COL(0)); }
        } else if (h->kind == HOLO_DOME) {                               /* two rings of panels that lean in, and the light at its foot */
            const float R = h->half, in = CLAMP((sqrtf(d2) - R) / 9, .22f, 1), a = (h->left ? .62f + .16f * sinf(time * 4) : .34f) * in; const int by = d2 < 70 * 70 ? 1 : 2;
            const float P[3][2] = { { R, 0 }, { R * .80f, R * .42f }, { R * .30f, R * .66f } }; const uint32_t c[3] = { COL(a), COL(a * .45f), COL(a * .8f) };
            for (int s = 0; s < 12; s += by) for (int e = 0; e < 2 && nquad < MAX_QUADS; e++) {
                const float *p = ring[s], *q = ring[s + by]; T3DVertPacked *v = &quads[fb][nquad++ * 2];
                for (int t = 0; t < 2; t++) {
                    const float r = P[e + t][0], y = g + P[e + t][1]; qv(v[t].posA, h->x + p[0] * r, y, h->z + p[1] * r); qv(v[t].posB, h->x + q[0] * r, y, h->z + q[1] * r);
                    v[t].normA = v[t].normB = 0; v[t].rgbaA = v[t].rgbaB = c[e + t]; v[t].stA[0] = 0; v[t].stB[0] = 32 * 32; v[t].stA[1] = v[t].stB[1] = (scroll + (e + t) * 24) * 32;
                }
            }
            if (h->left && d2 > 30 * 30) panel(h->x - crx * .7f, h->z - crz * .7f, h->x + crx * .7f, h->z + crz * .7f, g + R * .7f, g + 40, 0, 8, 0, 8, COL(.42f), COL(0));
        } else if (h->kind == HOLO_FENCE && d2 < 260 * 260) {
            for (int s = 0; s < 2; s++) panel(h->x - rx * h->half, h->z - rz * h->half, h->x + rx * h->half, h->z + rz * h->half, g + .4f + s * 1.1f, g + 1.1f + s * 1.1f, scroll, scroll + 128, 0, 16, COL(.55f), COL(.95f));
        } else if (h->kind == HOLO_GATE && d2 < 260 * 260) {
            for (int s = -1; s <= 1; s += 2) panel(h->x + rx * (h->half * s - .35f), h->z + rz * (h->half * s - .35f), h->x + rx * (h->half * s + .35f), h->z + rz * (h->half * s + .35f), g, g + 7.4f * tall, 0, 16, scroll, scroll + 64, COL(.9f), COL(.6f));
            if (h->icon != ICON_CHEQUERS) panel(h->x - rx * h->half, h->z - rz * h->half, h->x + rx * h->half, h->z + rz * h->half, g + 5.6f * tall, g + 7.4f * tall, 0, 128, scroll, scroll + 20, COL(.35f), COL(.75f));
        }
    }
    if (nquad > q0) {
        quads_mode(NULL, true, 0); rdpq_mode_combiner(RDPQ_COMBINER1((0, 0, 0, SHADE), (TEX0, 0, SHADE, 0)));
        rdpq_sprite_upload(TILE0, spr_holo, &(rdpq_texparms_t){ .s = { .repeats = REPEAT_INFINITE }, .t = { .repeats = REPEAT_INFINITE } });
        t3d_state_set_drawflags(T3D_FLAG_DEPTH | T3D_FLAG_SHADED | T3D_FLAG_NO_LIGHT | T3D_FLAG_TEXTURED); quads_flush(q0); quads_done();
    }
    for (int sheet = 0; sheet < 7; sheet++) {
    q0 = nquad;
    for (int i = 0; i < ns; i++) {
        const int n = seen[i]; const holo_t *h = &holos[n]; if (h->icon >> 2 != sheet || h->kind == HOLO_DOME) continue; const float d2 = DIST2(h); if (d2 > 260 * 260) continue;
        const float u = (h->icon & 1) * 32 + .5f, v = (h->icon >> 1 & 1) * 32 + .5f, rx = -cosf(h->h), rz = sinf(h->h), g = foot[n].g, tall = h->low ? .42f : 1;
        if (h->kind == HOLO_TAG) { float w = .75f, y = g + 2.5f + .10f * sinf(time * 5); panel(h->x - crx * w, h->z - crz * w, h->x + crx * w, h->z + crz * w, y, y + 1.5f, u, u + 31, v, v + 31, COL(1), rgba(255, 255, 255, 1)); continue; }
        if (h->kind == HOLO_CONE) {         /* always turned to the camera; h: how far it has tumbled. First the cone, then its white band */
            const float si = sinf(h->h), co = cosf(h->h), y = g + .02f + .22f * fabsf(si), rise = .74f * co, lean = .74f * si, w = .27f;
            for (int p = 0; p < 2 && nquad < MAX_QUADS; p++) {
                T3DVertPacked *q = &quads[fb][nquad++ * 2]; const uint32_t c = p ? rgba(255, 250, 240, 1) : COL(1); const float o = p * .03f;
                for (int e = 0; e < 2; e++) {
                    const float my = y + (e ? rise : 0), ux = w * co, uy = -w * si;
                    qv(q[e].posA, h->x + crx * ((e ? lean : 0) - ux) + crz * o, my - uy, h->z + crz * ((e ? lean : 0) - ux) - crx * o); qv(q[e].posB, h->x + crx * ((e ? lean : 0) + ux) + crz * o, my + uy, h->z + crz * ((e ? lean : 0) + ux) - crx * o);
                    q[e].normA = q[e].normB = 0; q[e].rgbaA = q[e].rgbaB = c; const float s0 = (p ? 32 : 0) + .5f; q[e].stA[0] = s0 * 32; q[e].stB[0] = (s0 + 31) * 32; q[e].stA[1] = q[e].stB[1] = (e ? .5f : 31.5f) * 32;
                }
            }
            continue;
        }
        if (h->kind == HOLO_FIND) {
            float a = time * 2.6f + h->x + h->half * 9, w = 1.0f * (1 - .6f * h->half), y = g + 1.0f + .12f * sinf(time * 3 + h->z) + 4 * h->half, c = 1 - h->half;
            panel(h->x - sinf(a) * w, h->z - cosf(a) * w, h->x + sinf(a) * w, h->z + cosf(a) * w, y, y + w * 2, u, u + 31, v, v + 31, COL(c), rgba((h->r + 255) / 2, (h->g + 255) / 2, (h->b + 255) / 2, c)); continue;
        }
        if (h->kind == HOLO_PLACE) {
            float a = time * 1.4f, w = 1.35f, y = g + 3.5f + .18f * sinf(time * 2);
            panel(h->x - sinf(a) * w, h->z - cosf(a) * w, h->x + sinf(a) * w, h->z + cosf(a) * w, y, y + 2.7f, u, u + 31, v, v + 31, COL(1), rgba(255, 255, 255, .95f));
        } else if (h->kind == HOLO_GATE && h->icon == ICON_CHEQUERS) {
            for (int s = 0; s < 6; s++) { float a = h->half * (s / 3.0f - 1), b = a + h->half / 3; panel(h->x + rx * a, h->z + rz * a, h->x + rx * b, h->z + rz * b, g + 5.0f * tall, g + 7.6f * tall, u, u + 31, v, v + 31, rgba(255, 255, 255, .9f), rgba(255, 255, 255, .9f)); }
        } else if (h->kind == HOLO_ARROWS) for (int s = 0; s < 3; s++) {
            int along = h->left ? 2 - s : s; float o = (s - 1) * 3.4f, w = 1.5f, glow = .45f + .55f * fmaxf(0, sinf(time * 7 - along * 1.1f));
            panel(h->x + rx * (o - w), h->z + rz * (o - w), h->x + rx * (o + w), h->z + rz * (o + w), g + 1.0f * tall, g + 1.0f * tall + (h->low ? 2.2f : 3), h->left ? u + 31 : u, h->left ? u : u + 31, v, v + 31, COL(glow), COL(glow));
        }
    }
    if (nquad > q0) { quads_mode(spr_icons[sheet], true, 0); quads_flush(q0); quads_done(); }
    }
}

/* ---------------------------------------------------------------- cars */
static ground_t under[MAX_CARS];         /* the ground each car is on */

/* which way a car's nose, its left side and its roof point: heading, then pitch (nose down), then roll */
typedef struct { float f[3], l[3], u[3]; } frame_t;
static void frame(frame_t *o, float h, float pitch, float roll)
{
    float sh = sinf(h), ch = cosf(h), sp = sinf(pitch), cp = cosf(pitch), sr = sinf(roll), cr = cosf(roll), l0[3] = { ch, 0, -sh }, u0[3] = { sh * sp, cp, ch * sp };
    o->f[0] = sh * cp; o->f[1] = -sp; o->f[2] = ch * cp;
    for (int i = 0; i < 3; i++) { o->l[i] = l0[i] * cr + u0[i] * sr; o->u[i] = u0[i] * cr - l0[i] * sr; }
}

/* g: the mirror image, turned over about that ground */
static T3DMat4FP *car_matrix(float x, float y, float z, const frame_t *a, float wide, float tall, const ground_t *g)
{
    if (ncarmat >= MAX_CARS * 6) return NULL;
    const float k = 0.25f * tall, w = 0.25f * wide; T3DMat4 t = { { { a->l[0] * w, a->l[1] * w, a->l[2] * w, 0 }, { a->u[0] * k, a->u[1] * k, a->u[2] * k, 0 }, { a->f[0] * k, a->f[1] * k, a->f[2] * k, 0 }, { 0, 0, 0, 1 } } };
    if (g) for (int i = 0; i < 3; i++) t.m[i][1] = 2 * (g->gx * t.m[i][0] + g->gz * t.m[i][2]) - t.m[i][1];
    t.m[3][0] = (x - sx) * UNITS; t.m[3][1] = y * UNITS; t.m[3][2] = (z - sz) * UNITS;
    T3DMat4FP *o = &mat_c[fb][ncarmat++];
    t3d_mat4_to_fixed_3x4(o, &t);
    return o;
}

/* The decals that are pictures (tools/gen_decals.py), 4 KB each: only those last seen are in memory */
static const char *const DECAL_FILE[] = { "flames", "ghost", "lightning", "storm", "tribal", "blades", "claws", "tiger", "splatter", "checkers", "shards", "camo", "circuit", "stars", "waves", "scallops", "halftone" };
#define SHEETS 6
static struct { sprite_t *s; int decal; uint32_t seen; } sheet_[SHEETS];
static uint32_t frame_no;
void render_forget(void) { for (int i = 0; i < SHEETS; i++) { if (sheet_[i].s) sprite_free(sheet_[i].s); sheet_[i].s = NULL; sheet_[i].decal = 0; } }
static sprite_t *decal_sheet(int decal)
{
    int k = 0; for (int i = 0; i < SHEETS; i++) { if (sheet_[i].decal == decal) { k = i; break; } if (sheet_[i].seen < sheet_[k].seen) k = i; }
    if (sheet_[k].decal != decal) {
        if (sheet_[k].s && sheet_[k].seen + BUFFERS + 1 > frame_no) return sheet_[k].s;          /* more of them at once than there is room for */
        if (sheet_[k].s) sprite_free(sheet_[k].s);
        char b[16]; sprintf(b, "d_%s", DECAL_FILE[(decal - DECAL_PICTURE) % (int)(sizeof(DECAL_FILE) / sizeof(DECAL_FILE[0]))]); sheet_[k].s = tex(b); sheet_[k].decal = decal;
    }
    sheet_[k].seen = frame_no; return sheet_[k].s;
}
/* what a picture's colour runs into at its edge: flames burn darker and purer there, the others are only a little darker. The texture is half as bright there, so this is twice as far away */
static color_t decal_edge(color_t c, int decal)
{
    const int hot = decal < DECAL_PICTURE + 4, top = c.r > c.g ? c.r > c.b ? c.r : c.b : c.g > c.b ? c.g : c.b; int v[3] = { c.r, c.g, c.b };
    for (int i = 0; i < 3; i++) { int edge = hot ? v[i] >= top - 12 ? v[i] * 7 / 8 : v[i] * 3 / 10 : v[i] * 2 / 3; edge = 2 * edge - v[i]; v[i] = edge < 0 ? 0 : edge; }
    return RGBA32(v[0], v[1], v[2], 255);
}

static void car_material(int m, color_t paint, uint32_t cull)
{
    rdpq_sync_pipe();
    rdpq_set_mode_standard();
    rdpq_mode_begin();
        rdpq_mode_antialias(AA_REDUCED);
        rdpq_mode_zbuf(true, true);
        rdpq_mode_persp(true);
        rdpq_mode_dithering(DITHER_SQUARE_NONE);
        rdpq_mode_filter(FILTER_BILINEAR);
        rdpq_mode_fog(RDPQ_FOG_STANDARD);
        if (m == M_WINDOW) rdpq_mode_combiner(RDPQ_COMBINER2((TEX0, 0, PRIM_ALPHA, 0), (0, 0, 0, 1), (PRIM, 0, SHADE, COMBINED), (0, 0, 0, 1)));       /* the glass's own colour, and as much of the reflection as its alpha says */
        else if (m == M_PAINT) rdpq_mode_combiner(RDPQ_COMBINER1((PRIM, 0, SHADE, TEX0), (0, 0, 0, 1)));
        else if (m == MAT_GRAPHIC) { rdpq_mode_combiner(RDPQ_COMBINER2((PRIM, ENV, TEX0, ENV), (0, 0, 0, TEX0), (COMBINED, 0, SHADE, 0), (0, 0, 0, COMBINED))); rdpq_mode_alphacompare(120); }          /* from the edge's colour to the full one */
        else rdpq_mode_combiner(RDPQ_COMBINER2((TEX0, 0, SHADE, 0), (0, 0, 0, 1), (COMBINED, 0, PRIM, 0), (0, 0, 0, 1)));      /* the glass and the wheels have colours too */
    rdpq_mode_end();
    if (m != MAT_GRAPHIC) texture(spr[m], false);
    rdpq_set_prim_color(paint);
    t3d_state_set_drawflags(T3D_FLAG_DEPTH | T3D_FLAG_SHADED | T3D_FLAG_TEXTURED | cull);
}

static T3DMat4FP *body_mat[MAX_CARS], *wheel_mat[MAX_CARS][4];

/* cars.bin has the measures of the good model and the far model of each vehicle, then the dyno's two, the wheel, and a wheel with each of the shop's rims (tools/gen_car.py). flip[] holds the height of the head and tail lamps, and how far out each is */
enum { MODEL_NEAR, MODEL_FAR, MODELS };
#define MODEL_RIG   (NUM_VEHICLES * MODELS)       /* the dyno's */
#define MODEL_DRUM  (MODEL_RIG + 1)
#define MODEL_WHEEL (MODEL_RIG + 2)        /* nine of them, and the same nine rounder */
#define MODEL_ROUGH (MODEL_WHEEL + 18)     /* one with eight corners, for a car some way off */
#define MODEL_TINY  (MODEL_ROUGH + 1)      /* and every vehicle in one go, for far down the road */

/* paint that changes colour as you walk round it */
static color_t shown_paint(const look_t *l, float dx, float dz, float h)
{
    if (!memcmp(&l->paint, &l->paint2, 4)) return l->paint;
    float a = (dx * sinf(h) + dz * cosf(h)) / (sqrtf(dx * dx + dz * dz) + .01f), t = .5f + .5f * sinf(a * 3.4f + .6f); int q = t * 256;
    #define MIXC(f) (l->paint.f + ((l->paint2.f - l->paint.f) * q >> 8))
    return RGBA32(MIXC(r), MIXC(g), MIXC(b), 255);
    #undef MIXC
}

/* The far model of every vehicle is always in memory. The good one, and each part that the shops bolt on, are pieces of their own in carbits.bin. They are
   fetched when seen up close, into the place of the one not seen for longest: places for good models, for large parts and for small ones. Without a place, or
   before its turn has come, a vehicle is drawn with the far one, and a part is left out. */
typedef struct { uint16_t nmesh, batch, vert, idx; struct { uint8_t mat, tag, nbatch, first; } mesh[]; } piece_t;       /* where its batches and corners begin, in bytes, and its strips, in halfwords */
typedef struct { uint16_t vert, idx, nv, ni; } bit_t;
#define POOLS 6         /* rooms for pieces by size, the good models' first, then those for the largest parts, the fenders of the wide bodies */
static const uint8_t POOL_SIZE[POOLS] = { 7, 5, 8, 16, 24, 20 }; static int pool_bytes[POOLS] = { 0, 0, 5264, 3296, 1392, 624 };
#define PLACES (7 + 5 + 8 + 16 + 24 + 20)
static T3DVertPacked *far_vert; static int16_t *far_idx; static batch_t *car_batch; static int bits_file; static uint32_t piece_table; static int fetched;
static struct { piece_t *p; int16_t id; uint32_t seen; } place_[PLACES]; static uint8_t place_of_piece[NUM_VEHICLES * PIECES];     /* 0: not there, or its place + 1; there is none */
#define NO_PIECE 255

static void cars_load(void)
{
    uint32_t *f = asset_load("rom:/cars.bin", NULL); char *base = (char *)f; assertf(f[0] == 0x53523144, "cars.bin is an old one");
    cars_pack = (pack_t){ .nchunk = f[1], .nmesh = f[2], .chunk = (chunk_t *)(base + f[6]), .mesh = (cmesh_t *)(base + f[7]) }; car_batch = (batch_t *)(base + f[8]);
    far_vert = (T3DVertPacked *)(base + f[9]); far_idx = (int16_t *)(base + f[10]); piece_table = f[11];
    for (int k = 0; k < f[3]; k++) t3d_indexbuffer_convert(far_idx + car_batch[k].idx, car_batch[k].ni);
    data_cache_hit_writeback(far_vert, f[4] * sizeof(T3DVertPacked)); data_cache_hit_writeback(far_idx, f[5] * 2);
    bits_file = dfs_open("/carbits.bin"); assertf(bits_file >= 0 && dfs_size(bits_file) == piece_table + (NUM_VEHICLES * PIECES + 1) * 4, "carbits.bin does not fit cars.bin");
    pool_bytes[0] = f[12]; pool_bytes[1] = f[13];
    for (int p = 0, k = 0; p < POOLS; p++) {
        const int each = (pool_bytes[p] + 15) & ~15; char *m = memalign(16, each * POOL_SIZE[p]); assertf(m, "no room for the vehicles");
        for (int i = 0; i < POOL_SIZE[p]; i++, k++) { place_[k].p = (piece_t *)(m + i * each); place_[k].id = -1; }
    }
    frame_no = BUFFERS + 2;
}

/* a piece of a vehicle, if it is there. now: fetch it at once, whatever else was fetched for this picture */
static const piece_t *car_piece(int v, int n, bool now)
{
    const int id = v * PIECES + n; int k = place_of_piece[id] - 1; if (k == NO_PIECE - 1) return NULL;
    if (k < 0) {
        if (!now && fetched >= (n ? 3 : 1)) return NULL;
        uint32_t at[2]; dfs_seek(bits_file, piece_table + id * 4, SEEK_SET); dfs_read(at, 1, 8, bits_file); const int size = at[1] - at[0]; if (!size) { place_of_piece[id] = NO_PIECE; return NULL; }
        /* the place that was not used for longest, in the smallest room it fits; one a picture on its way may still need is not free, then a larger room will do */
        int pool = n == PIECE_NEAR ? 0 : POOLS - 1; while (pool && size > pool_bytes[pool]) pool--;
        for (int last = n == PIECE_NEAR ? 0 : 1; k < 0 && pool >= last; pool--) {
            int first = 0; for (int i = 0; i < pool; i++) first += POOL_SIZE[i];
            for (int i = first; i < first + POOL_SIZE[pool]; i++) if (place_[i].seen + BUFFERS + 1 <= frame_no && (k < 0 || place_[i].seen < place_[k].seen)) k = i;
        }
        if (k < 0) return NULL;
        if (place_[k].id >= 0) place_of_piece[place_[k].id] = 0;
        piece_t *p = place_[k].p; dfs_seek(bits_file, at[0], SEEK_SET); dfs_read(p, 1, size, bits_file);
        const bit_t *b = (const bit_t *)((char *)p + p->batch); int nb = 0; for (int i = 0; i < p->nmesh; i++) nb += p->mesh[i].nbatch;
        for (int i = 0; i < nb; i++) t3d_indexbuffer_convert((int16_t *)p + p->idx + b[i].idx, b[i].ni);
        data_cache_hit_writeback(p, size); place_[k].id = id; place_of_piece[id] = k + 1; fetched += n ? 1 : 3;
    }
    place_[k].seen = frame_no; return place_[k].p;
}

/* the camera is where it mostly is, behind the car at hand: then many of its faces are left out */
static bool from_behind;
static bool hidden(uint8_t tag) { return from_behind && tag & TAG_HIDDEN; }
/* its faces of one material whose tags are in the set */
static void piece_mesh(const piece_t *p, int mat, unsigned tags)
{
    for (int k = 0; k < p->nmesh; k++) if (p->mesh[k].mat == mat && tags >> (p->mesh[k].tag & 31) & 1 && !hidden(p->mesh[k].tag)) {
        const bit_t *b = (const bit_t *)((const char *)p + p->batch) + p->mesh[k].first; const T3DVertPacked *v = (const T3DVertPacked *)((const char *)p + p->vert);
        for (int i = 0; i < p->mesh[k].nbatch; i++, b++) { t3d_vert_load(v + b->vert, 0, b->nv); t3d_tri_draw_strip_and_sync((int16_t *)p + p->idx + b->idx, b->ni); }
    }
}
static void model_mesh(int model, int mat, unsigned tags)
{
    const chunk_t *c = &cars_pack.chunk[model];
    for (int k = c->mesh; k < c->mesh + c->nmesh; k++) if (cars_pack.mesh[k].mat == mat && tags >> (cars_pack.mesh[k].detail & 31) & 1 && !hidden(cars_pack.mesh[k].detail)) {
        const cmesh_t *q = &cars_pack.mesh[k]; const batch_t *b = &car_batch[q->batch_hi << 16 | q->batch_lo];
        for (int i = 0; i < q->nbatch; i++, b++) { t3d_vert_load(far_vert + b->vert, 0, b->nv); t3d_tri_draw_strip_and_sync(far_idx + b->idx, b->ni); }
    }
}

bool vehicle_fits(int v, int fit) { return CAR_FITS[v] >> fit & 1; }
int vehicle_back(int v) { return CAR_OPEN[v].back; }
bool vehicle_rear_engine(int v) { return CAR_OPEN[v].rear_engine; }

/* ---- what is bolted on to a car, and which of its own faces make way */
#define BIT(t) (1u << (t))
#define MAX_BITS 22
enum { WITH_CARBON = 1, OVER = 2, PICTURE = 8, ATOP = 16 };          /* made of carbon fibre; a thin sheet that lies on the body; one with a picture on it; one that no decal covers */
typedef struct { const piece_t *p; uint8_t tag, how, stripes, mats; } bolt_t;      /* tag: what it goes along with when that opens; mats: the passes it takes part in */
typedef struct { bolt_t b[MAX_BITS]; int n; const piece_t *near; unsigned skip, carbon, bare, mats, open; T3DMat4FP *lid[TAG_RIGHT + 1]; } kitted_t;     /* mats: which passes it takes part in; bare: where decals leave the carbon fibre to be seen */
static kitted_t kitted[MAX_CARS];

static void bolt(kitted_t *o, int veh, int n, bool now, int tag, int how)
{
    const piece_t *p = o->n < MAX_BITS ? car_piece(veh, n, now) : NULL; if (!p) return;
    unsigned mats = how & WITH_CARBON ? BIT(3) : how & PICTURE ? BIT(7) : 0; for (int k = 0; !(how & PICTURE) && k < p->nmesh; k++) mats |= BIT(p->mesh[k].mat == M_PARTS ? 2 : p->mesh[k].mat == M_WINDOW ? 1 : p->mesh[k].mat == M_LAMPS ? 4 : 0);
    o->b[o->n++] = (bolt_t){ p, tag, how, 0, mats }; o->mats |= mats;
}

/* tiny: the small parts too. big: from so far off that only what changes the outline counts. The numbers of a look: 0 is as the vehicle, or as its kit, comes */
static void fit_out(kitted_t *o, const drawcar_t *d, bool now, bool tiny, bool mirror, bool big, bool nose, bool rump)
{
    const look_t *l = d->look; const int v = d->veh, kit = l->kit % 3; const bool plain = !o->near; const uint8_t c = l->carbon; const int body = c & CARBON_KIT ? WITH_CARBON : 0, rear_lid = CAR_OPEN[v].back == 0 ? TAG_TRUNK : 0;
    #define FITS(what) (CAR_FITS[v] >> FIT_##what & 1)
    const int style = kit ? (kit - 1) * 5 + l->style % 5 : -1;
    const int front = big ? -1 : l->front ? l->front - 2 : style, rear = big ? -1 : l->rear ? l->rear - 2 : style, skirt = big ? -1 : l->skirt ? l->skirt - 2 : style;       /* 1: none at all */
    if (front >= 0 && nose) bolt(o, v, PIECE_FRONT + front, now, 0, body);
    if (rear >= 0) { if (rump) bolt(o, v, PIECE_REAR + rear, now, 0, body); o->skip |= BIT(TAG_EXHAUST); }
    if (skirt >= 0) bolt(o, v, PIECE_SKIRT + skirt, now, 0, body);
    if (kit == 2) { const int n = o->n; bolt(o, v, (plain && !mirror && (l->decal < 2 || l->decal >= DECAL_PICTURE) ? PIECE_FLAREFAR : PIECE_FLARE) + l->style % 5, now, 0, body); if (o->n > n && !d->open) o->skip |= BIT(TAG_UNDER); }
    if (l->wing) { bolt(o, v, PIECE_WING + l->wing - 1, now, l->wing == 8 ? 0 : rear_lid, c & CARBON_WING ? WITH_CARBON : 0); o->skip |= BIT(TAG_WING); }
    if (l->hood && !plain && FITS(HOOD)) { const int n = o->n; bolt(o, v, PIECE_HOOD + l->hood, now, TAG_HOOD, c & CARBON_HOOD ? WITH_CARBON : 0); if (o->n > n) { o->skip |= BIT(TAG_HOOD); o->b[n].stripes = 1; } }
    if (l->scoop && !mirror && !big) bolt(o, v, PIECE_SCOOP, now, CAR_OPEN[v].rear_engine ? rear_lid : TAG_HOOD, c & CARBON_SCOOP ? WITH_CARBON : 0);
    if ((l->trunk || (c & CARBON_TRUNK && CAR_OPEN[v].back == 1)) && CAR_OPEN[v].back) bolt(o, v, PIECE_TRUNK, now, CAR_OPEN[v].back == 2 ? TAG_TRUNK : 0, (c & CARBON_TRUNK ? WITH_CARBON : 0) | (CAR_OPEN[v].back == 1 ? OVER : 0));
    o->bare = (c & CARBON_HOOD ? BIT(TAG_HOOD) : 0) | (c & CARBON_TRUNK ? BIT(TAG_TRUNK) : 0); const bool fenders = kit == 2 && !(c & CARBON_KIT);
    if (l->decal >= DECAL_PICTURE) {         /* a picture: over the body, the fenders and whichever hood it has, but not over carbon fibre */
        if (!mirror && !big && plain) bolt(o, v, PIECE_GRAPHICFAR + (fenders ? 1 + l->style % 5 : 0), now, 0, OVER | 4 | PICTURE);
        else if (!mirror && !big) { bolt(o, v, PIECE_GRAPHIC, now, 0, OVER | 4 | PICTURE); if (fenders) bolt(o, v, PIECE_GRAPHIC + 1 + l->style % 5, now, 0, OVER | 4 | PICTURE); if (o->skip & BIT(TAG_HOOD) && !(c & CARBON_HOOD)) bolt(o, v, PIECE_GRAPHIC + 5 + l->hood, now, TAG_HOOD, OVER | 4 | PICTURE); }
    } else if (l->decal && !mirror) bolt(o, v, PIECE_DECAL + l->decal - 1, now, 0, OVER | 4);
    if (l->decal > 1 && l->decal < DECAL_PICTURE && fenders && !mirror) bolt(o, v, PIECE_DECAL + 3 + l->style % 5 * 2 + l->decal - 2, now, 0, OVER | 4);        /* and over its fenders */
    if (c & CARBON_HOOD && !(o->skip & BIT(TAG_HOOD))) o->carbon |= BIT(TAG_HOOD);
    if (c & CARBON_TRUNK && rear_lid) o->carbon |= BIT(TAG_TRUNK);
    if (o->carbon) o->mats |= BIT(3);
    if (mirror || big) return;
    if (l->roof) bolt(o, v, PIECE_ROOF + l->roof - 1, now, 0, (c & CARBON_SCOOP ? WITH_CARBON : 0) | (l->roof > 3 ? OVER | ATOP : 0));
    if (!tiny) return;
    if (l->mirror && !(d->open & OPEN_DOORS)) { bolt(o, v, PIECE_MIRROR + l->mirror - 1, now, 0, c & CARBON_MIRROR ? WITH_CARBON : 0); o->skip |= BIT(TAG_MIRROR); }
    /* these take the place of the lamps it came with, which lie on the very same spot */
    int had = o->n; if ((l->head || l->head_col.a) && nose) bolt(o, v, PIECE_HEAD + (l->head ? l->head - 1 : 0), now, 0, OVER); if (o->n > had || !nose) o->skip |= BIT(TAG_HEAD);
    had = o->n; if (l->tail && rump) bolt(o, v, PIECE_TAIL + l->tail - 1, now, 0, OVER); if (o->n > had || !rump) o->skip |= BIT(TAG_TAIL);
    if (l->exhaust || rear >= 0) { if (rump || l->exhaust > 4) bolt(o, v, PIECE_EXHAUST + l->exhaust, now, 0, 0); o->skip |= BIT(TAG_EXHAUST); }
    if (l->visor && !(d->open & OPEN_DOORS)) bolt(o, v, PIECE_VISOR + l->visor - 1, now, 0, 0);
    if (!d->open || !o->near) return;
    /* what shows when something is open */
    if (d->open & OPEN_DOORS) { bolt(o, v, PIECE_SHOW + SHOW_CABIN, now, 0, 0); bolt(o, v, PIECE_SHOW + SHOW_DOORS, now, 0, 0); bolt(o, v, PIECE_MIRROR + (l->mirror ? l->mirror - 1 : 0), now, 0, c & CARBON_MIRROR ? WITH_CARBON : 0); o->skip |= BIT(TAG_SIDE) | BIT(TAG_MIRROR); o->open |= BIT(TAG_LEFT) | BIT(TAG_RIGHT); }
    if (d->open & (OPEN_HOOD | OPEN_TRUNK)) bolt(o, v, PIECE_SHOW + SHOW_LINER, now, 0, 0);
    if (d->open & OPEN_HOOD) { bolt(o, v, PIECE_SHOW + SHOW_FRONT, now, 0, 0); o->open |= BIT(TAG_HOOD); }
    if (d->open & OPEN_TRUNK) { bolt(o, v, PIECE_SHOW + SHOW_REAR, now, 0, 0); o->open |= BIT(TAG_TRUNK); }
    if (d->open & (CAR_OPEN[v].rear_engine ? OPEN_TRUNK : OPEN_HOOD)) bolt(o, v, PIECE_SHOW + SHOW_ENGINE, now, 0, 0);
    if (l->stereo && d->open & (CAR_OPEN[v].rear_engine ? OPEN_HOOD : OPEN_TRUNK)) bolt(o, v, PIECE_SHOW + SHOW_STEREO + l->stereo - 1, now, 0, 0);
}

/* the two strongest street lights over the player's car; worked out once a frame */
/* a crash makes a car shorter: its body's axes and where they start */
static void crushed(const drawcar_t *d, const chunk_t *m, frame_t *q, float *at)
{
    if (d->crush_front + d->crush_rear <= 0) return;
    const float n = m->hi[2], t = -m->lo[2], shorter = 1 - (n * d->crush_front + t * d->crush_rear) / (n + t), go = n * (1 - d->crush_front - shorter);
    for (int i = 0; i < 3; i++) { at[i] += q->f[i] * go; q->f[i] *= shorter; }
}
/* where a car's lamps are, the right one and the left one, however it leans, dives or stands on its hydraulics */
static void lamps_at(const drawcar_t *d, bool rear, float out[2][3])
{
    frame_t q; frame(&q, d->h, d->pitch + d->tpitch, d->roll + d->troll); float at[3] = { d->x, d->y + d->lift, d->z }; crushed(d, &cars_pack.chunk[d->veh * MODELS], &q, at); const float *l = CAR_LAMPS[d->veh][rear];
    for (int s = 0; s < 2; s++) for (int i = 0; i < 3; i++) out[s][i] = at[i] + q.l[i] * (s ? l[0] : -l[0]) + q.u[i] * l[1] + q.f[i] * l[2];
}

static T3DVec3 lamp_dir[2]; static uint8_t lamp_col[2][4];
static void find_lamps(const drawcar_t *d, const int *vis, int nvis)
{
    float w[2] = { 0, 0 };
    for (int s = 0; s < 2; s++) { lamp_dir[s] = (T3DVec3){ { 0, 1, 0 } }; memset(lamp_col[s], 0, 4); }
    for (int i = 0; i < nvis; i++) {
        const chunk_t *c = &city.p.chunk[vis[i]];
        if (d->x < c->lo[0] - 14 || d->x > c->hi[0] + 14 || d->z < c->lo[2] - 14 || d->z > c->hi[2] + 14) continue;
        for (int k = c->glow; k < c->glow + c->nglow; k++) {
            const glow_t *g = &city.glow[k];
            if (g->kind > 1) continue;
            float dx = g->x - d->x, dy = g->y - d->y - 0.8f, dz = g->z - d->z, d2 = dx * dx + dy * dy + dz * dz, p = 1.0f / (1.0f + d2 * 0.011f);
            p *= p;
            int s = p > w[0] ? 0 : p > w[1] ? 1 : -1;
            if (s < 0) continue;
            if (s == 0) { w[1] = w[0]; lamp_dir[1] = lamp_dir[0]; memcpy(lamp_col[1], lamp_col[0], 4); }
            w[s] = p; lamp_dir[s] = (T3DVec3){ { dx, dy, dz } };
            float q = p * 2.3f; if (q > 1) q = 1;
            lamp_col[s][0] = g->r * q; lamp_col[s][1] = g->g * q; lamp_col[s][2] = g->b * q;
        }
    }
    for (int s = 0; s < 2; s++) t3d_vec3_norm(&lamp_dir[s]);
}

static void light_car(bool player)
{
    static const T3DVec3 UP = { { 0, 1, 0 } };
    t3d_light_set_ambient((uint8_t[]){ 78, 80, 112, 255 });
    if (player) for (int s = 0; s < 2; s++) t3d_light_set_directional(s, lamp_col[s], &lamp_dir[s]);
    else t3d_light_set_directional(0, (uint8_t[]){ 170, 140, 110, 0 }, &UP);
    t3d_light_set_count(player ? 2 : 1);
}

/* a lid or a door on its hinge. at: where the car's own origin is, a: which way it points */
static T3DMat4FP *lid_matrix(const drawcar_t *d, int tag, const float *at, const frame_t *a)
{
    const typeof(CAR_OPEN[0]) *o = &CAR_OPEN[d->veh]; const float how = d->opened[tag == TAG_HOOD ? 1 : tag == TAG_TRUNK ? 2 : 0], side = tag == TAG_RIGHT ? -1 : 1; float h[3] = { 0 }, angle; bool up = true;
    if (tag == TAG_HOOD) { h[1] = o->hood[0]; h[2] = o->hood[1]; angle = -.95f * how; } else if (tag == TAG_TRUNK) { h[1] = o->trunk[0]; h[2] = o->trunk[1]; angle = (o->back ? 1.2f : 1.1f) * how; }
    else { h[0] = o->door[0] * side; h[1] = o->door[1]; h[2] = o->door[2]; up = o->up; angle = up ? how : -1.05f * how * side; }
    const float s = sinf(angle), c = cosf(angle); frame_t q = *a; float p[3];
    for (int i = 0; i < 3; i++) {
        if (up) { q.u[i] = a->u[i] * c + a->f[i] * s; q.f[i] = a->f[i] * c - a->u[i] * s; } else { q.l[i] = a->l[i] * c - a->f[i] * s; q.f[i] = a->f[i] * c + a->l[i] * s; }
        p[i] = at[i] + a->l[i] * h[0] + a->u[i] * h[1] + a->f[i] * h[2] - q.l[i] * h[0] - q.u[i] * h[1] - q.f[i] * h[2];
    }
    return car_matrix(p[0], p[1], p[2], &q, 1, 1, NULL);
}

#define DRESSED(l) ((l)->kit || (l)->hood || (l)->wing || (l)->front || (l)->decal)
static void draw_cars(const drawcar_t *cars, int n, float cx, float cz, bool mirror)
{
    uint32_t cull = mirror ? T3D_FLAG_CULL_FRONT : T3D_FLAG_CULL_BACK;
    static bool sparse; if (detail < .5f) sparse = true; else if (detail > .8f) sparse = false;          /* when time is short, a reflection is that of the car without its parts */
    bool on[MAX_CARS], plain[MAX_CARS], fitted[MAX_CARS], tiny[MAX_CARS], behind[MAX_CARS]; uint8_t rimmed[MAX_CARS]; float dist[MAX_CARS], fwd[MAX_CARS], aside[MAX_CARS]; color_t paint[MAX_CARS]; int nwheel[MAX_CARS]; unsigned mats = 7;
    /* In a pack of dressed-up cars the nearest two are drawn as ever. The others count as further off than they are, the more so the more cars are nearer */
    float seems[MAX_CARS]; int pack[8], packed = 0;
    for (int k = 0; k < n; k++) {
        const drawcar_t *d = &cars[k]; const float dx = d->x - cx, dz = d->z - cz; dist[k] = seems[k] = sqrtf(dx * dx + dz * dz); if (d->player || d->keep || d->far || dist[k] > 60 || !DRESSED(d->look)) continue;
        int i = packed < 8 ? packed++ : 8; for (; i > 0 && dist[pack[i - 1]] > dist[k]; i--) if (i < 8) pack[i] = pack[i - 1]; if (i < 8) pack[i] = k;
    }
    for (int i = 2; i < packed; i++) seems[pack[i]] *= 1 + .35f * (i - 1);
    for (int k = 0; k < n; k++) {
        const drawcar_t *d = &cars[k];
        const float dx = d->x - cx, dz = d->z - cz;
        T3DVec3 c = { { (d->x - sx) * UNITS, (mirror ? 2 * under[k].y - d->y - 0.7f : d->y + 0.7f) * UNITS, (d->z - sz) * UNITS } };
        on[k] = !d->fowl && !(mirror && d->rig) && dist[k] < (!mirror ? 230 : d->player || d->keep ? 60 : 63 * detail - 25) && t3d_frustum_vs_sphere(&vp.viewFrustum, &c, 3.0f * UNITS);
        if (!d->player && !d->keep && !mirror && dist[k] < 2.7f && fabsf(d->y + .8f - eye_y) < 1.7f) on[k] = false;       /* the camera is inside it */
        if (!on[k]) continue;
        const bool close = d->player || d->keep; const look_t *worn = d->look;
        plain[k] = d->far || mirror || seems[k] > (close ? 45 : 5 + 14 * detail); fitted[k] = !d->far && seems[k] < (mirror ? (sparse ? 0 : 20) : close ? 45 : 25 + 20 * detail);
        kitted_t *o = &kitted[k]; o->n = 0; o->skip = o->carbon = o->open = 0; o->mats = 7; (void)worn;
        o->near = plain[k] ? NULL : car_piece(d->veh, PIECE_NEAR, close); if (!o->near) plain[k] = true;
        /* from right behind a car nobody sees its front bumper, nor its rear one from right in front */
        fwd[k] = -(dx * sinf(d->h) + dz * cosf(d->h)); aside[k] = dx * cosf(d->h) - dz * sinf(d->h); const bool level = fabsf(aside[k]) < .95f && !d->open && d->y < under[k].y + .3f;
        if (fitted[k]) { fit_out(o, d, close, !plain[k] && seems[k] < (close ? 30 : 6 + 9 * detail), mirror, !close && !mirror && seems[k] > 11 + 16 * detail, !(level && fwd[k] < -3), !(level && fwd[k] > 3)); mats |= o->mats; }
        /* and far down the road it is one small thing, without passes and wheels of its own */
        if ((tiny[k] = !close && !d->rig && !d->open && d->crush_front + d->crush_rear <= 0 && (dist[k] > (mirror ? 22 : 30 + 26 * detail) || (dist[k] > 28 && seems[k] > 60)))) { fitted[k] = false; o->mats = 1; o->n = 0; }
        rimmed[k] = tiny[k] || (mirror && sparse) ? 0 : worn->rim && !d->far && (close || seems[k] < 7 + 16 * detail) ? worn->rim : 0;
        if (rimmed[k]) mats |= BIT(rimmed[k] < 5 ? 5 : 6);
        paint[k] = shown_paint(d->look, dx, dz, d->h);
        const ground_t *g = mirror ? &under[k] : NULL; frame_t b, q; frame(&b, d->h, d->tpitch, d->troll); frame(&q, d->h, d->pitch + d->tpitch, d->roll + d->troll);
        #define FLIP(px, py, pz) (g ? 2 * (g->y + g->gx * ((px) - d->x) + g->gz * ((pz) - d->z)) - (py) : (py))
        /* the axles, half the track, the wheel's size and whether there is only one behind come with the model */
        const chunk_t *m = &cars_pack.chunk[d->veh * MODELS]; float at0[3] = { d->x, d->y + d->lift, d->z };
        crushed(d, m, &q, at0);
        body_mat[k] = car_matrix(at0[0], FLIP(at0[0], at0[1], at0[2]), at0[2], &q, 1, 1, g); const look_t *l = d->look;
        float rad = m->glow * .001f, wide = 1 + .28f * l->wide + (rad > .37f ? .25f : 0), track = m->org[2] + (l->kit == 2 ? .075f : 0);
        nwheel[k] = m->nglow ? 3 : 4;
        if ((behind[k] = !mirror && !d->open && d->crush_front + d->crush_rear <= 0)) {       /* the camera as the car sees it */
            const float v[3] = { cx - at0[0], eye_y - at0[1], cz - at0[2] }; float x = 0, y = 0, z = 0; for (int i = 0; i < 3; i++) { x += v[i] * q.l[i]; y += v[i] * q.u[i]; z += v[i] * q.f[i]; }
            const float back = BEHIND_Z - z; behind[k] = back > 0 && back < 60 && fabsf(x) < BEHIND_X + BEHIND_MORE * back && y > BEHIND_LOW && y < BEHIND_HIGH + .3f * back;
        }
        for (int t = TAG_HOOD; t <= TAG_RIGHT; t++) if (kitted[k].open & BIT(t)) kitted[k].lid[t] = lid_matrix(d, t, at0, &q);
        for (int w = 0; w < 4; w++) {
            wheel_mat[k][w] = NULL;
            if (tiny[k] || dist[k] > (mirror ? 14 : 20 + 40 * detail) || w >= nwheel[k]) continue;
            /* and the wheels at the far end are behind the body, but for one that is steered or stands out on the side one looks along */
            if (!d->open && nwheel[k] == 4 && (w < 2 ? fwd[k] < -3 : fwd[k] > 3) && -aside[k] * (w & 1 ? -1 : 1) < .5f && fabsf(d->camber) < .05f && fabsf(d->roll) < .12f && d->lift < .06f && d->y < under[k].y + .3f) continue;
            float side = w & 1 ? -1 : 1, o = m->org[w >> 1], in = nwheel[k] == 3 && w == 2 ? -.1f * wide : track;
            /* steered, then rolled; the ones on the right are turned round */
            float a = (w < 2 ? d->steer : 0) + (side < 0 ? 3.14159f : 0), sp = (w < 2 ? d->spin_f : d->spin_r) * side, sa = sinf(a), ca = cosf(a), ss = sinf(sp), cs = cosf(sp), at[3];
            const float lean = nwheel[k] == 3 && w == 2 ? 0 : d->camber;
            for (int i = 0; i < 3; i++) {
                float f = b.f[i] * ca + b.l[i] * sa, l0 = b.l[i] * ca - b.f[i] * sa, u0 = b.u[i] - l0 * lean; q.l[i] = l0 + b.u[i] * lean; q.f[i] = f * cs - u0 * ss; q.u[i] = u0 * cs + f * ss;
                at[i] = (&d->x)[i] + b.f[i] * o + b.l[i] * in * side + b.u[i] * rad;
            }
            wheel_mat[k][w] = car_matrix(at[0], FLIP(at[0], at[1], at[2]), at[2], &q, wide, rad / .31f, g);
        }
    }
    /* the dyno under one of them: its frame, and two rollers that turn */
    T3DMat4FP *rig_mat[3] = { NULL };
    for (int k = 0; k < n && !mirror; k++) if (cars[k].rig) {
        const drawcar_t *d = &cars[k]; const float o = cars_pack.chunk[d->veh * MODELS].org[1], s = sinf(d->h), c = cosf(d->h), y = under[k].y; frame_t f; frame(&f, d->h, 0, 0);
        rig_mat[0] = car_matrix(d->x + s * o, y, d->z + c * o, &f, 1, 1, NULL); frame(&f, d->h, d->drum, 0);
        for (int r = 0; r < 2; r++) { float a = o + (r ? .22f : -.22f); rig_mat[r + 1] = car_matrix(d->x + s * a, y - .01f, d->z + c * a, &f, 1, 1, NULL); }
    }
    static float turned; static bool stands; if (!mirror) for (int k = 0; k < n; k++) if (cars[k].player) { stands = cars[k].spin_r == turned; turned = cars[k].spin_r; }        /* the player's: then there is time to look at it, and to draw it */
    static const uint8_t PASS[] = { M_PAINT, M_WINDOW, M_PARTS, M_CARBON, M_LAMPS, M_RIMSA, M_RIMSB, MAT_GRAPHIC };
    const color_t WHITE = RGBA32(255, 255, 255, 255); int lit = -1;
    #define PRIM(c) (t3d_tri_sync(), rdpq_sync_pipe(), rdpq_set_prim_color(c))
    for (int p = 0; p < 8; p++) {
        const int m = PASS[p], face = m == M_CARBON ? M_PAINT : m; if (!(mats >> p & 1)) continue;        /* carbon fibre: faces that would be painted, in another skin */
        const bool shiny = m == M_PAINT || m == M_WINDOW;
        if (shiny) t3d_state_set_vertex_fx(T3D_VERTEX_FX_SPHERICAL_UV, 32, 32);
        bool first = true; int slid = 0, shown = 0;
        for (int k = 0; k < n; k++) {
            if (!on[k] || !body_mat[k]) continue;
            const drawcar_t *d = &cars[k]; const look_t *l = d->look; const kitted_t *o = &kitted[k]; const int rim_pass = !rimmed[k] ? 2 : rimmed[k] < 5 ? 5 : 6;
            if (!(o->mats >> p & 1) && rim_pass != p) continue;
            if (tiny[k] && p) continue;
            float scroll = (d->x + d->z) * 1.1f + d->h * 14.0f + 3200.0f;
            if (first) car_material(m, paint[k], cull);
            const color_t tone = m == M_PAINT ? paint[k] : m == M_WINDOW ? l->tint : m == M_LAMPS && l->head_col.a ? l->head_col : m == MAT_GRAPHIC ? l->decal_col : WHITE;
            rdpq_set_prim_color(tone);
            if (m == MAT_GRAPHIC) { if (l->decal != shown) { rdpq_sync_tile(); rdpq_sync_load(); texture(decal_sheet(shown = l->decal), false); } rdpq_set_env_color(decal_edge(l->decal_col, l->decal)); }
            if (shiny && (d->player || slid)) { int s = d->player ? (int)scroll & 31 : 0; slid = s; rdpq_set_tile_size(TILE0, s, 0, s + 32, 32); }        /* slides the reflections along the body */
            if (lit != d->player || (m == MAT_GRAPHIC && first)) { lit = d->player; light_car(lit); if (m == MAT_GRAPHIC) t3d_light_set_ambient((uint8_t[]){ 142, 142, 168, 255 }); }       /* foil mirrors nothing, so it gets more light */
            first = false;
            from_behind = behind[k];
            if (tiny[k]) { t3d_matrix_set(body_mat[k], true); model_mesh(MODEL_TINY + d->veh, M_PAINT, ~0u); }
            else if (o->mats >> p & 1) for (int g = 0; g <= TAG_RIGHT; g++) {         /* the body, then whatever is open, each where its hinge has taken it */
                if (g && !(o->open & BIT(g))) continue;
                const unsigned all = g ? BIT(g) : ~o->open, moves = g == TAG_TRUNK && CAR_OPEN[d->veh].back == 0 ? BIT(TAG_WING) : 0, own = ((o->open & BIT(TAG_TRUNK) && !g && CAR_OPEN[d->veh].back == 0 ? all & ~BIT(TAG_WING) : all) | moves) & ~o->skip;
                t3d_matrix_set(g ? o->lid[g] : body_mat[k], true);
                const unsigned want = m == M_CARBON ? own & o->carbon : m == M_PAINT ? own & ~o->carbon : own;
                if (m == M_PARTS) t3d_state_set_depth_offset(o->near ? -24 : -12);
                if (want && m != M_LAMPS && m != MAT_GRAPHIC) { if (o->near) piece_mesh(o->near, face, want); else if (!g) model_mesh(d->veh * MODELS + MODEL_FAR, face, want); }
                if (m == M_PARTS) t3d_state_set_depth_offset(0);
                for (int i = 0; i < o->n; i++) {
                    const bolt_t *b = &o->b[i]; if (!(b->mats >> p & 1)) continue; const bool decal = b->how & 4; if (face == M_PAINT && !decal && (b->how & WITH_CARBON) != (m == M_CARBON) && !b->stripes) continue;
                    const unsigned tags = b->tag ? BIT(b->tag) & all ? ~0u : 0 : all & (decal ? ~(o->skip & (BIT(TAG_HOOD) | BIT(TAG_UNDER)) | o->bare) : ~0u); if (!tags) continue;
                    if (decal && m != (b->how & PICTURE ? MAT_GRAPHIC : M_PAINT)) continue;
                    if (b->how & OVER) t3d_state_set_depth_offset(b->how & ATOP ? (m == M_PARTS ? -56 : -72) : m == M_LAMPS ? -20 : m == MAT_GRAPHIC ? -11 : -12); else if (m == M_PARTS) t3d_state_set_depth_offset(b->stripes ? -16 : -6);          /* a hood's slots, over any decal */
                    if (decal && !(b->how & PICTURE)) PRIM(l->decal_col);
                    if (face != M_PAINT || decal || !(b->how & WITH_CARBON) == (m == M_PAINT)) piece_mesh(b->p, face, tags);
                    if (b->stripes && l->decal == 1 && m == M_PAINT && !(b->how & WITH_CARBON)) { PRIM(l->decal_col); piece_mesh(b->p, MAT_STRIPE, tags); PRIM(tone); }
                    else if (b->stripes && (l->decal != 1 || b->how & WITH_CARBON) && !(b->how & WITH_CARBON) == (m == M_PAINT) && face == M_PAINT) piece_mesh(b->p, MAT_STRIPE, tags);
                    if (decal && !(b->how & PICTURE)) PRIM(tone);
                    if (b->how & OVER || m == M_PARTS) { t3d_tri_sync(); t3d_state_set_depth_offset(0); }
                }
            }
            from_behind = false;
            if (rim_pass == p) {
                PRIM(l->rims); const int wheel = !rimmed[k] && !d->player && !d->keep && seems[k] > 6 + 14 * detail ? MODEL_ROUGH : mirror && sparse ? MODEL_ROUGH : MODEL_WHEEL + rimmed[k] + (d->player && stands && !mirror ? 9 : 0);
                for (int w = 0; w < nwheel[k]; w++) if (wheel_mat[k][w]) { t3d_matrix_set(wheel_mat[k][w], true); model_mesh(wheel, m, ~0u); }
            }
            if (m == M_PARTS) {
                t3d_tri_sync(); rdpq_sync_pipe();
                if (d->rig && !mirror && rig_mat[0]) {
                    rdpq_set_prim_color(WHITE); t3d_matrix_set(rig_mat[0], true); model_mesh(MODEL_RIG, M_PARTS, ~0u);
                    for (int r = 1; r < 3; r++) if (rig_mat[r]) { t3d_matrix_set(rig_mat[r], true); model_mesh(MODEL_DRUM, M_PARTS, ~0u); }
                }
            }
            t3d_tri_sync(); rdpq_sync_pipe();
        }
        if (shiny) { t3d_tri_sync(); t3d_state_set_vertex_fx(T3D_VERTEX_FX_NONE, 0, 0); }
        if (m == MAT_GRAPHIC) light_car(false);
    }
}

/* giant cockerels where cars should be, hopping along as fast as those */
static T3DVertPacked *hen;
static void draw_fowl(const drawcar_t *cars, int n, const camera_t *cam)
{
    bool any = false;
    for (int k = 0; k < n; k++) if (cars[k].fowl) {
        const drawcar_t *d = &cars[k]; const float dx = d->x - cam->x, dz = d->z - cam->z, step = d->spin_r * .35f, hop = fabsf(sinf(step)); const T3DVec3 at = { { (d->x - sx) * UNITS, (d->y + 1.5f) * UNITS, (d->z - sz) * UNITS } };
        if (dx * dx + dz * dz > 140 * 140 || !t3d_frustum_vs_sphere(&vp.viewFrustum, &at, 2.5f * UNITS)) continue;
        if (!hen) {
            hen = malloc_uncached(sizeof *hen * 2 * ROOSTER_QUADS);
            for (int q = 0; q < ROOSTER_QUADS; q++) for (int i = 0; i < 2; i++) {
                T3DVertPacked v = { .rgbaA = ROOSTER[q].c, .rgbaB = ROOSTER[q].c }; for (int a = 0; a < 3; a++) { v.posA[a] = ROOSTER[q].v[i * 2][a]; v.posB[a] = ROOSTER[q].v[i * 2 + 1][a]; } hen[q * 2 + i] = v;
            }
        }
        frame_t f; frame(&f, d->h, d->pitch + d->tpitch + .10f * cosf(step * 2), d->roll + d->troll + .13f * sinf(step)); T3DMat4FP *m = car_matrix(d->x, d->y + .45f * hop, d->z, &f, .19f, .19f, NULL); if (!m) break;         /* three metres tall */
        if (!any) { any = true; cmds_run(mat_on[M_FLAT][0]); }
        t3d_matrix_set(m, true); for (int q = 0; q < ROOSTER_QUADS; q += 16) { const int c = ROOSTER_QUADS - q > 16 ? 16 : ROOSTER_QUADS - q; t3d_vert_load(hen + q * 2, 0, c * 4); t3d_quad_draw_unindexed(0, c); }
        t3d_tri_sync();
    }
}

/* the people at the pits. Their models are made when they are first seen, one for each pose in each team's colours */
#define CREW_SCALE .25f
const color_t TEAM_COLOR[4] = { { 255, 206, 70, 255 }, { 90, 220, 255, 255 }, { 255, 90, 190, 255 }, { 120, 235, 130, 255 } };
static const person_t *people; static int npeople;
void render_crew(const person_t *p, int n) { people = p; npeople = n; }
static void draw_crew(const camera_t *cam)
{
    static T3DVertPacked *made[4][CREW_POSES]; bool any = false;
    for (int k = 0; k < npeople; k++) {
        const person_t *p = &people[k]; const float dx = p->x - cam->x, dz = p->z - cam->z; const T3DVec3 at = { { (p->x - sx) * UNITS, (p->y + 1) * UNITS, (p->z - sz) * UNITS } };
        if (dx * dx + dz * dz > 75 * 75 || !t3d_frustum_vs_sphere(&vp.viewFrustum, &at, 1.7f * UNITS)) continue;
        const int first = CREW_AT[p->pose], n = CREW_AT[p->pose + 1] - first; T3DVertPacked **m = &made[p->team & 3][p->pose];
        if (!*m) {
            const color_t t = TEAM_COLOR[p->team & 3]; if (!(*m = malloc_uncached(sizeof **m * 2 * n))) return;
            for (int q = 0; q < n; q++) for (int i = 0; i < 2; i++) {
                uint32_t c = CREW[first + q].c; if ((c & 255) < 255) { const int b = c & 255; c = (uint32_t)(t.r * b / 200) << 24 | (t.g * b / 200) << 16 | (t.b * b / 200) << 8 | 255; }
                T3DVertPacked v = { .rgbaA = c, .rgbaB = c }; for (int a = 0; a < 3; a++) { v.posA[a] = CREW[first + q].v[i * 2][a]; v.posB[a] = CREW[first + q].v[i * 2 + 1][a]; } (*m)[q * 2 + i] = v;
            }
        }
        frame_t f; frame(&f, p->h, p->lean, 0); T3DMat4FP *o = car_matrix(p->x, p->y, p->z, &f, CREW_SCALE, CREW_SCALE, NULL); if (!o) break;
        if (!any) { any = true; cmds_run(mat_on[M_FLAT][0]); }
        t3d_matrix_set(o, true); for (int q = 0; q < n; q += 16) { const int c = n - q > 16 ? 16 : n - q; t3d_vert_load(*m + q * 2, 0, c * 4); t3d_quad_draw_unindexed(0, c); }
        t3d_tri_sync();
    }
}

/* ---------------------------------------------------------------- sky */
static void sky(float yaw, float hy, float focal)
{
    const float top[4] = { 0.018f, 0.020f, 0.085f, 1 }, hor[4] = { 0.20f, 0.12f, 0.30f, 1 }, low[4] = { 0.03f, 0.025f, 0.07f, 1 };
    rdpq_sync_pipe();
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    rdpq_mode_dithering(DITHER_BAYER_NONE);
    float y[4] = { hy - 210, hy, hy, hy + 170 };
    const float *c[4] = { top, hor, hor, low };
    for (int b = 0; b < 2; b++) {
        float v[4][6];
        for (int k = 0; k < 4; k++) { v[k][0] = k & 1 ? 320 : 0; v[k][1] = y[b * 2 + (k >> 1)]; memcpy(&v[k][2], c[b * 2 + (k >> 1)], 16); }
        rdpq_triangle(&TRIFMT_SHADE, v[0], v[1], v[2]);
        rdpq_triangle(&TRIFMT_SHADE, v[1], v[3], v[2]);
    }
    if (hy < -10 || hy > 250) { rdpq_set_mode_fill(hy < 0 ? RGBA32(8, 6, 18, 255) : RGBA32(5, 5, 22, 255)); rdpq_fill_rectangle(0, 0, 320, 240); return; }
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER1((TEX0, 0, PRIM, 0), (0, 0, 0, TEX0)));
    rdpq_mode_alphacompare(128);
    /* eight panels round the horizon */
    float w = 2 * 3.14159265f / 8, sc = focal * w / 128.0f;
    for (int k = 0; k < 8; k++) {
        float a = k * w - yaw;
        while (a > 3.14159265f) a -= 6.2831853f;
        while (a < -3.14159265f) a += 6.2831853f;
        float x = 160 + a * focal;
        if (x > 320 + web_margin() || x + 128 * sc < -web_margin()) continue;
        rdpq_set_prim_color(RGBA32(215, 205, 235, 255));
        rdpq_sprite_blit(spr_skyline, x, hy - 32 * 1.5f, &(rdpq_blitparms_t){ .s0 = (k & 1) * 128, .width = 128, .scale_x = sc * 1.004f, .scale_y = 1.5f });
        rdpq_set_prim_color(RGBA32(110, 104, 140, 255));
        rdpq_sprite_blit(spr_skyline, x, hy, &(rdpq_blitparms_t){ .s0 = (k & 1) * 128, .width = 128, .scale_x = sc * 1.004f, .scale_y = 1.9f, .flip_y = true });
    }
}

/* ---------------------------------------------------------------- the frame */
static int bucket[NUM_MATS][MAX_VIS], nbucket[NUM_MATS];
static uint16_t bmesh[NUM_MATS][MAX_VIS];

static const float (*sight)[2]; static int nsight;
void render_sight(const float (*xz)[2], int n) { sight = xz; nsight = n; }
/* how far to draw: everything, what is mirrored in the road, and the small things. The fog closes in with it */
static bool title_view; void render_title(bool on) { title_view = on; }
static float reach = FAR_M, reach_wet = MIRROR_M, reach_small = DETAIL_M;
void render_reach(float all, float mirrored, float small) { reach = all; reach_wet = mirrored; reach_small = small; }
/* A film's black bars, above and below. The camera leaves out what is behind them, and they are painted over the rest.
   Not with the scissor: the film was what stopped a real console, and a scissor around the picture was all that only the film had. */
static int bars;
void render_bars(int lines) { bars = lines; }
static struct { float amount; } rain;
void render_rain(float amount) { rain.amount = amount; }

/* the chunks that can be seen from there */
static const uint32_t *seen_from(float x, float y, float z)
{
    if (city.above && city_aloft(x, y, z)) { const int w = (city.cw + 1) / 2; return city.above + (CLAMP((int)((z - streets.z0) / 48.0f), 0, (city.ch + 1) / 2 - 1) * w + CLAMP((int)((x - streets.x0) / 48.0f), 0, w - 1)) * city.nw; }
    const int rows = streets.floors ? city.ch / DRIFT_LEVELS : city.ch, up = streets.floors ? rows * (int)(city_floor(y) / DRIFT_STOREY) : 0;          /* the garage has a table a floor */
    const int cx = CLAMP((int)((x - streets.x0) / 24.0f), 0, city.cw - 1), cz = CLAMP((int)((z - streets.z0) / 24.0f), 0, rows - 1);
    return city.see + ((up + cz) * city.cw + cx) * city.nw;
}

static void city_pass(const uint8_t *order, int n, cmds_t (*mats)[2], T3DMat4FP *mat)
{
    int mode = -1;
    for (int o = 0; o < n; o++) {
        int m = order[o];
        if (!nbucket[m] || !mats[m][0]) continue;
        cmds_run(mats[m][MODE_OF(m) == mode]); mode = MODE_OF(m); int w = -1;
        for (int k = 0; k < nbucket[m]; k++) {
            if (DEF[m].kind == K_ROAD && wet[bucket[m][k]] != w) { w = wet[bucket[m][k]]; t3d_tri_sync(); rdpq_sync_pipe(); rdpq_set_prim_color(RGBA32(0, 0, 0, w)); }
            t3d_matrix_set(&mat[bucket[m][k]], true);
            rspq_block_run(city.p.block[bmesh[m][k]]);
        }
        rstats.meshes += nbucket[m];
    }
}

static bool in_view(const chunk_t *c, bool mirror)
{
    T3DVec3 lo = { { (c->lo[0] - sx) * UNITS, (mirror ? c->flip[2] : c->lo[1]) * UNITS, (c->lo[2] - sz) * UNITS } };
    T3DVec3 hi = { { (c->hi[0] - sx) * UNITS, (mirror ? c->flip[3] : c->hi[1]) * UNITS, (c->hi[2] - sz) * UNITS } };
    return t3d_frustum_vs_aabb(&vp.viewFrustum, &lo, &hi);
}

/* Of a chunk in view, the meshes that are not: beside the picture, or with nothing but their backs to the camera. e: the camera, in the numbers of the chunk's vertices */
static inline bool turned_away(const side_t *s, const int *e, bool mirror)
{
    if (s->any || e[0] >= s->out[0] || e[0] < s->out[1] || e[2] >= s->out[4] || e[2] < s->out[5]) return false;
    return mirror ? s->out[2] == 32767 && s->out[3] == -32768 : e[1] < s->out[2] && e[1] >= s->out[3];
}
static bool beside(const side_t *s, const float *off, const float *flip)       /* flip: the ground's slopes, for the mirrored one */
{
    float x = (s->lo[0] + s->hi[0]) * .5f, y = (s->lo[1] + s->hi[1]) * .5f, z = (s->lo[2] + s->hi[2]) * .5f; const float a = (s->hi[0] - s->lo[0]) * .5f, c = (s->hi[2] - s->lo[2]) * .5f; float b = (s->hi[1] - s->lo[1]) * .5f;
    if (flip) { y = off[1] - y + 2 * (flip[0] * x + flip[1] * z); b += 2 * (fabsf(flip[0]) * a + fabsf(flip[1]) * c); }
    x += off[0]; z += off[2];
    for (int k = 0; k < 6; k++) { const float *p = vp.viewFrustum.planes[k].v; if (p[0] * x + p[1] * y + p[2] * z + p[3] + fabsf(p[0]) * a + fabsf(p[1]) * b + fabsf(p[2]) * c < 0) return true; }
    return false;
}

/* Downtown as it looks from the highway: too far away for this world's numbers, so it stands nearer and is that much smaller. It is the
   world's last chunk, whose meshes are the towers sorted for each direction it can be seen from: no depths, and all else is drawn over it. */
static void draw_downtown(const camera_t *cam, float time)
{
    const float south = world_now == WORLD_AIRPORT ? 1436 : 0;       /* the airport lies north of it: AIR in tools/world_map.py */
    const float K = .30f; const chunk_t *c = &city.p.chunk[city.p.nchunk - 1]; T3DMat4FP *m = &mat_n[fb][city.p.nchunk - 1];
    float a = atan2f(cam->x - 20, cam->z + 40 - south) / 6.2831853f; const int side = (int)((a + 1) * 16) & 15;       /* CITY and SECTORS in tools/downtown.py */
    t3d_mat4fp_from_srt(m, (float[]){ K, K, K }, (float[]){ 0, 0, 0, 1 }, (float[]){ (cam->x + (c->org[0] - cam->x) * K - sx) * UNITS, cam->y * (1 - K) * UNITS, (cam->z + (c->org[2] - cam->z) * K - sz) * UNITS });
    cmds_run(mat_on[M_OFFICE][0]); rdpq_sync_pipe(); rdpq_mode_zbuf(false, false);
    t3d_state_set_drawflags(T3D_FLAG_SHADED | T3D_FLAG_NO_LIGHT | T3D_FLAG_TEXTURED | T3D_FLAG_CULL_BACK);
    t3d_matrix_set(m, true);
    for (int k = c->mesh; k < c->mesh + c->nmesh; k++) if (city.p.mesh[k].detail == side) rspq_block_run(city.p.block[k]);
    const int q0 = nquad;
    for (int k = c->glow; k < c->glow + c->nglow; k++) { const glow_t *g = &city.glow[k]; billboard(cam->x + (g->x - cam->x) * K, cam->y + (g->y - cam->y) * K, cam->z + (g->z - cam->z) * K, 1.6f, 1.6f, rgba(255, 50, 50, .5f + .4f * sinf(time * 2.2f + g->x)), 32); }
    quads_mode(spr_glow, false, 0); quads_flush(q0); quads_done();
}

/* The airport's airliner comes in low over the main runway, thinks better of it and climbs away again. The world's last chunk but one, about its own origin */
static void draw_airliner(const camera_t *cam, float time)
{
    const float x = fmodf(time, 48) * 82 - 1968, z = -110, y = 17 + x * x * 7e-5f; if (hypotf(x - cam->x, z - cam->z) > FAR_M + 20) return;
    const chunk_t *c = &city.p.chunk[city.p.nchunk - 2]; T3DMat4FP *m = &mat_n[fb][city.p.nchunk - 2]; const float up = atanf(x * 14e-5f) + .05f, s = sinf(up / 2), k = cosf(up / 2);
    t3d_mat4fp_from_srt(m, (float[]){ 1, 1, 1 }, (float[]){ 0, 0, s, k }, (float[]){ (x + c->org[0] * cosf(up) - sx) * UNITS, (y + c->org[0] * sinf(up)) * UNITS, (z + c->org[2] - sz) * UNITS });
    int now = -1; for (int q = c->mesh; q < c->mesh + c->nmesh; q++) { if (city.p.mesh[q].mat != now) { cmds_run(mat_on[now = city.p.mesh[q].mat][0]); t3d_matrix_set(m, true); } rspq_block_run(city.p.block[q]); }
    const int q0 = nquad;
    for (int q = c->glow; q < c->glow + c->nglow; q++) { const glow_t *g = &city.glow[q]; if (g->kind == 2 && fmodf(time, 1) > .2f) continue; billboard(x + g->x, y + g->y + g->x * sinf(up), z + g->z, g->size * .6f, g->size * .6f, rgba(g->r, g->g, g->b, .9f), 32); }
    quads_mode(spr_glow, true, 0); quads_flush(q0); quads_done();
}


/* The RSP's own queue holds 4 KB: when the RSP is behind, as it is while it works through the town, the CPU stands still at the next
   command. So a picture's commands go into lists as long as they need to be, and are handed over whole: the first when the town
   is in it, the second at the end. A display list cannot be recorded into a list, so render_aside() steps out for that. */
static rspq_queue_t *list[BUFFERS][2], *writing;
static void list_begin(int part) { rspq_queue_t **q = &list[fb][part]; if (*q) rspq_queue_clear(*q); else *q = rspq_queue_create(); rspq_queue_switch(writing = *q); }
static void list_send(void) { if (!job[fb].began) job[fb].began = get_ticks_us() | 1; rspq_queue_switch(NULL); rspq_queue_run(writing); rspq_flush(); writing = NULL; }
void render_aside(bool on) { if (writing) rspq_queue_switch(on ? NULL : writing); }

/* waits for a free picture and clears its depths */
static void frame_begin(void)
{
    uint32_t t0 = get_ticks_us();
    cur = display_get();
    rstats.wait_ms = (get_ticks_us() - t0) * 1e-3f; job[fb].to = cur; job[fb].began = 0;
    surface_t *zb = display_get_zbuf();
    rdpq_attach(cur, zb);
    list_begin(0);
    /* a plain RDP fill: rdpq_clear_z's RSP path leaves gaps in some emulators */
    rdpq_set_color_image(zb); rdpq_set_mode_fill(color_from_packed16(0xFFFC)); rdpq_fill_rectangle(0, 0, 320, 240); rdpq_set_color_image(cur);
}

void render_blank(void) { fb = (fb + 1) % BUFFERS; rstats = (rstats_t){ .detail = detail }; frame_begin(); rdpq_sync_pipe(); rdpq_set_mode_fill(RGBA32(0, 0, 0, 255)); rdpq_fill_rectangle(0, 0, 320, 240); }
void render_bars_draw(void) { if (!bars) return; rdpq_sync_pipe(); rdpq_set_mode_fill(RGBA32(0, 0, 0, 255)); rdpq_fill_rectangle(0, 0, 320, bars); rdpq_fill_rectangle(0, 240 - bars, 320, 240); }
void render_cut(void) { last = NULL; memset(skid, 0, sizeof skid); memset(smoke, 0, sizeof smoke); pen[0].down = pen[1].down = false; }

void render_scene(const camera_t *cam, const drawcar_t *cars, int ncars, float time, float blur)
{
    fb = (fb + 1) % BUFFERS; frame_no++; fetched = 0; ncarmat = nquad = 0; rstats = (rstats_t){ 0 };
    if (ncars > MAX_CARS) ncars = MAX_CARS;
    /* the budget is 33 ms. Quick to back off, slow to return, so nothing flickers in and out. The reflections in the road are what the town lives from: they give way less than the rest */
    float gpu = render_gpu_ms(); static uint32_t was; const uint32_t now = get_ticks_us(); const bool late = now - was > 38000; was = now;         /* the rest of the console may be what is behind */
    detail = PC ? pc_detail() * .01f : CLAMP(detail + (gpu > 30.5f ? -0.03f : gpu < 26 && !late ? 0.006f : 0), 0.25f, 1.0f); rstats.detail = detail;
    const bool dry = world_now == WORLD_TRACK || world_now == WORLD_RALLY;
    const float mirror_m = dry ? 0 : reach_wet * fmaxf(detail, .4f), detail_m = reach_small * (0.4f + 0.6f * detail), streak_m = mirror_m, mid_m = MID_M * (.5f + .5f * detail);
    /* there is no end of houses to see from a hill, nor of trees along a highway: it looks less far, and less still when that is too much */
    float far_m = world_now == WORLD_HILLS || world_now == WORLD_HIGHWAY || world_now == WORLD_AIRPORT ? fminf(reach, (world_now == WORLD_HILLS ? HILLS_M : FAR_M) * (.72f + .28f * detail)) : reach * (dry ? .5f + .5f * detail : .7f + .3f * detail);
    if (city.above && city_aloft(cam->x, cam->y - .2f, cam->z)) far_m = fminf(far_m, ALOFT_M * (.7f + .3f * detail));       /* there is much more to see from a roof */
    if (title_view) far_m *= .25f + .75f * detail;        /* one's own car, all dressed up, stands close to the camera there: the time for that comes from the houses farthest away */
    eye_y = cam->y; sx = floorf(cam->x / 16) * 16; sz = floorf(cam->z / 16) * 16;
    float fx = cam->tx - cam->x, fy = cam->ty - cam->y, fz = cam->tz - cam->z, fl = sqrtf(fx * fx + fy * fy + fz * fz), hl = sqrtf(fx * fx + fz * fz) + 1e-6f;
    cfx = fx / fl; cfy = fy / fl; cfz = fz / fl; crx = -fz / hl; crz = fx / hl;

    frame_begin();

    float focal = 120.0f / tanf(cam->fov * 0.5f);
    sky(atan2f(crz, crx) , 120 + focal * fy / hl, focal);

    t3d_frame_start();
    T3DVec3 eye = { { (cam->x - sx) * UNITS, cam->y * UNITS, (cam->z - sz) * UNITS } }, at = { { (cam->tx - sx) * UNITS, cam->ty * UNITS, (cam->tz - sz) * UNITS } };
    T3DVec3 up = { { crx * sinf(cam->roll), cosf(cam->roll), crz * sinf(cam->roll) } };
    const float tall = 240 - 2 * bars; t3d_viewport_set_area(&vp, 0, bars, 320, tall);
    t3d_viewport_set_perspective(&vp, 2 * atanf(tanf(cam->fov * .5f) * tall / 240), 320 / tall, NEAR_M * UNITS, FAR_M * UNITS);
    t3d_viewport_look_at(&vp, &eye, &at, &up);
    eye_x = cam->x; eye_y = cam->y; eye_z = cam->z; { const float a = cam->tx - cam->x, b = cam->ty - cam->y, c = cam->tz - cam->z, l = 1 / sqrtf(a * a + b * b + c * c + 1e-6f); look_x = a * l; look_y = b * l; look_z = c * l; }
    rdpq_sync_pipe(); t3d_viewport_attach(&vp); if (bars) rdpq_set_scissor(0, 0, 320, 240);
    rdpq_set_fog_color(FOG);
    t3d_fog_set_range(fminf(70, far_m * .3f) * UNITS, far_m * UNITS);
    t3d_fog_set_enabled(true);
    t3d_state_set_depth_offset(0);
    t3d_matrix_push_pos(1);

    /* ---- what can be seen from this square of the map, nearest first */
    const int backdrop = world_now == WORLD_HIGHWAY || world_now == WORLD_AIRPORT ? city.p.nchunk - 1 : MAX_CHUNKS, airliner = world_now == WORLD_AIRPORT ? backdrop - 1 : MAX_CHUNKS;
    static int vis[MAX_VIS]; static float vd[MAX_VIS]; int nvis = 0;
    const uint32_t *see = seen_from(cam->x, cam->y - .2f, cam->z); static uint32_t all[(MAX_CHUNKS + 31) / 32];
    if (nsight) { memset(all, 0, sizeof all); for (int k = 0; k < nsight; k++) { const uint32_t *from = seen_from(sight[k][0], 0, sight[k][1]); for (int w = 0; w < city.nw; w++) all[w] |= from[w]; } see = all; }
    for (int w = 0; w < city.nw; w++)
        for (uint32_t b = see[w]; b; b &= b - 1) {
            int c = w * 32 + __builtin_ctz(b); if (c == backdrop || c == airliner || course_away(c)) continue;
            const chunk_t *k = &city.p.chunk[c];
            float dx = fmaxf(0, fmaxf(k->lo[0] - cam->x, cam->x - k->hi[0])), dz = fmaxf(0, fmaxf(k->lo[2] - cam->z, cam->z - k->hi[2])), d = dx * dx + dz * dz;
            if (d > far_m * far_m || nvis >= MAX_VIS) continue;
            int i = nvis++;
            for (; i > 0 && vd[i - 1] > d; i--) { vd[i] = vd[i - 1]; vis[i] = vis[i - 1]; }
            vd[i] = d; vis[i] = c;
        }

    if (backdrop < MAX_CHUNKS) draw_downtown(cam, time);

    /* ---- 2. the mirrored city */
    const float under_eye = city_floor(cam->y - .2f);
    static bool mirrored[MAX_CHUNKS]; memset(mirrored, 0, sizeof mirrored);
    memset(nbucket, 0, sizeof nbucket);
    for (int i = 0; i < nvis && vd[i] < mirror_m * mirror_m; i++) {
        const chunk_t *c = &city.p.chunk[vis[i]];
        if (streets.floors && fabsf(c->org[1] - under_eye) > .5f) continue;        /* only what stands on the same floor */
        if (!(mirrored[vis[i]] = in_view(c, true))) continue;
        t3d_mat4fp_set_pos(&mat_m[fb][vis[i]], (float[]){ (c->org[0] - sx) * UNITS, 2 * c->org[1] * UNITS, (c->org[2] - sz) * UNITS });
        const int e[3] = { (int)floorf((cam->x - c->org[0]) * UNITS), 0, (int)floorf((cam->z - c->org[2]) * UNITS) }; const float off[3] = { (c->org[0] - sx) * UNITS, 2 * c->org[1] * UNITS, (c->org[2] - sz) * UNITS };
        for (int k = c->mesh; k < c->mesh + c->nmesh; k++) {
            int m = city.p.mesh[k].mat;
            if (DEF[m].mirrored && city.p.mesh[k].detail != ONLY_FAR && !turned_away(&city.p.side[k], e, true) && (vd[i] > 48 * 48 || !beside(&city.p.side[k], off, c->flip))) { bmesh[m][nbucket[m]] = k; bucket[m][nbucket[m]++] = vis[i]; }
        }
        rstats.reflected++;
    }
    static drawcar_t stood[MAX_CARS];
    for (int k = 0; k < ncars; k++) {
        stood[k] = cars[k]; under[k] = city_surface(cars[k].x, cars[k].y, cars[k].z);
        if (cars[k].y < city_height(cars[k].x, cars[k].z) + 1) { const float low = grass_below(cars[k].x, cars[k].z); stood[k].y -= low; under[k].y -= low; }
    }
    cars = stood;
    city_pass(ORDER, sizeof ORDER, mat_mirror, mat_m[fb]);
    for (int k = 0; k < ncars; k++) if (cars[k].player) find_lamps(&cars[k], vis, nvis);
    if (!dry) draw_cars(cars, ncars, cam->x, cam->z, true);

    int q0 = nquad;
    for (int i = 0; i < nvis && vd[i] < streak_m * streak_m; i++) {
        if (!mirrored[vis[i]]) continue;
        const chunk_t *c = &city.p.chunk[vis[i]];
        for (int k = c->glow; k < c->glow + c->nglow; k++) {
            const glow_t *g = &city.glow[k];
            float dx = g->x - cam->x, dz = g->z - cam->z, f = dx * cfx + dz * cfz, d = sqrtf(dx * dx + dz * dz);
            if (g->kind == 2 || f < 2 || d > streak_m) continue;
            /* water stretches a light into a streak toward the viewer */
            float a = (g->kind ? 0.62f : 0.42f) * (1 - d / streak_m);
            int cr, cg, cb; glow_rgb(g, &cr, &cg, &cb); float h = (g->y - city.foot[k]) * 0.95f; billboard(g->x, city.foot[k] - h, g->z, 0.45f + g->size * 0.24f, h, rgba(cr, cg, cb, a), 32);
        }
    }
    for (int k = 0; k < ncars && !dry; k++) {
        const drawcar_t *d = &cars[k]; const float dx = d->x - cam->x, dz = d->z - cam->z; if (d->dark || dx * dx + dz * dz > 110 * 110) continue;
        float at[2][3]; lamps_at(d, true, at);
        for (int side = 0; side < 2; side++) billboard(at[side][0], under[k].y - 1.3f, at[side][2], 0.4f, 1.3f, rgba(255, 30, 24, d->brake ? .75f : .34f), 32);
    }
    if (nquad > q0) { quads_mode(spr_glow, true, 0); quads_flush(q0); quads_done(); }

    /* ---- 3 and 4. the real one */
    memset(nbucket, 0, sizeof nbucket);
    static bool shown[MAX_CHUNKS];
    for (int i = 0; i < nvis; i++) {
        const chunk_t *c = &city.p.chunk[vis[i]];
        shown[vis[i]] = in_view(c, false);
        if (!shown[vis[i]]) continue;
        t3d_mat4fp_set_pos(&mat_n[fb][vis[i]], (float[]){ (c->org[0] - sx) * UNITS, 0, (c->org[2] - sz) * UNITS });
        const int e[3] = { (int)floorf((cam->x - c->org[0]) * UNITS), (int)floorf(cam->y * UNITS), (int)floorf((cam->z - c->org[2]) * UNITS) }; const float off[3] = { (c->org[0] - sx) * UNITS, 0, (c->org[2] - sz) * UNITS };
        const bool near = vd[i] < detail_m * detail_m, mid = vd[i] < mid_m * mid_m; const bool show[4] = { [ALWAYS] = true, [ONLY_NEAR] = near, [ONLY_FAR] = !mid, [ONLY_MID] = mid };
        for (int k = c->mesh; k < c->mesh + c->nmesh; k++) {
            int m = city.p.mesh[k].mat;
            if (show[city.p.mesh[k].detail] && !turned_away(&city.p.side[k], e, false) && (vd[i] > 48 * 48 || !beside(&city.p.side[k], off, NULL))) { bmesh[m][nbucket[m]] = k; bucket[m][nbucket[m]++] = vis[i]; }
        }
        rstats.chunks++;
    }
    city_pass(ORDER, sizeof ORDER, mat_on, mat_n[fb]);
    if (airliner < MAX_CHUNKS) draw_airliner(cam, time);
    list_send(); list_begin(1);

    /* tyre marks */
    q0 = nquad;
    for (int w = 0; w < 2; w++) for (int k = 0; k < MAX_SKID; k++) {
        typeof(skid[0][0]) *s = &skid[w][k];
        float dx = s->x0 - cam->x, dz = s->z0 - cam->z;
        if (s->a <= 0 || dx * dx + dz * dz > 70 * 70) continue;
        int age = (skid_at[w] - k + MAX_SKID) % MAX_SKID; float a = s->a * 0.5f * (1 - age / (float)MAX_SKID), y0 = s->y0 + 0.02f, y1 = s->y1 + 0.02f;
        quad((const float[4][3]){ { s->x0 - s->dx, y0 - s->dy, s->z0 - s->dz }, { s->x0 + s->dx, y0 + s->dy, s->z0 + s->dz }, { s->x1 - s->dx, y1 - s->dy, s->z1 - s->dz }, { s->x1 + s->dx, y1 + s->dy, s->z1 + s->dz } }, 0, 0, rgba(6, 6, 10, a));
    }
    if (nquad > q0) { quads_mode(NULL, true, -24); quads_flush(q0); quads_done(); }
    /* flat on the ground round a car: f ahead of it, l to its left */
    #define ON(f, l) { d->x + s * (f) + c * (l), g->y + rise + (g->gx * s + g->gz * c) * (f) + (g->gx * c - g->gz * s) * (l), d->z + c * (f) - s * (l) }
    /* shadows */
    q0 = nquad;
    for (int k = 0; k < ncars; k++) {
        const drawcar_t *d = &cars[k]; float dx = d->x - cam->x, dz = d->z - cam->z; if (dx * dx + dz * dz > 100 * 100) continue;
        float s = sinf(d->h), c = cosf(d->h), rise = 0.03f, L, W; { const chunk_t *m = &cars_pack.chunk[d->veh * MODELS]; L = (m->hi[2] - m->lo[2]) * .5f + .32f; W = m->nglow ? .95f : m->hi[0] + .16f; }
        const ground_t *g = &under[k];
        quad((const float[4][3]){ ON(-L, W), ON(-L, -W), ON(L, W), ON(L, -W) }, 16, 32, rgba(2, 2, 6, .8f));
    }
    quads_mode(spr_shadow, true, -24); quads_flush(q0); quads_done();
    /* neon under the car, spilling onto the wet road */
    q0 = nquad;
    for (int k = 0; k < ncars; k++) {
        const drawcar_t *d = &cars[k]; color_t e = d->look->neon; float dx = d->x - cam->x, dz = d->z - cam->z; if (!e.a || dx * dx + dz * dz > 90 * 90) continue;
        float s = sinf(d->h), c = cosf(d->h), rise = 0.035f, L = 3.7f, W = 2.3f; const ground_t *g = &under[k];
        for (int e2 = 0; e2 < 2; e2++, L = 2.9f, W = 1.6f)
            quad((const float[4][3]){ ON(-L, W), ON(-L, -W), ON(L, W), ON(L, -W) }, 32, 32, rgba(e.r, e.g, e.b, .85f));
    }
    if (nquad > q0) { quads_mode(spr_glow, true, -26); quads_flush(q0); quads_done(); }
    /* headlight beams on the ground */
    #define LAMP(R, G, B) d->look->head_col.a ? d->look->head_col.r : R, d->look->head_col.a ? d->look->head_col.g : G, d->look->head_col.a ? d->look->head_col.b : B
    q0 = nquad;
    for (int k = 0; k < ncars; k++) {
        const drawcar_t *d = &cars[k]; float dx = d->x - cam->x, dz = d->z - cam->z; if (d->beam <= 0 || dx * dx + dz * dz > 80 * 80) continue;
        /* in pieces, so that they lie over a rise or a dip in the road */
        float s = sinf(d->h), c = cosf(d->h), W = 4.6f, n = 1.9f, f = d->player ? 25 : 15; int parts = d->player ? 4 : 2; float e[2][2][3];
        for (int p = 0; p <= parts; p++) {
            float at = n + (f - n) * p / parts; ground_t g = city_surface(d->x + s * at, d->y, d->z + c * at); float across = (g.gx * c - g.gz * s) * W;
            for (int l = 0; l < 2; l++) { float o = l ? -1 : 1, *v = e[p & 1][l]; v[0] = d->x + s * at + c * W * o; v[1] = g.y + PICK(.10f, .04f) + across * o; v[2] = d->z + c * at - s * W * o; }
            if (p) { const float (*a)[3] = e[~p & 1], (*b)[3] = e[p & 1]; quad_part((const float[4][3]){ { a[0][0], a[0][1], a[0][2] }, { a[1][0], a[1][1], a[1][2] }, { b[0][0], b[0][1], b[0][2] }, { b[1][0], b[1][1], b[1][2] } }, 32, 64 - 64 * (p - 1) / parts, 64 - 64 * p / parts, rgba(LAMP(255, 240, 205), d->beam)); }
        }
    }
    if (nquad > q0) { quads_mode(spr_beam, true, -28); quads_flush(q0); quads_done(); }

    /* ---- 5. cars */
    draw_cars(cars, ncars, cam->x, cam->z, false); draw_fowl(cars, ncars, cam); if (npeople) draw_crew(cam);

    /* ---- 6. smoke, then lights */
    q0 = nquad;
    for (int k = 0; k < MAX_SMOKE; k++) if (smoke[k].life > 0) {
        float a = smoke[k].life / smoke[k].max; billboard(smoke[k].x, smoke[k].y + smoke[k].size * .5f, smoke[k].z, smoke[k].size, smoke[k].size, rgba(smoke[k].c.r, smoke[k].c.g, smoke[k].c.b, a * smoke[k].c.a / 255.0f), 32);
    }
    if (nquad > q0) { quads_mode(spr_smoke, true, 0); quads_flush(q0); quads_done(); }
    draw_holos(cam, time);
    q0 = nquad;
    for (int i = 0; i < nvis && nquad < MAX_QUADS - 60; i++) {
        if (!shown[vis[i]]) continue;
        const chunk_t *c = &city.p.chunk[vis[i]];
        for (int k = c->glow; k < c->glow + c->nglow; k++) {
            const glow_t *g = &city.glow[k];
            float dx = g->x - cam->x, dz = g->z - cam->z, f = dx * cfx + dz * cfz, d = sqrtf(dx * dx + dz * dz);
            if (f < 1.5f || (g->kind != 2 && d > 260)) continue;
            float a = g->kind == 0 ? 0.30f : g->kind == 1 ? 0.80f : g->kind == 2 ? 0.45f + 0.45f * sinf(time * 2.2f + g->x) : 0.95f, s = g->size * (g->kind == 1 ? 0.62f + d * 0.004f : g->kind >= 3 ? 0.95f + d * 0.006f : 1);
            a *= g->kind == 2 ? 1 : 1 - d / 280;
            int cr, cg, cb; glow_rgb(g, &cr, &cg, &cb); billboard(g->x, g->y, g->z, s, s, rgba(cr, cg, cb, a), 32);
        }
    }
    for (int k = 0; k < ncars; k++) {
        const drawcar_t *d = &cars[k]; float s = sinf(d->h), c = cosf(d->h), dx = d->x - cam->x, dz = d->z - cam->z, d2 = dx * dx + dz * dz;
        if (d->dark || d2 > 230 * 230) continue;
        const chunk_t *m = &cars_pack.chunk[d->veh * MODELS];
        if (d->siren) {         /* the light bar: red on the left, blue on the right, in turns */
            const float up = d->y + m->hi[1] + .10f + d->lift, on = fmodf(time * 2.6f + k * .37f, 1);
            for (int side = -1; side <= 1; side += 2) {
                const bool lit = d->siren > 1 && (side < 0) == (on < .5f) && fmodf(on * 2, 1) < .82f; const float z = lit ? .95f : .34f, x = d->x + c * .36f * side, w = d->z - s * .36f * side;
                billboard(x, up + tanf(d->troll) * .36f * side, w, z, z, side > 0 ? rgba(255, 30, 36, lit ? 1 : .55f) : rgba(50, 90, 255, lit ? 1 : .6f), 32); if (lit) billboard(x, up, w, .34f, .28f, rgba(255, 235, 245, .9f), 32);
            }
        }
        const float tail = -m->lo[2] + .08f, head = m->flip[0], up = m->flip[1] - .74f;
        float face = -(dx * s + dz * c) / (sqrtf(d2) + .1f);            /* +1: it is coming at us */
        float at[2][3]; if (fabsf(face) > .05f) lamps_at(d, face < 0, at);
        /* the glare stands a little nearer to the eye than the lamp, and smaller by as much: or the body would cut a piece off it */
        const float len = sqrtf(d2 + (cam->y - d->y - head) * (cam->y - d->y - head)) + .1f, near = fminf(.55f, len * .2f), less = 1 - near / len;
        #define GLARE(X, Y, Z, W, H, C) do { const float gx = X, gy = Y, gz = Z; billboard(gx + (cam->x - gx) / len * near, gy + (cam->y - gy) / len * near, gz + (cam->z - gz) / len * near, (W) * less, (H) * less, C, 32); } while (0)
        for (int side = -1; side <= 1; side += 2) {
            const float *l = at[side > 0], by = d->y + tanf(d->tpitch + d->pitch) * tail + d->lift;
            if (face > 0.05f && d->flare > 0) GLARE(l[0] + s * .1f, l[1], l[2] + c * .1f, d->flare, d->flare, rgba(LAMP(255, 238, 205), .8f * face));
            if (face > 0.05f) GLARE(l[0], l[1], l[2], .85f, .85f, rgba(LAMP(255, 246, 220), .95f * face));
            else if (face < -0.05f) {
                GLARE(l[0], l[1], l[2], d->brake ? .62f : .40f, d->brake ? .5f : .32f, rgba(255, 34, 26, (d->brake ? .95f : .5f) * -face));
                if (d->nitro && side > 0) { float f = .30f + .14f * sinf(time * 90); billboard(d->x - s * (tail + .1f) + c * .33f, by + .23f + up * .6f, d->z - c * (tail + .1f) - s * .33f, f + .22f, f + .16f, rgba(70, 130, 255, .95f), 32); billboard(d->x - s * (tail + .1f) + c * .33f, by + .23f + up * .6f, d->z - c * (tail + .1f) - s * .33f, f * .6f, f * .5f, rgba(225, 240, 255, 1), 32); }
            }
        }
    }
    if (nquad > q0) { quads_mode(spr_glow, true, -40); quads_flush(q0); quads_done(); }
    /* rain: streaks in a box that goes along with the camera, blown a little by the wind */
    if (rain.amount > .02f) {
        q0 = nquad; const int n = 72 * rain.amount * (.4f + .6f * detail); const float B = 15;
        for (int k = 0; k < n && nquad < MAX_QUADS; k++) {
            float u = k * .61803f, v = k * .75488f, w = k * .56984f + time * (1.35f + (k & 3) * .12f); u -= (int)u; v -= (int)v; w -= (int)w;
            float x = u * B - cam->x, z = v * B - cam->z; x = (x - B * floorf(x / B)) - B / 2; z = (z - B * floorf(z / B)) - B / 2;        /* stays where it is while the camera moves */
            float y = cam->y + 6.5f - w * 13, X = cam->x + x, Z = cam->z + z; const float t = .011f + .0016f * (fabsf(x) + fabsf(z)), H = .85f;
            const uint32_t a = rgba(176, 196, 236, .30f), b = rgba(176, 196, 236, .02f);
            if (nquad < MAX_QUADS) { T3DVertPacked *p = &quads[fb][nquad++ * 2]; for (int e = 0; e < 2; e++) { float o = e * .10f; qv(p[e].posA, X - crx * t + o, y + e * H, Z - crz * t); qv(p[e].posB, X + crx * t + o, y + e * H, Z + crz * t); p[e].normA = p[e].normB = 0; p[e].rgbaA = p[e].rgbaB = e ? b : a; } }
        }
        quads_mode(NULL, true, 0); quads_flush(q0); quads_done();
    }
    rstats.sprites = nquad;
    t3d_matrix_pop(1);

    /* nitrous: the previous frame, blown up a little, laid over this one */
    if (blur > 0.02f && last && last != cur) {
        rdpq_sync_pipe();
        rdpq_set_mode_standard();
        rdpq_mode_combiner(RDPQ_COMBINER1((0, 0, 0, TEX0), (0, 0, 0, PRIM)));
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
        rdpq_mode_filter(FILTER_BILINEAR);
        rdpq_set_prim_color(RGBA32(0, 0, 0, (int)(blur * 150)));
        rspq_block_t *b = blur_from(last);
        /* two bands, going round the map and the dial so they leave no ghosts */
        rdpq_set_scissor(0, 0, 320, 142); rspq_block_run(b);
        rdpq_sync_pipe(); rdpq_set_scissor(88, 142, 222, 240); rspq_block_run(b);
        rdpq_sync_pipe(); rdpq_set_scissor(0, 0, 320, 240);
    }
}

/* runs when the RDP has finished the frame: how long the RSP and RDP needed for it */
static void frame_done(void *arg)
{
    int k = (int)arg; uint32_t now = get_ticks_us(), from = job[k].began;
    if ((int32_t)(done_at - from) > 0) from = done_at;          /* it had to wait for the frame before */
    gpu_us = now - from; done_at = now;
    display_show(job[k].to); job[k].busy = false;
}

float render_gpu_ms(void) { return gpu_us * 1e-3f; }
bool render_spot(float x, float y, float z, float *px, float *py, float *far)
{
    T3DVec3 p = { { (x - sx) * UNITS, y * UNITS, (z - sz) * UNITS } }, o; const float dx = x - eye_x, dy = y - eye_y, dz = z - eye_z;
    *far = sqrtf(dx * dx + dy * dy + dz * dz); if (dx * look_x + dy * look_y + dz * look_z < .5f) return false;
    t3d_viewport_calc_viewspace_pos(&vp, &o, &p); *px = o.v[0]; *py = o.v[1]; return true;
}

/* One picture at a time, for the film: the next one waits until the RDP is through with this one, and so does the sound. A PAL console
   stopped in the film without this, and never with it (hardware test 2). In a race it would cost too much of the frame rate. */
static bool alone;
void render_alone(bool on) { alone = on; }
void render_end(void)
{
    job[fb].busy = true; list_send(); rdpq_detach_cb(frame_done, (void *)fb); last = cur;
    if (!alone) return;
    rspq_flush();
    /* no waiting for the DP interrupt: from an RDP that stopped it never comes, nor would the page of hang.c */
    RSP_WAIT_LOOP(200) { if (!job[fb].busy) break; }
}
