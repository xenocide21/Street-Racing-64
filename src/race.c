#include <math.h>
#include <string.h>
#include "race.h"
#include "streets.h"
#include "track.h"

#define G 9.81f
#define PI 3.14159265f

event_t EVENTS[NUM_EVENTS] = {      /* saved by number: only add at the end */
    { "DOWNTOWN DASH",  { "VEGA", "ROOK", "DELTA" },   RT_SPRINT,  CLASS_STREET, 5, { { 3, 4 }, { 3, 2 }, { 1, 2 }, { 1, 5 }, { 4, 5 } }, 1500, 0.00f, 0, 20, { V_TENSHI, V_TENSHI, V_TANUKI }, .cap = TIER_B },
    { "RING RUNNER",    { "NOVA", "KNOX", "SABLE" },   RT_SPRINT,  CLASS_STREET, 4, { { 0, 5 }, { 0, 0 }, { 6, 0 }, { 6, 4 } }, 3000, 0.34f, 40, 35, { V_NORDEN, V_ESTATE, V_GRILLO }, .cap = TIER_B },
    { "NEON ZIGZAG",    { "JINX", "ONYX", "BLAZE" },   RT_SPRINT,  CLASS_STREET, 7, { { 5, 5 }, { 5, 4 }, { 3, 4 }, { 3, 2 }, { 2, 2 }, { 2, 1 }, { 5, 1 } }, 6000, 0.60f, 150, 60, { V_GRILLO, V_NORDEN, V_WASP }, .cap = TIER_B },
    { "MARKET LOOP",    { "PIKE", "WREN", "MOSS" },    RT_CIRCUIT, CLASS_STREET, 4, { { 1, 2 }, { 3, 2 }, { 3, 4 }, { 1, 4 } }, 2200, 0.12f, 20, 25, { V_TENSHI, V_GRILLO, V_RANCHER }, 2, .cap = TIER_B },
    { "GRAND LOOP",     { "ACE", "RAVEN", "DUKE" },    RT_CIRCUIT, CLASS_STREET, 4, { { 4, 2 }, { 6, 2 }, { 6, 5 }, { 4, 5 } }, 7500, 0.12f, 180, 70, { V_OUTLAW, V_ARASHI, V_KOMET }, 3 },
    { "AVENUE QUARTER", { "BOLT", "TORCH", "HEX" },    RT_DRAG,    CLASS_STREET, 2, { { 3, 6 }, { 3, 0 } }, 1200, 0.02f, 10, 20, { V_TENSHI, V_NORDEN, V_TANUKI }, .cap = TIER_B },
    { "TOP END",        { "VAPOR", "GHOST", "ZERO" },   RT_DRAG,    CLASS_STREET, 2, { { 0, 3 }, { 6, 3 } }, 5000, 0.12f, 130, 50, { V_RIDGEBACK, V_RONIN, V_N60 } },
    { "HARBOUR SLIDE",  { "KIRA", "TAO", "LUX" },      RT_DRIFT,   CLASS_ANY,    8, { { 4, 6 }, { 2, 6 }, { 2, 5 }, { 1, 5 }, { 1, 4 }, { 3, 4 }, { 3, 3 }, { 1, 3 } }, 1800, 0.10f, 15, 25, { 0 }, 0, { 1900, 1200, 600 } },
    { "NEON SLIDE",     { "KIRA", "SAGE", "MIKO" },    RT_DRIFT,   CLASS_ANY,    8, { { 4, 3 }, { 4, 4 }, { 5, 4 }, { 5, 3 }, { 3, 3 }, { 3, 2 }, { 4, 2 }, { 4, 0 } }, 4800, 0.55f, 110, 50, { 0 }, 0, { 1700, 1100, 600 } },
    { "HEAVY HAUL",     { "TANK", "OAK", "BRICK" },    RT_SPRINT,  CLASS_HEAVY,  4, { { 5, 2 }, { 5, 0 }, { 2, 0 }, { 2, 3 } }, 3200, 0.12f, 20, 35, { V_PARCEL, V_TERRANE, V_PARCEL }, .cap = TIER_B },
    { "BIG RIG RING",   { "MASON", "GRIT", "STONE" },   RT_CIRCUIT, CLASS_HEAVY,  4, { { 0, 1 }, { 0, 4 }, { 2, 4 }, { 2, 1 } }, 5500, 0.40f, 90, 50, { V_TERRANE, V_HAULMASTER, V_YAMA }, 2, .cap = TIER_A },
    { "TONNAGE",        { "ANVIL", "DOZER", "TITAN" }, RT_DRAG,    CLASS_HEAVY,  2, { { 6, 3 }, { 0, 3 } }, 2800, 0.08f, 50, 35, { V_TERRANE, V_SIDEWINDER, V_PARCEL }, .cap = TIER_B },
    { "STREET DUEL",    { "RIVAL", "", "" },           RT_DUEL,    CLASS_ANY },
    { "BRISKO COLA CUP",     { "COLT", "IVY", "RUSH" },      RT_CIRCUIT, CLASS_STREET, .prize = 3500,  .level = 0.15f, .need = 30,  .rep = 35,  .veh = { V_TENSHI, V_NORDEN, V_GRILLO },   .laps = 2, .layout = LAYOUT_CLUB,       .bonus = 3000, .cap = TIER_B },
    { "KUROGAI TIRE SLIDE",  { "KIRA", "TAO", "MIKO" },      RT_DRIFT,   CLASS_ANY,    .prize = 4500,  .level = 0.30f, .need = 60,  .rep = 40,  .laps = 1, .target = { 4200, 3000, 1800 }, .layout = LAYOUT_SWITCHBACK, .bonus = 4000 },
    { "OKTANIA TRUCK TROPHY", { "TANK", "GRIT", "TITAN" },   RT_CIRCUIT, CLASS_HEAVY,  .prize = 6000,  .level = 0.25f, .need = 80,  .rep = 45,  .veh = { V_PARCEL, V_TERRANE, V_HAULMASTER }, .laps = 2, .layout = LAYOUT_CLUB_BACK, .bonus = 5000, .cap = TIER_A },
    { "ZENKA AUDIO NIGHT",   { "NOVA", "ECHO", "SABLE" },    RT_CIRCUIT, CLASS_STREET, .prize = 7000,  .level = 0.45f, .need = 110, .rep = 50,  .veh = { V_ESTATE, V_WASP, V_RANCHER },  .laps = 2, .layout = LAYOUT_HILL,       .bonus = 6000, .cap = TIER_B },
    { "GRIPWORKS CHALLENGE", { "JINX", "BLAZE", "PIKE" },    RT_CIRCUIT, CLASS_STREET, .prize = 8500,  .level = 0.65f, .need = 150, .rep = 60,  .veh = { V_GRILLO, V_NORDEN, V_ESTATE },   .laps = 2, .layout = LAYOUT_SWITCHBACK, .bonus = 8000, .cap = TIER_B },
    { "NITRONIX 200",        { "GHOST", "VAPOR", "RAZOR" },  RT_CIRCUIT, CLASS_STREET, .prize = 11000, .level = 0.30f, .need = 200, .rep = 70,  .veh = { V_OUTLAW, V_FRECCIA, V_ARASHI },    .laps = 2, .layout = LAYOUT_HILL_BACK,  .bonus = 10000 },
    { "GALLUCCI TROPHY",     { "ENZA", "MARCO", "LUCA" },    RT_CIRCUIT, CLASS_STREET, .prize = 15000, .level = 0.50f, .need = 260, .rep = 85,  .veh = { V_TEMPESTA, V_N60, V_RONIN },     .laps = 2, .layout = LAYOUT_TOUR,       .bonus = 15000 },
    { "RACEWAY GRAND PRIX",  { "ACE", "ZERO", "DUKE" },      RT_CIRCUIT, CLASS_STREET, .prize = 20000, .level = 0.80f, .need = 320, .rep = 100, .veh = { V_KOMET, V_COMET, V_TEMPESTA },     .laps = 2, .layout = LAYOUT_GRAND_PRIX, .bonus = 25000 },
};
race_t race;
static car_t rival[RACERS - 1];
static carspec_t rival_spec[RACERS - 1];
static float want_v[RACERS][PATH_MAX_];         /* the speed each racer's tyres allow, point by point */

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float wrap(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }

