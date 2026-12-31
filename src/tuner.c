#include <math.h>
#include <string.h>
#include "pads.h"
#include "game.h"
#include "hud.h"
#include "sound.h"
#include "tune.h"
#include "tuner.h"
#include "ui.h"

static const color_t CYAN = { 90, 200, 255, 255 }, GOLD = { 255, 206, 70, 255 }, PICKED = { 60, 90, 160, 255 }, DARK = { 6, 8, 20, 222 }, GREY = { 70, 76, 100, 255 };
static const struct { const char *name; uint8_t part; } GROUPS[] = { { "SUSPENSION", PART_SUSPENSION }, { "BRAKES", PART_BRAKES }, { "ENGINE", PART_ENGINE }, { "TURBO", PART_TURBO }, { "GEARBOX", PART_GEARBOX }, { "NITROUS", PART_NITROUS } };
#define NUM_GROUPS 6
#define ROW_DYNO (NUM_GROUPS + 1)

static int row, page, line; static bool changed;       /* page 0 is the list of groups, 1.. one of them */
static ride_t *mine(void) { return &me.ride[me.cur]; }
static int shown(void) { return mine()->profile == P_AUTO ? P_STREET : mine()->profile; }

static carspec_t base, spec; static tune_t tune; static float t100, was100;
static void work_out(void)
{
    base = ride_spec(me.cur, mine()); tune_profile(&tune, me.cur, mine(), shown()); spec = base; tune_apply(&spec, me.cur, mine(), &tune);
    t100 = shop_to100(&spec);
}

static int members(int group, uint8_t *list) { int n = 0; for (int k = 0; k < NUM_SETTINGS; k++) if (SETTINGS[k].part == GROUPS[group].part) list[n++] = k; return n; }

/* ---------------------------------------------------------------- the dyno */
#define SAMPLES 96
#define DYNO_GEAR 4
#define LOSS .88f               /* what is left of the engine's power at the wheels */
#define HP(nm, rpm) ((nm) * (rpm) / 7127.0f)
#define LBFT .7376f
typedef struct { int n; float from, to, hp[SAMPLES], tq[SAMPLES], psi; float peak_hp, hp_at, peak_tq, tq_at, band_lo, band_hi, boost, crank; bool gas; int profile, veh; } run_t;
static run_t run, last; static enum { OFF, READY, PULL, COAST, DONE } state; static float clock_, rpm, turn, roller, whp, wtq, gas_t;
static float sixty, quarter, trap, top; static int off_timing, off_fuel;

static float rough(void) { return ((rand() & 255) / 255.0f - .5f) * 2; }

void dyno_smoke(const car_t *car, float dt)
{
    static float acc; float t = rpm / spec.redline, s = sinf(car->h), c = cosf(car->h), tail = 2.2f; acc += dt * (state == PULL ? 5 + 22 * t * t : 0);
    for (; acc > 1; acc -= 1) { bool tyre = rand() & 1; float o = rand() & 1 ? .72f : -.72f, q = rough(), b = tyre ? 1.35f : tail; fx_smoke(car->x - s * b + c * o, car->y + (tyre ? .2f : .4f), car->z - c * b - s * o, -s * (1.2f + 2 * t) + q * .5f, .5f + .3f * q, -c * (1.2f + 2 * t) - q * .5f, .22f, .5f + .3f * t, RGBA32(170, 172, 188, (int)(40 + 80 * t))); }
}

#ifndef DYNO_IDLE
#define DYNO_IDLE 1.8f          /* seconds before the pull */
#endif
bool dyno_on(void) { return state == READY || state == PULL || state == COAST; }
float dyno_revs(void) { return rpm; }
bool dyno_gas(void) { return state == PULL; }

static void figures(void)       /* what it would do on a strip and flat out */
{
    car_t c; carinput_t in = { .throttle = 1 }; car_reset(&c, 0, 0, 0); sixty = quarter = trap = 0; const float dt = 1 / 30.0f;
    for (float t = 0; t < 40 && !quarter; t += dt) { car_step(&c, &spec, &in, 1, NULL, NULL, dt); if (!sixty && c.speed > 26.82f) sixty = t; if (c.z > 402.3f) { quarter = t; trap = c.speed * 2.237f; } }
    /* flat out: where drag meets drive in the best gear */
    top = 0; for (int g = 1; g <= 6; g++) for (float r = 2000; r < spec.redline * .97f; r += 100) {
        float v = r / 9.549f / car_ratio(&spec, g) * .31f, pull = car_torque(&spec, r) * car_ratio(&spec, g) * .9f / .31f, hold = spec.drag * v * v + 14 * v; if (pull > hold && v > top) top = v; }
}

