#include <libdragon.h>
#include <malloc.h>
#include <math.h>
#include "city.h"
#include "render.h"
#include "traffic.h"
#include "netplay.h"
#include "pits_show.h"
#include "pads.h"
#include "sound.h"
#include "hud.h"
#include "bench.h"
#include "derby_show.h"
#include "police_show.h"
#include "special.h"
#include "tune.h"
#include "tuner.h"
#include "awards.h"
#include "extras.h"
#include "game.h"
#include "ui.h"
#include "home.h"
#include "front.h"
#include "cine.h"
#include "hang.h"
#include "police.h"
#include "lowride.h"

#ifndef TRAFFIC
#define TRAFFIC 14
#endif
#define STEP (1.0f / 120)
#ifndef SHOWER
#define SHOWER 5.6f                    /* when the first shower comes: about a minute in */
#endif

/* read by tools/run.js straight out of RAM */
static volatile struct { uint32_t magic[2], n; float v[24]; } tele __attribute__((aligned(16))) = { { 0x53523634, 0x54454C45 }, 24, { 0 } };

static car_t car;
static int view;
static float cam_h, cam_x, cam_z, fov, shake;
/* for tests: make DEFS="-DSPOT=3,196,3.14" starts at that x, z and heading, a fourth number is the height to look down from (bridges);
   make DEFS="-DSTART_AT=0 -DCASH=9000 -DREP=300 -DRIDE=4 -DAUTOPILOT" starts at the first place on the map with that much
   money, and has the computer drive the player's car in races */
static void start(void)
{
#ifdef START_HIGHWAY
    game_go(WORLD_HIGHWAY);
#endif
#ifdef START_AIRPORT
    game_go(WORLD_AIRPORT);
#endif
#ifdef START_HILLS
    game_go(WORLD_HILLS);
#endif
    place_car(&car, 3.2f, 196, 3.14159f);
#ifdef START_ARENA      /* the dirt arena without a race; 2: with the ring and the scrap of the derby. Give it a SPOT, too */
    render_world(WORLD_DERBY); ring_use(START_ARENA == 2);
#endif
#ifdef SPOT
    { static const float at[4] = { SPOT }; place_car_at(&car, at[0], at[3] ? at[3] : ON_GROUND, at[1], at[2]); }
#ifdef SPEED             /* and at so many m/s */
    car.vx = sinf(car.h) * SPEED; car.vz = cosf(car.h) * SPEED;
#endif
#endif
#ifdef START_AT
    place_car(&car, places[START_AT].x, places[START_AT].z, places[START_AT].h);
#endif
    cam_h = car.h; cam_x = car.x; cam_z = car.z + 6;
}

#ifdef TOUR              /* for tests: with START_HILLS, START_HIGHWAY or START_AIRPORT, stops at every road for TOUR frames; TOUR_FROM: leaves out so many stops */
#ifndef TOUR_FROM
#define TOUR_FROM 0
#endif
#include "roads.h"
static void tour(void) { static int n; const int k = n++ / TOUR + TOUR_FROM; if (n % TOUR == 1) { const int r = k % road_count(); float x, z, h; road_at(r, road_length(r) * (k / road_count() & 1 ? .8f : .45f), road_half(r) * .4f, &x, &z, &h); place_car(&car, x, z, h); cam_h = h; } }
#endif
static float stick(int v) { float f = v / 78.0f, a = fabsf(f); a = a < 0.09f ? 0 : (a - 0.09f) / 0.91f; a = a > 1 ? 1 : a; a = 0.45f * a + 0.55f * a * a; return f < 0 ? -a : a; }

static void smoke_and_marks(const carinput_t *in, float dt)
{
    if (car.land > 1.5f) { sound_land(car.land); shake = fmaxf(shake, fminf(1, car.land * .16f)); for (int k = 0; k < 6; k++) { float a = k * 1.047f; fx_smoke(car.x + sinf(a), car.y + .1f, car.z + cosf(a), car.vx * .5f + sinf(a) * 2, .4f, car.vz * .5f + cosf(a) * 2, .4f, .5f, streets.dirt || streets.rally ? RGBA32(172, 132, 94, 140) : RGBA32(176, 172, 190, 120)); } }
    car.land = 0;
    static float acc; const bool dirt = streets.dirt || streets.rally; const color_t dust = dirt ? RGBA32(172, 132, 94, 170) : RGBA32(176, 172, 190, 150); float s = sinf(car.h), c = cosf(car.h); int g = city_surface(car.x, car.y, car.z).kind;
    for (int w = 0; w < 2; w++) {
        float o = w ? -.72f : .72f, x = car.x - s * 1.24f + c * o, z = car.z - c * 1.24f - s * o, m = car.air < .05f && (car.slip > .25f || (in->handbrake && car.speed > 4)) ? fmaxf(car.slip, .6f) : 0;
        fx_skid(w, x, car.y, z, c, -s, g == 2 ? 0 : m);
    }
    acc += dt * (car.air > .05f ? 0 : car.slip > .3f ? 24 * car.slip * rstats.detail : dirt && car.speed > 4 ? 7 * rstats.detail : 0);
    for (; acc > 1; acc -= 1) {
        float o = rand() & 1 ? .72f : -.72f, q = (rand() % 100) * .01f;
        fx_smoke(car.x - s * 1.4f + c * o, car.y + .1f, car.z - c * 1.4f - s * o, car.vx * .25f + (q - .5f) * 1.6f, .5f + q * .5f, car.vz * .25f - (q - .5f) * 1.6f, .38f, .75f + q * .4f, dust);
    }
    if (car.hit > 5) for (int k = 0; k < (THIRTIETHS < .75f ? 1 : 2); k++) { float q = (rand() % 100) * .01f - .5f, r = (rand() % 100) * .01f - .5f; fx_smoke(car.hx, car.y + .5f, car.hz, car.vx * .5f + q * 9, 2.5f + r * 3, car.vz * .5f + r * 9, .08f, .28f, RGBA32(255, 200, 90, 255)); }
}

