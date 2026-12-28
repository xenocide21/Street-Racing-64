#include <math.h>
#include <string.h>
#include "contest.h"
#include "derby.h"
#include "streets.h"
#include "track.h"

#define CONES_EASE 1.25f        /* the best of the times to beat, against a perfect lap without cones */
contest_t contest;
static unsigned seed = 3;
static float rnd(void) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) * (1.0f / 16777216.0f); }
static float side(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }

static bool cone_at(float at, float off, float room)
{
    float x, z, h, nx, nz, d; race_point(at, &x, &z, &h); x += cosf(h) * off; z -= sinf(h) * off; const float y = city_surface(x, race_height(at), z).y;
    if (contest.ncone >= CONES || solid_collide(x, y, z, room, &nx, &nz, &d)) return false;
    contest.cone[contest.ncone++] = (cone_t){ .x = x, .y = y, .z = z }; return true;
}

/* gates to drive through, now left and now right of the middle where the road is straight, so that there is always something to steer round */
static void gates(void)
{
    int turn = 1;
    for (float at = race.line + 26; at < race.end - 14 && contest.ngate < GATES; at += 27) {
        const int k = at / PATH_STEP; const float bend = fabsf(side(race.h[k + 3 < race.n ? k + 3 : race.n - 1] - race.h[k > 3 ? k - 3 : 0]));
        const float want = bend < .30f ? turn * 2.2f : 0; const int was = contest.ncone; bool ok = false; float off = want;
        for (int q = 0; q < 3 && !ok; q++) { off = want * (1 - q * .5f); contest.ncone = was; ok = cone_at(at, off - GATE_HALF, .5f) && cone_at(at, off + GATE_HALF, .5f); }
        if (!ok) { contest.ncone = was; continue; }
        contest.gate[contest.ngate].at = at; contest.gate[contest.ngate++].off = off; if (want != 0) turn = -turn;
    }
}

/* along both sides of a rally course, closer together where it bends */
static void posts(const event_t *e)
{
    const float half = layout_half(e->layout, LAYOUTS[e->layout].part[0] - 1);
    for (float at = race.line; at < race.line + race.lap_len - 6;) {
        const int k = at / PATH_STEP; const float bend = fabsf(side(race.h[k + 3] - race.h[k > 3 ? k - 3 : 0])); cone_at(at, half, .6f); cone_at(at, -half, .6f); at += bend > .3f ? 9 : 14;
    }
}

float contest_lane(float at)
{
    float was = race.line, from = 0;
    for (int k = 0; k < contest.ngate; k++) {
        if (contest.gate[k].at > at) { float t = (at - was) / (contest.gate[k].at - was); t = t < 0 ? 0 : t; return from + (contest.gate[k].off - from) * t * t * (3 - 2 * t); }
        was = contest.gate[k].at; from = contest.gate[k].off;
    }
    return 0;
}

void contest_begin(const event_t *e)
{
    seed += 7919; edge_open(false); memset(&contest, 0, sizeof contest); contest.penalty_t = 99;
    if (e == &EVENTS[SPECIAL] && e->type == RT_SPEED) {         /* what the traps would show for a good car of the tier; the traffic takes some of it */
        const carspec_t ref = level_spec(race_vehicle(e->cls, e->tier, 1), e->tier == TIER_C ? .25f : e->tier == TIER_B ? .45f : .6f, 0); float sum; race_par(&ref, &sum);
        for (int k = 0; k < 3; k++) EVENTS[SPECIAL].target[k] = (int)(sum * (1 - .12f * k) / 10) * 10;
    }
    if (e->type == RT_CONES) {
        gates(); const carspec_t ref = level_spec(race_vehicle(e->cls, e->tier, 1), e->tier == TIER_C ? .25f : e->tier == TIER_B ? .45f : .6f, 0); const float par = race_par(&ref, NULL);
        for (int k = 0; k < 3; k++) EVENTS[race.event].target[k] = -100 * par * (CONES_EASE + .10f * k);
    }
    if (e->layout && LAYOUTS[e->layout].dirt) posts(e);
    race.limit = !streets.nx && !streets.highway && !streets.airport ? 220 : streets.nx ? 240 : streets.highway ? 380 : 320;
    if (e->type == RT_TEST) race.clock = -3.6f - 2.4f * rnd();          /* nobody knows when it turns green */
}

