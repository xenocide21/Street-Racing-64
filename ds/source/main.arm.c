/* Street Racer 64 on the Nintendo DS: a first test. The city, its street plan, the car and how it drives are the N64 game's own
   (tools/convert.py, car.arm.c, streets.arm.c); what is here draws them with the DS's hardware. */
#include <nds.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>
#include <filesystem.h>
#include "car.h"
#include "streets.h"
#include "made.h"
#include "links.h"
#include "dial.h"
#include <fat.h>
#include "play.h"
#include "garage.h"
#include "pace.h"
#include "car_sizes.h"
#include "tune.h"
#include "story.h"

#define PI 3.14159265f
#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
static uint32_t prof[8], pmark;
/* build with -DPROFILE to see what each part of a picture costs, in microseconds */
#ifdef PROFILE
#define PROF(k) { uint32_t q = cpuGetTiming(); prof[k] += q - pmark; pmark = q; }
#else
#define PROF(k)
#endif
typedef struct { int32_t lo[3], hi[3]; uint32_t list, near; uint16_t npoly, nnear, g0, gn; int16_t ox, oz; } chunk_t;       /* 1/16 m */
typedef struct { int16_t x, y, z, size; uint8_t r, g, b, kind; } glow_t;
enum { S_CHUNK, S_GLOW, S_SEE, S_RECT, S_CIRC, S_QSTART, S_QLIST, S_RAISED, S_XS, S_HT, S_TOP, S_LIST, S_TEX, S_PAL, S_LOOPS, S_SOUND, S_MAP, S_MAPPAL, S_MODEL, S_SFXTAB, S_SFX, S_FLEET, S_SIMPLE, S_HGROUND, S_HWALL, S_HHEIGHT, S_ALIST, SECTIONS };
extern const uint32_t world_bin[];
static const void *sec[SECTIONS];       /* the first ones of these belong to the area that is loaded, the rest is always there */
#define AT(s) (sec[s])
static const chunk_t *chunk; static const glow_t *glow; static const uint32_t *see; static int nchunk, ncity, cw, ch, nw; static const char *lists, *alists;

static car_t car;
static carspec_t spec;          /* of the one that is driven */
enum { DEALER, PARTS_SHOP, PAINT_SHOP, GARAGE, TUNER, CUP, WIDEBODY, BASSLINE, BLACKWEAVE, DEEP_DISH, HIGH_BEAM, LOW_SOCIETY, SHOPS };         /* the holograms one drives into */
static const struct { const char *name, *what, *about; float x, z, h; } SHOP[SHOPS] = { { "MOTOR ROW", "VEHICLE DEALER", "THIRTY VEHICLES, TIERS C TO S", 187.5f, -168, PI }, { "REDLINE", "PERFORMANCE SHOP", "PARTS THAT CHANGE HOW IT DRIVES", -212.5f, 197, PI }, { "CHROMA", "PAINT SHOP", "SIXTEEN COLOURS", -340.75f, -47.25f, PI }, { "YOUR GARAGE", "ALL YOUR VEHICLES", "", 61.75f, 197, PI }, { "DIALED IN", "TUNING SHOP", "", -71.75f, -168, PI }, { "THE STREET CUP", "TOURNAMENTS", "", 61.75f, 83.75f, PI }, { "WIDEBODY", "BODY SHOP", "", 315.75f, 83.75f, PI }, { "BASSLINE", "TINT AND AUDIO", "", 61.75f, 297, PI },
    { "BLACKWEAVE", "HOODS AND CARBON", "", 161.5f, -295, 0 }, { "DEEP DISH", "WHEELS AND PIPES", "", -45, 291.5f, 0 }, { "HIGH BEAM", "LIGHTS", "", -355, 65, 0 }, { "LOW SOCIETY", "HYDRAULICS", "", 335, -68.5f, 0 } };
#define LOT_X SHOP[TESTLOT].x
#define LOT_Z SHOP[TESTLOT].z
#ifdef TESTLOT       /* begins next to the dealer, with money */
#define HOME_X LOT_X
#undef HOME_Z
#else
#define HOME_X 61.75f
#endif
#ifdef TESTLOT
#define HOME_Z (LOT_Z - 16)
#else
#define HOME_Z 197
#endif
#ifdef TESTLOT
#define HOME_H 0
#else
#define HOME_H PI
#endif

/* ---------------------------------------------------------------- what is kept: two copies on the card, written in turn, so a power cut can only spoil the newer one */
typedef struct { uint32_t magic, turn; int32_t cash, rep; uint32_t own; uint16_t races, wins; uint8_t cur, spare[3]; uint8_t part[32][2], paint[32]; float best[64]; uint8_t room[512 - 28 - 96 - 256 - 4]; uint32_t sum; } old2_t;      /* of test 5 */
typedef struct { uint32_t magic, turn; int32_t cash, rep; uint32_t own; uint16_t races, wins; uint8_t cur, chapter, duels, escapes; uint8_t part[32][2], paint[32]; float best[128];
    uint8_t cash_found[6], tips_found[3], cups[8], busts, pad[2], won[16]; uint16_t count[4]; uint8_t profile[32]; int8_t tune[32][24]; uint8_t look[32][11]; uint8_t room[2048 - 28 - 96 - 512 - 36 - 8 - 32 - 768 - 352 - 4]; uint32_t sum; } save_t;
typedef struct { uint32_t magic, turn; int32_t cash; uint32_t own; uint8_t cur, races, wins, spare; float best[32]; uint8_t room[256 - 20 - 128 - 4]; uint32_t sum; } old_t;      /* of test 4 */
_Static_assert(sizeof(save_t) == 2048 && sizeof(old2_t) == 512 && sizeof(old_t) == 256, "save"); _Static_assert(NUM_VEHICLES <= 32 && EVENTS <= 128, "room");
#define SAVE_MAGIC 0x33445253
#define OLD2_MAGIC 0x32445253
#define OLD_MAGIC 0x31445253
#define SAVE_FILE "fat:/street_racer_64_pocket.sav"
static save_t me = { .magic = SAVE_MAGIC, .own = 1 }; static bool card; static const char *card_says = "";
static uint32_t sum_of(const void *s, int n) { uint32_t h = 2166136261u; const uint8_t *b = s; for (int k = 0; k < n - 4; k++) h = (h ^ b[k]) * 16777619u; return h; }
static void save_open(void)
{
    if (!fatInitDefault()) { card_says = "NO SAVING: CARD NOT FOUND"; return; }
    card = true; FILE *f = fopen(SAVE_FILE, "rb"); if (!f) return;
    for (int k = 0; k < 2; k++) { static save_t s; if (fseek(f, 2048 + k * 2048, SEEK_SET) || fread(&s, sizeof s, 1, f) != 1) continue; if (s.magic == SAVE_MAGIC && s.sum == sum_of(&s, sizeof s) && s.turn > me.turn) me = s; }
    if (!me.turn) for (int k = 0; k < 2; k++) {
        old2_t s; if (fseek(f, 1024 + k * 512, SEEK_SET) || fread(&s, sizeof s, 1, f) != 1 || s.magic != OLD2_MAGIC || s.sum != sum_of(&s, sizeof s) || s.turn <= me.turn) continue;
        me.turn = s.turn; me.cash = s.cash; me.rep = s.rep; me.own = s.own; me.races = s.races; me.wins = s.wins; me.cur = s.cur; memcpy(me.part, s.part, 64); memcpy(me.paint, s.paint, 32); memcpy(me.best, s.best, sizeof s.best);
    }
    if (!me.turn) for (int k = 0, last = 0; k < 2; k++) {
        old_t s; if (fseek(f, k * 512, SEEK_SET) || fread(&s, sizeof s, 1, f) != 1 || s.magic != OLD_MAGIC || s.sum != sum_of(&s, sizeof s) || (int)s.turn <= last) continue;
        last = s.turn; me.cash = s.cash; me.own = s.own; me.cur = s.cur; me.races = s.races; me.wins = s.wins; me.rep = s.wins * 10; for (int q = 0; q < 12; q++) me.best[q] = s.best[q];
    }
    fclose(f); me.own |= 1; if (me.cur >= NUM_VEHICLES || !(me.own >> me.cur & 1)) me.cur = 0;
}
static bool save_store(void)
{
    if (!card) return false;
    FILE *f = fopen(SAVE_FILE, "r+b"); if (!f) { f = fopen(SAVE_FILE, "w+b"); if (!f) { card_says = "NOT SAVED: CARD PROBLEM"; return false; } } { static const char none[512]; fseek(f, 0, SEEK_END); for (long n = ftell(f); n < 6144; n += 512) fwrite(none, 1, 512, f); }
    me.turn++; me.sum = sum_of(&me, sizeof me); bool ok = !fseek(f, 2048 + (me.turn & 1) * 2048, SEEK_SET) && fwrite(&me, sizeof me, 1, f) == 1; if (fclose(f)) ok = false; card_says = ok ? "" : "NOT SAVED: CARD PROBLEM"; return ok;
}
#include "looks.h"
static ride_t ride(int v) { ride_t r = { .own = 1 }; for (int k = 0; k < NUM_PARTS; k++) r.part[k] = me.part[v][k >> 2] >> (k & 3) * 2 & 3; r.profile = me.profile[v]; memcpy(r.tune, me.tune[v], MAX_SETTINGS); look_read(&r, me.look[v]); return r; }
/* the lists of the vehicles are in white; here the paint is mixed in. flip: shows the other side of its faces, as what stands on its head in a floor is inside out */
static uint32_t near_list[RIVALS][3300], far_list[RIVALS][480], cop_near[3300], cop_far[480];
static void painted(uint32_t *to, int room, const uint32_t *l, const uint8_t *paint, bool flip)
{
    const int n = l[0]; if (n + 1 > room) { to[0] = 0; return; }
    memcpy(to, l, (n + 1) * 4); bool solid = false, mix = false;
    for (int k = 1; k <= n;) {
        uint32_t op = to[k++];
        for (int q = 0; q < 4; q++, op >>= 8) switch (op & 255) {
        case 0x29: solid = (to[k] & (3 << 6)) == (2 << 6); if (flip && solid) to[k] ^= 3 << 6; k++; break;
        case 0x2A: mix = solid && !to[k]; k++; break;
        case 0x20: if (mix) { const uint32_t c = to[k]; int r = (c & 31) * paint[0] / 230, g = (c >> 5 & 31) * paint[1] / 230, b = (c >> 10 & 31) * paint[2] / 230; to[k] = (r > 31 ? 31 : r) | (g > 31 ? 31 : g) << 5 | (b > 31 ? 31 : b) << 10; } k++; break;
        case 0x23: k += 2; break;
        case 0x22: case 0x2B: case 0x40: case 0x25: case 0x26: case 0x27: case 0x28: k++;
        }
    }
    DC_FlushRange(to, (n + 1) * 4);
}
static const uint8_t *paint_of(int v) { return me.paint[v] ? PAINT[(me.paint[v] - 1) & 15].c : FACTORY[v]; }
static const uint32_t *list_of(int section, int k) { return (const uint32_t *)(lists + ((const uint32_t *)AT(section))[k]); }
static void dress_up(int v) { const ride_t r = ride(v); dress(v, &r, paint_of(v), false); }
static int set[16], nset, my_tier = 1, my_class = 1, suits = P_STREET;          /* the races for the class and tier of the vehicle that is driven */
static void drive(int v)
{
    const ride_t r = ride(v); const carspec_t plain = ride_spec(v, &r); const float s = score_perf(&plain); spec = tuned_spec(v, &r, suits); my_class = vehicle_class(v); race_pace = .0186f + .01127f * s - 1.4535e-5f * s * s; my_tier = ride_tier(v, &r); spec.mu *= 1.1f; spec.brake *= 1.07f; me.cur = v;
    nset = 0; for (int k = 0; k < EVENTS && nset < 16; k++) if (EVENT[k].cls == vehicle_class(v) && EVENT[k].tier == my_tier) set[nset++] = k;
}

/* the city and the highway are files of their own in the .nds, and only one of them is in memory. They share their coordinates, and each has a little of the other at the gates:
   so a car keeps its place and its speed when it goes from one to the other */
static uint32_t area_mem[AREA_MOST / 4] ALIGN(32); static int area = -1; static const char *const AREA_FILE[2] = { "nitro:/city.bin", "nitro:/highway.bin" };
static bool area_read(int a)
{
    FILE *f = fopen(AREA_FILE[a], "rb"); if (!f) return false; setvbuf(f, NULL, _IONBF, 0); fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET);
    bool ok = n > 200 && n <= (long)sizeof area_mem; for (long k = 0; ok && k < n; k += 65536) { const long p = n - k < 65536 ? n - k : 65536; ok = fread((char *)area_mem + k, 1, p, f) == (size_t)p; }
    fclose(f); return ok;
}
static bool area_load(int a)
{
    if (a == area) return true; bool ok = false; for (int k = 0; k < 3 && !ok; k++) ok = area_read(a);
    if (!ok) { area = -1; return false; }
    DC_FlushRange(area_mem, sizeof area_mem); area = a; const uint32_t *h = area_mem; for (int k = 0; k < 27; k++) if (h[3 + k]) sec[k == 26 ? S_ALIST : k] = (const char *)area_mem + h[3 + k];
    nchunk = h[0]; ncity = a ? 0 : h[1]; chunk = AT(S_CHUNK); glow = AT(S_GLOW); alists = AT(S_ALIST);
    if (a) {        /* the heights round the highway go to the piece of video memory nobody else wants */
        _Static_assert(AREA_MOST > HIGHWAY_SIZE + 2 * 241 * 201 + 64, "room"); const u8 *lo = (const u8 *)area_mem + sizeof area_mem - 2 * 241 * 201 - 16, *hi = lo + 241 * 201; lo -= (uint32_t)lo & 3; hi = lo + 241 * 201; decompress(AT(S_HHEIGHT), (void *)lo, LZ77); int v = 0; for (int k = 0; k < 241 * 201; k++) { v += lo[k] | hi[k] << 8; VRAM_B[k] = v; }
        plan_highway.gidx = AT(S_HGROUND); plan_highway.gblk = (const uint8_t *)AT(S_HGROUND) + 6000; plan_highway.widx = AT(S_HWALL); plan_highway.wblk = (const int8_t *)AT(S_HWALL) + ((61 * 51 * 2 + 3) & ~3); plan_highway.wall = (int8_t *)AT(S_HWALL); streets = plan_highway;
    } else {
        see = AT(S_SEE); plan_city.gidx = AT(S_RAISED); plan_city.gblk = (const uint8_t *)(plan_city.gidx + ((plan_city.gbw * ((plan_city.gh + 15) >> 4) + 1) & ~1)); plan_city.rect = (float *)AT(S_RECT); plan_city.circ = (float *)AT(S_CIRC);
        plan_city.qstart = (uint16_t *)AT(S_QSTART); plan_city.qlist = (uint16_t *)AT(S_QLIST); plan_city.ht = (int16_t *)AT(S_HT); plan_city.top = (int16_t *)AT(S_TOP); streets = plan_city;
    }
    return true;
}
static void world_open(void)
{
    const uint32_t *h = world_bin; const float *corner = (const float *)h + HEAD; for (int k = 0; k < S_ALIST; k++) sec[k] = (const char *)h + h[HEAD + 2 + k];       /* chunks, glows, cw ch nw, rects circles, qw qh gw gh nx nz hw hh ww wh */
    cw = h[2]; ch = h[3]; nw = h[4]; lists = AT(S_LIST);
    plan_city = (streets_t){ .gbw = (h[9] + 15) >> 4, .x0 = corner[0], .z0 = corner[1], .nrect = h[5], .ncirc = h[6], .qw = h[7], .qh = h[8], .gw = h[9], .gh = h[10], .nx = h[11], .nz = h[12], .hw = h[13], .hh = h[14], .fine = .125f, .xs = (float *)AT(S_XS), .zs = (float *)AT(S_XS) + h[11] };
    vramSetBankB(VRAM_B_LCD); plan_highway = (streets_t){ .x0 = -960, .z0 = -832, .gw = 960, .gh = 800, .gbw = 60, .hw = 241, .hh = 201, .fine = .125f, .ht = (int16_t *)VRAM_B, .highway = true, .ww = 481, .wh = 401, .wbw = 61 };
}
/* where this very .nds is on the card: its menu says so, or it is looked for. Without a card (an emulator) it is read as a cartridge */
static bool files_try(const char *path) { if (!nitroFSInit(path)) return false; FILE *f = fopen(AREA_FILE[1], "rb"); uint32_t id[3] = { 0 }; const bool ok = f && fread(id, 12, 1, f) == 1 && id[2] == AREA_ID; if (f) fclose(f); if (!ok) nitroFSExit(); return ok; }
static bool files_look(const char *dir, int deep)
{
    DIR *d = opendir(dir); if (!d) return false; bool ok = false; struct dirent *e; char path[256];
    for (int pass = 0; pass < 2 && !ok; pass++) { rewinddir(d); while (!ok && (e = readdir(d))) {
        const int n = strlen(e->d_name); if (e->d_name[0] == '.' || strlen(dir) + n > 250) continue; sprintf(path, "%s%s", dir, e->d_name);
        if (e->d_type == DT_DIR) { if (pass && deep) { strcat(path, "/"); ok = files_look(path, deep - 1); } }
        else if (!pass && n > 4 && !strcasecmp(e->d_name + n - 4, ".nds")) { struct stat s; if (!stat(path, &s) && s.st_size > 2000000 && s.st_size < 30000000) ok = files_try(path); }
    } }
    closedir(d); return ok;
}
static bool files_open(void)
{
    if (!card) return files_try(NULL);
    if (__system_argv->argvMagic == ARGV_MAGIC && __system_argv->argc > 0 && __system_argv->argv[0] && files_try(__system_argv->argv[0])) return true;
    return files_look("fat:/", 2) || files_try(NULL);
}

/* ---------------------------------------------------------------- the camera, as in the N64 game's main.c */
typedef struct { float x, y, z, tx, ty, tz, fov, roll; } camera_t;
static int view; static float cam_h;
static camera_t chase(bool back, float dt)
{
    static const struct { float dist, up, ahead, look; } V[3] = { { 5.7f, 1.95f, 4.5f, .95f }, { 8.2f, 3.0f, 5.0f, 1.0f }, { -0.75f, 1.22f, 14, 0.95f } };
    static float fov = 1.02f, lift, near, slope, high, pull; const int v = view == 2 && back ? 0 : view; float d = V[v].dist + (v == 2 ? 0 : spec.tail - 2.18f); const float sp = car.speed;
    const float slide = fabsf(car.beta) < 1.5f ? car.beta * fminf(1, fmaxf(0, sp - 3) * .25f) : 0;
    float e = car.h + slide * .55f - cam_h; while (e > PI) e -= 2 * PI; while (e < -PI) e += 2 * PI;
    cam_h += e * fminf(1, (v == 2 ? 30 : 6.5f) * dt); if (cam_h > PI) cam_h -= 2 * PI; if (cam_h < -PI) cam_h += 2 * PI;
    const float h = back ? car.h + PI : v == 2 ? car.h : cam_h, s = sinf(h), c = cosf(h); pull += ((car.nitro_on ? 1.1f : 0) - pull) * fminf(1, 3 * dt); if (v != 2) d += pull + sp * .012f;
    float x = car.x - s * d, z = car.z - c * d, nx, nz, dep, squeeze = 0;
    if (d > 0 && city_collide(x, car.y, z, .7f, &nx, &nz, &dep)) { x += nx * dep; z += nz * dep; const float a = x - car.x, b = z - car.z; squeeze = fmaxf(0, d - sqrtf(a * a + b * b)); }
    lift += (fminf(squeeze * .55f, 2.2f) - lift) * fminf(1, 6 * dt); near += (fminf(1, squeeze * .4f) - near) * fminf(1, 8 * dt);
    const float ahead = V[v].ahead * (1 - near); fov += (1.02f + fminf(sp, 70) * .0042f + (car.nitro_on ? .16f : 0) - fov) * fminf(1, 5 * dt);
    float up = -tanf(car.tpitch) * cosf(h - car.h); if (car.air > .12f) up = slope;
    slope += (up - slope) * fminf(1, (v == 2 ? 14 : 5) * dt); if (fabsf(car.y - high) > 6) { high = car.y; slope = up; }
    high += (car.y - high) * fminf(1, (v == 2 ? 40 : 16) * dt);
    const float y = fminf(fmaxf(high + V[v].up + lift - slope * d * .8f, city_surface(x, car.y, z).y + .9f), city_ceiling(x, car.y, z) - .5f);
    return (camera_t){ x, y, z, car.x + s * ahead, high + V[v].look + slope * ahead * .9f, car.z + c * ahead, fov, v == 2 ? 0 : car.roll * -.25f };
}