/* the traffic, and in a shared city the other players */
static void on_the_road(const carspec_t *spec, bool racing, float dt)
{
    static meet_t who[2 * RACERS + MAX_VISITORS + MAX_COPS]; int n = 1; who[0] = (meet_t){ &car, spec, true, true };
    if (racing) for (int k = 1; k < race.nr; k++) who[n++] = (meet_t){ race.r[k].c, race.r[k].spec, !race.r[k].remote, race.r[k].human };
    n += rovers_meet(who + n); n += cops_meet(who + n); netplay_move(&car, spec, dt); n += netplay_meet(who + n);
    traffic_step(who, n, racing && !game_together(), dt);
}

static camera_t chase(bool back, float dt)
{
    static const struct { float dist, up, ahead, look; } V[3] = { { 5.7f, 1.95f, 4.5f, .95f }, { 8.2f, 3.0f, 5.0f, 1.0f }, { -0.75f, 1.22f, 14, 0.95f } };
    int v = view == 2 && back ? 0 : view;                 /* looking back from the bonnet: see it from in front */
    bool tall = VEHICLES[me.cur].kind == KIND_MEDIUM || VEHICLES[me.cur].kind == KIND_SUV || me.cur == V_SANDSTORM || me.cur == V_RIDGEBACK; float d = V[v].dist + (tall && v != 2 ? .7f : 0), sp = car.speed;
    /* swing toward where the car is going, not just where it points: a drift shows its side */
    float slide = fabsf(car.beta) < 1.5f ? car.beta * fminf(1, fmaxf(0, sp - 3) * .25f) : 0;      /* not when rolling backwards */
    float want = car.h + slide * 0.55f, e = want - cam_h; while (e > 3.14159f) e -= 6.2831853f; while (e < -3.14159f) e += 6.2831853f;
    cam_h += e * fminf(1, (view == 2 ? 30 : 6.5f) * dt); if (cam_h > 3.14159f) cam_h -= 6.2831853f; if (cam_h < -3.14159f) cam_h += 6.2831853f;
    float h = back ? car.h + 3.14159f : view == 2 ? car.h : cam_h, s = sinf(h), c = cosf(h);
    static float pull; float ax = car.nitro_on ? 1.1f : 0; pull += (ax - pull) * fminf(1, 3 * dt); if (v != 2) d += pull + sp * 0.012f;
    cam_x = car.x - s * d; cam_z = car.z - c * d;
    static float lift; float nx, nz, dep, squeeze = 0;
    if (d > 0 && streets.floors) {              /* thin walls, and all of them close: feel the way back from the car */
        cam_x = car.x; cam_z = car.z; const int n = d / .7f + 1;
        for (int k = 0; k < n; k++) { cam_x -= s * d / n; cam_z -= c * d / n; if (city_collide(cam_x, car.y, cam_z, .7f, &nx, &nz, &dep)) { cam_x += nx * dep; cam_z += nz * dep; } }
        squeeze = fmaxf(0, d - hypotf(cam_x - car.x, cam_z - car.z));
    } else if (d > 0 && city_collide(cam_x, car.y, cam_z, .7f, &nx, &nz, &dep)) {
        cam_x += nx * dep; cam_z += nz * dep;
        squeeze = fmaxf(0, d - hypotf(cam_x - car.x, cam_z - car.z));       /* no room behind the car: look over it instead */
    }
    if (streets.dirt && solid_collide(cam_x, car.y, cam_z, .3f, &nx, &nz, &dep)) squeeze = fmaxf(squeeze, 1.7f);       /* over the barriers of the ring, which are low */
    lift += (fminf(squeeze * .55f, 2.2f) - lift) * fminf(1, 6 * dt);
    static float near; near += (fminf(1, squeeze * .4f) - near) * fminf(1, 8 * dt);
    float ahead = V[v].ahead * (1 - near);                                  /* and keep the car in the picture */
    float f = 1.02f + fminf(sp, 70) * 0.0042f + (car.nitro_on ? .16f : 0); fov += (f - fov) * fminf(1, 5 * dt);
    shake = fminf(1, fmaxf(shake - dt * 3, car.hit * .06f)); float q = shake * .10f + (car.nitro_on ? .012f : 0) + fmaxf(0, sp - 45) * .0004f;
    float jx = ((rand() & 255) / 128.0f - 1) * q, jy = ((rand() & 255) / 128.0f - 1) * q;
    /* over hills: tip with the road, stay out of it, and let the car rise and fall a little in the picture */
    static float slope, high; float up = -tanf(car.tpitch) * cosf(h - car.h); if (car.air > .12f) up = slope;
    slope += (up - slope) * fminf(1, (v == 2 ? 14 : 5) * dt); if (fabsf(car.y - high) > 6) { high = car.y; slope = up; }
    high += (car.y - high) * fminf(1, (v == 2 ? 40 : 16) * dt);
    float y = fmaxf(high + V[v].up + (tall ? .5f : 0) + lift - slope * d * .8f, city_surface(cam_x, car.y, cam_z).y + .9f); y = fminf(y, city_ceiling(cam_x, car.y, cam_z) - .5f);
    return (camera_t){ cam_x + jx, y + jy, cam_z, car.x + s * ahead + jx, high + V[v].look + slope * ahead * .9f + jy * 2, car.z + c * ahead, fov, view == 2 ? 0 : car.roll * -.25f };
}

