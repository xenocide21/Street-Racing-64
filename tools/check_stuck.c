/* Looks for places a car can get into and not out of again: in houses, between walls, on roofs, off the map.
 *   cc -O2 -Itools/pc -Isrc tools/check_stuck.c src/streets.c src/roads.c src/car.c -lm -o /tmp/check_stuck && for w in city track hills highway airport drift derby rally; do /tmp/check_stuck assets/data $w & done; wait
 * First the map: from every place a car can come down on, is there a way back to the road, driving and dropping off edges? Then RUNS wild drives (3000), full
 * throttle into everything, off every crest and roof: none may end where there is no way back, outside the map or below the ground. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "roads.h"
#include "streets.h"
#include "drift_deck.h"

static uint8_t *file;
static uint32_t u32(size_t o) { return (uint32_t)file[o] << 24 | file[o + 1] << 16 | file[o + 2] << 8 | file[o + 3]; }
static void *words(size_t o, int n) { uint32_t *v = malloc(n * 4 + 4); for (int k = 0; k < n; k++) v[k] = u32(o + k * 4); return v; }
static void *shorts(size_t o, int n) { uint16_t *v = malloc(n * 2 + 2); for (int k = 0; k < n; k++) v[k] = file[o + k * 2] << 8 | file[o + k * 2 + 1]; return v; }
static void load(const char *dir, const char *name)
{
    char path[300]; snprintf(path, sizeof path, "%s/%s.bin", dir, name); FILE *f = fopen(path, "rb"); file = calloc(4 << 20, 1); if (!f || !fread(file, 1, 4 << 20, f)) { printf("no %s\n", path); exit(1); } fclose(f);
    uint32_t h[41]; for (int k = 0; k < 41; k++) h[k] = u32(k * 4);
    const uint32_t *off = h + 24; streets_t *s = &streets; float at[2]; memcpy(at, h + 22, 8);
    *s = (streets_t){ .x0 = at[0], .z0 = at[1], .nrect = h[10], .ncirc = h[11], .qw = h[12], .qh = h[13], .gw = h[14], .gh = h[15], .nx = h[16], .nz = h[17], .hw = h[18], .hh = h[19], .ww = h[20], .wh = h[21], .fine = STREETS_FINE(h),
        .highway = !strcmp(name, "highway"), .airport = !strcmp(name, "airport"), .floors = !strcmp(name, "drift"), .dirt = !strcmp(name, "derby"), .rally = !strcmp(name, "rally") };
    s->rect = words(off[7], s->nrect * 4); s->circ = words(off[8], s->ncirc * 3); s->qstart = shorts(off[9], s->qw * s->qh + 1); s->qlist = shorts(off[10], s->qstart[s->qw * s->qh]); s->raised = file + off[11];
    s->xs = words(off[12], s->nx + s->nz); s->zs = s->xs + s->nx; s->ht = shorts(off[13], s->hw * s->hh); s->wall = s->ww ? (int8_t *)file + off[14] : NULL; s->top = off[15] ? shorts(off[15], s->nrect) : NULL;
}

/* ---- the map as places 1 m apart, each at up to LEVELS heights */
enum { LEVELS = 6 };
#define ROOM 1.0f
static int W, H; typedef struct { float y; int to[4]; bool ok; } place_t; static place_t *map; static uint8_t *count; static int *todo, ntodo;
static int at(float x, float y, float z)
{
    const int a = x - streets.x0, b = z - streets.z0; if (a < 0 || b < 0 || a >= W || b >= H) return -1;
    const int c = b * W + a; for (int k = 0; k < count[c]; k++) if (fabsf(map[c * LEVELS + k].y - y) < 1.2f) return c * LEVELS + k;
    if (count[c] == LEVELS) return c * LEVELS;
    const int id = c * LEVELS + count[c]++; map[id] = (place_t){ .y = y, .to = { -1, -1, -1, -1 } }; todo[ntodo++] = id; return id;
}
/* where a car comes to rest that is let go here: down onto what is below, and pushed out of what is in the way */
static int settle(float x, float y, float z)
{
    for (int k = 0; k < 12; k++) {
        float nx, nz, d; if (solid_collide(x, y, z, ROOM, &nx, &nz, &d)) { x += nx * (d + .02f); z += nz * (d + .02f); continue; }
        const float to = city_surface(x, y, z).y; if (fabsf(to - y) < .02f) return at(x, to, z); y = to;
    }
    return -1;
}

