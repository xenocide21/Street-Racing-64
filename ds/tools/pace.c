/* How quick each vehicle is round the city next to the first one: a robot drives them all, then the rivals' skill that gives the same time is looked up.
   cc -O2 -w -Isource -o /tmp/sim/pace tools/pace.c source/{play,streets,car,garage}.arm.c -lm; run it here, it writes source/pace.h */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "streets.h"
#include "play.h"
#include "garage.h"
#define HEAD 20
static float drive(int e, const carspec_t *s, float grip)
{
    car_t me = { 0 }; race_start(&me, e); for (int k = 0; k < NPCS; k++) npc[k].on = false; race.state = RACE; float t = 0, steer = 0;
    for (; t < 200 && race.state == RACE; t += 1 / 60.f) {
        const int q = fminf((race.at + 7 + me.speed * .45f) / STEP, race.n - 1); float h = atan2f(race.x[q] - me.x, race.z[q] - me.z) - me.h; while (h > 3.1416f) h -= 6.2832f; while (h < -3.1416f) h += 6.2832f;
        const int a = race.at / STEP; float l = 99; for (int k = a; k < a + 30 && k < race.n; k++) { const float b = race.bend[k] * .92f * grip, d = (k - a) * STEP; l = fminf(l, sqrtf(b * b + 2 * 7.0f * grip * grip * d)); }
        carinput_t in = { .steer = fmaxf(-1, fminf(1, h * 3)), .throttle = me.speed < l, .brake = me.speed > l + 2 };
        const ground_t g = city_surface(me.x, me.y, me.z); car_step(&me, s, &in, ground_grip(g.kind), &g, solid_collide, 1 / 60.f); race_step(&me, 1 / 60.f);
    }
    return race.time;
}
static float rival(int e, float skill)
{
    car_t me = { 0 }; race_start(&me, e); for (int k = 1; k < NPCS; k++) npc[k].on = false; npc[0].skill = skill; race.state = RACE; race.t = 0; const carspec_t s = { .mass = 1180 };
    me.x = me.z = 5000; for (int t = 0; t < 60 * 250 && !npc[0].time; t++) { race.time += 1 / 60.f; race.at = npc[0].at; npc_step(&me, &s, 1 / 60.f); } return npc[0].time;
}
int main(void)
{
    FILE *f = fopen("data/world.bin", "rb"); static uint32_t w[700000]; fread(w, 1, sizeof w, f); const uint32_t *h = w; const float *corner = (float *)h + HEAD;
    #define AT(s) ((void *)((char *)w + w[HEAD + 2 + (s)]))
    streets = (streets_t){ .x0 = corner[0], .z0 = corner[1], .nrect = h[5], .ncirc = h[6], .qw = h[7], .qh = h[8], .gw = h[9], .gh = h[10], .nx = h[11], .nz = h[12], .hw = h[13], .hh = h[14], .fine = .125f, .rect = AT(3), .circ = AT(4), .qstart = AT(5), .qlist = AT(6), .raised = AT(7), .xs = AT(8), .zs = (float *)AT(8) + h[11], .ht = AT(9), .top = AT(10) };
    const int E[3] = { 0, 3, 8 }; float skill_at[61], first = 0; FILE *o = fopen("source/pace.h", "w"); fprintf(o, "/* made by tools/pace.c: kilometres of each race */\nstatic const float KM[] = {"); for (int e = 0; e < EVENTS; e++) { race_lay(e); fprintf(o, " %.2ff,", (race.line - LINE_AT) * .001f); } fprintf(o, " };\n"); fclose(o);
    for (int k = 0; k < 61; k++) { skill_at[k] = 0; for (int e = 0; e < 3; e++) skill_at[k] += rival(E[e], .8f + k * .03f); }
    float base = 0;
    for (int v = 0; v < NUM_VEHICLES; v++) for (int lv = 0; lv < 4; lv++) {
        ride_t r = { 0 }; for (int k = 0; k < 8; k++) r.part[k] = lv; carspec_t s = ride_spec(v, &r); const int score = score_perf(&s), tier = tier_of(v, &s, 0); s.mu *= 1.1f; s.brake *= 1.07f; const float grip = sqrtf(s.mu / 1.276f); float t = 0; for (int e = 0; e < 3; e++) t += drive(E[e], &s, grip);
        if (!first) first = t; const float want = t / first * skill_at[6]; int k = 0; while (k < 59 && skill_at[k + 1] > want) k++; const float sk = .8f + .03f * (k + (skill_at[k] - want) / (skill_at[k] - skill_at[k + 1]));
        if (!base) base = sk; printf("%d %d %d %d %d %.1f %.4f %.4f %.4f\n", v, lv, score, tier, vehicle_class(v), t, sk / base, s.torque * s.redline / s.mass, s.mu);
    }
}
