#include <math.h>
#include <string.h>
#include "derby.h"
#include "derby_ring.h"
#include "streets.h"

#define PI 3.14159265f
derby_t derby;
static car_t body[DERBY_CARS - 1];

#ifndef DAMAGE
#define DAMAGE .24f            /* points for a hit at 2.7 m/s between two of a weight; tuned for derbies of two to three minutes */
#endif
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float wrap(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static float rnd(void) { derby.seed = derby.seed * 1664525u + 1013904223u; return (derby.seed >> 8) * (1.0f / 16777216.0f); }

/* ---------------------------------------------------------------- health and armor */
tough_t derby_tough(int v, const carspec_t *s, int kit, int wide, float frame)
{
    static const float KIND[NUM_KINDS] = { [KIND_CAR] = .06f, [KIND_LIGHT] = .10f, [KIND_MEDIUM] = .20f, [KIND_SUV] = .16f, [KIND_EXOTIC] = 0 };
    const vehicle_t *q = &VEHICLES[v]; tough_t t;
    /* weight is what keeps a car in one piece, so what the tuner took out of it is missing now */
    t.health = 45 + .045f * s->mass + 12 * (q->tier - TIER_C);
    t.armor = KIND[q->kind] + .02f * (q->tier - TIER_C) + .035f * kit + .015f * wide + .05f * frame;
    return t;
}

/* the car as it drives with what is left of it: shorter, and down on power once it has lost half its health */
static void worn(derby_car_t *q)
{
    q->now = q->own; const float left = clampf(q->hp / q->t.health, 0, 1);
    q->now.torque *= left < .5f ? .62f + .76f * left : 1; q->now.nose *= 1 - .17f * q->front; q->now.tail *= 1 - .17f * q->rear;
}

void derby_dress(int k, int kit, int wide, int suspension)
{
    derby_car_t *q = &derby.car[k]; const float left = q->hp / q->t.health;
    if (k) { spec_size(&q->own, q->veh, kit, wide); } else q->frame = suspension / (float)MAX_LEVEL;
    q->t = derby_tough(q->veh, &q->own, kit, wide, q->frame); q->hp = left * q->t.health; worn(q);
}

/* ---------------------------------------------------------------- the start */
void derby_event(event_t *e, int cls, int tier, float hard)
{
    *e = (event_t){ .name = "DEMOLITION DERBY", .rival = { "", "", "" }, .type = RT_DERBY, .cls = cls, .tier = tier, .hard = hard };
}

void derby_begin(const event_t *e, car_t *player, const carspec_t *spec, unsigned seed)
{
    static const char *const NAME[] = { "CRUSHER", "DIESEL DAN", "MAULER", "TINY", "RUSTY", "BIG SAL", "ANVIL", "HAMMER", "MOLLY", "SCRAP", "BULLDOG", "NITRO NAN", "DENT", "GRANNY", "SLEDGE", "PIT BULL" };
    derby = (derby_t){ .on = true, .mean = clampf((const float[NUM_SKILLS]){ .05f, .4f, .7f, 1 }[race_skill] + .4f * (e->hard - .5f), .05f, 1), .left = DERBY_CARS, .seed = seed * 2654435761u + 77 }; ring_use(true);
    int kinds[NUM_VEHICLES], n = 0; for (int v = 0; v < NUM_VEHICLES; v++) if (vehicle_class(v) == e->cls && VEHICLES[v].tier == e->tier) kinds[n++] = v;
    int from = rnd() * 16, first = rnd() * n;
    for (int k = 0; k < DERBY_CARS; k++) {
        derby_car_t *q = &derby.car[k]; const float a = 2 * PI * k / DERBY_CARS, x = -sinf(a) * (RING_HALF_X - 8), z = RING_Z + cosf(a) * (RING_HALF_Z - 7);
        q->c = k ? &body[k - 1] : player; q->last = q->target = -1; q->place = 1; q->name = k ? NAME[(from + k * 5) % 16] : "YOU"; q->think = .3f + rnd(); q->turn = rnd() < .5f ? 1 : -1;
        if (k) { q->veh = kinds[(first + k) % n]; q->own = race_rival_spec(q->veh, e->tier, e->hard, .05f * (rnd() * 3 - 1)); q->frame = e->hard; } else { q->own = *spec; q->veh = race.r[0].veh; }
        place_car(q->c, x, z, atan2f(-x, RING_Z - z)); q->c->nitro = 1;
        q->t = derby_tough(q->veh, &q->own, 0, 0, q->frame); q->hp = q->t.health; worn(q);
    }
}

/* ---------------------------------------------------------------- hits */
static void hurt(int k, float by, float points, float px, float pz)
{
    derby_car_t *q = &derby.car[k]; if (q->out) return;
    points *= 1 - q->t.armor; if (points > q->hp) points = q->hp;
    q->hp -= points; if (by >= 0) { derby.car[(int)by].dealt += points; q->last = by; }
    /* where it was hit is what gives way */
    const float dx = px - q->c->x, dz = pz - q->c->z, f = dx * sinf(q->c->h) + dz * cosf(q->c->h), l = dx * cosf(q->c->h) - dz * sinf(q->c->h), part = 2.6f * points / q->t.health;
    if (f > .5f * q->now.nose) q->front = fminf(1, q->front + part); else if (f < -.5f * q->now.tail) q->rear = fminf(1, q->rear + part);
    q->bent = clampf(q->bent + (l > 0 ? part : -part) * (fabsf(l) > .5f ? .8f : .3f), -1, 1);
    worn(q);
}

static void put_out(int k, bool late)
{
    derby_car_t *q = &derby.car[k]; if (q->out) return;
    q->out = fmaxf(race.clock, .01f); q->late = late; q->place = derby.left--; derby.fell[derby.nfell++] = k; if (late) q->hp = 0;
    if (!late && q->last >= 0) derby.car[q->last].kills++;
}

static void note_hit(float x, float y, float z, float power, int a, int b) { if (derby.hits < 6) derby.hit[derby.hits++] = (derby_hit_t){ x, y, z, power, a, b }; }

/* how open a car is where it was hit: the nose has the engine in it, the tail nothing it needs, and doors are thin */
static float open(const derby_car_t *q, float px, float pz)
{
    const float dx = px - q->c->x, dz = pz - q->c->z, f = dx * sinf(q->c->h) + dz * cosf(q->c->h);
    return f > .72f * q->now.nose ? .95f : f < -.72f * q->now.tail ? .65f : 1.4f;
}

static void clash(int a, int b)
{
    derby_car_t *p = &derby.car[a], *q = &derby.car[b]; car_t *c = p->c, *d = q->c; const float ha = c->hit, hb = d->hit, ax = c->vx, az = c->vz, bx = d->vx, bz = d->vz; c->hit = d->hit = 0;
    const float v = car_bump(c, &p->now, d, &q->now), px = c->hx, pz = c->hz; c->hit = fmaxf(ha, c->hit); d->hit = fmaxf(hb, d->hit);
    if (v < 2.2f || race.state == RACE_GRID) return;
    /* whoever brought the speed gives more than it takes */
    float nx = d->x - c->x, nz = d->z - c->z; { const float l = sqrtf(nx * nx + nz * nz) + 1e-4f; nx /= l; nz /= l; }
    const float in = fmaxf(0, ax * nx + az * nz), on = fmaxf(0, -bx * nx - bz * nz), share = in / (in + on + .01f), total = p->own.mass + q->own.mass, hard = DAMAGE * powf(v - 1.7f, 1.25f);
    const float pa = hard * 2 * q->own.mass / total * open(p, px, pz) * (1.3f - .75f * share), pb = hard * 2 * p->own.mass / total * open(q, px, pz) * (.55f + .75f * share);
    hurt(a, q->out ? -1 : b, pa * (q->out ? .35f : 1), px, pz); hurt(b, p->out ? -1 : a, pb * (p->out ? .35f : 1), px, pz);
    if (v > 3 && !q->out && !p->out) p->quiet = q->quiet = 0;
    note_hit(px, c->y + .5f, pz, v, a, b);
}

/* ---------------------------------------------------------------- the drivers */
static float room(float x, float z, float *nx, float *nz)        /* to the barriers, and the way back from them */
{
    float d; return solid_collide(x, 0, z, 40, nx, nz, &d) ? 40 - d : 40;
}

static void choose(int k)
{
    derby_car_t *q = &derby.car[k]; float best = -1e9f; int after = 0; q->target = -1;
    for (int o = 1; o < DERBY_CARS; o++) if (o != k && !derby.car[o].out && derby.car[o].target == 0) after++;
    const int most = derby.left < 4 ? derby.left : 1 + (int)(derby.mean * 2.2f + .4f);      /* so many go for the player at a time */
    for (int o = 0; o < DERBY_CARS; o++) {
        const derby_car_t *t = &derby.car[o]; if (o == k || t->out || (!o && k && after >= most)) continue;
        const float dx = q->c->x - t->c->x, dz = q->c->z - t->c->z, d = sqrtf(dx * dx + dz * dz) + .1f, face = (dx * sinf(t->c->h) + dz * cosf(t->c->h)) / d;
        const float behind = -(dx * sinf(q->c->h) + dz * cosf(q->c->h)) / d;            /* 1: straight ahead of this one */
        const float s = -.045f * d + .7f * (1 - t->hp / t->t.health) + .5f * (1 - face * face) + .45f * behind + (q->last == o ? .5f : 0) + .5f * rnd() + (o ? 0 : .5f * derby.mean - .2f) - (t->c->speed < 2 && d < 9 ? .6f : 0);
        if (s > best) { best = s; q->target = o; }
    }
}

static void drive(int k, float dt)
{
    derby_car_t *q = &derby.car[k]; const car_t *c = q->c; carinput_t *in = &q->in; *in = (carinput_t){ 0 };
    if (race.state == RACE_GRID) { in->throttle = race.clock > -1.2f ? .5f : 0; in->handbrake = true; return; }
    if (q->out) { in->handbrake = q->out > 0; return; }
    const float hunt = k ? .55f + .45f * derby.mean : .8f, sh = sinf(c->h), ch = cosf(c->h), u = c->vx * sh + c->vz * ch;
    q->think -= dt; if (q->think <= 0 || q->target < 0 || derby.car[q->target].out) { choose(k); q->think = 2.2f + 2 * rnd(); }
    float nx, nz; const float near = room(c->x, c->z, &nx, &nz);
    if (q->target < 0) { in->throttle = .5f; in->steer = q->turn; return; }          /* the last one: a lap of honor on the spot */
    const derby_car_t *t = &derby.car[q->target]; const car_t *e = t->c; float dx = e->x - c->x, dz = e->z - c->z; const float d = sqrtf(dx * dx + dz * dz) + .01f;

    /* wedged, or nose to nose without any speed: get away for the next run */
    if (q->back > 0) {
        q->back -= dt; float bx = sh, bz = ch; if (!q->tail) { bx = -sh; bz = -ch; }
        const float ahead = room(c->x + bx * 5, c->z + bz * 5, &nx, &nz); if (ahead < 1.5f && fabsf(u) > 1) { q->back = 0; q->stuck = 0; }
        if (q->tail) { in->throttle = 1; in->steer = q->turn * .6f; } else { in->brake = 1; in->steer = q->turn * .5f; }
        return;
    }
    const float rel = ((c->vx - e->vx) * dx + (c->vz - e->vz) * dz) / d;
    q->stuck = fabsf(u) < 1.6f ? q->stuck + dt : 0;
    if ((d < 6.5f && rel < 2.5f && q->stuck > .25f) || q->stuck > 1.0f) {
        const bool ahead = dx * sh + dz * ch > 0; q->tail = q->stuck > 1.0f ? c->gear == 0 : !ahead; q->back = .9f + .9f * rnd() + .5f * (1 - hunt); q->turn = -q->turn; q->stuck = 0; q->think = fminf(q->think, q->back + .2f); return;
    }

    /* going round after each other gets nobody anywhere: brake, and back across the middle */
    if (q->cross > 0) {
        q->cross -= dt; const float err = wrap(atan2f(-c->x * .8f + q->turn * 6, RING_Z - c->z) - c->h); in->steer = clampf(err * 2.6f, -1, 1);
        if (fabsf(err) > .5f && u > 7) in->brake = 1; else in->throttle = .9f; if (fabsf(err) < .3f && near > 9) q->cross = 0; return;
    }
    q->chase = c->speed > 7 && e->speed > 5 && fabsf(rel) < 3.5f && d < 26 ? q->chase + dt : fmaxf(0, q->chase - 2 * dt);
    if (q->chase > 1.1f + .5f * (1 - hunt)) { q->chase = 0; q->cross = 1.2f + 1.2f * rnd(); q->think = 0; }

    /* where it will be when this one gets there */
    const float lead = clampf(d / fmaxf(9, rel + 4), 0, 1.3f) * (.45f + .55f * hunt); dx += e->vx * lead; dz += e->vz * lead;
    float err = wrap(atan2f(dx, dz) - c->h);
    /* somebody else's wreck in the way */
    for (int o = 0; o < DERBY_CARS; o++) {
        if (o == k || o == q->target || !derby.car[o].out) continue; const car_t *w = derby.car[o].c; const float wx = w->x - c->x, wz = w->z - c->z, f = wx * sh + wz * ch, l = wx * ch - wz * sh;
        if (f > 1 && f < fminf(d, 8 + c->speed * .7f) && fabsf(l) < 2.8f) err += (l > 0 ? -1 : 1) * (.75f - f * .03f);
    }
    /* the target is behind: ram it with the tail, which can take it */
    if (fabsf(err) > 2.35f && d < 24 && near > 2.5f && u < 5) {
        const float off = wrap(err + PI); in->brake = u > .5f ? 1 : hunt; in->steer = clampf(-off * 2.6f, -1, 1); return;
    }
    /* the barriers: no use hitting those, unless somebody is in between */
    const float toward = -(c->vx * nx + c->vz * nz); float gas = 1;
    if (toward > 2 && near - 2 < toward * .75f && d > near) { const float want = wrap(atan2f(nx, nz) - c->h); err = clampf(want, -1.2f, 1.2f); if (near - 2 < toward * .45f) gas = -.8f; }
    in->steer = clampf(wrap(err - (c->speed > 5 ? c->beta * .5f : 0)) * 2.8f, -1, 1);
    if (fabsf(err) > 1.1f && c->speed > 9) gas = fminf(gas, -.5f); else if (fabsf(err) > .6f && c->speed > 12) gas = fminf(gas, .3f);
    /* the calmer ones do not hit as hard as they could, and nobody races about for nothing */
    const float most = d < 22 && fabsf(err) < .35f ? 12 + 13 * hunt : 10 + 5 * hunt; if (gas > 0) gas = clampf((most - c->speed) * .8f, 0, 1);
    in->throttle = fmaxf(gas, 0); in->brake = fmaxf(-gas, 0);
    in->nitro = gas > .8f && d > 9 && d < 32 && fabsf(err) < .10f && c->nitro > .4f && c->speed > 6 && hunt > .6f;
}

void derby_drive_player(carinput_t *in) { if (derby.on && derby.car[0].out) *in = (carinput_t){ .handbrake = true }; }
void derby_autopilot(carinput_t *in, float dt) { drive(0, dt); *in = derby.car[0].in; }

/* ---------------------------------------------------------------- a frame */
void derby_step(float dt)
{
    { car_t *c = derby.car[0].c; c->drift_score = c->drift_time = 0; c->lost = false; }        /* nobody counts drifts here */
    derby.hits = 0; if (race.state == RACE_GRID) { for (int k = 1; k < DERBY_CARS; k++) drive(k, dt); return; }
    for (int k = 1; k < DERBY_CARS; k++) {
        derby_car_t *q = &derby.car[k]; drive(k, dt); if (q->out && q->c->speed < .05f && fabsf(q->c->r) < .02f && q->c->hit <= 0) { q->c->vx = q->c->vz = q->c->r = 0; continue; }
        int n = dt * 60 + .5f; if (n < 1) n = 1;
        for (int s = 0; s < n; s++) { const ground_t g = city_surface(q->c->x, q->c->y, q->c->z); car_step(q->c, &q->now, &q->in, ground_grip(g.kind), &g, solid_collide, dt / n); }
    }
    /* into the barriers: a knock, not much of a loss */
    static float seen[DERBY_CARS];
    for (int k = 0; k < DERBY_CARS; k++) {
        car_t *c = derby.car[k].c; if (c->hit > seen[k] + .3f && c->hit > 6) { hurt(k, -1, .5f * (c->hit - 5), c->hx, c->hz); note_hit(c->hx, c->y + .5f, c->hz, c->hit * .7f, k, -1); }
    }
    for (int a = 0; a < DERBY_CARS; a++) for (int b = a + 1; b < DERBY_CARS; b++) clash(a, b);
    for (int k = 0; k < DERBY_CARS; k++) seen[k] = derby.car[k].c->hit;
    /* two that finish each other off: the one that did more goes on for another moment */
    for (int pass = 0; pass < DERBY_CARS; pass++) {
        int who = -1; for (int k = 0; k < DERBY_CARS; k++) { const derby_car_t *q = &derby.car[k]; if (!q->out && q->hp <= 0 && (who < 0 || q->dealt < derby.car[who].dealt)) who = k; }
        if (who < 0) break; if (derby.left == 1) { derby.car[who].hp = 1; break; } put_out(who, false);
    }
    for (int k = 0; k < DERBY_CARS; k++) { derby_car_t *q = &derby.car[k]; if (q->out || derby.left < 2) continue; q->quiet += dt; if (q->quiet > DERBY_LATE) put_out(k, true); }
    for (int k = 0; k < DERBY_CARS; k++) if (!derby.car[k].out) derby.car[k].place = derby.left > 1 ? derby.left : 1;
}
