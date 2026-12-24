#include <math.h>
#include <string.h>
#include "race.h"
#include "streets.h"

#define G 9.81f
#define PI 3.14159265f

const event_t EVENTS[NUM_EVENTS] = {
    { "DOWNTOWN DASH", { "VEGA", "ROOK", "DELTA" }, 5, { { 3, 4 }, { 3, 2 }, { 1, 2 }, { 1, 5 }, { 4, 5 } }, 1500, 0.00f },
    { "RING RUNNER",   { "NOVA", "KNOX", "SABLE" }, 4, { { 0, 5 }, { 0, 0 }, { 6, 0 }, { 6, 4 } }, 3000, 0.34f },
    { "NEON ZIGZAG",   { "JINX", "ONYX", "BLAZE" }, 7, { { 5, 5 }, { 5, 4 }, { 3, 4 }, { 3, 2 }, { 2, 2 }, { 2, 1 }, { 5, 1 } }, 5000, 0.68f },
};
race_t race;
static car_t rival[RACERS - 1];
static carspec_t rival_spec[RACERS - 1];
static float want_v[RACERS][PATH_MAX_];         /* the speed each racer's tyres allow, point by point */

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float wrap(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }

carspec_t spec_mix(float power, float grip, float brakes, float weight, float nitro)
{
    const carspec_t *a = &CAR_TUNES[TUNE_STOCK], *b = &CAR_TUNES[TUNE_MAX];
    #define MIX(f, t) (a->f + (b->f - a->f) * (t))
    return (carspec_t){ .name = "", .mass = MIX(mass, weight), .torque = MIX(torque, power), .redline = MIX(redline, power), .final = MIX(final, power),
                        .mu = MIX(mu, grip), .brake = MIX(brake, brakes), .drag = MIX(drag, power), .nitro = MIX(nitro, nitro) };
    #undef MIX
}

/* ---------------------------------------------------------------- routes */
static void ends(const event_t *e, float *ax, float *az, float *dx, float *dz)
{
    int i = e->at[0][0], j = e->at[0][1], p = e->at[1][0], q = e->at[1][1];
    *dx = (p > i) - (p < i); *dz = (q > j) - (q < j); *ax = streets.xs[i] + *dx * 24; *az = streets.zs[j] + *dz * 24;
}

#define LINE_AT 28.0f           /* the start line, this far into the route: the grid lines up behind it */
void race_start_spot(int event, float *x, float *z, float *h)
{
    float ax, az, dx, dz; ends(&EVENTS[event], &ax, &az, &dx, &dz);
    *x = ax + dx * (LINE_AT - 8); *z = az + dz * (LINE_AT - 8); *h = atan2f(dx, dz);
}