/* ---------------------------------------------------------------- the picture. Its unit is 4 m */
typedef struct { float r[3][3], t[3]; } mat_t;              /* rows: right, up, back */
static mat_t eye; static float far_m = 260; static int polys, verts, thin, sent;      /* sent: polygons handed over, before the hardware drops those it can't see */
static void load(const mat_t *m, float scale)
{
    MATRIX_CONTROL = GL_MODELVIEW; const float k = scale * 4096;
    for (int c = 0; c < 3; c++) for (int r = 0; r < 3; r++) MATRIX_LOAD4x3 = (int)(m->r[r][c] * k);
    for (int r = 0; r < 3; r++) MATRIX_LOAD4x3 = (int)(m->t[r] * 4096);
}
/* something at (x, y, z), turned by heading, then pitch, then roll */
static mat_t placed(float x, float y, float z, float h, float pitch, float roll)
{
    const float sh = sinf(h), c = cosf(h), sp = sinf(pitch), cp = cosf(pitch), sr = sinf(roll), cr = cosf(roll);
    const float m[3][3] = { { c * cr + sh * sp * sr, -c * sr + sh * sp * cr, sh * cp }, { cp * sr, cp * cr, -sp }, { -sh * cr + c * sp * sr, sh * sr + c * sp * cr, c * cp } };
    mat_t o; const float p[3] = { x * .25f, y * .25f, z * .25f };
    for (int r = 0; r < 3; r++) { for (int k = 0; k < 3; k++) o.r[r][k] = eye.r[r][0] * m[0][k] + eye.r[r][1] * m[1][k] + eye.r[r][2] * m[2][k]; o.t[r] = eye.r[r][0] * p[0] + eye.r[r][1] * p[1] + eye.r[r][2] * p[2] + eye.t[r]; }
    return o;
}
/* a wheel: o is the car's, so what it is fixed to */
static mat_t wheel(const mat_t *o, float x, float y, float z, float steer, float spin, bool other)
{
    const float s = sinf(steer), c = cosf(steer), sp = sinf(spin), cp = cosf(spin), f = other ? -1 : 1;          /* the other side's is turned round */
    const float m[3][3] = { { c * f, s * sp, s * cp * f }, { 0, cp, -sp * f }, { -s * f, c * sp, c * cp * f } }; mat_t w;
    for (int r = 0; r < 3; r++) { for (int k = 0; k < 3; k++) w.r[r][k] = o->r[r][0] * m[0][k] + o->r[r][1] * m[1][k] + o->r[r][2] * m[2][k]; w.t[r] = o->t[r] + (o->r[r][0] * x + o->r[r][1] * y + o->r[r][2] * z) * .25f; }
    return w;
}
/* like glCallList, without emptying the cache first: whoever writes to a list does that */
static void draw_at(const uint32_t *l)
{
    if (!l[0]) return;
    while (DMA_CR(0) & DMA_BUSY); while ((DMA_CR(1) | DMA_CR(2) | DMA_CR(3)) & DMA_BUSY);
    DMA_SRC(0) = (uint32_t)(l + 1); DMA_DEST(0) = (uint32_t)&GFX_FIFO; DMA_CR(0) = DMA_FIFO | l[0]; while (DMA_CR(0) & DMA_BUSY);
}
static void draw(uint32_t at) { if (at != 0xffffffff) draw_at((const uint32_t *)(lists + at)); }
static void draw_area(uint32_t at) { draw_at((const uint32_t *)(alists + at)); }

/* a piece of the world. Those of the highway are measured from a middle of their own */
static void piece(const chunk_t *c, uint32_t list)
{
    if (list == 0xffffffff) return; if (!c->ox && !c->oz) { draw_area(list); return; }
    MATRIX_PUSH = 0; MATRIX_TRANSLATE = c->ox * 64; MATRIX_TRANSLATE = 0; MATRIX_TRANSLATE = c->oz * 64; draw_area(list); MATRIX_POP = 1;
}
#define MOST 1900           /* the hardware has room for 2048 polygons a picture */
static int order[700], dist[700];

static int side[5][4];        /* planes through the eye: n . p >= 0 inside, in 1/1024 */
static uint8_t shown[NPCS];
/* everybody else: near ones in full, then a simpler one */
static void others(const camera_t *cam)
{
    const uint32_t *model = AT(S_MODEL);
    for (int k = 0; k < NPCS; k++) {
        const npc_t *c = &npc[k]; shown[k] = 0; if (!c->on) continue;
        const float x = c->x - cam->x, y = c->y - cam->y, z = c->z - cam->z; if (fabsf(x) > 180 || fabsf(z) > 180 || (x * x + z * z < 3.3f * 3.3f && fabsf(y) < 4)) continue;      /* nor one that sits on the camera */
        const int X = x * 16, Y = y * 16, Z = z * 16; bool in = true; for (int q = 0; q < 5 && in; q++) in = side[q][0] * X + side[q][1] * Y + side[q][2] * Z > -3 * 16 * 1400;
        if (!in) continue;
        mat_t o; const float A[3] = { c->ch, c->gx * c->ch - c->gz * c->sh, -c->sh }, B[3] = { -c->gx, 1, -c->gz }, C[3] = { c->sh, c->gx * c->sh + c->gz * c->ch, c->ch }, p[3] = { c->x * .25f, c->y * .25f, c->z * .25f };
        for (int r = 0; r < 3; r++) { const float *e = eye.r[r]; o.r[r][0] = e[0] * A[0] + e[1] * A[1] + e[2] * A[2]; o.r[r][1] = e[0] * B[0] + e[1] + e[2] * B[2]; o.r[r][2] = e[0] * C[0] + e[1] * C[1] + e[2] * C[2]; o.t[r] = e[0] * p[0] + e[1] * p[1] + e[2] * p[2] + eye.t[r]; }
        const bool far = x * x + z * z > 42 * 42; shown[k] = far ? 2 : 1; load(&o, 1); if (k < RIVALS) draw_at(far ? far_list[k] : near_list[k]); else if (k >= COP) draw_at(far ? cop_far : cop_near); else draw(model[(c->look - RIVALS) * 2 + far]); sent += far ? 40 : 150;
    }
}

/* a flat piece of light, of one colour; see-through */
static void sheet(const float (*p)[3], int n) { GFX_BEGIN = GL_QUADS; for (int k = 0; k < n; k++) { GFX_VERTEX16 = ((int)(p[k][1] * 64) << 16) | ((int)(p[k][0] * 64) & 0xffff); GFX_VERTEX16 = (int)(p[k][2] * 64) & 0xffff; } }
static void gate(float x, float z, float sh, float ch, float half, u16 colour)
{
    GFX_COLOR = colour; const float y = city_height(x, z);
    for (int s = -1; s < 2; s += 2) { const float a = x + ch * half * s, b = z - sh * half * s, c = x + ch * (half - .5f) * s, d = z - sh * (half - .5f) * s; const float q[4][3] = { { a, y, b }, { c, y, d }, { c, y + 6, d }, { a, y + 6, b } }; sheet(q, 4); }
    const float a = ch * half, b = sh * half, q[4][3] = { { x - a, y + 5, z + b }, { x + a, y + 5, z - b }, { x + a, y + 6, z - b }, { x - a, y + 6, z + b } }; sheet(q, 4);
}
static struct { float x, z, sh, ch; int X, Z; } start[EVENTS + 3]; static int near_gate = -1; static float near_d;       /* where the races begin; the last but one is where the boss waits */
static float shop_d = 1e9f; static int near_shop; static bool title = true;
#define best me.best
static bool has(const uint8_t *b, int k) { return b[k >> 3] >> (k & 7) & 1; }
static int found(const uint8_t *b, int n) { int c = 0; for (int k = 0; k < n; k++) c += has(b, k); return c; }
/* ---- the campaign: how far each goal of the chapter is */
static int goal_at(const goal_t *g, int k)
{
    const ride_t r = ride(me.cur); int n = 0, least = 9; for (int p = 0; p < NUM_PARTS; p++) { n += r.part[p]; if (r.part[p] < least) least = r.part[p]; }
    switch (g->kind) {
    case G_LEVELS: return n; case G_ALL: return least; case G_PERF: { const carspec_t s = ride_spec(me.cur, &r); return score_perf(&s); } case G_CASH: return found(me.cash_found, NUM_CASH);
    case G_HEAVY: for (int v = 0; v < NUM_VEHICLES; v++) if (me.own >> v & 1 && vehicle_class(v) == CLASS_HEAVY) return 1; return 0;
    case G_PLUS: return ride_grade(me.cur, &r) >= GRADE(TIER_A, 1);
    case G_CUP: n = 0; for (int q = 0; q < 8; q++) for (int c = 0; c < 3; c++) n += (me.cups[q] >> 2 * c & 3) == 3; return n;
    default: return me.count[k]; }
}
static bool goal_done(int k) { const goal_t *g = &CHAPTER[me.chapter].goal[k]; return me.chapter >= CHAPTERS || !g->kind || (me.count[k] & 0x8000) || goal_at(g, k) >= g->n; }
static bool boss_open(void) { if (me.chapter >= CHAPTERS) return false; for (int k = 0; k < 4; k++) if (!goal_done(k)) return false; return true; }
static bool boss_fits(void) { const chapter_t *c = &CHAPTER[me.chapter]; return my_tier >= c->tier && (!c->cls || c->cls == my_class); }
/* something happened that a goal may count. A goal once reached stays reached */
static bool story_note(int kind, int event)
{
    if (me.chapter >= CHAPTERS) return false; bool news = false; const event_t *e = &EVENT[event]; const bool again = kind == G_WIN && has(me.won, event); 
    for (int k = 0; k < 4; k++) {
        const goal_t *g = &CHAPTER[me.chapter].goal[k]; if (!g->kind || me.count[k] & 0x8000) continue;
        if (g->kind == kind && (kind != G_WIN || (!again && g->types >> e->kind & 1 && (!g->cls || g->cls == e->cls) && e->tier >= g->tier && (!g->hw || e->layout)))) me.count[k]++;
        if (goal_done(k)) { me.count[k] |= 0x8000; news = true; }
    }
    if (kind == G_WIN) me.won[event >> 3] |= 1 << (event & 7); return news;
}
static void boss_make(void)
{
    const chapter_t *c = &CHAPTER[me.chapter]; event_t *e = &EVENT[BOSS]; if (me.chapter >= CHAPTERS) return; const int tier = my_tier > c->tier ? my_tier : c->tier, cls = c->cls ? c->cls : my_class;
    *e = (event_t){ .name = c->crew, .who = { c->boss, "", "" }, .kind = c->kind, .cls = cls, .tier = tier, .n = c->n, .laps = c->laps, .dist = c->dist_m, .hard = c->hard, .prize = c->cash, .rep = c->rep, .veh = { race_vehicle(cls, tier, c->pick) }, .layout = c->layout }; memcpy(e->at, c->at, sizeof e->at);
    race_spot(BOSS, &start[BOSS].x, &start[BOSS].z, &start[BOSS].sh, &start[BOSS].ch); start[BOSS].X = start[BOSS].x * 8; start[BOSS].Z = start[BOSS].z * 8;
}
static bool bossy;          /* the boss waits; looked at now and then, it takes a while to find out */
static void starts(void)
{
    for (int k = 0; k < EVENTS; k++) {          /* two that begin at the same place stand one behind the other */
        race_spot(k, &start[k].x, &start[k].z, &start[k].sh, &start[k].ch); const float sh = start[k].sh, ch = start[k].ch;
        for (int q = 0, again = 0; q < k && again < 4; q++) if (EVENT[q].cls == EVENT[k].cls && EVENT[q].tier == EVENT[k].tier && fabsf(start[q].x - start[k].x) + fabsf(start[q].z - start[k].z) < 14) { start[k].x += sh * 18; start[k].z += ch * 18; q = -1; again++; }
        start[k].X = start[k].x * 8; start[k].Z = start[k].z * 8;
    }
}
static void nearest(void)
{
    static int X[SHOPS], Z[SHOPS]; if (!X[0]) for (int k = 0; k < SHOPS; k++) { X[k] = SHOP[k].x * 8; Z[k] = SHOP[k].z * 8; }        /* in 1/8 m */
    const int x = car.x * 8, z = car.z * 8, n = nset + bossy; int least = 1 << 30, gate = 1 << 30;
    for (int k = 0; k < SHOPS; k++) { const int a = x - X[k], b = z - Z[k]; if (abs(a) > 8000 || abs(b) > 8000) continue; const int d = a * a + b * b; if (d < least) { least = d; near_shop = k; } }
    for (int q = 0; q < n; q++) { const int k = q < nset ? set[q] : BOSS, a = x - start[k].X, b = z - start[k].Z; if (abs(a) > 16000 || abs(b) > 16000) continue; const int d = a * a + b * b; if (d < gate) { gate = d; near_gate = k; } }
    shop_d = least * (1 / 64.f); near_d = gate * (1 / 64.f);
}
/* ---- the signs of light: flat shapes out of four-cornered pieces, in 1/10 m, which turn on the spot */
enum { I_SPRINT, I_CIRCUIT, I_DRAG, I_SPEED, I_BOSS, I_DUEL, I_CASH, I_TIP, I_HOME, I_TUNE, I_CUP, I_WING, I_SPEAKER, I_WEAVE, I_RIM, I_LAMP, I_HOP, ICONS };
static const int8_t QUADS[][8] = {
    { -14, 10, -8, 10, 2, 0, -4, 0 }, { -4, 0, 2, 0, -8, -10, -14, -10 }, { -2, 10, 4, 10, 14, 0, 8, 0 }, { 8, 0, 14, 0, 4, -10, -2, -10 },       /* >> */
    { -5, 12, 5, 12, 3, 8, -3, 8 }, { 5, 12, 12, 5, 8, 3, 3, 8 }, { 12, 5, 12, -5, 8, -3, 8, 3 }, { 12, -5, 5, -12, 3, -8, 8, -3 }, { 5, -12, -5, -12, -3, -8, 3, -8 }, { -5, -12, -12, -5, -8, -3, -3, -8 }, { -12, -5, -12, 5, -8, 3, -8, -3 }, { -12, 5, -5, 12, -3, 8, -8, 3 },    /* a ring */
    { -12, 12, -6, 12, -6, 6, -12, 6 }, { 0, 12, 6, 12, 6, 6, 0, 6 }, { -6, 6, 0, 6, 0, 0, -6, 0 }, { 6, 6, 12, 6, 12, 0, 6, 0 }, { -12, 0, -6, 0, -6, -6, -12, -6 }, { 0, 0, 6, 0, 6, -6, 0, -6 },          /* chequers */
    { -1, 1, 6, 8, 8, 6, 1, -1 },                                                                                         /* the needle in the ring */
    { -12, -8, 12, -8, 12, -4, -12, -4 }, { -12, -4, -4, -4, -12, 9, -12, 9 }, { -6, -4, 6, -4, 0, 12, 0, 12 }, { 4, -4, 12, -4, 12, 9, 12, 9 },             /* a crown */
    { -12, 10, -8, 12, 12, -8, 8, -10 }, { 8, 12, 12, 10, -8, -10, -12, -8 },                                         /* crossed */
    { -2, 10, 2, 10, 2, -10, -2, -10 }, { -7, 8, 7, 8, 7, 4, -7, 4 }, { -7, 2, 7, 2, 7, -2, -7, -2 }, { -7, -4, 7, -4, 7, -8, -7, -8 }, { -7, 4, -3, 4, -3, 2, -7, 2 }, { 3, -2, 7, -2, 7, -4, 3, -4 },     /* $ */
    { -2, 12, 2, 12, 2, 8, -2, 8 }, { -2, 5, 2, 5, 2, -10, -2, -10 },                                                     /* i */
    { -14, 2, 14, 2, 0, 13, 0, 13 }, { -10, 2, -4, 2, -4, -10, -10, -10 }, { 4, 2, 10, 2, 10, -10, 4, -10 }, { -4, 2, 4, 2, 4, -2, -4, -2 },           /* a house */
    { -12, 9, 12, 9, 12, 7, -12, 7 }, { -6, 12, -2, 12, -2, 4, -6, 4 }, { -12, 1, 12, 1, 12, -1, -12, -1 }, { 4, 4, 8, 4, 8, -4, 4, -4 }, { -12, -7, 12, -7, 12, -9, -12, -9 }, { -8, -4, -4, -4, -4, -12, -8, -12 },  /* sliders */
    { -8, 12, 8, 12, 4, 0, -4, 0 }, { -2, 0, 2, 0, 2, -8, -2, -8 }, { -7, -8, 7, -8, 7, -12, -7, -12 }, { -13, 10, -8, 10, -8, 4, -11, 4 }, { 8, 10, 13, 10, 11, 4, 8, 4 },
    { -14, 8, 14, 8, 12, 4, -12, 4 }, { -9, 4, -6, 4, -6, -6, -9, -6 }, { 6, 4, 9, 4, 9, -6, 6, -6 }, { -15, 11, -12, 11, -12, 1, -15, 1 }, { 12, 11, 15, 11, 15, 1, 12, 1 },          /* a wing */
    { -12, 4, -7, 4, -7, -4, -12, -4 }, { -7, 4, 1, 11, 1, -11, -7, -4 }, { 4, 5, 6, 5, 6, -5, 4, -5 }, { 9, 9, 11, 9, 11, -9, 9, -9 },           /* a speaker */
    { 0, 12, 5, 7, 0, 2, -5, 7 }, { -7, 5, -2, 0, -7, -5, -12, 0 }, { 7, 5, 12, 0, 7, -5, 2, 0 }, { 0, -2, 5, -7, 0, -12, -5, -7 },         /* weave */
    { -2, 9, 2, 9, 2, -9, -2, -9 }, { -9, 2, 9, 2, 9, -2, -9, -2 },                                                          /* spokes in the ring */
    { -12, 6, -4, 9, -4, -9, -12, -6 }, { 0, 7, 12, 9, 12, 6, 0, 4 }, { 0, 2, 12, 2, 12, -2, 0, -2 }, { 0, -4, 12, -6, 12, -9, 0, -7 },          /* a lamp */
    { -7, 3, 7, 3, 0, 12, 0, 12 }, { -3, 3, 3, 3, 3, -4, -3, -4 }, { -12, -7, 12, -7, 12, -11, -12, -11 } };          /* up */          /* a cup */
