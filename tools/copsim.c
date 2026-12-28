/* Runs whole police chases on a PC, with a robot in the player's seat, and prints how they go.
 *   cc -O2 -Itools/pc -Isrc tools/copsim.c src/contest.c src/derby.c src/pits.c src/race.c src/traffic.c src/streets.c src/track.c src/roads.c src/car.c src/garage.c src/tune.c src/chapters.c -lm -o /tmp/copsim && /tmp/copsim assets/data city run
 * The area: city, hills, highway or airport. The robot: run (away, along the streets, turning anywhere), pro (the same, quicker through the bends and with nitrous), ram (goes for the police), stop (gives up), hide (sits in
 * the nearest hiding spot once nobody sees it), drive (minds its own business, a little too fast, for ten minutes).
 * SKILL=0..3 is the difficulty, BOLD=1 makes any of them drive as pro does, CLS and TIER what the player drives, ROUNDS how many chases, TALK=1 prints what the scanner says. */
#include <stdio.h>
#include <stdlib.h>
#include "../src/police.c"
#include "traffic.h"
#include "tune.h"

void look_random(look_t *l, unsigned seed, int style) { (void)l; (void)seed; (void)style; }
static uint8_t *file;
static uint32_t u32(size_t o) { return (uint32_t)file[o] << 24 | file[o + 1] << 16 | file[o + 2] << 8 | file[o + 3]; }
static void *words(size_t o, int n) { uint32_t *v = malloc(n * 4 + 4); for (int k = 0; k < n; k++) v[k] = u32(o + k * 4); return v; }
static void *shorts(size_t o, int n) { uint16_t *v = malloc(n * 2 + 2); for (int k = 0; k < n; k++) v[k] = file[o + k * 2] << 8 | file[o + k * 2 + 1]; return v; }
static void load(const char *dir, const char *name)
{
    char path[300]; snprintf(path, sizeof path, "%s/%s.bin", dir, name); FILE *f = fopen(path, "rb"); file = calloc(4 << 20, 1); if (!f || !fread(file, 1, 4 << 20, f)) { printf("no %s\n", path); exit(1); } fclose(f);
    uint32_t h[41]; for (int k = 0; k < 41; k++) h[k] = u32(k * 4);
    const uint32_t *off = h + 24; streets_t *s = &streets; float at[2]; memcpy(at, h + 22, 8);
    *s = (streets_t){ .x0 = at[0], .z0 = at[1], .nrect = h[10], .ncirc = h[11], .qw = h[12], .qh = h[13], .gw = h[14], .gh = h[15], .nx = h[16], .nz = h[17], .hw = h[18], .hh = h[19], .ww = h[20], .wh = h[21], .fine = STREETS_FINE(h),
        .highway = !strcmp(name, "highway"), .airport = !strcmp(name, "airport") };
    s->rect = words(off[7], s->nrect * 4); s->circ = words(off[8], s->ncirc * 3); s->qstart = shorts(off[9], s->qw * s->qh + 1); s->qlist = shorts(off[10], s->qstart[s->qw * s->qh]); s->raised = file + off[11];
    s->xs = words(off[12], s->nx + s->nz); s->zs = s->xs + s->nx; s->ht = shorts(off[13], s->hw * s->hh); s->wall = s->ww ? (int8_t *)file + off[14] : NULL; s->top = off[15] ? shorts(off[15], s->nrect) : NULL;
}

