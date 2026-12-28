#include <libdragon.h>
#include <math.h>
#include <string.h>
#include "pits_show.h"
#include "pads.h"
#include "streets.h"
#include "hud.h"
#include "sound.h"

#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#define TEAM 5                  /* four at the wheels, one with the fuel */
static person_t folk[RACERS * (TEAM + 1)];
static float up[RACERS], gone[RACERS];          /* how high the car is, 0 to 1; seconds since it left */
static bool full[RACERS];
static float chance(void) { return (rand() & 1023) * (1 / 1024.0f); }
static float soft(float t) { t = CLAMP(t, 0, 1); return t * t * (3 - 2 * t); }

/* Called, or it ought to be: the crew looks at what is left, and at how long the race still is */
static bool due(void)
{
    const pit_car_t *p = &pits.car[0]; const float left = race_to_go(0) / race.lap_len;
    return race.state == RACE_ON && !race.r[0].finish && left > .25f && (p->fuel < fminf(PIT_LOW, p->lap_fuel * left * 1.02f) || (p->tread < PIT_WORN && left > 1.2f) || p->tread < .08f);
}
static bool in_there(void) { const car_t *c = race.r[0].c; return c->x > PIT_IN && c->x < PIT_TO && c->z < PIT_EDGE + 1 && c->z > PIT_BOXES - 6; }
static bool on_the_way(void) { return pits.car[0].state < PIT_BOX && in_there(); }

void pits_cars(drawcar_t *cars, int n)
{
    if (!pits.on) return;
    for (int k = 0; k < n && k < race.nr; k++) if (up[k] > 0) { cars[k].y += .17f * soft(up[k]); cars[k].tpitch = cars[k].troll = 0; }
}

/* one of the crew goes from where it waits to the car and back again: t is 0 at the wall and 1 at work. Those for the far wheels go round the car */
static void stand(person_t *p, int k, int who, float t, bool busy)
{
    static const float WAIT[TEAM] = { 4.2f, -3.6f, 2.6f, -2.2f, -5 };           /* along the box, */
    static const float AT[TEAM][2] = { { 1.30f, 1.42f }, { -1.30f, 1.42f }, { 1.30f, -1.42f }, { -1.30f, -1.42f }, { -2.15f, 1.30f } };        /* and at the car: ahead of its middle, and to its left, which is where the wall is */
    const car_t *c = race.r[k].c; const float s = sinf(c->h), o = cosf(c->h), f = AT[who][0], l = AT[who][1];
    const float x0 = pit_box_x(k) + WAIT[who], z0 = -326.1f, x1 = c->x + s * f + o * l, z1 = c->z + o * f - s * l; float x, z, face = 0;
    if (l > 0) { x = x0 + (x1 - x0) * t; z = z0 + (z1 - z0) * t; }
    else {
        const float end = f > 0 ? 3.1f : -3.1f, xm = c->x + s * end + o * .3f, zm = c->z + o * end - s * .3f, a = fminf(1, t * 1.7f), b = CLAMP((t - .59f) / .41f, 0, 1);
        x = x0 + (xm - x0) * a + (x1 - xm) * b; z = z0 + (zm - z0) * a + (z1 - zm) * b;
    }
    const float mx = x - p->x, mz = z - p->z; const bool moves = mx * mx + mz * mz > .0004f && t > 0 && t < 1;
    if (t >= 1) face = c->h + (who == TEAM - 1 ? 2.2f - 3.7f : l > 0 ? -1.5708f : 1.5708f); else face = moves ? atan2f(mx, mz) : 0;
    *p = (person_t){ x, city_height(x, z) + (moves ? .07f * fabsf(sinf(race.clock * 13 + who)) : 0), z, face, .lean = moves ? .16f : 0, .pose = who == TEAM - 1 ? 1 : t >= 1 && busy ? 0 : 3, .team = k };
    if (t >= 1 && busy) { p->x += .015f * sinf(race.clock * 71 + who * 2); p->lean = .03f * sinf(race.clock * 47 + who); }
}