static bool open_road(float x, float z)
{
    float nx, nz, d; return city_ground(x, z) == 0 && !city_collide(x, z, 1.3f, &nx, &nz, &d);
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
static void build(const event_t *e)
{
    race.n = race.nturn = 0; left = 0;
    float x, z, dx, dz; ends(e, &x, &z, &dx, &dz);
    for (int k = 1; k < e->n; k++) {
        int i = e->at[k][0], j = e->at[k][1]; float jx = streets.xs[i], jz = streets.zs[j];
        if (k == e->n - 1) { straight(x, z, jx - dx * 24, jz - dz * 24); break; }
        int p = e->at[k + 1][0] - i, q = e->at[k + 1][1] - j; float ox = (p > 0) - (p < 0), oz = (q > 0) - (q < 0);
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
    race.ncheck = 0;            /* four on the way, moved on to where the road is straight, and the finish */
    for (int c = 1; c <= CHECKS; c++) {
        int k = (race.line + (race.end - race.line) * c / CHECKS) / PATH_STEP;
        while (c < CHECKS && k < race.n - 20 && (fabsf(sinf(2 * race.h[k])) > 0.12f || fabsf(sinf(2 * race.h[k + 4])) > 0.12f)) k++;
        gate_t *g = &race.check[race.ncheck++]; float qx = cosf(race.h[k]), qz = -sinf(race.h[k]), a = 0, b = 0;
        while (a < 13 && city_ground(race.x[k] + qx * a, race.z[k] + qz * a) == 0) a += 0.5f;
        while (b < 13 && city_ground(race.x[k] - qx * b, race.z[k] - qz * b) == 0) b += 0.5f;
        *g = (gate_t){ k * PATH_STEP, race.x[k] + qx * (a - b) / 2, race.z[k] + qz * (a - b) / 2, race.h[k], (a + b) / 2 };
    }
}

/* corner speeds from the route's bends, then backwards so there is room to brake */
static void speeds(int who)
{
    const carspec_t *s = race.r[who].spec; float *v = want_v[who];
    for (int k = 0; k < race.n; k++) {
        int a = k > 2 ? k - 2 : 0, b = k + 2 < race.n ? k + 2 : race.n - 1;
        float bend = fabsf(wrap(race.h[b] - race.h[a])) / ((b - a) * PATH_STEP);
        v[k] = fminf(90, sqrtf((who ? 0.61f + 0.20f * EVENTS[race.event].level : 0.74f) * s->mu * G / fmaxf(bend, 1e-4f)));
    }
    v[race.n - 1] = v[race.n - 2] = 0;
    for (int k = race.n - 2; k >= 0; k--) v[k] = fminf(v[k], sqrtf(v[k + 1] * v[k + 1] + 2 * 0.68f * s->brake * G * PATH_STEP));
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
    int k = clampf(r->at / PATH_STEP, 0, race.n - 1); float fast = want_v[who][k], sh = sinf(c->h), ch = cosf(c->h);

    /* something in the way? go round it on the emptier side */
    float side = 0, slow = 99;
    for (int o = 0; o < nob + RACERS; o++) {
        float ox, oz, ov = 0;
        if (o < nob) { ox = ob[o][0]; oz = ob[o][1]; } else { if (o - nob == who || !race.r[o - nob].c) continue; const car_t *t = race.r[o - nob].c; ox = t->x; oz = t->z; ov = t->vx * sh + t->vz * ch; }
        float dx = ox - c->x, dz = oz - c->z, f = dx * sh + dz * ch, l = dx * ch - dz * sh, see = 10 + c->speed * 0.9f;
        if (f < 1.5f || f > see || fabsf(l) > 2.7f) continue;
        if (o >= nob && ov > c->speed - 0.5f) continue;
        side += (l > 0 ? -1 : 1) * (1.2f - f / see) * 4.2f;
        if (fabsf(l) < 2.0f) slow = fminf(slow, fmaxf(4, ov + (f - 5.5f) * (o < nob ? 1.6f : 2.2f)));
    }
    if (want_v[who][k] < 28) side *= 0.3f;                 /* no room to pass in a corner */
    r->dodge += (clampf(side, -4.5f, 4.5f) - r->dodge) * fminf(1, 5 * dt);

    /* aim at a point ahead on the route; its own lane on the straights, the racing line in the bends */
    float tx, tz, th; race_point(r->at + 5.5f + c->speed * 0.42f, &tx, &tz, &th);
    float lane = r->lane * clampf((want_v[who][k] - 16) * 0.05f, 0, 1) + r->dodge;
    float lx = cosf(th), lz = -sinf(th);
    if (!open_road(tx + lx * lane, tz + lz * lane)) lane *= open_road(tx + lx * lane * 0.4f, tz + lz * lane * 0.4f) ? 0.4f : 0;
    tx += lx * lane; tz += lz * lane;
    float err = wrap(atan2f(tx - c->x, tz - c->z) - (c->speed > 5 ? c->h + c->beta * 0.6f : c->h));
    in->steer = clampf(err * 3.4f, -1, 1);

    /* a little faster when behind the player, a little slower in front, so it stays a race */
    float ease = who ? clampf((race.r[0].at - r->at) * 0.0012f, -0.10f, 0.05f) : 0;
    fast = fminf(fast * (1 + ease), slow);
    if (ease < 0 && fast > 30) fast = fminf(fast, 90 * (1 + 3.2f * ease));
    float over = c->speed - fast;
    in->throttle = over < -0.5f ? (fabsf(c->beta) > 0.35f ? 0.4f : 1) : over < 0.6f ? 0.45f : 0; in->brake = over > 1.4f ? clampf(over * 0.35f, 0, 1) : 0;
    in->nitro = who && EVENTS[race.event].level > 0 && fast > c->speed + 14 && c->speed > 14 && fabsf(err) < 0.06f && c->nitro > 0.25f && ease > -0.03f;

    /* wedged against something: back off, then try again */
    if (r->back > 0) { r->back -= dt; *in = (carinput_t){ .brake = 1, .steer = -in->steer }; if (r->back <= 0) r->stuck = 0; }
    else { r->stuck = c->speed < 1.8f && fast > 4 ? r->stuck + dt : fmaxf(0, r->stuck - dt); if (r->stuck > 1.1f) r->back = 1.1f; }
}

void race_autopilot(carinput_t *in) { if (race.state != RACE_OFF) { drive(0, 1 / 30.0f, NULL, 0); *in = race.r[0].in; } }

/* ---------------------------------------------------------------- the race */
void race_begin(int event, car_t *player, const carspec_t *spec)
{
    const event_t *e = &EVENTS[event]; race.event = event; build(e);
    static const float LANE[RACERS] = { -2.6f, 2.4f, -2.2f, 2.8f };
    for (int k = 0; k < RACERS; k++) {
        racer_t *r = &race.r[k]; *r = (racer_t){ .lane = k ? LANE[k] : 0, .place = k ? k : RACERS };
        if (k) {        /* each rival is good at something */
            float l = e->level, a = 0.05f * (k - 2);
            rival_spec[k - 1] = spec_mix(fmaxf(0, l - a), fmaxf(0, l + a), l, l, l); r->c = &rival[k - 1]; r->spec = &rival_spec[k - 1];
        } else { r->c = player; r->spec = spec; }
        int slot = k ? k - 1 : 3; float x, z, h;        /* the player starts at the back */
        r->at = race.line - 5 - 6.5f * (slot >> 1) - 1.5f * (slot & 1);
        race_point(r->at, &x, &z, &h); float side = slot & 1 ? -2.4f : 2.4f;
        car_reset(r->c, x + cosf(h) * side, z - sinf(h) * side, h);
        speeds(k);
    }
    race.state = RACE_GRID; race.clock = -4.2f; race.wrong_way = false; race.passed = 0;
}

void race_quit(void) { race.state = RACE_OFF; }

void race_step(float dt, const float (*ob)[2], int nob)
{
    if (race.state == RACE_OFF) return;
    race.clock += dt;
    if (race.state == RACE_GRID && race.clock >= 0) race.state = RACE_ON;
    for (int k = 0; k < RACERS; k++) {
        racer_t *r = &race.r[k]; locate(r);
        if (!r->finish && race.state != RACE_GRID && r->at >= race.end) r->finish = race.clock;
    }
    for (int k = 0; k < RACERS; k++) {
        racer_t *a = &race.r[k]; a->place = 1;
        for (int o = 0; o < RACERS; o++) {
            const racer_t *b = &race.r[o]; if (o == k) continue;
            bool ahead = b->finish && a->finish ? b->finish < a->finish || (b->finish == a->finish && o < k) : b->finish || a->finish ? b->finish > 0 : b->at > a->at;
            a->place += ahead;
        }
    }
    racer_t *p = &race.r[0];
    if (p->finish && race.state == RACE_ON) race.state = RACE_DONE;
    while (race.passed < race.ncheck && p->at >= race.check[race.passed].at) race.passed++;
    int k = clampf(p->at / PATH_STEP, 0, race.n - 1);
    race.wrong_way = race.state == RACE_ON && p->c->speed > 6 && cosf(p->c->h - race.h[k]) < -0.3f && fabsf(p->c->beta) < 1;
    for (int k = 1; k < RACERS; k++) {
        racer_t *r = &race.r[k]; drive(k, dt, ob, nob);
        if (race.state == RACE_GRID) continue;
        int n = dt * 60 + 0.5f;        /* half as often as the player's car: nobody can tell */ if (n < 1) n = 1;
        for (int s = 0; s < n; s++) { int g = city_ground(r->c->x, r->c->z); car_step(r->c, r->spec, &r->in, g == 2 ? .74f : 1, g ? .125f : 0, city_collide, dt / n); }
        /* badly lost, and out of the player's sight: put it back on the route */
        if (r->stuck > 0 || fabsf(r->off) > 16) {
            float dx = r->c->x - p->c->x, dz = r->c->z - p->c->z;
            static float lost[RACERS]; lost[k] += dt;
            if (lost[k] > 6 && dx * dx + dz * dz > 90 * 90) { float x, z, h, n = r->c->nitro; race_point(r->at, &x, &z, &h); car_reset(r->c, x, z, h); r->c->nitro = n; r->stuck = r->back = lost[k] = 0; }
        }
    }
    if (race.state != RACE_GRID) for (int a = 0; a < RACERS; a++) for (int b = a + 1; b < RACERS; b++) car_bump(race.r[a].c, race.r[a].spec, race.r[b].c, race.r[b].spec);
}
