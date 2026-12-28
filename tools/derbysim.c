/* Runs whole demolition derbies on a PC, with a rival's brain in the player's seat, and prints how they go.
 *   cc -O2 -Isrc tools/derbysim.c src/contest.c src/derby.c src/pits.c src/race.c src/streets.c src/track.c src/roads.c src/car.c src/garage.c src/tune.c src/chapters.c -lm -o /tmp/derbysim && /tmp/derbysim [rounds] [hard] [verbose] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "derby.h"
#include "derby_ring.h"
#include "streets.h"
#include "tune.h"

static uint8_t *file; static uint32_t head[40];
static uint32_t u32(size_t o) { return file[o] << 24 | file[o + 1] << 16 | file[o + 2] << 8 | file[o + 3]; }
static float *floats(size_t o, int n) { uint32_t *v = malloc(n * 4); for (int k = 0; k < n; k++) v[k] = u32(o + k * 4); return (float *)v; }
static uint16_t *shorts(size_t o, int n) { uint16_t *v = malloc(n * 2); for (int k = 0; k < n; k++) v[k] = file[o + k * 2] << 8 | file[o + k * 2 + 1]; return v; }

static streets_t load(const char *name)
{
    streets_t plan = { 0 }, *s = &plan; FILE *f = fopen(name, "rb"); if (!f) exit(1);
    file = malloc(4 << 20); if (!fread(file, 1, 4 << 20, f)) exit(1); fclose(f);
    for (int k = 0; k < 40; k++) head[k] = u32(k * 4);
    const uint32_t *h = head, *off = head + 24;
    s->nrect = h[10]; s->ncirc = h[11]; s->qw = h[12]; s->qh = h[13]; s->gw = h[14]; s->gh = h[15]; s->nx = h[16]; s->nz = h[17]; s->hw = h[18]; s->hh = h[19]; s->ww = h[20]; s->wh = h[21]; s->fine = STREETS_FINE(h);
    memcpy(&s->x0, &h[22], 4); memcpy(&s->z0, &h[23], 4);
    s->rect = floats(off[7], s->nrect * 4); s->circ = floats(off[8], s->ncirc * 3); s->qstart = shorts(off[9], s->qw * s->qh + 1);
    s->qlist = shorts(off[10], s->qstart[s->qw * s->qh]); s->raised = file + off[11]; s->xs = floats(off[12], s->nx + s->nz); s->zs = s->xs + s->nx;
    s->ht = (int16_t *)shorts(off[13], s->hw * s->hh); s->wall = s->ww ? (int8_t *)file + off[14] : NULL;
    return plan;
}

int main(int argc, char **argv)
{
    const int rounds = argc > 1 ? atoi(argv[1]) : 20, talk = argc > 3 ? atoi(argv[3]) : 0; const float hard = argc > 2 ? atof(argv[2]) : .5f, dt = 1 / 30.0f;
    if (getenv("SKILL")) race_skill = atoi(getenv("SKILL"));        /* the difficulty, 0 to 3: how hard they go at the player's seat */
    streets = load("assets/data/derby.bin"); streets.dirt = true;
    for (int cls = 1; cls <= 2; cls++) for (int tier = TIER_C; tier <= TIER_S; tier++) {
        float time = 0, longest = 0, shortest = 1e9f, first = 0, hits = 0, late = 0, wall_hits = 0, idle = 0, mine = 0, dealt[NUM_VEHICLES] = { 0 }, place[NUM_VEHICLES] = { 0 }; int cars[NUM_VEHICLES] = { 0 }, wins = 0;
        for (int r = 0; r < rounds; r++) {
            static car_t me; derby_event(&EVENTS[DUEL], cls, tier, hard); int v = 0, n = 0; for (int k = 0; k < NUM_VEHICLES; k++) if (vehicle_class(k) == cls && VEHICLES[k].tier == tier) n++;
            int pick = r % n; for (v = 0; v < NUM_VEHICLES; v++) if (vehicle_class(v) == cls && VEHICLES[v].tier == tier && !pick--) break;
            const carspec_t spec = race_rival_spec(v, tier, .3f, 0); race.r[0].veh = v; race_begin(DUEL, &me, &spec); race.r[0].veh = v; derby_dress(0, 0, 0, 1); float t = 0, out1 = 0;
            for (; t < 900 && derby.left > 1; t += dt) {
                race_step(dt, NULL, 0); carinput_t in = { 0 }; race_autopilot(&in); derby_drive_player(&in);
                if (race.state != RACE_GRID) for (int q = 0; q < 4; q++) { const ground_t g = city_surface(me.x, me.y, me.z); car_step(&me, &derby.car[0].now, &in, ground_grip(g.kind), &g, solid_collide, dt / 4); }
                for (int k = 0; k < derby.hits; k++) { if (derby.hit[k].b < 0) wall_hits++; else hits++; if (talk > 1) printf("  %.1f %s %s %.1f m/s\n", race.clock, derby.car[derby.hit[k].a].name, derby.hit[k].b < 0 ? "WALL" : derby.car[derby.hit[k].b].name, derby.hit[k].power); }
                if (talk > 2) for (int k = 0; k < DERBY_CARS; k++) { const derby_car_t *q = &derby.car[k]; if (!q->out && q->quiet > 12 && fmodf(race.clock, 1) < dt) printf("  %.0f %s quiet %.0f at %.1f %.1f h %.2f v %.1f gear %d hits %s at %.1f %.1f; back %.1f stuck %.1f in %.1f %.1f %.1f\n", race.clock, q->name, q->quiet, q->c->x, q->c->z, q->c->h, q->c->speed, q->c->gear, q->target < 0 ? "-" : derby.car[q->target].name, q->target < 0 ? 0 : derby.car[q->target].c->x, q->target < 0 ? 0 : derby.car[q->target].c->z, q->back, q->stuck, q->in.steer, q->in.throttle, q->in.brake); }
                if (!out1 && derby.nfell) out1 = race.clock;
                for (int k = 0; k < DERBY_CARS; k++) if (!derby.car[k].out && derby.car[k].c->speed < 1.5f && race.clock > 0) idle += dt / DERBY_CARS;
                for (int k = 0; k < DERBY_CARS; k++) { const car_t *c = derby.car[k].c; if (!(fabsf(c->x) < RING_HALF_X && fabsf(c->z - RING_Z) < RING_HALF_Z)) { printf("OUTSIDE %s %.1f %.1f\n", derby.car[k].name, c->x, c->z); return 1; } }
            }
            t = race.clock; time += t; first += out1; longest = fmaxf(longest, t); shortest = fminf(shortest, t); mine += derby.car[0].place; wins += derby.car[0].place == 1;
            for (int k = 0; k < DERBY_CARS; k++) { const derby_car_t *q = &derby.car[k]; late += q->late; cars[q->veh]++; place[q->veh] += q->place; dealt[q->veh] += q->dealt; }
            if (talk) { printf(" round %d: %.0f s\n", r, t); for (int k = 0; k < DERBY_CARS; k++) { const derby_car_t *q = &derby.car[k]; printf("   %d %-10s %-11s health %3.0f of %3.0f armor %2.0f%% out %5.1f%s dealt %3.0f kills %d\n", q->place, q->name, VEHICLES[q->veh].model, q->hp, q->t.health, q->t.armor * 100, q->out, q->late ? " LATE" : "", q->dealt, q->kills); } }
        }
        printf("%s %c: %3.0f s (%.0f to %.0f), first out %.0f s, %.0f hits, %.0f walls, %.2f late, standing %.0f%%; player %.1f, wins %d of %d |", cls == 1 ? "street" : "heavy ", " CBAS"[tier], time / rounds, shortest, longest, first / rounds, hits / rounds, wall_hits / rounds, late / rounds, 100 * idle / time, mine / rounds, wins, rounds);
        for (int v = 0; v < NUM_VEHICLES; v++) if (cars[v]) printf(" %s %.1f", VEHICLES[v].model, place[v] / cars[v]); printf("\n");
    }
}