/* ---------------------------------------------------------------- routes */
static void ends(const event_t *e, float *ax, float *az, float *dx, float *dz)
{
    int i = e->at[0][0], j = e->at[0][1], p = e->at[1][0], q = e->at[1][1];
    *dx = (p > i) - (p < i); *dz = (q > j) - (q < j); *ax = streets.xs[i] + *dx * 24; *az = streets.zs[j] + *dz * 24;
}

#define LINE_AT 28.0f           /* the start line, this far into the route: the grid lines up behind it */
void race_start_spot(int event, float *x, float *z, float *h)
{
    if (EVENTS[event].layout) { float s = LAYOUTS[EVENTS[event].layout].part[0] < 0 ? -1 : 1; *x = TRACK_LINE_X - s * 8; *z = TRACK_LINE_Z; *h = s * PI / 2; return; }
    float ax, az, dx, dz; ends(&EVENTS[event], &ax, &az, &dx, &dz);
    *x = ax + dx * (LINE_AT - 8); *z = az + dz * (LINE_AT - 8); *h = atan2f(dx, dz);
}

static bool open_road(float x, float z)
{
    float nx, nz, d; return city_ground(x, z) == 0 && !city_collide(x, z, 2.3f, &nx, &nz, &d);
}

static void add(float x, float z) { if (race.n < PATH_MAX_) { race.x[race.n] = x; race.z[race.n++] = z; } }