static void start(void)
{
    if (run.n) last = run;
    run = (run_t){ .from = 1500, .to = spec.redline, .profile = mine()->profile, .veh = me.cur }; if (last.veh != run.veh) last.n = 0;
    state = READY; clock_ = 0; rpm = 900; whp = wtq = gas_t = 0; tune_engine(mine(), &tune, &off_timing, &off_fuel); figures(); sound_play(SND_CHECK);
}

static void finish(void)
{
    run.band_lo = run.to; run.band_hi = run.from;
    for (int k = 0; k < run.n; k++) { float r = run.from + (run.to - run.from) * k / (SAMPLES - 1); if (run.hp[k] > run.peak_hp * .9f) { run.band_lo = fminf(run.band_lo, r); run.band_hi = fmaxf(run.band_hi, r); } }
    run.crank = run.peak_hp / LOSS;
}

static void dyno_step(bool nitrous, float dt)
{
    clock_ += dt;
    if (state == READY) { rpm += ((clock_ < DYNO_IDLE - .8f ? 950 + 40 * sinf(clock_ * 9) : 1500) - rpm) * fminf(1, 5 * dt); if (clock_ > DYNO_IDLE) { state = PULL; clock_ = 0; rpm = 1500; } }
    else if (state == PULL) {
        float nm = car_torque(&spec, rpm); bool gas = nitrous && rpm > 2500; if (gas) { nm += spec.nitro * .31f / car_ratio(&spec, DYNO_GEAR); run.gas = true; }
        gas_t = gas ? .2f : fmaxf(0, gas_t - dt);
        /* knock makes it stumble; the rollers' weight sets the pace */
        if (off_timing > 0) nm *= 1 - .006f * off_timing * (rand() % 8 == 0 ? 6 : 1) * (rpm / spec.redline);
        nm *= LOSS * (1 + .004f * rough()); wtq += (nm * LBFT - wtq) * fminf(1, 16 * dt); whp = wtq / LBFT * rpm / 7127; run.psi = car_boost(&spec, rpm) * tune_psi(mine(), &tune); run.boost = fmaxf(run.boost, run.psi);
        int k = (rpm - run.from) / (run.to - run.from) * (SAMPLES - 1); if (k > SAMPLES - 1) k = SAMPLES - 1;
        for (; run.n <= k; run.n++) { run.hp[run.n] = whp; run.tq[run.n] = wtq; }
        if (clock_ > .4f) { if (whp > run.peak_hp) { run.peak_hp = whp; run.hp_at = rpm; } if (wtq > run.peak_tq) { run.peak_tq = wtq; run.tq_at = rpm; } }
        rpm += (run.to - run.from) / 8.0f * (.55f + .6f * nm / (spec.torque * LOSS)) * dt;
        if (rpm >= run.to) { rpm = run.to; state = COAST; clock_ = 0; finish(); }
    } else if (state == COAST) { rpm += (900 - rpm) * fminf(1, 1.1f * dt); whp *= 1 - fminf(1, 5 * dt); wtq *= 1 - fminf(1, 5 * dt); run.psi *= 1 - fminf(1, 6 * dt); if (clock_ > 1.7f) { state = DONE; sound_play(SND_WIN); } }
    float w = dyno_on() ? rpm / 9.549f / car_ratio(&spec, DYNO_GEAR) : 0; turn = fmodf(turn + w * dt, 6.2831853f); roller = fmodf(roller + w * 1.8f * dt, 6.2831853f);
}

void dyno_pose(drawcar_t *d, float time)
{
    d->rig = true; d->drum = roller; d->y += .14f; d->spin_r = turn; d->spin_f = 0; d->steer = 0; d->brake = false; d->nitro = gas_t > 0; d->beam = 0;
    d->lift = -spec.low * .055f; d->camber = .02f + spec.camber * .09f;
    float t = state == PULL ? rpm / spec.redline : 0; d->pitch = -.016f * t + .0035f * t * sinf(time * 71); d->roll = .010f * t + .005f * t * sinf(time * 57);
}