bool contest_waits(void) { return EVENTS[race.event].type == RT_TEST && (race.state == RACE_GRID || race.state == RACE_ON) && !contest.launched; }
void contest_launch(void)
{
    if (!contest_waits() || (race.state == RACE_GRID && race.clock < -3)) return;
    contest.launched = true; contest.react = race.clock; contest.foul = race.clock < 0;
    if (contest.foul) { contest.penalty = FOUL_COSTS; contest.penalty_t = 0; contest.why = "RED LIGHT"; race.state = RACE_ON; race.clock = 0; contest.react = 0; }
    contest.go = race.clock;
}

static void strip(const car_t *c, float at)
{
    const float t = race.clock - contest.go, d = at - race.line; if (!contest.launched || contest.t4 > 0) return;
    if (!contest.t60 && c->speed >= 26.82f) contest.t60 = t;
    if (!contest.t100 && c->speed >= 44.70f) contest.t100 = t;
    if (!contest.t8 && d >= 201) contest.t8 = t;
    if (d >= 402) { contest.t4 = t; contest.trap = c->speed; }
}

void contest_strip(const carspec_t *s, float *t60, float *t100, float *t8, float *t4, float *trap)
{
    const float dt = 1 / 90.0f; car_t c; carinput_t in = { .throttle = 1 }; float t = 0; car_reset(&c, 0, 0, 0); c.rpm = s->redline * .67f; *t60 = *t100 = *t8 = *t4 = *trap = 0;
    for (; t < 40 && c.z < 402; t += dt) { car_step(&c, s, &in, 1, NULL, NULL, dt); if (!*t60 && c.speed >= 26.82f) *t60 = t; if (!*t100 && c.speed >= 44.70f) *t100 = t; if (!*t8 && c.z >= 201) *t8 = t; }
    *t4 = t; *trap = c.speed;
}

static void costs(float seconds, const char *why) { contest.penalty += seconds; contest.penalty_t = 0; contest.why = why; }

static void cones(const event_t *e, float dt)
{
    const bool count = e->type == RT_CONES && race.state == RACE_ON;
    for (int k = 0; k < contest.ncone; k++) {
        cone_t *n = &contest.cone[k];
        if (n->down) {          /* it flies, tumbles, and lies where it came down */
            if (n->vy == 0 && n->vx == 0) continue;
            n->x += n->vx * dt; n->z += n->vz * dt; n->y += n->vy * dt; n->vy -= 14 * dt; n->spin += 9 * dt; const float g = city_surface(n->x, n->y + 1, n->z).y;
            if (n->y <= g) { n->y = g; if (n->vy < -2.5f) { n->vy *= -.35f; n->vx *= .5f; n->vz *= .5f; } else { n->vx = n->vy = n->vz = 0; } }
            continue;
        }
        for (int r = 0; r < race.nr; r++) {
            const car_t *c = race.r[r].c; const float dx = n->x - c->x, dz = n->z - c->z; if (dx * dx + dz * dz > 25 || fabsf(c->y - n->y) > 1.2f) continue;
            const carspec_t *q = race.r[r].spec; const float s = sinf(c->h), h = cosf(c->h), f = dx * s + dz * h, l = dx * h - dz * s;
            if (fabsf(l) > (q->half ? q->half : CAR_HALF) + .14f || f > (q->nose ? q->nose : CAR_LONG) + .14f || f < -(q->tail ? q->tail : CAR_LONG) - .14f) continue;
            n->down = true; n->vx = c->vx * .9f + h * l * 2; n->vz = c->vz * .9f - s * l * 2; n->vy = 2.5f + fabsf(c->speed) * .12f;
            if (!r && count) { contest.hits++; costs(CONE_COSTS, "CONE"); }
            break;
        }
    }
    const racer_t *p = &race.r[0];
    if (count) while (contest.next < contest.ngate && p->at >= contest.gate[contest.next].at) { if (fabsf(p->off - contest.gate[contest.next].off) > GATE_HALF + .5f) { contest.missed++; costs(GATE_COSTS, "MISSED A GATE"); } contest.next++; }
}

