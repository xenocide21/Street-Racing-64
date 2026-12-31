#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "roads.h"
#include "race.h"
#include "contest.h"
#include "derby.h"
#include "pits.h"
#include "streets.h"
#include "track.h"

#define G 9.81f
#define PI 3.14159265f

#include "race_table.h"

venue_t race_venue(int e) { const int l = EVENTS[e].layout; if (EVENTS[e].type == RT_DERBY) return AT_DERBY; return !l ? IN_CITY : LAYOUTS[l].hills ? ON_HILLS : LAYOUTS[l].highway ? ON_HIGHWAY : LAYOUTS[l].airport ? AT_AIRPORT : LAYOUTS[l].drift ? AT_DRIFT : LAYOUTS[l].rally ? AT_RALLY : AT_RACEWAY; }
float race_time(const event_t *e) { return !e->layout ? 80 : LAYOUTS[e->layout].drift ? 120 : 150; }
bool race_scored(const event_t *e) { return e->type == RT_DRIFT || e->type == RT_SPEED || race_timed(e); }
bool race_timed(const event_t *e) { return e->type == RT_TEST || e->type == RT_CONES; }
bool race_drag(const event_t *e) { return e->type == RT_DRAG || e->type == RT_TEST; }
int race_set(int cls, int tier) { return (cls == CLASS_HEAVY ? 4 : 0) + tier - TIER_C; }

#include "medal_table.h"
const char *const MEDAL_NAME[NUM_MEDALS] = { "NO MEDAL", "BRONZE", "SILVER", "GOLD" };
bool race_trial(int e) { return e >= 0 && e < NUM_EVENTS && e != DUEL && e != BOSS && !race_scored(&EVENTS[e]) && MEDALS[e][0]; }
float race_medal_time(int e, medal_t m) { return MEDALS[e][m - 1] * .1f; }
medal_t race_medal(int e, float t)
{
    int m = MEDAL_NONE; if (t > 0 && race_trial(e)) while (m < MEDAL_GOLD && t < race_medal_time(e, m + 1) + .005f) m++;          /* as it reads on the screen */
    return m;
}
race_t race; bool race_alone; race_field_t race_field; void (*race_remote)(int k, float dt);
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
/* the races on the drift grounds begin somewhere in the city, too: those who come there are taken to them */
void race_start_spot(int event, float *x, float *z, float *h)
{
    const int net = race_venue(event) == AT_DRIFT ? -1 : layout_net(EVENTS[event].layout);
    if (net >= 0) {
        const layout_t *l = &LAYOUTS[EVENTS[event].layout]; const int s = abs(l->part[0]) - 1; const bool back = l->part[0] < 0; const int was = road_net(net);
        road_at(s, back ? road_length(s) - l->line + 8 : l->line - 8, 0, x, z, h); if (back) *h = wrap(*h + PI);
        road_net(was); return;
    }
    if (EVENTS[event].layout && !LAYOUTS[EVENTS[event].layout].drift) { const float s = LAYOUTS[EVENTS[event].layout].part[0] < 0 ? -1 : 1; layout_line(EVENTS[event].layout, x, z); *x -= s * 8; *h = s * PI / 2; return; }
    float ax, az, dx, dz; ends(&EVENTS[event], &ax, &az, &dx, &dz);
    *x = ax + dx * (LINE_AT - 8); *z = az + dz * (LINE_AT - 8); *h = atan2f(dx, dz);
}

static bool open_road(float x, float y, float z)
{
    float nx, nz, d; return on_road(city_ground(x, z)) && !city_collide(x, y, z, 2.3f, &nx, &nz, &d);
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
    if (race_drag(e)) race.end = race.line + (e->dist ? e->dist : 402);       /* a quarter mile; the rest is for stopping */
    if (e->type == RT_CIRCUIT) {        /* the end is where the last lap comes past the line again */
        int line = race.line / PATH_STEP, best = race.n - 1; float bd = 1e9f;
        for (int k = race.n - 80; k < race.n; k++) { float qx = race.x[k] - race.x[line], qz = race.z[k] - race.z[line], d = qx * qx + qz * qz; if (d < bd) { bd = d; best = k; } }
        race.end = best * PATH_STEP; race.lap_len = (race.end - race.line) / e->laps;
    }
    gates(e);
}