/* A heavy crash is seen from outside: from a free spot beside the car, which slides along with it and goes slowly round it.
   It starts in slow motion, except where others share the road. */
static float crash_t;

/* photo mode: the camera leaves the car and flies about near it */
static struct { bool on; float t, x, y, z, h, tilt; int zoom, open, pose; } photo;
static void photo_step(joypad_inputs_t j, joypad_buttons_t p, float dt)
{
    /* doors, hood and trunk; the hydraulics. L goes through them all, for those who look round with the D-pad */
    const int had = photo.open * 8 + photo.pose;
    if (p.l || pads_open()) { static const uint8_t NEXT[8] = { 1, 2, 4, 7, 7, 7, 7, 0 }; photo.open = NEXT[photo.open]; }
    if (!me.set.dpad) {
        photo.open ^= p.d_left * OPEN_DOORS | p.d_up * OPEN_HOOD | p.d_down * OPEN_TRUNK;
        if (p.d_right && me.ride[me.cur].hydro) { static const uint8_t POSES[4] = { 1, 2, 4, 5 }; photo.pose = (photo.pose + 1) % POSES[me.ride[me.cur].hydro]; }
    }
    if (had != photo.open * 8 + photo.pose) sound_play(SND_MOVE);
    if (me.set.dpad) { if (j.btn.d_left || j.btn.d_right) j.stick_x = j.btn.d_right ? 60 : -60; if (j.btn.d_up || j.btn.d_down) j.stick_y = j.btn.d_up ? 60 : -60; }
    photo.t += dt; if (p.a) { photo.zoom = (photo.zoom + 1) % 3; sound_play(SND_MOVE); }
    photo.h -= stick(j.stick_x) * 1.6f * dt; photo.tilt = CLAMP(photo.tilt + stick(j.stick_y) * 1.2f * dt, -1.1f, .8f);
    const float s = sinf(photo.h), c = cosf(photo.h), go = 5 * dt * (j.btn.c_up - j.btn.c_down), side = 5 * dt * (j.btn.c_left - j.btn.c_right); float nx, nz, d;
    photo.x += s * go + c * side; photo.z += c * go - s * side; photo.y += 3 * dt * (j.btn.r - j.btn.z);
    for (int k = 0; k < 2; k++) if (city_collide(photo.x, photo.y, photo.z, .5f, &nx, &nz, &d)) { photo.x += nx * d; photo.z += nz * d; }
    const float dx = photo.x - car.x, dz = photo.z - car.z, far = sqrtf(dx * dx + dz * dz); if (far > 22) { photo.x = car.x + dx * 22 / far; photo.z = car.z + dz * 22 / far; }
    photo.y = CLAMP(photo.y, city_surface(photo.x, photo.y, photo.z).y + .3f, fminf(car.y + 8, city_ceiling(photo.x, car.y, photo.z) - .4f));
}
static camera_t photo_camera(void) { static const float FOV[] = { 1.05f, .7f, .42f }; const float c = cosf(photo.tilt); return (camera_t){ photo.x, photo.y, photo.z, photo.x + sinf(photo.h) * c, photo.y + sinf(photo.tilt), photo.z + cosf(photo.h) * c, FOV[photo.zoom], 0 }; }
static float crash_slow(void) { return crash_t < 1.3f ? .2f : fminf(1, .2f + (crash_t - 1.3f) * 1.4f); }
static bool crash_camera(float dt, camera_t *cam)
{
    static bool on; static float at, far; if (car.wreck <= 0) { if (on) { cam_h = car.h; fov = 1.05f; } on = false; return false; }
    if (!on) {
        static const float TRY[] = { 2.3f, -2.3f, 1.5f, -1.5f, .8f, -.8f, 3.1f, 0 }; const float way = car.speed > 3 ? atan2f(car.vx, car.vz) : car.h; float best = -1; on = true;
        for (int k = 0; k < 8; k++) {
            const float a = way + TRY[k], s = sinf(a), c = cosf(a); float nx, nz, d, free = 0;
            for (float r = 2.5f; r <= 7.0f && !city_collide(car.x + s * r, car.y, car.z + c * r, .6f, &nx, &nz, &d); r += .75f) free = r;
            if (free > best + .5f) { best = free; at = a; }
        }
        far = fmaxf(3, best);
    }
    at += .30f * dt; float x = car.x + sinf(at) * far, z = car.z + cosf(at) * far, nx, nz, d; if (city_collide(x, car.y, z, .6f, &nx, &nz, &d)) { x += nx * d; z += nz * d; }
    const float q = fminf(1, car.hit * .05f) * .12f, jx = ((rand() & 255) / 128.0f - 1) * q, jy = ((rand() & 255) / 128.0f - 1) * q;
    const float y = fmaxf(car.y + 1.25f + .25f * crash_t, city_surface(x, car.y, z).y + .7f);
    const float under = city_ceiling(x, car.y, z) - .5f;
    *cam = (camera_t){ x + jx, fminf(y, under) + jy, z, car.x + jx, car.y + .75f + jy, car.z, .92f, .05f * sinf(at) }; return true;
}

/* with others about there can be more cars than the renderer takes: leaves out those too far off to be drawn */
static int in_reach(drawcar_t *c, int n, const camera_t *cam)
{
    int m = 0; for (int k = 0; k < n; k++) if (c[k].player || hypotf(c[k].x - cam->x, c[k].z - cam->z) < 235) { if (m != k) c[m] = c[k]; m++; }
    return m;
}