static float left;              /* metres to the next point, carried from one piece of the route to the next */
static void straight(float x0, float z0, float x1, float z1)
{
    float dx = x1 - x0, dz = z1 - z0, len = sqrtf(dx * dx + dz * dz) + 1e-4f, t = left;
    for (; t < len; t += PATH_STEP) add(x0 + dx * t / len, z0 + dz * t / len);
    left = t - len;
}

/* The line a driver takes: in from the outside of the road, clip the inside corner, out to the outside.
   For half widths a and b, 3 m from the kerb and 2.6 m from the corner, one circle does all three. */
static void gates(const event_t *e);
static void build(const event_t *e)
{
    /* a circuit is driven as one long route: its corners once a lap, then on past the line */
    signed char seq[40][2]; int count = 0;
    for (int lap = 0; lap < (e->type == RT_CIRCUIT ? e->laps : 1); lap++) for (int k = 0; k < e->n; k++, count++) { seq[count][0] = e->at[k][0]; seq[count][1] = e->at[k][1]; }
    if (e->type == RT_CIRCUIT) for (int k = 0; k < 2; k++, count++) { seq[count][0] = e->at[k][0]; seq[count][1] = e->at[k][1]; }
    race.n = race.nturn = 0; left = 0;
    float x, z, dx, dz; ends(e, &x, &z, &dx, &dz);
    for (int k = 1; k < count; k++) {
        int i = seq[k][0], j = seq[k][1]; float jx = streets.xs[i], jz = streets.zs[j];
        if (k == count - 1) { straight(x, z, jx - dx * 24, jz - dz * 24); break; }
        int p = seq[k + 1][0] - i, q = seq[k + 1][1] - j; float ox = (p > 0) - (p < 0), oz = (q > 0) - (q < 0);
        float a = dx ? city_half_z(j) : city_half_x(i), b = dx ? city_half_x(i) : city_half_z(j), oa = a - 3.4f, ob = b - 3.4f, r;
        if (city_corner(i, j)) { oa = ob = 5; r = (1.41421f * (CITY_R + oa) - (CITY_R - 11) - 3.5f) / 0.41421f; }
        else {
            float m = oa + a, n = ob + b, s = m + n - 2.6f; r = s + sqrtf(s * s - (m * m + n * n - 2.6f * 2.6f));
            race.turn[race.nturn].x = jx; race.turn[race.nturn].z = jz; race.turn[race.nturn].in = atan2f(dx, dz); race.turn[race.nturn].out = atan2f(ox, oz); race.turn[race.nturn].half = b;
        }
        float cx = jx + ox * (r - oa) + dx * (ob - r), cz = jz + oz * (r - oa) + dz * (ob - r), t;
        straight(x, z, cx - ox * r, cz - oz * r);
        for (t = left; t < r * PI / 2; t += PATH_STEP) { float s = sinf(t / r) * r, c = cosf(t / r) * r; add(cx - ox * c + dx * s, cz - oz * c + dz * s); }
        left = t - r * PI / 2; x = cx + dx * r; z = cz + dz * r; dx = ox; dz = oz;
        if (r < 60) race.turn[race.nturn++].at = (race.n - r * 0.8f / PATH_STEP) * PATH_STEP;
    }
    for (int pass = 0; pass < 6; pass++) for (int k = 1; k < race.n - 1; k++) {
        race.x[k] = 0.5f * race.x[k] + 0.25f * (race.x[k - 1] + race.x[k + 1]); race.z[k] = 0.5f * race.z[k] + 0.25f * (race.z[k - 1] + race.z[k + 1]);
    }
    for (int k = 0; k < race.n; k++) { int a = k > 0 ? k - 1 : 0, b = k < race.n - 1 ? k + 1 : k; race.h[k] = atan2f(race.x[b] - race.x[a], race.z[b] - race.z[a]); }
    race.line = LINE_AT; race.end = (race.n - 1) * PATH_STEP - 46;
    race.lap_len = race.end - race.line;
    if (e->type == RT_DRAG) race.end = race.line + 402;                 /* a quarter mile; the rest is for stopping */
    if (e->type == RT_CIRCUIT) {        /* the end is where the last lap comes past the line again */
        int line = race.line / PATH_STEP, best = race.n - 1; float bd = 1e9f;
        for (int k = race.n - 80; k < race.n; k++) { float qx = race.x[k] - race.x[line], qz = race.z[k] - race.z[line], d = qx * qx + qz * qz; if (d < bd) { bd = d; best = k; } }
        race.end = best * PATH_STEP; race.lap_len = (race.end - race.line) / e->laps;
    }
    gates(e);
}