/* the raceway, the hillside and the highway: sections one after another, once a lap, and then the shortest way through them that stays on the road */
/* An endurance race is far longer than a route can be. Two laps are laid, and everybody goes round the first until the last two, see rounds() */
static int lay_laps(const event_t *e) { return e->pits ? 2 : e->laps ? e->laps : 1; }
static int smooth = 36;        /* how often the line is pulled straight */
static void lay_track(const event_t *e)
{
    static float mx[PATH_MAX_], mz[PATH_MAX_]; static uint8_t slack[PATH_MAX_];          /* the middle of the road, and how far from it the way may be, in 1/16 m */
    const layout_t *way = &LAYOUTS[e->layout]; const signed char *part = way->part; const bool net = layout_net(e->layout) >= 0, fast = way->highway || way->airport; const int laps = lay_laps(e);
    race.n = race.nturn = race.nfence = 0; left = 0;
    float px = 0, pz = 0, skip = 0, lap = 0, last = 0, line = way->line; bool first = true;
    for (int l = 0; l <= laps; l++) for (int s = 0; s < 14 && part[s]; s++) {
        int id = (part[s] < 0 ? -part[s] : part[s]) - 1, n = layout_points(e->layout, id);
        if (l == laps && (s || way->open)) break;           /* and on past the line */
        for (int k = 0; k < n; k++) {
            float x, z; layout_point(e->layout, id, part[s] < 0 ? n - 1 - k : k, &x, &z);
            if (first) { px = x; pz = z; first = false; if (!net && !way->drift) { float lx, lz; layout_line(e->layout, &lx, &lz); line = fabsf(lx - x); } skip = line - LINE_AT; continue; }
            float d = sqrtf((x - px) * (x - px) + (z - pz) * (z - pz)); if (l == 0) lap += d;
            if (skip > 0) { if (d < skip) { skip -= d; px = x; pz = z; continue; } px += (x - px) * skip / d; pz += (z - pz) * skip / d; skip = 0; }
            if (l == laps) { last += d; if (last > line + (fast ? 380 : 130)) break; }
            const int was = race.n; straight(px, pz, x, z); px = x; pz = z; memset(slack + was, fminf(255, 16 * (layout_half(e->layout, id) - 2.7f)), race.n - was);
        }
    }
    /* from the last section back to the first there is no gap, but its length counts */
    memcpy(mx, race.x, sizeof mx); memcpy(mz, race.z, sizeof mz);
    for (int pass = 0; pass < smooth; pass++) {
        int w = pass < smooth / 3 ? 6 : pass < smooth * 2 / 3 ? 3 : 1;
        for (int k = w; k < race.n - w; k++) {
            float x = .4f * race.x[k] + .3f * (race.x[k - w] + race.x[k + w]) - mx[k], z = .4f * race.z[k] + .3f * (race.z[k - w] + race.z[k + w]) - mz[k], d = x * x + z * z, most = slack[k] * .0625f;
            if (d > most * most) { d = most / sqrtf(d); x *= d; z *= d; }
            race.x[k] = mx[k] + x; race.z[k] = mz[k] + z;
        }
    }
    for (int k = 0; k < race.n; k++) { int a = k > 0 ? k - 1 : 0, b = k < race.n - 1 ? k + 1 : k; race.h[k] = atan2f(race.x[b] - race.x[a], race.z[b] - race.z[a]); }
    if (way->drift) for (int k = 0; k < race.n; k++) race.y[k] = drift_surface(race.x[k], k ? race.y[k - 1] : layout_begins(e->layout), race.z[k]).y;
    race.line = LINE_AT; race.lap_len = lap; race.end = LINE_AT + laps * lap; if (race.end > (race.n - 12) * PATH_STEP) race.end = (race.n - 12) * PATH_STEP;
    if (way->open) { race.end = (race.n - 1) * PATH_STEP - (fast ? 300 : way->drift ? 14 : 50);       /* it takes a while to stop there */ race.lap_len = race.end - race.line; }
    if (race_drag(e)) race.end = race.line + (e->dist ? e->dist : 402);
    /* corners worth an arrow: where the road turns by more than about 50 degrees */
    for (int k = 3; k < race.n - 6; k++) {
        #define BEND(q) wrap(race.h[(q) + 2] - race.h[(q) - 2])
        if (fabsf(BEND(k)) < .22f) continue;
        int a = k; float sum = 0, way = BEND(k); while (k < race.n - 6 && BEND(k) * way > 0 && fabsf(BEND(k)) > .15f) { sum += BEND(k) / 4; k++; }
        if (fabsf(sum) < .85f || race.nturn >= 48) continue;
        int m = (a + k) / 2; race.turn[race.nturn].x = mx[m]; race.turn[race.nturn].z = mz[m]; race.turn[race.nturn].in = race.h[a] + sum * .25f; race.turn[race.nturn].out = race.h[k]; race.turn[race.nturn].half = slack[m] * .0625f + 2.7f; race.turn[race.nturn].y = race.y[m]; race.turn[race.nturn++].at = k * PATH_STEP;
    }
    /* closed sections: a fence at each end, as soon as it is clear of the road in use. On the hillside most roads never come near */
    if (!way->drift && e->type != RT_OUTRUN) {
    const int cap = sizeof race.fence / sizeof *race.fence;
    for (int s = 0; s < layout_sections(e->layout); s++) if (!track_uses(e->layout, s)) for (int end = 0; end < 2; end++) {
        const int n = layout_points(e->layout, s); const float half = layout_half(e->layout, s), clear = net ? half + 9 : 14.5f; bool met = !net;
        for (int k = 1; k < n / 2 + 1; k++) {
            float x, z, x2, z2, near = 1e9f; layout_point(e->layout, s, end ? n - 1 - k : k, &x, &z); layout_point(e->layout, s, end ? n - k : k - 1, &x2, &z2);
            for (int q = 0; q < race.n && q < lap / PATH_STEP + 8; q++) { float dx = mx[q] - x, dz = mz[q] - z; near = fminf(near, dx * dx + dz * dz); }
            if (near < clear * clear) { met = true; continue; }
            if (met && race.nfence < cap) race.fence[race.nfence++] = (gate_t){ 0, x, z, atan2f(x - x2, z - z2), half + 1 };
            break;
        }
    }
    }
    gates(e);
}

static void gates(const event_t *e)
{
    static const int EACH[NUM_RACE_TYPES] = { 5, 4, 1, 4, 4, 4, 1, 4, 1, 1 }; int want = EACH[e->type] * (e->type == RT_CIRCUIT ? e->laps : 1); if (e->pits) want = 1; if (want > CHECKS) want = CHECKS;
    race.ncheck = 0;            /* some on the way, moved on to where the road is straight, and the finish */
    for (int c = 1; c <= want; c++) {
        int k = (race.line + (race.end - race.line) * c / want) / PATH_STEP;
        while (c < want && k < race.n - 20 && (e->layout ? fabsf(wrap(race.h[k + 4] - race.h[k - 2])) > 0.16f : fabsf(sinf(2 * race.h[k])) > 0.12f || fabsf(sinf(2 * race.h[k + 4])) > 0.12f)) k++;
        gate_t *g = &race.check[race.ncheck++]; float qx = cosf(race.h[k]), qz = -sinf(race.h[k]), a = 0, b = 0; const float most = !e->layout ? 13 : LAYOUTS[e->layout].airport ? 20 : 9;
        while (a < most && on_road(city_ground(race.x[k] + qx * a, race.z[k] + qz * a))) a += 0.5f;
        while (b < most && on_road(city_ground(race.x[k] - qx * b, race.z[k] - qz * b))) b += 0.5f;
        const layout_t *way = &LAYOUTS[e->layout]; if (way->drift) { *g = (gate_t){ k * PATH_STEP, race.x[k], race.z[k], race.h[k], layout_half(e->layout, way->part[0] - 1), race.y[k] }; continue; }
        *g = (gate_t){ k * PATH_STEP, race.x[k] + qx * (a - b) / 2, race.z[k] + qz * (a - b) / 2, race.h[k], (a + b) / 2 };
    }
}

static bool drag(void) { return race_drag(&EVENTS[race.event]); }

/* the grip a car takes through a corner, with its suspension set up, on what the road is made of */
static float footing(void) { return streets.rally ? ground_grip(3) : 1; }
static float hold(const carspec_t *s) { return s->mu * footing() * (1 + .035f * s->camber) * (1 + .020f * s->low + .012f * s->firm); }

