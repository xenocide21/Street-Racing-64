#include <math.h>
#include <string.h>
#include "streets.h"
#include "deck_line.h"
#include "highway_deck.h"
#include "drift_deck.h"
#include "drift_course.h"
#include "derby_ring.h"

streets_t streets;

float city_half_x(int i) { return i == 0 || i == streets.nx - 1 || i == 3 ? 11.0f : 7.5f; }
float city_half_z(int j) { return j == 0 || j == streets.nz - 1 || j == 3 ? 11.0f : 7.5f; }
bool city_corner(int i, int j) { return (i == 0 || i == streets.nx - 1) && (j == 0 || j == streets.nz - 1); }

float ground_grip(int kind) { return kind == 2 ? .74f : kind == 3 ? .80f : 1; }
bool on_road(int kind) { return kind == 0 || (kind == 3 && streets.rally); }
int city_ground(float x, float z)
{
    if (streets.dirt) return 3;
    int a = (int)((x - streets.x0) * 0.5f), b = (int)((z - streets.z0) * 0.5f);
    if (a < 0 || b < 0 || a >= streets.gw || b >= streets.gh) return 0;
    const int k = b * streets.gw + a; if (streets.wall) return streets.raised[k >> 3] >> (7 - (k & 7)) & 1 ? 2 : streets.rally ? 3 : 0;
    return streets.raised[k];
}

/* the square of the height grid under a point, and where in it the point is */
static const int16_t *square(float x, float z, float *u, float *v)
{
    float a = (x - streets.x0) * streets.fine, b = (z - streets.z0) * streets.fine;
    a = a < 1 ? 1 : a > streets.hw - 3 ? streets.hw - 3 : a; b = b < 1 ? 1 : b > streets.hh - 3 ? streets.hh - 3 : b;
    int i = a, j = b; *u = a - i; *v = b - j; return streets.ht + j * streets.hw + i;
}

float city_height(float x, float z)
{
    float u, v; const int16_t *h = square(x, z, &u, &v); int w = streets.hw;
    return ((h[0] * (1 - u) + h[1] * u) * (1 - v) + (h[w] * (1 - u) + h[w + 1] * u) * v) * (1 / 128.0f);
}

/* The bridge to the hillside and its ramp lie above other roads. Whoever is at height y is up there when their feet are;
   says how far inside the edge (x, z) is (then *nx, *nz point away from it), and the height and slope. */
typedef struct { float in, y, nx, nz, gx, gz; } deck_t;
static void deck_piece(const float (*s)[4], int n, int k, float x, float z, deck_t *d)
{
    const float *a = s[k], *b = s[k + 1], vx = b[0] - a[0], vz = b[1] - a[1], l = vx * vx + vz * vz; float t = ((x - a[0]) * vx + (z - a[1]) * vz) / l;
    if (t < (k ? -.3f : 0) || t > (k < n - 2 ? 1.3f : 1)) return;       /* open at both ends; in a bend the pieces overlap */
    t = t < 0 ? 0 : t > 1 ? 1 : t; const float dx = x - a[0] - vx * t, dz = z - a[1] - vz * t, w = a[3] + (b[3] - a[3]) * t, d2 = dx * dx + dz * dz;
    if (w - d->in <= 0 || d2 >= (w - d->in) * (w - d->in)) return;
    const float r = sqrtf(d2) + 1e-4f, up = (b[2] - a[2]) / l; *d = (deck_t){ w - r, a[2] + (b[2] - a[2]) * t, -dx / r, -dz / r, up * vx, up * vz };
}
/* the ramps of the garage. There are storeys above each other: only the one within reach of height y counts */
static bool on_ramp(float x, float y, float z, deck_t *d)
{
    if (x > DRIFT_EAST || y < -50) return false;
    for (int k = 0; k < DRIFT_LEVELS - 1; k++) {
        const float f = DRIFT_RAMP[k][0], h = DRIFT_RAMP[k][1], up = DRIFT_STOREY / (h - f), at = k * DRIFT_STOREY + (x - f) * up; if (x < f || x > h || fabsf(z) >= DRIFT_RAMP_W || fabsf(at - y) > 1.8f) continue;
        *d = (deck_t){ DRIFT_RAMP_W - fabsf(z), at, 0, z > 0 ? -1 : 1, up, 0 }; return true;
    }
    const float vx = DRIFT_COIL_X - x, r = sqrtf(vx * vx + z * z), in = DRIFT_COIL_W - fabsf(r - DRIFT_COIL_R); if (in <= 0) return false;
    float a = atan2f(-z, vx); if (a < 0) a += 6.2831853f;           /* from the west by the north */
    const float all = 6.2831853f - 2 * DRIFT_COIL_OPEN, t = (a - DRIFT_COIL_OPEN) / all; if (t < 0 || t > 1) return false;
    int k = floorf(y / DRIFT_STOREY - t + .5f); k = k < 0 ? 0 : k > DRIFT_LEVELS - 2 ? DRIFT_LEVELS - 2 : k; const float at = (k + t) * DRIFT_STOREY; if (fabsf(at - y) > 1.8f) return false;
    const float side = r > DRIFT_COIL_R ? 1 : -1, up = DRIFT_STOREY / (all * r * r); *d = (deck_t){ in, at, vx / r * side, -z / r * side, -z * up, -vx * up }; return true;
}
static int storey(float x, float y) { const int k = (y + 1.5f) / DRIFT_STOREY; return x > DRIFT_EAST || y < 0 ? 0 : k > DRIFT_LEVELS - 1 ? DRIFT_LEVELS - 1 : k; }
ground_t drift_surface(float x, float y, float z) { deck_t on; if (on_ramp(x, y, z, &on)) return (ground_t){ on.y, on.gx, on.gz, 0 }; return (ground_t){ storey(x, y) * DRIFT_STOREY, 0, 0, 0 }; }
float city_floor(float y) { return !streets.floors || y < 0 ? 0 : fminf(floorf(y / DRIFT_STOREY), DRIFT_LEVELS - 1) * DRIFT_STOREY; }
float city_ceiling(float x, float y, float z) { return !streets.floors || x > DRIFT_EAST || y > (DRIFT_LEVELS - 1) * DRIFT_STOREY - .4f ? 1e6f : drift_surface(x, y, z).y + DRIFT_ROOM; }