/* the raceway: its sections one after another, once a lap, and then the shortest way through them that stays on the road */
static void build_track(const event_t *e)
{
    static float mx[PATH_MAX_], mz[PATH_MAX_]; const signed char *part = LAYOUTS[e->layout].part; const int laps = e->laps ? e->laps : 1;
    race.n = race.nturn = race.nfence = 0; left = 0;
    float px = 0, pz = 0, skip = 0, lap = 0, last = 0, from = 0; bool first = true;
    for (int l = 0; l <= laps; l++) for (int s = 0; s < 14 && part[s]; s++) {
        int id = (part[s] < 0 ? -part[s] : part[s]) - 1, n = track_points(id);
        if (l == laps && s) break;                          /* and on past the line */
        for (int k = 0; k < n; k++) {
            float x, z; track_point(id, part[s] < 0 ? n - 1 - k : k, &x, &z);
            if (first) { px = x; pz = z; first = false; from = x; skip = fabsf(TRACK_LINE_X - x) - LINE_AT; continue; }
            float d = sqrtf((x - px) * (x - px) + (z - pz) * (z - pz)); if (l == 0) lap += d;
            if (skip > 0) { if (d < skip) { skip -= d; px = x; pz = z; continue; } px += (x - px) * skip / d; pz += (z - pz) * skip / d; skip = 0; }
            if (l == laps) { last += d; if (last > fabsf(TRACK_LINE_X - from) + 130) break; }
            straight(px, pz, x, z); px = x; pz = z;
        }
    }
    /* from the last section back to the first there is no gap, but its length counts */
    memcpy(mx, race.x, sizeof mx); memcpy(mz, race.z, sizeof mz);
    for (int pass = 0; pass < 36; pass++) {
        int w = pass < 12 ? 6 : pass < 24 ? 3 : 1;
        for (int k = w; k < race.n - w; k++) {
            float x = .4f * race.x[k] + .3f * (race.x[k - w] + race.x[k + w]) - mx[k], z = .4f * race.z[k] + .3f * (race.z[k - w] + race.z[k + w]) - mz[k], d = x * x + z * z;
            if (d > 4.3f * 4.3f) { d = 4.3f / sqrtf(d); x *= d; z *= d; }
            race.x[k] = mx[k] + x; race.z[k] = mz[k] + z;
        }
    }
    for (int k = 0; k < race.n; k++) { int a = k > 0 ? k - 1 : 0, b = k < race.n - 1 ? k + 1 : k; race.h[k] = atan2f(race.x[b] - race.x[a], race.z[b] - race.z[a]); }
    race.line = LINE_AT; race.lap_len = lap; race.end = LINE_AT + laps * lap; if (race.end > (race.n - 12) * PATH_STEP) race.end = (race.n - 12) * PATH_STEP;
    /* corners worth an arrow: where the road turns by more than about 50 degrees */
    for (int k = 3; k < race.n - 6; k++) {
        #define BEND(q) wrap(race.h[(q) + 2] - race.h[(q) - 2])
        if (fabsf(BEND(k)) < .22f) continue;
        int a = k; float sum = 0, way = BEND(k); while (k < race.n - 6 && BEND(k) * way > 0 && fabsf(BEND(k)) > .15f) { sum += BEND(k) / 4; k++; }
        if (fabsf(sum) < .85f || race.nturn >= 48) continue;
        int m = (a + k) / 2; race.turn[race.nturn].x = mx[m]; race.turn[race.nturn].z = mz[m]; race.turn[race.nturn].in = race.h[a] + sum * .25f; race.turn[race.nturn].out = race.h[k]; race.turn[race.nturn].half = 7; race.turn[race.nturn++].at = k * PATH_STEP;
    }
    /* closed sections: a fence at each end, as soon as it is clear of the road in use */
    for (int s = 0; s < track_sections(); s++) if (!track_uses(e->layout, s)) for (int end = 0; end < 2; end++) {
        int n = track_points(s);
        for (int k = 1; k < n / 2 + 1; k++) {
            float x, z, x2, z2, near = 1e9f; track_point(s, end ? n - 1 - k : k, &x, &z); track_point(s, end ? n - k : k - 1, &x2, &z2);
            for (int q = 0; q < race.n && q < lap / PATH_STEP + 8; q++) { float dx = mx[q] - x, dz = mz[q] - z; near = fminf(near, dx * dx + dz * dz); }
            if (near < 14.5f * 14.5f) continue;
            if (race.nfence < 12) race.fence[race.nfence++] = (gate_t){ 0, x, z, atan2f(x - x2, z - z2), 8 };
            break;
        }
    }
    gates(e);
}

