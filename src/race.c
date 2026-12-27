#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "roads.h"
#include "race.h"
#include "contest.h"
#include "derby.h"
#include "streets.h"
#include "track.h"

#define G 9.81f
#define PI 3.14159265f

#include "race_table.h"

venue_t race_venue(int e) { const int l = EVENTS[e].layout; if (EVENTS[e].type == RT_DERBY) return AT_DERBY; return !l ? IN_CITY : LAYOUTS[l].hills ? ON_HILLS : LAYOUTS[l].highway ? ON_HIGHWAY : LAYOUTS[l].airport ? AT_AIRPORT : LAYOUTS[l].drift ? AT_DRIFT : LAYOUTS[l].dirt ? AT_DERBY : AT_RACEWAY; }
float race_time(const event_t *e) { return !e->layout ? 80 : LAYOUTS[e->layout].drift ? 120 : 150; }
bool race_scored(const event_t *e) { return e->type == RT_DRIFT || e->type == RT_SPEED || race_timed(e); }
bool race_timed(const event_t *e) { return e->type == RT_TEST || e->type == RT_CONES; }
bool race_drag(const event_t *e) { return e->type == RT_DRAG || e->type == RT_TEST; }
int race_set(int cls, int tier) { return (cls == CLASS_HEAVY ? 4 : 0) + tier - TIER_C; }
race_t race; race_field_t race_field; void (*race_remote)(int k, float dt);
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
    if (EVENTS[event].layout && !LAYOUTS[EVENTS[event].layout].drift) { float s = LAYOUTS[EVENTS[event].layout].part[0] < 0 ? -1 : 1; *x = TRACK_LINE_X - s * 8; *z = TRACK_LINE_Z; *h = s * PI / 2; return; }
    float ax, az, dx, dz; ends(&EVENTS[event], &ax, &az, &dx, &dz);
    *x = ax + dx * (LINE_AT - 8); *z = az + dz * (LINE_AT - 8); *h = atan2f(dx, dz);
}