static bool on_deck(float x, float y, float z, deck_t *d)
{
    if (streets.floors) return on_ramp(x, y, z, d);
    #define COUNT(s) (int)(sizeof(s) / sizeof(s)[0])
    if (streets.highway) {              /* three short straight ones */
        d->in = 0; for (int k = 0; k < COUNT(HIGHWAY_DECK); k++) deck_piece(HIGHWAY_DECK[k], 2, 0, x, z, d);
        return d->in > 0 && y > d->y - 2.5f;
    }
    if (!streets.nx || streets.wall || y < -50 || z < DECK_MAIN[0][1] || x < DECK_LOOP[0][0] - 10 || x > DECK_MAIN[0][0] + 11) return false;
    d->in = -2.5f; int k = (z - DECK_MAIN[0][1]) / (DECK_MAIN[1][1] - DECK_MAIN[0][1]);
    if (k < COUNT(DECK_MAIN) - 1) deck_piece(DECK_MAIN, COUNT(DECK_MAIN), k, x, z, d);
    if (z > 262 && z < 356) for (k = 0; k < COUNT(DECK_LOOP) - 1; k++) deck_piece(DECK_LOOP, COUNT(DECK_LOOP), k, x, z, d);
    if (d->in <= -2.5f || y < d->y - 2.5f) return false;
    return d->in > 0 || y > city_height(x, z) + 1;                      /* beside it, only those who are up there */
}

ground_t city_surface(float x, float y, float z)
{
    if (streets.floors) return drift_surface(x, y, z);
    deck_t on; if (on_deck(x, y, z, &on)) return (ground_t){ on.y, on.gx, on.gz, 0 };
    float u, v; const int16_t *h = square(x, z, &u, &v); const int w = streets.hw;
    float a = (1 - u) * (1 - v), b = u * (1 - v), c = (1 - u) * v, d = u * v;
    #define GX(p) ((p)[1] - (p)[-1])
    #define GZ(p) ((p)[w] - (p)[-w])
    const int kind = city_ground(x, z);
    return (ground_t){ (h[0] * a + h[1] * b + h[w] * c + h[w + 1] * d) * (1 / 128.0f) + (!streets.wall && kind ? 0.125f : 0),
                       (GX(h) * a + GX(h + 1) * b + GX(h + w) * c + GX(h + w + 1) * d) * (streets.fine * (1 / 256.0f)),
                       (GZ(h) * a + GZ(h + 1) * b + GZ(h + w) * c + GZ(h + w + 1) * d) * (streets.fine * (1 / 256.0f)), kind, streets.airport };
}