/* where one can drive or drop to from each place found, from the k-th on */
static void explore(int k)
{
    float nx, nz, d;
    for (; k < ntodo; k++) {
        const int id = todo[k], c = id / LEVELS; const float px = streets.x0 + c % W + .5f, pz = streets.z0 + c / W + .5f;
        for (int q = 0; q < 4; q++) {
            const float qx = px + (q == 0) - (q == 1), qz = pz + (q == 2) - (q == 3); const float py = map[id].y;
            if (solid_collide(qx, py, qz, ROOM * .9f, &nx, &nz, &d) && d > .3f && nx * (qx - px) + nz * (qz - pz) < .1f) continue;         /* a wall in the way, unless it is one that sends it on */
            const float up = city_surface(qx, py + .3f, qz).y; if (up > py + 1) continue;
            const int to = settle(qx, up, qz); map[id].to[q] = to;
        }
    }
}
/* is there a way back from there? */
static bool way_back(int id)
{
    static int *list; if (!list) list = malloc(sizeof(int) * W * H * LEVELS); static uint8_t *seen; if (!seen) seen = malloc(W * H * LEVELS); memset(seen, 0, W * H * LEVELS);
    int n = 0; if (id < 0) return false; list[n++] = id; seen[id] = 1;
    for (int k = 0; k < n; k++) { if (map[list[k]].ok) return true; for (int q = 0; q < 4; q++) { const int t = map[list[k]].to[q]; if (t >= 0 && !seen[t]) seen[t] = 1, list[n++] = t; } }
    return false;
}

/* within the walls round the city */
static bool inside(float x, float z) { return !streets.top || (x > streets.xs[0] - 12 && x < streets.xs[streets.nx - 1] + 12 && z > streets.zs[0] - 12 && z < streets.zs[streets.nz - 1] + 12); }
static bool in_coil(float x, float z) { return streets.floors && fabsf(hypotf(x - DRIFT_COIL_X, z) - DRIFT_COIL_R) < DRIFT_COIL_W; }
/* where the road goes on into the next area */
static bool gone(const char *name, float x, float z) { return !strcmp(name, "city") ? z > 416 && x > 190 && x < 240 : !strcmp(name, "airport") && z > 612 && fabsf(x) < 14; }
/* how high level k is there, on its ramp or beside it */
static float level(float x, float z, int k) { if (x > DRIFT_EAST) return 0; if (in_coil(x, z)) return city_surface(x, k * DRIFT_STOREY + 2, z).y; if (k < DRIFT_LEVELS - 1 && fabsf(z) < DRIFT_RAMP_W && x > DRIFT_RAMP[k][0] && x < DRIFT_RAMP[k][1]) return DRIFT_STOREY * (k + (x - DRIFT_RAMP[k][0]) / (DRIFT_RAMP[k][1] - DRIFT_RAMP[k][0])); return k * DRIFT_STOREY; }
static float rnd(float a, float b) { return a + (b - a) * (rand() % 10001) / 10000.0f; }
static void start(float *x, float *y, float *z, float *h)
{
    *y = ON_GROUND;
    if (streets.nx && !streets.floors) { if (rand() & 1) { *z = streets.zs[rand() % streets.nz]; *x = rnd(streets.xs[0] + 70, streets.xs[streets.nx - 1] - 70); *h = rand() & 1 ? 1.57f : -1.57f; } else { *x = streets.xs[rand() % streets.nx]; *z = rnd(streets.zs[0] + 70, streets.zs[streets.nz - 1] - 70); *h = rand() & 1 ? 0 : 3.14f; } }
    else { const int r = rand() % road_count(); road_at(r, rnd(0, road_length(r)), 0, x, z, h); if (rand() & 1) *h += 3.14159f; if (streets.floors) *y = level(*x, *z, rand() % DRIFT_LEVELS); }
}