void dyno_camera(const car_t *car, float time, camera_t *cam)
{
    bool live = dyno_on(); 
    float a = car->h + (live ? 3.14159f - .78f + .12f * sinf(time * .35f) : .60f + .20f * sinf(time * .3f)), s = sinf(a), c = cosf(a), far = live ? 6.9f : 7.1f, side = live ? 1.45f : 2.5f, q = state == PULL ? .012f * rpm / spec.redline : 0;
    /* aims beside the vehicle, so it stands to the right of the panel */
    float rx = -c, rz = s;      /* the picture's left */
    cam->x = car->x + s * far + q * rough(); cam->z = car->z + c * far; cam->y = car->y + (live ? 2.05f : 1.8f) + q * rough();
    cam->tx = car->x + rx * side; cam->tz = car->z + rz * side; cam->ty = car->y + (live ? .25f : .72f); cam->fov = .95f; cam->roll = 0;
}

/* a curve, a column at a time; joined up where it is steep */
static void curve_(const float *v, int n, float x, float y, float w, float h, float most, color_t c)
{
    rdpq_set_prim_color(c); float was = -1;
    for (int k = 0; k < n; k++) {
        float at = y + h - h * fminf(1, v[k] / most), x0 = x + w * k / (SAMPLES - 1), lo = was < 0 ? at : fminf(at, was), hi = was < 0 ? at : fmaxf(at, was); was = at;
        rdpq_fill_rectangle(x0, lo - 1, x0 + w / (SAMPLES - 1) + .5f, hi + 1);
    }
}

static void graph(float x, float y, float w, float h)
{
    char b[32]; float most = fmaxf(fmaxf(run.peak_hp, run.peak_tq), last.n ? fmaxf(last.peak_hp, last.peak_tq) : 0) * 1.08f; float guess = spec.torque * LOSS * 1.12f; most = fmaxf(most, fmaxf(guess * LBFT, HP(guess, spec.redline))); int step = most > 500 ? 200 : most > 220 ? 100 : 50;
    hud_flat(); hud_box(x, y, x + w, y + h, RGBA32(10, 14, 30, 235));
    for (int v = step; v < most; v += step) hud_box(x, y + h - h * v / most, x + w, y + h - h * v / most + 1, RGBA32(44, 52, 82, 255));
    for (int r = 2000; r < run.to; r += 1000) { float at = x + w * (r - run.from) / (run.to - run.from); hud_box(at, y, at + 1, y + h, RGBA32(34, 40, 66, 255)); }
    if (last.n && last.to > 0) { curve_(last.hp, last.n, x, y, w * (last.to - run.from) / (run.to - run.from) > w ? w : w * (last.to - run.from) / (run.to - run.from), h, most, RGBA32(110, 86, 40, 255)); curve_(last.tq, last.n, x, y, w * (last.to - run.from) / (run.to - run.from) > w ? w : w * (last.to - run.from) / (run.to - run.from), h, most, RGBA32(34, 84, 112, 255)); }
    curve_(run.tq, run.n, x, y, w, h, most, CYAN); curve_(run.hp, run.n, x, y, w, h, most, GOLD);
    if (state == PULL && run.n) { float at = x + w * (run.n - 1) / (SAMPLES - 1); hud_box(at, y, at + 1, y + h, RGBA32(255, 255, 255, 160)); }
    for (int v = step; v < most; v += step) { sprintf(b, "%d", v); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, x + 2, y + h - h * v / most - 1, b); }
    for (int r = 2000; r < run.to; r += 2000) { sprintf(b, "%dK", r / 1000); hud_text(F_SMALL, S_DIM, ALIGN_CENTER, x + w * (r - run.from) / (run.to - run.from), y + h + 8, b); }
}