void place_car(car_t *c, float x, float z, float h) { place_car_at(c, x, ON_GROUND, z, h); }
void place_car_at(car_t *c, float x, float y, float z, float h)
{
    ground_t g = city_surface(x, y, z); car_reset(c, x, z, h); c->y = g.y; car_tilt(&g, h, &c->tpitch, &c->troll);
}

static bool edge_gone; void edge_open(bool on) { edge_gone = on; }
bool city_collide(float x, float y, float z, float rad, float *nx, float *nz, float *depth)
{
    deck_t on;
    if (streets.highway && on_deck(x, y, z, &on)) { *nx = on.nx; *nz = on.nz; *depth = rad > on.in ? rad - on.in : 0; return rad > on.in; }
    if (streets.wall && edge_gone && !streets.nx && !streets.highway && !streets.airport && !streets.dirt && !streets.rally) { *depth = 0; return false; }
    if (streets.wall) {
        float a = (x - streets.x0) * 0.25f, b = (z - streets.z0) * 0.25f;
        a = a < 0 ? 0 : a > streets.ww - 1.01f ? streets.ww - 1.01f : a; b = b < 0 ? 0 : b > streets.wh - 1.01f ? streets.wh - 1.01f : b;
        int i = a, j = b; a -= i; b -= j; const int8_t *t = streets.wall + j * streets.ww + i, *n = t + streets.ww;
        float d = ((t[0] * (1 - a) + t[1] * a) * (1 - b) + (n[0] * (1 - a) + n[1] * a) * b) * 0.25f;
        if (d >= rad) { *depth = 0; return false; }
        float gx = (t[1] - t[0]) * (1 - b) + (n[1] - n[0]) * b, gz = (n[0] - t[0]) * (1 - a) + (n[1] - t[1]) * a, l = sqrtf(gx * gx + gz * gz) + 1e-4f;
        *nx = gx / l; *nz = gz / l; *depth = rad - d; return true;
    }
    if (on_deck(x, y, z, &on)) { *nx = on.nx; *nz = on.nz; *depth = rad > on.in ? rad - on.in : 0; return rad > on.in; }
    float best = 0; if (streets.floors) { x += storey(x, y) * DRIFT_STRIDE; goto lists; }         /* what is solid on the upper floors is farther east in the lists */
    {   /* the barrier round the ring road's corners */
    float cx0 = streets.xs[0] + CITY_R, cx1 = streets.xs[streets.nx - 1] - CITY_R, cz0 = streets.zs[0] + CITY_R, cz1 = streets.zs[streets.nz - 1] - CITY_R;
    if ((x < cx0 || x > cx1) && (z < cz0 || z > cz1)) {
        float dx = x - (x < cx0 ? cx0 : cx1), dz = z - (z < cz0 ? cz0 : cz1), r = sqrtf(dx * dx + dz * dz), lim = CITY_R + 14.0f - rad;
        if (r > lim) { best = r - lim; *nx = -dx / r; *nz = -dz / r; }
    }
    }
lists:;
    int a = (int)((x - streets.x0) / 32.0f), b = (int)((z - streets.z0) / 32.0f);
    if (a >= 0 && b >= 0 && a < streets.qw && b < streets.qh) {
        int q = b * streets.qw + a;
        for (int k = streets.qstart[q]; k < streets.qstart[q + 1]; k++) {
            int id = streets.qlist[k];
            float dx, dz, r = rad;
            if (id < streets.nrect) {
                const float *t = streets.rect + id * 4;
                float px = x < t[0] ? t[0] : x > t[2] ? t[2] : x, pz = z < t[1] ? t[1] : z > t[3] ? t[3] : z;
                dx = x - px; dz = z - pz;
                if (dx == 0 && dz == 0) {           /* centre inside: leave by the nearest side */
                    float l = x - t[0], rr = t[2] - x, u = z - t[1], d = t[3] - z, m = fminf(fminf(l, rr), fminf(u, d));
                    if (m + rad > best) { best = m + rad; *nx = m == l ? -1 : m == rr ? 1 : 0; *nz = *nx != 0 ? 0 : m == u ? -1 : 1; }
                    continue;
                }
            } else {
                const float *t = streets.circ + (id - streets.nrect) * 3;
                dx = x - t[0]; dz = z - t[1]; r += t[2];
            }
            float d2 = dx * dx + dz * dz;
            if (d2 >= r * r) continue;
            float d = sqrtf(d2) + 1e-5f;
            if (r - d > best) { best = r - d; *nx = dx / d; *nz = dz / d; }
        }
    }
    *depth = best;
    return best > 0;
}