int main(int argc, char **argv)
{
    if (argc < 3) return 1;
    const char *name = argv[2]; load(argv[1], name); const int runs = getenv("RUNS") ? atoi(getenv("RUNS")) : 3000; srand(getenv("SEED") ? atoi(getenv("SEED")) : 1);
    static const struct { const char *name; int net; } NET[] = { { "hills", NET_HILLS }, { "highway", NET_HIGHWAY }, { "airport", NET_AIRPORT }, { "drift", NET_DRIFT } }; road_net(NET_HILLS); int net = -1; for (int k = 0; k < 4; k++) if (!strcmp(name, NET[k].name)) road_net(net = NET[k].net);
    W = streets.gw * 2; H = streets.gh * 2; map = malloc(sizeof *map * W * H * LEVELS); count = calloc(W * H, 1); todo = malloc(sizeof(int) * W * H * LEVELS);
    /* the roads are where one wants to be: all that is joined to the first start both ways */
    float x, y, z, h; int found = 0;
    int home[400], homes = 0; for (int k = 0; k < 400; k++) {
        if (net >= 0 || streets.nx) start(&x, &y, &z, &h); else { float nx, nz, d; x = streets.x0 + rnd(10, W - 10); z = streets.z0 + rnd(10, H - 10); if (homes || solid_collide(x, 0, z, 5, &nx, &nz, &d)) continue; }
        for (float up = 0; up < (streets.floors && x < DRIFT_EAST ? 4 * DRIFT_STOREY : 1); up += DRIFT_STOREY) { if (streets.floors) { float nx, nz, d; if (solid_collide(x, level(x, z, up / DRIFT_STOREY), z, ROOM, &nx, &nz, &d)) continue; } home[homes] = settle(x, streets.floors ? level(x, z, up / DRIFT_STOREY) : city_surface(x, ON_GROUND, z).y, z); if (home[homes] >= 0 && homes < 399) homes++; }
    }
    const bool sky = streets.top; if (sky) for (int b = 0; b < H; b++) for (int a = 0; a < W; a++) { float nx, nz, d; x = streets.x0 + a + .5f; z = streets.z0 + b + .5f; if (inside(x, z) && !solid_collide(x, 200, z, ROOM, &nx, &nz, &d)) settle(x, city_surface(x, 200, z).y, z); }
    explore(0);
    int good = 0; if (!homes) { printf("%s: no start\n", name); return 1; }
    /* what the roads lead to, both ways: first everything that leads to the start */
    for (int k = 0; k < homes; k++) map[home[k]].ok = true; for (bool more = true; more;) { more = false; for (int k = ntodo - 1; k >= 0; k--) { place_t *p = &map[todo[k]]; if (!p->ok) for (int q = 0; q < 4; q++) if (p->to[q] >= 0 && map[p->to[q]].ok) { p->ok = more = true; break; } } for (int k = 0; k < ntodo; k++) { place_t *p = &map[todo[k]]; if (!p->ok) for (int q = 0; q < 4; q++) if (p->to[q] >= 0 && map[p->to[q]].ok) { p->ok = more = true; break; } } }
    for (int k = 0; k < ntodo; k++) {
        const place_t *p = &map[todo[k]]; const int c = todo[k] / LEVELS; if (p->ok) { good++; continue; }
        static float seen[400][2]; const float px = streets.x0 + c % W + .5f, pz = streets.z0 + c / W + .5f; bool old = false; for (int q = 0; q < found && q < 400; q++) if (hypotf(seen[q][0] - px, seen[q][1] - pz) < 25) old = true;
        if (old || found == 400) continue; seen[found][0] = px; seen[found++][1] = pz; if (found <= 40) printf("  %s: no way back from %.0f %.0f, %.1f m high (ground %.1f)\n", name, px, pz, p->y, city_height(px, pz));
    }
    printf("%s: %d places, %d with a way back, %d spots without\n", name, ntodo, good, found);

    int bad = 0, roofs = 0; float high = 0, far = 0, hx = 0, hz = 0;
    for (int r = 0; r < runs; r++) {
        car_t c; carspec_t s = CAR_TUNES[TUNE_MAX]; if (rand() & 1) { s.half = 1.12f; s.nose = 2.9f; s.tail = 2.7f; } s.torque *= rnd(1, 2);
        if (net >= 0 || streets.nx) start(&x, &y, &z, &h); else { float nx, nz, d; do { x = streets.x0 + rnd(10, W - 10); z = streets.z0 + rnd(10, H - 10); } while (solid_collide(x, 0, z, 5, &nx, &nz, &d) || at(x, city_surface(x, ON_GROUND, z).y, z) < 0 || !map[at(x, city_surface(x, ON_GROUND, z).y, z)].ok); h = rnd(-3, 3); }
        if (r % 4 == 1 && streets.top) do { x = rnd(streets.x0, streets.x0 + W); z = rnd(streets.z0, streets.z0 + H); } while (!inside(x, z));        /* anywhere on the lots too */
        float nx, nz, d; if (solid_collide(x, y, z, 3.2f, &nx, &nz, &d)) { r--; continue; }
        place_car_at(&c, x, y, z, h + rnd(-.3f, .3f)); const float v = rnd(20, 95); c.vx = sinf(c.h) * v; c.vz = cosf(c.h) * v; c.gear = 5; carinput_t in = { .throttle = 1 }; const float sx = x, sz = z; const char *why = NULL; bool up = false; float lx = x, lz = z;
        for (int k = 0; (k < 120 * 14 || c.air > 0) && k < 120 * 30 && !why; k++) {
            if (k % 70 == 0) { in.steer = rnd(-1, 1) * (rand() % 3 == 0 ? 1 : .15f); in.handbrake = rand() % 9 == 0; in.nitro = rand() & 1; } if (k > 120 * 10) { in = (carinput_t){ .brake = c.gear ? 1 : 0 }; }
            const ground_t g = city_surface(c.x, c.y, c.z); car_step(&c, &s, &in, ground_grip(g.kind), &g, solid_collide, 1 / 120.0f);
            const float over = c.y - city_height(c.x, c.z); if (over > high) { high = over; hx = c.x; hz = c.z; } if (streets.top && g.y > city_height(c.x, c.z) + 6 && c.y < g.y + .1f) up = true;
            const float jump = hypotf(c.x - lx, c.z - lz); if (jump > far) far = jump; lx = c.x; lz = c.z;
            if (gone(name, c.x, c.z)) goto next; if (!isfinite(c.x + c.y + c.z)) why = "not a number"; else if (c.x < streets.x0 || c.z < streets.z0 || c.x > streets.x0 + W || c.z > streets.z0 + H) why = "off the map"; else if (c.y < g.y - .5f) why = "under the ground";
        }
        roofs += up; if (!why) { bool ok = false; for (int q = 0; q < 25 && !ok; q++) { const float qx = c.x + q % 5 - 2, qz = c.z + q / 5 - 2; const int a = qx - streets.x0, b = qz - streets.z0; if (a >= 0 && b >= 0 && a < W && b < H) for (int k = 0; k < count[b * W + a]; k++) if (map[(b * W + a) * LEVELS + k].ok && fabsf(map[(b * W + a) * LEVELS + k].y - c.y) < 3 ) ok = true; } if (!ok) { const int from = ntodo, id = settle(c.x, c.y, c.z); explore(from); if (!way_back(id)) why = "no way back"; } }
        if (why && bad++ < 25) printf("  %s: %s at %.1f %.1f, %.1f m up, from %.0f %.0f heading %.2f at %.0f m/s\n", name, why, c.x, c.z, c.y - city_height(c.x, c.z), sx, sz, h, v);
        next:;
    }
    printf("%s: %d drives, %d went wrong, %d came down on a roof, highest %.0f m up at %.0f %.0f, farthest push %.1f m\n", name, runs, bad, roofs, high, hx, hz, far); return bad || found;
}