static void live_screen(void)
{
    char b[48]; hud_flat(); hud_box(12, 12, 196, 230, DARK); hud_box(12, 12, 196, 14, GOLD);
    hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 20, 29, "DYNO"); static int blink; if (state == PULL && (PC ? (int)(blink++ * THIRTIETHS) : blink++) & 8) { hud_flat(); hud_box(156, 20, 162, 26, RGBA32(255, 50, 50, 255)); } hud_text(F_SMALL, state == PULL ? S_RED : S_DIM, ALIGN_RIGHT, 188, 27, state == PULL ? "LIVE" : state == READY ? "GET READY" : "DONE");
    sprintf(b, "%d", (int)whp); hud_text(F_BIG, S_GOLD, ALIGN_RIGHT, 76, 56, b); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 80, 56, "HP");
    sprintf(b, "%d", (int)wtq); hud_text(F_BIG, S_BLUE, ALIGN_RIGHT, 156, 56, b); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 160, 56, "LB-FT");
    float t = rpm / spec.redline; hud_flat(); hud_box(20, 64, 188, 71, RGBA32(40, 46, 70, 255)); hud_box(20, 64, 20 + 168 * fminf(1, t), 71, t > .93f ? RGBA32(255, 70, 60, 255) : t > .75f ? GOLD : CYAN);
    sprintf(b, "%d RPM", (int)rpm / 10 * 10); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 20, 82, b);
    if (mine()->part[PART_TURBO]) { sprintf(b, "BOOST %.1f PSI", run.psi); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 188, 82, b); }
    graph(20, 90, 168, 106);
    hud_text(F_SMALL, gas_t > 0 ? S_BLUE : S_DIM, ALIGN_LEFT, 20, 222, pads_text(state == PULL ? "HOLD R: NITROUS" : "", false)); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 188, 222, "B: STOP");
}

static void fact(int n, const char *name, const char *value, int style)
{
    int y = 48 + n * 11; hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 188, y, name); hud_text(F_SMALL, style, ALIGN_RIGHT, 304, y, value);
}

static void results(void)
{
    char b[48]; hud_flat(); hud_box(0, 0, 320, 240, RGBA32(6, 8, 20, 232));
    hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 18, 25, "DYNO RESULT"); sprintf(b, "%s %s   %s", MAKE_NAME[VEHICLES[me.cur].make], VEHICLES[me.cur].model, PROFILE_NAME[mine()->profile]); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 304, 24, b);
    graph(18, 38, 160, 116);
    hud_flat(); hud_box(18, 168, 24, 170, GOLD); hud_box(70, 168, 76, 170, CYAN); if (last.n) { hud_box(127, 167, 133, 168, RGBA32(110, 86, 40, 255)); hud_box(127, 170, 133, 171, RGBA32(34, 84, 112, 255)); }
    hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 28, 172, "POWER"); hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 80, 172, "TORQUE"); if (last.n) hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 178, 172, "BEFORE");
    int n = 0; sprintf(b, "%d HP", (int)(run.peak_hp + .5f)); fact(n++, "PEAK POWER", b, S_GOLD); sprintf(b, "AT %d RPM", (int)(run.hp_at / 50) * 50); fact(n++, "", b, S_DIM);
    sprintf(b, "%d LB-FT", (int)(run.peak_tq + .5f)); fact(n++, "PEAK TORQUE", b, S_BLUE); sprintf(b, "AT %d RPM", (int)(run.tq_at / 50) * 50); fact(n++, "", b, S_DIM);
    sprintf(b, "%d-%d", (int)(run.band_lo / 100) * 100, (int)(run.band_hi / 100) * 100); fact(n++, "POWER BAND", b, S_WHITE);
    sprintf(b, "%d RPM", (int)(run.to / 50) * 50); fact(n++, "REV LIMIT", b, S_WHITE);
    if (mine()->part[PART_TURBO]) sprintf(b, "%.1f PSI", run.boost); else sprintf(b, "NO TURBO"); fact(n++, "PEAK BOOST", b, S_WHITE);
    sprintf(b, "%.1f:1", 12.9f - tune.at[T_FUEL] * .3f); fact(n++, "AIR TO FUEL", b, off_fuel ? S_RED : S_GREEN);
    sprintf(b, "%d HP", (int)(run.crank + .5f)); fact(n++, "AT THE ENGINE", b, S_WHITE);
    sprintf(b, "%d LB", (int)(spec.mass * 2.2046f)); fact(n++, "WEIGHT", b, S_WHITE);
    sprintf(b, "%.1f S", sixty); fact(n++, "0-60 MPH", b, S_WHITE);
    sprintf(b, "%.1f S  %d MPH", quarter, (int)trap); fact(n++, "1/4 MI", b, S_WHITE);
    sprintf(b, "%d MPH", (int)(top * 2.237f)); fact(n++, "TOP SPEED", b, S_WHITE);
    const char *say = off_timing > 0 ? "KNOCK! TOO MUCH TIMING FOR THIS BOOST" : off_timing < -1 ? "ROOM FOR MORE TIMING" : off_fuel < 0 ? "RUNNING LEAN: GIVE IT MORE FUEL" : off_fuel > 0 ? "RUNNING RICH: LESS FUEL" : "TUNED SPOT ON"; if (!mine()->part[PART_ENGINE]) say = "ENGINE PARTS OPEN TIMING AND FUEL";
    hud_text(F_SMALL, off_timing > 0 ? S_RED : off_timing || off_fuel ? S_GOLD : S_GREEN, ALIGN_LEFT, 18, 188, say);
    if (last.n) { int d = lroundf(run.peak_hp) - lroundf(last.peak_hp), q = lroundf(run.peak_tq) - lroundf(last.peak_tq); sprintf(b, "SINCE THE LAST RUN: %+d HP  %+d LB-FT", d, q); hud_text(F_SMALL, d > 0 ? S_GREEN : d < 0 ? S_RED : S_WHITE, ALIGN_LEFT, 18, 200, b); }
    if (run.gas) hud_text(F_SMALL, S_BLUE, ALIGN_LEFT, 18, 210, "WITH NITROUS");
    hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 226, "A: RUN AGAIN    B: BACK TO TUNING");
}

