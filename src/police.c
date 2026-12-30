#include <math.h>
#include <string.h>
#include "garage.h"
#include "police.h"
#include "race.h"
#include "roads.h"
#include "spots.h"
#include "streets.h"

#define PI 3.14159265f
#define G 9.81f
#ifndef COP_DAMAGE
#define COP_DAMAGE 2.0f         /* points for a hit at 2.7 m/s between two of a weight. tools/copsim.c says how many hits that makes */
#endif
#define COP_ONCE .34f           /* no single hit takes more than this share of a car's health */
police_t police;
static int cls = CLASS_STREET, tier = TIER_C, skill = SKILL_NORMAL;

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float wrap(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static float rnd(void) { police.seed = police.seed * 1664525u + 1013904223u; return (police.seed >> 8) * (1.0f / 16777216.0f); }

/* how fast one may go, m/s */
static float limit(void) { return streets.highway ? 54 : streets.airport ? 40 : streets.nx ? 28 : 30; }
/* the difficulties. most: cars in a chase; every: seconds until one more comes; sees: how far; guess: seconds for which they still know the way the player took once nobody
   sees it; cool: how fast the heat goes then; push: how hard they drive; stop: seconds to
   hold the player; haste: how much quicker they get when they fall behind; again: seconds until one that lost touch turns up somewhere else */
static const struct { uint8_t most; float every, sees, guess, cool, push, stop, haste, again; } LEVEL[NUM_SKILLS] = {
    { 3, 30, 95, 1, .050f, .88f, 4.5f, .35f, 9 }, { 4, 22, 115, 2, .040f, .98f, 3.4f, .55f, 6 }, { 5, 16, 135, 3, .033f, 1.05f, 2.8f, .8f, 4 }, { 5, 11, 155, 4, .027f, 1.12f, 2.3f, 1, 2 } };

/* ---------------------------------------------------------------- the hiding spots */
static float rests[MAX_SPOTS];
int police_spots(const spot_t **s)
{
    static const struct { const spot_t *s; int n; } ALL[] = { { CITY_SPOTS, sizeof CITY_SPOTS / sizeof *CITY_SPOTS }, { HILL_SPOTS, sizeof HILL_SPOTS / sizeof *HILL_SPOTS }, { AIR_SPOTS, sizeof AIR_SPOTS / sizeof *AIR_SPOTS } };
    const int k = streets.highway || streets.floors || streets.dirt || streets.rally ? -1 : streets.nx ? 0 : streets.airport ? 2 : 1; if (k < 0) { *s = NULL; return 0; }
    *s = ALL[k].s; return ALL[k].n;
}
float police_spot_rest(int k) { return rests[k]; }

/* ---------------------------------------------------------------- who sees whom */
/* along the line, at the height of the windows. In a world with a wall round its roads, the land beyond is only in the way where there is a good deal of it: across a bend one still sees */
bool police_line(float ax, float ay, float az, float bx, float by, float bz)
{
    const float dx = bx - ax, dz = bz - az, d = sqrtf(dx * dx + dz * dz); float solid = 0, nx, nz, in; const int n = d / 5 + 1;
    for (int k = 1; k < n; k++) {
        const float t = (float)k / n, x = ax + dx * t, z = az + dz * t, y = ay + (by - ay) * t; if (city_height(x, z) > y + 2.6f) return false;        /* over the top of a hill */
        if (!city_collide(x, y, z, .05f, &nx, &nz, &in)) continue;
        solid += streets.wall ? 5 : in > .6f ? 99 : 0; if (solid > 11) return false;          /* a lamp or a tree hides nobody */
    }
    return true;
}

/* ---------------------------------------------------------------- the player's trail: where it went and how fast, every 4 m. They follow it, so they get round everything the player got round */
enum { TRAIL = 256 }; static struct { float x, y, z, v; } trail[TRAIL]; static int trail_n; static int known;       /* how far along it anybody saw the player */
#define T(k) trail[(k) & (TRAIL - 1)]
static void trail_add(const car_t *p)
{
    if (trail_n) { const float dx = p->x - T(trail_n - 1).x, dz = p->z - T(trail_n - 1).z, d2 = dx * dx + dz * dz; if (d2 < 16) return; if (d2 > 60 * 60) trail_n = known = 0; }
    T(trail_n).x = p->x; T(trail_n).y = p->y; T(trail_n).z = p->z; T(trail_n).v = p->speed; trail_n++;
}
/* the place on the trail nearest to the car, among the last ones; -1: it is not near it */
static int trail_near(const car_t *c, float reach)
{
    int best = -1; float bd = reach * reach; const int from = trail_n > TRAIL - 8 ? trail_n - TRAIL + 8 : 0;
    for (int k = trail_n - 1; k >= from; k--) { const float dx = T(k).x - c->x, dz = T(k).z - c->z, d = dx * dx + dz * dz; if (d < bd && fabsf(T(k).y - c->y) < 4) { bd = d; best = k; } }
    return best;
}

/* ---------------------------------------------------------------- the streets, for whoever does not know where the player is */
#define CITY (streets.nx > 0)
#define JI(n) ((n) % streets.nx)
#define JJ(n) ((n) / streets.nx)
#define JX(n) streets.xs[JI(n)]
#define JZ(n) streets.zs[JJ(n)]
static float way_len(way_t w) { return CITY ? fabsf(JX(w.b) - JX(w.a)) + fabsf(JZ(w.b) - JZ(w.a)) : road_length(w.a); }
static void way_dir(int a, int b, float *dx, float *dz) { *dx = (JI(b) > JI(a)) - (JI(b) < JI(a)); *dz = (JJ(b) > JJ(a)) - (JJ(b) < JJ(a)); }
static int corner_other(int c, int from)       /* the ring road's corners join two streets: the one that does not come from there */
{
    const int across = JI(c) ? c - 1 : c + 1, down = JJ(c) ? c - streets.nx : c + streets.nx; return across == from ? down : across;
}
static bool way_corner(int n) { return city_corner(JI(n), JJ(n)); }
static void way_at(way_t w, float along, float *x, float *z, float *h)
{
    float fx, fz, px, pz;
    if (!CITY) {
        const float half = road_half(w.a), l = road_length(w.a), side = streets.highway ? (half > 7 ? 1.2f : 0) : half * .4f;
        road_at(w.a, w.b > 0 ? along : l - along, side * w.b, x, z, h); if (w.b < 0) *h = wrap(*h + PI); return;
    }
    const float l = way_len(w); way_dir(w.a, w.b, &fx, &fz); px = JX(w.a) + fx * along; pz = JZ(w.a) + fz * along;
    const bool in = way_corner(w.b) && along > l - CITY_R, out = way_corner(w.a) && along < CITY_R;
    if (in || out) {            /* round the corner: half of the bend belongs to each of its streets */
        const int c = in ? w.b : w.a; float dx, dz, ex, ez; if (in) { dx = fx; dz = fz; way_dir(c, corner_other(c, w.a), &ex, &ez); } else { way_dir(corner_other(c, w.b), c, &dx, &dz); ex = fx; ez = fz; }
        const float a = (in ? along - l + CITY_R : CITY_R + along) / CITY_R * PI * .25f, s = sinf(a), k = cosf(a);
        px = JX(c) - dx * CITY_R + ex * CITY_R + CITY_R * (dx * s - ex * k); pz = JZ(c) - dz * CITY_R + ez * CITY_R + CITY_R * (dz * s - ez * k); fx = dx * k + ex * s; fz = dz * k + ez * s;
    }
    const float side = (fx * fx > .5f ? city_half_z(JJ(w.a)) : city_half_x(JI(w.a))) > 9 ? 4.2f : 2.9f;
    *x = px - fz * side; *z = pz + fx * side; *h = atan2f(fx, fz);
}
/* where to turn at its end: towards a place, or anywhere */
static way_t way_next(way_t w, bool goal, float gx, float gz)
{
    way_t best = w; float bs = -1e9f;
    if (CITY) {
        static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }; const int i = JI(w.b), j = JJ(w.b); const float d0 = hypotf(gx - JX(w.b), gz - JZ(w.b));
        for (int k = 0; k < 4; k++) {
            const int e = i + D[k][0], f = j + D[k][1]; if (e < 0 || f < 0 || e >= streets.nx || f >= streets.nz) continue;
            const int n = f * streets.nx + e; if (n == w.a) continue;
            const float s = goal ? (d0 - hypotf(gx - JX(n), gz - JZ(n))) / way_len((way_t){ w.b, n }) + .3f * rnd() : rnd(); if (s > bs) { bs = s; best = (way_t){ w.b, n, 0 }; }
        }
        return best;
    }
    int a, b, out[8]; road_ends(w.a, &a, &b); const int node = w.b > 0 ? b : a, n = road_exits(node, w.a, out, 8); float x, z, h; way_at(w, way_len(w), &x, &z, &h); const float d0 = hypotf(gx - x, gz - z);
    for (int k = 0; k < n; k++) {
        if (road_closed(out[k])) continue; road_ends(out[k], &a, &b); const way_t q = { out[k], a == node ? 1 : -1, 0 }; const int end = a == node ? b : a; if (end == road_way_out()) continue;
        way_at(q, way_len(q), &x, &z, &h); const float s = goal ? (d0 - hypotf(gx - x, gz - z)) / way_len(q) + .3f * rnd() : rnd() + (streets.highway && road_half(out[k]) > 7); if (s > bs) { bs = s; best = q; }
    }
    if (bs < -1e8f) { best.along = 0; if (!road_oneway(w.a)) best.b = -w.b; }        /* a dead end */
    return best;
}
static void way_ahead(const cop_t *q, float by, float *x, float *z, float *h) { const float l = way_len(q->way), s = q->way.along + by; if (s < l) way_at(q->way, s, x, z, h); else way_at(q->next, fminf(s - l, way_len(q->next)), x, z, h); }

