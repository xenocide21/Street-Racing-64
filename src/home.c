#include <math.h>
#include <stdio.h>
#include "pads.h"
#include "home.h"
#include "city.h"
#include "game.h"
#include "hud.h"
#include "shop.h"
#include "sound.h"
#include "tune.h"
#include "ui.h"

/* the hall, as tools/gen_hall.py builds it */
#define BAYS  15                /* on each side */
#define BAY   4.6f
#define ROW   9.3f              /* from the middle of the hall to the middle of a parked car */
_Static_assert(NUM_VEHICLES <= 2 * BAYS, "the hall is full: make it longer");

static int own[NUM_VEHICLES], count, at;        /* what stands there, in order; the one looked at */
static look_t looks[NUM_VEHICLES];
static float ex, ez, tx, tz; static bool cut;   /* the camera on its way: where it is, what it looks at */
static float picked;                            /* seconds since the player chose this one */
static carspec_t spec; static float to100; static int perf;

static void facts(void) { int v = own[at]; spec = ride_spec(v, &me.ride[v]); to100 = shop_to100(&spec); perf = score_perf(&spec); }

int home_vehicle(void) { return own[at]; }

void home_open(void)
{
    /* a class at a time, the cheapest first, as at the dealer's */
    count = 0;
    #define RANK(v) (VEHICLES[v].kind * 100000000LL + VEHICLES[v].tier * 10000000LL + VEHICLES[v].price)
    for (int v = 0; v < NUM_VEHICLES; v++) if (me.ride[v].own) { int k = count++; for (; k && RANK(own[k - 1]) > RANK(v); k--) own[k] = own[k - 1]; own[k] = v; }
    at = 0; for (int k = 0; k < count; k++) { look_of(&looks[k], &me.ride[own[k]]); if (own[k] == me.cur) at = k; }
    cut = true; picked = 9; facts();
}

/* the first row fills from its middle. The second starts at the end where the first stops, so the way round is short; h: which way the car faces */
static void bay(int k, float *x, float *z, float *h)
{
    int first = count < BAYS ? count : BAYS;
    if (k < BAYS) { *x = (k - (first - 1) * .5f) * BAY; *z = -ROW; *h = 0; } else { *x = ((BAYS - 1) * .5f - (k - BAYS)) * BAY; *z = ROW; *h = 3.14159265f; }
}

bool home_step(joypad_buttons_t p, int dx, int dy, float dt)
{
    picked += dt;
    int d = dx ? dx : dy; if (d && count > 1) { at = (at + d + count) % count; sound_play(SND_MOVE); facts(); }
    if (p.a) {
        if (own[at] == me.cur) return true;
        me.cur = own[at]; picked = 0; sound_play(SND_CHECK); game_changed();
    }
    return p.b || p.start;
}

int home_cars(drawcar_t *cars)
{
    int n = 0;
    for (int q = 0; q < count; q++) {
        int k = q == 0 ? at : q <= at ? q - 1 : q; float x, z, h; bay(k, &x, &z, &h); bool mine = own[k] == me.cur; int off = k > at ? k - at : at - k;
        /* the one the player drives has its lights on; they flash when it is chosen */
        cars[n++] = (drawcar_t){ .veh = own[k], .look = &looks[k], .x = x, .z = z, .h = h, .player = k == at, .far = off > 3, .steer = mine ? 0 : .12f, .beam = mine && (picked > .5f || fmodf(picked, .25f) > .12f) ? .5f : 0, .brake = mine && picked < .5f };
    }
    return n;
}

void home_camera(float time, camera_t *cam)
{
    float x, z, h; bay(at, &x, &z, &h);
    float side = z < 0 ? 1 : -1, a = .62f + .16f * sinf(time * .23f), r = 6.3f, wx = x + sinf(a) * r * side, wz = z + cosf(a) * r * side;
    float k = cut ? 1 : .13f; cut = false;
    ex += (wx - ex) * k; ez += (wz - ez) * k; tx += (x - tx) * k; tz += (z - tz) * k;
    *cam = (camera_t){ ex, 1.65f + .12f * sinf(time * .17f), ez, tx, .15f, tz, .98f, 0 };
}

static void meter(float x, float y, const char *name, float v, float lo, float hi)
{
    hud_text(F_SMALL, S_DIM, ALIGN_LEFT, x, y + 6, name); hud_flat(); hud_box(x + 48, y, x + 108, y + 5, RGBA32(40, 46, 70, 255)); hud_box(x + 48, y, x + 48 + 60 * CLAMP((v - lo) / (hi - lo), 0, 1), y + 5, RGBA32(90, 200, 255, 255));
}

void home_draw(void)
{
    static const uint8_t TINT_[] = { S_WHITE, S_WHITE, S_GREEN, S_BLUE, S_GOLD };
    char b[80], m[24]; int v = own[at]; const vehicle_t *c = &VEHICLES[v]; const color_t gold = RGBA32(255, 206, 110, 255);
    hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 18, 28, "YOUR GARAGE"); sprintf(b, "%d OF %d VEHICLES", count, NUM_VEHICLES); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 18, 39, b);
    hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 28, ui_money(m, me.cash)); sprintf(b, "REP %ld", (long)me.rep); hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 302, 39, b); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 302, 50, pads_text("HOLD R: HEAR IT", false));
    hud_flat(); hud_box(14, 164, 306, 228, RGBA32(6, 8, 20, 205)); hud_box(14, 164, 306, 166, gold);
    ui_badge(c->make, 20, 171);
    hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 58, 183, c->model); hud_text(F_HEAD, TINT_[ride_tier(v, &me.ride[v])], ALIGN_RIGHT, 178, 183, ride_tier_name(v, &me.ride[v]));
    hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 58, 193, c->body);
    bool heavy = vehicle_class(v) == CLASS_HEAVY; hud_text(F_SMALL, heavy ? S_RED : S_BLUE, ALIGN_LEFT, 58, 203, heavy ? "HEAVY" : "STREET"); hud_text(F_SMALL, S_GREEN, ALIGN_LEFT, 96, 203, drive_name(vehicle_drive(v))); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 178, 203, MAKE_NAME[c->make]);
    sprintf(b, "LOOKS %d   PERF %d", score_looks(&me.ride[v]), perf); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 20, 213, b); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 178, 213, VOICE_NAME[VOICE[v]]);
    meter(188, 171, "POWER", spec.torque * spec.redline / spec.mass, 500, 3300); meter(188, 180, "GRIP", spec.mu, .8f, 2.0f); meter(188, 189, "BRAKES", spec.brake, .7f, 1.65f); meter(188, 198, "NITROUS", spec.nitro / spec.mass, 1, 5.4f);
    sprintf(b, "0-100 KM/H  %.1f S", to100); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 188, 213, b);
    bool mine = v == me.cur; hud_text(F_SMALL, !game.saved ? S_RED : mine ? S_GREEN : S_WHITE, ALIGN_CENTER, 160, 224, !game.saved ? "NOT SAVED: NO SAVE CHIP" : mine ? count > 1 ? "YOU DRIVE THIS ONE    < >: LOOK    A: DRIVE OUT" : "YOU DRIVE THIS ONE    A: DRIVE OUT" : "< >: LOOK    A: TAKE THIS ONE    B: LEAVE");
    if (game.note_t > 0) hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 158, game.note); PC_ONLY(if (count > 1) { HOT_PRESS(0, 60, 80, 160, PRESS_LEFT); HOT_PRESS(240, 60, 320, 160, PRESS_RIGHT); })
}