/* ---------------------------------------------------------------- the menus */
void tuner_open(void) { row = 0; page = 0; line = 0; changed = false; state = OFF; run.n = 0; last.n = 0; work_out(); was100 = t100; }

bool tuner_step(joypad_buttons_t p, bool nitrous, int dx, int dy, float dt)
{
    if (dyno_on()) { if (p.b || p.start) { state = OFF; run.n = 0; sound_play(SND_MOVE); } else dyno_step(nitrous, dt); return false; }
    if (state == DONE) { if (p.a) start(); else if (p.b || p.start) { state = OFF; sound_play(SND_MOVE); } return false; }
    if (!page) {
        if (dy) { row = (row + dy + ROW_DYNO + 1) % (ROW_DYNO + 1); sound_play(SND_MOVE); }
        if (!row && dx) { mine()->profile = (mine()->profile + dx + NUM_PROFILES) % NUM_PROFILES; changed = true; sound_play(SND_MOVE); work_out(); }
        if (p.a && row == ROW_DYNO) start();
        else if (p.a && row) { page = row; line = 0; was100 = t100; sound_play(SND_CHECK); }
        if (p.b || p.start) { if (changed) game_changed(); return true; }
        return false;
    }
    uint8_t list[NUM_SETTINGS]; int n = members(page - 1, list), lo, hi;
    if (dy) { line = (line + dy + n) % n; sound_play(SND_MOVE); }
    if (dx) {
        int k = list[line], v = tune.at[k] + dx;
        if (!tune_open(mine(), k, &lo, &hi) || v < lo || v > hi) sound_play(SND_NO);
        else {
            if (mine()->profile != P_CUSTOM) { memcpy(mine()->tune, tune.at, NUM_SETTINGS); mine()->profile = P_CUSTOM; }        /* it starts from what was there */
            mine()->tune[k] = v; changed = true; sound_play(SND_MOVE); work_out();
        }
    }
    if (p.b || p.start) { page = 0; sound_play(SND_MOVE); }
    return false;
}

static void setting(int y, int k, bool sel)
{
    char b[32]; int lo, hi; bool open = tune_open(mine(), k, &lo, &hi); hud_flat(); if (sel) hud_box(16, y, 192, y + 14, PICKED);
    hud_text(F_SMALL, !open ? S_DIM : sel ? S_WHITE : S_BLUE, ALIGN_LEFT, 20, y + 9, SETTINGS[k].name);
    if (!open) { sprintf(b, "NEEDS LEVEL %d", SETTINGS[k].from); hud_text(F_SMALL, S_RED, ALIGN_RIGHT, 188, y + 9, b); return; }
    tune_text(b, k, tune.at[k], &base, &spec, mine()); hud_text(F_SMALL, S_GOLD, ALIGN_RIGHT, 188, y + 9, b);
    hud_flat(); float at = 20 + 168.0f * (tune.at[k] - lo) / (hi - lo); hud_box(20, y + 11, 188, y + 12, GREY); hud_box(at - 1, y + 10, at + 2, y + 13, sel ? GOLD : CYAN);
}

