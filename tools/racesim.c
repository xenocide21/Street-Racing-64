/* Runs whole races on a PC, with a rival's brain in the player's seat, and prints how they go.
 *   cc -O2 -Isrc tools/racesim.c src/race.c src/streets.c src/track.c src/car.c src/garage.c src/tune.c -lm -o /tmp/racesim && /tmp/racesim assets/data/city.bin assets/data/track.bin */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "race.h"
#include "streets.h"
#include "tune.h"

static uint8_t *file; static uint32_t head[40];
static uint32_t u32(size_t o) { return file[o] << 24 | file[o + 1] << 16 | file[o + 2] << 8 | file[o + 3]; }
static float *floats(size_t o, int n) { uint32_t *v = malloc(n * 4); for (int k = 0; k < n; k++) v[k] = u32(o + k * 4); return (float *)v; }
static uint16_t *shorts(size_t o, int n) { uint16_t *v = malloc(n * 2); for (int k = 0; k < n; k++) v[k] = file[o + k * 2] << 8 | file[o + k * 2 + 1]; return v; }

static streets_t load(const char *name)
{
    streets_t plan, *s = &plan; FILE *f = fopen(name, "rb"); if (!f) exit(1);
    file = malloc(4 << 20); if (!fread(file, 1, 4 << 20, f)) exit(1); fclose(f);
    for (int k = 0; k < 40; k++) head[k] = u32(k * 4);
    const uint32_t *h = head, *off = head + 24;
    s->nrect = h[10]; s->ncirc = h[11]; s->qw = h[12]; s->qh = h[13]; s->gw = h[14]; s->gh = h[15]; s->nx = h[16]; s->nz = h[17]; s->hw = h[18]; s->hh = h[19]; s->ww = h[20]; s->wh = h[21];
    memcpy(&s->x0, &h[22], 4); memcpy(&s->z0, &h[23], 4);
    s->rect = floats(off[7], s->nrect * 4); s->circ = floats(off[8], s->ncirc * 3); s->qstart = shorts(off[9], s->qw * s->qh + 1);
    s->qlist = shorts(off[10], s->qstart[s->qw * s->qh]); s->raised = file + off[11]; s->xs = floats(off[12], s->nx + s->nz); s->zs = s->xs + s->nx;
    s->ht = (int16_t *)shorts(off[13], s->hw * s->hh); s->wall = s->ww ? (int8_t *)file + off[14] : NULL;
    return plan;
}

int main(int argc, char **argv)
{
    const streets_t city = load(argv[1]), track = load(argv[2]); argc--; argv++;
    int path = argc > 2 && atoi(argv[2]);
    for (int e = argc > 4 ? atoi(argv[4]) : 0; e < NUM_EVENTS; e++) for (int up = 0; up <= 3 && e != DUEL; up++) {
        streets = EVENTS[e].layout ? track : city;
        static car_t me; int v = argc > 3 ? atoi(argv[3]) : EVENTS[e].cls == CLASS_HEAVY ? V_PARCEL : EVENTS[e].need > 120 && e != 2 && EVENTS[e].veh[0] != V_TENSHI ? V_OUTLAW : V_TENSHI; if (!(EVENTS[e].cls & vehicle_class(v))) continue; carspec_t spec = level_spec(v, up / 3.0f, 0);
        /* PROFILE=n: with real parts of that level and that profile; 0 is the one that suits the race */
        if (getenv("PROFILE")) { ride_t r = { .own = 1, .profile = atoi(getenv("PROFILE")) }; for (int k = 0; k < NUM_PARTS; k++) r.part[k] = up; static const int SUITS[NUM_RACE_TYPES] = { P_SPRINT, P_CIRCUIT, P_DRAG, P_DRIFT, P_SPRINT }; spec = tuned_spec(v, &r, SUITS[EVENTS[e].type]); }
        race_begin(e, &me, &spec); int hits[RACERS] = { 0 }, backs[RACERS] = { 0 }; float worst[RACERS] = { 0 }, top[RACERS] = { 0 }, was[RACERS] = { 0 }; const float dt = 1 / 30.0f;
        if (path && !up) for (int k = 0; k < race.n; k++) printf("P %d %.1f %.1f\n", e, race.x[k], race.z[k]);
        for (float t = 0; t < 400; t += dt) {
            race_step(dt, NULL, 0); carinput_t in = { 0 }; race_autopilot(&in);
            if (race.state != RACE_GRID) for (int q = 0; q < 4; q++) { ground_t g = city_surface(me.x, me.z); car_step(&me, &spec, &in, city_ground(me.x, me.z) == 2 ? .74f : 1, &g, city_collide, dt / 4); }
            bool all = true;
            for (int k = 0; k < race.nr; k++) { racer_t *r = &race.r[k]; if (r->c->hit > 2 && was[k] <= 2) { hits[k]++; if (path) printf("H e%d up%d r%d at %.0f of %.0f off %.1f v %.0f hit %.1f\n", e, up, k, r->at, race.end, r->off, r->c->speed * 3.6f, r->c->hit); } was[k] = r->c->hit; if (r->back > 1.05f) backs[k]++; if (!r->finish) { all = false; worst[k] = fmaxf(worst[k], fabsf(r->off)); top[k] = fmaxf(top[k], r->c->speed * 3.6f); } }
            if (all) break;
        }
        if (!up) printf("%s: %.0f m, %d points, %d arrows\n", EVENTS[e].name, race.end - race.line, race.n, race.nturn);
        printf("  %s parts %d/3:%s", VEHICLES[v].model, up, EVENTS[e].type == RT_DRIFT ? " drift" : ""); if (EVENTS[e].type == RT_DRIFT) printf(" %.0f", race.score);
        for (int k = 0; k < race.nr; k++) printf("  %s %.1fs P%d top %.0f hits %d stuck %d off %.0f |", k ? "rival" : "YOU", race.r[k].finish, race.r[k].place, top[k], hits[k], backs[k], worst[k]);
        printf("\n");
    }
}
