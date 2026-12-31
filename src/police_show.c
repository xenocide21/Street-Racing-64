#include <libdragon.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"
#include "police_show.h"
#include "bench.h"
#include "game.h"
#include "hud.h"
#include "derby.h"
#include "save.h"
#include "shop.h"
#include "sound.h"
#include "special.h"
#include "city.h"

/* somebody new to the game gets to know the car first */
#ifdef COPS_NOW
#define COPS_AFTER 0
#endif
#ifndef COPS_AFTER
#define COPS_AFTER 2
#endif
scanner_t scanner;
static look_t looks[MAX_COPS]; static bool here; static float shown;         /* the heat as the bar shows it */
static float chance(void) { return (rand() & 1023) * (1 / 1024.0f); }
static float health(const cop_t *q) { return q->hp / q->health; }

static bool wanted(void) { return !me.set.no_police && me.races >= COPS_AFTER && !game.quick && !game.online && special.run == RUN_NONE && bench_scene() < 0 && !bench_done(); }
bool cops_about(void) { return here; }
bool cops_chase(void) { return here && police.mode == POLICE_CHASE; }

static void say(bool good, float t, const char *s) { strncpy(scanner.text, s, sizeof scanner.text - 1); scanner.t = t; scanner.good = good; sound_play(SND_SCAN); }

/* what has just happened, over the radio */
static void news(void)
{
    char b[64], m[16]; const int k = police.scan;
    switch (k) {
    case SCAN_WARN: say(false, 3, "SCANNER: PATROL HAS SPOTTED YOU. SLOW DOWN"); break;
    case SCAN_RACE: say(false, 5, "SCANNER:  STREET RACE REPORTED  PATROLS RESPONDING"); break;
    case SCAN_QUIET: say(true, 4, "SCANNER:  RACERS NOT FOUND  PATROLS STAND DOWN"); break;
    case SCAN_CHASE: say(false, 5, game.mode == G_RACE ? "SCANNER:  UNITS IN PURSUIT!  FINISH AND LOSE THEM" : streets.highway ? "SCANNER: UNITS IN PURSUIT!  OUTRUN THEM, OR TAKE THEM OUT" : "SCANNER: UNITS IN PURSUIT!  LOSE THEM, THEN FIND A HIDING SPOT"); break;
    case SCAN_BACKUP: sprintf(b, "SCANNER: BACKUP IS COMING.  %d CARS ON YOU", police.most); say(false, 4, b); break;
    case SCAN_LOST: say(true, 4, game.mode == G_RACE ? "SCANNER: THEY LOST SIGHT OF YOU" : streets.highway ? "SCANNER: THEY LOST SIGHT OF YOU.  KEEP GOING" : police.spot >= 0 ? "SCANNER: THEY LOST SIGHT OF YOU.  STAY HIDDEN" : "SCANNER: THEY LOST SIGHT OF YOU.  GO AND HIDE"); break;
    case SCAN_FOUND: say(false, 3, "SCANNER: THEY SEE YOU AGAIN"); break;
    case SCAN_DOWN: { const int in = police_window(); if (in) sprintf(b, "SCANNER: UNIT DOWN.  NEXT ONE IN %d SECONDS", in); else sprintf(b, "SCANNER: UNIT DOWN.  %d OUT SO FAR", police.down); say(true, 4, b); break; }
    case SCAN_AWAY: { const int rep = police_rep(); me.rep += rep; sprintf(b, police.down ? "YOU GOT AWAY!  +%d REP, %d KNOCKED OUT" : "YOU GOT AWAY!  +%d REP", rep, police.down); say(true, 6, b); sound_play(SND_WIN); game.saved = save_store(); break; }
    case SCAN_CAUGHT: { const int fine = police_fine(me.cash); me.cash -= fine; if (fine) { sprintf(b, "BUSTED!  THE FINE IS %s", ui_money(m, fine)); } else strcpy(b, "BUSTED!  THEY LET YOU OFF WITH A WARNING"); say(false, 6, b); sound_play(SND_LOSE); game.saved = save_store(); game_busted(); break; }
    default: break;
    }
}