void tuner_draw(void)
{
    if (dyno_on()) { live_screen(); return; }
    if (state == DONE) { results(); return; }
    char b[64]; hud_flat(); hud_box(12, 12, 196, 230, DARK); hud_box(12, 12, 196, 14, SHOPS[SHOP_TUNE].color);
    hud_text(F_HEAD, S_WHITE, ALIGN_LEFT, 20, 29, page ? GROUPS[page - 1].name : places[SHOP_PLACE + SHOP_TUNE].name); sprintf(b, "%s", PROFILE_NAME[mine()->profile]); if (page) hud_text(F_SMALL, S_GOLD, ALIGN_RIGHT, 188, 27, b);
    if (!page) {
        int p = mine()->profile; if (!row) { hud_flat(); hud_box(16, 36, 192, 62, PICKED); } HOT_VALUE(16, 36, 192, 64, 0, row); HOT(16, 158, 192, 178, ROW_DYNO, row);
        hud_text(F_SMALL, row ? S_BLUE : S_WHITE, ALIGN_LEFT, 20, 46, "PROFILE"); sprintf(b, row ? "%s" : "< %s >", PROFILE_NAME[p]); hud_text(F_SMALL, S_GOLD, ALIGN_RIGHT, 188, 46, b); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 20, 57, PROFILE_ABOUT[p]);
        for (int g = 0; g < NUM_GROUPS; g++) {
            int y = 66 + g * 15, l = mine()->part[GROUPS[g].part]; bool sel = row == g + 1; HOT(16, y, 192, y + 15, g + 1, row); hud_flat(); if (sel) hud_box(16, y, 192, y + 13, PICKED);
            for (int q = 0; q < MAX_LEVEL; q++) hud_box(161 + q * 9, y + 4, 168 + q * 9, y + 9, q < l ? CYAN : GREY);
            hud_text(F_SMALL, sel ? S_WHITE : l ? S_BLUE : S_DIM, ALIGN_LEFT, 20, y + 9, GROUPS[g].name);
            uint8_t list[NUM_SETTINGS]; int n = members(g, list), open = 0, lo, hi; for (int k = 0; k < n; k++) open += tune_open(mine(), list[k], &lo, &hi);
            if (open) sprintf(b, "%d OF %d", open, n); else sprintf(b, "STOCK"); hud_text(F_SMALL, open ? S_WHITE : S_DIM, ALIGN_RIGHT, 154, y + 9, b);
        }
        hud_flat(); hud_box(16, 160, 192, 176, row == ROW_DYNO ? PICKED : RGBA32(70, 46, 10, 255)); hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 104, 173, "RUN THE DYNO");
        hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, 189, row == 0 ? "PICK HOW IT IS SET UP" : row == ROW_DYNO ? "POWER AND TORQUE, LIVE" : mine()->part[GROUPS[row - 1].part] ? "HOW YOUR PARTS ARE SET" : "BUY THE PART AT REDLINE FIRST");
        if (run.n && run.peak_hp > 0) sprintf(b, "LAST RUN  %d HP  %d LB-FT", (int)(run.peak_hp + .5f), (int)(run.peak_tq + .5f)); else sprintf(b, "NOT ON THE DYNO YET"); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 20, 201, b);
    } else {
        uint8_t list[NUM_SETTINGS]; int n = members(page - 1, list), k = list[line]; for (int q = 0; q < n; q++) { setting(34 + q * 16, list[q], q == line); HOT_VALUE(16, 34 + q * 16, 192, 50 + q * 16, q, line); }
        hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, 176, "<"); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 29, 176, SETTINGS[k].less); hud_text(F_SMALL, S_DIM, ALIGN_LEFT, 20, 187, ">"); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 29, 187, SETTINGS[k].more);
        if (fabsf(t100 - was100) > .02f) sprintf(b, "0-100 KM/H  %.2f > %.2f S", was100, t100); else sprintf(b, "0-100 KM/H  %.2f S", t100); hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 20, 201, b);
    }
    hud_text(F_SMALL, game.saved ? S_DIM : S_RED, ALIGN_LEFT, 20, 222, !game.saved ? "NOT SAVED: NO SAVE CHIP" : page ? "< >: CHANGE   B: BACK" : row ? "A: OPEN   B: LEAVE" : "< >: PROFILE   B: LEAVE");
}