/* A road down the hill. Whoever hits what is beside it hard, where the ground falls away behind it, goes through */
static void edge(float dt)
{
    static float vx, vz; racer_t *p = &race.r[0]; car_t *c = p->c;
    if (contest.over) { contest.over_t += dt; if (contest.over_t > 2.6f && !p->finish) p->finish = race.clock; return; }
    if (race.state != RACE_ON) { vx = c->vx; vz = c->vz; return; }
    float nx, nz, d = 0; const float s = sinf(c->h) * 1.2f, k = cosf(c->h) * 1.2f;         /* its nose or its tail */
    if (city_collide(c->x + s, c->y, c->z + k, CAR_HALF + .2f, &nx, &nz, &d) || city_collide(c->x - s, c->y, c->z - k, CAR_HALF + .2f, &nx, &nz, &d)) {
        const float into = -(vx * nx + vz * nz), low = city_height(c->x - nx * 9, c->z - nz * 9);
        if (into > 6.5f && low < c->y - 1.3f) {
            contest.over = true; edge_open(true); c->vx = vx; c->vz = vz; c->x -= nx; c->z -= nz; c->air = .1f; c->wreck = c->calm = 0; car_wreck(c, 40, .8f); race.score = race.banked = race.chain = 0; c->drift_score = 0;
        }
    }
    vx = c->vx; vz = c->vz;
}

void contest_step(const event_t *e, float dt)
{
    contest.penalty_t += dt; racer_t *p = &race.r[0];
    if (contest.ncone) cones(e, dt);
    if (e->edge) edge(dt);
    if (e->type == RT_TEST) { strip(p->c, p->at); p->score = race.score = -100 * ((contest.launched ? race.clock - (contest.foul ? contest.go : 0) : race.clock) + contest.penalty); if (contest.t4 > 0) p->score = race.score = -100 * (contest.react + contest.t4 + contest.penalty); }
    if (e->type == RT_CONES) p->score = race.score = -100 * (fmaxf(0, p->finish ? p->finish : race.clock) + contest.penalty);
    if (race_timed(e)) p->score = race.score = floorf(race.score);
}

/* ---------------------------------------------------------------- making them up */
static float die(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (*s >> 8) * (1.0f / 16777216.0f); }
static const char *const NAMES[2][12] = { { "NOVA", "CIPHER", "RIOT", "LYNX", "MERCY", "TALON", "ROGUE", "ONYX JR", "HALO", "VANDAL", "PIXEL", "SABLE" }, { "GRAVEL", "MOTHER LODE", "TINY", "GRANITE", "BIG SUE", "CLUTCH", "RUST", "HANK", "MACK", "TOW", "BISON", "ANVIL" } };
static void names(event_t *e, int cls, unsigned *s) { const int from = die(s) * 12; for (int k = 0; k < 3; k++) e->rival[k] = NAMES[cls == CLASS_HEAVY][(from + k * 5) % 12]; }

/* a vehicle for a rival: of this class, with this drive, and from this tier or the one below, which parts can lift into it */
static int driven(int cls, int tier, int drive, unsigned *s)
{
    int list[NUM_VEHICLES], n = 0;
    for (int t = tier; t >= tier - 1 && t >= TIER_C && n < 1; t--) for (int v = 0; v < NUM_VEHICLES; v++) if (VEHICLES[v].tier == t && vehicle_class(v) == cls && vehicle_drive(v) & drive) list[n++] = v;
    return n ? list[(int)(die(s) * n) % n] : race_vehicle(cls, tier, die(s) * 5);
}