void cops_grid(const car_t *car) { if (here) police_grid(car); }
int cops_obstacles(obstacle_t *to)
{
    int n = 0; if (here) for (int k = 0; k < MAX_COPS; k++) { const cop_t *q = &police.cop[k]; const car_t *c = &q->c; if (q->on) to[n++] = (obstacle_t){ c->x, c->z, c->vx, c->vz, c->h, q->own.half, (q->own.nose + q->own.tail) * .5f }; }
    return n;
}
int rovers_meet(meet_t *who) { int n = 0; for (int k = 0; k < RACERS - 1; k++) if (rover[k].on) who[n++] = (meet_t){ &rover[k].c, &rover[k].now, true, false }; return n; }
int rovers_cars(drawcar_t *to, look_t *looks_)
{
    int n = 0; for (int k = 0; k < RACERS - 1; k++) if (rover[k].on) {
        const cop_t *q = &rover[k]; const car_t *c = &q->c; drawcar_t *d = &to[n++];
        *d = (drawcar_t){ .veh = q->veh, .look = &looks_[k + 1], .x = c->x, .y = c->y, .z = c->z, .h = c->h, .pitch = c->pitch, .roll = c->roll, .tpitch = c->tpitch, .troll = c->troll, .steer = c->steer, .spin_f = c->spin_f, .spin_r = c->spin_r, .brake = q->in.brake > 0, .beam = .45f };
        car_flipped(c, &d->x, &d->y, &d->z, &d->troll);
    }
    return n;
}

void cops_step(car_t *car, const carspec_t *spec, bool still, float dt)
{
    static int area; static bool told; const bool street = game.mode == G_RACE && game.street;
#ifdef COPS_NOW
    static bool begun;
#endif
    if (scanner.t > 0 && !still) scanner.t -= dt;
    static obstacle_t road[MAX_TRAFFIC + RACERS]; int n; traffic_obstacles(road, &n);
    if (!still) rovers_step(car, spec, road, n, dt);
    if ((game.mode != G_FREE && !street) || !wanted()) {
        const bool stop = game.mode != G_MAP && game.mode != G_CARD && game.mode != G_STORY && game.mode != G_RACEWAY && game.mode != G_BOWL && game.mode != G_CUP && game.mode != G_ENDURO && game.mode != G_SHOP && game.mode != G_HOME;
        if (here && (stop || !wanted())) { police_reset(); here = false; scanner.t = 0; shown = 0; }
        return;
    }
    if (still || game.fade > .9f) return;
    if (!here) { police_reset(); here = true; area = game.area;
#ifdef COPS_NOW          /* for tests: they are after the player from the start */
        police.rest = 0; begun = false;
#endif
         for (int k = 0; k < MAX_COPS; k++) looks[k] = (look_t){ .paint = RGBA32(26, 28, 38, 255), .paint2 = RGBA32(40, 48, 72, 255), .decal = 3, .decal_col = RGBA32(236, 238, 244, 255), .rims = RGBA32(40, 42, 50, 255), .tint = RGBA32(8, 10, 16, 110) }; }
#ifdef COPS_NOW
    if (!begun && police.cop[0].on && !(street && race.state == RACE_GRID)) { police.heat = 1.2f; begun = true; }
    if (COPS_NOW > 1 && police.mode == POLICE_CHASE) police.most = COPS_NOW;
#endif
    if (area != game.area) { area = game.area; if (police.mode == POLICE_CHASE) police_area(); else police_reset(); }
    if (street) {
        if (race.state == RACE_GRID) { told = false; police.rest = .3f; police.heat = 0; }
        else if (!told && race.clock > 1.5f) { told = true; if (police_alarm(car, police_ear())) news(); }
        for (int k = 1; k < race.nr; k++) { const car_t *c = race.r[k].c; const body_t b = car_body(c, race.r[k].spec); road[n++] = (obstacle_t){ c->x, c->z, c->vx, c->vz, c->h, b.half, (b.nose + b.tail) * .5f }; }
    }
    police_enter(vehicle_class(me.cur), ride_tier(me.cur, &me.ride[me.cur]), game_skill()); police_step(car, spec, road, n, dt); news();
    if (street) for (int k = 1; k < race.nr; k++) police_among(race.r[k].c, race.r[k].spec);
}

int cops_meet(meet_t *who)
{
    int n = 0; if (here) for (int k = 0; k < MAX_COPS; k++) if (police.cop[k].on) who[n++] = (meet_t){ &police.cop[k].c, &police.cop[k].now, true, false, police.cop[k].on && !police.cop[k].out && police.cop[k].siren };
    return n;
}