/* ---------------------------------------------------------------- the cars */
static void worn(cop_t *q)
{
    q->now = q->own; q->now.torque *= 1 + 1.1f * q->haste; q->now.drag *= 1 - .5f * q->haste; q->now.mu *= 1 + .16f * q->haste; q->daring = .15f + .45f * q->haste; const float left = clampf(q->hp / q->health, 0, 1); q->now.torque *= left < .5f ? .72f + .56f * left : 1; q->now.nose *= 1 - .17f * q->front; q->now.tail *= 1 - .17f * q->rear;
}
/* its vehicle goes by what the player drives, and so does how fast it is: a chase should be close in anything */
static void dress(cop_t *q, int k, const carspec_t *mine)
{
    static const uint8_t DRIVES[4] = { V_NORDEN, V_OUTLAW, V_VIGILANTE, V_RAIJIN }, TALL[4] = { V_RANCHER, V_RIDGEBACK, V_GIPFEL, V_GIPFEL };
    const int t = clampf(tier - TIER_C, 0, 3); q->veh = cls == CLASS_HEAVY || k % 3 == 2 ? TALL[t] : DRIVES[t]; q->own = level_spec(q->veh, .5f, 0); spec_size(&q->own, q->veh, 0, 0);
    const float push = LEVEL[skill].push, his = mine->torque * mine->redline / mine->mass, has = q->own.torque * q->own.redline / q->own.mass;
    q->own.torque *= clampf(his / has * push, .7f, 2); q->own.drag *= clampf(mine->drag / mine->mass * q->own.mass / q->own.drag / push, .5f, 1.3f); q->own.mu = clampf(mine->mu * (.90f + .08f * push), 1.1f, 2); q->own.brake = fmaxf(q->own.brake, mine->brake * .95f); q->own.nitro = 0;
    q->health = 55 + .032f * q->own.mass + 6 * t; q->hp = q->health; q->front = q->rear = 0; worn(q);
}
static bool chased(void) { return police.mode == POLICE_CHASE; }

/* on a road between so and so far away from the player, where the player does not see it come, and not where another one is */
static bool come_up(int k, const car_t *p, const carspec_t *mine, float lo, float hi, float apart)
{
    cop_t *q = &police.cop[k];
    for (int tries = 0; tries < 6; tries++) {
        way_t w;
        if (CITY) { const int a = (int)(rnd() * streets.nz) * streets.nx + (int)(rnd() * streets.nx); w = (way_t){ a, a, 0 }; const int d = rnd() * 4, i = JI(a) + (d == 0) - (d == 1), j = JJ(a) + (d == 2) - (d == 3); if (i < 0 || j < 0 || i >= streets.nx || j >= streets.nz) continue; w.b = j * streets.nx + i; }
        else { w.a = rnd() * road_count(); if (road_closed(w.a) || (streets.highway && road_half(w.a) < 7)) continue; w.b = road_oneway(w.a) || rnd() < .5f ? 1 : -1; }
        const float l = way_len(w); w.along = l * (.15f + .7f * rnd()); float x, z, h; way_at(w, w.along, &x, &z, &h);
        const float dx = x - p->x, dz = z - p->z, d = sqrtf(dx * dx + dz * dz); if (d < lo || d > hi) continue;
        const bool called = chased() && q->called; const float ahead = (dx * p->vx + dz * p->vz) / (d * fmaxf(p->speed, 1));
        if (called) {
            /* on the highway only on the player's side of it, behind it or waiting for it up ahead; elsewhere rather where the player is heading */
            if (streets.highway ? cosf(h - p->h) < .3f || fabsf(ahead) < .6f : ahead < -.3f && rnd() < .6f) continue;
            if (!CITY && !streets.highway && dx * sinf(h) + dz * cosf(h) > 0 && !road_oneway(w.a)) { w.b = -w.b; w.along = l - w.along; way_at(w, w.along, &x, &z, &h); }        /* already on the way here */
        }
        const float y = city_surface(x, ON_GROUND, z).y; float nx, nz, in; if (solid_collide(x, y, z, 2.6f, &nx, &nz, &in)) continue;
        bool free = d > 240 || !police_line(p->x, p->y + 1, p->z, x, y + 1, z) || (d > 170 && called); for (int o = 0; o < MAX_COPS && free; o++) if (o != k && police.cop[o].on && hypotf(police.cop[o].c.x - x, police.cop[o].c.z - z) < apart) free = false;
        if (!free) continue;
        const float side = q->side; *q = (cop_t){ .on = true, .called = called, .way = w, .look = .2f * rnd(), .lost = 99, .at = -1, .side = side ? side : k & 1 ? -1 : 1, .siren = called }; dress(q, k, mine);
        place_car_at(&q->c, x, y, z, h); const float v = called ? clampf(p->speed, 12, 45) : 11; q->c.vx = sinf(h) * v; q->c.vz = cosf(h) * v; q->c.speed = v; q->c.gear = v > 25 ? 3 : 2; q->next = way_next(w, called, p->x, p->z); return true;
    }
    return false;
}
/* called to the chase: with all it has, and the siren on */
static void call(int k) { cop_t *q = &police.cop[k]; q->called = q->siren = true; }

