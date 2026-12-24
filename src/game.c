#include <math.h>
#include "city.h"
#include "game.h"
#include "nav.h"
#include "sound.h"
#include "traffic.h"

#ifndef TRAFFIC
#define TRAFFIC 14
#endif
#define RACE_TRAFFIC (TRAFFIC < 6 ? TRAFFIC : 6)

game_t game;
place_t places[NUM_PLACES];
const part_t PARTS[NUM_PARTS] = {
    [PART_ENGINE]  = { "ENGINE",  "MORE POWER AND MORE REVS",      { 1000, 2600, 6000 } },
    [PART_TURBO]   = { "TURBO",   "POWER, AND TOP SPEED WITH IT",  { 1200, 3000, 7000 } },
    [PART_TYRES]   = { "TYRES",   "FASTER THROUGH EVERY CORNER",   { 800, 2200, 5000 } },
    [PART_BRAKES]  = { "BRAKES",  "BRAKE LATER",                   { 500, 1400, 3200 } },
    [PART_WEIGHT]  = { "WEIGHT",  "LIGHTER DOES IT ALL BETTER", { 700, 1900, 4400 } },
    [PART_NITROUS] = { "NITROUS", "A HARDER KICK",                 { 900, 2400, 5200 } },
};
/* what each place pays, as a share of the prize */
static const float SHARE[RACERS] = { 1, .5f, .25f, .1f };

static enum { DO_NOTHING, DO_RACE, DO_SHOP, DO_LEAVE_SHOP, DO_CITY } wait_for;       /* happens when the screen is black */
static int race_event; static bool fading;

static carspec_t spec_of(const uint8_t *l)
{
    const float k = 1.0f / MAX_LEVEL;
    return spec_mix((l[PART_ENGINE] * .55f + l[PART_TURBO] * .45f) * k, l[PART_TYRES] * k, l[PART_BRAKES] * k, l[PART_WEIGHT] * k, l[PART_NITROUS] * k);
}

static float to100(const carspec_t *s)
{
    car_t c; carinput_t in = { .throttle = 1 }; float t = 0; car_reset(&c, 0, 0, 0);
    for (; t < 12 && c.speed < 27.78f; t += 1 / 60.0f) car_step(&c, s, &in, 1, 0, NULL, 1 / 60.0f);
    return t;
}

static void look_at_part(void)
{
    uint8_t l[NUM_PARTS]; for (int k = 0; k < NUM_PARTS; k++) l[k] = me.part[k];
    if (l[game.cursor] < MAX_LEVEL) l[game.cursor]++;
    game.next = spec_of(l); game.next100 = to100(&game.next);
}

void game_init(void)
{
    static const color_t C[NUM_EVENTS] = { { 60, 225, 255, 255 }, { 120, 255, 120, 255 }, { 255, 90, 220, 255 } };
    for (int e = 0; e < NUM_EVENTS; e++) { places[e] = (place_t){ EVENTS[e].name, "SPRINT", ICON_FLAGS, e, .color = C[e] }; race_start_spot(e, &places[e].x, &places[e].z, &places[e].h); }
    places[NUM_EVENTS] = (place_t){ "REDLINE", "PERFORMANCE SHOP", ICON_WRENCH, -1, -212, 197, 3.14159f, { 255, 170, 50, 255 } };      /* tools/gen_city.py builds it */
    save_load();
#ifdef CASH
    me.cash = CASH;
#endif
    game = (game_t){ .near = -1, .target = me.races ? -1 : 0, .spec = spec_of(me.part), .fade = 1, .saved = true };
}

bool game_drives(void) { return game.mode == G_FREE || (game.mode == G_RACE && race.state == RACE_ON); }
void game_leave_race(void) { fading = true; wait_for = DO_CITY; }
static void then(int what) { fading = true; wait_for = what; }