int cops_cars(drawcar_t *to)
{
    int n = 0; if (!here) return 0;
    for (int k = 0; k < MAX_COPS; k++) {
        const cop_t *q = &police.cop[k]; const car_t *c = &q->c; if (!q->on) continue;
        const float bad = 1 - health(q); drawcar_t *d = &to[n++];
        *d = (drawcar_t){ .veh = q->veh, .look = &looks[k], .x = c->x, .y = c->y, .z = c->z, .h = c->h, .pitch = c->pitch, .roll = c->roll, .tpitch = c->tpitch, .troll = c->troll, .steer = c->steer, .spin_f = c->spin_f, .spin_r = c->spin_r,
                          .brake = q->in.brake > 0 || q->in.handbrake, .nitro = c->nitro_on, .beam = q->out ? 0 : .4f, .siren = q->out ? 0 : q->siren ? 2 : 1 };
        car_flipped(c, &d->x, &d->y, &d->z, &d->troll);
        d->crush_front = .26f * q->front; d->crush_rear = .26f * q->rear; d->lift = -.05f * bad;
        if (q->out) { d->camber = .30f; d->lift -= .07f; d->dark = true; d->brake = false; }
    }
    return n;
}

void cops_effects(float dt)
{
    static float due[MAX_COPS]; if (!here) return;
    for (int k = 0; k < MAX_COPS; k++) {
        const cop_t *q = &police.cop[k]; const car_t *c = &q->c; if (!q->on) continue; const float left = health(q), s = sinf(c->h), o = cosf(c->h);
        const float rate = q->out ? 6 : left < .3f ? 6 : left < .6f ? 3 : 0; if ((due[k] += dt * rate * rstats.detail) < 1) continue;
        due[k] = 0; const int g = q->out || left < .3f ? 34 : 190; const float n = q->own.nose * .72f, a = chance() - .5f;
        fx_smoke(c->x + s * n + o * a, c->y + .85f, c->z + o * n - s * a, c->vx * .35f + a, 1.3f, c->vz * .35f, .42f, 1.1f, RGBA32(g, g, g + 6, q->out ? 190 : 150));
        if (q->out) fx_smoke(c->x + s * n - o * a, c->y + .75f, c->z + o * n + s * a, c->vx * .5f, 1.6f, c->vz * .5f, .34f, .34f, RGBA32(255, 150, 50, 255));
    }
    for (int h = 0; h < police.hits; h++) {
        const cop_hit_t *q = &police.hit[h]; if (q->power < 3) continue; const int n = 1 + (int)fminf(5, q->power * .35f);
        for (int k = 0; k < n; k++) { const float a = chance() * 6.28f, v = 2 + chance() * q->power * .5f; fx_smoke(q->x, q->y + .2f, q->z, sinf(a) * v, 1.5f + 3 * chance(), cosf(a) * v, k & 1 ? .13f : .08f, .30f + .25f * chance(), k & 1 ? RGBA32(70, 66, 74, 255) : RGBA32(255, 205, 100, 255)); }
        sound_crash(q->power, hypotf(q->x - police.cop[q->k].c.x, q->z - police.cop[q->k].c.z));
    }
}

void cops_sound(const car_t *car, float facing, bool quiet)
{
    float near = 1e9f, side = 0; static float closer = 0, was;
    if (here && !quiet) for (int k = 0; k < MAX_COPS; k++) {
        const cop_t *q = &police.cop[k]; if (!q->on || q->out || !q->siren) continue;
        const float dx = q->c.x - car->x, dz = q->c.z - car->z, d = hypotf(dx, dz); if (d < near) { near = d; side = (dz * sinf(facing) - dx * cosf(facing)) / (d + 8); }
    }
    const float v = near < 260 ? .17f / (1 + near * .022f) * (1 - near / 260) : 0; if (v > 0) { closer += (CLAMP((was - near) * 30 / THIRTIETHS, -40, 40) - closer) * .1f * THIRTIETHS; was = near; }
    sound_siren(v, side, 1 + closer / 340);
}

const car_t *cops_engine(const car_t *car, float *far, int *veh)
{
    const car_t *best = NULL; if (here) for (int k = 0; k < MAX_COPS; k++) { const cop_t *q = &police.cop[k]; const float d = hypotf(q->c.x - car->x, q->c.z - car->z); if (q->on && !q->out && d < *far) { *far = d; *veh = q->veh; best = &q->c; } }
    return best;
}