static const uint8_t ICON_AT[ICONS][2] = { { 0, 4 }, { 4, 8 }, { 12, 6 }, { 4, 8 }, { 19, 4 }, { 23, 2 }, { 25, 6 }, { 31, 2 }, { 33, 4 }, { 37, 6 }, { 43, 5 }, { 48, 5 }, { 53, 4 }, { 57, 4 }, { 4, 8 }, { 63, 4 }, { 67, 3 } };
static void icon(int k, float x, float y, float z, float c, float s, float size, u16 colour)
{
    GFX_COLOR = colour; GFX_BEGIN = GL_QUADS; const int X = x * 64, Y = y * 64, Z = z * 64, C = c * size * 6.4f * 256, S = s * size * 6.4f * 256, V = size * 6.4f * 256;
    for (int p = 0; p < 2; p++) { int at = ICON_AT[k][0], n = ICON_AT[k][1]; if (p) { if (k == I_RIM) at = 61, n = 2; else if (k == I_SPEED) at = 18, n = 1; else break; } for (; n--; at++) for (int q = 0; q < 4; q++) { const int u = QUADS[at][q * 2], v = QUADS[at][q * 2 + 1]; GFX_VERTEX16 = (Y + (v * V >> 8)) << 16 | ((X + (u * C >> 8)) & 0xffff); GFX_VERTEX16 = (Z + (u * S >> 8)) & 0xffff; } }
}
#define SHOP_MORE RGB15(31, 13, 26), RGB15(21, 15, 31), RGB15(23, 25, 27), RGB15(31, 26, 15), RGB15(16, 28, 31), RGB15(18, 31, 11)
static const u16 KIND_CLR[] = { RGB15(7, 28, 31), RGB15(15, 31, 15), RGB15(31, 25, 6), RGB15(31, 17, 5), RGB15(31, 6, 6) };
static int near_find(int *far)          /* the nearest hidden thing, as its number or -1 */
{
    int b = -1, least = 1 << 30; const int x = car.x * 4, z = car.z * 4; for (int k = 0; k < NUM_CASH + NUM_TIPS; k++) { const bool t = k >= NUM_CASH; const int q = t ? k - NUM_CASH : k; const int16_t *p = t ? TIP_AT[q] : CASH_AT[q]; const int a = x - p[0] * 4, c = z - p[1] * 4, d = a * a + c * c; if (d < least && !has(t ? me.tips_found : me.cash_found, q)) { least = d; b = k; } } *far = least >> 4; return b;
}
#define CHALLENGER (COP - 1)            /* this one of the traffic is a rival who wants a race */
static bool challenger(void) { const npc_t *c = &npc[CHALLENGER]; return race.state == FREE && c->on && !c->way && !c->loose && !police.chase; }
/* the game's name, right before the eye */
static void logo(void)
{
    MATRIX_CONTROL = GL_PROJECTION; MATRIX_IDENTITY = 0; MATRIX_CONTROL = GL_MODELVIEW; MATRIX_IDENTITY = 0; GFX_POLY_FORMAT = POLY_ALPHA(31) | POLY_ID(7) | POLY_CULL_NONE; GFX_TEX_FORMAT = TEX_LOGO; GFX_PAL_FORMAT = PAL_LOGO; GFX_COLOR = 0x7fff; GFX_BEGIN = GL_QUADS;
    for (int k = 0; k < 4; k++) { const bool r = k == 1 || k == 2, d = k > 1; GFX_TEX_COORD = TEXTURE_PACK((r ? 256 : 0) << 4, (d ? 128 : 0) << 4); GFX_VERTEX16 = ((d ? -900 : 3850) << 16) | ((r ? 3600 : -3600) & 0xffff); GFX_VERTEX16 = 0; }
}
static void holograms(void)
{
    GFX_TEX_FORMAT = 0; GFX_POLY_FORMAT = POLY_ALPHA(18) | POLY_ID(40) | POLY_CULL_NONE; static int tick; tick++;
    if (title) { logo(); return; }
    const float turn = tick * .03f, tc = cosf(turn), ts = sinf(turn), bob = sinf(tick * .05f) * .12f;
    if (race.state == FREE && in_city(car.x, car.z)) for (int s = 0; s < SPOTS; s++) {      /* the bubbles one can hide in */
        const float X = SPOT[s][0], Z = SPOT[s][1]; if ((X - car.x) * (X - car.x) + (Z - car.z) * (Z - car.z) > (police.chase ? 170 * 170 : 110 * 110)) continue;
        static int16_t D[4][11][3]; if (!D[0][0][0]) for (int r = 0; r < 4; r++) for (int k = 0; k < 11; k++) { const float a = k * PI / 5 + .01f, e = r * .5f; D[r][k][0] = cosf(a) * cosf(e) * 352; D[r][k][1] = sinf(e) * 300; D[r][k][2] = sinf(a) * cosf(e) * 352; }
        const int x0 = X * 64, y0 = city_height(X, Z) * 64 + 4, z0 = Z * 64, lit = tick >> 3 & 3; const bool used = spot_rest[s] > 0;
        for (int r = 0; r < 3; r++) { GFX_COLOR = used ? RGB15(20, 11, 12) : police.chase && r == lit ? RGB15(24, 31, 29) : RGB15(8, 31, 22); GFX_BEGIN = GL_QUAD_STRIP; for (int k = 0; k < 11; k++) for (int u = 0; u < 2; u++) { const int16_t *p = D[r + u][k]; GFX_VERTEX16 = (y0 + p[1]) << 16 | ((x0 + p[0]) & 0xffff); GFX_VERTEX16 = (z0 + p[2]) & 0xffff; } }
    }
    if (race.state == FREE) for (int s = 0; s < SHOPS; s++) {       /* a shop's: its sign of light turns over a ring */
        const float X = SHOP[s].x, Z = SHOP[s].z; if ((X - car.x) * (X - car.x) + (Z - car.z) * (Z - car.z) > 170 * 170) continue;
        static const u16 CLR[SHOPS] = { RGB15(13, 22, 31), RGB15(31, 12, 8), RGB15(12, 31, 22), RGB15(31, 26, 13), RGB15(22, 15, 31), RGB15(31, 26, 11), SHOP_MORE }; const float y = city_height(X, Z); GFX_COLOR = CLR[s];
        static int16_t C[24][2]; if (!C[0][0]) for (int k = 0; k < 24; k++) { const float a = (k >> 1) * PI / 6 + (k & 1) * PI / 9 + .01f; C[k][0] = cosf(a) * 288; C[k][1] = sinf(a) * 288; }
        const int x0 = X * 64, y0 = y * 64 + 6, z0 = Z * 64, rc = cosf(tick * .01f) * 256, rs = sinf(tick * .01f) * 256; GFX_BEGIN = GL_QUADS;
        for (int k = 0; k < 12; k++) for (int v = 0; v < 4; v++) { const int16_t *p = C[k * 2 + (v == 1 || v == 2)]; GFX_VERTEX16 = (y0 + (v > 1 ? 52 : 0)) << 16 | ((x0 + ((p[0] * rc - p[1] * rs) >> 8)) & 0xffff); GFX_VERTEX16 = (z0 + ((p[0] * rs + p[1] * rc) >> 8)) & 0xffff; }
        if (s >= GARAGE) { icon(s == GARAGE ? I_HOME : s == TUNER ? I_TUNE : I_CUP + s - CUP, X, y + 3.6f + bob, Z, tc, ts, 1.6f, CLR[s]); continue; }
        const mat_t m = placed(X, y + (s ? 3.4f : 2.6f) + bob, Z, tick * .025f, 0, 0); load(&m, 1); draw(((const uint32_t *)AT(S_FLEET))[NUM_VEHICLES + s]); load(&eye, 16); GFX_TEX_FORMAT = 0; GFX_POLY_FORMAT = POLY_ALPHA(18) | POLY_ID(40) | POLY_CULL_NONE;
    }
    if (race.state == FREE) {       /* every race for this vehicle: a gate across the street, and the sign of its kind over it */
        for (int q = 0; q < nset + bossy; q++) {
            const int k = q < nset ? set[q] : BOSS; const int a = start[k].X - (int)(car.x * 8), b = start[k].Z - (int)(car.z * 8); if (abs(a) > 1700 || abs(b) > 1700) continue;
            const int kind = k == BOSS ? I_BOSS : EVENT[k].kind; const bool shut = k != BOSS && me.rep < EVENT[k].need; const u16 c = shut ? RGB15(13, 13, 15) : KIND_CLR[kind]; const float y = city_height(start[k].x, start[k].z);
            if (!shut) gate(start[k].x, start[k].z, start[k].sh, start[k].ch, EVENT[k].layout ? 7 : 6, c); icon(kind, start[k].x, y + 3 + bob, start[k].z, tc, ts, 1.5f, c);
        }
        const int cx = car.x, cz = car.z; if (in_city(car.x, car.z)) for (int k = 0; k < NUM_CASH + NUM_TIPS; k++) {
            const bool t = k >= NUM_CASH; const int q = t ? k - NUM_CASH : k; const int16_t *p = t ? TIP_AT[q] : CASH_AT[q]; const int a = p[0] - cx, b = p[1] - cz; if (a * a + b * b > 120 * 120 || has(t ? me.tips_found : me.cash_found, q)) continue;
            icon(t ? I_TIP : I_CASH, p[0], city_height(p[0], p[1]) + 1.5f + bob, p[1], tc, ts, .9f, t ? RGB15(31, 23, 7) : RGB15(11, 31, 15));
        }
        if (challenger() && shown[CHALLENGER]) { const npc_t *c = &npc[CHALLENGER]; icon(I_DUEL, c->x, c->y + 3 + bob, c->z, tc, ts, .9f, RGB15(31, 8, 8)); }
        return;
    }
    if (race.state == DONE) return;
    const int at = race.at / STEP, line = race.line / STEP; if ((line - at) * STEP < 240) gate(race.x[line], race.z[line], race.sx[line], race.sz[line], 7, RGB15(31, 26, 6));
    if (EVENT[race.event].kind == SPEED && race.gate < 3) { const int g = race_gate(race.gate) / STEP; if ((g - at) * STEP < 260) { gate(race.x[g], race.z[g], race.sx[g], race.sz[g], 7.5f, RGB15(31, 17, 5)); icon(I_SPEED, race.x[g], city_height(race.x[g], race.z[g]) + 7.5f, race.z[g], race.sz[g], -race.sx[g], 1, RGB15(31, 17, 5)); } }
    for (int c = 0; c < race.corners; c++) {        /* three arrows across the far side of the next crossing, lit one after another */
        const typeof(race.turn[0]) *t = &race.turn[c]; if (t->k < at || t->k - at > 50) continue;
        const float w = 13, x = t->x + t->dx * w, z = t->z + t->dz * w, y = city_height(x, z) + 3.2f;
        for (int a = -1; a < 2; a++) {
            GFX_COLOR = (tick >> 3) % 3 == a + 1 ? RGB15(28, 31, 31) : RGB15(3, 20, 31); const float o = a * 4.2f;
            #define P(u, v) { x + t->ex * (o + (u)), y + (v), z + t->ez * (o + (u)) }
            const float q[8][3] = { P(-1.6f, 2), P(-.2f, 2), P(1.6f, 0), P(.2f, 0), P(.2f, 0), P(1.6f, 0), P(-.2f, -2), P(-1.6f, -2) }; sheet(q, 8);
        }
        break;
    }
}

/* one of the dealer's vehicles: body on its springs, wheels on the floor */
static void vehicle(int v, const mat_t *at, const mat_t *floor, float steer, float spin_f, float spin_r)
{
    load(at, 1); draw_at(body); const float k = GEO[v].r / .31f, fat = k > 1.19f ? 1.25f : 1, wide = fat + .28f * worn.wide, track = GEO[v].track + (worn.kit % 3 == 2 ? .075f : 0);
    for (int q = 0; q < GEO[v].wheels; q++) {
        const bool rear = q & 2, other = q & 1; const float in = GEO[v].wheels == 3 && rear ? -.1f * wide : track;
        mat_t w = wheel(floor, other ? -in : in, GEO[v].r, rear ? GEO[v].rear : GEO[v].front, rear ? 0 : steer, rear ? spin_r : spin_f, other); for (int r = 0; r < 3; r++) { w.r[r][0] *= wide; w.r[r][1] *= k; w.r[r][2] *= k; } load(&w, 1); draw_at(wheel_list);
    }
}
/* light under the car on the road; its floor is the matrix that is loaded */
static void neon(int y)
{
    if (!worn.neon) return; const uint8_t *c = NEON[worn.neon & 7].c; GFX_TEX_FORMAT = TEX_GLOW; GFX_PAL_FORMAT = PAL_GLOW; GFX_COLOR = RGB15(c[0] >> 3, c[1] >> 3, c[2] >> 3);
    for (int e = 0; e < 2; e++, y += 6) { GFX_POLY_FORMAT = POLY_ALPHA(31) | POLY_ID(50 + e) | POLY_CULL_NONE; GFX_BEGIN = GL_QUADS; const int L = (e ? 2.9f : 3.7f) * 1024, W = (e ? 1.6f : 2.3f) * 1024; for (int k = 0; k < 4; k++) { const bool a = k == 1 || k == 2, b = k > 1; GFX_TEX_COORD = TEXTURE_PACK((a ? 32 : 0) << 4, (b ? 32 : 0) << 4); GFX_VERTEX16 = (y << 16) | ((a ? W : -W) & 0xffff); GFX_VERTEX16 = (b ? L : -L) & 0xffff; } }
}
static inline int f16(float v) { return (int)(v * 16); }
/* a square that faces the camera, its middle in 1/64 m. Whole numbers only: there are dozens */
static int rx, ry, rz, ux, uy, uz;          /* the picture's right and up, times 1024 */
static void facing(void) { rx = eye.r[0][0] * 1024; ry = eye.r[0][1] * 1024; rz = eye.r[0][2] * 1024; ux = eye.r[1][0] * 1024; uy = eye.r[1][1] * 1024; uz = eye.r[1][2] * 1024; }
static void spot64(int x, int y, int z, int size)
{
    const int ax = rx * size >> 10, ay = ry * size >> 10, az = rz * size >> 10, bx = ux * size >> 10, by = uy * size >> 10, bz = uz * size >> 10;
    #define CORNER(a, b, s, t) GFX_TEX_COORD = TEXTURE_PACK((s) << 4, (t) << 4); GFX_VERTEX16 = ((y a ay b by) << 16) | ((x a ax b bx) & 0xffff); GFX_VERTEX16 = (z a az b bz) & 0xffff;
    GFX_BEGIN = GL_QUADS; CORNER(-, -, 0, 32) CORNER(+, -, 32, 32) CORNER(+, +, 32, 0) CORNER(-, +, 0, 0)
}
static void spot(const float *p, float size) { spot64(p[0] * 64, p[1] * 64, p[2] * 64, size * 64); }

/* wet streets: a lamp shows again where the eye would see it in the road, drawn out towards the viewer. The road is taken for a plane through the wheels */
static struct { int x, y, z, gx, gz, ex, ez, eh; int fx, fz; } wet;
static void wet_start(const camera_t *cam)
{
    const ground_t g = city_surface(car.x, car.y, car.z); wet.x = f16(car.x); wet.y = f16(g.y); wet.z = f16(car.z); wet.gx = g.gx * 1024; wet.gz = g.gz * 1024; wet.ex = f16(cam->x); wet.ez = f16(cam->z);
    wet.eh = f16(cam->y) - wet.y - ((wet.gx * (wet.ex - wet.x) + wet.gz * (wet.ez - wet.z)) >> 10); const float l = 1 / sqrtf(eye.r[2][0] * eye.r[2][0] + eye.r[2][2] * eye.r[2][2]); wet.fx = -eye.r[2][0] * l * 1024; wet.fz = -eye.r[2][2] * l * 1024;
}
static bool gleam(int x, int y, int z, int size, int alpha, int id)
{
    const int h = y - wet.y - ((wet.gx * (x - wet.x) + wet.gz * (z - wet.z)) >> 10); if (h < 6 || h > 16 * 16 || wet.eh < 8 || alpha < 2) return false;
    const int t = (wet.eh << 10) / (wet.eh + h), px = wet.ex + ((x - wet.ex) * t >> 10), pz = wet.ez + ((z - wet.ez) * t >> 10), py = wet.y + ((wet.gx * (px - wet.x) + wet.gz * (pz - wet.z)) >> 10), w = size * 7 >> 3, l = size * 3;
    GFX_POLY_FORMAT = POLY_ALPHA(alpha) | POLY_ID(id) | POLY_CULL_NONE; GFX_BEGIN = GL_QUADS;
    for (int k = 0; k < 4; k++) {       /* in 1/64 m from here */
        const int a = k == 1 || k == 2 ? w : -w, b = k > 1 ? l : -l, ox = (-wet.fz * a + wet.fx * b) >> 10, oz = (wet.fx * a + wet.fz * b) >> 10; GFX_TEX_COORD = TEXTURE_PACK((k == 1 || k == 2 ? 32 : 0) << 4, (k > 1 ? 32 : 0) << 4);
        GFX_VERTEX16 = ((py * 4 + 5 + ((wet.gx * ox + wet.gz * oz) >> 10)) << 16) | ((px * 4 + ox) & 0xffff); GFX_VERTEX16 = (pz * 4 + oz) & 0xffff;
    }
    return true;
}