/* the barriers of the stadium. Which pieces come near each 16 m square of it is worked out when a course is set up */
enum { COURSE_W = 9, COURSE_H = 7, COURSE_MOST = 28 };
#define COURSE_X0 -2.0f
#define COURSE_Z0 -56.0f
#define COURSE_THICK .28f
static int course_now = -1; static uint8_t course_n[COURSE_H][COURSE_W]; static uint16_t course_list[COURSE_H][COURSE_W][COURSE_MOST];
void course_use(int k)
{
    if (k == course_now) return;
    course_now = k; memset(course_n, 0, sizeof course_n); if (k < 0) return;
    for (int p = COURSE_FROM[k]; p < COURSE_FROM[k + 1]; p++) {
        const short *t = COURSE_PIECE[p]; const float x0 = fminf(t[0], t[2]) / 16 - 2 - COURSE_X0, x1 = fmaxf(t[0], t[2]) / 16 + 2 - COURSE_X0, z0 = fminf(t[1], t[3]) / 16 - 2 - COURSE_Z0, z1 = fmaxf(t[1], t[3]) / 16 + 2 - COURSE_Z0;
        for (int b = fmaxf(0, z0) / 16; b <= z1 / 16 && b < COURSE_H; b++) for (int a = fmaxf(0, x0) / 16; a <= x1 / 16 && a < COURSE_W; a++) if (course_n[b][a] < COURSE_MOST) course_list[b][a][course_n[b][a]++] = p;
    }
}
static bool ring_on; void ring_use(bool on) { ring_on = on; }
/* how far a point inside the ring is from its barriers, and the way back in */
static float ring_room(float x, float z, float *nx, float *nz)
{
    const float a = fabsf(x) - (RING_HALF_X - RING_ROUND), b = fabsf(z - RING_Z) - (RING_HALF_Z - RING_ROUND), sx = x > 0 ? -1 : 1, sz = z > RING_Z ? -1 : 1;
    if (a > 0 && b > 0) { const float r = sqrtf(a * a + b * b) + 1e-5f; *nx = sx * a / r; *nz = sz * b / r; return RING_ROUND - r; }
    *nx = a > b ? sx : 0; *nz = a > b ? 0 : sz; return RING_ROUND - (a > b ? a : b);
}
bool course_away(int chunk) { if (streets.dirt) return chunk >= DERBY_CHUNK && !ring_on; return streets.floors && chunk >= COURSE_CHUNK[0] && (course_now < 0 || chunk < COURSE_CHUNK[course_now] || chunk >= COURSE_CHUNK[course_now + 1]); }

bool solid_collide(float x, float y, float z, float rad, float *nx, float *nz, float *depth)
{
    if (streets.dirt && ring_on) { const float in = ring_room(x, z, nx, nz); *depth = rad > in ? rad - in : 0; return rad > in; }
    bool hit = city_collide(x, y, z, rad, nx, nz, depth); if (!streets.floors || course_now < 0) return hit;
    const int a = floorf((x - COURSE_X0) / 16), b = floorf((z - COURSE_Z0) / 16); if (a < 0 || b < 0 || a >= COURSE_W || b >= COURSE_H || y > 1) return hit;
    float best = hit ? *depth : 0;
    for (int k = 0; k < course_n[b][a]; k++) {
        const short *t = COURSE_PIECE[course_list[b][a][k]]; const float px = t[0] * .0625f, pz = t[1] * .0625f, ex = t[2] * .0625f - px, ez = t[3] * .0625f - pz; float at = ((x - px) * ex + (z - pz) * ez) / (ex * ex + ez * ez); at = at < 0 ? 0 : at > 1 ? 1 : at;
        const float dx = x - px - ex * at, dz = z - pz - ez * at, d2 = dx * dx + dz * dz, r = rad + COURSE_THICK; if (d2 >= r * r) continue;
        const float d = sqrtf(d2) + 1e-5f; if (r - d > best) { best = r - d; *nx = dx / d; *nz = dz / d; }
    }
    *depth = best; return best > 0;
}

float signal_time;
int signal_at(int i, int j, bool alongx)
{
    if (i <= 0 || j <= 0 || i >= streets.nx - 1 || j >= streets.nz - 1) return SIGNAL_GO;
    float t = signal_time + i * 3.7f + j * 5.3f + (alongx ? 9 : 0); t -= 18 * (int)(t / 18);
    return t < 6.2f ? SIGNAL_GO : t < 7.8f ? SIGNAL_AMBER : SIGNAL_STOP;
}