/* one of the usual races of this class and tier, of these types and at one of these venues */
static const event_t *usual(int cls, int tier, unsigned types, unsigned venues, unsigned *s)
{
    const event_t *pick = NULL; int n = 0;
    for (int e = 0; e < NUM_EVENTS; e++) if (e != DUEL && e != BOSS && EVENTS[e].cls == cls && EVENTS[e].tier == tier && types >> EVENTS[e].type & 1 && venues >> race_venue(e) & 1 && !EVENTS[e].dist && die(s) * ++n < 1) pick = &EVENTS[e];
    return pick;
}

bool special_make(int kind, int cls, int tier, unsigned seed_)
{
    unsigned s = seed_ * 2654435761u + 12345; event_t *e = &EVENTS[SPECIAL]; const event_t *u; event_t was = { .rival = { "", "", "" }, .cls = cls, .tier = tier, .hard = .6f }; const float luck = die(&s);
    switch (kind) {
    case SP_SHOWDOWN: {
        *e = was; e->name = "MIDNIGHT HIGHWAY SHOWDOWN"; e->type = RT_SPRINT; e->layout = LAYOUT_EXPRESS; e->traffic = 18; e->hard = .72f; names(e, CLASS_STREET, &s); const int from = die(&s) * 15;
        static const uint8_t B[] = { V_OUTLAW, V_N60, V_FRECCIA }, A[] = { V_RONIN, V_VIGILANTE, V_KOMET, V_COPPERHEAD, V_COMET };
        for (int k = 0; k < 3; k++) e->veh[k] = tier == TIER_B ? B[(from + k) % 3] : A[(from + k * 2) % 5];
        if (tier == TIER_S || luck < .125f) e->veh[(int)(die(&s) * 3) % 3] = V_IMPERATORE;         /* the one everybody has come for */
        return true; }
    case SP_SPEED: {
        static const uint8_t WHERE[] = { LAYOUT_BAY_RUN, LAYOUT_TUNNEL_RUN, LAYOUT_EXPRESS, LAYOUT_NORTHERN, LAYOUT_RUSH_HOUR };
        *e = was; e->type = RT_SPEED; e->name = "FASTEST ON THE EXPRESS WAY"; e->layout = WHERE[(int)(luck * sizeof WHERE)]; e->traffic = 18; names(e, cls, &s); return true; }
    case SP_STRIP: {
        u = usual(cls, tier, 1 << RT_DRAG, 1 << IN_CITY, &s); if (!u) return false; *e = *u; e->name = "QUARTER MILE TEST"; e->type = RT_TEST; e->dist = 0; names(e, cls, &s); e->rival[0] = "TRACK RECORD";
        const carspec_t ref = level_spec(race_vehicle(cls, tier, 1), tier == TIER_C ? .25f : tier == TIER_B ? .45f : .6f, 0); float a, b, c, t, v; contest_strip(&ref, &a, &b, &c, &t, &v);
        for (int k = 0; k < 3; k++) e->target[k] = -100 * (t * (1.01f + .05f * k) + .30f + .08f * k); return true; }
    case SP_CONES: {
        static const uint8_t WHERE[] = { LAYOUT_GROUND_FLOOR, LAYOUT_TICKET, LAYOUT_ROOFTOP, LAYOUT_HARBOUR, LAYOUT_SERPENT_STACKS, LAYOUT_FORKLIFT, LAYOUT_BALLET };
        *e = was; e->type = RT_CONES; e->name = "AUTOCROSS"; e->layout = WHERE[(int)(luck * sizeof WHERE)]; names(e, cls, &s); return true; }        /* the times to beat follow when the course stands: contest_begin */
    case SP_OUTRUN: *e = was; e->type = RT_OUTRUN; e->name = "OUTRUN"; names(e, cls, &s); e->rival[1] = e->rival[2] = ""; e->veh[0] = race_vehicle(cls, tier, die(&s) * 5); e->layout = streets.nx ? 0 : LAYOUT_WANDER; return true;
    case SP_DOWNHILL: {
        static const uint8_t DOWN[] = { LAYOUT_SHORE_RUN, LAYOUT_CANYON, LAYOUT_SHORE_RUN };         /* beside the others there is nowhere to fall */
        *e = was; e->type = RT_DRIFT; e->name = "DRIFT OR DIE"; e->edge = true; e->layout = DOWN[(int)(luck * sizeof DOWN)]; names(e, cls, &s);
        static const short PTS[5] = { 0, 1500, 1900, 2300, 2700 }; const float len = .8f;
        for (int k = 0; k < 3; k++) e->target[k] = (int)(PTS[tier] * len * (cls == CLASS_HEAVY ? .85f : 1) * (1 - .3f * k) / 50) * 50;
        return true; }
    case SP_RALLY: *e = was; e->type = RT_CIRCUIT; e->name = "DIRT RALLY"; e->layout = LAYOUT_BOWL + (int)(luck * 3); e->laps = 3; names(e, cls, &s); for (int k = 0; k < 3; k++) e->veh[k] = driven(cls, tier, cls == CLASS_HEAVY ? DRIVE_ANY : DRIVE_ALL, &s); e->hard = .55f; return true;
    case SP_DERBY: derby_event(e, cls, tier, .5f); e->name = "DEMOLITION DERBY"; return true;
    default: return false;
    }
}