static void note_hit(float x, float y, float z, float power, int k) { if (police.hits < 4) police.hit[police.hits++] = (cop_hit_t){ x, y, z, power, k }; }
static void hurt(int k, float points, float px, float pz)
{
    cop_t *q = &police.cop[k]; if (q->out) return;
    points = fminf(points, q->health * COP_ONCE); q->hp -= points;
    const float dx = px - q->c.x, dz = pz - q->c.z, f = dx * sinf(q->c.h) + dz * cosf(q->c.h), part = 2.2f * points / q->health;
    if (f > .4f * q->now.nose) q->front = fminf(1, q->front + part); else if (f < -.4f * q->now.tail) q->rear = fminf(1, q->rear + part);
    worn(q); if (q->hp > 0) return;
    q->hp = 0; q->out = true; q->gone = 0; q->siren = false; q->sees = false; if (chased()) { police.down++; police.scan = SCAN_DOWN; }
}
/* the player's car against one of theirs: whoever brought the speed gives more than it takes */
static void clash(int k, car_t *p, const carspec_t *spec)
{
    cop_t *q = &police.cop[k]; car_t *c = &q->c; const float before = c->hit, ax = p->vx, az = p->vz, bx = c->vx, bz = c->vz; c->hit = 0; const float v = car_bump(p, spec, c, &q->now), hx = c->hx, hz = c->hz; c->hit = fmaxf(before, c->hit);
    if (v <= 0) return;
    q->touched = 3.5f; if (!chased() && v > 2.5f) police.heat = 1;                  /* that is no way to treat the police */
    if (v < 2.6f || q->seen > 0) return;
    float nx = c->x - p->x, nz = c->z - p->z; const float l = sqrtf(nx * nx + nz * nz) + 1e-4f; nx /= l; nz /= l;
    const float in = fmaxf(0, ax * nx + az * nz), on = fmaxf(0, -bx * nx - bz * nz), share = in / (in + on + .01f), weight = 2 * spec->mass / (spec->mass + q->own.mass);
    q->seen = .35f; hurt(k, COP_DAMAGE * powf(v - 1.7f, 1.25f) * weight * (.4f + .9f * share), hx, hz); note_hit(hx, c->y + .5f, hz, v, k);
}

/* ---------------------------------------------------------------- their drivers */
static float brakes(const cop_t *q, float v, float in) { return sqrtf(v * v + 2 * .62f * q->own.brake * G * fmaxf(in, 0)); }
static bool blocked(const car_t *c, float a, float far) { float nx, nz, d; for (float s = 2.5f; s <= far; s += 2) if (solid_collide(c->x + sinf(a) * s, c->y, c->z + cosf(a) * s, 1.1f, &nx, &nz, &d)) return true; return false; }
static float way_round(const car_t *c, float a, float far)
{
    static const float TURN[] = { 0, .4f, -.4f, .8f, -.8f, 1.3f, -1.3f }; far = clampf(far, 3, 12); for (int k = 0; k < 7; k++) if (!blocked(c, a + TURN[k], far)) return wrap(a + TURN[k]); return a;
}

/* the traffic: they pull out for what is in front, seeing it as late as somebody does who has eyes for the player only */
static const obstacle_t *road; static int nroad;
static float around(const car_t *c, float a, float sees)
{
    const float s = sinf(a), k = cosf(a); float near = 6 + c->speed * sees, by = 0;
    for (int o = 0; o < nroad; o++) {
        const float dx = road[o].x - c->x, dz = road[o].z - c->z, f = dx * s + dz * k, l = dx * k - dz * s; if (f < 1 || f > near || fabsf(l) > 2.7f) continue;
        near = f; by = (l > 0 ? -1 : 1) * atan2f(3.1f - fabsf(l) , f);
    }
    return by;
}

static void steer(cop_t *q, float tx, float tz, float fast, float dt)
{
    car_t *c = &q->c; carinput_t *in = &q->in; float a = atan2f(tx - c->x, tz - c->z); if (c->speed > 6) a += around(c, a, q->chasing ? .55f : 1.1f);
    const float to = c->speed < 22 ? way_round(c, a, hypotf(tx - c->x, tz - c->z)) : a, err = wrap(to - (c->speed > 5 ? c->h + c->beta * .6f : c->h));
    in->steer = clampf(err * 3, -1, 1); if (fabsf(err) > .35f) fast = fminf(fast, 12 + 5 / fabsf(err));
    const float over = c->speed - fast; in->throttle = over < -.5f ? (fabsf(c->beta) > .35f ? .4f : 1) : over < .6f ? .4f : 0; in->brake = over > 1.4f ? clampf(over * .3f, 0, 1) : 0;
    if (c->speed > 12) q->wedged = 0;
    if (q->back > 0) { q->back -= dt; *in = (carinput_t){ .brake = 1, .steer = (int)q->wedged % 3 == 2 ? 0 : -in->steer }; if (q->back <= 0) q->stuck = 0; }
    else if (c->wreck <= 0) { q->stuck = c->speed < 1.6f && fast > 4 ? q->stuck + dt : fmaxf(0, q->stuck - dt); if (q->stuck > .9f) { q->back = 1 + .4f * fminf(q->wedged, 4); q->wedged++; } }
}

