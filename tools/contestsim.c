/* Runs the special events on a PC with the computer at the wheel, and prints how they go. As tools/racesim.c, with
 *   cc -O2 -Itools/pc -Isrc -Wl,--wrap=car_bump tools/contestsim.c src/contest.c src/derby.c src/race.c src/traffic.c src/streets.c src/track.c src/roads.c src/car.c src/garage.c src/tune.c src/chapters.c -lm -o /tmp/contestsim && /tmp/contestsim assets/data/{city,track,hills,highway,airport,drift,derby,rally}.bin [kind] [seeds] */
#define main racesim
#include "racesim.c"
#undef main
#include "contest.h"
#include "track.h"

int main(int argc, char **argv)
{
    streets_t w[8]; for (int k = 0; k < 8; k++) w[k] = load(argv[1 + k]);
    w[3].highway = w[4].airport = w[5].floors = w[6].dirt = w[7].rally = true; const int only = argc > 9 ? atoi(argv[9]) : -1, seeds = argc > 10 ? atoi(argv[10]) : 3;
    static const char *const N[] = { "SHOWDOWN", "CUP", "SPEED", "STRIP", "CONES", "OUTRUN", "DOWNHILL", "RALLY" }; static const int SUITS[NUM_RACE_TYPES] = { P_SPRINT, P_CIRCUIT, P_DRAG, P_DRIFT, P_SPRINT, P_SPRINT, P_DRAG, P_CIRCUIT, P_SPRINT };
    for (int kind = 0; kind <= SP_RALLY; kind++) if (only < 0 || kind == only) for (int cls = 1; cls <= (kind ? 2 : 1); cls++) for (int tier = kind ? 1 : 2; tier <= 4; tier++) {
        int place[5] = { 0 }, runs = 0;
        for (int seed = 0; seed < seeds; seed++) for (int v = 0; v < NUM_VEHICLES; v++) for (int up = 0; up <= 3; up++) {
            ride_t ride = { .own = 1 }; for (int k = 0; k < NUM_PARTS; k++) ride.part[k] = up;
            if (vehicle_class(v) != cls || ride_tier(v, &ride) != tier || (!kind && (vehicle_drive(v) != DRIVE_REAR || ride_grade(v, &ride) < GRADE(TIER_B, 1))) || (kind == SP_RALLY && cls == 1 && vehicle_drive(v) != DRIVE_ALL)) continue;
            const int area = kind == SP_OUTRUN ? (const int[]){ 0, 2, 3, 4 }[seed % 4] : 0; streets = w[area]; road_net(streets.airport ? NET_AIRPORT : streets.highway ? NET_HIGHWAY : NET_HILLS);
            if (!special_make(kind, cls, tier, seed * 31 + 7, seed % 3, DRIVE_ANY, 0x1f)) { printf("none\n"); continue; }
            const event_t *e = &EVENTS[SPECIAL]; const int venue = race_venue(SPECIAL); if (kind != SP_OUTRUN) { streets = w[venue]; road_net(streets.floors ? NET_DRIFT : streets.airport ? NET_AIRPORT : streets.highway ? NET_HIGHWAY : NET_HILLS); }
            static car_t me; const carspec_t spec = tuned_spec(v, &ride, SUITS[e->type]); const float dt = 1 / 30.0f;
            if (kind == SP_OUTRUN) { float x, z, h; if (streets.nx) { x = streets.xs[2]; z = streets.zs[2] + 60; h = 0; } else road_at(3, 60, 0, &x, &z, &h); place_car(&me, x, z, h); if (streets.nx) { race_duel(&me, cls, tier, .6f, seed); event_t d = EVENTS[DUEL]; d.type = RT_OUTRUN; EVENTS[SPECIAL] = d; } else layout_wander(x, z, h, seed); }
            race_begin(SPECIAL, &me, &spec); float t = 0, far = 0; int swaps = 0; bool was = race.leads;
            for (; t < 400 && race.state != RACE_DONE; t += dt) {
                race_step(dt, NULL, 0); carinput_t in = { 0 }; race_autopilot(&in); if (contest_waits() && race.clock > .25f) contest_launch(); if (race.leads != was) { swaps++; was = race.leads; }
                far = fmaxf(far, race.gap); if (race.state != RACE_GRID && !contest_waits()) for (int q = 0; q < 4; q++) { ground_t g = city_surface(me.x, me.y, me.z); car_step(&me, &spec, &in, ground_grip(g.kind), &g, solid_collide, dt / 4); }
            }
            const int p = race.r[0].place; place[contest.over ? 0 : p <= 4 ? p : 4]++; runs++;
            if (getenv("ALL")) { printf("%s %d%c %-10s %d %-24s l%d %.1fs of %.0f m P%d", N[kind], cls, " CBAS"[tier], VEHICLES[v].model, up, e->name, e->layout, race.r[0].finish, race.lap_len, p); if (race_scored(e)) printf(" score %.0f of %d %d %d", race.score, e->target[0], e->target[1], e->target[2]);
                if (kind == SP_CONES) printf(" gates %d cones hit %d missed %d", contest.ngate, contest.hits, contest.missed); if (kind == SP_STRIP) printf(" react %.2f 60 %.2f 100 %.2f 1/8 %.2f 1/4 %.2f %.0f", contest.react, contest.t60, contest.t100, contest.t8, contest.t4, contest.trap * 3.6f);
                if (kind == SP_OUTRUN) printf(" area %d far %.0f swaps %d leads %d", area, far, swaps, race.leads); if (contest.over) printf(" OVER"); printf("\n"); }
        }
        printf("%-9s %d%c: %3d runs, 1st %d 2nd %d 3rd %d 4th %d over the edge %d\n", N[kind], cls, " CBAS"[tier], runs, place[1], place[2], place[3], place[4], place[0]);
    }
}