static bool open_road(float x, float y, float z)
{
    float nx, nz, d; return city_ground(x, z) == 0 && !city_collide(x, y, z, 2.3f, &nx, &nz, &d);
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
static int smooth = 36;        /* how often the line is pulled straight */
static void lay_track(const event_t *e)
{
    static float mx[PATH_MAX_], mz[PATH_MAX_]; static uint8_t slack[PATH_MAX_];          /* the middle of the road, and how far from it the way may be, in 1/16 m */
    const layout_t *way = &LAYOUTS[e->layout]; const signed char *part = way->part; const bool net = layout_net(e->layout) >= 0, fast = way->highway || way->airport; const int laps = e->laps ? e->laps : 1;
    race.n = race.nturn = race.nfence = 0; left = 0;
    float px = 0, pz = 0, skip = 0, lap = 0, last = 0, line = way->line; bool first = true;
    for (int l = 0; l <= laps; l++) for (int s = 0; s < 14 && part[s]; s++) {
        int id = (part[s] < 0 ? -part[s] : part[s]) - 1, n = layout_points(e->layout, id);
        if (l == laps && (s || way->open)) break;           /* and on past the line */
        for (int k = 0; k < n; k++) {
            float x, z; layout_point(e->layout, id, part[s] < 0 ? n - 1 - k : k, &x, &z);
            if (first) { px = x; pz = z; first = false; if (way->dirt) line = LINE_AT; else if (!net) line = fabsf(TRACK_LINE_X - x); skip = line - LINE_AT; continue; }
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
    if (!way->drift && !way->dirt && e->type != RT_OUTRUN) {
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
    static const int EACH[NUM_RACE_TYPES] = { 5, 4, 1, 4, 4, 4, 1, 4, 1, 1 }; int want = EACH[e->type] * (e->type == RT_CIRCUIT ? e->laps : 1); if (want > CHECKS) want = CHECKS;
    race.ncheck = 0;            /* some on the way, moved on to where the road is straight, and the finish */
    for (int c = 1; c <= want; c++) {
        int k = (race.line + (race.end - race.line) * c / want) / PATH_STEP;
        while (c < want && k < race.n - 20 && (e->layout ? fabsf(wrap(race.h[k + 4] - race.h[k - 2])) > 0.16f : fabsf(sinf(2 * race.h[k])) > 0.12f || fabsf(sinf(2 * race.h[k + 4])) > 0.12f)) k++;
        gate_t *g = &race.check[race.ncheck++]; float qx = cosf(race.h[k]), qz = -sinf(race.h[k]), a = 0, b = 0; const float most = !e->layout ? 13 : LAYOUTS[e->layout].airport ? 20 : 9;
        while (a < most && city_ground(race.x[k] + qx * a, race.z[k] + qz * a) == 0) a += 0.5f;
        while (b < most && city_ground(race.x[k] - qx * b, race.z[k] - qz * b) == 0) b += 0.5f;
        const layout_t *way = &LAYOUTS[e->layout]; if (way->drift || way->dirt) { *g = (gate_t){ k * PATH_STEP, race.x[k], race.z[k], race.h[k], layout_half(e->layout, way->part[0] - 1), way->drift ? race.y[k] : 0 }; continue; }
        *g = (gate_t){ k * PATH_STEP, race.x[k] + qx * (a - b) / 2, race.z[k] + qz * (a - b) / 2, race.h[k], (a + b) / 2 };
    }
}

static bool drag(void) { return race_drag(&EVENTS[race.event]); }

/* the grip a car takes through a corner, with its suspension set up */
static float hold(const carspec_t *s) { return s->mu * (1 + .035f * s->camber) * (1 + .020f * s->low + .012f * s->firm); }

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

/* follows a racer along the route; it cannot be skipped, because only the stretch near the last position is searched */
static void locate(racer_t *r)
{
    int at = r->at / PATH_STEP, lo = at - 6 < 0 ? 0 : at - 6, hi = at + 14 > race.n - 2 ? race.n - 2 : at + 14, best = lo; float bd = 1e9f; const float ahead = race_venue(race.event) == AT_DRIFT ? .5f : 0;         /* tight rings cross themselves: nobody skips one there */
    for (int k = lo; k <= hi; k++) { float dx = r->c->x - race.x[k], dz = r->c->z - race.z[k], d = dx * dx + dz * dz + ahead * (k - at) * (k - at); if (d < bd) { bd = d; best = k; } }
    if (bd > 34 * 34 || (streets.dirt && bd > 13 * 13)) return;         /* on the dirt nothing but the course itself keeps anybody from cutting it */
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
    const float ty = race_height(r->at); if (!open_road(tx + lx * lane, ty, tz + lz * lane)) lane *= open_road(tx + lx * lane * 0.4f, ty, tz + lz * lane * 0.4f) ? 0.4f : 0;
    if (!who && EVENTS[race.event].type == RT_CONES && !r->finish) { lane = contest_lane(r->at + 5.5f + c->speed * .42f); fast *= .72f; }
    tx += lx * lane; tz += lz * lane;
    /* over the line: roll to a place of its own before the route runs out, and stay there */
    float room = r->finish ? (race.n - 1) * PATH_STEP - 10 - 9 * (r->place - 1) - r->at : 0;
    if (r->finish && room < 14) { tx = c->x + sinf(th) * 12 - lx * (r->off - lane) * .5f; tz = c->z + cosf(th) * 12 - lz * (r->off - lane) * .5f; }
    float err = wrap(atan2f(tx - c->x, tz - c->z) - (c->speed > 5 ? c->h + c->beta * 0.6f : c->h));
    in->steer = clampf(err * 3.4f, -1, 1);

    /* a little faster when behind the player, a little slower in front, so it stays a race */
    float lead = race.r[0].at; for (int k = 1; k < race.nr; k++) if (race.r[k].human) lead = fmaxf(lead, race.r[k].at);
    float ease = who && !r->human && EVENTS[race.event].type != RT_OUTRUN ? clampf((lead - r->at) * 0.0012f, -0.10f, 0.05f) : who && !race.leads && race.gap > 60 ? -fminf(.10f, (race.gap - 60) * .0011f) : 0;
    fast = fminf(fast * (1 + ease), slow);
    if (ease < 0 && fast > 30) fast = fminf(fast, 90 * (1 + 3.2f * ease));
    if (drag()) fast = r->at < race.end ? 99 : fast;
    if (r->finish) { fast = fminf(fast, sqrtf(2 * 5 * fmaxf(room, 0))); if (c->speed < 1.5f && room < 6) { r->parked = true; *in = (carinput_t){ .handbrake = true }; return; } }
    float over = c->speed - fast;
    in->throttle = over < -0.5f ? (fabsf(c->beta) > 0.35f ? 0.4f : 1) : over < 0.6f ? 0.45f : 0; in->brake = over > 1.4f ? clampf(over * 0.35f, 0, 1) : 0;
    in->nitro = (!who || EVENTS[race.event].hard > 0.3f) && fast > c->speed + 14 && c->speed > 14 && fabsf(err) < 0.06f && c->nitro > 0.25f && ease > -0.03f;

    /* wedged against something: back off, then try again; if that brings it back to the same wall, farther each time and with another lock */
    if (c->speed > 14) r->wedged = 0;
    if (r->back > 0) { r->back -= dt; *in = (carinput_t){ .brake = 1, .steer = (int)r->wedged % 3 == 2 ? 0 : (int)r->wedged % 3 ? -in->steer : in->steer }; if (r->back <= 0) r->stuck = 0; }
    else if (c->wreck <= 0) { r->stuck = c->speed < 1.8f && fast > 4 ? r->stuck + dt : fmaxf(0, r->stuck - dt); if (r->stuck > 1.1f) { r->back = 1.1f + .5f * fminf(r->wedged, 5); r->wedged++; } }
    in->manual = !who && drag(); in->up = c->rpm > r->spec->redline * 0.92f && c->shift <= 0;
}

void race_autopilot(carinput_t *in) { if (derby.on) derby_autopilot(in, 1 / 30.0f); else if (race.state != RACE_OFF) { drive(0, 1 / 30.0f, NULL, 0); *in = race.r[0].in; } }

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
    static race_t kept; static int kept_for = -1; const int which = (e->layout * 16 + (e->laps ? e->laps : 1)) * NUM_RACE_TYPES + e->type + e->dist * 65536, event = race.event;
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
        race.n = n; race.r[1].at -= drop * PATH_STEP; race.r[0].at -= drop * PATH_STEP;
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
    for (int k = 0; k < 2; k++) race.r[k].at = nearest(race.r[k].c) * PATH_STEP;
    speeds(1);
}
static void player_leads(void)
{
    const car_t *a = race.r[1].c, *b = race.r[0].c; const float dx = b->x - a->x, dz = b->z - a->z, d = sqrtf(dx * dx + dz * dz) + .01f; race.n = race.nturn = race.ncheck = race.nfence = race.passed = 0; race.leads = true;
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

void race_begin(int event, car_t *player, const carspec_t *spec)
{
    ring_use(false); derby.on = false; if (EVENTS[event].type == RT_DERBY) { begin_derby(event, player, spec); return; }
    const event_t *e = &EVENTS[event]; race.event = event; race.nfence = 0; course_use(layout_course(e->layout)); if (e->layout) build_track(e); else build(e);
    const race_field_t *f = &race_field; const int players = f->on ? f->players : 1;
    race.nr = race_scored(e) ? players : !e->rival[1][0] ? 2 : RACERS;
    race.lap = 1; race.score = race.banked = race.chain = race.trap = 0; race.lost = false;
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
        race_point(r->at, &x, &z, &h);
        place_car_at(r->c, x + cosf(h) * side, race_height(r->at), z - sinf(h) * side, h);
        speeds(k);
    }
    race.state = RACE_GRID; race.clock = -4.2f; race.wrong_way = false; race.passed = 0; race.hold = f->on; race.score = 0; contest_begin(e);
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

void race_quit(void) { race.state = RACE_OFF; edge_open(false); contest.ncone = 0; ring_use(derby.on = false); }

int race_board(board_t *o)
{
    const event_t *e = &EVENTS[race.event]; int n = 0;
    if (!race_scored(e)) { for (int k = 0; k < race.nr; k++) o[race.r[k].place - 1] = (board_t){ race.r[k].name, k, 0 }; return race.nr; }
    for (int k = 0; k < RACERS; k++) {
        const int t = k - race.nr; board_t b = t < 0 ? (board_t){ race.r[k].name, k, race.r[k].score } : (board_t){ e->rival[t], -1, e->target[t] };
        /* level with a score to beat is good enough; level with a player, the lower number goes first */
        int at = n; while (at > 0 && (o[at - 1].score < b.score || (o[at - 1].score == b.score && b.k >= 0 && o[at - 1].k >= 0 && race.r[b.k].id < race.r[o[at - 1].k].id))) { o[at] = o[at - 1]; at--; }
        o[at] = b; n++;
    }
    return n;
}

void race_step(float dt, const float (*ob)[2], int nob)
{
    if (race.state == RACE_OFF) return;
    if (!race.hold) race.clock += dt;
    if (race.state == RACE_GRID && race.clock >= 0) race.state = RACE_ON;
    const event_t *e = &EVENTS[race.event];
    if (e->type == RT_DERBY) {          /* over when the player is out, or the only one that is not. The others go on while the results are on */
        derby_step(dt); racer_t *p = &race.r[0]; p->place = derby.car[0].place;
        if (race.state == RACE_ON && (derby.car[0].out || derby.left == 1)) { p->finish = race.clock; race.state = RACE_DONE; }
        return;
    }
    for (int k = 0; k < race.nr; k++) {
        racer_t *r = &race.r[k]; locate(r);
        if (!r->finish && !r->remote && race.state != RACE_GRID && r->at >= race.end && e->type != RT_OUTRUN && !contest.over) r->finish = race.clock;
    }
    for (int k = 0; k < race.nr; k++) {
        racer_t *a = &race.r[k]; a->place = 1;
        for (int o = 0; o < race.nr; o++) {
            const racer_t *b = &race.r[o]; if (o == k) continue;
            bool ahead = b->finish && a->finish ? b->finish < a->finish || (b->finish == a->finish && b->id < a->id) : b->finish || a->finish ? b->finish > 0 : b->at > a->at || (b->at == a->at && b->id < a->id);
            a->place += ahead;
        }
    }
    if (e->type == RT_OUTRUN) outrun(dt);
    racer_t *p = &race.r[0];
    race.lap = e->type == RT_CIRCUIT && race.lap_len > 0 ? clampf(1 + (p->at - race.line) / race.lap_len, 1, e->laps) : 1;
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
    race.wrong_way = race.state == RACE_ON && e->type != RT_OUTRUN && p->c->wreck <= 0 && p->c->speed > 6 && cosf(p->c->h - race.h[k]) < -0.3f && fabsf(p->c->beta) < 1;
    for (int k = 1; k < race.nr; k++) {
        racer_t *r = &race.r[k]; if (r->remote) { if (race.state != RACE_GRID) race_remote(k, dt); continue; }
        drive(k, dt, ob, nob);
        if (race.state == RACE_GRID) continue;
        int n = dt * 60 + 0.5f;        /* half as often as the player's car: nobody can tell */ if (n < 1) n = 1;
        for (int s = 0; s < n; s++) { ground_t g = city_surface(r->c->x, r->c->y, r->c->z); car_step(r->c, r->spec, &r->in, ground_grip(g.kind), &g, solid_collide, dt / n); }
        /* badly lost, and out of the player's sight: put it back on the route */
        if (r->stuck > 0 || fabsf(r->off) > 16) {
            float dx = r->c->x - p->c->x, dz = r->c->z - p->c->z;
            static float lost[RACERS]; lost[k] += dt;
            if (lost[k] > 6 && e->type != RT_OUTRUN && dx * dx + dz * dz > 90 * 90) { float x, z, h, n = r->c->nitro; race_point(r->at, &x, &z, &h); place_car(r->c, x, z, h); r->c->nitro = n; r->stuck = r->back = lost[k] = 0; }
        }
    }
    if (race.state != RACE_GRID && !race_scored(e)) for (int a = 0; a < race.nr; a++) for (int b = a + 1; b < race.nr; b++) car_bump(race.r[a].c, race.r[a].spec, race.r[b].c, race.r[b].spec);
}