/* along the player's trail, or straight at the player when nothing is in between */
static void chase(int k, const car_t *p, float dt)
{
    cop_t *q = &police.cop[k]; car_t *c = &q->c; const float dx = p->x - c->x, dz = p->z - c->z, d = sqrtf(dx * dx + dz * dz), sp = sinf(p->h), cp = cosf(p->h);
    if (q->at < 0 || q->at < trail_n - TRAIL + 8) q->at = trail_near(c, 40);
    while (q->at >= 0 && q->at < trail_n - 1) { const float ax = T(q->at).x - c->x, az = T(q->at).z - c->z, bx = T(q->at + 1).x - c->x, bz = T(q->at + 1).z - c->z; if (bx * bx + bz * bz > ax * ax + az * az) break; q->at++; }
    const bool straight = q->sees && d < (c->speed < 10 ? 18 : 34); const int behind = q->at < 0 ? 0 : trail_n - 1 - q->at;
    if (straight || q->at < 0 || behind < 3) {
        /* the first goes for the tail, the others come up beside the player and turn in, and one gets in front */
        const float lead = clampf(d / fmaxf(10, c->speed), 0, .7f), role = k % 3, along = p->speed < 6 ? 0 : role == 0 ? -1.2f : role == 1 ? 1.2f : 5, side = p->speed < 6 ? 0 : role == 0 ? .7f * q->side : (d > 7 ? 2.5f : .6f) * q->side;
        const float tx = p->x + p->vx * lead + sp * along + cp * side, tz = p->z + p->vz * lead + cp * along - sp * side; float fast = p->speed + clampf(d * .6f, 2, 14 + 10 * q->haste) * LEVEL[skill].push;
        if (p->speed < 5) fast = d < 7 ? 0 : clampf((d - 6) * 1.1f, 3, 24);                     /* it has stopped: box it in, do not run it over */
        steer(q, tx, tz, fast, dt); return;
    }
    const float ahead = 6 + c->speed * .42f; const int aim = q->at + (int)(ahead * .25f) + 1, i = aim < trail_n ? aim : trail_n - 1, j = i > q->at ? i - 1 : i; float tx = T(i).x, tz = T(i).z;
    { const float ux = T(i).x - T(j).x, uz = T(i).z - T(j).z, l = sqrtf(ux * ux + uz * uz) + .01f, off = k % 2 ? 1.3f * q->side : 0; if (j != i && behind > 8) { tx += uz / l * off; tz -= ux / l * off; } }         /* not all in one line */
    /* as fast as the player was there, or as the bend allows */
    float fast = 99; for (int s = 1; s < 22 && q->at + s < trail_n; s += 2) {
        const int e = q->at + s, a = e - 2 > q->at - 2 ? e - 2 : e, b = e + 2 < trail_n ? e + 2 : trail_n - 1, m = (a + b) / 2; float bend = .02f;
        if (a >= 0 && b - a > 2) bend = fabsf(wrap(atan2f(T(b).x - T(m).x, T(b).z - T(m).z) - atan2f(T(m).x - T(a).x, T(m).z - T(a).z))) / ((b - a) * 2);
        fast = fminf(fast, brakes(q, fmaxf(fmaxf(T(e).v * (1.06f + .12f * LEVEL[skill].push) + 10 * q->haste, 13), sqrtf(.62f * q->own.mu * G / fmaxf(bend, .004f)) * (1 + .6f * q->daring)), s * 4 - 5));
    }
    fast = fminf(fast, brakes(q, p->speed + 14 + 18 * q->haste, behind * 4 - 10));
    steer(q, tx, tz, fast, dt);
}

/* a patrol with nothing on minds the others on its lane, as the traffic does: it slows down for them, stops behind and waits until they move. Where the
   player stands it waits for as long as that takes, elsewhere it drives round after a while. How fast it may go, then */
static const car_t *patrol_minds;       /* the player, while such a patrol is driven */
static float queue(cop_t *q, float fast, float dt)
{
    const car_t *c = &q->c; const float far = 9 + c->speed * 1.1f + c->speed * c->speed * .1f; obstacle_t near[6]; int n = 0; bool mine = false, stands = false; float own = 99;
    for (int o = -1; o < nroad + MAX_COPS && n < 6; o++) {
        const cop_t *mate = o >= nroad ? &police.cop[o - nroad] : NULL; if (mate && (mate == q || !mate->on)) continue;
        const obstacle_t b = o < 0 ? (obstacle_t){ patrol_minds->x, patrol_minds->z, patrol_minds->vx, patrol_minds->vz, patrol_minds->h, .95f, 2.3f } : mate ? (obstacle_t){ mate->c.x, mate->c.z, mate->c.vx, mate->c.vz, mate->c.h, 1, 2.4f } : road[o];
        const float dx = b.x - c->x, dz = b.z - c->z; if (dx * dx + dz * dz > far * far || dx * sinf(c->h) + dz * cosf(c->h) < 1 || (o < 0 && fabsf(patrol_minds->y - c->y) > 3)) continue;
        near[n++] = b; if (o < 0) mine = true;
    }
    if (q->waits < 0) n = mine;
    if (n) for (float s = -4; s < far; s += 2.5f) {
        float x, z, h; way_ahead(q, s, &x, &z, &h);
        for (int o = 0; o < n; o++) {
            const obstacle_t *b = &near[o]; const float dx = b->x - x, dz = b->z - z, sh = sinf(h), ch = cosf(h), turned = fabsf(sinf(b->h - h)), wide = b->half + (b->len - b->half) * turned, len = b->len + (b->half - b->len) * turned;
            if (fabsf(dx * sh + dz * ch) > 1.3f || fabsf(dx * ch - dz * sh) > wide + (mine && !o ? 1.45f : 1.25f)) continue;
            const float along = fmaxf(0, b->vx * sh + b->vz * ch), may = along + sqrtf(7 * fmaxf(0, hypotf(b->x - c->x, b->z - c->z) - len - 4.5f)); if (may < own) { own = may; stands = true; }
        }
    }
    if (q->waits < 0) q->waits = fminf(0, q->waits + dt); else if (own < 1 && stands && c->speed < 1 && hypotf(patrol_minds->x - c->x, patrol_minds->z - c->z) > 45) { q->waits += dt; if (q->waits > 12) q->waits = -5; } else if (own > 3) q->waits = 0;
    return fminf(fast, own);
}