static void finish_race(void)
{
    const racer_t *p = &race.r[0]; int e = race.event;
    game.mode = G_RESULTS; game.shown = 0; game.place = p->place; game.prize = EVENTS[e].prize * SHARE[p->place - 1];
    game.best = me.best[e] == 0 || p->finish < me.best[e];
    if (game.best) me.best[e] = p->finish;
    if (!me.place[e] || p->place < me.place[e]) me.place[e] = p->place;
    me.cash += game.prize; me.races++; me.wins += p->place == 1; me.rep += (RACERS - p->place) * 10 * (e + 1);
    game.saved = save_store(); sound_play(p->place == 1 ? SND_WIN : SND_LOSE);
}

static void act(car_t *car)
{
    static float bx, bz, bh;
    switch (wait_for) {
    case DO_RACE: race_begin(race_event, car, &game.spec); traffic_init(RACE_TRAFFIC, 70); game.mode = G_RACE; game.near = game.target = -1; break;
    case DO_SHOP: { const place_t *p = &places[game.near]; bx = car->x; bz = car->z; bh = car->h; car_reset(car, p->x, p->z, p->h); game.mode = G_SHOP; game.cursor = 0; game.t100 = to100(&game.spec); look_at_part(); if (game.target == game.near) game.target = -1; break; }
    case DO_LEAVE_SHOP: (void)bx; (void)bz; (void)bh; game.mode = G_FREE; break;
    case DO_CITY: {
        race_quit(); traffic_init(TRAFFIC, 50); game.mode = G_FREE;
        int owned = 0; for (int k = 0; k < NUM_PARTS; k++) owned += me.part[k];
        if (!owned && me.cash >= PARTS[PART_BRAKES].price[0]) game.target = NUM_EVENTS;      /* first money: here is where to spend it */
        break; }
    default: break;
    }
    wait_for = DO_NOTHING; fading = false;
}

static void shop_step(joypad_buttons_t p, int dy)
{
    if (dy) { game.cursor = (game.cursor + dy + NUM_PARTS) % NUM_PARTS; look_at_part(); sound_play(SND_MOVE); }
    if (p.a) {
        int l = me.part[game.cursor], cost = l < MAX_LEVEL ? PARTS[game.cursor].price[l] : 0;
        if (l >= MAX_LEVEL || me.cash < cost) sound_play(SND_NO);
        else { me.cash -= cost; me.part[game.cursor]++; game.spec = game.next; game.t100 = game.next100; look_at_part(); game.saved = save_store(); sound_play(SND_BUY); }
    }
    if (p.b || p.start) then(DO_LEAVE_SHOP);
}