static void gates(const event_t *e)
{
    static const int EACH[NUM_RACE_TYPES] = { 5, 4, 1, 4, 4 }; int want = EACH[e->type] * (e->type == RT_CIRCUIT ? e->laps : 1); if (want > CHECKS) want = CHECKS;
    race.ncheck = 0;            /* some on the way, moved on to where the road is straight, and the finish */
    for (int c = 1; c <= want; c++) {
        int k = (race.line + (race.end - race.line) * c / want) / PATH_STEP;
        while (c < want && k < race.n - 20 && (e->layout ? fabsf(wrap(race.h[k + 4] - race.h[k - 2])) > 0.16f : fabsf(sinf(2 * race.h[k])) > 0.12f || fabsf(sinf(2 * race.h[k + 4])) > 0.12f)) k++;
        gate_t *g = &race.check[race.ncheck++]; float qx = cosf(race.h[k]), qz = -sinf(race.h[k]), a = 0, b = 0; const float most = e->layout ? 9 : 13;
        while (a < most && city_ground(race.x[k] + qx * a, race.z[k] + qz * a) == 0) a += 0.5f;
        while (b < most && city_ground(race.x[k] - qx * b, race.z[k] - qz * b) == 0) b += 0.5f;
        *g = (gate_t){ k * PATH_STEP, race.x[k] + qx * (a - b) / 2, race.z[k] + qz * (a - b) / 2, race.h[k], (a + b) / 2 };
    }
}

static bool drag(void) { return EVENTS[race.event].type == RT_DRAG; }

/* the grip a car takes through a corner, with its suspension set up */
static float hold(const carspec_t *s) { return s->mu * (1 + .035f * s->camber) * (1 + .020f * s->low + .012f * s->firm); }

/* corner speeds from the route's bends, then backwards so there is room to brake */
static void speeds(int who)
{
    const carspec_t *s = race.r[who].spec; float *v = want_v[who];
    for (int k = 0; k < race.n; k++) {
        int a = k > 2 ? k - 2 : 0, b = k + 2 < race.n ? k + 2 : race.n - 1;
        float bend = fabsf(wrap(race.h[b] - race.h[a])) / ((b - a) * PATH_STEP);
        v[k] = fminf(90, sqrtf((who ? 0.70f + 0.23f * EVENTS[race.event].level : 0.88f) * hold(s) * G / fmaxf(bend, 1e-4f)));
    }
    v[race.n - 1] = v[race.n - 2] = 0;
    int stop = drag() ? race.end / PATH_STEP + 1 : 0;       /* nobody brakes before the line of a drag race */
    for (int k = race.n - 2; k >= stop; k--) v[k] = fminf(v[k], sqrtf(v[k + 1] * v[k + 1] + 2 * 0.68f * s->brake * G * PATH_STEP));
}

void race_point(float at, float *x, float *z, float *h)
{
    float f = clampf(at / PATH_STEP, 0, race.n - 1.001f); int k = f; f -= k;
    *x = race.x[k] + (race.x[k + 1] - race.x[k]) * f; *z = race.z[k] + (race.z[k + 1] - race.z[k]) * f; *h = race.h[k] + wrap(race.h[k + 1] - race.h[k]) * f;
}

/* follows a racer along the route; it cannot be skipped, because only the stretch near the last position is searched */
static void locate(racer_t *r)
{
    int at = r->at / PATH_STEP, lo = at - 6 < 0 ? 0 : at - 6, hi = at + 14 > race.n - 2 ? race.n - 2 : at + 14, best = lo; float bd = 1e9f;
    for (int k = lo; k <= hi; k++) { float dx = r->c->x - race.x[k], dz = r->c->z - race.z[k], d = dx * dx + dz * dz; if (d < bd) { bd = d; best = k; } }
    if (bd > 34 * 34) return;
    float s = sinf(race.h[best]), c = cosf(race.h[best]), dx = r->c->x - race.x[best], dz = r->c->z - race.z[best];
    r->at = best * PATH_STEP + clampf(dx * s + dz * c, -PATH_STEP, PATH_STEP); r->off = dx * c - dz * s;
}