#ifdef LIVE
#include "../tools/trailer/live.h"
#endif
/* the numbers for the frame counter, the benchmark and tools/run.js */
static void report(const car_t *car, hudinfo_t *hi, float cpu, float time)
{
    const float gpu = render_gpu_ms();
    bench_sample(display_get_fps(), cpu, gpu);
    hi->cpu_ms += (cpu - hi->cpu_ms) * .15f; hi->gpu_ms += (gpu - hi->gpu_ms) * .15f; hi->fps = display_get_fps();
    const float v[24] = { hi->fps, hi->cpu_ms, hi->frame_ms, hi->gpu_ms, rstats.chunks + rstats.reflected, rstats.meshes, rstats.sprites, car->x, car->z, car->h, car->speed * 3.6f, car->beta * 57.3f, car->rpm, car->gear, rstats.detail, me.cash, game.mode, race.state, race.r[0].place, race.r[0].at, race.clock, game.aim * 57.3f, game.near, time };
#ifdef HEAP
    heap_stats_t hs; sys_get_heap_stats(&hs); ((float *)v)[14] = hs.used / 1024.0f; ((float *)v)[21] = hs.total / 1024.0f;
#ifdef COPS_NOW
    ((float *)v)[17] = police.heat; ((float *)v)[18] = police.most; ((float *)v)[19] = police.down;
#endif
#endif
    for (int k = 0; k < 24; k++) tele.v[k] = v[k];
    data_cache_hit_writeback((void *)&tele, sizeof tele);
}

/* malloc asks the system for a whole new piece when what it has at the end is too small, and does not add the two up: 90 KB could
   be refused with 110 KB left there. So it gets all there is at once, and never gives any of it back */
static void heap_settle(void)
{
    display_get_zbuf();                  /* comes from the other end, so it goes first */
    mallopt(M_TRIM_THRESHOLD, 16 << 20);
    for (int n = 2 << 20; n > 0; n -= 4096) { void *volatile p = malloc(n); free(p); }          /* volatile: or the compiler leaves both out */
}

int main(void)
{
    save_detect();                      /* before the kernel: see there */
    netplay_init();                     /* and this looks for a NetCart */
    pads_init();                        /* and for an OPX in the EXT port */
#ifdef LOG
    debug_init_isviewer();              /* make DEFS=-DLOG: not together with the kernel, for the same reason */
#else
    timer_init();                       /* first, or the idle thread sleeps through its interrupts */
    kernel_init();                      /* waiting then parks the CPU in the idle thread, which emulators can skip over */
    /* The idle thread begins by loading its global pointer again, in two steps and with interrupts on (libdragon's
       __kthread_boot). An interrupt between the two crashes the game at the first wait, before there is a picture; whether
       the first DMA ends just then depends on how the build fell out. So it begins here, with nothing else going on. */
    kthread_sleep(TICKS_FROM_MS(1));
#endif
    assertf(is_memory_expanded(), "This game needs the Expansion Pak");
    dfs_init(DFS_DEFAULT_LOCATION); asset_init_compression(2);
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, 
#ifdef NO_DEDITHER
        FILTERS_RESAMPLE_ANTIALIAS
#else
        FILTERS_RESAMPLE_ANTIALIAS_DEDITHER       /* the VI smooths out the dots of the 16-bit picture */
#endif
        );
    display_set_fps_limit(30);
    rdpq_init(); joypad_init();
#ifdef LOG
    timer_init();
#endif
    t3d_init((T3DInitParams){});         /* before anything records Tiny3D commands */
    city_load(); render_init(); hud_init(); sound_init();
    game_init(); heap_settle();
    start(); traffic_init(TRAFFIC, 22); fov = 1.05f;

    static drawcar_t cars[2 * RACERS + MAX_VISITORS + MAX_COPS + MAX_TRAFFIC + NUM_VEHICLES];
    hudinfo_t hi = { .note = "START: PAUSE AND CONTROLS", .note_t = 6 };
#ifdef AUTOBENCH
    bench_start();                      /* make BENCH=1: goes straight into the benchmark */
#endif
    bool lined_up = false, low = false;      /* low: the stick works the hydraulics */
#if !defined(START_AT) && !defined(START_RACE) && !defined(START_DERBY) && !defined(AUTOBENCH) && !defined(SPOT) && !defined(NO_FILM)
    if (hang_seen & HANG_FILM) { front_place(&car); traffic_init(TRAFFIC, 40); front_reveal(false); } else cine_start(CINE_FILM);