static void scene(const camera_t *cam, bool braking)
{
    float f[3] = { cam->tx - cam->x, cam->ty - cam->y, cam->tz - cam->z }; const float fl = 1 / sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); for (int k = 0; k < 3; k++) f[k] *= fl;
    const float hl = 1 / sqrtf(f[0] * f[0] + f[2] * f[2]), r0[3] = { -f[2] * hl, 0, f[0] * hl }, u0[3] = { r0[1] * f[2] - r0[2] * f[1], r0[2] * f[0] - r0[0] * f[2], r0[0] * f[1] - r0[1] * f[0] }, cr = cosf(cam->roll), sr = sinf(cam->roll);
    for (int k = 0; k < 3; k++) { eye.r[0][k] = r0[k] * cr - u0[k] * sr; eye.r[1][k] = u0[k] * cr + r0[k] * sr; eye.r[2][k] = -f[k]; }
    for (int k = 0; k < 3; k++) eye.t[k] = -(eye.r[k][0] * cam->x + eye.r[k][1] * cam->y + eye.r[k][2] * cam->z) * .25f;
    MATRIX_CONTROL = GL_PROJECTION; MATRIX_IDENTITY = 0; gluPerspectivef32((int)(cam->fov * (32768 / (2 * PI))), 5461, 819, floattof32(150));
    const int from = far_m * .28f / 4 * 8, step = 6; glFogShift(step); glFogOffset(CLAMP((int)(far_m * 2) - 512, from, 0x7fff));
    for (int k = 0; k < 32; k++) glFogDensity(k, k * 4 + 3);

    /* the car first: what comes last is lost when there is too much */
    const mat_t tilted = placed(car.x, car.y + HYD_LIFT + hyd_air, car.z, car.h, car.tpitch + car.pitch + HYD_PITCH, car.troll + car.roll + HYD_ROLL);
    if (view != 2) {
        const mat_t floor = placed(car.x, car.y + hyd_air, car.z, car.h, car.tpitch, car.troll); vehicle(me.cur, &tilted, &floor, car.steer, car.spin_f, car.spin_r);
    }

    const float ty = tanf(cam->fov * .5f), tx = ty * (4 / 3.f);
    for (int k = 0; k < 3; k++) { const float *R = eye.r[0], *U = eye.r[1], *B = eye.r[2]; side[0][k] = (R[k] - B[k] * tx) * 1024; side[1][k] = (-R[k] - B[k] * tx) * 1024; side[2][k] = (U[k] - B[k] * ty) * 1024; side[3][k] = (-U[k] - B[k] * ty) * 1024; side[4][k] = -B[k] * 1024; }
    sent = body_poly + 80; others(cam);

    PROF(2);
    load(&eye, 16);
    /* which pieces of the city are in the picture, the near ones first */
    const int cx = CLAMP((int)((cam->x - plan_city.x0) / 24), 0, cw - 1), cz = CLAMP((int)((cam->z - plan_city.z0) / 24), 0, ch - 1); const uint32_t *bits = see + (cz * cw + cx) * nw;
    const int ex = f16(cam->x), ey = f16(cam->y), ez = f16(cam->z), farthest = f16(far_m), nearest = f16(75);
    int n = 0;
    const bool up = cam->x < -441 || cam->x > 421 || cam->z < -385 || cam->z > 450 || city_aloft(cam->x, cam->y, cam->z);
    for (int k = 0; k < nchunk; k++) {
        if (k < ncity && !up && !(bits[k >> 5] >> (k & 31) & 1)) continue;
        const chunk_t *c = &chunk[k]; if (c->lo[0] - ex > farthest || ex - c->hi[0] > farthest || c->lo[2] - ez > farthest || ez - c->hi[2] > farthest) continue;
        const int lo[3] = { c->lo[0] - ex, c->lo[1] - ey, c->lo[2] - ez }, hi[3] = { c->hi[0] - ex, c->hi[1] - ey, c->hi[2] - ez }; bool in = true;
        for (int q = 0; q < 5 && in; q++) in = side[q][0] * (side[q][0] > 0 ? hi[0] : lo[0]) + side[q][1] * (side[q][1] > 0 ? hi[1] : lo[1]) + side[q][2] * (side[q][2] > 0 ? hi[2] : lo[2]) >= 0;
        if (!in) continue;
        const int dx = lo[0] > 0 ? lo[0] : hi[0] < 0 ? -hi[0] : 0, dz = lo[2] > 0 ? lo[2] : hi[2] < 0 ? -hi[2] : 0, d = dx > dz ? dx + dz / 2 : dz + dx / 2; if (d > farthest) continue;
        int j = n++; while (j && dist[j - 1] > d) { dist[j] = dist[j - 1]; order[j] = order[j - 1]; j--; } dist[j] = d; order[j] = k;
    }
    PROF(3);
    for (int k = 0; k < n; k++) {
#ifdef SKIP
        if (order[k] >= SKIP && order[k] <= SKIPB) continue;
#endif
        piece(&chunk[order[k]], chunk[order[k]].list); sent += chunk[order[k]].npoly; }
    for (int k = 0; k < n && dist[k] < nearest; k++) { piece(&chunk[order[k]], chunk[order[k]].near); sent += chunk[order[k]].nnear; }

    PROF(4);
    mat_t dome = eye; dome.t[0] = dome.t[1] = dome.t[2] = 0; load(&dome, 16); draw(world_bin[HEAD - 3]);

    /* what shines through: the car's shadow, the lamps and the neon, the brake lights */
    if (view != 2) {
        const mat_t floor = placed(car.x, car.air > 0 ? city_surface(car.x, car.y, car.z).y : car.y, car.z, car.h, car.tpitch, car.troll); load(&floor, 1);
        GFX_POLY_FORMAT = POLY_ALPHA(26) | POLY_ID(1) | POLY_CULL_NONE; GFX_TEX_FORMAT = TEX_SHADOW; GFX_PAL_FORMAT = PAL_SHADOW; GFX_COLOR = 0; GFX_BEGIN = GL_QUADS;
        static const int8_t Q[4][4] = { { -1, 1, 0, 0 }, { 1, 1, 16, 0 }, { 1, -1, 16, 32 }, { -1, -1, 0, 32 } };
        for (int k = 0; k < 4; k++) { GFX_TEX_COORD = TEXTURE_PACK(Q[k][2] << 4, Q[k][3] << 4); GFX_VERTEX16 = (40 << 16) | ((int)(Q[k][0] * spec.half * 1280) & 0xffff); GFX_VERTEX16 = (int)(Q[k][1] * spec.nose * 1190) & 0xffff; }
        neon(55);
    }
    facing(); wet_start(cam); int gleams = 0; load(&eye, 16); GFX_TEX_FORMAT = TEX_GLOW; GFX_PAL_FORMAT = PAL_GLOW; int lamps = 0; const int reach = f16(110); int id = 2;
    for (int k = 0; k < n && dist[k] < reach && lamps < 90; k++) {
        const chunk_t *c = &chunk[order[k]];
        for (int q = c->g0; q < c->g0 + c->gn && lamps < 90; q++) {
            const glow_t *g = &glow[q]; const int dx = g->x - ex, dy = g->y - ey, dz = g->z - ez, ahead = (dx * side[4][0] + dy * side[4][1] + dz * side[4][2]) >> 10; if (ahead < 24 || ahead > reach) continue;
            int R = g->r, G = g->g, B = g->b; if (g->kind >= 3) { const int s = signal_at(g->r, g->g, g->kind == 4); R = s == SIGNAL_GO ? 40 : 255; G = s == SIGNAL_STOP ? 40 : s == SIGNAL_AMBER ? 170 : 255; B = s == SIGNAL_GO ? 140 : 30; }
            const int a = 22 * (reach - ahead) / reach; if (a < 2) continue;
            GFX_POLY_FORMAT = POLY_ALPHA(a) | POLY_ID(id) | POLY_CULL_NONE; id = id == 60 ? 2 : id + 1; GFX_COLOR = RGB15(R >> 3, G >> 3, B >> 3); spot64(g->x * 4, g->y * 4, g->z * 4, g->size >> 2); lamps++;
            if (gleams < 26 && ahead < f16(75) && gleam(g->x, g->y, g->z, g->size >> 3, a / 2, id)) { gleams++; id = id == 60 ? 2 : id + 1; }
        }
    }
    if (view != 2) for (int k = -1; k < 2; k += 2) {
        const float s = sinf(car.h), c = cosf(car.h), x = CAR_LAMPS[me.cur][1][0] * k, z = CAR_LAMPS[me.cur][1][2] - .03f, p[3] = { car.x + c * x + s * z, car.y + CAR_LAMPS[me.cur][1][1] - sinf(car.tpitch) * z, car.z - s * x + c * z };
        GFX_POLY_FORMAT = POLY_ALPHA(braking ? 30 : 14) | POLY_ID(61 + (k > 0)) | POLY_CULL_NONE; GFX_COLOR = RGB15(31, 4, 3); spot(p, braking ? .55f : .34f);
    }
    for (int k = 0; k < NPCS; k++) if (shown[k]) {      /* their lamps: red from behind, white from in front */
        const npc_t *c = &npc[k]; const bool rear = (c->x - cam->x) * c->sh + (c->z - cam->z) * c->ch > 0; const float l = rear ? -2.25f : 2.25f;
        GFX_POLY_FORMAT = POLY_ALPHA(rear && !c->brake ? 14 : 24) | POLY_ID(44 + k) | POLY_CULL_NONE; GFX_COLOR = rear ? RGB15(31, 4, 3) : RGB15(31, 30, 24);
        for (int e = -1; e < 2; e += 2) { const float p[3] = { c->x + c->sh * l + c->ch * .55f * e, c->y + .7f + (c->gx * c->sh + c->gz * c->ch) * l, c->z + c->ch * l - c->sh * .55f * e }; spot(p, rear && !c->brake ? .34f : .5f); gleam(f16(p[0]), f16(p[1]), f16(p[2]), 26, rear && !c->brake ? 9 : 15, 44 + k); }
    }
    for (int k = COP; k < NPCS; k++) if (shown[k]) {       /* red and blue on their roofs */
        const npc_t *c = &npc[k]; static int t; t++; const bool hot = police.chase && c->chase && !c->loose; if (!hot) continue;
        for (int e = -1; e < 2; e += 2) { const bool on = ((t >> 3) & 1) == (e > 0); GFX_POLY_FORMAT = POLY_ALPHA(on ? 28 : 8) | POLY_ID(44 + k) | POLY_CULL_NONE; GFX_COLOR = e > 0 ? RGB15(8, 12, 31) : RGB15(31, 4, 4); const float p[3] = { c->x + c->ch * .4f * e, c->y + 1.5f, c->z - c->sh * .4f * e }; spot(p, on ? 1.1f : .5f); if (on) gleam(f16(p[0]), f16(p[1]), f16(p[2]), 50, 16, 44 + k); }
    }
    holograms();
    PROF(5);
    while (GFX_BUSY);
    PROF(6);
    polys = GFX_POLYGON_RAM_USAGE; verts = GFX_VERTEX_RAM_USAGE; if (!polys) polys = sent / 2;        /* an emulator that doesn't count */
    if (GFX_CONTROL & GL_COLOR_UNDERFLOW) { thin++; GFX_CONTROL |= GL_COLOR_UNDERFLOW; }
    far_m = CLAMP(far_m + (polys > MOST || verts > 5900 ? -12 : polys < MOST - 250 && verts < 5200 ? 2 : 0), 90, 300);
    glFlush(GL_WBUFFERING | GL_TRANS_MANUALSORT);
}

/* ---------------------------------------------------------------- sound: the engine's four recordings, as loud as the revs are near */
static int loop_id[4], skid_id;
static int voice;
static void sound_start(bool again)
{
    soundEnable(); const uint32_t *l = AT(S_LOOPS); const char *s = AT(S_SOUND);
    l += voice * 12; for (int k = 0; k < 4; k++) { if (again) soundKill(loop_id[k]); loop_id[k] = soundPlaySample(s + l[k * 3], SoundFormat_ADPCM, l[k * 3 + 1], 11025, 0, 64, true, 1); }
    if (!again) skid_id = soundPlayNoise(9000, 0, 64);
}
/* the stereo: a loop of music, fetched from the card the first time it is wanted */
static bool radio_on;
static void radio_step(int volume)
{
    static char *music; static int id = -1, was = -1; static bool none; if (volume && !music && !none) { music = malloc(RADIO_SIZE); FILE *f = music ? fopen("nitro:/radio.bin", "rb") : NULL; if (!f || fread(music, RADIO_SIZE, 1, f) != 1) { none = true; free(music); music = NULL; } else DC_FlushRange(music, RADIO_SIZE); if (f) fclose(f); }
    if (!music || volume == was) return; was = volume; if (volume && id < 0) id = soundPlaySample(music, SoundFormat_ADPCM, RADIO_SIZE, 14700, volume, 64, true, 1); else if (!volume) { if (id >= 0) soundKill(id); id = -1; } else soundSetVolume(id, volume);
}
enum { CRASH, TICK, GO, CHECK, WIN, LOSE };
static void sfx(int k, int volume) { const uint32_t *t = AT(S_SFXTAB); soundPlaySample((const char *)AT(S_SFX) + t[k * 3], SoundFormat_ADPCM, t[k * 3 + 1], t[k * 3 + 2], volume, 64, false, 0); }
static void sound_voice(int v) { if (VOICE[v] != voice) { voice = VOICE[v]; sound_start(true); } }
static void sound_step(float gas)
{
    const uint32_t *l = (const uint32_t *)AT(S_LOOPS) + voice * 12; const float r = car.rpm; static float load; load += (gas - load) * .35f;
    for (int k = 0; k < 4; k++) {
        const float at = l[k * 3 + 2], lo = k ? l[k * 3 - 1] : 0, hi = k < 3 ? l[k * 3 + 5] : 1e5f, w = r < at ? (k ? (r - lo) / (at - lo) : 1) : k < 3 ? (hi - r) / (hi - at) : 1;
        soundSetFreq(loop_id[k], CLAMP((int)(11025 * r / at), 2000, 60000)); soundSetVolume(loop_id[k], w > 0 ? (int)(w * (52 + 44 * load)) : 0);
    }
    soundSetVolume(skid_id, car.air > .05f ? 0 : (int)(CLAMP(car.slip, 0, 1) * 34)); soundSetFreq(skid_id, 7000 + (int)(car.speed * 90));
}

/* ---------------------------------------------------------------- the screens */
static PrintConsole top, low;
 static volatile int beats; static void beat(void) { beats++; }
enum { C_ROUTE = 20, C_START = 21, C_BACK = 22, C_ROW = 23, C_EDGE = 24, C_SHOP = 25, C_PAINT = 32, C_KIND = 50, C_GARAGE = 55, C_WAY = 57, C_TUNER, C_CUP, C_HIDE, C_DARK };
static int lot = -1, shop, row, page = -1, story = -1;       /* what the touch screen shows: the list of races, the story; -1 closed */
/* two maps: the city, and outside it the whole area with the highway round it */
#define WS 9.8f
static bool wide; static int map_bg;
static int map_x(float x) { return wide ? (x + 960) * (1 / WS) : MAP_X(x); }
static int map_z(float z) { return wide ? (z + 880) * (1 / WS) : MAP_Z(z); }
static void box(int x, int y, int w, int h, int c) { vu16 *to = bgGetGfxPtr(map_bg); for (int b = y; b < y + h; b++) for (int a = x >> 1; a < (x + w) >> 1; a++) to[b * 128 + a] = c << 8 | c; }
static void map_base(void)
{
    decompress(AT(S_MAP), bgGetGfxPtr(map_bg), LZ77Vram); asm volatile("" ::: "memory"); if (!wide) return;
    vu16 *g = bgGetGfxPtr(map_bg); enum { W = 86, H = 78, X = 56, Y = 51 };           /* the city, smaller; it waits below the picture until the rest is wiped */
    #define DOT(x, y) (g[(y) * 128 + ((x) >> 1)] >> ((x) & 1) * 8 & 255)
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x += 2) { const int b = ((Y + y) * WS - 880 + 384) * (1 / 4.2f); int v[2]; for (int q = 0; q < 2; q++) { const int a = ((X + x + q) * WS - 960 + 418) * (1 / 4.2f); v[q] = a < 0 || b < 0 || a > 197 || b > 180 ? 61 : DOT(a, b); } g[192 * 128 + (y * W + x) / 2] = v[0] | v[1] << 8; }
    box(0, 0, 198, 192, 61); for (int y = 0; y < H; y++) for (int x = 0; x < W; x += 2) g[(Y + y) * 128 + (X + x) / 2] = g[192 * 128 + (y * W + x) / 2];
    const short (*p)[2]; const int n = highway_points(&p); for (int k = 0; k < n; k++) box(map_x(p[k][0] * .0625f), map_z(p[k][1] * .0625f), 2, 2, 57);
    for (int q = 0; q < 2; q++) for (int k = 0; k < 25; k++) box(map_x(LINK[q][k][0]), map_z(LINK[q][k][1]), 2, 2, 57);
}
static u16 *arrow, *flag, *dot; static float goal_x, goal_z; static bool goal;
static void screens(void)
{
    videoSetMode(MODE_0_3D); videoSetModeSub(MODE_5_2D); lcdMainOnTop();
    vramSetBankA(VRAM_A_LCD); vramSetBankE(VRAM_E_LCD);
    glInit(); glEnable(GL_TEXTURE_2D | GL_BLEND | GL_ANTIALIAS | GL_FOG);
    decompress(AT(S_TEX), VRAM_A, LZ77Vram); dmaCopy(AT(S_PAL), VRAM_E, world_bin[HEAD + 2 + S_LOOPS] - world_bin[HEAD + 2 + S_PAL]);
    vramSetBankA(VRAM_A_TEXTURE_SLOT0); vramSetBankE(VRAM_E_TEX_PALETTE);
    glClearColor(4, 3, 7, 31); glClearPolyID(63); glClearDepth(0x7fff); glViewport(0, 0, 255, 191); glFogColor(6, 4, 10, 31);
    vramSetBankF(VRAM_F_MAIN_BG_0x06000000); vramSetBankC(VRAM_C_SUB_BG); vramSetBankD(VRAM_D_SUB_SPRITE);
    consoleInit(&top, 1, BgType_Text4bpp, BgSize_T_256x256, 6, 0, true, true); bgSetPriority(0, 1); bgSetPriority(1, 0);
    const int bg = map_bg = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 4, 0); map_base();
    consoleInit(&low, 0, BgType_Text4bpp, BgSize_T_256x256, 0, 1, false, true); bgSetPriority(4 + 0, 0); bgSetPriority(4 + 3, 3); dmaCopy(AT(S_MAPPAL), BG_PALETTE_SUB, 30);
    oamInit(&oamSub, SpriteMapping_1D_32, false); arrow = oamAllocateGfx(&oamSub, SpriteSize_16x16, SpriteColorFormat_16Color); flag = oamAllocateGfx(&oamSub, SpriteSize_16x16, SpriteColorFormat_16Color);
    for (int s = 0; s < 2; s++) { u16 *to = s ? flag : arrow; for (int t = 0; t < 4; t++) for (int y = 0; y < 8; y++) { u32 row = 0; for (int x = 0; x < 8; x++) {
        const float X = x + (t & 1) * 8 - 7.5f, Y = y + (t >> 1) * 8 - 7.5f; int c;
        if (s) { const float r = sqrtf(X * X + Y * Y); c = r < 2 ? 1 : r > 4 && r < 6.5f ? 2 : 0; }
        else { const float w = (Y + 7) * .42f, notch = 5.5f - fabsf(X) * .5f; c = Y > -7 && fabsf(X) < w && Y < 7 - (notch - 2 > 0 ? (notch - 2) : 0) ? (fabsf(X) < w - 1.4f ? 1 : 2) : 0; }
        row |= (u32)c << (x * 4); } to[(t * 16 + y * 2)] = row; to[(t * 16 + y * 2) + 1] = row >> 16; } }
    SPRITE_PALETTE_SUB[1] = RGB15(31, 31, 31); SPRITE_PALETTE_SUB[2] = RGB15(31, 10, 6); SPRITE_PALETTE_SUB[17] = RGB15(31, 31, 31); SPRITE_PALETTE_SUB[18] = RGB15(6, 31, 20); BG_PALETTE_SUB[20] = RGB15(4, 28, 31); BG_PALETTE_SUB[21] = RGB15(31, 24, 4); BG_PALETTE_SUB[22] = RGB15(2, 2, 5); BG_PALETTE_SUB[23] = RGB15(6, 6, 12); BG_PALETTE_SUB[24] = RGB15(5, 12, 18); BG_PALETTE_SUB[25] = RGB15(4, 28, 31); BG_PALETTE_SUB[26] = RGB15(31, 10, 6); BG_PALETTE_SUB[27] = RGB15(8, 31, 20); for (int k = 0; k < 16; k++) BG_PALETTE_SUB[32 + k + (k == 15)] = RGB15(PAINT[k].c[0] >> 3, PAINT[k].c[1] >> 3, PAINT[k].c[2] >> 3);
    for (int k = 0; k < 5; k++) BG_PALETTE_SUB[C_KIND + k] = KIND_CLR[k];
    static const u16 MORE[] = { SHOP_MORE }; for (int k = 0; k < 6; k++) BG_PALETTE_SUB[66 + k] = MORE[k];
    BG_PALETTE_SUB[C_GARAGE] = RGB15(31, 26, 13); BG_PALETTE_SUB[C_WAY] = RGB15(15, 14, 22); BG_PALETTE_SUB[C_TUNER] = RGB15(22, 15, 31); BG_PALETTE_SUB[C_CUP] = RGB15(31, 26, 11); BG_PALETTE_SUB[C_HIDE] = RGB15(8, 14, 31); BG_PALETTE_SUB[C_DARK] = RGB15(3, 3, 6); SPRITE_PALETTE_SUB[81] = RGB15(8, 14, 31); SPRITE_PALETTE_SUB[82] = RGB15(31, 31, 31); SPRITE_PALETTE_SUB[97] = RGB15(31, 6, 6); SPRITE_PALETTE_SUB[98] = RGB15(31, 31, 31);
    dot = oamAllocateGfx(&oamSub, SpriteSize_8x8, SpriteColorFormat_16Color); for (int y = 0; y < 8; y++) { u32 row = 0; for (int x = 0; x < 8; x++) { const int a = x * 2 - 7, b = y * 2 - 7, r = a * a + b * b; row |= (u32)(r < 16 ? 1 : r < 42 ? 2 : 0) << (x * 4); } dot[y * 2] = row; dot[y * 2 + 1] = row >> 16; }
    for (int k = 0; k < RIVALS; k++) { SPRITE_PALETTE_SUB[33 + k * 16] = (const u16[]){ RGB15(18, 10, 31), RGB15(9, 27, 11), RGB15(31, 24, 4) }[k]; SPRITE_PALETTE_SUB[34 + k * 16] = RGB15(31, 31, 31); }
}

