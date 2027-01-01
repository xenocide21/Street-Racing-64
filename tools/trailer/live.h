/* The third trailer's footage of what the opening film's shots cannot play: police chases, derbies, pit stops, rallies. The game itself runs, always the same
   way, with the computer at the wheel, and only the camera differs: make DEFS="-DLIVE=CHASE ..." builds one scene, and the buttons held at the start (see
   rec.js) say which of the views below is recorded. The same moment can so be cut together from as many sides as one likes. */
#include "roads.h"
#include "hero.h"
#ifndef LIVE_PAINT
#define LIVE_PAINT 0
#define LIVE_NEON 0
#define LIVE_DECAL 0
#endif
#include "pc.h"
#ifdef SR_PC
#include <emscripten.h>
#endif
enum { CHASE, HIGHWAY_CHASE, RAM, HIDE, DERBY, RALLY, PITS, OUTDOORS };
typedef enum { V_GAME, V_ON, V_BY, V_FIX, V_ROUND, V_SWING } live_kind_t;
/* who the camera goes with and whom it looks at: 0 the player, 1 to 7 a rival, 10 to 14 a police car, 20 the nearest one that is still running */
typedef struct { live_kind_t kind; int on, at; float a[8], b[8], every, shake; bool hud; } live_view_t;
#ifndef FIX_A
#define FIX_A { 0 }, { 0 }
#endif
#ifndef FIX_B
#define FIX_B FIX_A
#endif
#ifndef FIX_C
#define FIX_C FIX_A
#endif
static const live_view_t LIVE_VIEW[] = {
    /*  0 */ { V_GAME, .hud = true },
    /*  1 */ { V_GAME },
    /*  2 */ { V_ON, 0, 0, { 1.5f, .75f, 6.4f, 0, .8f, -5, 1.0f }, { -1.5f, .75f, 6.8f, 0, .8f, -5, 1.0f }, 4, .3f },
    /*  3 */ { V_ON, 0, 0, { 3.6f, .9f, 6.6f, 0, .6f, 0, .95f }, { 1.4f, .6f, 7.6f, 0, .7f, 0, .95f }, 3, .3f },
    /*  4 */ { V_ON, 0, 0, { -3.4f, .7f, -4.6f, 0, .7f, 5, 1.0f }, { -2.2f, .6f, -5.2f, 0, .7f, 5, 1.05f }, 3, .3f },
    /*  5 */ { V_ON, 0, 0, { 2.1f, .5f, -2.5f, .7f, .5f, 4, 1.05f }, { 2.2f, .5f, -2.2f, .7f, .5f, 4, 1.05f }, 3, .4f },
    /*  6 */ { V_ON, 0, 0, { 9, 11, -17, 0, 0, 5, .95f }, { -7, 7, -13, 0, 0, 5, .95f }, 5, 0 },
    /*  7 */ { V_BY, 0, 0, { 5.0f, .7f, 1.5f, 0, .6f, 0, .85f }, { 5.0f, .7f, 1.5f, 0, .6f, 0, .8f }, 3, .2f },
    /*  8 */ { V_BY, 0, 0, { -5.4f, 1.0f, 1.9f, 0, .7f, 0, .65f }, { -5.4f, 1.0f, 1.9f, 0, .7f, 0, .75f }, 3.6f, .2f },
    /*  9 */ { V_ON, 20, 0, { 1.2f, 2.3f, -6.6f, 0, .8f, 0, .95f }, { -1.2f, 2.0f, -6.0f, 0, .8f, 0, .95f }, 4, .3f },
    /* 10 */ { V_ON, 20, 20, { -2.4f, .7f, 5.4f, 0, .8f, 0, .95f }, { 2.0f, .7f, 5.8f, 0, .8f, 0, .95f }, 3, .3f },
    /* 11 */ { V_ON, 0, 0, { 0, 19, -5, 0, 0, -1, .95f }, { 0, 15, -4, 0, 0, -1, .95f }, 4, 0 },
    /* 12 */ { V_ROUND, 0, 0, { 6.0f, 1.1f, 0, 0, .6f, 0, .95f }, { 5.4f, .8f, 0, 0, .6f, 0, .95f }, 8, .1f },
    /* 13 */ { V_ON, 0, 0, { 5, 30, -46, 0, 0, 14, .8f }, { -8, 26, -40, 0, 0, 14, .8f }, 8, 0 },
    /* 14 */ { V_FIX, 0, 0, FIX_A, 8, 0 },
    /* 15 */ { V_FIX, 0, 0, FIX_B, 8, 0 },
    /* 16 */ { V_FIX, 0, 0, FIX_C, 8, 0 },
    /* 17 */ { V_ON, 0, 0, { 0, 1.25f, .2f, 0, 1.0f, 12, 1.1f }, { 0, 1.25f, .2f, 0, 1.0f, 12, 1.1f }, 4, .3f },
    /* 18 */ { V_ON, 0, 0, { .3f, 1.75f, .8f, 0, .9f, -14, .95f }, { -.3f, 1.75f, .8f, 0, .9f, -14, .95f }, 4, .3f },
    /* 19 */ { V_ON, 1, 1, { 3.2f, .8f, 5.6f, 0, .6f, 0, .95f }, { -2.4f, .7f, 6.0f, 0, .6f, 0, .95f }, 3, .3f },
    /* 20 */ { V_ON, 0, 0, { 0, 4.6f, -10, 0, .4f, 6, .95f }, { 0, 3.4f, -8, 0, .5f, 6, 1.0f }, 3, .1f },
    /* the finale's: 21 to 24 round a car that stands, 25 and 26 follow the one that is being built, 26 to 31 for a picture that is taller than wide */
    /* 21 */ { V_ON, 0, 0, { 1.5f, .42f, 4.3f, 0, .62f, 0, .92f }, { -1.5f, .42f, 4.3f, 0, .62f, 0, .92f }, 12.8f, 0 },
    /* 22 */ { V_ON, 0, 0, { 4.6f, .5f, .9f, 0, .55f, .1f, .85f }, { 4.4f, .7f, -1.2f, 0, .55f, -.1f, .85f }, 12.8f, 0 },
    /* 23 */ { V_ON, 0, 0, { -2.4f, .8f, -4.2f, 0, .6f, 0, .9f }, { 1.6f, 1.0f, -4.4f, 0, .6f, 0, .9f }, 12.8f, 0 },
    /* 24 */ { V_ON, 0, 0, { -3.0f, 1.9f, 4.0f, 0, .55f, 0, .9f }, { -4.2f, 1.3f, 1.6f, 0, .55f, 0, .9f }, 12.8f, 0 },
    /* 25 */ { V_SWING, 0, 0, { 4.9f, 0, 0, 0, .55f, 0, .95f }, { 0 }, 999, .1f },
    /* 26 */ { V_SWING, 0, 0, { 7.0f, 1, 0, 0, .75f, 0, .95f }, { 0 }, 999, .1f },
    /* 27 */ { V_ON, 0, 0, { .8f, 2.0f, -7.6f, 0, 1.1f, 4, .95f }, { -.8f, 1.7f, -7.2f, 0, 1.1f, 4, 1.0f }, 6, .2f },
    /* 28 */ { V_ON, 0, 0, { .7f, .8f, 7.6f, 0, 1.0f, 0, .95f }, { -.7f, .6f, 7.0f, 0, 1.0f, 0, .95f }, 6, .3f },
    /* 29 */ { V_ON, 0, 0, { 2.6f, .6f, 5.6f, 0, .8f, 0, .95f }, { -2.6f, .6f, 5.6f, 0, .8f, 0, .95f }, 12.8f, 0 },
    /* 30 */ { V_ROUND, 0, 0, { 7.2f, 1.3f, 0, 0, .8f, 0, .9f }, { 6.6f, .9f, 0, 0, .8f, 0, .9f }, 16, 0 },
    /* 31 */ { V_ON, 0, 0, { 0, 15, -9, 0, 0, 3, .95f }, { 0, 11, -8, 0, 0, 3, .95f }, 5, 0 },
};
/* where V_SWING stands on every beat: the way round from the nose (in quarter circles), and how high */
#ifndef MORPH
#define MORPH 0
#endif
static void swing(float f, float *a, float *h, float *near)
{
    static const float K[13][3] = { { .55f, .55f, 0 }, { .75f, .45f, .7f }, { 1.2f, .5f, .5f }, { .45f, .5f, .3f }, { .28f, 1.7f, .5f }, { 1.62f, 1.3f, .2f }, { .3f, .5f, .8f }, { 1.7f, .7f, .6f }, { 1.05f, .8f, .2f }, { .55f, .9f, 0 }, { .95f, .8f, 0 }, { .8f, .4f, .2f }, { .5f, .55f, 0 } };
    const float t = f / 12.0f; int k = t < 0 ? 0 : t; float u = t < 0 ? 0 : t - k;
    if (k < 12) { u = CLAMP((u - .35f) / .65f, 0, 1); u = u * u * (3 - 2 * u); const float *p = K[k], *q = K[k + 1]; *a = p[0] + (q[0] - p[0]) * u; *h = p[1] + (q[1] - p[1]) * u; *near = p[2] + (q[2] - p[2]) * u; }
    else { const float b = t - 12; *a = .5f + (1 - cosf(b * .26f)) * -.55f + (b > 24.2f ? 0 : 0); *h = .75f - .3f * cosf(b * .4f); *near = .25f * (1 - cosf(b * .39f)); }
}
static int live_veh = -1;                /* whose engine is heard, if not the player's own */
#define LIVE_VIEWS (int)(sizeof LIVE_VIEW / sizeof *LIVE_VIEW)
static struct { int view, frame; float t, now; float x, z, y; bool begun; } live;        /* frame: thirtieths of a second; now: the same, with the halves that the version for computers draws */
#ifdef SR_PC
EM_JS(int, js_view, (void), { return window.liveView | 0; });
#endif
static bool live_hud(void) { return LIVE_VIEW[live.view].hud; }

