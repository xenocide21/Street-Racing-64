/* Runs every race on a PC, with a stand-in for the player that stays at the start: cc -O2 -Isource -o /tmp/sim/sim tools/sim.c source/play.arm.c source/streets.arm.c source/car.arm.c -lm -x c; run it in this folder */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "streets.h"
#include "play.h"
#define HEAD 20
int main(void)
{
    FILE *f = fopen("data/world.bin", "rb"); static uint32_t w[700000]; fread(w, 1, sizeof w, f); const uint32_t *h = w; const float *corner = (float *)h + HEAD;
    #define AT(s) ((void *)((char *)w + w[HEAD + 2 + (s)]))
    streets = (streets_t){ .x0 = corner[0], .z0 = corner[1], .nrect = h[5], .ncirc = h[6], .qw = h[7], .qh = h[8], .gw = h[9], .gh = h[10], .nx = h[11], .nz = h[12], .hw = h[13], .hh = h[14], .fine = .125f, .rect = AT(3), .circ = AT(4), .qstart = AT(5), .qlist = AT(6), .raised = AT(7), .xs = AT(8), .zs = (float *)AT(8) + h[11], .ht = AT(9), .top = AT(10) };
    npc_init(); for (int k = 0; k < 256; k++) race_dash[k] = 2.3f * k * k * .01f < 500 ? 2.3f * k * k * .01f : 500;
    for (int e = 0; e < EVENTS; e++) {
        car_t me = { 0 }; race_start(&me, e); int bad = 0, off = 0, inside = 0; float nx, nz, d, steepest = 0;
        for (int k = 0; k < race.n; k++) { const float y = city_height(race.x[k], race.z[k]); for (int s = -1; s < 2; s++) { const float o = s * (race.lim[k] < 24 ? 1.6f : 5); if (city_collide(race.x[k] + race.sz[k] * o, y, race.z[k] - race.sx[k] * o, 1.0f, &nx, &nz, &d)) { if (s) bad++; else off++; } } if (k) { const float a = race.sx[k] * race.sx[k - 1] + race.sz[k] * race.sz[k - 1]; if (a < steepest || k == 1) steepest = a; } }
        const float dt = 1 / 60.f; int t = 0, touch = 0; for (; t < 60 * 300; t++) {
            signal_time += dt; race_step(&me, dt); if (race.state == RACE) race.at = npc[1].at;         /* so that nobody is helped */
            npc_step(&me, &(carspec_t){ .mass = 1180 }, dt);
            for (int k = 0; k < RIVALS; k++) { const ground_t g = city_surface(npc[k].x, ON_GROUND, npc[k].z); if (g.kind) inside++; for (int q = k + 1; q < NPCS; q++) if (npc[q].on && !npc[q].loose) { const float a = npc[q].x - npc[k].x, b = npc[q].z - npc[k].z; if (fabsf(a * npc[k].sh + b * npc[k].ch) < 3.5f && fabsf(a * npc[k].ch - b * npc[k].sh) < 1.5f) touch++; } }
            if (npc[0].time > 0 && npc[1].time > 0 && npc[2].time > 0) break;
        }
        printf("%-21s %4d points, line %5.0f, lap %5.0f, %d turns; blocked: %d beside, %d on it; sharpest %.2f; times %.1f %.1f %.1f; off the road %.1f s, in each other %.1f s\n", EVENT[e].name, race.n, race.line, race.round, race.corners, bad, off, steepest, npc[0].time, npc[1].time, npc[2].time, inside * dt, touch * dt);
        race_quit();
    }
}