/* words, as many to a line as there is room for; gives the next line */
static int words(int x, int y, int w, const char *s)
{
    while (*s) { int n = strlen(s); if (n > w) { n = w; while (n && s[n] != ' ') n--; if (!n) n = w; } printf("\x1b[%d;%dH%.*s", y++, x, n, s); s += n; while (*s == ' ') s++; } return y;
}
static void labels(void)
{
    consoleSelect(&low); printf("\x1b[2J\x1b[1;25HCASH\x1b[8;25HNITRO\x1b[18;26HVIEW\x1b[21;26H%s", race.state == FREE ? "RACE" : "QUIT"); if (race.state == FREE) printf("\x1b[15;25HSTORY");
    if (race.state == FREE) printf("\x1b[22;0H%s", card_says[0] ? card_says : "TOUCH MAP TO SET A GOAL"); else printf("\x1b[22;0H%s", EVENT[race.event].name);
}
static int act;              /* the button on the map, see can_do() */
static void map_draw(void)
{
    if (act) { act = 0; consoleSelect(&low); printf("\x1b[22;0H%-25s", ""); }
    map_base(); asm volatile("" ::: "memory"); if (race.state == FREE) { box(200, 110, 54, 22, C_EDGE); box(202, 112, 50, 18, C_ROW); }
    if (race.state == FREE) {
        for (int q = 0; q < nset + boss_open(); q++) { const int k = q < nset ? set[q] : BOSS, x = map_x(start[k].x), y = map_z(start[k].z), c = k == BOSS ? C_KIND + 4 : me.rep < EVENT[k].need ? C_WAY : C_KIND + EVENT[k].kind; if (EVENT[k].layout && !wide) continue; box(x - 2, y - 2, 6, 5, C_BACK); box(x, y - 1, 2, 3, c); if (k == BOSS) box(x - 2, y - 2, 6, 5, c); }
        static const uint8_t CLR[SHOPS] = { C_SHOP, C_SHOP + 1, C_SHOP + 2, C_GARAGE, C_TUNER, C_CUP, 66, 67, 68, 69, 70, 71 }; const int s = wide ? 0 : 1; for (int k = 0; k < SHOPS; k++) { const int x = map_x(SHOP[k].x), y = map_z(SHOP[k].z); if (s) box(x - 4, y - 3, 8, 7, C_BACK); box(x - 2, y - 2, 4, 3 + 2 * s, CLR[k]); }
        if (police.chase && !wide) for (int k = 0; k < SPOTS; k++) box(map_x(SPOT[k][0]) - 2, map_z(SPOT[k][1]) - 2, 4, 4, C_HIDE);
        return;
    }
    for (int k = 0; k < race.line / STEP; k++) box(map_x(race.x[k]), map_z(race.z[k]) - 1, 2, 2, C_ROUTE);
}
/* the right map for where the player is */
static void map_check(void)
{
    static bool chased; const bool want = race.state == FREE ? !in_city(car.x, car.z) : EVENT[race.event].layout > 0; if (want == wide && chased == police.chase) return; wide = want; chased = police.chase; map_draw();
}
static void list_close(void);
static void story_draw(void)
{
    consoleSelect(&low); printf("\x1b[2J"); box(0, 0, 256, 192, C_BACK); box(4, 4, 248, 20, C_ROW); box(4, 4, 4, 20, C_KIND + 4); box(4, 164, 120, 24, C_EDGE);
    if (me.chapter >= CHAPTERS) { printf("\x1b[1;2HTHE CITY IS YOURS"); words(2, 5, 28, "NOBODY IS LEFT TO BEAT. THE RACES, THE CUPS AND THE HIGHWAY ARE STILL THERE, AND SO ARE YOU."); printf("\x1b[21;6HBACK"); return; }
    const chapter_t *c = &CHAPTER[me.chapter]; printf("\x1b[1;2H%d  %s", me.chapter + 1, c->title); int y = words(2, 4, 29, c->intro) + 1;
    for (int k = 0; k < 4; k++) { const goal_t *g = &c->goal[k]; if (!g->kind) continue; const bool d = goal_done(k); box(8, y * 8, 6, 6, d ? C_START : C_WAY); printf("\x1b[%d;3H%s", y, g->text); char b[12]; if (d) strcpy(b, "OK"); else sprintf(b, "%d", goal_at(g, k)); printf("\x1b[%d;%dH%s", y, 31 - (int)strlen(b), b); y += 2; }
    if (boss_open()) { if (boss_fits()) printf("\x1b[%d;2H%s WAITS AT THE CROWN", y, c->boss); else printf("\x1b[%d;2H%s: BRING %s%c UP", y, c->boss, c->cls == 2 ? "HEAVY, TIER " : "TIER ", " CBAS"[c->tier]); box(132, 164, 120, 24, C_KIND + 4); printf("\x1b[21;18HSHOW ME WHERE"); }
    else printf("\x1b[%d;2HTHEN RACE %s", y, c->boss); printf("\x1b[21;6HBACK");
}
static void story_told(const chapter_t *c, int slip, bool paid)          /* after a boss */
{
    consoleSelect(&low); printf("\x1b[2J"); box(0, 0, 256, 192, C_BACK); box(4, 4, 248, 20, C_ROW); box(4, 4, 4, 20, C_START); printf("\x1b[1;2HCHAPTER WON: %s", c->title); int y = words(2, 5, 28, c->outro) + 1;
    if (slip) { char b[96]; sprintf(b, "THE %s %s IS YOURS. IT STANDS IN YOUR GARAGE.%s", MAKE_NAME[VEHICLES[slip].make], VEHICLES[slip].model, paid ? " YOU HAD ONE: SOLD FOR $5,000." : ""); words(2, y, 28, paid ? "YOU HAD THAT VEHICLE ALREADY. THERE IS $5,000 FOR THIS ONE." : b); } box(4, 164, 120, 24, C_EDGE); printf("\x1b[21;6HGO ON");
}
static void story_close(void) { story = -1; list_close(); }
static void money(int n, char *b) { if (n >= 1000000) sprintf(b, "$%d,%03d,%03d", n / 1000000, n / 1000 % 1000, n % 1000); else if (n >= 1000) sprintf(b, "$%d,%03d", n / 1000, n % 1000); else sprintf(b, "$%d", n); }
static void list_draw(void)
{
    consoleSelect(&low); printf("\x1b[2J\x1b[0;1H%s RACES, TIER %c\x1b[0;21H%d REP\x1b[0;29H%d/%d", vehicle_class(me.cur) == CLASS_HEAVY ? "HEAVY" : "CAR", " CBAS"[my_tier], (int)me.rep, page + 1, (nset + 5) / 6); box(0, 0, 256, 192, C_BACK);
    for (int k = 0; k < 6 && page * 6 + k < nset; k++) {
        const int e = set[page * 6 + k]; const event_t *r = &EVENT[e]; const bool open = me.rep >= r->need; box(4, 12 + k * 24, 248, 22, C_ROW); box(4, 12 + k * 24, 4, 22, !open ? C_BACK : C_KIND + r->kind);
        printf("\x1b[%d;2H%s", 2 + k * 3, r->name); char b[20]; money(r->prize, b); printf("\x1b[%d;%dH%s", 2 + k * 3, 31 - (int)strlen(b), b); const int m = (r->layout ? r->dist * .001f : KM[e]) * 10 + .5f; const char *hw = r->layout ? "HIGHWAY " : "";
        if (!open) { printf("\x1b[%d;2HOPENS AT %d REP", 3 + k * 3, r->need); continue; }
        if (r->kind == SPEED) printf("\x1b[%d;2HFOUR SPEED TRAPS: %d", 3 + k * 3, r->target[0]); else if (r->kind == DRAG) printf("\x1b[%d;2HDRAG  %d M", 3 + k * 3, r->dist); else if (r->laps) printf("\x1b[%d;2H%s%d LAP%s %d.%d KM", 3 + k * 3, r->layout ? "HW " : "", r->laps, r->laps > 1 ? "S" : "", m / 10, m % 10); else printf("\x1b[%d;2H%s%d.%d KM", 3 + k * 3, r->layout ? hw : "SPRINT ", m / 10, m % 10);
        if (best[e] > 0 && r->kind != SPEED) { const int h = best[e] * 100; sprintf(b, "%d:%02d.%02d", h / 6000, h / 100 % 60, h % 100); printf("\x1b[%d;19HBEST %s", 3 + k * 3, b); }
    }
    box(4, 164, 120, 24, C_EDGE); box(132, 164, 120, 24, C_EDGE); printf("\x1b[21;6HBACK\x1b[21;22HMORE");
}
static void list_close(void) { page = -1; map_draw(); labels(); }
/* the picture is darkened behind the texts */
static void panel(int x0, int y0, int x1, int y1)
{
    REG_WIN0H = x0 << 8 | x1; REG_WIN0V = y0 << 8 | y1;
}
static u16 *face[4], *needle, *digit[10];
static void dial_start(void)
{
    vramSetBankG(VRAM_G_MAIN_SPRITE); oamInit(&oamMain, SpriteMapping_1D_32, false); dmaCopy(DIAL_PAL, SPRITE_PALETTE, 32);
    for (int k = 0; k < 4; k++) { face[k] = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_16Color); DC_FlushRange(DIAL_FACE, sizeof DIAL_FACE); dmaCopy(DIAL_FACE + k * 512, face[k], 2048); }
    needle = oamAllocateGfx(&oamMain, SpriteSize_64x64, SpriteColorFormat_16Color); dmaCopy(DIAL_NEEDLE, needle, 2048);
    for (int k = 0; k < 10; k++) { digit[k] = oamAllocateGfx(&oamMain, SpriteSize_16x16, SpriteColorFormat_16Color); dmaCopy(DIAL_DIGIT + k * 32, digit[k], 128); }
    REG_BLDCNT = 3 << 6 | 1; REG_BLDY = 11; REG_WININ = 0x3f; REG_WINOUT = 0x1f; panel(0, 0, 0, 0); REG_DISPCNT |= DISPLAY_WIN0_ON;
}
#define DIAL_X 208
#define DIAL_Y 144
static void dial(void)
{
    static float shown_v; const float v = fminf(fabsf(car.speed) * 3.6f, 999); shown_v += (v - shown_v) * .3f; const int n = v, d[3] = { n / 100, n / 10 % 10, n % 10 };
    for (int k = 0; k < 3; k++) oamSet(&oamMain, k, DIAL_X - 18 + k * 11 - 1, DIAL_Y + 8, 1, 0, SpriteSize_16x16, SpriteColorFormat_16Color, digit[d[k]], -1, false, (k == 0 && n < 100) || (k == 1 && n < 10), false, false, false);
    const float turn = 135 - 270 * fminf(shown_v, 240) / 240; oamRotateScale(&oamMain, 0, (int)(turn * (32768 / 360.f)), 256, 256);
    oamSet(&oamMain, 3, DIAL_X - 32, DIAL_Y - 32, 1, 0, SpriteSize_64x64, SpriteColorFormat_16Color, needle, 0, false, false, false, false, false);
    for (int k = 0; k < 4; k++) oamSet(&oamMain, 4 + k, DIAL_X - 64 + (k & 1) * 64, DIAL_Y - 64 + (k >> 1) * 64, 1, 0, SpriteSize_64x64, SpriteColorFormat_16Color, face[k], -1, false, false, false, false, false);
}
/* big letters out of small ones, in the middle of the upper screen */
static void banner(const char *s)
{
    static const char L[][6] = { "1", "2", "3", "G", "O" }; static const uint8_t F[5][5] = { { 2, 6, 2, 2, 7 }, { 7, 1, 7, 4, 7 }, { 7, 1, 7, 1, 7 }, { 7, 4, 5, 5, 7 }, { 7, 5, 5, 5, 7 } };
    const int n = strlen(s); for (int y = 0; y < 5; y++) { printf("\x1b[%d;8H", 5 + y); char b[17]; memset(b, ' ', 16); b[16] = 0; for (int k = 0; k < n; k++) for (int q = 0; q < 5; q++) if (s[k] == L[q][0]) for (int x = 0; x < 3; x++) if (F[q][y] >> (2 - x) & 1) b[8 - n * 2 + k * 4 + x] = '#'; printf("%s", b); }
}
static void clock_of(float t, char *b) { const int h = t * 100; sprintf(b, "%d:%02d.%02d", h / 6000, h / 100 % 60, h % 100); }
static int told = -1;
/* ---- what one can do here: nothing starts by itself. SELECT does it, or the button that comes up at the foot of the map */
enum { DO_NONE, DO_SHOP, DO_RACE, DO_DUEL };
static int can_do(void)
{
    if (race.state != FREE || police.chase) return DO_NONE;
    if (shop_d < 7 * 7) return DO_SHOP;
    const float r = near_gate >= 0 && EVENT[near_gate].layout ? 30 : 14; if (near_gate >= 0 && near_d < r * r && (near_gate == BOSS ? boss_fits() : me.rep >= EVENT[near_gate].need)) return DO_RACE;
    const npc_t *c = &npc[CHALLENGER]; const float a = c->x - car.x, b = c->z - car.z; return challenger() && a * a + b * b < 18 * 18 ? DO_DUEL : DO_NONE;
}
static void act_draw(int now)          /* the button; what was under it is kept, so the map need not be made again */
{
    static u16 under[20][95]; vu16 *g = bgGetGfxPtr(map_bg); if (now == act) return;
    if (!act) for (int y = 0; y < 20; y++) for (int x = 0; x < 95; x++) under[y][x] = g[(170 + y) * 128 + 2 + x];
    consoleSelect(&low); printf("\x1b[22;0H%-25s", "");
    if (now) { box(4, 170, 190, 20, C_START); box(6, 172, 186, 16, C_EDGE); printf("\x1b[22;2H%s", now == DO_SHOP ? near_shop == GARAGE ? "SELECT: OPEN GARAGE" : "SELECT: GO IN" : now == DO_RACE ? "SELECT: START RACE" : "SELECT: TAKE IT ON"); }
    else { for (int y = 0; y < 20; y++) for (int x = 0; x < 95; x++) g[(170 + y) * 128 + 2 + x] = under[y][x]; printf("\x1b[22;0H%s", card_says); }
    act = now;
}
/* a message in the upper screen for a few seconds */
static char note_b[100]; static float note_t; static bool note_new;
static void note(const char *s, float t) { strncpy(note_b, s, 99); note_t = t; note_new = true; }
static bool note_now(void) { static bool on; if (note_t <= 0) { if (on) { on = false; told = -1; } return false; } on = true; if (note_new) { note_new = false; printf("\x1b[2J"); panel(0, 4, 255, 36); words(1, 1, 30, note_b); } return true; }
/* ---- the police */
static int siren = -1;
static bool police_hud(void)
{
    static int turn; static bool was; turn++; const bool on = police.chase || police.heat > .12f; if (!on) { if (was) told = -2; was = false; return false; }
    if (!was || told != -2) { printf("\x1b[2J"); panel(0, 4, 255, 28); turn = 0; } was = true; if (turn & 7) return true;
    char b[12]; for (int k = 0; k < 10; k++) b[k] = police.heat * 10 > k ? '=' : '.'; b[10] = 0; const int s = police.time; printf("\x1b[1;1H%-7s %s", police.chase ? "CHASE" : "POLICE", b); if (police.chase) printf("\x1b[1;22H%d:%02d  X%d", s / 60, s % 60, police.most);
    if (police.shown > 0) { char h[14]; for (int k = 0; k < 12; k++) h[k] = police.hurt * 12 > k ? '#' : '.'; h[12] = 0; printf("\x1b[2;1HPOLICE CAR %s%-6s", h, police.hurt > 0 ? "" : " OUT"); return true; }
    printf("\x1b[2;1H%-29s", !police.chase ? "THEY SEE YOU. SLOW DOWN" : police.caught > .1f ? "MOVE! THEY HAVE GOT YOU" : police.seen ? "GET OUT OF THEIR SIGHT" : police.spot >= 0 ? "HIDDEN. STAY HERE" : "THEY LOST YOU. HIDE"); return true;
}
static void siren_step(void)
{
    static int t; t++; if (!police.chase || race.state != FREE) { if (siren >= 0) { soundKill(siren); siren = -1; } return; }
    float near = 1e9f; for (int k = COP; k < NPCS; k++) if (npc[k].on && npc[k].chase) { const float a = npc[k].x - car.x, b = npc[k].z - car.z, d = a * a + b * b; if (d < near) near = d; }
    if (siren < 0) siren = soundPlayPSG(DutyCycle_25, 700, 0, 64); const int p = t & 63, f = 620 + 8 * (p < 32 ? p : 64 - p); soundSetFreq(siren, f); soundSetVolume(siren, near > 200 * 200 ? 0 : CLAMP(44 - (int)(sqrtf(near) * .25f), 0, 44));
}
/* ---- the Street Cup: a few races one after another, for points, against the same three */
static const int8_t POINTS[4] = { 10, 5, -2, -5 }; static const struct { const char *name; uint8_t races, pays, rep; } CUPS[3] = { { "BRONZE CUP", 3, 26, 20 }, { "SILVER CUP", 4, 45, 34 }, { "GOLD CUP", 5, 75, 55 } };
static struct { bool on; uint8_t which, at, race[5]; int sum[4]; const char *who[RIVALS]; } cup;
static int cup_set(void) { return (my_class == CLASS_HEAVY ? 4 : 0) + my_tier - 1; }
static int cup_best(int c) { return me.cups[cup_set()] >> 2 * c & 3; }         /* 1: third, 2: second, 3: won */
static int cup_prize(int c) { return (const int[]){ 0, 1100, 2600, 6000, 14000 }[my_tier] * CUPS[c].pays / 10; }
static void begin(int e);
static void cup_next(void)
{
    event_t *e = &EVENT[CUP_RACE]; *e = EVENT[cup.race[cup.at]]; static char n[32]; sprintf(n, "%s, RACE %d OF %d", CUPS[cup.which].name, cup.at + 1, CUPS[cup.which].races); e->name = n; for (int k = 0; k < RIVALS; k++) e->who[k] = cup.who[k];
    e->need = 0; e->hard = fminf(1, .3f + .25f * cup.which + .05f * cup.at); begin(CUP_RACE);
}
/* a race is over: what it does for the story, a boss, the cup */
static void finish(void)
{
    const int e = race.event; const bool won = race.place == 1; if (won && e < EVENTS && story_note(G_WIN, e)) note("A GOAL OF THE STORY IS DONE. TOUCH STORY TO SEE THE REST", 4);
    if (won && e == DUEL) { me.duels += me.duels < 255; if (story_note(G_DUEL, 0)) note("A GOAL OF THE STORY IS DONE. TOUCH STORY TO SEE THE REST", 4); }
    if (won && e == BOSS) {
        const chapter_t *c = &CHAPTER[me.chapter]; int s = c->slip[my_class == CLASS_HEAVY]; bool had = false; if (s) { had = me.own >> s & 1; me.own |= 1u << s; if (had) me.cash += 5000; } me.chapter++; memset(me.count, 0, sizeof me.count); memset(me.won, 0, sizeof me.won); story_note(G_NONE, 0); story = 1; story_told(c, s, had); consoleSelect(&top);
    }
    if (e == CUP_RACE) { cup.sum[0] += POINTS[race.place - 1]; for (int k = 0; k < RIVALS; k++) { int p = 1; for (int q = 0; q < RIVALS; q++) if (q != k && npc[q].at > npc[k].at) p++; if (race.place <= p) p++; cup.sum[k + 1] += POINTS[CLAMP(p, 1, 4) - 1]; } cup.at++; }
}
/* where they stand, on the touch screen; after the last race the prize */
static void cup_table(bool over)
{
    story = 1; consoleSelect(&low); printf("\x1b[2J"); box(0, 0, 256, 192, C_BACK); box(4, 4, 248, 20, C_ROW); box(4, 4, 4, 20, C_CUP); printf("\x1b[1;2H%s%s", CUPS[cup.which].name, over ? ": THE END" : "");
    bool used[4] = { 0 }; int place = 1; for (int r = 0; r < 4; r++) { int b = -1; for (int k = 0; k < 4; k++) if (!used[k] && (b < 0 || cup.sum[k] > cup.sum[b])) b = k; used[b] = true; if (!b) place = r + 1; box(4, 36 + r * 20, 248, 18, b ? C_ROW : C_EDGE); printf("\x1b[%d;2H%d  %-10s %4d POINTS", (44 + r * 20) / 8, r + 1, b ? cup.who[b - 1] : "YOU", cup.sum[b]); }
    if (!over) return; const int c = cup.which, was = cup_best(c), now = place < 4 ? 4 - place : 0, pay = cup_prize(c) * (const int[]){ 10, 5, 2, 0 }[place - 1] / 10 + (place == 1 && was < 3 ? cup_prize(c) * 8 / 10 : 0), fame = CUPS[c].rep * my_tier * (const int[]){ 10, 5, 2, 0 }[place - 1] / 10;
    me.cash += pay; me.rep += fame; if (now > was) me.cups[cup_set()] += (now - was) << 2 * c; char b[16]; money(pay, b); printf("\x1b[16;2HYOU EARN %s AND %d REP", b, fame); if (place == 1) story_note(G_CUP, 0); cup.on = false; save_store(); sfx(place < 3 ? WIN : LOSE, 120);
    box(4, 164, 120, 24, C_EDGE); printf("\x1b[21;6HGO ON");
}
static void race_hud(void)
{
    static int was = -1, sec = -1; static bool record, store; static int won, fame; consoleSelect(&top); char b[20];
    if (race.state != was) {
        if (race.state == COUNT || race.state == FREE) { printf("\x1b[2J"); sec = -1; if (race.state == COUNT) story = -1; if (story < 0) list_close(); consoleSelect(&top); panel(0, 4, race.state == COUNT ? 255 : 0, 20); }
        if (race.state == COUNT) printf("\x1b[1;1H%s", EVENT[race.event].name);
        if (race.state == RACE) { printf("\x1b[1;1H%30s", ""); banner("GO"); sfx(GO, 110); }
        if (race.state == DONE) { const float share = race.event == CUP_RACE || (race.event >= EVENTS && race.place > 1) ? 0 : (const float[]){ 1, .5f, .25f, .1f }[race.place - 1]; won = EVENT[race.event].prize * share; fame = EVENT[race.event].rep * share + .5f; me.rep += fame; me.cash += won; me.races++; me.wins += race.place == 1; store = true; record = race.event < EVENTS && EVENT[race.event].kind != SPEED && (best[race.event] == 0 || race.time < best[race.event]); if (record) best[race.event] = race.time; finish(); printf("\x1b[1;1H%30s", ""); panel(28, 12, 228, 100); banner(""); sfx(race.place == 1 ? WIN : LOSE, 120); }
        was = race.state; told = -1;
    }
    if (race.state == COUNT) { const int k = race.t + .4f; if (k != sec && k > 0 && k < 4) { const char n[2] = { '0' + k, 0 }; banner(n); sfx(TICK, 110); } sec = k; }
    else if (race.state == RACE) {
        static int turn; if (turn++ & 3) return;
        if (sec >= 0 && race.t > 1) { banner(""); sec = -1; }
        clock_of(race.time, b); if (EVENT[race.event].kind == SPEED) { printf("\x1b[1;1HTRAP %d/4  SUM %d\x1b[1;22H%s", race.gate < 4 ? race.gate + 1 : 4, (int)race.sum, b); if (race.gate) printf("\x1b[3;3H%-26s", ""), printf("\x1b[3;12H%d KM/H", race.flash); if (race.gate != told) { told = race.gate; if (told) sfx(CHECK, 120); } return; }
        printf("\x1b[1;1HPOS %d/%d\x1b[1;22H%s", race.place, race_rivals(race.event) + 1, b); if (EVENT[race.event].laps) printf("\x1b[1;11HLAP %d/%d", race.lap, EVENT[race.event].laps); printf("\x1b[3;3H%s", race.off > 1 ? "OFF THE ROUTE: PRESS START" : "                          ");
    } else if (race.state == DONE) {
        static int beat; if (beat++ & 15) return;
        printf("\x1b[2;%dH%s", 16 - (int)strlen(EVENT[race.event].name) / 2, EVENT[race.event].name); printf("\x1b[3;9HYOU FINISHED %s", (const char *[]){ "1ST", "2ND", "3RD", "4TH" }[race.place - 1]);
        if (EVENT[race.event].kind == SPEED) { for (int k = 0; k < 3; k++) printf("\x1b[%d;8H%s  %4d", 6 + k, (const char *[]){ "1ST", "2ND", "3RD" }[k], EVENT[race.event].target[k]); printf("\x1b[5;8HYOU  %4d", (int)race.sum); }
        const int rivals = race_rivals(race.event); struct { const char *n; float t; } l[RIVALS + 1] = { { "YOU", race.time } }; for (int k = 0; k < rivals; k++) { l[k + 1].n = EVENT[race.event].who[k]; l[k + 1].t = npc[k].time > 0 ? npc[k].time : 9999; }
        for (int a = 1; a <= rivals; a++) for (int c = a; c && l[c].t < l[c - 1].t; c--) { const typeof(l[0]) t = l[c]; l[c] = l[c - 1]; l[c - 1] = t; }
        if (rivals) for (int k = 0; k <= rivals; k++) { if (l[k].t < 9000) clock_of(l[k].t, b); else strcpy(b, "-:--.--"); printf("\x1b[%d;8H%d %-6s %s", 5 + k, k + 1, l[k].n, b); }
        if (race.event == CUP_RACE) printf("\x1b[9;7HPOINTS: %+d", POINTS[race.place - 1]); else printf("\x1b[9;7HYOU EARN $%d  %d REP", won, fame); if (record) printf("\x1b[10;10HNEW BEST TIME"); if (store && race.t > 1) { store = false; save_store(); } printf("\x1b[11;5H%s", race.event == CUP_RACE ? "START: GO ON WITH THE CUP" : "START OR QUIT: DRIVE ON");
    } else if (race.state == FREE) {
        if (note_now() || police_hud()) { told = -2; return; }
        const npc_t *ch = &npc[CHALLENGER]; const bool duel = challenger() && (ch->x - car.x) * (ch->x - car.x) + (ch->z - car.z) * (ch->z - car.z) < 18 * 18; if (duel) { if (told != 999) { printf("\x1b[2J"); panel(0, 4, 255, 28); printf("\x1b[1;1HA RIVAL WANTS A RACE\x1b[2;1HSELECT OR TOUCH: TAKE IT ON"); told = 999; } return; }
        const int now = shop_d < 60 * 60 && shop_d < near_d ? EVENTS + 3 + near_shop : near_d < 60 * 60 ? near_gate : -1; if (now == told) return;
        printf("\x1b[2J"); panel(0, 4, now < 0 ? 0 : 255, 28); if (now >= EVENTS + 3) printf("\x1b[1;1H%s: %s\x1b[2;1HSELECT OR TOUCH IN THE RING", SHOP[now - EVENTS - 3].name, SHOP[now - EVENTS - 3].what);
        else if (now >= 0) { printf("\x1b[1;1H%s\x1b[2;1H", EVENT[now].name); if (now == BOSS) { const chapter_t *c = &CHAPTER[me.chapter]; if (boss_fits()) printf("%s: %s", c->boss, c->taunt); else printf("BRING A %sTIER %c VEHICLE", c->cls == 2 ? "HEAVY " : "", " CBAS"[c->tier]); } else if (me.rep < EVENT[now].need) printf("OPENS AT %d REP, YOU HAVE %d", EVENT[now].need, (int)me.rep); else printf("AT THE GATE: SELECT OR TOUCH"); } told = now;
    }
}