static const car_t *live_car(int who)
{
    static int near; if (!who) return &car;
    if (who >= 10 && who < 15) return &police.cop[who - 10].c;
    if (who == 20) {
        float best = 1e9f; if (live.t == 0 || !police.cop[near].on || police.cop[near].out) for (int k = 0; k < MAX_COPS; k++) { const cop_t *q = &police.cop[k]; const float d = hypotf(q->c.x - car.x, q->c.z - car.z); if (q->on && !q->out && d < best) { best = d; near = k; } }
        return police.cop[near].on ? &police.cop[near].c : &car;
    }
    return derby.on ? derby.car[who].c : race.state != RACE_OFF && who < race.nr ? race.r[who].c : &car;
}

static float live_step(void)            /* the time a picture takes */
{
    if (!live.begun) {
        live.begun = true;
#ifdef SR_PC
        live.view = js_view();
#else
        const joypad_buttons_t h = joypad_get_buttons_held(JOYPAD_PORT_1); live.view = (h.d_up | h.d_left << 1 | h.c_left << 2 | h.c_right << 3 | h.z << 4) % LIVE_VIEWS;
#endif
        ride_t *r = &me.ride[me.cur];
#ifdef LIVE_DRESS       /* the finale: what the player's vehicle wears, as in -DLIVE_DRESS="r->kit=2;" ; HERO is the first car, fully built */
        LIVE_DRESS; for (int k = 0; k < 8; k++) r->part[k] = LIVE_PARTS; game_changed();
#else
        r->paint = LIVE_PAINT; r->neon = LIVE_NEON; r->kit = 2; r->wing = 2; r->wide = 2; r->rims = 2; r->decal = LIVE_DECAL; r->scoop = 1; for (int k = 0; k < 8; k++) r->part[k] = LIVE_PARTS; game_changed();
#endif
    }
    live.now += PC ? THIRTIETHS : 1; live.frame = live.now + .01f; const float t = (live.now - (PC ? THIRTIETHS : 1)) / 30.0f; (void)t; float dt = (PC ? THIRTIETHS : 1) / 30.0f;
#ifdef LIVE_SLOW         /* from, to and how slow */
    { static const float s[3] = { LIVE_SLOW }; if (t >= s[0] && t < s[1]) dt *= s[2]; }
#endif
    return dt;
}