/* ---------------------------------------------------------------- driving */
static void drive(int who, float dt, const float (*ob)[2], int nob)
{
    racer_t *r = &race.r[who]; car_t *c = r->c; carinput_t *in = &r->in; *in = (carinput_t){ 0 };
    if (race.state == RACE_GRID) { in->throttle = race.clock > -0.9f ? 0.4f : 0; in->handbrake = true; return; }
    if (r->parked) { in->handbrake = true; return; }
    int k = clampf(r->at / PATH_STEP, 0, race.n - 1); float fast = want_v[who][k], sh = sinf(c->h), ch = cosf(c->h);

    /* something in the way? go round it on the emptier side */
    float side = 0, slow = 99;
    for (int o = 0; o < nob + race.nr; o++) {
        float ox, oz, ov = 0;
        if (o < nob) { ox = ob[o][0]; oz = ob[o][1]; } else { if (o - nob == who || !race.r[o - nob].c) continue; const car_t *t = race.r[o - nob].c; ox = t->x; oz = t->z; ov = t->vx * sh + t->vz * ch; }
        float dx = ox - c->x, dz = oz - c->z, f = dx * sh + dz * ch, l = dx * ch - dz * sh, see = 10 + c->speed * 0.9f;
        if (f < 1.5f || f > see || fabsf(l) > 2.7f) continue;
        if (o >= nob && ov > c->speed - 0.5f) continue;
        side += (l > 0 ? -1 : 1) * (1.2f - f / see) * 4.2f;
        if (fabsf(l) < 2.0f) slow = fminf(slow, fmaxf(4, ov + (f - 5.5f) * (o < nob ? 1.6f : 1.3f)));
    }
    if (want_v[who][k] < 28 * sqrtf(hold(r->spec) * .86f)) side *= 0.3f;                 /* no room to pass in a corner */
    r->dodge += (clampf(side, -4.5f, 4.5f) - r->dodge) * fminf(1, 5 * dt);

    /* aim at a point ahead on the route; its own lane on the straights, the racing line in the bends */
    float tx, tz, th; race_point(r->at + 5.5f + c->speed * 0.42f, &tx, &tz, &th);
    float lane = r->lane * (drag() ? 1 : clampf((want_v[who][(int)clampf(r->at / PATH_STEP + 6, 0, race.n - 1)] / sqrtf(hold(r->spec) * .86f) - 19) * 0.05f, 0, 1)) + r->dodge;
    float lx = cosf(th), lz = -sinf(th);
    if (!open_road(tx + lx * lane, tz + lz * lane)) lane *= open_road(tx + lx * lane * 0.4f, tz + lz * lane * 0.4f) ? 0.4f : 0;
    tx += lx * lane; tz += lz * lane;
    /* over the line: roll to a place of its own before the route runs out, and stay there */
    float room = r->finish ? (race.n - 1) * PATH_STEP - 10 - 9 * (r->place - 1) - r->at : 0;
    if (r->finish && room < 14) { tx = c->x + sinf(th) * 12 - lx * (r->off - lane) * .5f; tz = c->z + cosf(th) * 12 - lz * (r->off - lane) * .5f; }
    float err = wrap(atan2f(tx - c->x, tz - c->z) - (c->speed > 5 ? c->h + c->beta * 0.6f : c->h));
    in->steer = clampf(err * 3.4f, -1, 1);

    /* a little faster when behind the player, a little slower in front, so it stays a race */
    float ease = who ? clampf((race.r[0].at - r->at) * 0.0012f, -0.10f, 0.05f) : 0;
    fast = fminf(fast * (1 + ease), slow);
    if (ease < 0 && fast > 30) fast = fminf(fast, 90 * (1 + 3.2f * ease));
    if (drag()) fast = r->at < race.end ? 99 : fast;
    if (r->finish) { fast = fminf(fast, sqrtf(2 * 5 * fmaxf(room, 0))); if (c->speed < 1.5f && room < 6) { r->parked = true; *in = (carinput_t){ .handbrake = true }; return; } }
    float over = c->speed - fast;
    in->throttle = over < -0.5f ? (fabsf(c->beta) > 0.35f ? 0.4f : 1) : over < 0.6f ? 0.45f : 0; in->brake = over > 1.4f ? clampf(over * 0.35f, 0, 1) : 0;
    in->nitro = who && EVENTS[race.event].level > 0 && fast > c->speed + 14 && c->speed > 14 && fabsf(err) < 0.06f && c->nitro > 0.25f && ease > -0.03f;

    /* wedged against something: back off, then try again */
    if (r->back > 0) { r->back -= dt; *in = (carinput_t){ .brake = 1, .steer = -in->steer }; if (r->back <= 0) r->stuck = 0; }
    else { r->stuck = c->speed < 1.8f && fast > 4 ? r->stuck + dt : fmaxf(0, r->stuck - dt); if (r->stuck > 1.1f) r->back = 1.1f; }
    in->manual = !who && drag(); in->up = c->rpm > r->spec->redline * 0.92f && c->shift <= 0;
}

void race_autopilot(carinput_t *in) { if (race.state != RACE_OFF) { drive(0, 1 / 30.0f, NULL, 0); *in = race.r[0].in; } }

/* ---------------------------------------------------------------- the race */
static float rnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (*s >> 8) * (1.0f / 16777216.0f); }