/* on patrol, or on the way to where the player was seen last */
static void cruise(cop_t *q, bool goal, float gx, float gz, float most, float dt)
{
    car_t *c = &q->c; float x, z, h; way_at(q->way, q->way.along, &x, &z, &h); const float fx = sinf(h), fz = cosf(h), off = (c->x - x) * fz - (c->z - z) * fx;
    q->way.along += clampf((c->x - x) * fx + (c->z - z) * fz, patrol_minds ? 0 : -4, 8);          if (q->way.along < 0) q->way.along = 0;         /* a patrol never goes back along it: that kept some going round in circles */
    if (fabsf(off) > 30 && q->back <= 0) { q->lost = 99; q->on = !goal ? false : q->on; }
    if (q->way.along >= way_len(q->way)) { const float over = q->way.along - way_len(q->way); q->way = q->next; q->way.along = over; q->next = way_next(q->way, goal, gx, gz); }
    if (patrol_minds && way_len(q->way) - q->way.along < 14) {         /* it cut the corner and is on the next street already. Waiting for the end of the last one it would go round and round there */
        float u, v; way_at(q->next, 0, &x, &z, &h); u = (c->x - x) * sinf(h) + (c->z - z) * cosf(h); v = (c->x - x) * cosf(h) - (c->z - z) * sinf(h);
        if (u > 1 && fabsf(v) < 6) { q->way = q->next; q->way.along = u; q->next = way_next(q->way, goal, gx, gz); }
    }
    const float l = way_len(q->way), left = l - q->way.along; float tx, tz, th, fast = most, ah, bh; way_ahead(q, 6 + c->speed * .5f, &tx, &tz, &th); tx -= cosf(th) * q->block; tz += sinf(th) * q->block;
    way_at(q->way, l, &x, &z, &ah); way_at(q->next, 0, &x, &z, &bh); const float turn = fabsf(wrap(bh - ah)); if (turn > .2f) fast = fminf(fast, brakes(q, 26 * (1 + q->daring) / (1 + 1.1f * turn), left - 9));
    if (CITY) { if (way_corner(q->way.b)) fast = fminf(fast, brakes(q, 25, left - CITY_R)); if (way_corner(q->way.a) && q->way.along < CITY_R) fast = fminf(fast, 25); if (way_corner(q->next.b) && way_len(q->next) < 90) fast = fminf(fast, 28); }
    else for (int k = 0; k < 4; k++) {
        const float s = (4 + c->speed * .7f) * k; way_t w = q->way; float a = w.along + s; if (a > way_len(w)) { a -= way_len(w); w = q->next; } a = clampf(a, 0, way_len(w));
        const float b = road_bend(w.a, w.b > 0 ? a : way_len(w) - a); if (b > .004f) fast = fminf(fast, brakes(q, sqrtf(.72f * q->own.mu * G / b) * (1 + .5f * q->daring), s - 3));
    }
    if (patrol_minds) {
        /* no faster than it can turn to where it is going: otherwise it circles round that place for ever */
        const float dx = tx - c->x, dz = tz - c->z, off_ = fabsf(wrap(atan2f(dx, dz) - c->h)); if (off_ > .3f) fast = fminf(fast, fmaxf(4, sqrtf(.55f * q->own.mu * G * hypotf(dx, dz) / (2 * sinf(fminf(off_, PI / 2))))));
        fast = queue(q, fast, dt); steer(q, tx, tz, fast, dt); if (fast < 1) { q->in.throttle = 0; q->in.brake = c->speed > 1; q->in.handbrake = c->speed <= 1; } return;
    }
    steer(q, tx, tz, fast, dt);
}

/* nobody sees it: no need for tires and springs, it only gets on along its streets */
static void rail(cop_t *q, bool goal, float gx, float gz, float fast, float dt)
{
    car_t *c = &q->c; if (!q->rail) { q->rail = true; q->back = q->stuck = q->wedged = 0; }
    q->way.along += fast * dt; const float l = way_len(q->way); if (q->way.along >= l) { const float over = q->way.along - l; q->way = q->next; q->way.along = over; q->next = way_next(q->way, goal, gx, gz); }
    float x, z, h; way_at(q->way, q->way.along, &x, &z, &h); place_car_at(c, x, city_surface(x, ON_GROUND, z).y, z, h);
    c->vx = sinf(h) * fast; c->vz = cosf(h) * fast; c->speed = fast; c->gear = fast > 25 ? 3 : 2;
}
/* onto the streets, after following the player over whatever it drove on */
static void find_way(cop_t *q, bool goal, float gx, float gz)
{
    const car_t *c = &q->c; q->chasing = false; q->at = -1; float bd = 1e9f;
    if (!CITY) { int r; float a; road_snap(c->x, c->z, &r, &a); float x, z, h; road_at(r, a, 0, &x, &z, &h); const bool on = road_oneway(r) || cosf(h - c->h) > 0; q->way = (way_t){ r, on ? 1 : -1, on ? a : road_length(r) - a }; }
    else for (int a = 0; a < streets.nx * streets.nz; a++) for (int s = 0; s < 2; s++) {
        const int b = s ? a + 1 : a + streets.nx; if (s ? JI(a) == streets.nx - 1 : JJ(a) == streets.nz - 1) continue; const float x = clampf(c->x, JX(a), JX(b)), z = clampf(c->z, JZ(a), JZ(b)), d = hypotf(x - c->x, z - c->z); if (d >= bd) continue;
        bd = d; const bool on = s ? sinf(c->h) > 0 : cosf(c->h) > 0; const float u = s ? x - JX(a) : z - JZ(a); q->way = on ? (way_t){ a, b, u } : (way_t){ b, a, way_len((way_t){ a, b }) - u };
    }
    q->next = way_next(q->way, goal, gx, gz);
}

/* ---------------------------------------------------------------- one frame */
void police_reset(void) { const unsigned seed = police.seed + 77; memset(&police, 0, sizeof police); police.seed = seed; police.spot = -1; police.rest = 15; trail_n = known = 0; memset(rests, 0, sizeof rests); }
void police_area(void)
{
    memset(rests, 0, sizeof rests); trail_n = known = 0; police.spot = -1; police.seen = false; police.hidden = 0; police.caught = 0; int n = 0;
    for (int k = 0; k < MAX_COPS; k++) { cop_t *q = &police.cop[k]; q->on = q->out = false; q->called = n < police.most; if (q->called) q->gone = COP_BACK - 2 - 2 * n++; }          /* they come after the player a moment later */
}
void police_enter(int c, int t, int s) { cls = c; tier = t; skill = s < 0 || s >= NUM_SKILLS ? SKILL_NORMAL : s; }

int police_near(void) { return police.mode == POLICE_CHASE && police.seen ? 0 : -1; }
int police_window(void)
{
    if (!chased()) return 0; float in = 99; for (int k = 0; k < police.most; k++) { const cop_t *q = &police.cop[k]; if (q->on && !q->out) return 0; in = fminf(in, COP_BACK - q->gone); } return ceilf(clampf(in, 1, 99));
}
int police_rep(void) { const int down = police.down < 12 ? police.down : 12; return 8 + 2 * police.most + clampf(police.time / 12, 0, 15) + 8 * down; }
int police_fine(int cash) { const int most = 1000 << (tier - TIER_C), f = clampf(cash * .08f, 50, most) + 25 * police.down * tier; return f < cash ? f / 10 * 10 : cash; }

static void look(int k, const car_t *p)
{
    cop_t *q = &police.cop[k]; const car_t *c = &q->c; const float dx = p->x - c->x, dz = p->z - c->z, d = sqrtf(dx * dx + dz * dz) + .01f, ahead = (dx * sinf(c->h) + dz * cosf(c->h)) / d;
    /* they see far in front and little behind them; somebody who waits quietly in a hiding spot they have to stumble over */
    float reach = LEVEL[skill].sees * (streets.highway ? 1.45f : 1) * (ahead > .2f ? 1 : ahead > -.4f ? .6f : .4f); if (police.spot >= 0 && !police.seen) reach = 9; else if (!chased() && police.answer <= 0) reach = fminf(reach, streets.highway ? 110 : 80); else if (!police.seen && p->speed < 2) reach *= .6f;
    q->sees = d < reach && fabsf(p->y - c->y) < 7 && police_line(c->x, c->y + 1, c->z, p->x, p->y + 1, p->z);
}

