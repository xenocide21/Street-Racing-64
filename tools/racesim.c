/* Runs whole races on a PC, with a rival's brain in the player's seat, and prints how they go.
 *   cc -O2 -Isrc tools/racesim.c src/contest.c src/derby.c src/race.c src/streets.c src/track.c src/roads.c src/car.c src/garage.c src/tune.c src/chapters.c -lm -o /tmp/racesim && /tmp/racesim assets/data/city.bin assets/data/track.bin assets/data/hills.bin assets/data/highway.bin assets/data/airport.bin assets/data/drift.bin */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "chapters.h"
#include "race.h"
#include "roads.h"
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
    s->nrect = h[10]; s->ncirc = h[11]; s->qw = h[12]; s->qh = h[13]; s->gw = h[14]; s->gh = h[15]; s->nx = h[16]; s->nz = h[17]; s->hw = h[18]; s->hh = h[19]; s->ww = h[20]; s->wh = h[21]; s->fine = STREETS_FINE(h);
    memcpy(&s->x0, &h[22], 4); memcpy(&s->z0, &h[23], 4);
    s->rect = floats(off[7], s->nrect * 4); s->circ = floats(off[8], s->ncirc * 3); s->qstart = shorts(off[9], s->qw * s->qh + 1);
    s->qlist = shorts(off[10], s->qstart[s->qw * s->qh]); s->raised = file + off[11]; s->xs = floats(off[12], s->nx + s->nz); s->zs = s->xs + s->nx;
    s->ht = (int16_t *)shorts(off[13], s->hw * s->hh); s->wall = s->ww ? (int8_t *)file + off[14] : NULL;
    return plan;
}

/* which: a vehicle, or -1 for every one that can be in the race's tier; from, to: events. Each is driven with the parts of level 0 to 3 that keep it in the tier. */
int main(int argc, char **argv)
{
    const streets_t city = load(argv[1]), track = load(argv[2]), hills = load(argv[3]); streets_t highway = load(argv[4]); highway.highway = true; streets_t airport = load(argv[5]); airport.airport = true; streets_t drift = load(argv[6]); drift.floors = true;
    int which = argc > 7 ? atoi(argv[7]) : -1, from = argc > 8 ? atoi(argv[8]) : 0, to = argc > 9 ? atoi(argv[9]) : NUM_EVENTS - 1; bool wheres = getenv("WHERE") != NULL;
    if (getenv("STAGE")) race_stage = atoi(getenv("STAGE"));        /* chapters won */
    if (getenv("CHAPTER")) race_boss(atoi(getenv("CHAPTER")), atoi(getenv("CLS")), atoi(getenv("TIER")), false);        /* that boss is event 113 */
    static const int SUITS[NUM_RACE_TYPES] = { P_SPRINT, P_CIRCUIT, P_DRAG, P_DRIFT, P_SPRINT, P_SPRINT, P_DRAG, P_CIRCUIT, P_SPRINT };
    for (int e = from; e <= to; e++) for (int v = 0, first = 1; v < NUM_VEHICLES && e != DUEL && EVENTS[e].cls; v++) for (int up = 0; up <= 3; up++) {
        const event_t *ev = &EVENTS[e]; if ((which >= 0 && v != which) || vehicle_class(v) != ev->cls) continue;
        ride_t ride = { .own = 1 }; for (int k = 0; k < NUM_PARTS; k++) ride.part[k] = up;
        if (ride_tier(v, &ride) != ev->tier) continue;
        streets = (const streets_t[]){ city, track, hills, highway, airport, drift }[race_venue(e)]; road_net(streets.floors ? NET_DRIFT : streets.airport ? NET_AIRPORT : streets.highway ? NET_HIGHWAY : NET_HILLS); static car_t me; carspec_t spec = tuned_spec(v, &ride, SUITS[ev->type]);
        race_begin(e, &me, &spec); int hits[RACERS] = { 0 }, backs[RACERS] = { 0 }, wrecks[RACERS] = { 0 }; float worst[RACERS] = { 0 }, top[RACERS] = { 0 }, was[RACERS] = { 0 }; bool backing[RACERS] = { 0 }, wrecked[RACERS] = { 0 }; const float dt = 1 / 30.0f;
        for (float t = 0; t < 600; t += dt) {
            race_step(dt, NULL, 0); carinput_t in = { 0 }; race_autopilot(&in);
            if (race.state != RACE_GRID) for (int q = 0; q < 4; q++) { ground_t g = city_surface(me.x, me.y, me.z); car_step(&me, &spec, &in, ground_grip(g.kind), &g, solid_collide, dt / 4); }
            bool all = true;
            for (int k = 0; k < race.nr; k++) {
                racer_t *r = &race.r[k];
                if (r->c->hit > 2 && was[k] <= 2) { hits[k]++; if (wheres) printf("H e%d v%d up%d r%d at %.0f of %.0f off %.1f v %.0f hit %.1f x %.0f z %.0f\n", e, v, up, k, r->at, race.end, r->off, r->c->speed * 3.6f, r->c->hit, r->c->x, r->c->z); }
                was[k] = r->c->hit; if (r->back > 0 && !backing[k]) backs[k]++; backing[k] = r->back > 0;
                if (r->c->wreck > 0 && !wrecked[k]) { wrecks[k]++; if (wheres) printf("W e%d v%d up%d r%d at %.0f of %.0f x %.0f z %.0f\n", e, v, up, k, r->at, race.end, r->c->x, r->c->z); } wrecked[k] = r->c->wreck > 0;
                if (!r->finish) { all = false; worst[k] = fmaxf(worst[k], fabsf(r->off)); top[k] = fmaxf(top[k], r->c->speed * 3.6f); }
            }
            if (all) break;
        }
        if (first) { first = 0; printf("%d %s: %.0f m, %d points, %d arrows, %d checkpoints\n", e, ev->name, race.end - race.line, race.n, race.nturn, race.ncheck); }
        printf("  %s parts %d/3 perf %d:%s", VEHICLES[v].model, up, score_perf(&spec), race_scored(ev) ? " points" : ""); if (race_scored(ev)) printf(" %.0f of %d", race.score, ev->target[0]);
        for (int k = 0; k < race.nr; k++) printf("  %s %.1fs P%d top %.0f hits %d stuck %d wrecks %d off %.0f |", k ? "rival" : "YOU", race.r[k].finish, race.r[k].place, top[k], hits[k], backs[k], wrecks[k], worst[k]);
        printf("\n");
    }
}