void race_duel(const car_t *c, int cls, float level, unsigned seed)
{
    static const char *const NAME[] = { "JINX", "RAZOR", "ECHO", "FANG", "COBALT", "MARLOW", "SPARK", "DUSK" };
    /* by tier, C first */
    static const uint8_t DRIVES[2][4][5] = { { { V_TENSHI, V_NORDEN, V_GRILLO, V_TANUKI, V_WASP }, { V_OUTLAW, V_ARASHI, V_N60, V_RIDGEBACK, V_FRECCIA }, { V_RONIN, V_VIGILANTE, V_KOMET, V_COPPERHEAD, V_TEMPESTA }, { V_RAIJIN, V_SANDSTORM, V_IMPERATORE, V_RAIJIN, V_IMPERATORE } },
        { { V_PARCEL, V_TERRANE, V_PARCEL, V_TERRANE, V_PARCEL }, { V_HAULMASTER, V_YAMA, V_SIDEWINDER, V_YAMA, V_HAULMASTER }, { V_KURIER, V_GIPFEL, V_KURIER, V_GIPFEL, V_KURIER }, { V_IRONSIDE, V_MASTINO, V_IRONSIDE, V_MASTINO, V_IRONSIDE } } };
    event_t *e = &EVENTS[DUEL]; int i = 0, j = 0, di = 0, dj = 0; float s = sinf(c->h), k = cosf(c->h), best = 1e9f;
    /* the street the car is on, and the junction behind it */
    for (int a = 0; a < streets.nx; a++) { float d = fabsf(streets.xs[a] - c->x) + (fabsf(s) > fabsf(k) ? 40 : 0); if (d < best) { best = d; i = a; di = 0; dj = k > 0 ? 1 : -1; } }
    for (int a = 0; a < streets.nz; a++) { float d = fabsf(streets.zs[a] - c->z) + (fabsf(k) > fabsf(s) ? 40 : 0); if (d < best) { best = d; j = a; dj = 0; di = s > 0 ? 1 : -1; } }
    if (dj) { j = 0; for (int a = 1; a < streets.nz; a++) if ((streets.zs[a] - c->z) * dj <= 0 && (dj > 0 || (streets.zs[j] - c->z) * dj > 0)) j = a; }
    else { i = 0; for (int a = 1; a < streets.nx; a++) if ((streets.xs[a] - c->x) * di <= 0 && (di > 0 || (streets.xs[i] - c->x) * di > 0)) i = a; }
    /* no road that way: set off in the other direction */
    #define IN(a, b) ((a) >= 0 && (b) >= 0 && (a) < streets.nx && (b) < streets.nz)
    if (!IN(i + di, j + dj)) { di = -di; dj = -dj; }
    e->n = 0; e->at[e->n][0] = i; e->at[e->n++][1] = j;
    for (int leg = 0; leg < 4; leg++) {
        int far = rnd(&seed) < .55f ? 2 : 1; if (!IN(i + di * far, j + dj * far)) far = 1;
        i += di * far; j += dj * far; e->at[e->n][0] = i; e->at[e->n++][1] = j;
        int t = di, flip = rnd(&seed) < .5f ? 1 : -1; di = -dj * flip; dj = t * flip;
        if (!IN(i + di, j + dj)) { di = -di; dj = -dj; }
    }
    #undef IN
    float v = rnd(&seed); int tier = level < .25f ? 0 : level < .6f ? v * 1.6f : 1 + v * 2.2f;
    e->rival[0] = NAME[(int)(rnd(&seed) * 8)]; e->veh[0] = DRIVES[cls == CLASS_HEAVY][tier][(int)(rnd(&seed) * 5)]; e->cls = cls; e->level = level * (tier > 1 ? .4f : tier ? .6f : 1);
    e->prize = 500 + 200 * (int)(level * 9 + tier); e->rep = 8 + level * 16;
}

void race_begin(int event, car_t *player, const carspec_t *spec)
{
    const event_t *e = &EVENTS[event]; race.event = event; race.nfence = 0; if (e->layout) build_track(e); else build(e);
    race.nr = e->type == RT_DRIFT ? 1 : e->type == RT_DUEL ? 2 : RACERS;
    race.lap = 1; race.score = race.banked = race.chain = 0; race.lost = false;
    static const float LANE[RACERS] = { -2.6f, 2.4f, -2.2f, 2.8f }, STRIP[RACERS] = { -2.7f, 2.7f, -7.6f, 7.6f };
    for (int k = 0; k < race.nr; k++) {
        racer_t *r = &race.r[k]; *r = (racer_t){ .lane = e->type == RT_DRAG ? STRIP[k] : k ? LANE[k] : 0, .place = k ? k : race.nr };
        if (k) {        /* each rival is good at something */
            rival_spec[k - 1] = level_spec(r->veh = e->veh[k - 1], e->level, 0.05f * (k - 2)); r->c = &rival[k - 1]; r->spec = &rival_spec[k - 1];
        } else { r->c = player; r->spec = spec; }
        int slot = k ? k - 1 : race.nr - 1; float x, z, h;      /* the player starts at the back */
        r->at = race.line - 5 - (race.nr > 2 ? 6.5f * (slot >> 1) + 1.5f * (slot & 1) : 0); float side = slot & 1 ? -2.4f : 2.4f;
        if (e->type == RT_DRAG) { r->at = race.line - 4; side = STRIP[k]; }
        if (race.nr == 1) side = 0;
        race_point(r->at, &x, &z, &h);
        place_car(r->c, x + cosf(h) * side, z - sinf(h) * side, h);
        speeds(k);
    }
    race.state = RACE_GRID; race.clock = -4.2f; race.wrong_way = false; race.passed = 0;
}