/* ---------------------------------------------------------------- the showroom */
static float lot_t; static int first;
static void look(const camera_t *cam)
{
    float f[3] = { cam->tx - cam->x, cam->ty - cam->y, cam->tz - cam->z }; const float fl = 1 / sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); for (int k = 0; k < 3; k++) f[k] *= fl;
    const float hl = 1 / sqrtf(f[0] * f[0] + f[2] * f[2]), r[3] = { -f[2] * hl, 0, f[0] * hl }, u[3] = { r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0] };
    for (int k = 0; k < 3; k++) { eye.r[0][k] = r[k]; eye.r[1][k] = u[k]; eye.r[2][k] = -f[k]; } for (int k = 0; k < 3; k++) eye.t[k] = -(eye.r[k][0] * cam->x + eye.r[k][1] * cam->y + eye.r[k][2] * cam->z) * .25f;
    MATRIX_CONTROL = GL_PROJECTION; MATRIX_IDENTITY = 0; gluPerspectivef32((int)(cam->fov * (32768 / (2 * PI))), 5461, 819, floattof32(150));
}
static void turned_over(mat_t *m) { for (int r = 0; r < 3; r++) m->r[r][1] = -m->r[r][1]; }
static float spec_of_lot_tail = 2.18f; static int looks_row, option = -1;      /* the row of a body shop, and which of its choices is looked at: -1 while the list of rows is open */
static void lot_scene(void)
{
    const float a = .55f, big = fmaxf(0, spec_of_lot_tail - 2.1f); camera_t cam = { sinf(a) * (5.5f + big * 1.6f), 1.75f + big * .3f, cosf(a) * (5.5f + big * 1.6f), 0, .55f + big * .25f, 0, .9f, 0 }; float turn = lot_t * .5f;
    if (ROWS[shop].n) {         /* the camera goes to what is being changed */
        const sight_t *s = &SIGHT[ROWS[shop].r[looks_row].see]; static sight_t at; if (lot_t < .05f) at = *s; const float q = .12f; at.turn += (s->turn - at.turn) * q; at.dist += (s->dist - at.dist) * q; at.up += (s->up - at.up) * q; for (int k = 0; k < 3; k++) at.at[k] += (s->at[k] - at.at[k]) * q;
        const float X = at.at[0] * GEO[lot].track, Y = at.at[1], Z = at.at[2] * spec_of_lot_tail, d = at.dist * .8f + big * 1.2f; cam = (camera_t){ X + sinf(at.turn) * d, Y + at.up, Z + cosf(at.turn) * d, X, Y, Z, .9f, 0 }; turn = sinf(lot_t * .6f) * .16f;
    }
    look(&cam);
    for (int k = 0; k < 32; k++) glFogDensity(k, 0);
    const mat_t car_m = placed(0, HYD_LIFT + hyd_air, 0, turn, HYD_PITCH, HYD_ROLL), flat = placed(0, hyd_air, 0, turn, 0, 0); mat_t down = car_m; turned_over(&down);
    vehicle(lot, &car_m, &flat, .35f, 0, 0);
    load(&down, 1); draw_at(mirrored);
    load(&eye, 16); GFX_TEX_FORMAT = 0; GFX_POLY_FORMAT = POLY_ALPHA(31) | POLY_ID(2) | POLY_CULL_NONE;
    /* walls with two lines of neon, and all of it again under the floor */
    for (int s = 1; s > -2; s -= 2) for (int k = 0; k < 12; k++) {
        const float b = k * PI / 6, c = b + PI / 6, x = sinf(b) * 13, z = cosf(b) * 13, X = sinf(c) * 13, Z = cosf(c) * 13;
        #define WALL(lo, hi, cl, ch) { GFX_BEGIN = GL_QUADS; const float q[4][3] = { { x, (lo) * s, z }, { X, (lo) * s, Z }, { X, (hi) * s, Z }, { x, (hi) * s, z } }; for (int j = 0; j < 4; j++) { GFX_COLOR = j < 2 ? cl : ch; GFX_VERTEX16 = ((int)(q[j][1] * 64) << 16) | ((int)(q[j][0] * 64) & 0xffff); GFX_VERTEX16 = (int)(q[j][2] * 64) & 0xffff; } }
        WALL(0, 1.2f, RGB15(9, 6, 15), RGB15(7, 5, 12)) WALL(1.2f, 1.35f, RGB15(6, 26, 31), RGB15(6, 26, 31)) WALL(1.35f, 3.6f, RGB15(7, 5, 12), RGB15(4, 3, 8)) WALL(3.6f, 3.75f, RGB15(31, 9, 22), RGB15(31, 9, 22)) WALL(3.75f, 9, RGB15(4, 3, 8), RGB15(1, 1, 3))
    }
    GFX_POLY_FORMAT = POLY_ALPHA(20) | POLY_ID(5) | POLY_CULL_NONE;         /* the floor shines: what is under it shows through */
    for (int k = 0; k < 12; k++) { const float b = k * PI / 6, c = b + PI / 6; GFX_BEGIN = GL_TRIANGLES; const float q[3][2] = { { 0, 0 }, { sinf(b) * 13, cosf(b) * 13 }, { sinf(c) * 13, cosf(c) * 13 } }; for (int j = 0; j < 3; j++) { GFX_COLOR = j ? RGB15(3, 2, 6) : RGB15(9, 9, 14); GFX_VERTEX16 = (int)(q[j][0] * 64) & 0xffff; GFX_VERTEX16 = (int)(q[j][1] * 64) & 0xffff; } }
    load(&flat, 1); neon(20); while (GFX_BUSY); glFlush(GL_WBUFFERING | GL_TRANS_MANUALSORT);
}
static void bar(int row, const char *n, float v, float lo, float hi)
{
    const int w = CLAMP((int)((v - lo) / (hi - lo) * 136), 4, 136); printf("\x1b[%d;2H%s", row, n); box(88, row * 8 - 1, 140, 9, C_BACK); box(90, row * 8 + 1, w, 5, C_ROUTE);
}
static const struct { const char *name, *line; int price[MAX_LEVEL]; } PARTS[NUM_PARTS] = {
    { "ENGINE", "MORE POWER AND MORE REVS", { 1000, 2600, 6000 } }, { "TURBO", "POWER AND TOP SPEED", { 1200, 3000, 7000 } }, { "TYRES", "FASTER IN EVERY CORNER", { 800, 2200, 5000 } }, { "BRAKES", "BRAKE LATER", { 500, 1400, 3200 } },
    { "WEIGHT", "LIGHTER DOES IT ALL BETTER", { 700, 1900, 4400 } }, { "NITROUS", "A HARDER KICK", { 900, 2400, 5200 } }, { "GEARBOX", "QUICKER GEAR CHANGES", { 600, 1700, 3900 } }, { "SUSPENSION", "FLATTER, WITH MORE GRIP", { 600, 1600, 3800 } } };