#ifdef LIVE_PATH        /* the player's car along these places, and it stops at the last one */
static void live_drive(carinput_t *in)
{
    static const float P[][3] = { LIVE_PATH }; static int at; const int n = sizeof P / sizeof *P; *in = (carinput_t){ 0 }; if (at >= n) { in->handbrake = car.speed < 2; in->brake = car.speed > .5f; return; }
    const float dx = P[at][0] - car.x, dz = P[at][1] - car.z, d = hypotf(dx, dz); if (d < (at == n - 1 ? 2.2f : 5)) { at++; return; }
    float e = atan2f(dx, dz) - car.h - car.beta * .5f; while (e > 3.14159f) e -= 6.2831853f; while (e < -3.14159f) e += 6.2831853f;
    in->steer = CLAMP(e * 2.8f, -1, 1); float v = P[at][2]; if (at + 1 == n) v = fminf(v, sqrtf(2 * 6 * d)); else v = fminf(car.speed > P[at][2] ? sqrtf(P[at + 1][2] * P[at + 1][2] + 2 * 9 * d) : 99, fmaxf(v, sqrtf(P[at + 1][2] * P[at + 1][2] + 2 * 9 * d) * (P[at + 1][2] < v)));
    in->throttle = car.speed < v ? 1 : 0; in->brake = car.speed > v + 1 ? .9f : 0; in->nitro = in->throttle > 0 && fabsf(e) < .08f && d > 40;
}
#endif
#ifndef LIVE_LOST        /* so long before that they have lost it */
#define LIVE_LOST 0
#endif
#ifdef LIVE_PARADE      /* once it is hidden the police go by outside: when, along x, from z, towards -z, how fast */
static void live_parade(void)
{
    static const float q[4] = { LIVE_PARADE }; const float t = live.now / 30.0f - q[0];
    if (t < 0) { if (t > -LIVE_LOST) for (int k = 0; k < MAX_COPS; k++) police.cop[k].on = false; return; }       /* nobody has seen where it went */
    police.seen = false; police.hidden += (PC ? THIRTIETHS : 1) / 30.0f; police.heat = fmaxf(0, 1 - fmaxf(0, t - 1.5f) * .17f);
    for (int k = 0; k < 4; k++) {
        cop_t *c = &police.cop[k]; const float z = q[2] + k * 17 - q[3] * t, x = q[1] + (k & 1 ? 1.2f : -1.0f); c->on = true; c->out = false; c->called = c->siren = true; c->sees = false; c->lost = 9; c->hp = c->health = 100; if (c->veh == 0) c->veh = V_VIGILANTE;
        const float spin = c->c.spin_f; place_car_at(&c->c, x, city_surface(x, ON_GROUND, z).y, z, 3.14159f); c->c.vz = -q[3]; c->c.speed = q[3]; c->c.spin_f = c->c.spin_r = fmodf(spin + q[3] / 9.3f, 6.2831853f);
    }
}
#endif