void police_step(car_t *p, const carspec_t *spec, const obstacle_t *ob, int nob, float dt)
{
    road = ob; nroad = nob;
    police.scan = SCAN_NONE; police.hits = 0; trail_add(p); const float before = police.heat; static float beats; const int was_turn = beats, turn = beats = fmodf(beats + beat, 9600); const bool fresh = turn != was_turn;        /* they look and think thirty times a second, however many pictures there are */
    const spot_t *spot; const int ns = police_spots(&spot); police.spot = -1;
    for (int k = 0; k < ns; k++) { rests[k] = fmaxf(0, rests[k] - dt); const float dx = p->x - spot[k].x, dz = p->z - spot[k].z; if (dx * dx + dz * dz < SPOT_R * SPOT_R && rests[k] <= 0 && fabsf(p->y - city_surface(spot[k].x, ON_GROUND, spot[k].z).y - spot[k].y) < 3) police.spot = k; }

    /* who is there: the patrols always, and in a chase as many as have been called, the nearest first */
    police.rest = fmaxf(0, police.rest - dt); int about = 0, called = 0;
    for (int k = 0; k < MAX_COPS; k++) called += police.cop[k].called;
    if (chased()) {
        const int due = 1 + police.time / LEVEL[skill].every, most = due < LEVEL[skill].most ? due : LEVEL[skill].most; if (most > police.most) { police.most = most; police.scan = SCAN_BACKUP; }
        if (called < police.most) {
            int best = -1; float bd = 1e9f; for (int k = 0; k < MAX_COPS; k++) { const cop_t *q = &police.cop[k]; if (q->called || q->out) continue; const float d = q->on ? hypotf(q->c.x - p->x, q->c.z - p->z) : 1e8f; if (d < bd) { bd = d; best = k; } }
            if (best >= 0) { call(best); if (bd > (streets.highway ? 380 : 260)) { police.cop[best].on = false; police.cop[best].gone = COP_BACK; } }          /* all too far off: one from nearer by */
        }
    }
    for (int k = 0; k < MAX_COPS; k++) {
        cop_t *q = &police.cop[k]; const float d = q->on ? hypotf(q->c.x - p->x, q->c.z - p->z) : 0; q->gone += dt;
        if (q->out && q->gone > COP_BACK && (d > 45 || q->gone > COP_BACK + 8)) q->on = q->out = false;
        if (q->on && !q->out) {        /* one that fell behind turns up elsewhere, where it is of use */
            if (chased() && q->called ? d > (streets.highway ? 380 : 260) || (q->wedged > 3 && !q->sees) : (k >= PATROLS && d > 90 && !q->sees) || (q->wedged > 5 && !q->sees)) { q->on = false; q->gone = COP_BACK - LEVEL[skill].again - (streets.highway ? 5 : 0); }
        }
        if (!q->on && (chased() && q->called ? q->gone > COP_BACK : k < PATROLS) && fresh && (turn + k) % 4 == 0) { if (chased() && q->called) come_up(k, p, spec, streets.highway ? 130 : 110, streets.highway ? 280 : 220, 18); else come_up(k, p, spec, 150, 1e9f, rnd() * 300); }
        about += q->on && !q->out && (!chased() || q->called);
    }
    /* what they see: one of them looks each frame */
    bool seen = false; float near = 1e9f;
    for (int k = 0; k < MAX_COPS; k++) {
        cop_t *q = &police.cop[k]; q->touched = fmaxf(0, q->touched - dt); q->seen = fmaxf(0, q->seen - dt); if (!q->on || q->out) { q->sees = false; continue; }
        if (fresh && turn % MAX_COPS == k) look(k, p);
        q->lost = q->sees ? 0 : q->lost + dt; near = fminf(near, hypotf(q->c.x - p->x, q->c.z - p->z)); seen |= q->lost < .5f;
    }
    /* the heat */
    if (!chased()) {
        const float over = p->speed - limit(); if (police.rest > 0) seen = false;
        if (seen && over > 0) police.heat += (.35f + over * .04f) * dt; else police.heat -= (seen ? .10f : .16f) * dt;
        if (seen && p->hit > 6) police.heat += 1.1f * dt;
        if (police.answer > 0) {        /* they look for a race: whoever sees the player now knows what it is up to */
            const float was_ = police.answer; police.answer -= dt; if ((int)(was_ / 3) != (int)(police.answer / 3)) known = trail_n;        /* news of where it is by now */
            police.heat = seen && p->speed > 8 ? police.heat + .7f * dt : fmaxf(police.heat, .4f);
            if (police.answer <= 0) { police.answer = 0; police.scan = SCAN_QUIET; for (int k = 0; k < MAX_COPS; k++) police.cop[k].answers = police.cop[k].siren = false; }
        }
        if (before < .3f && police.heat >= .3f && police.heat < 1 && police.answer <= 0) police.scan = SCAN_WARN;
        if (police.heat >= 1) { for (int k = 0; k < MAX_COPS; k++) police.cop[k].called = false;
            police.mode = POLICE_CHASE; police.time = police.hidden = police.caught = 0; police.most = 1; police.down = 0; police.scan = SCAN_CHASE; seen = true; known = trail_n; for (int k = 0; k < MAX_COPS; k++) if (police.cop[k].on && !police.cop[k].out && (police.cop[k].lost < 1.5f || police.cop[k].answers)) { call(k); if (police.cop[k].lost < 1.5f) police.cop[k].lost = 0; } int n = 0; for (int k = 0; k < MAX_COPS; k++) { n += police.cop[k].called; police.cop[k].answers = false; } police.most = n < 1 ? 1 : n; police.answer = 0; }
    } else {
        police.time += dt;
        /* a patrol the player runs into joins in, whether it is its turn or not */
        for (int k = 0; k < MAX_COPS; k++) if (police.cop[k].sees && !police.cop[k].called && called < LEVEL[skill].most) { call(k); if (++called > police.most) { police.most = called; police.scan = SCAN_BACKUP; } }
        if (seen) { if (police.hidden > 2.5f) police.scan = SCAN_FOUND; police.hidden = 0; police.heat = fminf(1, police.heat + 1.5f * dt); known = trail_n; }
        else {
            if (police.hidden < LEVEL[skill].guess) known = trail_n;
            if (police.hidden <= 1.2f && police.hidden + dt > 1.2f && about) police.scan = SCAN_LOST;
            police.hidden += dt; float cool = LEVEL[skill].cool * (police.spot >= 0 ? 7 : !about ? 1.6f : 1); if (police.hidden > .8f) police.heat -= cool * dt;
        }
        if (police.heat <= 0) { police.mode = POLICE_CALM; police.scan = SCAN_AWAY; if (police.spot >= 0) rests[police.spot] = SPOT_REST; police.rest = 30; police.caught = 0; for (int k = 0; k < MAX_COPS; k++) police.cop[k].siren = police.cop[k].called = false; }
        bool held = false; for (int k = 0; k < MAX_COPS; k++) { const cop_t *q = &police.cop[k]; if (q->on && !q->out && q->sees && q->c.wreck <= 0 && hypotf(q->c.x - p->x, q->c.z - p->z) < (p->wreck > 0 ? 14 : 9.5f)) held = true; }
        /* on its roof the player goes nowhere: with a police car there that is on its wheels itself, two out of three such crashes are the end of the chase */
        police.caught = held && p->wreck > 0 ? police.caught + dt / (LEVEL[skill].stop * (streets.highway ? .55f : .6f)) : held && p->speed < 3.2f ? police.caught + dt / LEVEL[skill].stop : fmaxf(0, police.caught - (p->calm > 0 ? .3f : .6f) * dt);
        if (police.caught >= 1) { police.mode = POLICE_CALM; police.scan = SCAN_CAUGHT; police.heat = police.caught = 0; police.rest = 45; for (int k = 0; k < MAX_COPS; k++) police.cop[k].siren = police.cop[k].called = false; }
    }
    police.heat = clampf(police.heat, 0, 1); police.seen = seen;

    /* and what they do. Those who do not have the player before them make for where it will be, as far as anybody can tell */
    static float was[MAX_COPS]; const int l = known > 0 ? known - 1 : 0; const float tx = trail_n ? T(l).x : p->x, tz = trail_n ? T(l).z : p->z; float gx = tx, gz = tz;
    if (l > 2) { const float x = tx - T(l - 2).x, z = tz - T(l - 2).z, far = (seen ? 3.5f * p->speed : chased() ? fminf(20 * police.hidden, 90) : 4 * p->speed) / (sqrtf(x * x + z * z) + .1f); gx += x * far; gz += z * far; }
    const float pace = chased() || police.answer > 0 ? streets.highway ? fmaxf(45, p->speed + 12) : streets.nx ? 34 : streets.airport ? 42 : 28 : limit() * (streets.highway ? .62f : .48f);
    for (int k = 0; k < MAX_COPS; k++) {
        cop_t *q = &police.cop[k]; if (!q->on) continue; car_t *c = &q->c;
        /* a wall or a car in the traffic that the player led it into, between the last frame and this one */
        if (c->hit > was[k] + .3f && c->hit > 5 && chased() && q->called && !q->out && (q->touched > 0 || hypotf(c->x - p->x, c->z - p->z) < 60)) { hurt(k, 1.7f * (c->hit - 4), c->hx, c->hz); note_hit(c->hx, c->y + .5f, c->hz, c->hit * .7f, k); }
        const float ex = c->x - p->x, ez = c->z - p->z, d = sqrtf(ex * ex + ez * ez); const bool hunts = chased() && q->called, comes = !chased() && q->answers; const float fast = hunts || comes ? pace : limit() * (streets.highway ? .62f : .48f);
        if (!q->out && !q->sees && d > (q->rail ? 150 : 175) && !(hunts && q->chasing && d < 240)) { if (q->chasing) find_way(q, hunts, gx, gz); rail(q, hunts || comes, gx, gz, chased() ? pace : fast, dt); was[k] = 0; continue; }
        if (q->rail) q->rail = false;
        const float haste = !hunts ? 0 : LEVEL[skill].haste * (streets.highway ? clampf((d - 10) / 40, 0, 1) * (1 - .5f * clampf((d - 140) / 80, 0, 1)) : clampf((d - 20) / 70, 0, 1)); q->haste += (haste - q->haste) * fminf(1, 2.5f * dt); if (fresh && (turn + k) % 8 == 0) worn(q);
        const bool think = fresh && (turn + k) & 1; const float dt2 = 2 * dt / beat;        /* its driver decides in every other frame: that is quick enough, and there can be five */
        if (think || q->out) q->in = (carinput_t){ 0 };
        if (q->out) { q->in.handbrake = true; if (c->speed < .05f && fabsf(c->r) < .02f && c->hit <= 0) { c->vx = c->vz = c->r = 0; was[k] = 0; continue; } }
        else if (think) {
            /* on the highway one that is in front of the player stays there and closes the door */
            const float front = p->speed > 14 ? (ex * p->vx + ez * p->vz) / p->speed : 0; q->block = 0;
            if (hunts && streets.highway && seen && front > 7 && !q->chasing && cosf(c->h - p->h) > .5f) {
                float x, z, h; way_at(q->way, q->way.along, &x, &z, &h); if (front < 60) q->block = clampf((x - p->x) * cosf(h) - (z - p->z) * sinf(h), -5, 5);
                cruise(q, true, gx, gz, fmaxf(12, p->speed + clampf((13 - front) * .5f, -16, 6)), dt2);
            }
            /* and one far behind there goes flat out along the road: in the player's trail it would slow down wherever the player did */
            else if (hunts && streets.highway && front < 0 && d > (q->chasing ? 75 : 55)) { if (q->chasing) find_way(q, true, gx, gz); cruise(q, true, gx, gz, seen ? p->speed + 10 + 16 * q->haste : pace, dt2); }
            /* after the player as far as anybody has seen where it went; then they look round there */
            else if (hunts && (q->sees || (q->at >= 0 && q->at < known + 3) || (q->at < 0 && seen && trail_near(c, 16) >= 0))) { q->chasing = true; chase(k, p, dt2); }
            else {
                if (q->chasing) find_way(q, true, gx, gz);
                const bool there = !seen && hypotf(gx - c->x, gz - c->z) < 50; patrol_minds = hunts || comes ? NULL : p; cruise(q, (hunts && !there) || comes, gx, gz, hunts && there ? 19 : fast, dt2); patrol_minds = NULL;
            }
        }
        int n = dt * 60 + .5f; if (n > 1 && d > 80) n = (n + 1) / 2; if (n < 1) n = 1;      /* less finely where nobody sees it */
        for (int s = 0; s < n; s++) { const ground_t g = city_surface(c->x, c->y, c->z); car_step(c, &q->now, &q->in, ground_grip(g.kind), &g, solid_collide, dt / n); }
        was[k] = c->hit; clash(k, p, spec); was[k] = fmaxf(was[k], c->hit);
        c->land = 0; c->lost = false;
    }
    for (int a = 0; a < MAX_COPS; a++) for (int b = a + 1; b < MAX_COPS; b++) if (police.cop[a].on && police.cop[b].on) { car_t *c = &police.cop[a].c, *d = &police.cop[b].c; const float x = c->hit, y = d->hit; car_bump(c, &police.cop[a].now, d, &police.cop[b].now); c->hit = x; d->hit = y; }        /* among themselves they only shove */
}

