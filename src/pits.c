#include <math.h>
#include <string.h>
#include "pits.h"

#define G 9.81f
#define PI 3.14159265f
#define TANK  262.0f            /* seconds a full tank lasts with the engine flat out, */
#define SET   150.0f            /* and a set of tires that works as hard as it can */
#define JACK  .7f               /* seconds until the car is up */

pits_t pits;
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float wrap(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static float ease(float a, float b, float t) { t = clampf((t - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }

float pit_box_x(int k) { return -410 - 30.0f * k; }
bool pit_in_lane(const car_t *c) { return c->x > PIT_FROM && c->x < PIT_TO && c->z < PIT_EDGE && c->z > PIT_BOXES - 6; }
/* little changes at first; bald tires are another matter */
float pit_grip(float t) { return t > .25f ? 1 - .15f * (1 - t) / .75f : .85f - .30f * (.25f - fmaxf(t, 0)) / .25f; }

static float done(int k) { return race_total(k) - race.line; }
int pits_laps_left(int k) { return EVENTS[race.event].laps - (int)clampf(done(k) / race.lap_len, 0, EVENTS[race.event].laps - 1); }
float pits_lasts(int k) { const pit_car_t *p = &pits.car[k]; return fminf(p->fuel / p->lap_fuel, fmaxf(0, p->tread - .12f) / p->lap_tread); }

/* what is left of the car: grip from its tires, weight in its tank, and an engine that coughs when that is dry: enough to limp round to the pits */
static void refit(int k)
{
    pit_car_t *p = &pits.car[k]; const carspec_t *f = p->full; p->now = *f;
    p->now.mu = f->mu * pit_grip(p->tread); p->now.mass = f->mass * (1 + .05f * p->fuel);
    if (p->fuel <= 0) { p->now.torque = f->torque * (.16f + .45f * clampf(1 - race.r[k].c->speed / 18, 0, 1)); p->now.nitro = 0; }
}

void pits_begin(void)
{
    static const float DARES[RACERS] = { .30f, .36f, .22f, .29f };
    pits = (pits_t){ .on = EVENTS[race.event].pits }; if (!pits.on) return;
    for (int k = 0; k < race.nr; k++) {
        pit_car_t *p = &pits.car[k]; *p = (pit_car_t){ .tread = 1, .fuel = 1, .at_fuel = 1, .at_tread = 1, .full = race.r[k].spec, .choice = DARES[k], .lap_fuel = .15f, .lap_tread = .15f };
#ifdef START_PITS       /* for tests: this much tread and fuel at the start */
        p->tread = p->fuel = p->at_tread = p->at_fuel = START_PITS;
#endif
        refit(k); race.r[k].spec = &p->now;
    }
}

void pits_lap(int k)
{
    pit_car_t *p = &pits.car[k]; const float f = p->at_fuel - p->fuel, t = p->at_tread - p->tread;
    if (f > .02f && t > .01f && race.r[k].full > 0) { const float how = race.r[k].full > 1 ? .5f : 1; p->lap_fuel += (f - p->lap_fuel) * how; p->lap_tread += (t - p->lap_tread) * how; }       /* a lap with a stop in it says nothing */
    p->at_fuel = p->fuel; p->at_tread = p->tread; p->asked = false;
}

/* in as much of a hurry as the race asks for */
static float crew_time(int k) { return k && !race.r[k].human ? PIT_TIRES * (1.12f - .12f * EVENTS[race.event].hard) : PIT_TIRES; }
static bool crew_done(int k) { const pit_car_t *p = &pits.car[k]; return !p->tires || p->t > JACK + crew_time(k); }
static bool in_box(int k)
{
    const car_t *c = race.r[k].c; if (k && !race.r[k].human) return fabsf(c->x - pit_box_x(k)) < 6 && c->z < PIT_LANE + 6 && c->z > PIT_BOXES - 4;        /* shoved aside on its way in: the crew comes to the car */
    return fabsf(c->x - pit_box_x(k)) < 4.5f && c->z < PIT_BOXES + 6.5f && c->z > PIT_BOXES - 4 && fabsf(wrap(c->h - PI / 2)) < .7f;
}

void pits_step(float dt)
{
    if (!pits.on || race.state == RACE_GRID) return;
    for (int k = 0; k < race.nr; k++) {
        racer_t *r = &race.r[k]; pit_car_t *p = &pits.car[k]; const car_t *c = r->c; if (r->remote) continue;
        /* the tires work in the turns, and suffer when they slide or spin; the engine drinks by the pedal */
        const float side = clampf(c->speed * fabsf(c->r) / (p->full->mu * 1.3f * G), 0, 1.1f), slide = c->speed > 3 ? clampf(c->slip, 0, 1) + clampf((fabsf(c->beta) - .12f) * 2, 0, 1) : c->slip * .5f;
        p->turned += (side - p->turned) * fminf(1, 3 * dt); p->work += (r->in.throttle * (c->nitro_on ? 1.8f : 1) - p->work) * fminf(1, 5 * dt);
        if (!r->finish && p->state != PIT_BOX) {
            p->tread = fmaxf(0, p->tread - dt / SET * (.12f + .06f * r->in.brake + .82f * side + 2.4f * slide) * clampf(c->speed / 12, slide > .2f ? .5f : 0, 1));
            p->fuel = fmaxf(0, p->fuel - dt / TANK * (.14f + .86f * r->in.throttle * (c->nitro_on ? 1.8f : 1)));
        }
        const float cruise = race.r[k].full > 0 ? race.lap_len * race.r[k].full / fmaxf(race.clock, 1) : 0;
        if (c->x > PIT_IN && c->x < PIT_OUT && c->z < PIT_EDGE + 3 && c->z > PIT_BOXES - 8 && cruise > 0) p->lost += fmaxf(0, cruise - c->speed) * dt;

        if (p->state == PIT_BOX) {
            p->t += dt; p->still += dt; if (p->t > JACK * .8f) p->fuel = fminf(1, p->fuel + dt / PIT_FILL);
            if (p->tires && p->t > JACK + crew_time(k) * .97f) p->tread = 1;
            bool go = crew_done(k) && p->fuel >= (k && !r->human ? p->need : 1);
            if (go && k) for (int o = 0; o < race.nr; o++) { const car_t *q = race.r[o].c; if (o != k && pit_in_lane(q) && q->speed > 2 && q->x > c->x - 16 && q->x < c->x + 4) go = false; }        /* somebody is coming down the lane */
            if (go) { p->state = PIT_LEAVING; p->at_fuel = p->at_tread = 0; }
        } else if (p->state != PIT_LEAVING && !r->finish && in_box(k) && c->speed < 1.2f) {
            p->state = PIT_BOX; p->t = 0; p->tires = p->tread < .92f; p->stops++; p->eager = false;
            /* what a rival takes on: enough for the rest of the race if that fits, and a little more */
            p->need = fminf(1, p->lap_fuel * (pits_laps_left(k) - 1) * 1.10f + .06f);
        } else if (p->state == PIT_LEAVING && !in_box(k) && !pit_in_lane(c)) p->state = PIT_RACING;
        refit(k);
    }
}

/* ---------------------------------------------------------------- a rival comes in */
/* does it have to stop this lap? Not if the race ends first */
static bool wants_in(int k, float to_line)
{
    const pit_car_t *p = &pits.car[k]; const int more = pits_laps_left(k) - 1; const float rest = to_line / race.lap_len; if (more < 1) return false;
    const float fuel = p->fuel - rest * p->lap_fuel, tread = p->tread - rest * p->lap_tread;
    if (fuel < p->lap_fuel * fminf(1, more) * 1.12f + .02f) return true;                 /* it would not come round again */
    if (fuel > p->lap_fuel * more * 1.05f && tread - p->lap_tread * more > .10f) return false;       /* it gets home like this */
    return more > 1 && tread - p->lap_tread < p->choice;
}

/* the way in, to its box and out again: how far down it is at x */
static float way(int k, float x)
{
    const float b = pit_box_x(k), on = -296;
    if (x < b - 17) return on + (PIT_LANE - on) * ease(PIT_IN, PIT_FROM, x);
    if (x < b - 3) return PIT_LANE + (PIT_BOXES - PIT_LANE) * ease(b - 17, b - 4, x);
    if (x < b + 20) return PIT_BOXES + (PIT_LANE - PIT_BOXES) * ease(b + 3, b + 18, x);
    return PIT_LANE + (on - PIT_LANE) * ease(PIT_TO, PIT_OUT, x);
}

bool pits_steer(int k, carinput_t *in, float *fast, float dt)
{
    pit_car_t *p = &pits.car[k]; racer_t *r = &race.r[k]; const car_t *c = r->c; if (!pits.on || r->finish || race.state == RACE_GRID) return false;
    const float brake = .55f * p->now.brake * G, to_line = race.lap_len - fmodf(fmaxf(0, done(k)), race.lap_len), to_limit = to_line - (PIT_OUT - PIT_FROM);
    if (p->state == PIT_RACING && !p->asked && to_line < 900 && to_line > 700) { p->asked = true; if (wants_in(k, to_line)) p->state = PIT_CALLED; }
    if (p->state == PIT_CALLED && to_line < 150) p->state = PIT_RACING;                 /* missed it */
    if (p->state == PIT_CALLED) *fast = fminf(*fast, sqrtf(PIT_LIMIT * PIT_LIMIT * .92f + 2 * brake * fmaxf(0, to_limit)));
    const bool straight_ = c->z > -345 && c->x > PIT_IN - 25 && c->x < PIT_OUT;
    if (p->state == PIT_CALLED && straight_) p->state = PIT_INLANE;
    if (p->state != PIT_INLANE && p->state != PIT_BOX && p->state != PIT_LEAVING) return false;
    if (p->state == PIT_BOX) { *in = (carinput_t){ .handbrake = true }; return true; }
    if (!straight_ || (c->x > PIT_FROM - 6 && c->x < PIT_TO && c->z > PIT_EDGE - 1)) { p->state = PIT_RACING; return false; }         /* on the wrong side of the wall: next time round */
    /* stuck: back off a little, and in the end leave it to the race, which knows how to get lost cars home */
    if (c->speed < .8f || r->back > 0) p->idle += dt; else if (c->speed > 6) p->idle = 0;
    if (p->idle > 12) { p->state = PIT_RACING; p->idle = r->back = 0; return false; }

    const float look = 5 + c->speed * .34f, b = pit_box_x(k); const bool stopping = p->state == PIT_INLANE;
    const float x = c->x + look, z = way(k, stopping && x > b + 1 ? b + 1 : x), err = wrap(atan2f(x - c->x, z - c->z) - (c->speed > 5 ? c->h + c->beta * .6f : c->h));
    if (r->back > 0) { r->back -= dt; *in = (carinput_t){ .brake = 1, .steer = clampf(-err * 2, -1, 1) }; return true; }
    float v = c->x < PIT_FROM ? sqrtf(PIT_LIMIT * PIT_LIMIT * .92f + 2 * brake * (PIT_FROM - c->x)) : c->x < PIT_TO ? PIT_LIMIT * .96f : 99;
    if (stopping) v = fminf(v, sqrtf(2 * 5.0f * fmaxf(0, b - c->x - .3f)));
    for (int o = 0; o < race.nr; o++) {         /* not into whoever is in front of it down the lane */
        const car_t *q = race.r[o].c; const float gap = q->x - c->x - 6; if (o != k && gap > -5 && gap < 30 && fabsf(q->z - way(k, q->x)) < 2.4f) v = fminf(v, q->speed + sqrtf(2 * 4 * fmaxf(0, gap)));
    }
    const float over = c->speed - v; *in = (carinput_t){ .steer = clampf(err * 3.4f, -1, 1), .throttle = over < -.5f ? 1 : over < .4f ? .35f : 0, .brake = over > .4f ? clampf(over * .4f, 0, 1) : 0 };
    if (stopping && b - c->x < 1.4f && b - c->x > -4) *in = (carinput_t){ .brake = c->speed > .8f, .handbrake = c->speed <= .8f };
    if (in->throttle > .9f && c->speed < .8f && p->idle > 1.2f) r->back = 1;
    if (stopping && c->x > b + 6.5f) p->state = PIT_LEAVING;            /* pushed past it: next time round */
    if (!stopping && c->x > PIT_TO + 12) { r->line = r->off; r->goal = r->off; }
    return true;
}

void pits_drive_player(carinput_t *in, bool gas)
{
    if (!pits.on || race.state == RACE_GRID) return;
    pit_car_t *p = &pits.car[0]; const car_t *c = race.r[0].c; race.r[0].in = *in; if (race.r[0].finish) return;
    if (p->state == PIT_BOX) {
        /* a fresh press of the gas once the car is down again: enough fuel, off we go */
        if (!gas) p->eager = true;
        if (gas && p->eager && crew_done(0)) { p->state = PIT_LEAVING; p->at_fuel = p->at_tread = 0; p->eager = false; return; }
        *in = (carinput_t){ .handbrake = true }; race.r[0].in = (carinput_t){ 0 }; return;
    }
    if (!pit_in_lane(c)) return;
    if (c->speed > PIT_LIMIT) { in->throttle = in->nitro = 0; in->brake = fmaxf(in->brake, clampf((c->speed - PIT_LIMIT) * .3f, 0, 1)); }
    else if (c->speed > PIT_LIMIT - 1.5f) { in->throttle = fminf(in->throttle, .4f); in->nitro = false; }
    /* off the gas on the way to its box, the car stops there by itself */
    const float left = pit_box_x(0) - c->x; const bool wants = p->state != PIT_LEAVING && !gas && (p->tread < .92f || p->fuel < .92f);
    if (wants && left > 0 && left < 40 && c->speed * c->speed > 2 * 7 * fmaxf(0, left - 1)) in->brake = fmaxf(in->brake, .8f);
    /* the crew waves it in: slow and nearly there is good enough */
    if (p->state != PIT_LEAVING && in_box(0) && c->speed < 9 && !(in->throttle > .1f && c->speed < 3)) { in->throttle = 0; in->brake = c->speed > .9f; in->handbrake = c->speed <= .9f; }
}