void pits_effects(float dt)
{
    if (!pits.on) { render_crew(NULL, 0); return; }
    int n = 0; const car_t *me_ = race.r[0].c; static float zip[RACERS];
    for (int k = 0; k < race.nr; k++) {
        const pit_car_t *p = &pits.car[k]; const car_t *c = race.r[k].c; const bool in = p->state == PIT_BOX, tires = in && p->tires && p->t < .7f + PIT_TIRES;
        if (in) gone[k] = 0; else gone[k] += dt;
        const bool high = tires && p->t > .25f; up[k] = CLAMP(up[k] + (high ? 3 : -5) * dt, 0, 1);
        /* the crew stands at the wall while its car is on the track, too, but only where somebody can see it */
        const float dx = me_->x - pit_box_x(k), dz = me_->z - PIT_BOXES; if (dx * dx + dz * dz > 90 * 90) continue;
        const float there = in ? p->t / .65f : 1 - gone[k] / .9f;
        for (int w = 0; w < TEAM; w++) {
            const bool filler = w == TEAM - 1, job = in && (filler ? p->fuel < .999f : tires); person_t *q = &folk[n++]; q->z = q->z ? q->z : -326; static float t_[RACERS][TEAM];
            float to = job ? there : t_[k][w] - dt / .8f; t_[k][w] = CLAMP(to, 0, 1); stand(q, k, w, t_[k][w], job);
        }
        /* and one shows where to stop: the sign goes up as the car goes in */
        if (p->state == PIT_CALLED || p->state == PIT_INLANE || (!k && !in && (due() || on_the_way()))) folk[n++] = (person_t){ pit_box_x(k) + 5.6f, 0, PIT_BOXES + 1.2f, -1.5708f, .lean = .06f * sinf(race.clock * 6), .pose = 2, .team = k };
        if (tires && p->t > .6f && dx * dx + dz * dz < 60 * 60) {      /* the guns: two rounds, off and on */
            const float beat = fmodf(p->t, 1.3f); const bool now = beat < .55f; if (now && zip[k] <= 0) { zip[k] = .9f; if (!k) sound_play(SND_GUN); }
            if (now && chance() < 14 * dt) { const int w = rand() & 3; const float s = sinf(c->h), o = cosf(c->h), f = w & 1 ? 1.3f : -1.3f, l = w & 2 ? .98f : -.98f; fx_smoke(c->x + s * f + o * l, c->y + .4f, c->z + o * f - s * l, o * l * 2 + chance() - .5f, 1 + chance(), -s * l * 2 + chance() - .5f, .06f, .25f, RGBA32(255, 214, 120, 255)); }
        }
        zip[k] -= dt;
        if (!k) { const bool done = in && p->fuel >= 1; if (done && !full[0]) sound_play(SND_CHECK); full[0] = done; }
    }
    /* an engine without fuel coughs */
    if (pits.car[0].fuel <= 0 && race.r[0].in.throttle > .3f && chance() < 5 * dt) { const float s = sinf(me_->h), o = cosf(me_->h); fx_smoke(me_->x - s * 2.2f, me_->y + .3f, me_->z - o * 2.2f, me_->vx * .4f, .7f, me_->vz * .4f, .35f, .6f, RGBA32(60, 58, 66, 170)); }
    render_crew(folk, n);
}

int pits_holos(holo_t *h)
{
    if (!pits.on || race.r[0].finish || race.state != RACE_ON) return 0;
    const pit_car_t *p = &pits.car[0]; const car_t *c = race.r[0].c; int n = 0; const color_t t = TEAM_COLOR[0]; const bool in = on_the_way(); if (p->state >= PIT_BOX) return 0;
    if (due() && !in) h[n++] = (holo_t){ HOLO_ARROWS, ICON_CHEVRON, PIT_IN + 34, PIT_EDGE + 1.2f, 1.5708f, .left = true, .r = t.r, .g = t.g, .b = t.b };
    if ((due() || in) && c->x < pit_box_x(0) + 5) h[n++] = (holo_t){ HOLO_PLACE, ICON_WRENCH, pit_box_x(0), PIT_BOXES, .r = t.r, .g = t.g, .b = t.b };
    return n;
}