/* ---------------------------------------------------------------- street races */
#ifndef COPS_EAR                /* for tests: they hear of a race from farther off */
#define COPS_EAR 0
#endif
float police_ear(void) { if (COPS_EAR) return COPS_EAR; return streets.highway ? 650 : streets.nx ? 260 : 330; }
void police_grid(const car_t *p)
{
    police.rest = fmaxf(police.rest, .3f); police.heat = 0; police.answer = 0;
    for (int k = 0; k < MAX_COPS; k++) { cop_t *q = &police.cop[k]; q->answers = false; if (!chased()) q->siren = false; if (q->on && !chased() && hypotf(q->c.x - p->x, q->c.z - p->z) < 70) q->on = false; }
}
int police_alarm(const car_t *p, float ear)
{
    if (chased() || police.answer > 0) return 0;
    int n = 0; const int most = LEVEL[skill].most - 1;
    while (n < most) {
        int best = -1; float bd = ear; for (int k = 0; k < MAX_COPS; k++) { const cop_t *q = &police.cop[k]; const float d = hypotf(q->c.x - p->x, q->c.z - p->z); if (q->on && !q->out && !q->answers && d < bd) { bd = d; best = k; } }
        if (best < 0) break;
        police.cop[best].answers = police.cop[best].siren = true; n++;
    }
    if (n) { police.answer = 32; police.rest = 0; police.heat = fmaxf(police.heat, .4f); police.scan = SCAN_RACE; known = trail_n; }
    return n;
}
void police_among(car_t *c, const carspec_t *spec)
{
    for (int k = 0; k < MAX_COPS; k++) { cop_t *q = &police.cop[k]; if (!q->on || q->rail || fabsf(q->c.x - c->x) + fabsf(q->c.z - c->z) > 12) continue; const float hit = q->c.hit; car_bump(c, spec, &q->c, &q->now); q->c.hit = hit; }
}

