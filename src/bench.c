#include <math.h>
#include "bench.h"
#include "city.h"
#include "race.h"
#include "render.h"
#include "traffic.h"

#define SECONDS 5.0f
#define SETTLE  (scene == 0 ? 2.5f : scene == BENCH_ROWS - 1 ? 1.5f : 0.5f)     /* not counted: start-up, and the jump to a new scene */

#define HAIRPINS 87        /* the event run there: the Gripworks Challenge */
#define WEST_SIDE (HWAY_EVENT + 1)      /* a race round the ring; its heaviest stretch is the long west side, with all of the city behind it, and here in full traffic */

bench_row_t bench_row[BENCH_ROWS];
static const struct { const char *name; int street, from, dir; bool alongx; float v; } SCENE[BENCH_ROWS] = {
    { "DOWNTOWN, STANDING",   2, 1,  1, false,  0 },
    { "DOWNTOWN, DRIVING",    2, 1,  1, false, 28 },
    { "MAIN AVENUE, FAST",    3, 1,  1, true,  55 },
    { "BACK STREETS",         4, 5, -1, false, 22 },
    { "WATERFRONT",           0, 1,  1, false, 40 },
    { "DRIFT WITH SMOKE",     3, 3,  1, false, 14 },
    { "NITROUS BLUR",         3, 4, -1, true,  60 },
    { "RACE, FOUR CARS",      0, 0,  1, false,  0 },
    { "RACEWAY, HAIRPINS",    0, 0,  1, false,  0 },
    { "HIGHWAY, IN TRAFFIC",  0, 0,  1, false,  0 },
};
static int scene = -1; static bool finished; static float t, sum_f, sum_c, sum_g; static int n;

void bench_start(void) { scene = 0; t = 0; n = 0; sum_f = sum_c = sum_g = 0; finished = false; for (int k = 0; k < BENCH_ROWS; k++) bench_row[k] = (bench_row_t){ .name = SCENE[k].name }; }
void bench_stop(void) { scene = -1; finished = false; if (world_now != WORLD_CITY) render_world(WORLD_CITY); }
int  bench_scene(void) { return scene; }
bool bench_race(void) { return scene >= BENCH_ROWS - 3; }
bool bench_done(void) { return finished; }

bool bench_step(car_t *c, carinput_t *in, float dt)
{
    bool jumped = t == 0;
    int s = scene;
    if (bench_race()) {
        if (jumped) { 
            const bool hw = s == BENCH_ROWS - 1; const int e = hw ? WEST_SIDE : s == BENCH_ROWS - 2 ? HAIRPINS : 0; render_world(hw ? WORLD_HIGHWAY : e ? WORLD_TRACK : WORLD_CITY);
            race_skill = SKILL_NORMAL; race_begin(e, c, &CAR_TUNES[TUNE_STOCK]); race.clock = -0.05f; traffic_init(e ? 0 : 6, 70); if (e) race_skip(hw ? 1300 : 1330); if (hw) traffic_init(14, 30);
        }
    } else {
    float d = SCENE[s].v * t, o = SCENE[s].dir * d;
    int cross = SCENE[s].alongx ? streets.nx : streets.nz, from = SCENE[s].from < cross ? SCENE[s].from : cross - 2;
    float line = SCENE[s].alongx ? streets.zs[SCENE[s].street] : streets.xs[SCENE[s].street], at = (SCENE[s].alongx ? streets.xs[from] : streets.zs[from]) + 20 * SCENE[s].dir + o;
    float h = SCENE[s].alongx ? SCENE[s].dir * 1.5708f : SCENE[s].dir > 0 ? 0 : 3.14159f;
    if (jumped) place_car(c, 0, 0, h);
    c->x = SCENE[s].alongx ? at : line + 3; c->z = SCENE[s].alongx ? line + 3 : at;
    { ground_t g = city_surface(c->x, ON_GROUND, c->z); c->y = g.y; c->load = 1; car_tilt(&g, h, &c->tpitch, &c->troll); }
    c->h = h; c->speed = SCENE[s].v; c->vx = sinf(h) * c->speed; c->vz = cosf(h) * c->speed;
    c->spin_f += c->speed * dt / 0.31f; c->spin_r = c->spin_f; c->rpm = 4000; c->gear = 3; c->nitro_on = s == 6; c->slip = 0; c->beta = 0;
    if (s == 5) { c->slip = 1; c->beta = 0.7f; c->h = h - 0.7f; c->steer = 0.5f; }
    *in = (carinput_t){ .throttle = 1 };
    }
    t += dt;
    if (t > SECONDS) {
        bench_row_t *r = &bench_row[s]; int k = n ? n : 1;
        r->fps = sum_f / k; r->cpu = sum_c / k; r->gpu = sum_g / k;
        debugf("BENCH %-20s fps %.2f cpu %.2f max %.2f gpu %.2f max %.2f\n", r->name, r->fps, r->cpu, r->cpu_max, r->gpu, r->gpu_max);
        t = 0; n = 0; sum_f = sum_c = sum_g = 0;
        if (++scene == BENCH_ROWS) { bench_stop(); finished = true; race_quit(); place_car(c, 3.2f, 196, 3.14159f); }       /* from the raceway back to a street */
    }
    return jumped;
}

void bench_sample(float fps, float cpu_ms, float gpu_ms)
{
    if (scene < 0 || t < SETTLE) return;
    bench_row_t *r = &bench_row[scene];
    n++; sum_f += fps; sum_c += cpu_ms; sum_g += gpu_ms;
    r->cpu_max = fmaxf(r->cpu_max, cpu_ms); r->gpu_max = fmaxf(r->gpu_max, gpu_ms);
}