bool game_step(car_t *car, joypad_buttons_t p, int sx, int sy, float dt)
{
    /* the stick as buttons, for the menus */
    static int was; int now = sx > 45 || sy < -45 ? 1 : sx < -45 || sy > 45 ? -1 : 0, move = now != was ? now : 0; was = now;
    if (p.d_down || p.d_right) move = 1;
    if (p.d_up || p.d_left) move = -1;

    if (fading) { game.fade = fminf(1, game.fade + dt * 5); if (game.fade >= 1) act(car); p = (joypad_buttons_t){ 0 }; move = 0; }
    else game.fade = fmaxf(0, game.fade - dt * 3);

    static int said; static int passed;
    switch (game.mode) {
    case G_FREE: {
        game.near = -1;
        for (int k = 0; k < NUM_PLACES; k++) { float dx = car->x - places[k].x, dz = car->z - places[k].z; if (dx * dx + dz * dz < 5.5f * 5.5f) game.near = k; }
        if (game.near >= 0 && p.c_right) { sound_play(SND_CHECK); if (places[game.near].event >= 0) { race_event = places[game.near].event; then(DO_RACE); } else then(DO_SHOP); }
        else if (p.c_left) { game.mode = G_MAP; game.cursor = game.target >= 0 ? game.target : 0; sound_play(SND_MOVE); }
        said = 4; passed = 0;
        break; }
    case G_MAP:
        if (move) { game.cursor = (game.cursor + move + NUM_PLACES) % NUM_PLACES; sound_play(SND_MOVE); }
        if (p.a) { game.target = game.target == game.cursor ? -1 : game.cursor; sound_play(SND_CHECK); game.mode = G_FREE; }
        else if (p.b || p.c_left || p.start) game.mode = G_FREE;
        break;
    case G_SHOP: shop_step(p, move); break;
    case G_RACE:
        if (race.state == RACE_GRID) { int n = ceilf(-race.clock); if (n < said && n <= 3 && n > 0) { said = n; sound_play(SND_COUNT); } if (n > 3) said = 4; }
        else if (said) { said = 0; sound_play(SND_GO); }
        if (race.passed > passed && race.passed < race.ncheck) sound_play(SND_CHECK);
        passed = race.passed;
        if (race.state == RACE_DONE) finish_race();
        break;
    case G_RESULTS:
        game.shown += dt; said = 4; passed = 0;
        if (game.shown > 1 && p.a) then(DO_CITY);
        else if (game.shown > 1 && p.b) { race_event = race.event; then(DO_RACE); }
        break;
    }

    /* the way to go */
    game.arrow = false; float ax = 0, az = 0;
    if (game.mode == G_RACE) { float h; race_point(race.r[0].at + 22 + car->speed * .9f, &ax, &az, &h); game.arrow = true; }
    else if ((game.mode == G_FREE && game.target >= 0 && game.near < 0) || game.mode == G_MAP) {
        static int tick, last = -1; int to = game.mode == G_MAP ? game.cursor : game.target;
        if (to != last || tick++ % 8 == 0) nav_route(car->x, car->z, car->h, places[to].x, places[to].z);
        last = to; nav_ahead(18 + car->speed * .8f, &ax, &az); game.arrow = game.mode == G_FREE;
    }
    if (game.arrow) {
        float a = atan2f(ax - car->x, az - car->z) - car->h - game.aim; while (a > 3.14159f) a -= 6.2831853f; while (a < -3.14159f) a += 6.2831853f;
        game.aim += a * fminf(1, 9 * dt); if (game.aim > 3.14159f) game.aim -= 6.2831853f; if (game.aim < -3.14159f) game.aim += 6.2831853f;
    }

    /* and the holograms */
    static holo_t h[NUM_PLACES + 8]; int n = 0;
    if (game.mode == G_FREE || game.mode == G_MAP)
        for (int k = 0; k < NUM_PLACES; k++) h[n++] = (holo_t){ HOLO_PLACE, places[k].icon, places[k].x, places[k].z, .r = places[k].color.r, .g = places[k].color.g, .b = places[k].color.b };
    if (game.mode == G_RACE || game.mode == G_RESULTS) {
        for (int k = race.passed; k < race.ncheck && k < race.passed + 2; k++) { const gate_t *g = &race.check[k]; bool end = k == race.ncheck - 1; h[n++] = (holo_t){ HOLO_GATE, end ? ICON_CHEQUERS : ICON_CHEVRON, g->x, g->z, g->h, g->half, .r = end ? 255 : 60, .g = 225, .b = end ? 120 : 255 }; }
        for (int k = 0, m = 0; k < race.nturn && m < 2; k++) if (race.turn[k].at > race.r[0].at - 25) {
            float in = race.turn[k].in, o = race.turn[k].half + 2; m++;
            h[n++] = (holo_t){ HOLO_ARROWS, ICON_CHEVRON, race.turn[k].x + sinf(in) * o, race.turn[k].z + cosf(in) * o, in, .left = sinf(race.turn[k].out - in) > 0, .r = 255, .g = 60, .b = 90 };
        }
    }
    render_holos(h, n);
    return game.mode == G_MAP || game.mode == G_SHOP;
}

bool game_camera(const car_t *car, float time, camera_t *cam)
{
    if (game.mode != G_SHOP) return false;
    float a = car->h + .42f + .38f * sinf(time * .3f), s = sinf(a), c = cosf(a), side = 2.0f;      /* aim beside the car: the menu is on the left */
    *cam = (camera_t){ car->x + s * 7.1f, 1.75f + .35f * sinf(time * .21f), car->z + c * 7.1f, car->x - c * side, .72f, car->z + s * side, .95f, 0 };
    return true;
}