#ifndef LIVE_BACK
#define LIVE_BACK 9
#endif
#ifdef LIVE_PACK        /* the police are right behind from this picture on, and whoever has fallen far back is again, every so many: from, every */
static void live_pack(void)
{
    static const int q[2] = { LIVE_PACK }; if (live.frame < q[0] || (live.frame - q[0]) % q[1]) return; const bool first = live.frame == q[0]; int n = 0;
    for (int k = 0; k < MAX_COPS; k++) {
        cop_t *c = &police.cop[k]; if (!c->veh || c->out) continue; const float back = LIVE_BACK + 7.5f * n, side = n & 1 ? 2.1f : -1.7f, s = sinf(car.h), o = cosf(car.h); n++;
        if (!first && c->on && hypotf(c->c.x - car.x, c->c.z - car.z) < 45) continue;
        const float x = car.x - s * back + o * side, z = car.z - o * back - s * side; float nx, nz, d; if (solid_collide(x, car.y, z, 1.6f, &nx, &nz, &d)) continue;
        c->on = c->called = c->siren = c->sees = c->chasing = true; c->rail = false; c->lost = c->back = c->stuck = c->wedged = 0; c->at = -1; place_car_at(&c->c, x, city_surface(x, car.y + 1, z).y, z, car.h); c->c.vx = car.vx; c->c.vz = car.vz; c->c.speed = car.speed; c->c.gear = car.gear > 1 ? car.gear : 2;
    }
    police.heat = 1; police.seen = true;
}
#endif

