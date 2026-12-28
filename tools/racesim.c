/* Runs whole races on a PC, with a rival's brain in the player's seat, and prints how they go.
 *   cc -O2 -Itools/pc -Isrc -Wl,--wrap=car_bump tools/racesim.c src/contest.c src/derby.c src/pits.c src/race.c src/traffic.c src/streets.c src/track.c src/roads.c src/car.c src/garage.c src/tune.c src/chapters.c -lm -o /tmp/racesim && /tmp/racesim assets/data/city.bin assets/data/track.bin assets/data/hills.bin assets/data/highway.bin assets/data/airport.bin assets/data/drift.bin assets/data/rally.bin
 * TRAFFIC=6 puts that many cars on the road where a race has traffic, SKILL=0..3 is the difficulty (race.h), SLOW=.9 has the player's seat hold
 * back, BRIEF=1 prints only the sums at the end, WHERE=1 every knock, ALONE=1 leaves the rivals at home, PITS=1 prints the stops of an
 * endurance race and PITS=2 its laps, too.
 * MEDALS=src/medal_table.h works out the times for the medals of every race but the endurance races and writes them there: do that after adding races or changing how
 * vehicles drive. Every vehicle of the race's tier drives it alone, stock and with each level of parts that keeps it in the tier. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "chapters.h"
#include "pits.h"
#include "race.h"
#include "roads.h"
#include "streets.h"
#include "traffic.h"
#include "tune.h"

void look_random(look_t *l, unsigned seed, int style) { (void)l; (void)seed; (void)style; }
/* counts who hits whom: the hardest knock between two racers in a frame */
static float met[RACERS]; float __real_car_bump(car_t *a, const carspec_t *sa, car_t *b, const carspec_t *sb);
float __wrap_car_bump(car_t *a, const carspec_t *sa, car_t *b, const carspec_t *sb)
{
    const float v = __real_car_bump(a, sa, b, sb); for (int k = 0; k < race.nr; k++) if (race.r[k].c == a || race.r[k].c == b) met[k] = fmaxf(met[k], v); return v;
}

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
    s->ht = (int16_t *)shorts(off[13], s->hw * s->hh); s->wall = s->ww ? (int8_t *)file + off[14] : NULL; s->top = off[15] ? (int16_t *)shorts(off[15], s->nrect) : NULL;
    return plan;
}

static int by_time(const void *a, const void *b) { const float d = *(const float *)a - *(const float *)b; return (d > 0) - (d < 0); }