#endif
    float acc = 0, time = 0, blur = 0; uint32_t prev = get_ticks_us();
    for (;;) {
        uint32_t now = get_ticks_us(); float dt = fminf((now - prev) * 1e-6f, 0.1f); prev = now; PC_ONLY(dt = pc_time(dt);)
        joypad_poll(); pads_poll(dt);
#ifdef LIVE
        dt = live_step();
#endif
        joypad_inputs_t j = joypad_get_inputs(JOYPAD_PORT_1); joypad_buttons_t p = joypad_get_buttons_pressed(JOYPAD_PORT_1);
        { joypad_buttons_t held = j.btn; pads_buttons(&held, &p, (game.mode == G_FREE || game.mode == G_RACE) && !hi.paused && !cine_on() && bench_scene() < 0 && !bench_done()); j.btn = held; }
        netplay_receive(dt);
#ifdef TOUR
        tour();
#endif
        if (cine_on()) {
            pads_rumble(0, 0);
            const bool skip = p.start || (cine_demo() && p.a);
            if (!skip && cine_frame(dt)) {
                render_end(); mixer_try_play(); report(&car, &hi, (get_ticks_us() - now) * 1e-3f - rstats.wait_ms, now * 1e-6f); continue;
            }
            cine_stop(); if (world_now != WORLD_CITY) render_world(WORLD_CITY); render_cut();
            front_place(&car); traffic_init(TRAFFIC, 40); front_reveal(!skip); p = (joypad_buttons_t){ 0 };
        }
        if (game.mode == G_FRONT) {
            if (front_skipped() || sound_music_over()) sound_music(MUSIC_TITLE);         /* the film's own music rings out first */
            if (game.page == FRONT_TITLE && front_idle() > 30 && game.fade <= 0 && !(hang_seen & HANG_DEMO)) { cine_start(CINE_DEMO); continue; }
        } else sound_music(MUSIC_NONE);
        static bool from_title; if (game.bench) { game.bench = false; from_title = true; view = 0; game.mode = G_FREE; game_go(WORLD_CITY); bench_start(); }
        if (bench_done() || bench_scene() >= 0) { if (p.start || p.b) { bench_stop(); race_quit(); game.mode = G_FREE; if (from_title) game_title(); else start(); } p = (joypad_buttons_t){ 0 }; j = (joypad_inputs_t){ 0 }; }
        bool menu = game.mode != G_FREE && game.mode != G_RACE, still = hi.paused;
        if (p.start && !menu && !hi.paused) { hi.paused = still = true; pause_open(); p = (joypad_buttons_t){ 0 }; sound_play(SND_MOVE); }
        const bool racing_now = game.mode == G_RACE;
        if (game.online && netplay.on && hi.paused) still = false;     /* the others drive on */
        if (hi.paused && game_cut_off()) hi.paused = still = false;
        if (!hi.paused) photo.on = false;
        if (photo.on) { photo_step(j, p, dt); if (p.b || p.start) { photo.on = hi.paused = false; sound_play(SND_MOVE); } p = (joypad_buttons_t){ 0 }; }
        else if (hi.paused) {
            static int wx, wy; int nx = j.stick_x > 45 ? 1 : j.stick_x < -45 ? -1 : 0, ny = j.stick_y < -45 ? 1 : j.stick_y > 45 ? -1 : 0, dx = nx != wx ? nx : 0, dy = ny != wy ? ny : 0; wx = nx; wy = ny;
            if (p.d_down || p.d_up) dy = p.d_down ? 1 : -1; if (p.d_left || p.d_right) dx = p.d_right ? 1 : -1; if (dy) dx = 0;
            pause_does_t what = pause_step(p, dx, dy, racing_now); if (what != PAUSE_STAY && what != PAUSE_PHOTO) hi.paused = false;
            switch (what) {
            case PAUSE_ROUTE: case PAUSE_ROAD: game_back(&car); pits.car[0].state = PIT_RACING; cam_h = car.h; break;
            case PAUSE_PHOTO: photo = (typeof(photo)){ .on = true, .x = cam_x, .y = car.y + 1.6f, .z = cam_z, .h = atan2f(car.x - cam_x, car.z - cam_z), .tilt = -.12f }; break;
            case PAUSE_AGAIN: game_again(); break;
            case PAUSE_LEAVE: game_leave_race(); break;
            case PAUSE_START: if (cops_chase()) { strcpy(game.note, "LOSE THE POLICE FIRST"); game.note_t = 3; } else if (game.area != WORLD_CITY) { game_arrive(&car); cam_h = car.h; } else start(); break;
            case PAUSE_BENCH: if (game.online) break; if (cops_chase()) { strcpy(game.note, "LOSE THE POLICE FIRST"); game.note_t = 3; break; } from_title = false; view = 0; game_go(WORLD_CITY); bench_start(); break;
            case PAUSE_TITLE: game_title(); break;
            default: break;
            }
            p = (joypad_buttons_t){ 0 };
        } else if (bench_scene() < 0) {
            gmode_t was = game.mode; const int there = world_now; if (car.wreck > 0) p.a = 0; still = game_step(&car, p, j.btn.r, j.stick_x, j.stick_y, dt);
            if (was == G_FRONT && game.mode != G_FRONT) { cam_h = car.h; hi.note = "START: PAUSE AND CONTROLS"; hi.note_t = 6; }
            if (was != game.mode && (game.mode == G_RACE || game.mode == G_SHOP || was == G_SHOP || was == G_HOME)) cam_h = car.h;
            if ((was == G_RESULTS && game.mode == G_RACE) || there != world_now) cam_h = car.h;
        }
        carinput_t own;
        /* the D-pad layout: it steers, and L is a second Z. What those did otherwise is in the options */
        const bool pad = me.set.dpad; static float pad_steer; const int dir = pad ? j.btn.d_left - j.btn.d_right : 0; pad_steer = still || menu ? 0 : dpad_steer(pad_steer, dir, dt);
        const bool pedals = bench_scene() < 0 && pads_drive(&own);
#ifdef SHOW
        live_dance(dt);
#else
        {   /* what is open, and the hydraulics: for the eye only */
            const int hydro = me.ride[me.cur].hydro; const bool shopping = game.mode == G_SHOP && !hi.paused; int v; ride_t r;
            low = false; open_set(photo.on ? photo.open : shopping ? shop_opens() : 0); open_step(dt);
            if (photo.on) hydro_hold(hydro, photo.pose, dt);
            else if (shopping && shop_shows_hydro()) { shop_preview(&v, &r); hydro_show(r.hydro, now * 1e-6f, dt); }
            else if (!hi.paused) {
                low = hydro && game.mode == G_FREE && !still && bench_scene() < 0 && fabsf(car.speed) < 1.2f && car.wreck <= 0 && (pedals ? own.handbrake && own.throttle < .1f && own.brake < .1f : j.btn.z && !j.btn.a && !j.btn.b);
                hydro_drive(hydro, low, stick(j.stick_x), stick(j.stick_y), low && (pedals ? own.nitro : j.btn.r), dt);
            }
        }
#endif
        if (p.l && !photo.on && !pad) front_perf = !front_perf;
        hi.perf = front_perf;
        if (!menu && p.c_up) view = (view + 1) % 3;
        if (!menu && !hi.paused && p.d_up && !pad && me.ride[me.cur].stereo) { me.radio ^= 1; hi.note = me.radio ? "STEREO ON" : "STEREO OFF"; hi.note_t = 1.4f; }
        const carspec_t *spec = bench_scene() >= 0 ? &CAR_TUNES[TUNE_STOCK] : derby.on ? &derby.car[0].now : pits.on ? &pits.car[0].now : &game.spec;
        carinput_t in = { .steer = pad && fabsf(pad_steer) > fabsf(stick(j.stick_x)) ? pad_steer : -stick(j.stick_x), .throttle = j.btn.a, .brake = j.btn.b, .handbrake = j.btn.z || (pad && j.btn.l), .nitro = j.btn.r };
        if (pedals) { if (pad && fabsf(pad_steer) > fabsf(own.steer)) own.steer = pad_steer; in = own; }
        if (menu || hi.paused) in = (carinput_t){ 0 };
        if (low) in = (carinput_t){ .handbrake = true };
        /* a city with others in it never stands still: reading the map or a menu, the player pulls up */
        const bool city = game_together() && netplay.on && world_now == game.area;
        if (city && (game.mode == G_MAP || game.mode == G_RACEWAY || game.mode == G_BOWL || game.mode == G_CUP || game.mode == G_ENDURO || game.mode == G_STORY || (hi.paused && game.mode == G_FREE))) {
            const float v = car.vx * sinf(car.h) + car.vz * cosf(car.h); still = false; in.brake = v > 1 ? 1 : 0; in.throttle = v < -1 ? .4f : 0; in.handbrake = fabsf(v) <= 1;
        }
        const bool racing = race.state != RACE_OFF, drag = racing && race_drag(&EVENTS[race.event]);
        if (drag) { in.manual = true; in.handbrake = false; in.up = pedals ? own.up : p.z || (pad && p.l); }
        if (racing && contest_waits() && !still && !menu) {        /* against the light: the player says when */
#ifdef AUTOPILOT
            in.up = race.clock > .25f; in.throttle = car.rpm < game.spec.redline * .67f;
#endif
            if (in.up) contest_launch();
            in.up = false;
        }
        const bool grid = racing && (race.state == RACE_GRID || contest_waits());

        const float real = dt; static bool wrecked; if (car.wreck > 0) { crash_t = wrecked ? crash_t + real : 0; if (!still && !game.online && bench_scene() < 0) dt *= crash_slow(); } wrecked = car.wreck > 0;
        if (!still) {
            time += dt; hi.note_t -= dt;
            if (bench_scene() >= 0 && !bench_race()) { if (bench_step(&car, &in, dt)) { cam_h = car.h; traffic_init(TRAFFIC, 22); } acc = 0; }
            else {
                if (bench_race()) bench_step(&car, &in, dt);
#ifdef AUTOPILOT
                if (racing) race_autopilot(&in);
#ifdef COPS_NOW
#ifndef COPS_RAM
#define COPS_RAM 0
#endif
                if (cops_chase() && !racing) police_robot(&car, spec, COPS_RAM, &in, dt);
#endif
#endif
                if (game.mode == G_RESULTS || bench_race()) { race_autopilot(&in); in.nitro = false; }
#if defined(LIVE) && MORPH
                in.nitro = false;
#endif
#ifdef LIVE_PATH
                live_drive(&in);
#endif
#ifdef LIVE_PITS
                { float fast = 99; if (!pits_steer(0, &in, &fast, dt) && car.speed > fast) { in.throttle = in.nitro = 0; in.brake = 1; } }
#endif
                derby_drive_player(&in); pits_drive_player(&in, in.throttle > .5f);
                if (grid) { car.rpm += (900 + (drag ? spec->redline : 5200) * in.throttle - car.rpm) * fminf(1, (drag ? 1.7f : 6) * dt); acc = 0; lined_up = true; }        /* rev all you like */
                else {
                    if (lined_up && drag) { float t = car.rpm / spec->redline; car_call(&car, t < LAUNCH_LO ? CALL_EARLY : t > LAUNCH_HI ? CALL_LATE : CALL_PERFECT); if (car.call == CALL_LATE) car.shift = .35f; }      /* too much: the wheels spin */
                    lined_up = false;
                }
                const float step = PC ? pc_step(dt) : STEP; if (!grid) for (acc = PC ? dt : acc + dt; acc >= step * (PC ? .5f : 1); acc -= step) {
                    ground_t g = city_surface(car.x, car.y, car.z);
                    car_step(&car, spec, &in, ground_grip(g.kind), &g, solid_collide, step);
                    in.up = false;
                }
            }
            if (!menu && bench_scene() < 0 && !grid && game_stuck(&car, &in, dt)) { game_back(&car); cam_h = car.h; }
            static float others[MAX_TRAFFIC][2]; int nother = 0;
            if (racing) { static obstacle_t road[MAX_TRAFFIC + MAX_COPS]; int n; traffic_obstacles(road, &n); n += cops_obstacles(road + n); race_step(dt, road, n); }
            if (game_drives() && !game.quick && !extras && bench_scene() < 0) { traffic_positions(others, &nother); awards_drive(&car, dt, (const float (*)[2])others, nother); }
            if (extra_on(EXTRA_NITROUS) && bench_scene() < 0) car.nitro = 1;
            cops_step(&car, spec, false, dt);
#ifdef LIVE_PACK
            live_pack();
#endif
#ifdef LIVE_PARADE
            live_parade();
#endif
            on_the_road(spec, racing, dt); cops_effects(dt);
            smoke_and_marks(&in, dt); if (derby.on) derby_effects(dt); pits_effects(dt); fx_step(dt);
        } else { cops_step(&car, spec, true, dt); if (city) on_the_road(spec, false, dt); }
        if (still || menu || bench_scene() >= 0) pads_rumble(0, 0);
        else pads_rumble(car.wreck > 0 ? .15f + car.hit * .05f : shake, car.air > .05f ? 0 : fmaxf(car.slip > .25f && car.speed > 3 ? car.slip * .4f : 0, car.nitro_on ? .3f : 0));
        blur += ((car.nitro_on && car.speed > 12 ? 1 : fminf(.55f, fmaxf(0, car.speed - 52) * .03f)) - blur) * fminf(1, 6 * dt);
        const bool tested = game.mode == G_SHOP && shop_tuning(), pull = tested && dyno_on() && !hi.paused;
        const float spins = special_revs(); if (spins > 0) car.rpm = spins;
        if (pull) { car.rpm = dyno_revs(); dyno_smoke(&car, dt); fx_step(dt); }
        /* at the dealer and in the garage, R revs the vehicle that is looked at */
        static float revs; int show = me.cur; ride_t unused; bool rev = false;
        if (!hi.paused && (game.mode == G_HOME || (game.mode == G_SHOP && !tested)) && game.fade < .1f) {
            if (game.mode == G_HOME) show = home_vehicle(); else shop_preview(&show, &unused);
            revs += ((j.btn.r ? VEHICLES[show].spec.redline : 700) - revs) * fminf(1, (j.btn.r ? 2.4f : 2.8f) * dt); rev = j.btn.r || revs > 1000;
        } else revs = 700;
        if (rev) { car_t c = car; c.rpm = revs; c.slip = c.speed = 0; c.nitro_on = false; sound_car(&c, show, j.btn.r ? 1 : 0, false); }
        else
#ifdef LIVE
        sound_car(&car, live_veh >= 0 ? live_veh : me.cur, in.throttle, hi.paused || still);
#else
        sound_car(&car, me.cur, pull ? dyno_gas() : spins > 0 ? 1 : in.throttle, hi.paused || (still && !pull && spins <= 0) || game.mode == G_FRONT);
#endif
        {   /* boost comes with the revs while the throttle is open, and goes when it shuts or the clutch is in */
            carspec_t other; const carspec_t *q = spec; float psi = bench_scene() >= 0 ? 0 : game.psi, rpm = car.rpm, flow = pull ? dyno_gas() : hi.paused || still ? 0 : car.shift > 0 ? 0 : in.throttle;
            if (rev) { other = tuned_spec(show, &me.ride[show], P_STREET); q = &other; psi = me.ride[show].own ? ride_psi(show, &me.ride[show], P_STREET) : 0; rpm = revs; flow = j.btn.r; }
            float want = psi > 0 ? flow * car_boost(q, rpm) : 0; game.boost += (want - game.boost) * fminf(1, (want > game.boost ? 5 : 9) * dt);
            if (!hi.paused) sound_turbo(game.boost, psi, flow);
        }
        const car_t *closest = NULL; float cd = 60; int cv = 0;
        if (racing && !still) for (int k = 1; k < race.nr; k++) { float d = hypotf(race.r[k].c->x - car.x, race.r[k].c->z - car.z); if (d < cd) { cd = d; closest = race.r[k].c; cv = race.r[k].veh; } }
        if (derby.on && !still) for (int k = 1; k < DERBY_CARS; k++) { const car_t *c = derby.car[k].c; const float d = hypotf(c->x - car.x, c->z - car.z); if (d < cd && !derby.car[k].out) { cd = d; closest = c; cv = derby.car[k].veh; } }
        if (!racing && !still) for (int k = 0; k < RACERS - 1; k++) { const cop_t *q = &rover[k]; const float d = hypotf(q->c.x - car.x, q->c.z - car.z); if (q->on && d < cd) { cd = d; closest = &q->c; cv = q->veh; } }
        if (!still) { const car_t *c = cops_engine(&car, &cd, &cv); if (c) closest = c; }
        static bool horned; if (pads_on()) horned = true; if (horned)          /* no memory for it without such a controller */
            sound_horn(me.cur, pads_horn() && !still && !menu && !hi.paused && (game_drives() || game.mode == G_RACE) && bench_scene() < 0 && !cine_on(), dt);
        cops_sound(&car, cam_h, still || menu || hi.paused);
        sound_rival(closest, cv, cd, closest ? CLAMP(((closest->z - car.z) * sinf(cam_h) - (closest->x - car.x) * cosf(cam_h)) / (cd + 4), -1, 1) : 0);
        sound_radio(me.radio && !hi.paused && game.mode != G_FRONT && game.mode != G_SHOP && game.mode != G_HOME ? .09f + .055f * me.ride[me.cur].stereo : (game.mode == G_SHOP || game.mode == G_HOME) && !pull && !rev ? .16f : 0);
        mixer_try_play();

        const float time_now = get_ticks_us() * 1e-6f; camera_t cam; if (photo.on) cam = photo_camera(); else if (!game_camera(&car, time_now, &cam) && !crash_camera(hi.paused ? 0 : real, &cam)) cam = chase(j.btn.c_down && !menu, dt);
#ifdef LIVE
        cam = live_camera(dt); if (!live_hud()) render_holos(NULL, 0);
#endif
        int n = 0;
        static look_t mine, theirs[RACERS]; static int styled = -1; int veh = me.cur; ride_t ride = me.ride[me.cur];
        if (game.mode == G_SHOP) shop_preview(&veh, &ride);
        look_of(&mine, &ride);
        if (extra_on(EXTRA_RAINBOW)) { const float a = time_now * 1.7f; mine.paint = mine.paint2 = RGBA32(128 + 120 * sinf(a), 128 + 120 * sinf(a + 2.094f), 128 + 120 * sinf(a + 4.189f), 255); mine.neon = mine.paint; }
        cars[n++] = (drawcar_t){ .veh = veh, .look = &mine, .x = car.x, .y = car.y, .z = car.z, .h = car.h, .pitch = car.pitch, .roll = car.roll, .tpitch = car.tpitch, .troll = car.troll, .steer = car.steer, .spin_f = car.spin_f, .spin_r = car.spin_r,
                                 .brake = in.brake || in.handbrake, .nitro = car.nitro_on, .player = true, .beam = .62f };
        car_flipped(&car, &cars[0].x, &cars[0].y, &cars[0].z, &cars[0].troll);
        lowride_pose(&cars[0]); if (game.mode == G_SHOP && shop_lamps_off()) { cars[0].dark = true; cars[0].beam = 0; }
        if (tested) dyno_pose(&cars[0], time_now);
        if (derby.on) { derby_worn(&cars[0], 0); n += derby_cars(cars + n); }
        if (!racing || derby.on) styled = -1;
        else {
            if (styled != race.event + (race.event == BOSS ? race.r[1].veh * 1000 : 0)) { styled = race.event + (race.event == BOSS ? race.r[1].veh * 1000 : 0); for (int k = 1; k < race.nr; k++) if (race_field.on && race.r[k].human) look_of(&theirs[k], &netplay.player[netplay_seat(race.r[k].id)].ride); else look_random(&theirs[k], race.event * 131 + race.r[k].id * 977, fminf(3, EVENTS[race.event].tier + (EVENTS[race.event].hard > .6f))); if (race.event == DUEL) theirs[1] = game.rival; }
            for (int k = 1; k < race.nr; k++) { race_size(k, theirs[k].kit, theirs[k].wide);
                const car_t *c = race.r[k].c; const carinput_t *q = &race.r[k].in;
                cars[n++] = (drawcar_t){ .veh = race.r[k].veh, .look = &theirs[k], .x = c->x, .y = c->y, .z = c->z, .h = c->h, .pitch = c->pitch, .roll = c->roll, .tpitch = c->tpitch, .troll = c->troll, .steer = c->steer, .spin_f = c->spin_f, .spin_r = c->spin_r,
                                         .brake = q->brake > 0 || q->handbrake, .nitro = c->nitro_on, .beam = .45f };
                car_flipped(c, &cars[n - 1].x, &cars[n - 1].y, &cars[n - 1].z, &cars[n - 1].troll);
            }
            pits_cars(cars, n);
        }
        if (game.mode == G_HOME) n = home_cars(cars);
        else { if (!racing) n += rovers_cars(cars + n, theirs); n += cops_cars(cars + n); n += netplay_cars(cars + n, cam.x, cam.z); { const int k = n; n += traffic_draw(cars + n); if (extra_on(EXTRA_FOWL)) for (int i = k; i < n; i++) cars[i].fowl = cars[i].dark = true; } if (game_together()) n = in_reach(cars, n, &cam); }
        {   /* showers: a minute or so of rain, then a few dry ones; the benchmark stays dry so that its numbers compare */
            static float sky; if (!netplay.on || netplay.host) sky = 0; else if (fabsf(time + sky - netplay.sky) > 1.5f) sky = netplay.sky - time;      /* the host's weather */
            static float wet; const bool dry = bench_scene() >= 0 || (world_now != WORLD_CITY && world_now != WORLD_HILLS && world_now != WORLD_HIGHWAY && world_now != WORLD_AIRPORT) || (menu && game.mode != G_RESULTS);
            float want = dry || city_roofed(cam.x, cam.y, cam.z) ? 0 : CLAMP(sinf((time + sky) * .021f + SHOWER) * 2.4f - 1.3f, 0, .8f); wet = dry ? 0 : wet + (want - wet) * fminf(1, 4 * dt); render_rain(wet);
        }
        render_title(game.mode == G_FRONT);
#ifdef LIVE
        live_cars(cars, &n); if (MORPH) blur = 0;
        for (int k = 0; k < n; k++) { const float far = hypotf(cars[k].x - cam.x, cars[k].z - cam.z); if (far < 60 && !cars[k].far) cars[k].keep = true; if (k < 9) cars[k].flare = LIVE_FLARE; }
#endif
        render_scene(&cam, cars, n, time, blur);
#ifdef LIVE
        render_sight(NULL, 0);
#endif
        if (racing && race.lost) car.lost = true;
        hud_frame(); front_frame(); if (photo.on) hud_photo(photo.t, me.ride[me.cur].hydro, me.set.dpad); else
#ifdef LIVE
        if (live_hud())
#endif
        hud_draw(&car, spec, &hi);
        car.lost = false;
        if (bench_scene() >= 0) game.fade = 0;
        ui_fade();
#ifdef LIVE
        live_mark(&in);
#endif
        if (game.online) race.r[0].in = in;
        netplay.where = !game.online || game.mode == G_FRONT || world_now == WORLD_HALL ? AT_NOWHERE : world_now == WORLD_CITY ? AT_CITY : world_now == WORLD_HILLS ? AT_HILLS : world_now == WORLD_HIGHWAY ? AT_HIGHWAY : world_now == WORLD_AIRPORT ? AT_AIR : world_now == WORLD_DRIFT ? AT_GROUNDS : world_now == WORLD_RALLY ? AT_PARK : AT_TRACK;
        netplay.free = game_together() && game.mode == G_FREE && !hi.paused && game.fade < .1f;
        netplay_send(dt, &car, &in, time);
        render_end();
        pads_poll_ahead();
        mixer_try_play();

        report(&car, &hi, (get_ticks_us() - now) * 1e-3f - rstats.wait_ms, time);
    }
}