/* the others, after the race. called: still has to cross the line; at is not used, gone: seconds since the race was over */
cop_t rover[RACERS - 1]; static float home_x, home_z;
void rovers_gone(void) { for (int k = 0; k < RACERS - 1; k++) rover[k].on = false; }
void rovers_go(void)
{
    rovers_gone(); const gate_t *line = race.ncheck ? &race.check[race.ncheck - 1] : NULL; if (line) { home_x = line->x; home_z = line->z; }
    for (int k = 1; k < race.nr; k++) {
        const racer_t *r = &race.r[k]; cop_t *q = &rover[k - 1];
        *q = (cop_t){ .on = true, .veh = r->veh, .c = *r->c, .own = *r->spec, .now = *r->spec, .daring = .3f, .at = -1, .block = (k - 2) * 1.1f, .called = line && !r->finish && r->at < race.end };
        find_way(q, q->called, home_x, home_z);
    }
}
void rovers_step(car_t *p, const carspec_t *spec, const obstacle_t *ob, int nob, float dt)
{
    static float beats; const int was_turn = beats, turn = beats = fmodf(beats + beat, 9600); const bool fresh = turn != was_turn; road = ob; nroad = nob;
    for (int k = 0; k < RACERS - 1; k++) {
        cop_t *q = &rover[k]; car_t *c = &q->c; if (!q->on) continue;
        const float d = hypotf(c->x - p->x, c->z - p->z); q->gone += dt; if (d > 240 || (d > 110 && !police_line(p->x, p->y + 1, p->z, c->x, c->y + 1, c->z))) { q->on = false; continue; }
        if (q->called && (hypotf(c->x - home_x, c->z - home_z) < 45 || q->gone > 20)) { q->called = false; q->next = way_next(q->way, false, 0, 0); }
        if (fresh && (turn + k) & 1) {
            q->in = (carinput_t){ 0 }; const float ease = clampf((q->gone - 5) * .15f, 0, 1); cruise(q, q->called, home_x, home_z, streets.highway ? 58 - 16 * ease : 38 - 12 * ease, 2 * dt / beat);
            if (!q->on) { q->on = true; find_way(q, q->called, home_x, home_z); }           /* off the road, but in sight */
        }
        int n = dt * 60 + .5f; if (n < 1) n = 1;
        for (int s = 0; s < n; s++) { const ground_t g = city_surface(c->x, c->y, c->z); car_step(c, &q->now, &q->in, ground_grip(g.kind), &g, solid_collide, dt / n); }
        c->land = 0; c->lost = false; car_bump(p, spec, c, &q->now); police_among(c, &q->now);
        for (int o = 0; o < k; o++) if (rover[o].on) car_bump(c, &q->now, &rover[o].c, &rover[o].now);
    }
}

#ifdef AUTOPILOT                /* for tests: drives the player's car, at the police while it sees one near (COPS_RAM), or away along the streets */
void police_robot(const car_t *p, const carspec_t *spec, bool ram, carinput_t *in, float dt)
{
    static cop_t d; static float look; look -= dt; d.c = *p; d.own = d.now = *spec; d.on = true; float x, z, h, best = 1e9f; const cop_t *q = NULL;
    way_at(d.way, d.way.along, &x, &z, &h);
    if ((d.way.a == d.way.b || hypotf(x - p->x, z - p->z) > 30) && look <= 0) {         /* finds itself on the streets */
        if (!CITY) { int r; float a; road_snap(p->x, p->z, &r, &a); road_at(r, a, 0, &x, &z, &h); const bool on = road_oneway(r) || cosf(h - p->h) > 0; d.way = (way_t){ r, on ? 1 : -1, on ? a : road_length(r) - a }; }
        else for (int a = 0; a < streets.nx * streets.nz; a++) for (int o = 0; o < 4; o++) {
            const int i = JI(a) + (o == 0) - (o == 1), j = JJ(a) + (o == 2) - (o == 3); if (i < 0 || j < 0 || i >= streets.nx || j >= streets.nz) continue;
            way_t w = { a, j * streets.nx + i, 0 }; float dx, dz; way_dir(a, w.b, &dx, &dz); w.along = clampf((p->x - JX(a)) * dx + (p->z - JZ(a)) * dz, 0, way_len(w));
            const float far = hypotf(JX(a) + dx * w.along - p->x, JZ(a) + dz * w.along - p->z) + 5 * (1 - sinf(p->h) * dx - cosf(p->h) * dz); if (far < best) { best = far; d.way = w; }
        }
        d.next = way_next(d.way, false, 0, 0); best = 1e9f; look = 2;
    }
    if (ram) for (int k = 0; k < MAX_COPS; k++) { const cop_t *o = &police.cop[k]; const float a = hypotf(o->c.x - p->x, o->c.z - p->z); if (o->on && !o->out && a < best) { best = a; q = o; } }
    if (q && best < 40 && police_line(p->x, p->y + 1, p->z, q->c.x, q->c.y + 1, q->c.z)) { const float lead = clampf(best / 18, 0, .8f); steer(&d, q->c.x + q->c.vx * lead, q->c.z + q->c.vz * lead, best < 9 && q->c.speed < 6 ? 14 : 27, dt); }
    else cruise(&d, false, 0, 0, 60, dt);
    *in = d.in;
}
#endif