bool pits_aim(float *x, float *z)
{
    if (!pits.on || race.state != RACE_ON) return false;
    const car_t *c = race.r[0].c; if (in_there()) { const bool past = pits.car[0].state >= PIT_BOX || c->x > pit_box_x(0) + 5; *x = !past ? pit_box_x(0) : c->x < PIT_TO - 12 ? c->x + 24 : PIT_OUT + 12; *z = !past ? PIT_BOXES : c->x < PIT_TO - 12 ? PIT_LANE : -296; return true; }
    if (due() && c->z > -350 && c->x > PIT_IN - 75 && c->x < PIT_IN + 6) { *x = PIT_IN + 26; *z = -308; return true; }
    return false;
}

/* ---------------------------------------------------------------- on the screen */
static color_t shade(float left, float low) { return left > low + .2f ? RGBA32(90, 230, 110, 255) : left > low ? RGBA32(255, 196, 50, 255) : RGBA32(255, 70, 60, 255); }
static void gauge(float y, const char *name, float left, float low, bool blink)
{
    const bool dim = blink && fmodf(race.clock, .5f) > .3f; hud_flat(); hud_box(125, y - 7, 187, y + 1, RGBA32(8, 10, 24, 190)); if (left > 0 && !dim) hud_box(126, y - 6, 126 + fmaxf(1, 60 * left), y, shade(left, low));
    hud_box(126 + 60 * low, y - 7, 127 + 60 * low, y + 1, RGBA32(240, 246, 255, 150)); hud_text(F_SMALL, left < low ? S_RED : S_WHITE, ALIGN_LEFT, 90, y, name);
}

void pits_info(void)
{
    const pit_car_t *p = &pits.car[0]; const car_t *c = race.r[0].c; char b[64]; if (race.r[0].finish) return;
    gauge(209, "TIRES", p->tread, PIT_WORN, p->tread < .15f); gauge(220, "FUEL", p->fuel, PIT_LOW, p->fuel < .12f);

    /* what the crew has to say stands under the board */
    const char *what = NULL; int style = S_GOLD; static float told = -9; static bool was; const bool now = due(), in = on_the_way();
    if (now && !was) { sound_play(SND_NO); told = race.clock; }
    was = now; if (race.clock < told) told = -9;
    if (p->state == PIT_BOX) {
        const bool tires = p->tires && p->t < .7f + PIT_TIRES; sprintf(b, "FUEL %d%%", (int)(p->fuel * 100)); hud_text(F_HEAD, p->fuel < 1 ? S_WHITE : S_GREEN, ALIGN_LEFT, 18, 106, b);
        if (tires) { sprintf(b, "NEW TIRES: %.1f", fmaxf(0, .7f + PIT_TIRES - p->t)); what = b; } else { what = p->fuel < 1 ? pads_text("A: GO NOW", true) : "GO! GO! GO!"; style = S_GREEN; }
    } else if (in && c->x < pit_box_x(0) + 5) what = pit_in_lane(c) ? pit_box_x(0) - c->x < 45 ? "LET GO OF THE GAS" : "STOP AT THE GOLD LIGHT" : "PIT LANE: 80 KM/H";
    else if (in) { what = c->x > pit_box_x(0) + 5 && !p->stops ? "TOO FAR: BACK UP" : "OUT YOU GO"; style = p->state == PIT_LEAVING || p->stops ? S_GREEN : S_GOLD; }
    else if (p->state == PIT_LEAVING) { what = "OUT YOU GO"; style = S_GREEN; }
    else if (p->fuel <= 0) { what = "OUT OF FUEL! LIMP TO THE PITS"; style = S_RED; }
    else if (now) { const bool dry = p->fuel < PIT_LOW, bald = p->tread < PIT_WORN; what = p->tread < .1f ? "BALD TIRES! PIT NOW" : dry && bald ? "PIT THIS LAP: TIRES AND FUEL" : dry ? "PIT THIS LAP: LOW ON FUEL" : "PIT THIS LAP: TIRES ARE WORN"; style = p->tread < .1f || p->fuel < .08f ? S_RED : S_GOLD; }
    else if (race.state == RACE_ON && race.clock > 2 && race.clock < 9) { what = "WATCH YOUR TIRES AND YOUR FUEL"; style = S_WHITE; }
    else if (pits.over) { what = "CHECKERED FLAG: FINISH THE LAP"; style = S_WHITE; }
    else if (race.clock - told < 0) told = -9;
    if (what) hud_text(F_SMALL, style, ALIGN_LEFT, 18, 92, what);
}