void cup_plan(cup_plan_t *p, int cls, int tier, int cup, unsigned seed_, unsigned open)
{
    enum { SPR = 1 << RT_SPRINT, CIR = 1 << RT_CIRCUIT, DRG = 1 << RT_DRAG, DRF = 1 << RT_DRIFT };
    static const uint8_t RACES[CUP_CUPS] = { 3, 4, 5 }, KINDS[CUP_CUPS][CUP_RACES] = { { SPR, CIR, SPR | CIR }, { CIR, DRG, SPR, CIR }, { SPR, DRF, CIR, DRG, CIR } };
    unsigned s = seed_ * 2654435761u + 12345; event_t who = { 0 }; die(&s); names(&who, cls, &s); const int from = die(&s) * 5;
    *p = (cup_plan_t){ .cls = cls, .tier = tier, .cup = cup, .races = RACES[cup], .seed = seed_ };
    for (int k = 0; k < RACERS - 1; k++) { p->rival[k] = who.rival[k]; p->veh[k] = race_vehicle(cls, tier, from + k); }
    for (int r = 0; r < p->races; r++) {
        int n = 0; p->race[r] = -1;
        for (int e = 0; e < NUM_EVENTS; e++) {        /* any of those that fit has the same chance, but none is raced twice */
            if (e == DUEL || e == BOSS || EVENTS[e].cls != cls || EVENTS[e].tier != tier || !(KINDS[cup][r] >> EVENTS[e].type & 1)) continue;
            const venue_t at = race_venue(e); bool had = false; for (int q = 0; q < r; q++) had |= p->race[q] == e;
            if (!had && (at == AT_DRIFT || open >> at & 1) && die(&s) * ++n < 1) p->race[r] = e;
        }
        if (p->race[r] < 0) p->race[r] = race_set(cls, tier) * SET_RACES;       /* cannot happen: the city has some of each kind */
    }
}

void cup_race(const cup_plan_t *p, int round)
{
    static const float HARD[CUP_CUPS] = { .20f, .50f, .80f }; event_t *e = &EVENTS[SPECIAL]; *e = EVENTS[p->race[round]]; e->bonus = e->prize = e->rep = 0; e->hard = HARD[p->cup] + .05f * round;
    /* the scores to beat at a drift come best first, so somebody else is best there every time */
    const int first = e->type == RT_DRIFT ? (p->seed + round) % (RACERS - 1) : 0;
    for (int k = 0; k < RACERS - 1; k++) { e->rival[k] = p->rival[(first + k) % (RACERS - 1)]; e->veh[k] = p->veh[(first + k) % (RACERS - 1)]; }
}