/* which: a vehicle, or -1 for every one that can be in the race's tier; from, to: events. Each is driven with the parts of level 0 to 3 that keep it in the tier. */
#define KNOCK 2.0f         /* m/s: felt, not just a brush */
enum { BY_WALL, BY_RACER, BY_TRAFFIC, CAUSES };
int main(int argc, char **argv)
{
    const streets_t city = load(argv[1]), track = load(argv[2]), hills = load(argv[3]); streets_t highway = load(argv[4]); highway.highway = true; streets_t airport = load(argv[5]); airport.airport = true; streets_t drift = load(argv[6]); drift.floors = true; streets_t rally = load(argv[7]); rally.rally = true;
    int which = argc > 8 ? atoi(argv[8]) : -1, from = argc > 9 ? atoi(argv[9]) : 0, to = argc > 10 ? atoi(argv[10]) : NUM_EVENTS - 1; const bool wheres = getenv("WHERE") != NULL, brief = getenv("BRIEF") != NULL;
    const int cars = getenv("TRAFFIC") ? atoi(getenv("TRAFFIC")) : 0; const float slow = getenv("SLOW") ? atof(getenv("SLOW")) : 1;
    if (getenv("STAGE")) race_stage = atoi(getenv("STAGE"));        /* chapters won */
#ifndef OLD
    if (getenv("SKILL")) race_skill = atoi(getenv("SKILL"));
#endif
    if (getenv("ALONE")) race_alone = true;
    /* gold is a little over the best of them, bronze a little over the slowest, silver between the two */
    const char *medals = getenv("MEDALS"); static float took[NUM_EVENTS][NUM_VEHICLES * 4]; static int ntook[NUM_EVENTS]; if (medals) race_alone = true;
    int races = 0, won = 0, unfinished = 0; double bots = 0, sum[CAUSES] = { 0 }, stucks = 0, crashes = 0, times = 0, gaps = 0; int timed = 0;
    if (getenv("CHAPTER")) race_boss(atoi(getenv("CHAPTER")), atoi(getenv("CLS")), atoi(getenv("TIER")), false);        /* that boss is event 113 */
    static const int SUITS[NUM_RACE_TYPES] = { P_SPRINT, P_CIRCUIT, P_DRAG, P_DRIFT, P_SPRINT, P_SPRINT, P_DRAG, P_CIRCUIT, P_SPRINT };
    for (int e = from; e <= to; e++) for (int v = 0, first = 1; v < NUM_VEHICLES && e != DUEL && EVENTS[e].cls; v++) for (int up = 0; up <= 3; up++) {
        const event_t *ev = &EVENTS[e]; if ((which >= 0 && v != which) || vehicle_class(v) != ev->cls || (medals && (race_scored(ev) || ev->pits))) continue;
        ride_t ride = { .own = 1 }; for (int k = 0; k < NUM_PARTS; k++) ride.part[k] = up;
        if (ride_tier(v, &ride) != ev->tier) continue;
        streets = (const streets_t[]){ city, track, hills, highway, airport, drift, [AT_RALLY] = rally }[race_venue(e)]; road_net(streets.floors ? NET_DRIFT : streets.airport ? NET_AIRPORT : streets.highway ? NET_HIGHWAY : NET_HILLS); static car_t me; carspec_t spec = tuned_spec(v, &ride, SUITS[ev->type]);
        race_begin(e, &me, &spec); int hits[RACERS][CAUSES] = { 0 }, backs[RACERS] = { 0 }, wrecks[RACERS] = { 0 }; float worst[RACERS] = { 0 }, top[RACERS] = { 0 }, was[RACERS][CAUSES] = { 0 }; bool backing[RACERS] = { 0 }, wrecked[RACERS] = { 0 }; const float dt = 1 / 30.0f;
        const venue_t at = race_venue(e); const int about = at == AT_RACEWAY || at == AT_RALLY || at == AT_DRIFT || at == AT_AIRPORT || ev->type == RT_DRAG ? 0 : cars; signal_time = 0; traffic_rival(-1, NULL); traffic_init(about, 70);
        for (float t = 0; t < (ev->pits ? 1500 : 600); t += dt) {
            static obstacle_t ob[MAX_TRAFFIC]; int nob = 0; float hit[RACERS]; memset(met, 0, sizeof met);
            #define NEW(k) (race.r[k].c->hit - fmaxf(0, hit[k] - 40 * dt) > .01f ? race.r[k].c->hit : 0)
            #define NOTE(why, hard_) do { const float now_ = (hard_); if (now_ > KNOCK && was[k][why] <= 0) { hits[k][why]++; was[k][why] = .5f; if (wheres) printf("%s e%d v%d up%d r%d at %.0f of %.0f off %.1f v %.0f hit %.1f x %.0f z %.0f\n", (const char *[]){ "WALL", "RACER", "TRAFFIC" }[why], e, v, up, k, race.r[k].at, race.end, race.r[k].off, race.r[k].c->speed * 3.6f, now_, race.r[k].c->x, race.r[k].c->z); } was[k][why] -= dt; } while (0)
            for (int k = 0; k < race.nr; k++) hit[k] = race.r[k].c->hit;
#ifdef OLD
            float old[MAX_TRAFFIC][2]; traffic_positions(old, &nob); race_step(dt, (const float (*)[2])old, nob);
#else
            traffic_obstacles(ob, &nob); race_step(dt, ob, nob);
#endif
            carinput_t in = { 0 }; race_autopilot(&in); if (me.speed > 12) in.throttle *= slow; if (pits.on) race.r[0].in.throttle = in.throttle;
            if (pits.on && !brief && getenv("PITS")) for (int k = 0; k < race.nr; k++) {         /* every stop, and what was left */
                static int was_[RACERS], full_[RACERS]; static float had[RACERS][2], from_[RACERS]; const pit_car_t *p = &pits.car[k]; if (t == 0) was_[k] = full_[k] = 0;
                if (was_[k] != PIT_BOX && p->state == PIT_BOX) { had[k][0] = p->tread; had[k][1] = p->fuel; from_[k] = t; }
                if (was_[k] == PIT_BOX && p->state != PIT_BOX) printf("    r%d stops at %.0f s after %d laps for %.1f s, tread %.2f fuel %.2f, leaves with %.2f\n", k, from_[k], race.r[k].full, t - from_[k], had[k][0], had[k][1], p->fuel);
                if (race.r[k].full != full_[k] && atoi(getenv("PITS")) > 1) printf("      r%d lap %d at %.1f s, tread %.2f fuel %.2f\n", k, race.r[k].full, t, p->tread, p->fuel);
                was_[k] = p->state; full_[k] = race.r[k].full;
            }
            if (race.state != RACE_GRID) for (int q = 0; q < 4; q++) { ground_t g = city_surface(me.x, me.y, me.z); car_step(&me, race.r[0].spec, &in, ground_grip(g.kind), &g, solid_collide, dt / 4); }
            for (int k = 0; k < race.nr; k++) { NOTE(BY_RACER, met[k]); if (met[k] <= 0) NOTE(BY_WALL, NEW(k)); hit[k] = race.r[k].c->hit; }
            meet_t who[RACERS]; for (int k = 0; k < race.nr; k++) who[k] = (meet_t){ race.r[k].c, race.r[k].spec, true, !k };
            if (about) { const float now[RACERS] = { race.r[0].c->hit, race.r[1].c ? race.r[1].c->hit : 0, race.r[2].c ? race.r[2].c->hit : 0, race.r[3].c ? race.r[3].c->hit : 0 }; traffic_step(who, race.nr, true, dt); for (int k = 0; k < race.nr; k++) NOTE(BY_TRAFFIC, race.r[k].c->hit > now[k] ? race.r[k].c->hit : 0); }
            bool all = true;
            for (int k = 0; k < race.nr; k++) {
                racer_t *r = &race.r[k];
                if (r->back > 0 && !backing[k]) { backs[k]++; if (wheres) printf("STUCK e%d v%d up%d r%d at %.0f off %.1f x %.0f z %.0f\n", e, v, up, k, r->at, r->off, r->c->x, r->c->z); } backing[k] = r->back > 0;
                if (r->c->wreck > 0 && !wrecked[k]) { wrecks[k]++; if (wheres) printf("WRECK e%d v%d up%d r%d at %.0f of %.0f x %.0f z %.0f\n", e, v, up, k, r->at, race.end, r->c->x, r->c->z); } wrecked[k] = r->c->wreck > 0;
                if (!r->finish) { all = false; worst[k] = fmaxf(worst[k], fabsf(r->off)); top[k] = fmaxf(top[k], r->c->speed * 3.6f); }
            }
            if (all) break;
        }
        races++; won += race.r[0].place == 1; float best = 1e9f; for (int k = 1; k < race.nr; k++) { bots++; for (int c = 0; c < CAUSES; c++) sum[c] += hits[k][c]; stucks += backs[k]; crashes += wrecks[k]; if (race.r[k].finish) { times += race.r[k].finish; timed++; best = fminf(best, race.r[k].finish); } else unfinished++; }
        if (race.nr > 1 && best < 1e8f && race.r[0].finish) gaps += race.r[0].finish - best;
        if (medals && race.r[0].finish) took[e][ntook[e]++] = race.r[0].finish;
        if (brief || medals) continue;
        if (first) { first = 0; printf("%d %s: %.0f m, %d points, %d arrows, %d checkpoints\n", e, ev->name, race.end - race.line, race.n, race.nturn, race.ncheck); }
        printf("  %s parts %d/3 perf %d:%s", VEHICLES[v].model, up, score_perf(&spec), race_scored(ev) ? " points" : ""); if (race_scored(ev)) printf(" %.0f of %d", race.score, ev->target[0]);
        for (int k = 0; k < race.nr; k++) printf("  %s %.1fs P%d top %.0f walls %d racers %d traffic %d stuck %d wrecks %d off %.0f |", k ? "rival" : "YOU", race.r[k].finish, race.r[k].place, top[k], hits[k][0], hits[k][1], hits[k][2], backs[k], wrecks[k], worst[k]);
        printf("\n");
    }
    if (medals) {
        FILE *f = fopen(medals, "w"); if (!f) return 1;
        fprintf(f, "/* made by tools/racesim.c, see its top: tenths of a second for bronze, silver and gold in each race of race_table.h; 0 where points count */\nstatic const uint16_t MEDALS[NUM_EVENTS][3] = {\n");
        for (int e = 0; e < NUM_EVENTS; e++) {
            int t[3] = { 0 }; if (ntook[e]) { qsort(took[e], ntook[e], sizeof(float), by_time); t[2] = ceilf(took[e][0] * 10.2f); t[0] = ceilf(took[e][ntook[e] - 1] * 10.2f); t[1] = (t[0] + t[2]) / 2; }
            fprintf(f, "    { %d, %d, %d },%s%s%s\n", t[0], t[1], t[2], EVENTS[e].name[0] ? "    /* " : "", EVENTS[e].name, EVENTS[e].name[0] ? " */" : "");
        }
        fprintf(f, "};\n"); return fclose(f) != 0;
    }
    if (bots) printf("%d races, seat won %d, %.2f s behind the best rival. Per rival and race: %.1f s, walls %.2f, racers %.2f, traffic %.2f, stuck %.3f, wrecks %.3f; not home: %d\n", races, won, gaps / races, times / (timed ? timed : 1), sum[0] / bots, sum[1] / bots, sum[2] / bots, stucks / bots, crashes / bots, unfinished);
}