static float live_rand(int n) { n = n * 1103515245 + 12345; n ^= n >> 13; return ((n * 69069u >> 16) & 1023) / 1023.0f - .5f; }
static camera_t live_camera(float dt)
{
    const live_view_t *v = &LIVE_VIEW[live.view]; static float lag, road[24][2]; if (v->kind == V_GAME) return chase(false, dt);
    const bool cut = live.t == 0; if (cut && live.frame > 2) render_cut();
    const car_t *c = live_car(v->on), *look = v->at == v->on ? c : live_car(v->at); float u = CLAMP(live.t / v->every, 0, 1), k[8]; u = u * u * (3 - 2 * u); for (int i = 0; i < 8; i++) k[i] = v->a[i] + (v->b[i] - v->a[i]) * u;
    float e = c->h + (fabsf(c->beta) < 1.5f && c->speed > 4 ? c->beta * .5f : 0) - lag; while (e > 3.14159f) e -= 6.2831853f; while (e < -3.14159f) e += 6.2831853f; lag = cut ? c->h : lag + e * fminf(1, 6.5f * dt);
    const float s = sinf(lag), o = cosf(lag), rise = c->air > .1f ? 0 : -tanf(c->tpitch), sl = sinf(look == c ? lag : look->h), ol = cosf(look == c ? lag : look->h); float x, y, z, nx, nz, d, tx = look->x + sl * k[5] + ol * k[3], ty = look->y + k[4], tz = look->z + ol * k[5] - sl * k[3];
    if (v->kind == V_FIX) { x = k[0]; z = k[2]; y = city_surface(x, 0, z).y + k[1]; if (k[7] > 0) { tx = k[3]; tz = k[5]; ty = city_surface(tx, 0, tz).y + k[4]; } }
    else if (v->kind == V_SWING) { float a, h, near; swing(live.now - 1 - MORPH, &a, &h, &near); const int q_ = VEHICLES[live_veh < 0 ? 0 : live_veh].kind; const float r = k[0] + (q_ == KIND_MEDIUM ? 1.7f : q_ == KIND_SUV || live_veh == V_SANDSTORM || live_veh == V_RIDGEBACK ? .9f : 0) - near * (k[1] > 0 ? .3f : 1); a = lag + a * 1.5708f; x = c->x + sinf(a) * r; z = c->z + cosf(a) * r; y = c->y + h; }
    else if (v->kind == V_ROUND) { const float a = lag + .6f + live.t * .45f; x = c->x + sinf(a) * k[0]; z = c->z + cosf(a) * k[0]; y = c->y + k[1]; }
    else if (v->kind == V_BY) {         /* waits by the road, where the car will be after so many seconds: a[2] */
        if (cut) {
            const float far = c->speed * k[2] + 8; float h = c->h; live.x = c->x + sinf(h) * far; live.z = c->z + cosf(h) * far;
            if (race.state != RACE_OFF && !derby.on) race_point(race.r[0].at + far, &live.x, &live.z, &h);
            live.x += cosf(h) * k[0]; live.z -= sinf(h) * k[0]; live.y = city_surface(live.x, c->y, live.z).y + k[1];
        }
        x = live.x; z = live.z; y = live.y;
    } else { x = c->x + s * k[2] + o * k[0]; z = c->z + o * k[2] - s * k[0]; y = c->y + k[1] + rise * k[2] * (k[1] < 4); }
    if (y - c->y < 4 && v->kind != V_FIX) for (int i = 0; i < 3; i++) if (city_collide(x, y - .5f, z, .5f, &nx, &nz, &d)) { x += nx * d; z += nz * d; }
    y = fmaxf(y, city_surface(x, c->y + 1, z).y + .28f); if (v->kind != V_FIX) y = fminf(y, city_ceiling(x, c->y, z) - .3f);
    const float sh = v->shake * .05f + fminf(.09f, c->hit * .012f) + (c->nitro_on ? .02f : 0), jx = live_rand(live.frame) * sh, jy = live_rand(live.frame + 99) * sh;
    for (int q = 0; q < 24; q++) { road[q][0] = car.x + sinf(car.h) * (q - 8) * 12; road[q][1] = car.z + cosf(car.h) * (q - 8) * 12; } render_sight(road, v->kind != V_FIX && y - c->y > 6 ? 24 : 0);
    live.t += dt; if (live.t >= v->every) live.t = 0;
    return (camera_t){ x + jx, y + jy, z, tx + jx * 2, ty + jy * 2, tz, k[6] > .1f ? k[6] : 1, 0 };
}

/* the top lines of the picture, for the recorder: LIVE_BASE and the view as the take, and the frame */
static void live_mark(const carinput_t *in)
{
    if (PC) { (void)in; return; }        /* rec_pc.js needs no mark */
    const int st = CLAMP((int)(in->steer * 7.4f), -7, 7) + 8; const uint32_t code = 1u << 31 | (uint32_t)(LIVE_BASE + live.view) << 23 | (uint32_t)(live.frame & 1023) << 13 | st << 9 | (in->throttle > 0) << 8 | (in->brake > 0) << 7 | in->handbrake << 6 | in->nitro << 5 | 5;
    hud_flat(); hud_box(0, 0, 320, 4, RGBA32(0, 0, 0, 255)); for (int b = 0; b < 32; b++) if (code >> (31 - b) & 1) hud_box(32 + b * 8, 0, 40 + b * 8, 4, RGBA32(255, 255, 255, 255));
}