int main(int argc, char **argv)
{
    if (argc < 4) return 1;
    static const char *const SAYS[] = { "", "speeding car reported", "chase", "backup", "lost", "found", "unit down", "got away", "caught" };
    load(argv[1], argv[2]); const char *how = argv[3]; road_net(!strcmp(argv[2], "highway") ? NET_HIGHWAY : !strcmp(argv[2], "airport") ? NET_AIRPORT : NET_HILLS);
    const int level = getenv("SKILL") ? atoi(getenv("SKILL")) : 1, c = getenv("CLS") ? atoi(getenv("CLS")) : CLASS_STREET, t = getenv("TIER") ? atoi(getenv("TIER")) : TIER_B, rounds = getenv("ROUNDS") ? atoi(getenv("ROUNDS")) : 40; const bool talk = getenv("TALK"), ram = !strcmp(how, "ram"), hide = !strcmp(how, "hide"), stop = !strcmp(how, "stop"), pro = !strcmp(how, "pro") || getenv("BOLD"), drive = !strcmp(how, "drive");
    if (!strcmp(how, "spots")) {        /* is there room for a car in each, and a wall nowhere near */
        const spot_t *q; const int n = police_spots(&q); for (int k = 0; k < n; k++) { float nx, nz, in = 0, free = 0; for (float r = .5f; r < 12 && !solid_collide(q[k].x, city_height(q[k].x, q[k].z) + .2f, q[k].z, r, &nx, &nz, &in); r += .25f) free = r; printf("%s spot %d at %.0f %.0f: %.1f m to the nearest wall%s\n", argv[2], k, q[k].x, q[k].z, free, free < 3 ? "   TOO NARROW" : ""); } return 0;
    }
    const float dt = 1 / 30.0f; float all = 0, seen = 0, idle = 0, cars = 0, knocks = 0, lost = 0, first = 0; int away = 0, caught = 0, over = 0, down = 0, most = 0, chases = 0, warns = 0, off = 0; long steps = 0;
    for (int r = 0; r < rounds; r++) {
        static car_t me; const carspec_t spec = race_rival_spec(race_vehicle(c, t, r), t, .5f, 0); police.seed = r * 7919 + 3; police_reset(); police.rest = drive ? 5 : 0; police_enter(c, t, level); cop_t d = { .own = spec, .now = spec, .daring = pro ? .5f : 0 }; float x, z, h;
        for (int k = 0; k < 7; k++) rnd();
        if (CITY) d.way = (way_t){ 24, 25, 40 }; else { int road = rnd() * road_count(); while (road_closed(road) || (streets.highway && road_half(road) < 7)) road = (road + 1) % road_count(); d.way = (way_t){ road, 1, road_length(road) * .4f }; }
        way_at(d.way, d.way.along, &x, &z, &h); place_car(&me, x, z, h); d.next = way_next(d.way, false, 0, 0); traffic_init(getenv("TRAFFIC") ? atoi(getenv("TRAFFIC")) : 14, 40); float t = 0, t0 = 0; bool on = false;
        for (; t < (drive ? 600 : 420); t += dt) {
            if (!drive && !on && police.cop[0].on) police.heat = 1;                            /* off we go */
            d.c = me; const cop_t *q = NULL; float best = 1e9f; for (int k = 0; k < MAX_COPS; k++) { const float a = hypotf(police.cop[k].c.x - me.x, police.cop[k].c.z - me.z); if (police.cop[k].on && !police.cop[k].out && a < best) { best = a; q = &police.cop[k]; } }
            d.in = (carinput_t){ 0 };
            if (stop && on) d.in.handbrake = true;
            else if (ram && on && q && best < 40 && police_line(me.x, me.y + 1, me.z, q->c.x, q->c.y + 1, q->c.z)) { const float lead = clampf(best / 18, 0, .8f); steer(&d, q->c.x + q->c.vx * lead, q->c.z + q->c.vz * lead, best < 9 && q->c.speed < 6 ? 14 : 27, dt); }
            else cruise(&d, false, 0, 0, drive ? limit() * 1.15f : pro ? 95 : 60, dt);
            if (hide && on && !police.seen) { const spot_t *s; const int n = police_spots(&s); int b = -1; float bd = 1e9f; for (int k = 0; k < n; k++) { const float a = hypotf(s[k].x - me.x, s[k].z - me.z); if (!rests[k] && a < bd) { bd = a; b = k; } } if (b >= 0 && police.hidden > 4) { place_car(&me, s[b].x, s[b].z, 0); d.in = (carinput_t){ .handbrake = true }; } }
            if (pro && d.in.throttle > .9f && fabsf(d.in.steer) < .15f && me.nitro > .15f && me.speed > 12) d.in.nitro = true;
            for (int k = 0; k < 4; k++) { const ground_t g = city_surface(me.x, me.y, me.z); car_step(&me, &spec, &d.in, ground_grip(g.kind), &g, solid_collide, dt / 4); }
            d.c = me; static obstacle_t ob[MAX_TRAFFIC]; int nob; traffic_obstacles(ob, &nob); police_step(&me, &spec, ob, nob, dt);
            meet_t who[1 + MAX_COPS]; int n = 1; who[0] = (meet_t){ &me, &spec, true, true }; for (int k = 0; k < MAX_COPS; k++) if (police.cop[k].on) who[n++] = (meet_t){ &police.cop[k].c, &police.cop[k].now, true, false, police.cop[k].on && !police.cop[k].out && police.cop[k].siren };
            traffic_step(who, n, false, dt);
            if (talk && police.scan) printf("  %d %5.1f %s (%d cars, %d down, heat %.2f, rep %d)\n", r, t, SAYS[police.scan], police.most, police.down, police.heat, police_rep());
            for (int k = 0; k < MAX_COPS; k++) { const cop_t *w = &police.cop[k]; if (w->on && !w->out) { cars += dt; idle += w->c.speed < 1.5f && me.speed > 5 ? dt : 0; if (!isfinite(w->c.x)) { printf("LOST A CAR\n"); return 1; } if (w->c.y < city_surface(w->c.x, w->c.y, w->c.z).y - 1) off++; } }
            for (int k = 0; k < police.hits; k++) knocks++;
            if (police.scan == SCAN_WARN) warns++; if (police.scan == SCAN_LOST) lost++;
            if (police.scan == SCAN_CHASE) { on = true; t0 = t; chases++; first += t; }
            if (on) { all += dt; seen += police.seen * dt; steps++; }
            if (police.scan == SCAN_AWAY || police.scan == SCAN_CAUGHT) { away += police.scan == SCAN_AWAY; caught += police.scan == SCAN_CAUGHT; down += police.down; most += police.most; on = false; if (!drive) break; if (police.scan == SCAN_CAUGHT) { police_reset(); police.rest = 45; } }
        }
        if (on) { over++; down += police.down; most += police.most; } (void)t0;
        /* the robot is on the streets of its own accord: put it back when it got lost */
    }
    printf("%-7s %-5s skill %d tier %d: %d chases, away %d, caught %d, still going %d; %.0f s each, seen %.0f%%, lost %.1f times; %.1f cars at the end, %.1f down, %.1f hits for each; standing %.0f%%, warnings %d, below the ground %d\n", argv[2], how, level, t, chases, away, caught, over, all / fmaxf(chases, 1), 100 * seen / fmaxf(all, 1), lost / fmaxf(chases, 1), most / fmaxf(chases, 1), down / fmaxf(chases, 1), knocks / fmaxf(down, 1), 100 * idle / fmaxf(cars, 1), warns, off);
}