void race_skip(float by)
{
    for (int k = 0; k < race.nr; k++) {
        racer_t *r = &race.r[k]; float x, z, h; r->at += by; race_point(r->at, &x, &z, &h); place_car(r->c, x, z, h);
        r->c->speed = 18; r->c->vx = sinf(h) * 18; r->c->vz = cosf(h) * 18; r->c->gear = 2;
    }
    while (race.passed < race.ncheck && race.r[0].at >= race.check[race.passed].at) race.passed++;
    race.clock = -0.05f;
}

void race_quit(void) { race.state = RACE_OFF; }

void race_step(float dt, const float (*ob)[2], int nob)
{
    if (race.state == RACE_OFF) return;
    race.clock += dt;
    if (race.state == RACE_GRID && race.clock >= 0) race.state = RACE_ON;
    const event_t *e = &EVENTS[race.event];
    for (int k = 0; k < race.nr; k++) {
        racer_t *r = &race.r[k]; locate(r);
        if (!r->finish && race.state != RACE_GRID && r->at >= race.end) r->finish = race.clock;
    }
    for (int k = 0; k < race.nr; k++) {
        racer_t *a = &race.r[k]; a->place = 1;
        for (int o = 0; o < race.nr; o++) {
            const racer_t *b = &race.r[o]; if (o == k) continue;
            bool ahead = b->finish && a->finish ? b->finish < a->finish || (b->finish == a->finish && o < k) : b->finish || a->finish ? b->finish > 0 : b->at > a->at || (b->at == a->at && o < k);
            a->place += ahead;
        }
    }
    racer_t *p = &race.r[0];
    race.lap = e->type == RT_CIRCUIT && race.lap_len > 0 ? clampf(1 + (p->at - race.line) / race.lap_len, 1, e->laps) : 1;
    if (e->type == RT_DRIFT && race.state == RACE_ON) {
        /* a slide counts once it has ended well; a wall takes it away */
        float now = p->c->drift_score; race.lost = p->c->lost; p->c->lost = false; if (race.lost) race.chain = 0;
        if (now > 0 && p->c->drift_end > 1.4f) { race.banked += now; p->c->drift_score = p->c->drift_time = now = race.chain = 0; }
        if (now < race.chain) { race.banked += race.chain; race.chain = 0; }
        race.chain = now; race.score = race.banked + now;
        if (race.clock >= (e->layout ? DRIFT_TIME_TRACK : DRIFT_TIME) && !p->finish) p->finish = race.clock;
        p->place = 1; for (int k = 0; k < RACERS - 1; k++) p->place += race.score < e->target[k];
    }
    if (p->finish && race.state == RACE_ON) race.state = RACE_DONE;
    while (race.passed < race.ncheck && p->at >= race.check[race.passed].at) race.passed++;
    int k = clampf(p->at / PATH_STEP, 0, race.n - 1);
    race.wrong_way = race.state == RACE_ON && p->c->speed > 6 && cosf(p->c->h - race.h[k]) < -0.3f && fabsf(p->c->beta) < 1;
    for (int k = 1; k < race.nr; k++) {
        racer_t *r = &race.r[k]; drive(k, dt, ob, nob);
        if (race.state == RACE_GRID) continue;
        int n = dt * 60 + 0.5f;        /* half as often as the player's car: nobody can tell */ if (n < 1) n = 1;
        for (int s = 0; s < n; s++) { ground_t g = city_surface(r->c->x, r->c->z); car_step(r->c, r->spec, &r->in, city_ground(r->c->x, r->c->z) == 2 ? .74f : 1, &g, city_collide, dt / n); }
        /* badly lost, and out of the player's sight: put it back on the route */
        if (r->stuck > 0 || fabsf(r->off) > 16) {
            float dx = r->c->x - p->c->x, dz = r->c->z - p->c->z;
            static float lost[RACERS]; lost[k] += dt;
            if (lost[k] > 6 && dx * dx + dz * dz > 90 * 90) { float x, z, h, n = r->c->nitro; race_point(r->at, &x, &z, &h); place_car(r->c, x, z, h); r->c->nitro = n; r->stuck = r->back = lost[k] = 0; }
        }
    }
    if (race.state != RACE_GRID) for (int a = 0; a < race.nr; a++) for (int b = a + 1; b < race.nr; b++) car_bump(race.r[a].c, race.r[a].spec, race.r[b].c, race.r[b].spec);
}