static const int PART_REP[MAX_LEVEL] = { 0, 40, 200 };
#define PAINT_PRICE 250
static void heading(const char *left) { char b[16]; money(me.cash, b); printf("\x1b[1;2H%s\x1b[1;%dH%s", left, 30 - (int)strlen(b), b); }
static void lot_rows(const char *say);
static bool swatches(void) { return shop == PAINT_SHOP && option >= 0 && !looks_row; }       /* the paints have a page with their colours */
/* ---- the shops for looks: the rows, and when one is opened what there is to choose from */
static ride_t trying(void) { ride_t r = ride(lot); if (option >= 0 && !swatches() && fits(&ROWS[shop].r[looks_row], lot)) fit(&r, lot, &ROWS[shop].r[looks_row], option); return r; }
static int have_row(const ride_t *r, int k) { return shop == PAINT_SHOP && !k ? me.paint[lot] - 1 : have(r, &ROWS[shop].r[k]); }
static void looks_draw(const char *say)
{
    const ride_t r = ride(lot); char a[24]; const row_t *w = ROWS[shop].r, *v = &w[looks_row]; const bool in = option >= 0; const int n = in ? v->n : ROWS[shop].n, at = in ? option : looks_row, got = in ? have_row(&r, looks_row) : -1; heading(in ? v->name : SHOP[shop].name);
    if (at < first) first = at; if (at > first + 7) first = at - 7; if (first > n - 8) first = n > 8 ? n - 8 : 0;
    for (int q = 0; q < 8 && first + q < n; q++) {
        const int k = first + q; box(4, 20 + q * 16, 248, 14, k == at ? C_EDGE : C_ROW); const char *right = a; if (k == got) box(4, 20 + q * 16, 4, 14, C_START);
        if (!in) right = !fits(&w[k], lot) ? "-" : have_row(&r, k) < 0 ? "FACTORY" : name_of(&w[k], have_row(&r, k)); else if (k == got) right = "ON"; else if (me.rep < rep_of(v, k)) sprintf(a, "%d REP", rep_of(v, k)); else if (!price_of(v, k)) right = "FREE"; else money(price_of(v, k), a);
        printf("\x1b[%d;2H%s\x1b[%d;%dH%s", 3 + q * 2, in ? name_of(v, k) : w[k].name, 3 + q * 2, 30 - (int)strlen(right), right);
    }
    printf("\x1b[19;2H%s", say ? say : in && n > 8 ? "MORE: UP AND DOWN" : v->line); box(4, 162, 120, 26, C_EDGE); box(132, 162, 120, 26, C_ROW); printf("\x1b[21;4H%s\x1b[21;20H%s", in ? "A: FIT IT" : "A: OPEN", in ? "B: BACK" : "B: LEAVE");
}
static void lot_draw(const char *say)
{
    const vehicle_t *v = &VEHICLES[lot]; const ride_t r = trying(); const carspec_t s = ride_spec(lot, &r); const bool mine = me.own >> lot & 1; char a[24], b[16]; spec_of_lot_tail = s.tail;
    consoleSelect(&top); printf("\x1b[2;1H%s %s  %s  %d       ", MAKE_NAME[v->make], v->model, ride_tier_name(lot, &r), score_perf(&s)); if (ROWS[shop].n) printf("\x1b[3;1HLOOKS %d  ", score_looks(&r));
    consoleSelect(&low); printf("\x1b[2J"); box(0, 0, 256, 192, C_BACK);
    if (shop == DEALER || shop == GARAGE) {
        money(v->price, a); money(me.cash, b); box(4, 4, 248, 103, C_ROW); box(4, 4, 4, 103, mine ? C_START : C_ROUTE);
        printf("\x1b[1;2H%s %s\x1b[1;26H%2d/%d\x1b[3;2H%s\x1b[3;20HTIER %c\x1b[3;28H%s", MAKE_NAME[v->make], v->model, lot + 1, NUM_VEHICLES, v->body, " CBAS"[ride_tier(lot, &r)], drive_name(vehicle_drive(lot)));
        bar(5, "POWER", s.torque * s.redline / s.mass, 500, 3300); bar(7, "GRIP", s.mu, .8f, 2); bar(9, "BRAKES", s.brake, .7f, 1.65f);
        printf("\x1b[12;2H%s\x1b[12;%dHYOU HAVE %s\x1b[14;2H%s", mine ? "YOURS" : a, 30 - (int)strlen(b) - 9, b, say ? say : vehicle_class(lot) == CLASS_HEAVY ? "HEAVY CLASS. HOLD R TO REV" : "HOLD R TO REV");
        box(4, 124, 56, 32, C_EDGE); box(196, 124, 56, 32, C_EDGE); box(68, 124, 120, 32, mine || me.cash >= v->price ? C_EDGE : C_ROW); box(4, 162, 248, 26, C_ROW);
        printf("\x1b[17;3H<\x1b[17;27H>\x1b[17;%dH%s\x1b[21;12HB: LEAVE", lot == me.cur ? 12 : mine ? 11 : 12, lot == me.cur ? "YOUR RIDE" : mine ? "A: DRIVE IT" : "A: BUY IT");
        return;
    }
    if (ROWS[shop].n && !swatches()) { looks_draw(say); return; }
    if (shop == PARTS_SHOP) {
        heading("PARTS");
        for (int k = 0; k < NUM_PARTS; k++) {
            const int l = r.part[k], y = 20 + k * 16; box(4, y, 248, 14, k == row ? C_EDGE : C_ROW); for (int q = 0; q < MAX_LEVEL; q++) box(116 + q * 14, y + 4, 10, 6, q < l ? C_START : C_BACK);
            if (l == MAX_LEVEL) strcpy(a, "FULL"); else if (me.rep < PART_REP[l]) sprintf(a, "%d REP", PART_REP[l]); else money(PARTS[k].price[l], a);
            printf("\x1b[%d;2H%s\x1b[%d;%dH%s", 3 + k * 2, PARTS[k].name, 3 + k * 2, 30 - (int)strlen(a), a);
        }
        printf("\x1b[19;2H%s", say ? say : PARTS[row].line);
    } else if (shop == TUNER || shop == CUP) { lot_rows(say); return; } else {
        heading("PAINT"); for (int k = 0; k < 16; k++) { const int x = 4 + (k & 3) * 63, y = 20 + (k >> 2) * 32; if (k == row) box(x, y, 58, 28, C_START); box(x + 2, y + 2, 54, 24, C_PAINT + k + (k == 15)); if (me.paint[lot] == k + 1) printf("\x1b[%d;%dHON", 4 + (k >> 2) * 4, 3 + (k & 3) * 8); }
        money(PAINT_PRICE, a); if (say) printf("\x1b[19;2H%s", say); else printf("\x1b[19;2H%s  %s", PAINT[row].name, me.paint[lot] == row + 1 ? "" : a);
    }
    box(4, 162, 120, 26, C_EDGE); box(132, 162, 120, 26, C_ROW); printf("\x1b[21;4H%s\x1b[21;20HB: %s", shop == PARTS_SHOP ? "A: FIT IT" : "A: PAINT IT", shop == PARTS_SHOP ? "LEAVE" : "BACK");
}
/* ---- DIALED IN: the profile, and whatever the parts that are fitted let one adjust */
static uint8_t open_set[NUM_SETTINGS]; static int nopen;
static void lot_rows(const char *say)
{
    char a[32]; const ride_t r = ride(lot);
    if (shop == CUP) {
        heading("THE STREET CUP"); for (int k = 0; k < 3; k++) { const bool shut = k && cup_best(k - 1) < 2; box(4, 20 + k * 32, 248, 30, k == row ? C_EDGE : C_ROW); box(4, 20 + k * 32, 4, 30, shut ? C_BACK : C_CUP); money(cup_prize(k), a); printf("\x1b[%d;2H%s\x1b[%d;%dH%s\x1b[%d;2H%s", 3 + k * 4, CUPS[k].name, 3 + k * 4, 30 - (int)strlen(a), a, 5 + k * 4, shut ? "COME 2ND IN THE ONE BEFORE" : (const char *[]){ "NOT WON YET", "3RD", "2ND", "WON" }[cup_best(k)]); if (!shut) printf("\x1b[%d;22H%d RACES", 5 + k * 4, CUPS[k].races); }
        printf("\x1b[16;2H10, 5, -2 AND -5 POINTS.\x1b[18;2H%s", say ? say : "QUITTING A RACE ENDS THE CUP."); box(4, 162, 120, 26, C_EDGE); box(132, 162, 120, 26, C_ROW); printf("\x1b[21;4HA: ENTER\x1b[21;20HB: LEAVE"); return;
    }
    heading("DIALED IN"); tune_t t; const int p = r.profile == P_AUTO ? P_STREET : r.profile; tune_profile(&t, lot, &r, p); const carspec_t base = ride_spec(lot, &r), s = tuned_spec(lot, &r, P_STREET);
    nopen = 0; for (int k = 0; k < NUM_SETTINGS; k++) { int lo, hi; if (tune_open(&r, k, &lo, &hi)) open_set[nopen++] = k; } if (row > nopen) row = nopen;
    if (row < first) first = row; if (row > first + 7) first = row - 7;
    for (int q = 0; q < 8 && first + q <= nopen; q++) { const int k = first + q; box(4, 20 + q * 16, 248, 14, k == row ? C_EDGE : C_ROW); if (k) tune_text(a, open_set[k - 1], t.at[open_set[k - 1]], &base, &s, &r); else strcpy(a, PROFILE_NAME[r.profile]); printf("\x1b[%d;2H%s\x1b[%d;%dH%s", 3 + q * 2, k ? SETTINGS[open_set[k - 1]].name : "PROFILE", 3 + q * 2, 30 - (int)strlen(a), a); }
    printf("\x1b[19;1H%-30s", say ? say : !row ? nopen ? PROFILE_ABOUT[r.profile] : "FIT PARTS TO ADJUST MORE" : t.at[open_set[row - 1]] > 0 ? SETTINGS[open_set[row - 1]].more : SETTINGS[open_set[row - 1]].less); box(4, 162, 120, 26, C_ROW); box(132, 162, 120, 26, C_EDGE); printf("\x1b[21;3H< > CHANGE\x1b[21;20HB: DONE");
}
static void tuner_step(int up, int go, bool yes)
{
    if (yes && !go) go = 1; if (up) { row = CLAMP(row + up, 0, nopen); sfx(TICK, 70); lot_draw(NULL); } if (!go) return;
    if (!row) me.profile[lot] = (me.profile[lot] + go + NUM_PROFILES) % NUM_PROFILES;
    else { const ride_t r = ride(lot); tune_t t; if (r.profile != P_CUSTOM) { tune_profile(&t, lot, &r, r.profile == P_AUTO ? P_STREET : r.profile); memcpy(me.tune[lot], t.at, NUM_SETTINGS); me.profile[lot] = P_CUSTOM; } const int k = open_set[row - 1]; int lo, hi; tune_open(&r, k, &lo, &hi); me.tune[lot][k] = CLAMP(me.tune[lot][k] + go, lo, hi); }
    sfx(TICK, 90); lot_draw(NULL);
}
static bool cup_enter(int c)
{
    if (c && cup_best(c - 1) < 2) { sfx(LOSE, 70); return false; }
    int from[16], n = 0; for (int k = 0; k < nset; k++) if (EVENT[set[k]].kind != SPEED) from[n++] = set[k]; if (n < 5) return false;
    memset(&cup, 0, sizeof cup); cup.on = true; cup.which = c; uint32_t seed = cup_set() * 31 + c * 7 + (cup_best(c) == 3 ? me.races : 0) + 1; for (int k = 0; k < CUPS[c].races; k++) { seed = seed * 1664525u + 1013904223u; const int q = (seed >> 12) % n; cup.race[k] = from[q]; from[q] = from[--n]; }
    for (int k = 0; k < RIVALS; k++) cup.who[k] = EVENT[cup.race[0]].who[k];
    lot = -1; dress_up(me.cur); panel(0, 0, 0, 0); told = -2; cup_next(); return true;
}
static void show(void) { const ride_t r = trying(); dress(lot, &r, swatches() ? PAINT[row].c : paint_of(lot), true); sound_voice(lot); }
/* returns what there is to pay, or -1 if nothing is bought */
static int looks_step(int up, bool yes, bool *out, const char **say)
{
    const row_t *w = &ROWS[shop].r[looks_row]; static char b[40];
    if (option < 0) {
        if (up) { looks_row = CLAMP(looks_row + up, 0, ROWS[shop].n - 1); sfx(TICK, 70); lot_draw(NULL); }
        else if (yes) { if (!fits(w, lot)) { sfx(LOSE, 70); lot_draw("NOT FOR THIS VEHICLE"); return -1; } const ride_t r = ride(lot); option = have_row(&r, looks_row); if (option < 0) option = 0; row = option; first = 0; sfx(CHECK, 90); show(); lot_draw(NULL); }
        return -1;
    }
    if (*out) { *out = false; option = -1; first = 0; sfx(TICK, 70); show(); lot_draw(NULL); return -1; }
    if (swatches()) return -1;
    if (up) { option = CLAMP(option + up, 0, w->n - 1); sfx(TICK, 70); show(); lot_draw(NULL); }
    if (!yes) return -1;
    ride_t r = ride(lot); if (have(&r, w) == option) { sfx(LOSE, 70); lot_draw("YOU HAVE THAT ONE"); return -1; }
    if (me.rep < rep_of(w, option)) { sfx(LOSE, 70); sprintf(b, "ONLY FOR DRIVERS WITH %d REP", rep_of(w, option)); lot_draw(b); return -1; }
    const int pay = price_of(w, option); if (me.cash < pay) return pay;
    fit(&r, lot, w, option); if (w->field == F(decal) && r.decal && !memcmp(PAINT[r.decal_col & 15].c, paint_of(lot), 3)) r.decal_col = memcmp(PAINT[4].c, paint_of(lot), 3) ? 4 : 0;          /* in the paint's own colour nobody would see it */
    look_write(&r, me.look[lot]); *say = w->field == F(stereo) && r.stereo ? "FITTED. D-PAD UP PLAYS IT" : "FITTED"; return pay;
}
static void shop_open(int which)
{
    shop = which; lot = me.cur; lot_t = 0; page = -1; first = 0; row = looks_row = 0; option = -1; car.vx = car.vz = car.speed = 0; panel(0, 4, 255, 28); consoleSelect(&top); printf("\x1b[2J\x1b[1;1H%s: %s", SHOP[which].name, SHOP[which].what); show(); lot_draw(NULL); sfx(CHECK, 110);
}
static void lot_step(u32 down, u32 held, float dt)
{
    lot_t += dt; int go = 0, up = 0; bool yes = down & KEY_A, out = down & (KEY_B | KEY_START); if (down & KEY_LEFT) go = -1; if (down & KEY_RIGHT) go = 1; if (down & KEY_UP) up = -1; if (down & KEY_DOWN) up = 1;
    const int had = row; const char *say = NULL; char b[48], a[16]; int pay = 0; bool changed = false, fitted = false;
    if (down & KEY_TOUCH) {
        touchPosition at; touchRead(&at);
        if (shop == DEALER || shop == GARAGE) { if (at.py >= 160) out = true; else if (at.py >= 120) { if (at.px < 64) go = -1; else if (at.px >= 192) go = 1; else yes = true; } }
        else if (at.py >= 160) { if (at.px >= 128) out = true; else yes = true; }
        else if (ROWS[shop].n && !swatches()) { if (at.py >= 20 && at.py < 148) { const int k = first + (at.py - 20) / 16, n = option < 0 ? looks_row : option; if (k == n) yes = true; else up = k - n; } }
        else if (shop == TUNER) { if (at.py >= 20 && at.py < 148) { const int k = first + (at.py - 20) / 16; if (k == row) go = at.px >= 128 ? 1 : -1; else up = k - row; } }
        else if (shop == CUP) { if (at.py >= 20 && at.py < 116) up = (at.py - 20) / 32 - row; }
        else if (at.py >= 20 && at.py < 148) row = shop == PARTS_SHOP ? (at.py - 20) / 16 : CLAMP((at.px - 4) / 63, 0, 3) + (at.py - 20) / 32 * 4;
    }
    if (ROWS[shop].n) { const bool was = swatches(); const int p = looks_step(was ? 0 : up, yes, &out, &say); if (p >= 0) { pay = p; changed = p <= me.cash; } if (!was || !swatches()) { yes = false; up = go = 0; } }
    if (shop == LOW_SOCIETY) { const ride_t r = trying(); hydro_show(r.hydro, lot_t, dt); } else hydro(0, false, 0, 0, false, dt);
    if (shop == TUNER) { tuner_step(up, go, yes); yes = false; }
    else if (shop == CUP) { if (up) { row = CLAMP(row + up, 0, 2); sfx(TICK, 70); lot_draw(NULL); } if (yes) { if (cup_enter(row)) return; yes = false; } }
    else if (shop == DEALER || shop == GARAGE) {
        if (go) { do lot = (lot + go + NUM_VEHICLES) % NUM_VEHICLES; while (shop == GARAGE && !(me.own >> lot & 1)); sfx(TICK, 70); show(); lot_draw(NULL); }
        if (yes && lot != me.cur) { const bool mine = me.own >> lot & 1; pay = mine ? 0 : VEHICLES[lot].price; if (me.cash >= pay) { me.own |= 1u << lot; changed = true; say = mine ? "THIS ONE, THEN" : "IT'S YOURS. DRIVE SAFE!"; } }
    } else if (shop == PARTS_SHOP || swatches()) {
        if (shop == PARTS_SHOP) row = (row + up + NUM_PARTS) % NUM_PARTS; else row = (row + go + up * 4 + 16) % 16;
        if (row != had) { sfx(TICK, 70); if (shop == PAINT_SHOP) show(); lot_draw(NULL); }
        if (yes && shop == PARTS_SHOP) {
            const ride_t r = ride(lot); const int l = r.part[row]; fitted = true;
            if (l == MAX_LEVEL) { sfx(LOSE, 70); lot_draw("IT DOES NOT GET ANY BETTER"); }
            else if (me.rep < PART_REP[l]) { sfx(LOSE, 70); sprintf(b, "ONLY FOR DRIVERS WITH %d REP", PART_REP[l]); lot_draw(b); }
            else { pay = PARTS[row].price[l]; if (me.cash >= pay) { me.part[lot][row >> 2] += 1 << (row & 3) * 2; changed = true; say = "FITTED"; } }
        } else if (yes && me.paint[lot] != row + 1) { pay = PAINT_PRICE; if (me.cash >= pay) { me.paint[lot] = row + 1; changed = true; say = "FRESH PAINT"; } }
    }
    if (changed) {
        const int was = my_tier; me.cash -= pay; drive(lot); if (ROWS[shop].n) show(); const bool ok = save_store(); sfx(pay ? WIN : CHECK, 110);
        if (shop == PARTS_SHOP && my_tier > was) { sprintf(b, "TIER %c! NEW RACES ARE OPEN", " CBAS"[my_tier]); say = b; }
        if (fitted && story_note(G_NONE, 0)) { save_store(); say = "A GOAL OF THE STORY IS DONE"; }
        boss_make(); lot_draw(ok ? say : card_says[0] ? card_says : "NOT SAVED");
    } else if (pay > me.cash) { money(pay - me.cash, a); sprintf(b, "YOU NEED %s MORE", a); sfx(LOSE, 70); lot_draw(b); }
    car.rpm += ((held & KEY_R ? VEHICLES[lot].spec.redline * .95f : 900) - car.rpm) * fminf(1, (held & KEY_R ? 2.4f : 2.8f) * dt);
    if (out) { if (shop == TUNER) { drive(me.cur); save_store(); }
        option = -1; lot = -1; dress_up(me.cur); sound_voice(me.cur); panel(0, 0, 0, 0); place_car(&car, SHOP[shop].x, SHOP[shop].z, SHOP[shop].h); cam_h = car.h; consoleSelect(&top); printf("\x1b[2J"); list_close(); told = -2; }
}
/* to the start of a race: the rivals get their vehicles, and for a drag race one's own is tried out first */
static bool nothing(float x, float y, float z, float rad, float *nx, float *nz, float *depth) { return false; }
static int fade;
static bool outside(float x, float z, float by) { return x < -441 - by || x > 421 + by || z < -385 || z > 450; }       /* beyond the city's gates, and this far */
static void area_go(int a)        /* a short fade, and the other one is there */
{
    if (a == area) return; for (int k = 0; k <= 16; k += 2) { setBrightness(1, -k); swiWaitForVBlank(); } while (GFX_STATUS & (1 << 27)) ;
    while (!area_load(a)) { setBrightness(1, 0); consoleSelect(&top); printf("\x1b[2J\x1b[10;2HTHE CARD CAN NOT BE READ.\x1b[12;2HIS IT STILL IN? TRYING AGAIN"); for (int k = 0; k < 60; k++) swiWaitForVBlank(); printf("\x1b[2J"); told = -2; }
    for (int k = RIVALS; k < NPCS; k++) if (npc[k].chase != 1) npc[k].on = false;
    fade = 16;
}
static void begin(int e)
{
    area_go(EVENT[e].layout > 0);
    page = -1; static const uint8_t WHAT[RIVALS][3] = { { 150, 80, 250 }, { 75, 220, 90 }, { 250, 195, 30 } };      /* as their dots on the map */
    suits = EVENT[e].kind == DRAG ? P_DRAG : EVENT[e].kind == CIRCUIT ? P_CIRCUIT : P_SPRINT; drive(me.cur);
    for (int k = 0; k < race_rivals(e); k++) { const int v = EVENT[e].veh[k]; painted(near_list[k], 3300, list_of(S_SIMPLE, v * 2), WHAT[k], false); painted(far_list[k], 480, list_of(S_SIMPLE, v * 2 + 1), WHAT[k], false); }
    if (EVENT[e].kind == DRAG) {
        car_t c; car_reset(&c, 0, 0, 0); c.y = 0; const carinput_t in = { .throttle = 1 }; const ground_t flat = { 0 };
        for (int k = 0; k < 256; k++) { race_dash[k] = k && c.z < race_dash[k - 1] ? race_dash[k - 1] : c.z; if (c.z > 520) { race_dash[k] = race_dash[k - 1] + 5; continue; } for (int q = 0; q < 3; q++) car_step(&c, &spec, &in, 1, &flat, nothing, 1 / 30.f); }
    }
    if (EVENT[e].layout) {          /* how it speeds up, for the rivals to go by */
        car_t c; car_reset(&c, 0, 0, 0); c.y = 0; const carinput_t in = { .throttle = 1 }; const ground_t flat = { 0 }; int q = 0, was = 0;
        for (int k = 0; k < 40; k++) race_pull[k] = 0;
        for (int k = 1; k < 1300 && q < 39 && k - was < 150; k++) { car_step(&c, &spec, &in, 1, &flat, nothing, 1 / 30.f); c.x = c.z = 0; while (q < 39 && c.speed >= 3 * (q + 1)) { race_pull[q++] = 90.0f / (k > was ? k - was : 1); was = k; } }
        for (int k = 0; k < 39; k++) if (race_pull[k] > 9) race_pull[k] = 9;
    }
    race_start(&car, e); cam_h = car.h;
}