/* corner speeds from the route's bends, then backwards so there is room to brake */
static void speeds(int who)
{
    const carspec_t *s = race.r[who].spec; float *v = want_v[who]; const float bank = EVENTS[race.event].layout == LAYOUT_OVAL ? 1.45f : 1;       /* the speedway's turns hold a car */
    for (int k = 0; k < race.n; k++) {
        int a = k > 2 ? k - 2 : 0, b = k + 2 < race.n ? k + 2 : race.n - 1;
        float bend = fabsf(wrap(race.h[b] - race.h[a])) / ((b - a) * PATH_STEP);
        v[k] = fminf(90, sqrtf((who ? 0.71f + 0.21f * EVENTS[race.event].hard : 0.88f) * bank * hold(s) * G / fmaxf(bend, 1e-4f)));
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

float race_height(float at) { const int l = EVENTS[race.event].layout; return l && LAYOUTS[l].drift ? race.y[(int)clampf(at / PATH_STEP, 0, race.n - 1)] : ON_GROUND; }

float race_total(int k) { return race.r[k].base + race.r[k].at; }
float race_to_go(int k) { return fmaxf(0, race.end - race.r[k].at + (pits.on ? (EVENTS[race.event].laps - 2) * race.lap_len - race.r[k].base : 0)); }
/* how far b is ahead of a on the track, however many laps are between them */
static float apart(const racer_t *a, const racer_t *b) { const float d = b->at - a->at; return !pits.on ? d : d > race.lap_len / 2 ? d - race.lap_len : d < -race.lap_len / 2 ? d + race.lap_len : d; }

/* follows a racer along the route; it cannot be skipped, because only the stretch near the last position is searched */
static void locate(racer_t *r)
{
    int at = r->at / PATH_STEP, lo = at - 6 < 0 ? 0 : at - 6, hi = at + 14 > race.n - 2 ? race.n - 2 : at + 14, best = lo; float bd = 1e9f; const float ahead = race_venue(race.event) == AT_DRIFT ? .5f : 0;         /* tight rings cross themselves: nobody skips one there */
    for (int k = lo; k <= hi; k++) { float dx = r->c->x - race.x[k], dz = r->c->z - race.z[k], d = dx * dx + dz * dz + ahead * (k - at) * (k - at); if (d < bd) { bd = d; best = k; } }
    if (bd > 34 * 34) return;
    float s = sinf(race.h[best]), c = cosf(race.h[best]), dx = r->c->x - race.x[best], dz = r->c->z - race.z[best];
    r->at = best * PATH_STEP + clampf(dx * s + dz * c, -PATH_STEP, PATH_STEP); r->off = dx * c - dz * s;
}

/* ---------------------------------------------------------------- driving */
/* The difficulty. What a rival drives does not depend on it, so a race is worth the same on every level. */
int race_skill = SKILL_NORMAL;
const char *const SKILL_NAME[NUM_SKILLS] = { "EASY", "NORMAL", "HARD", "EXTREME" };
static const struct {
    float grip;                 /* more of the tyres' grip used in corners than the race itself asks for */
    float wait, chase;          /* the most a rival slows down when far in front of the player, and speeds up when behind */
    float gap;                  /* metres it leaves to what it passes, */
    float yield;                /* and to a player beside it; less than nothing leans on them */
    float block;                /* 0..1: how much it moves over in front of a player who wants to pass */
    float bottle, nitro;        /* how hard a race has to be before they use nitrous, and how full the bottle then */
    float launch;               /* seconds of the kick from a good start of a drag race */
} SKILL[NUM_SKILLS] = {
    { -.06f, .15f, .02f, 1.0f, 1.4f,  0,    .5f, .60f, 0 },
    { 0,     .10f, .05f, .60f, .60f,  0,    .3f, .25f, 0 },
    { .03f,  .06f, .06f, .45f, .30f,  .55f, .3f, .18f, .6f },
    { .05f,  .02f, .07f, .30f, -.12f, .90f, -1,  .10f, 1 },
};

int race_target(const event_t *e, int k, int skill) {
    static const float SHARE[NUM_SKILLS] = { .85f, 1, 1.1f, 1.2f }, TIME[NUM_SKILLS] = { 1.08f, 1, .96f, .93f };
    if (race_timed(e)) return e->target[k] * TIME[skill];
    return skill == SKILL_NORMAL ? e->target[k] : (int)(e->target[k] * SHARE[skill] / 10 + .5f) * 10;
}

/* How far the road is open on both sides of the route, in 1/8 m, every other point of it. Worked out when somebody first gets near:
   all of it at once would hold up the start of the race. */
static int8_t room[2][PATH_MAX_ / 2 + 1];
static void look_beside(int k, float *left_, float *right)
{
    const int q = k >> 1; k = q << 1;
    if (room[0][q] < 0) {
        const float y = race_height(k * PATH_STEP), c = cosf(race.h[k]), s = -sinf(race.h[k]);
        for (int e = 0; e < 2; e++) { const float to = e ? -1 : 1; float d = 0; while (d < 12 && open_road(race.x[k] + c * to * (d + 1.2f), y, race.z[k] + s * to * (d + 1.2f))) d += 1.2f; room[e][q] = d * 8; }
    }
    *left_ = room[0][q] * .125f; *right = room[1][q] * .125f;
}
typedef struct { float lo, hi; } width_t;
static width_t road_beside(float at)
{
    const int k = at / PATH_STEP; float left_ = 99, right = 99;             /* there, a little before and a little after: a corner is not to be cut */
    for (int q = -2; q <= 2; q += 2) { float l, r; look_beside(k + q < 0 ? 0 : k + q >= race.n ? race.n - 1 : k + q, &l, &r); if (l < left_) left_ = l; if (r < right) right = r; }
    return (width_t){ -right, left_ };
}
static float keep_on_road(float at, float d) { if (fabsf(d) < .01f) return d; const width_t w = road_beside(at); return clampf(d, w.lo, w.hi); }

/* something on the road, as seen along the route */
typedef struct { float s, d, vs, vd, wide, len; const racer_t *who; } thing_t;
static bool along_route(thing_t *t, const racer_t *r, float x, float z, float vx, float vz, float h, float half, float len)
{
    int k = clampf(r->at / PATH_STEP, 0, race.n - 2); float s = 0, c = 0, f = 0;
    for (int tries = 0; tries < 5; tries++) {
        s = (race.x[k + 1] - race.x[k]) / PATH_STEP; c = (race.z[k + 1] - race.z[k]) / PATH_STEP; f = (x - race.x[k]) * s + (z - race.z[k]) * c;
        const int to = clampf(k + floorf(f / PATH_STEP), 0, race.n - 2); if (to == k) break;
        k = to;
    }
    const float d = (x - race.x[k]) * c - (z - race.z[k]) * s; if (fabsf(d) > 34) return false;
    const float a = sinf(h), b = cosf(h), on = fabsf(a * s + b * c), across = fabsf(a * c - b * s);
    *t = (thing_t){ k * PATH_STEP + f, d, vx * s + vz * c, vx * c - vz * s, half * on + len * across, len * on + half * across, NULL }; return true;
}

static float straightness(int who, float at) { return drag() ? 1 : clampf((want_v[who][(int)clampf(at / PATH_STEP + 6, 0, race.n - 1)] / sqrtf(hold(race.r[who].spec) * .86f) - 19) * 0.05f, 0, 1); }

#define WAYS 11
#define APART 1.7f              /* metres between the ways it weighs up */
#define SEES 4.5f               /* seconds */
/* Which way past everybody? Weighs up lines beside the route: when would each meet what is on the road, by where all that will be by
   then, and how far out of the way is it? If none is free, the one that gains the most time, and slower. */
static void plan(int who, const obstacle_t *ob, int nob)
{
    racer_t *r = &race.r[who]; const car_t *c = r->c; const int k = clampf(r->at / PATH_STEP, 0, race.n - 2);
    const float sh = (race.x[k + 1] - race.x[k]) / PATH_STEP, ch = (race.z[k + 1] - race.z[k]) / PATH_STEP;
    const float side = c->vx * ch - c->vz * sh, now = fmaxf(c->vx * sh + c->vz * ch, 0), v = fmaxf(8, fminf(now + 5, fmaxf(now, want_v[who][k]))), far = 30 + v * SEES;
    const body_t me = car_body(c, r->spec); const float mine = (me.nose + me.tail) * .5f, nice = straightness(who, r->at); const int skill = who && !r->human ? race_skill : SKILL_NORMAL;

    static thing_t thing[64]; int n = 0;
    for (int o = 0; o < nob && n < 56; o++) if (fabsf(ob[o].x - c->x) + fabsf(ob[o].z - c->z) < far * 1.4f && along_route(&thing[n], r, ob[o].x, ob[o].z, ob[o].vx, ob[o].vz, ob[o].h, ob[o].half, ob[o].len) && thing[n].s > r->at - 12) n++;
    float want = r->lane * nice;
    for (int o = 0; o < race.nr; o++) {
        const racer_t *q = &race.r[o]; const float ahead = apart(r, q); if (o == who || fabsf(ahead) > far) continue;
        const body_t b = car_body(q->c, q->spec); thing_t *t = &thing[n]; if (!along_route(t, q, q->c->x, q->c->z, q->c->vx, q->c->vz, q->c->h, b.half, (b.nose + b.tail) * .5f)) continue;
        if (pits.on) t->s += r->at + ahead - q->at;
        t->who = q; n++;
        /* a player who comes up from behind finds the door shut */
        const float behind = r->at - t->s; if (who && !r->human && q->human && !r->finish && behind > 5 && behind < 32 && t->vs > now - 2) want += (t->d - want) * SKILL[skill].block * nice;
    }

    /* when does it meet each of them, and when do they part? Where will they be by then, and how wide is the road there? */
    const float rate = 1 + .1f * v; int near_ = 0;
    static struct meeting { float space, soon, brake; bool beside, left_; struct { float it, me, reach; width_t road; } then[2]; } meet[64];
    for (int o = 0; o < n; o++) {
        const thing_t *t = &thing[o]; const float len = mine + t->len + .6f, ahead = t->s - r->at, gap = ahead - len, faster = v - t->vs; float from, to;
        if (ahead < -len) continue;                                             /* behind; it has to look out for itself */
        if (gap <= 0) { from = 0; to = clampf(faster > 1 ? (ahead + len) / faster : .8f, .3f, .8f); }            /* beside it */
        else { if (faster < .8f) continue; from = gap / faster; if (from > SEES) continue; to = from + fminf(1.5f, 2 * len / faster); }
        struct meeting *m = &meet[near_++]; m->space = me.half + t->wide + (t->who && t->who->human ? SKILL[skill].yield : SKILL[skill].gap);
        m->beside = gap <= 0; m->left_ = r->off > t->d; m->soon = (1 - from / SEES) / (from + .5f) * (m->beside ? 1 : fminf(1, (faster - .8f) * .5f));
        m->brake = m->beside ? 999 : fmaxf(t->vs, 0) + sqrtf(2 * .6f * r->spec->brake * G * fmaxf(gap - (t->who ? .5f : 2), 0.1f));
        for (int e = 0; e < 2; e++) { const float at = e ? to : from; m->then[e].it = t->d + clampf(t->vd * at, -20, 20); m->then[e].me = r->off + side * fminf(at, .4f); m->then[e].reach = rate * fmaxf(0, at - .3f); m->then[e].road = road_beside(r->at + v * at); }
        if (fabsf(t->vd) >= 4) m->beside = false;                               /* it shoots across: whichever side */
    }

    float best = 1e9f, goal = r->goal, cap = 999; const width_t soon = road_beside(r->at + v * .9f), later = road_beside(r->at + v * 1.8f);
    for (int w = 0; w < WAYS; w++) {
        const float way = (w - WAYS / 2) * APART + (w == WAYS / 2 ? want : 0), there = clampf(clampf(way, later.lo, later.hi), soon.lo, soon.hi); if (w != WAYS / 2 && fabsf(there - way) > .9f * APART) continue;
        float cost = fabsf(there - want) * (.30f + 1.1f * (1 - nice)) + fabsf(there - r->goal) * .7f, limit = 999;
        for (int o = 0; o < near_ && cost < best; o++) {
            const struct meeting *m = &meet[o]; float clear = 99;
            for (int e = 0; e < 2; e++) {
                const float me0 = m->then[e].me, reach = m->then[e].reach, me_ = me0 + clampf(clampf(there, m->then[e].road.lo, m->then[e].road.hi) - me0, -reach, reach), it = m->then[e].it, by = m->beside && m->left_ != (me_ > it) ? 0 : fabsf(me_ - it);
                if (by < clear) clear = by;
            }
            if (clear < m->space) { cost += (8 + 40 * (m->space - clear) / m->space) * m->soon; if (clear < m->space - .25f && m->brake < limit) limit = m->brake; }
            else if (clear < m->space + .8f) cost += .5f * (m->space + .8f - clear);
        }
        if (cost < best) { best = cost; goal = there; cap = limit; }
    }
    r->goal = goal; r->cap = cap;
}

/* off the route, with something in between: the first direction that is free, starting with the one it wants */
static bool blocked(const car_t *c, float a, float far)
{
    float nx, nz, d; for (float s = 2; s <= far; s += 1.8f) if (solid_collide(c->x + sinf(a) * s, c->y, c->z + cosf(a) * s, 1.1f, &nx, &nz, &d)) return true;
    return false;
}
static float way_round(const car_t *c, float a, float far)
{
    static const float TURN[] = { 0, .5f, -.5f, 1, -1, 1.5f, -1.5f }; far = clampf(far, 3, 11);
    for (int k = 0; k < 7; k++) if (!blocked(c, a + TURN[k], far)) return wrap(a + TURN[k]);
    return a;
}

/* how far everybody is, for the rubber band. Metres lost at the pits do not count: who stops early is not behind, and who stops late not in front */
static float standing(int k) { return race_total(k) + (pits.on ? pits.car[k].lost : 0); }

static const obstacle_t *around; static int naround;            /* what the last race_step was told */
static void drive(int who, float dt)
{
    racer_t *r = &race.r[who]; car_t *c = r->c; carinput_t *in = &r->in; *in = (carinput_t){ 0 }; const int skill = who && !r->human ? race_skill : SKILL_NORMAL;
    if (race.state == RACE_GRID) { in->throttle = race.clock > -0.9f ? 0.4f : 0; in->handbrake = true; return; }
    if (r->parked) { in->handbrake = true; return; }
    float fast = want_v[who][(int)clampf(r->at / PATH_STEP, 0, race.n - 1)]; if (pits.on) { fast *= sqrtf(pit_grip(pits.car[who].tread)); if (pits_steer(who, in, &fast, dt)) return; }

    /* they think in turns, ten times a second; and move over gently */
    static uint8_t turn[RACERS]; if (drag()) { r->goal = r->line = r->lane; r->cap = 999; } else if (turn[who]++ % 3 == who % 3) plan(who, around, naround);
    const float step = (1 + .1f * c->speed) * dt; r->line += clampf(r->goal - r->line, -step, step);

    /* aim at a point ahead on the route, and as far beside it as was planned */
    const float ahead = r->at + 5.5f + c->speed * 0.42f; float tx, tz, th; race_point(ahead, &tx, &tz, &th);
    /* aiming ahead cuts bends, so where it is counts, too */
    const float open_ = straightness(who, r->at), lane = drag() ? r->lane : keep_on_road(ahead, r->line + clampf((r->line - r->off) * .4f, -3, 3) * open_), lx = cosf(th), lz = -sinf(th);
    if (!who && EVENTS[race.event].type == RT_CONES && !r->finish) { const float gate = contest_lane(ahead); tx += lx * (gate - lane); tz += lz * (gate - lane); fast *= .72f; }
    tx += lx * lane; tz += lz * lane;
    /* over the line: roll to a place of its own before the route runs out, and stay there */
    float room_ = r->finish ? (race.n - 1) * PATH_STEP - 10 - 9 * (r->place - 1) - r->at : 0;
    if (r->finish && room_ < 14) { tx = c->x + sinf(th) * 12 - lx * (r->off - lane) * .5f; tz = c->z + cosf(th) * 12 - lz * (r->off - lane) * .5f; }
    float to = atan2f(tx - c->x, tz - c->z);
    if (!r->finish && c->speed < 25 && fabsf(r->off - keep_on_road(r->at, r->off)) > 1.5f) to = way_round(c, to, hypotf(tx - c->x, tz - c->z));
    float err = wrap(to - (c->speed > 5 ? c->h + c->beta * .6f : c->h));
    /* and what the bend itself asks for, or it runs wide */
    float bend = 0; if (c->speed > 12 && !drag()) { const int k = clampf(r->at / PATH_STEP + 1 + c->speed * .03f, 2, race.n - 3); bend = wrap(race.h[k + 2] - race.h[k - 2]) / (4 * PATH_STEP); }
    const float grip = r->spec->mu * footing() * 1.3f * G, vv = c->speed * c->speed, lock = fminf(.62f, atanf(2.54f * grip / fmaxf(vv, 1)) + .125f), lean = clampf(vv * bend / grip, -1, 1);
    in->steer = clampf(err * 3.4f + open_ * ((2.54f * bend + .075f * lean) / lock - 1.7f * bend * (5.5f + c->speed * .42f)), -1, 1);

    /* a little faster when behind the player, a little slower in front, so it stays a race */
    float lead = standing(0); for (int k = 1; k < race.nr; k++) if (race.r[k].human) lead = fmaxf(lead, standing(k));
    float ease = EVENTS[race.event].type == RT_OUTRUN ? who && !race.leads && race.gap > 60 ? -fminf(SKILL[skill].wait * 1.6f, (race.gap - 60) * .0016f) : 0 : who && !r->human ? clampf((lead - standing(who)) * 0.0012f, -SKILL[skill].wait, SKILL[skill].chase) : 0;
    fast *= 1 + ease; if (who && !r->human) fast *= sqrtf(1 + SKILL[skill].grip / (.71f + .21f * EVENTS[race.event].hard));
    fast = fminf(fast, r->cap); if (fabsf(err) > .35f) fast = fminf(fast, 14 + 6 / fabsf(err));          /* knocked aside: there is a wall over there */
    if (ease < 0 && fast > 30) fast = fminf(fast, 90 * (1 + 3.2f * ease));
    if (drag()) fast = r->at < race.end ? 99 : fast;
    if (r->finish) { fast = fminf(fast, sqrtf(2 * 5 * fmaxf(room_, 0))); if (c->speed < 1.5f && room_ < 6) { r->parked = true; *in = (carinput_t){ .handbrake = true }; return; } }
    float over = c->speed - fast;
    in->throttle = over < -0.5f ? (fabsf(c->beta) > 0.35f ? 0.4f : 1) : over < 0.6f ? 0.45f : 0; in->brake = over > 1.4f ? clampf(over * 0.35f, 0, 1) : 0;
    in->nitro = (!who || EVENTS[race.event].hard > SKILL[skill].bottle) && fast > c->speed + 14 && c->speed > 14 && fabsf(err) < 0.06f && c->nitro > SKILL[skill].nitro && ease > -0.03f;

    /* wedged against something: back off, then try again; if that brings it back to the same wall, farther each time and with another lock */
    if (c->speed > 14) r->wedged = 0;
    if (r->back > 0) { r->back -= dt; *in = (carinput_t){ .brake = 1, .steer = (int)r->wedged % 3 == 2 ? 0 : (int)r->wedged % 3 ? -in->steer : in->steer }; if (r->back <= 0) r->stuck = 0; }
    else if (c->wreck <= 0) { r->stuck = c->speed < 1.8f && fast > 4 ? r->stuck + dt : fmaxf(0, r->stuck - dt); if (r->stuck > 1.1f) { r->back = 1.1f + .5f * fminf(r->wedged, 5); r->wedged++; } }
    in->manual = !who && drag(); in->up = c->rpm > r->spec->redline * 0.92f && c->shift <= 0;
}

void race_autopilot(carinput_t *in) { if (derby.on) derby_autopilot(in, THIRTIETHS / 30); else if (race.state != RACE_OFF) { drive(0, THIRTIETHS / 30); *in = race.r[0].in; } }

/* ---------------------------------------------------------------- the race */
static float rnd(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (*s >> 8) * (1.0f / 16777216.0f); }

int race_vehicle(int cls, int tier, int k)
{
    /* by tier, C first */
    static const uint8_t DRIVES[2][4][5] = { { { V_TENSHI, V_NORDEN, V_GRILLO, V_TANUKI, V_WASP }, { V_OUTLAW, V_ARASHI, V_N60, V_RIDGEBACK, V_FRECCIA }, { V_RONIN, V_VIGILANTE, V_KOMET, V_COPPERHEAD, V_TEMPESTA }, { V_RAIJIN, V_SANDSTORM, V_IMPERATORE, V_RAIJIN, V_IMPERATORE } },
        { { V_PARCEL, V_TERRANE, V_PARCEL, V_TERRANE, V_PARCEL }, { V_HAULMASTER, V_YAMA, V_SIDEWINDER, V_YAMA, V_HAULMASTER }, { V_KURIER, V_GIPFEL, V_KURIER, V_GIPFEL, V_KURIER }, { V_IRONSIDE, V_MASTINO, V_IRONSIDE, V_MASTINO, V_IRONSIDE } } };
    return DRIVES[cls == CLASS_HEAVY][tier - TIER_C][k % 5];
}

/* down the street this car is on, turning corners as it goes */
static void wander(event_t *e, const car_t *c, unsigned *seed, int legs)
{
    int i = 0, j = 0, di = 0, dj = 0; float s = sinf(c->h), k = cosf(c->h), best = 1e9f;
    /* the street the car is on, and the junction behind it */
    for (int a = 0; a < streets.nx; a++) { float d = fabsf(streets.xs[a] - c->x) + (fabsf(s) > fabsf(k) ? 40 : 0); if (d < best) { best = d; i = a; di = 0; dj = k > 0 ? 1 : -1; } }
    for (int a = 0; a < streets.nz; a++) { float d = fabsf(streets.zs[a] - c->z) + (fabsf(k) > fabsf(s) ? 40 : 0); if (d < best) { best = d; j = a; dj = 0; di = s > 0 ? 1 : -1; } }
    if (dj) { j = 0; for (int a = 1; a < streets.nz; a++) if ((streets.zs[a] - c->z) * dj <= 0 && (dj > 0 || (streets.zs[j] - c->z) * dj > 0)) j = a; }
    else { i = 0; for (int a = 1; a < streets.nx; a++) if ((streets.xs[a] - c->x) * di <= 0 && (di > 0 || (streets.xs[i] - c->x) * di > 0)) i = a; }
    /* no road that way: set off in the other direction */
    #define IN(a, b) ((a) >= 0 && (b) >= 0 && (a) < streets.nx && (b) < streets.nz)
    if (!IN(i + di, j + dj)) { di = -di; dj = -dj; }
    e->n = 0; e->at[e->n][0] = i; e->at[e->n++][1] = j;
    for (int leg = 0; leg < legs; leg++) {
        int far = rnd(seed) < .55f ? 2 : 1; if (!IN(i + di * far, j + dj * far)) far = 1;
        i += di * far; j += dj * far; e->at[e->n][0] = i; e->at[e->n++][1] = j;
        int t = di, flip = rnd(seed) < .5f ? 1 : -1; di = -dj * flip; dj = t * flip;
        if (!IN(i + di, j + dj)) { di = -di; dj = -dj; }
    }
    #undef IN
}

void race_duel(const car_t *c, int cls, int tier, float hard, unsigned seed)
{
    static const char *const NAME[] = { "JINX", "RAZOR", "ECHO", "FANG", "COBALT", "MARLOW", "SPARK", "DUSK" };
    event_t *e = &EVENTS[DUEL]; e->layout = streets.nx ? 0 : LAYOUT_WANDER; if (e->layout) layout_wander(c->x, c->z, c->h, seed); else wander(e, c, &seed, 4);
    e->rival[0] = NAME[(int)(rnd(&seed) * 8)]; e->veh[0] = race_vehicle(cls, tier, rnd(&seed) * 5); e->cls = cls; e->tier = tier; e->hard = hard;
    static const int PAYS[] = { 0, 500, 1200, 3000, 7000 }; e->prize = PAYS[tier] * (1 + hard) / 100; e->prize *= 100; e->rep = 4 + 5 * tier + hard * 8;
    e->type = rnd(&seed) < .34f ? RT_OUTRUN : RT_DUEL;
}

/* a rival's vehicle: as many parts as the race is hard, but never so many that it belongs in the next tier */
int race_stage;
static float level_now[RACERS - 1], made_level; float race_rival_level(int k) { return level_now[k - 1]; }
carspec_t race_rival_spec(int v, int tier, float hard, float bias)
{
    const float on = race.event == BOSS ? 0 : fminf(1, race_stage / 7.0f), all = tier == TIER_C ? .4f : tier == TIER_B ? .5f : 1;       /* a boss is as good as its chapter says */
    float l = (hard + (1 - hard) * .7f * on) * (all + (1 - all) * .8f * on); carspec_t s = level_spec(v, l, bias);
    while (l > 0 && tier_of(v, &s, NULL) > tier) s = level_spec(v, l -= .04f, bias);
    made_level = l > 0 ? l : 0; return s;
}

/* laying out a race at the raceway takes a fifth of a second, so the last one is kept */
static void build_track(const event_t *e)
{
    static race_t kept; static int kept_for = -1; const int which = (e->layout * 16 + lay_laps(e)) * NUM_RACE_TYPES + e->type + e->dist * 65536 + e->pits * 0x40000000, event = race.event;
    if (which == kept_for && e->layout != LAYOUT_WANDER) { race = kept; race.event = event; } else { lay_track(e); kept = race; kept_for = which; }
}

/* ---------------------------------------------------------------- getting away
   There is no route: whoever is in front goes wherever it likes, and the other has to stay close. While the rival leads, the route is a
   way made up for it as it goes; while the player leads, it is the trail the player leaves, and the rival follows that. */
static unsigned way_seed = 5; static float lead_t;
#define AWAY_TIME 180.0f

static int nearest(const car_t *c) { int best = 0; float bd = 1e9f; for (int k = 0; k < race.n; k++) { const float dx = c->x - race.x[k], dz = c->z - race.z[k], d = dx * dx + dz * dz; if (d < bd) { bd = d; best = k; } } return best; }

/* the speeds for the rival on the last part of the trail. It does not brake for where the trail stops */
static void trail_speeds(int from)
{
    const carspec_t *s = race.r[1].spec; float *v = want_v[1]; const float hold_ = (.74f + .20f * EVENTS[race.event].hard) * hold(s) * G; if (from < 0) from = 0;
    for (int k = from; k < race.n; k++) { const int a = k > 2 ? k - 2 : 0, b = k + 2 < race.n ? k + 2 : race.n - 1; v[k] = b > a ? fminf(90, sqrtf(hold_ / fmaxf(fabsf(wrap(race.h[b] - race.h[a])) / ((b - a) * PATH_STEP), 1e-4f))) : 90; }
    for (int k = race.n - 2, low = from > 60 ? from - 60 : 0; k >= low; k--) v[k] = fminf(v[k], sqrtf(v[k + 1] * v[k + 1] + 2 * .68f * s->brake * G * PATH_STEP));
}
static void trail_add(float x, float z)
{
    if (race.n > PATH_MAX_ - 4) {        /* what lies behind the rival is not needed any more */
        const int drop = race.r[1].at / PATH_STEP - 10, n = race.n - drop; if (drop < 8) return;
        memmove(race.x, race.x + drop, n * sizeof(float)); memmove(race.z, race.z + drop, n * sizeof(float)); memmove(race.h, race.h + drop, n * sizeof(float)); memmove(want_v[1], want_v[1] + drop, n * sizeof(float));
        memset(room, -1, sizeof room); race.n = n; race.r[1].at -= drop * PATH_STEP; race.r[0].at -= drop * PATH_STEP;
    }
    const int k = race.n; if (k) { race.h[k] = atan2f(x - race.x[k - 1], z - race.z[k - 1]); if (k == 1) race.h[0] = race.h[1]; } else race.h[0] = 0;
    race.x[k] = x; race.z[k] = z; race.n++; race.end = (race.n + 100) * PATH_STEP;
}

/* the rival is in front: a new way for it, from where it is */
static void rival_leads(void)
{
    event_t *e = &EVENTS[race.event]; const car_t *c = race.r[1].c; way_seed = way_seed * 1664525u + 1013904223u; unsigned seed = way_seed;
    if (streets.nx) { e->layout = 0; wander(e, c, &seed, 7); build(e); } else { e->layout = LAYOUT_WANDER; layout_wander(c->x, c->z, c->h, seed); smooth = 9; lay_track(e); smooth = 36; }
    race.nturn = race.ncheck = race.nfence = race.passed = 0; race.end = (race.n + 100) * PATH_STEP; race.leads = false;
    memset(room, -1, sizeof room); for (int k = 0; k < 2; k++) race.r[k].at = nearest(race.r[k].c) * PATH_STEP;
    speeds(1);
}
static void player_leads(void)
{
    const car_t *a = race.r[1].c, *b = race.r[0].c; const float dx = b->x - a->x, dz = b->z - a->z, d = sqrtf(dx * dx + dz * dz) + .01f; race.n = race.nturn = race.ncheck = race.nfence = race.passed = 0; race.leads = true; memset(room, -1, sizeof room);
    for (float t = 0; t < d; t += PATH_STEP) trail_add(a->x + dx * t / d, a->z + dz * t / d);
    trail_add(b->x, b->z); race.r[1].at = 0; trail_speeds(0);
}

static void outrun(float dt)
{
    racer_t *p = &race.r[0], *q = &race.r[1]; const car_t *a = p->c, *b = q->c; const float dx = a->x - b->x, dz = a->z - b->z, d = sqrtf(dx * dx + dz * dz); race.gap = d; lead_t += dt;
    if (race.state == RACE_ON && !race.apart) {
        /* in front is who is ahead of the other, seen the way that one is going */
        const car_t *o = race.leads ? a : b; const float s = race.leads ? -1 : 1, v = sqrtf(o->vx * o->vx + o->vz * o->vz), ahead = v > 3 ? s * (dx * o->vx + dz * o->vz) / v : s * (dx * sinf(o->h) + dz * cosf(o->h));
        if (lead_t > 1.5f && d < 45 && ahead > 5) { lead_t = 0; if (race.leads) rival_leads(); else player_leads(); }
        else if (!race.leads && q->at > (race.n - 1) * PATH_STEP - 170) rival_leads();
        if (d >= race.limit || race.clock >= AWAY_TIME) { race.apart = true; p->finish = race.clock; if (!race.leads) q->finish = race.clock; }
    }
    if (race.leads && !race.apart) { const int k = race.n - 1; const float x = a->x - race.x[k], z = a->z - race.z[k]; if (x * x + z * z >= PATH_STEP * PATH_STEP) { trail_add(a->x, a->z); trail_speeds(race.n - 8); } p->at = (race.n - 1) * PATH_STEP; }
    p->place = race.leads ? 1 : 2; q->place = race.leads ? 2 : 1;
}

/* A good time over the route: as fast through every bend as the tyres of this car allow, and what its engine and brakes can do in between */
float race_par(const carspec_t *s, float *traps)
{
    static float v[PATH_MAX_]; const float hold_ = .80f * hold(s) * G; const int a = race.line / PATH_STEP, b = race.end / PATH_STEP;
    for (int k = 0; k < race.n; k++) { const int i = k > 2 ? k - 2 : 0, j = k + 2 < race.n ? k + 2 : race.n - 1; v[k] = fminf(90, sqrtf(hold_ / fmaxf(fabsf(wrap(race.h[j] - race.h[i])) / ((j - i) * PATH_STEP), 1e-4f))); }
    for (int k = b - 1; k >= a; k--) v[k] = fminf(v[k], sqrtf(v[k + 1] * v[k + 1] + 2 * .62f * s->brake * G * PATH_STEP));
    float now = 1, t = 0; const float power = s->torque * s->redline * .1047f * .78f;
    for (int k = a; k < b; k++) { const float push = fminf(s->mu * G * .62f, power / (s->mass * fmaxf(now, 4))) - s->drag * now * now / s->mass, next = fminf(v[k + 1], sqrtf(fmaxf(1, now * now + 2 * push * PATH_STEP))); t += 2 * PATH_STEP / (now + next); now = next; v[k] = now; }
    if (traps) { *traps = 0; for (int c = 0; c < race.ncheck; c++) *traps += v[(int)fminf(b - 1, race.check[c].at / PATH_STEP)] * 3.6f; }
    return t;
}

/* works out the line of a race at the raceway beforehand, so that it begins at once */
void race_prepare(int event) { if (EVENTS[event].layout) build_track(&EVENTS[event]); }

void race_size(int k, int kit, int wide) { if (k) spec_size(&rival_spec[k - 1], race.r[k].veh, kit, wide); }
/* a derby has no route: one point in the middle of the ring stands for it */
static void begin_derby(int event, car_t *player, const carspec_t *spec)
{
    static unsigned round; const int veh = race.r[0].veh; race.event = event; race.nr = 1; race.n = 2; race.nturn = race.ncheck = race.nfence = race.passed = race.lap = 0; race.line = 0; race.end = race.lap_len = PATH_STEP;
    for (int k = 0; k < 2; k++) { race.x[k] = 0; race.z[k] = (k - 7) * PATH_STEP; race.h[k] = race.y[k] = 0; }
    race.score = race.banked = race.chain = race.trap = 0; race.lost = race.wrong_way = race.hold = false; race.r[0] = (racer_t){ .c = player, .spec = spec, .veh = veh, .place = 1, .name = "YOU" };
    derby_begin(&EVENTS[event], player, spec, ++round * 7919 + event); race.state = RACE_GRID; race.clock = -4.2f;
}

static float lost[RACERS];              /* how long each has been far off its route, seconds */
void race_begin(int event, car_t *player, const carspec_t *spec)
{
    memset(lost, 0, sizeof lost);
    ring_use(false); derby.on = pits.on = false; if (EVENTS[event].type == RT_DERBY) { begin_derby(event, player, spec); return; }
    const event_t *e = &EVENTS[event]; race.event = event; race.nfence = 0; course_use(layout_course(e->layout)); if (e->layout) build_track(e); else build(e);
    const race_field_t *f = &race_field; const int players = f->on ? f->players : 1;
    race.nr = race_scored(e) || race_alone ? players : !e->rival[1][0] ? 2 : RACERS;
    memset(room, -1, sizeof room); around = NULL; naround = 0; race.lap = 1; race.score = race.banked = race.chain = race.trap = 0; race.lost = false;
    static const float LANE[RACERS] = { -2.6f, 2.4f, -2.2f, 2.8f }, STRIP[RACERS] = { -2.7f, 2.7f, -7.6f, 7.6f };
    for (int k = 0; k < race.nr; k++) {
        /* online: every console has its own player as racer 0, but all agree on the places on the grid, which go round among the players */
        const int id = f->on ? (k == 0 ? f->mine : k <= f->mine ? k - 1 : k) : k, bots = race.nr - players;
        int slot = !f->on ? (k ? k - 1 : race.nr - 1) : id >= players ? id - players : bots + (id + f->round) % players;
        const int strip = f->on ? slot : k;
        racer_t *r = &race.r[k]; *r = (racer_t){ .lane = race_drag(e) ? STRIP[strip] : k ? LANE[k] : 0, .place = slot + 1, .id = id, .human = id < players, .name = k ? e->rival[(id - players) & 3] : "YOU" };
        if (f->on && k && r->human) { r->veh = f->veh[id]; rival_spec[k - 1] = f->spec[id]; r->c = &rival[k - 1]; r->spec = &rival_spec[k - 1]; r->name = f->name[id]; r->lane = 0; }
        else if (k) {        /* each rival is good at something */
            rival_spec[k - 1] = race_rival_spec(r->veh = e->veh[id - players], e->tier, e->hard, 0.05f * (id - players - 1)); level_now[k - 1] = made_level; r->c = &rival[k - 1]; r->spec = &rival_spec[k - 1];
        } else { r->c = player; r->spec = spec; }
        float x, z, h;      /* the player starts at the back */
        r->at = race.line - 5 - (race.nr > 2 ? 6.5f * (slot >> 1) + 1.5f * (slot & 1) : 0); float side = slot & 1 ? -2.4f : 2.4f;
        if (race_drag(e)) { r->at = race.line - 4; side = STRIP[strip]; }
        if (race.nr == 1) side = 0;
        race_point(r->at, &x, &z, &h); r->goal = r->line = r->off = side; r->cap = 999;
        place_car_at(r->c, x + cosf(h) * side, race_height(r->at), z - sinf(h) * side, h);
        speeds(k);
    }
    race.state = RACE_GRID; race.clock = -4.2f; race.wrong_way = false; race.passed = 0; race.hold = f->on; race.score = 0; contest_begin(e);
    pits_begin();
    if (e->type == RT_OUTRUN) { race.leads = race.apart = false; race.gap = 0; way_seed += 977; race.nturn = race.ncheck = race.nfence = 0; }
}

void race_skip(float by)
{
    for (int k = 0; k < race.nr; k++) {
        racer_t *r = &race.r[k]; float x, z, h; r->at += by; race_point(r->at, &x, &z, &h); place_car_at(r->c, x, race_height(r->at), z, h);
        r->c->speed = 18; r->c->vx = sinf(h) * 18; r->c->vz = cosf(h) * 18; r->c->gear = 2;
    }
    while (race.passed < race.ncheck && race.r[0].at >= race.check[race.passed].at) race.passed++;
    race.clock = -0.05f;
}

void race_quit(void) { race.state = RACE_OFF; race_alone = false; edge_open(false); contest.ncone = 0; pits.on = false; ring_use(derby.on = false); }

int race_board(board_t *o)
{
    const event_t *e = &EVENTS[race.event]; int n = 0;
    if (!race_scored(e)) { for (int k = 0; k < race.nr; k++) o[race.r[k].place - 1] = (board_t){ race.r[k].name, k, 0 }; return race.nr; }
    for (int k = 0; k < RACERS; k++) {
        const int t = k - race.nr; board_t b = t < 0 ? (board_t){ race.r[k].name, k, race.r[k].score } : (board_t){ e->rival[t], -1, race_target(e, t, race_skill) };
        /* level with a score to beat is good enough; level with a player, the lower number goes first */
        int at = n; while (at > 0 && (o[at - 1].score < b.score || (o[at - 1].score == b.score && b.k >= 0 && o[at - 1].k >= 0 && race.r[b.k].id < race.r[o[at - 1].k].id))) { o[at] = o[at - 1]; at--; }
        o[at] = b; n++;
    }
    return n;
}

/* Laps of an endurance race. The route is two of them, and whoever is halfway round the second is put back by one until the last two are
   left. When the winner is home, everybody else stops at the line, too, however many laps short. */
static void rounds(int k)
{
    racer_t *r = &race.r[k]; const float lap = race.lap_len; const int laps = EVENTS[race.event].laps; if (r->finish || race.state == RACE_GRID) return;
    const int full = (race_total(k) - race.line) / lap;
    if (full > r->full) {
        r->full = full; pits_lap(k);
        if (full >= laps || pits.over) { r->finish = race.clock; pits.over = true; if (r->at < race.line + 1.5f * lap) { r->at += lap; r->base -= lap; } return; }        /* there is room to stop behind the second lap */
    }
    if (r->at > race.line + 1.5f * lap && r->base < (laps - 2.5f) * lap) { r->at -= lap; r->base += lap; }
}

void race_step(float dt, const obstacle_t *ob, int nob)
{
    around = ob; naround = nob; if (race.state == RACE_OFF) return;
    if (!race.hold) race.clock += dt;
    if (race.state == RACE_GRID && race.clock >= 0) { race.state = RACE_ON; if (drag()) for (int k = 1; k < race.nr; k++) if (!race.r[k].human) race.r[k].c->boost = SKILL[race_skill].launch; }
    const event_t *e = &EVENTS[race.event];
    if (e->type == RT_DERBY) {          /* over when the player is out, or the only one that is not. The others go on while the results are on */
        derby_step(dt); racer_t *p = &race.r[0]; p->place = derby.car[0].place;
        if (race.state == RACE_ON && (derby.car[0].out || derby.left == 1)) { p->finish = race.clock; race.state = RACE_DONE; }
        return;
    }
    for (int k = 0; k < race.nr; k++) {
        racer_t *r = &race.r[k]; locate(r); if (pits.on) { rounds(k); continue; }
        if (!r->finish && !r->remote && race.state != RACE_GRID && r->at >= race.end && e->type != RT_OUTRUN && !contest.over) r->finish = race.clock;
    }
    for (int k = 0; k < race.nr; k++) {
        racer_t *a = &race.r[k]; a->place = 1;
        for (int o = 0; o < race.nr; o++) {
            const racer_t *b = &race.r[o]; if (o == k) continue;
            bool ahead = b->finish && a->finish ? b->finish < a->finish || (b->finish == a->finish && b->id < a->id) : b->finish || a->finish ? b->finish > 0 : b->at > a->at || (b->at == a->at && b->id < a->id);
            if (pits.on) { const float x = a->finish ? race.line + a->full * race.lap_len : race_total(k), y = b->finish ? race.line + b->full * race.lap_len : race_total(o); ahead = a->finish && b->finish && a->full == b->full ? b->finish < a->finish || (b->finish == a->finish && o < k) : y > x || (y == x && o < k); }
            a->place += ahead;
        }
    }
    if (e->type == RT_OUTRUN) outrun(dt);
    racer_t *p = &race.r[0];
    race.lap = e->type == RT_CIRCUIT && race.lap_len > 0 ? clampf(1 + (race_total(0) - race.line) / race.lap_len, 1, e->laps) : 1;
    if (e->type == RT_DRIFT && race.state == RACE_ON) {
        /* a slide counts once it has ended well; a wall takes it away */
        float now = p->c->drift_score; race.lost = p->c->lost; p->c->lost = false; if (race.lost) race.chain = 0;
        if (now > 0 && p->c->drift_end > 1.4f) { race.banked += now; p->c->drift_score = p->c->drift_time = now = race.chain = 0; }
        if (now < race.chain) { race.banked += race.chain; race.chain = 0; }
        race.chain = now; race.score = race.banked + now;
        if (race.clock >= race_time(e) && !p->finish) p->finish = race.clock;
        p->score = race.score;
    }
    while (race.passed < race.ncheck && p->at >= race.check[race.passed].at) {
        race.passed++;
        if (e->type == RT_SPEED && race.state == RACE_ON) { race.trap = floorf(p->c->speed * 3.6f); race.trap_at = race.clock; p->score = race.score += race.trap; }
    }
    contest_step(e, dt);
    if (race_scored(e)) { board_t b[RACERS]; int n = race_board(b); for (int k = 0; k < n; k++) if (b[k].k >= 0) race.r[b[k].k].place = k + 1; }
    if (p->finish && race.state == RACE_ON) race.state = RACE_DONE;
    int k = clampf(p->at / PATH_STEP, 0, race.n - 1);
    pits_step(dt);
    race.wrong_way = race.state == RACE_ON && e->type != RT_OUTRUN && p->c->wreck <= 0 && p->c->speed > 6 && cosf(p->c->h - race.h[k]) < -0.3f && fabsf(p->c->beta) < 1;
    for (int k = 1; k < race.nr; k++) {
        racer_t *r = &race.r[k]; if (r->remote) { if (race.state != RACE_GRID) race_remote(k, dt); continue; }
        drive(k, dt);
        if (race.state == RACE_GRID) continue;
        int n = dt * 60 + 0.5f;        /* half as often as the player's car: nobody can tell */ if (n < 1) n = 1;
        for (int s = 0; s < n; s++) { ground_t g = city_surface(r->c->x, r->c->y, r->c->z); car_step(r->c, r->spec, &r->in, ground_grip(g.kind), &g, solid_collide, dt / n); }
        /* badly lost, and out of the player's sight: put it back on the route */
        if ((r->stuck > 0 || fabsf(r->off) > 16) && !(pits.on && pits.car[k].state > PIT_CALLED)) {
            float dx = r->c->x - p->c->x, dz = r->c->z - p->c->z;
            lost[k] += dt;
            if (lost[k] > 6 && e->type != RT_OUTRUN && dx * dx + dz * dz > 90 * 90) { float x, z, h, n = r->c->nitro; race_point(r->at, &x, &z, &h); place_car(r->c, x, z, h); r->c->nitro = n; r->stuck = r->back = lost[k] = 0; }
        } else lost[k] = fmaxf(0, lost[k] - 2 * dt);
    }
    if (race.state != RACE_GRID && !race_scored(e)) for (int a = 0; a < race.nr; a++) for (int b = a + 1; b < race.nr; b++) car_bump(race.r[a].c, race.r[a].spec, race.r[b].c, race.r[b].spec);
}