/* ================================================================ the finale */
#define BEAT_ 12                         /* pictures: 150 a minute */
#ifndef LIVE_FLARE
#define LIVE_FLARE .35f
#endif
#if MORPH || defined(SHOW)
#include "shop.h"
#endif
#if MORPH            /* from this picture on the first car is built, a part a beat, and then it is each of the thirty */
static const struct { uint8_t veh, paint, decal, col, kit, style, wide, wing, hood, rim, rims, neon, finish; } GARAGE_[29] = {
    { V_NORDEN, 1, 1, 2, 1, 0, 1, 4, 1, 1, 0, 1, 0 }, { V_ESTATE, 7, 3, 2, 1, 2, 1, 8, 2, 4, 2, 6, 0 }, { V_RANCHER, 14, 4, 0, 2, 1, 2, 0, 4, 6, 0, 0, 0 }, { V_OUTLAW, 6, 4, 0, 1, 1, 2, 3, 6, 1, 2, 5, 0 }, { V_WASP, 10, 11, 6, 0, 0, 0, 0, 0, 0, 0, 3, 0 },
    { V_PARCEL, 9, 17, 2, 1, 3, 2, 8, 0, 8, 2, 2, 0 }, { V_GRILLO, 5, 13, 2, 2, 0, 2, 8, 1, 2, 0, 3, 0 }, { V_TERRANE, 15, 15, 5, 1, 2, 2, 0, 1, 6, 1, 0, 0 }, { V_ARASHI, 1, 16, 8, 2, 3, 2, 7, 5, 3, 2, 1, 1 }, { V_HAULMASTER, 7, 5, 4, 1, 0, 2, 0, 4, 6, 0, 6, 0 },
    { V_N60, 6, 9, 0, 2, 2, 2, 5, 2, 4, 2, 5, 0 }, { V_COPPERHEAD, 0, 1, 2, 2, 1, 2, 4, 6, 1, 1, 0, 0 }, { V_TANUKI, 3, 14, 9, 2, 4, 2, 6, 3, 5, 5, 4, 2 }, { V_RIDGEBACK, 10, 12, 6, 2, 0, 2, 0, 4, 6, 1, 3, 0 }, { V_VIGILANTE, 7, 4, 4, 2, 3, 2, 3, 6, 7, 1, 6, 0 },
    { V_SANDSTORM, 15, 11, 6, 1, 2, 2, 0, 1, 1, 0, 0, 0 }, { V_KOMET, 2, 13, 7, 2, 2, 2, 7, 5, 8, 2, 7, 1 }, { V_KURIER, 11, 6, 4, 1, 4, 2, 8, 2, 3, 0, 5, 0 }, { V_RONIN, 9, 18, 8, 2, 4, 2, 6, 5, 2, 0, 2, 1 }, { V_IRONSIDE, 6, 10, 7, 2, 0, 2, 0, 4, 6, 3, 6, 0 },
    { V_YAMA, 8, 20, 1, 2, 1, 2, 9, 1, 4, 0, 1, 1 }, { V_SIDEWINDER, 0, 7, 4, 1, 0, 2, 0, 4, 1, 2, 5, 0 }, { V_GIPFEL, 14, 8, 2, 2, 3, 2, 0, 5, 7, 2, 1, 2 }, { V_MASTINO, 12, 19, 13, 2, 2, 2, 8, 3, 8, 2, 6, 1 }, { V_RAIJIN, 2, 1, 0, 2, 3, 2, 7, 5, 7, 0, 1, 0 },
    { V_FRECCIA, 7, 0, 2, 1, 4, 2, 6, 1, 3, 2, 6, 1 }, { V_COMET, 1, 6, 8, 2, 2, 2, 7, 0, 5, 0, 1, 1 }, { V_TEMPESTA, 10, 9, 6, 2, 4, 2, 7, 0, 7, 1, 3, 1 }, { V_IMPERATORE, 7, 0, 4, 2, 3, 2, 6, 0, 8, 2, 6, 2 } };