#ifndef TESTAT          /* -DTESTAT=x,z,heading */
#define TESTAT HOME_X, HOME_Z, HOME_H
#endif
static void home(void) { const float at[3] = { TESTAT }; area_go(outside(at[0], at[1], 6)); place_car(&car, at[0], at[1], at[2]); cam_h = car.h; }
static void leave_race(void)
{
    const int e = race.event; const bool over = race.state == DONE; if (over && e == CUP_RACE && cup.at < CUPS[cup.which].races) { cup_next(); return; }
    race_quit(); suits = P_STREET; drive(me.cur); boss_make(); wide = !in_city(car.x, car.z); if (e == CUP_RACE && over) cup_table(true); else cup.on = false;
}
/* driving about: hidden things, what the police do, the goals that are not races */
static void roam(float dt)
{
    siren_step(); if (note_t > 0) note_t -= dt; if (race.state != FREE) return; char b[60]; static int turn; if (!(turn++ & 63)) bossy = boss_open();
    int d; const int k = (turn & 1) && in_city(car.x, car.z) && car.y < city_height(car.x, car.z) + 3 ? near_find(&d) : -1;
    if (k >= 0 && d < 12) {
        if (k >= NUM_CASH) { const int q = k - NUM_CASH; me.tips_found[q >> 3] |= 1 << (q & 7); note(TIPS[q], 8); sfx(CHECK, 110); }
        else { me.cash_found[k >> 3] |= 1 << (k & 7); const int worth = k >= HIDDEN ? 1000 : 150 + k % 4 * 50, n = found(me.cash_found, NUM_CASH); me.cash += worth + (n == NUM_CASH ? 10000 : 0); sprintf(b, n == NUM_CASH ? "ALL CASH FOUND: +$%d" : "+$%d   CASH %d OF %d", n == NUM_CASH ? worth + 10000 : worth, n, NUM_CASH); note(b, 2.5f); sfx(WIN, 90); if (story_note(G_CASH, 0)) note("A GOAL OF THE STORY IS DONE. TOUCH STORY TO SEE THE REST", 4); }
        save_store();
    }
    switch (police.scan) {
    case SCAN_CHASE: note("POLICE! LOSE THEM OR STAND STILL AND PAY", 2); sfx(LOSE, 70); break;
    case SCAN_BACKUP: note("ONE MORE CAR IS COMING", 1.5f); break;
    case SCAN_DOWN: note("POLICE CAR OUT OF ACTION", 1.5f); sfx(CHECK, 110); break;
    case SCAN_AWAY: { const int r = police_rep(); me.rep += r; me.escapes += me.escapes < 255; const bool g = story_note(G_ESCAPE, 0); sprintf(b, "YOU LOST THEM. +%d REP%s", r, g ? ". A GOAL OF THE STORY IS DONE" : ""); note(b, 3); sfx(WIN, 100); save_store(); break; }
    case SCAN_CAUGHT: { const int f = police_fine(me.cash, my_tier); me.cash -= f; me.busts += me.busts < 255; sprintf(b, "BUSTED. THE FINE IS $%d", f); note(b, 4); sfx(LOSE, 120); save_store(); break; }
    }
}


int main(void)
{
    world_open(); save_open();
    if (!files_open() || !area_load(0) || !parts_open()) { consoleDemoInit(); printf("\n\n THE GAME CAN NOT FIND ITS FILES.\n\n PLEASE PUT\n\n  StreetRacer64Pocket.nds\n\n IN THE MAIN FOLDER OF THE CARD\n AND START IT AGAIN."); while (1) swiWaitForVBlank(); }
    drive(me.cur); dress_up(me.cur);
#ifdef TESTCAR
    drive(TESTCAR); dress_up(TESTCAR);
#endif
#ifdef TESTCHAPTER
    me.chapter = TESTCHAPTER; for (int k = 0; k < 4; k++) me.count[k] = 0x8000;
#endif
#ifdef TESTLOT
    if (me.cash < 5000) { me.cash = 20000; me.rep = 300; }
#ifdef TESTLOOK
    { ride_t r = ride(me.cur); TESTLOOK; look_write(&r, me.look[me.cur]); dress_up(me.cur); }
#endif
#endif
    starts(); boss_make(); painted(cop_near, 3300, list_of(S_SIMPLE, V_N60 * 2), (const uint8_t[]){ 236, 238, 246 }, false); painted(cop_far, 480, list_of(S_SIMPLE, V_N60 * 2 + 1), (const uint8_t[]){ 236, 238, 246 }, false); screens(); picture_is = -1; dress_up(me.cur); dial_start(); irqSet(IRQ_VBLANK, beat); voice = VOICE[me.cur]; sound_start(false); home(); npc_init();
    float steer = 0; int was = beats, frames = 0, since = 0, cap = 1, busy = 0, busiest = 0; cpuStartTiming(0); uint32_t mark = 0;
    while (1) {
        int n = beats - was; was += n; n = CLAMP(n, 1, 4); const float dt = n / 60.f;
        pmark = cpuGetTiming(); scanKeys(); const u32 held = keysHeld(), down = keysDown(); touchPosition at;
        if (title) {            /* round the car in its lot, until somebody presses a button */
            static float t; t += dt; static bool drawn; if (!drawn) { drawn = true; consoleSelect(&low); printf("\x1b[2J\x1b[8;4HSTREET RACER 64: POCKET"); box(0, 0, 256, 192, C_BACK); box(20, 56, 216, 24, C_ROW); if (me.races) { char b[16]; money(me.cash, b); printf("\x1b[12;4H%s   %d REP   %d WINS", b, (int)me.rep, me.wins); } printf("\x1b[17;6HTOUCH OR PRESS START"); if (card_says[0]) printf("\x1b[22;1H%s", card_says); }
            if (down & (KEY_START | KEY_A | KEY_TOUCH)) { title = false; consoleSelect(&top); printf("\x1b[2J"); sfx(CHECK, 110); cam_h = car.h; was = beats;
#ifdef TESTWAIT         /* tests: a chase, or race number so and so */
                police_step(&car, 0); police.chase = true; police.heat = 1; police.most = 2; npc[COP] = (npc_t){ .on = true, .look = 9, .x = car.x + sinf(car.h) * 14 + 3, .z = car.z + cosf(car.h) * 14, .y = car.y, .sh = sinf(car.h), .ch = cosf(car.h), .hp = 1 };
#endif
#ifdef TESTDUEL
                race_duel(&car, my_class, my_tier, .2f, 0); begin(DUEL);
#endif
#ifdef TESTGATE
                place_car(&car, start[TESTGATE].x - 30 * start[TESTGATE].sh, start[TESTGATE].z - 30 * start[TESTGATE].ch, atan2f(start[TESTGATE].sh, start[TESTGATE].ch)); cam_h = car.h;
#endif
#ifdef TESTRACE
                begin(TESTRACE);
#endif
                continue; }
            signal_time += dt; npc_step(&car, &spec, dt); const float a = car.h + .5f + .7f * sinf(t * .25f); const camera_t cam = { car.x + sinf(a) * 6.6f, car.y + 1.5f, car.z + cosf(a) * 6.6f, car.x, car.y + 1.5f, car.z, 1, 0 }; scene(&cam, false);
            consoleSelect(&top); printf("\x1b[21;10H%s", (int)(t * 1.6f) & 1 ? "           " : "PRESS START"); sound_step(0); for (int k = 0; k < 8; k++) oamClearSprite(&oamMain, k); for (int k = 0; k < 9; k++) oamClearSprite(&oamSub, k); frames = since = busiest = 0; do swiWaitForVBlank(); while (beats - was < 1); mark = cpuGetTiming(); oamUpdate(&oamSub); oamUpdate(&oamMain); continue;
        }
        if (lot >= 0) {         /* in the showroom the city stands still */
            lot_step(down, held, dt); if (lot >= 0) { lot_scene(); radio_step(held & KEY_R ? 0 : ROWS[shop].n ? 44 : 0); sound_step(held & KEY_R ? 1 : 0); for (int k = 0; k < 8; k++) oamClearSprite(&oamMain, k); for (int k = 0; k < 9; k++) oamClearSprite(&oamSub, k); frames = since = busiest = 0; swiWaitForVBlank(); mark = cpuGetTiming(); oamUpdate(&oamSub); oamUpdate(&oamMain); continue; }
            was = beats; continue;
        }
        if (down & KEY_X) view = (view + 1) % 3;
        if (down & KEY_START) { if (race.state == RACE) race_back(&car); else { if (race.state == DONE) leave_race(); else if (race.state == FREE && !police.chase) home(); } cam_h = car.h; }
        bool go = down & KEY_SELECT && page < 0 && story < 0;
        if (down & KEY_TOUCH) {
            touchRead(&at);
            if (page >= 0) {
                const int k = (at.py - 12) / 24, e = page * 6 + k;
                if (at.py >= 162) { if (at.px < 128) list_close(); else { page = (page + 1) % ((nset + 5) / 6); list_draw(); } }
                else if (at.py >= 12 && k < 6 && e < nset) { if (me.rep >= EVENT[set[e]].need && !police.chase) begin(set[e]); else sfx(LOSE, 70); }
            } else if (story >= 0) { if (at.py >= 162) { if (at.px >= 128 && boss_open()) { goal_x = start[BOSS].x; goal_z = start[BOSS].z; goal = true; } story_close(); }
            } else if (act && at.px < 198 && at.py >= 166) go = true;
            else if (at.px >= 198) { if (at.py >= 164) { if (race.state == FREE) { page = 0; list_draw(); } else leave_race(); } else if (at.py >= 136) view = (view + 1) % 3; else if (at.py >= 104 && race.state == FREE) { story = 0; story_draw(); } }
            else { goal_x = wide ? at.px * WS - 960 : at.px * 4.2f - 418; goal_z = wide ? at.py * WS - 880 : at.py * 4.2f - 384; goal = true; }
        }
        if (go) {
            const int what = can_do(); if (what == DO_SHOP) { act = 0; shop_open(near_shop); continue; }
            if (what == DO_DUEL) race_duel(&car, my_class, my_tier, CLAMP(me.duels * .08f, .1f, .9f), me.duels); if (what) begin(what == DO_RACE ? near_gate : DUEL);
        }
        static bool low_ride;low_ride = worn.hydro && race.state == FREE && held & KEY_R && !(held & (KEY_A | KEY_B)) && fabsf(car.speed) < 1.2f; if (worn.stereo && down & KEY_UP && !low_ride) { radio_on = !radio_on; if (race.state == FREE) note(radio_on ? "STEREO ON" : "STEREO OFF", 1.4f); } radio_step(radio_on && worn.stereo ? 36 + 22 * worn.stereo : 0);
        hydro(worn.hydro, low_ride, held & KEY_RIGHT ? 1 : held & KEY_LEFT ? -1 : 0, held & KEY_UP ? 1 : held & KEY_DOWN ? -1 : 0, held & KEY_L, dt);
        carinput_t in = { .throttle = held & KEY_A ? 1 : 0, .brake = held & KEY_B ? 1 : 0, .handbrake = held & KEY_R, .nitro = held & KEY_L && !low_ride };
        for (int k = 0; k < n; k++) {
            steer = dpad_steer(steer, low_ride ? 0 : held & KEY_LEFT ? 1 : held & KEY_RIGHT ? -1 : 0, 1 / 60.f); in.steer = steer;
#ifdef CRUISE    /* straight on, for tests */
            { float e = -car.h + CRUISE; while (e > PI) e -= 2 * PI; while (e < -PI) e += 2 * PI; in.steer = CLAMP(e * 3, -1, 1); }
#endif
#ifdef AUTO     /* drives the race by itself, for tests */
            if (race.state == RACE) { const int q = CLAMP((int)((race.at + 7 + car.speed * .45f) / STEP), 0, race.n - 1); float e = atan2f(race.x[q] - car.x, race.z[q] - car.z) - car.h; while (e > PI) e -= 2 * PI; while (e < -PI) e += 2 * PI;
                in.steer = CLAMP(e * 3, -1, 1); const float l = race.lim[CLAMP((int)(race.at / STEP) + 1, 0, race.n - 1)] * .9f; in.throttle = car.speed < l; in.brake = car.speed > l + 2; }
#endif
#ifdef TESTFLEE     /* tests: a robot that drives the route of a race, with no race on, until it is out of sight for TESTHIDE seconds */
            if (race.state == FREE) { static int at; static bool laid, off; if (!laid) { laid = true; race_lay(TESTFLEE); place_car(&car, race.x[3], race.z[3], atan2f(race.sx[3], race.sz[3])); cam_h = car.h; }
                static int wait; if (wait < 4) { wait++; npc[COP] = (npc_t){ .on = true, .look = 9, .x = car.x - sinf(car.h) * 14, .z = car.z - cosf(car.h) * 14, .y = car.y, .sh = sinf(car.h), .ch = cosf(car.h), .hp = 1 }; }
                for (int k = 0; k < 6; k++) { const int q = (at + 1) % race.n; const float a = race.x[at] - car.x, b = race.z[at] - car.z, c = race.x[q] - car.x, d = race.z[q] - car.z; if (c * c + d * d < a * a + b * b) at = q; }
                const int q = (at + 1 + (int)((6 + car.speed * .45f) / 4)) % race.n; float e = atan2f(race.x[q] - car.x, race.z[q] - car.z) - car.h; while (e > PI) e -= 2 * PI; while (e < -PI) e += 2 * PI; in.steer = CLAMP(e * 3, -1, 1); float l = race.lim[(at + 1) % race.n] * TESTPACE; if (police.hidden > 3) off = true; if (!police.chase) off = true; if (off) l = 0; in.throttle = car.speed < l; in.brake = car.speed > l + 2 && car.speed > .5f; }
#endif
#ifdef TESTRAM      /* tests: it turns on them */
            { const npc_t *c = &npc[COP]; if (c->on && !c->loose) { float e = atan2f(c->x - car.x, c->z - car.z) - car.h; while (e > PI) e -= 2 * PI; while (e < -PI) e += 2 * PI; in.steer = CLAMP(e * 3, -1, 1); in.throttle = 1; } }
#endif
            if (race.state == COUNT) { in.throttle = 0; in.brake = 0; in.nitro = false; steer = 0; }
            if (race.state == DONE && race.t < 3) { in.throttle = 0; in.brake = car.speed > 3; }
            const ground_t g = city_surface(car.x, car.y, car.z); car_step(&car, &spec, &in, ground_grip(g.kind), &g, solid_collide, 1 / 60.f);
        }
        if (area ? !outside(car.x, car.z, 2) : outside(car.x, car.z, 8)) {      /* through a gate: on at the same place and speed in the other area. Not in the middle of a race */
            if (race.state != FREE) { race_back(&car); cam_h = car.h; } else { area_go(!area); note(area ? "HIGHWAY RING 64" : "DOWNTOWN", 2); map_check(); }
        }
        if (fade) { fade -= 2; setBrightness(1, -fade); }
#ifdef TESTCOPS         /* tests: what the police are doing, once a second */
        { static int q; if (++q % 60 == 0) { consoleSelect(&low); for (int k = COP; k < NPCS; k++) { const npc_t *c = &npc[k]; const float a = c->x - car.x, b = c->z - car.z; printf("\x1b[%d;0H%d%d%d D%4d V%3d H%3d %4d%4d ", 14 + k - COP, c->on, c->chase, c->loose, (int)sqrtf(a * a + b * b), (int)(c->v * 3.6f), (int)(c->hp * 100), (int)c->x, (int)c->z); } printf("\x1b[17;0HHEAT %d HID %d SEEN %d DOWN %d  ", (int)(police.heat * 100), (int)police.hidden, police.seen, police.down); } }
#endif
        PROF(0);
        nearest();
        signal_time += dt; car.land = 0; const float hit = car.hit; npc_step(&car, &spec, dt); race_step(&car, dt); police_step(&car, dt); roam(dt);
#ifdef TESTWIN
        if (race.state == RACE && race.time > 2) { race.state = DONE; race.t = 0; race.place = 1; }
#endif
        PROF(1);
        static float quiet, was_hit; quiet -= dt; const float bang = fmaxf(knock, hit > was_hit + 2 ? hit : 0); was_hit = hit; knock = 0; if (bang > 2.5f && quiet <= 0) { sfx(CRASH, CLAMP((int)(bang * 9) + 20, 0, 127)); quiet = .35f; }
        const camera_t cam = chase(held & KEY_Y, dt); scene(&cam, in.brake > 0 && car.gear > 0); if (frames & 1) sound_step(in.throttle);

        race_hud(); consoleSelect(&top); dial(); if ((frames & 3) == 2) printf("\x1b[21;24HKM/H\x1b[22;23HGEAR %c", car.gear ? '0' + car.gear : 'R');
        frames++; since += n;
        if ((frames & 15) == 1 && page < 0 && story < 0) map_check();
        if (page < 0 && story < 0) act_draw(can_do());
        if ((frames & 3) == 0 && page < 0 && story < 0) {
            consoleSelect(&low); printf("\x1b[2;25H$%-6d\x1b[9;25H", (int)me.cash); for (int k = 0; k < 6; k++) putchar(car.nitro * 6 > k + .5f ? '=' : '.');
            if (goal && !act) { const float a = goal_x - car.x, b = goal_z - car.z, d = sqrtf(a * a + b * b); if (d < 14) { goal = false; printf("\x1b[22;0HYOU ARE THERE!         "); } else printf("\x1b[22;0HGOAL: %4d M            ", (int)d); }
        }
        if (since >= 60) { 
#ifdef PROFILE
            consoleSelect(&low); for (int k = 0; k < 8; k++) { printf("\x1b[%d;0H%d:%5d", 2 + k, k, (int)(timerTicks2usec(prof[k]) / frames)); prof[k] = 0; }
#endif
            consoleSelect(&low); if (page < 0 && story < 0) printf("\x1b[11;25HFPS %2d\x1b[12;25HCPU%3d", (frames * 60 + since / 2) / since, busiest); frames = since = busiest = 0; }
        oamRotateScale(&oamSub, 0, (int)((PI - car.h) * (-32768 / (2 * PI))), 256, 256);
        const bool hide = page >= 0 || story >= 0;
        oamSet(&oamSub, 0, map_x(car.x) - 8, map_z(car.z) - 8, 0, 0, SpriteSize_16x16, SpriteColorFormat_16Color, arrow, hide ? -1 : 0, false, hide, false, false, false);
        oamSet(&oamSub, 1, map_x(goal_x) - 8, map_z(goal_z) - 8, 0, 1, SpriteSize_16x16, SpriteColorFormat_16Color, flag, -1, false, !goal || hide, false, false, false);
        for (int k = 0; k < 7; k++) { const npc_t *c = &npc[k < RIVALS ? k : k < 6 ? COP + k - RIVALS : CHALLENGER]; const bool on = c->on && (k < 6 || challenger()) && (k < RIVALS || race.state == FREE); oamSet(&oamSub, 2 + k, map_x(c->x) - 4, map_z(c->z) - 4, 0, k < RIVALS ? 2 + k : k < 6 ? 5 : 6, SpriteSize_8x8, SpriteColorFormat_16Color, dot, -1, false, !on || hide || (!in_city(c->x, c->z) && !wide), false, false, false); }
        PROF(7);
        busy = timerTicks2usec(cpuGetTiming() - mark) / 1000; if (busy > busiest) busiest = busy;
        do swiWaitForVBlank(); while (beats - was < cap);
        mark = cpuGetTiming(); oamUpdate(&oamSub); oamUpdate(&oamMain);
    }
}