int cops_holos(const car_t *car, holo_t *h)
{
    if (!here) return 0; const spot_t *s; const int n = police_spots(&s); int m = 0; const bool on = police.mode == POLICE_CHASE;
    for (int k = 0; k < n && m < 6; k++) {
        const float dx = s[k].x - car->x, dz = s[k].z - car->z; if (dx * dx + dz * dz > 190 * 190) continue; const bool used = police_spot_rest(k) > 0;
        h[m++] = (holo_t){ HOLO_DOME, 0, s[k].x, s[k].z, .half = SPOT_R, .y = city_surface(s[k].x, ON_GROUND, s[k].z).y + s[k].y + .02f, .left = on && !used, .r = used ? 150 : 70, .g = used ? 90 : 255, .b = used ? 100 : 190 };
    }
    return m;
}

bool cops_hideout(const car_t *car, float *x, float *z)
{
    if (!cops_chase() || police.seen || police.spot >= 0) return false;
    const spot_t *s; const int n = police_spots(&s); float best = 1e9f; for (int k = 0; k < n; k++) { const float d = hypotf(s[k].x - car->x, s[k].z - car->z); if (police_spot_rest(k) <= 0 && d < best) { best = d; *x = s[k].x; *z = s[k].z; } }
    return best < 1e8f;
}

/* ---------------------------------------------------------------- on the screen */
static color_t mix(color_t a, color_t b, float t) { return RGBA32(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 255); }
void cops_hud(void)
{
    if (!here) return; const bool on = police.mode == POLICE_CHASE; const uint32_t ms = get_ticks_ms();
    hud_flat();
    if (on) for (int k = 0; k < MAX_COPS; k++) {
        const cop_t *q = &police.cop[k]; float x, y, far; if (!q->on || q->out || !render_spot(q->c.x, q->c.y + 2.1f, q->c.z, &x, &y, &far) || far > 45 || x < 24 || x > 296 || y < 60 || y > 150) continue;
        const float left = health(q); if (left > .995f) continue; x = (int)x - 9; y = (int)y; hud_box(x - 1, y - 1, x + 19, y + 3, RGBA32(8, 10, 24, 200)); hud_box(x, y, x + fmaxf(1, 18 * left), y + 2, left > .5f ? RGBA32(90, 230, 110, 255) : left > .25f ? RGBA32(255, 196, 50, 255) : RGBA32(255, 70, 60, 255));
    }
    /* the heat, over the small map: blue and cool to red */
    const int X = 18, W = 62, Y = 150; shown += (police.heat - shown) * .25f * THIRTIETHS; const float heat = CLAMP(shown, 0, 1); const bool blink = ms / 160 & 1, held = on && police.caught > .08f;
    hud_box(X - 1, Y - 1, X + W + 1, Y + 5, RGBA32(8, 10, 24, 190));
    const color_t cool = RGBA32(60, 150, 255, 255), warm = RGBA32(255, 180, 40, 255), hot = RGBA32(255, 40, 40, 255);
    const int parts = 12, lit = ceilf(heat * parts - .02f);
    for (int k = 0; k < parts; k++) { const float t = k / (parts - 1.0f); const color_t c = t < .5f ? mix(cool, warm, t * 2) : mix(warm, hot, t * 2 - 1); const int x = X + k * W / parts; hud_box(x, Y, X + (k + 1) * W / parts - 1, Y + 4, k < lit ? on && police.seen && blink ? hot : c : RGBA32(c.r / 6 + 14, c.g / 6 + 16, c.b / 6 + 24, 255)); }
    if (held) { hud_box(X - 1, Y - 15, X + W + 1, Y - 3, RGBA32(8, 10, 24, 190)); hud_box(X, Y - 14, X + W * fminf(1, police.caught), Y - 4, RGBA32(210, 30, 40, 255)); }
    hud_text(F_SMALL, held ? blink ? S_WHITE : S_RED : on ? police.seen ? S_RED : S_GREEN : S_DIM, ALIGN_LEFT, X + (held ? 4 : 0), Y - 5, held ? "GET AWAY!" : !on ? "HEAT" : police.seen ? "WANTED" : police.spot >= 0 ? "HIDING" : "OUT OF SIGHT");
}