static void live_morph(drawcar_t *d)
{
    static look_t l; ride_t full = { 0 }, a = { .own = 1, .paint = 11 }, *r = &full; HERO; const int f = live.frame - 1 - MORPH, k = f < 0 ? -1 : f / BEAT_; int veh = V_TENSHI;
    if (k >= 0) { a.rim = r->rim; a.rims = r->rims; } if (k >= 1) a.wide = 2; if (k >= 2) { a.kit = 2; a.style = r->style; } if (k >= 3) { a.hood = r->hood; a.carbon |= CARBON_HOOD; } if (k >= 4) { a.wing = r->wing; a.carbon |= CARBON_WING; } if (k >= 5) { a.head = r->head; a.head_col = 2; }
    if (k >= 6) { a.tail = r->tail; a.exhaust = r->exhaust; } if (k >= 7) a.tint = r->tint; if (k >= 8) a.paint = r->paint; if (k >= 9) { a.decal = r->decal; a.decal_col = r->decal_col; } if (k >= 10) a.neon = r->neon; if (k >= 11) a = full;
    if (k >= 12 && k < 41) { const typeof(GARAGE_[0]) *g = &GARAGE_[k - 12]; veh = g->veh; a = (ride_t){ .own = 1, .paint = g->paint, .decal = g->decal, .decal_col = g->col, .kit = g->kit, .style = g->style, .wide = g->wide, .wing = g->wing, .hood = g->hood, .rim = g->rim, .rims = g->rims, .neon = g->neon, .finish = g->finish, .tint = 1 + k % 2, .head = 1 + k % 4, .tail = 1 + k % 4, .exhaust = 1 + k % 5, .carbon = k % 3 ? 0 : CARBON_HOOD }; }
    look_of(&l, &a); d->veh = live_veh = veh; d->look = &l; if (k < 0) d->look = (a.wide = 0, look_of(&l, &a), &l);
}
#endif
#ifdef SHOW             /* from this picture on it moves to the music: what the pumps do on each beat (stick x, y, hop), and what is open */
static const struct { int8_t x, y, hop, open; } DANCE[] = {
    { 0, 1, 0, 0 }, { 0, -1, 0, 0 }, { 0, 1, 0, 0 }, { 0, -1, 0, 0 },   { 1, 0, 0, 0 }, { -1, 0, 0, 0 }, { 1, 0, 0, 0 }, { -1, 0, 0, 0 },
    { 1, 1, 0, 0 }, { -1, 1, 0, 0 }, { -1, -1, 0, 0 }, { 1, -1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 1, 0 }, { 0, 0, 1, 0 }, { 0, 0, 1, 0 },
    { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, { 0, 0, 0, 3 }, { 0, 0, 0, 3 },     { 0, 0, 0, 7 }, { 0, 0, 0, 7 }, { 0, 0, 0, 7 }, { 0, 0, 0, 0 },
    { 0, 1, 1, 0 }, { 0, 0, 1, 0 }, { 0, 1, 1, 0 }, { 0, 0, 1, 0 },     { 1, 0, 1, 0 }, { -1, 0, 1, 0 }, { 0, 1, 1, 0 }, { 0, 0, 1, 0 } };
static void live_dance(float dt)
{
    const int f = live.frame - 1 - SHOW + 3, k = f < 0 ? 0 : f / BEAT_ % 32; if (f < 0) { hydro_drive(3, false, 0, 0, false, dt); open_set(0); open_step(dt); return; }
    const bool hold = DANCE[k].x || DANCE[k].y || DANCE[k].hop; hydro_drive(3, hold, DANCE[k].x, DANCE[k].y, DANCE[k].hop && f % BEAT_ < 2, dt); open_set(DANCE[k].open); open_step(dt);
}
#endif
static void live_cars(drawcar_t *cars, int *n)
{
#ifdef LIVE_ALONE
    *n = 1;
#endif
#if MORPH
    live_morph(&cars[0]);
#endif
#ifdef PARKED           /* others that stand around it: vehicle, look, x, z, heading */
    static const float P[][5] = { PARKED }; static look_t l[8];
    for (int k = 0; k < (int)(sizeof P / sizeof *P); k++) { look_random(&l[k], (int)P[k][1] * 977 + 5, 3); cars[(*n)++] = (drawcar_t){ .veh = P[k][0], .look = &l[k], .x = P[k][2], .z = P[k][3], .y = city_surface(P[k][2], car.y + 1, P[k][3]).y, .h = P[k][4], .keep = true, .beam = 0, .flare = .3f }; }
#endif
    (void)cars; (void)n;
}
