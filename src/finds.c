#include <math.h>
#include <stdio.h>
#include "city.h"
#include "demo.h"
#include "finds.h"
#include "game.h"
#include "roads.h"
#include "hill_names.h"
#include "sound.h"
#include "streets.h"

/* The save remembers each by its place in these lists: move them if you like, but add only at the end.
   All stand where a car fits: 2 m clear of anything solid. */
static const int16_t CASH_AT[NUM_CASH][2] = {
    { 204, -346 }, { -394, 113 }, { 124, 223 }, { -197, -346 }, { 374, -20 }, { -144, 69 }, { 77, -106 }, { -6, -47 },
    { 124, 102 }, { -6, 55 }, { 219, 246 }, { -289, 278 }, { 291, -114 }, { -225, 26 }, { 251, -267 }, { 374, 193 },
    { 81, -229 }, { -281, -260 }, { -406, -141 }, { 6, -294 }, { -86, -221 }, { -328, -114 }, { -101, 356 }, { -202, 141 },
    { 310, 246 }, { 251, -187 }, { 49, 246 }, { 251, 56 }, { -136, 286 }, { 324, -221 }, { 259, 324 }, { -275, 181 },
    { -281, -178 }, { -79, 26 }, { -144, -146 }, { -406, 202 }, { -212, 234 }, { 188, -130 }, { 316, 121 }, { -341, -10 },
    { 62, 335 }, { -72, -130 }, { -118, 166 }, { -27, 228 }, { -357, -315 }, { -376, 306 }, { 356, -296 }, { 337, 325 },
};
#define HIDDEN 36               /* from here on: behind the shops, beside the Rust Bowl, in the ring road's corners. Worth more */
#define ALL_CASH 10000          /* for the last one */

static const int16_t TIP_AT[NUM_TIPS][2] = {
    { 4, 172 }, { -63, 149 }, { -6, 320 }, { 84, 14 }, { 219, 149 }, { -185, 344 }, { 187, 356 }, { -144, -37 },
    { -281, 102 }, { 259, -22 }, { -6, -190 }, { 386, 105 }, { 386, 289 }, { -245, -114 }, { -406, 279 }, { 172, -221 },
    { -178, -221 }, { -394, -42 }, { 386, -144 }, { -86, -334 }, { 73, -346 }, { -362, -221 }, { 328, -334 }, { -314, -346 },
};

/* the nearest to the start come first */
const char *const TIPS[NUM_TIPS][2] = {
    { "C LEFT OPENS THE CITY MAP. PICK A RACE", "AND AN ARROW SHOWS YOU THE WAY." },
    { "TAP Z WHILE TURNING TO START A DRIFT,", "THEN HOLD THE GAS AND STEER TO SHAPE IT." },
    { "GREEN HOLOGRAMS ARE CASH. LOOK BEHIND THE", "SHOPS AND IN THE CORNERS OF THE CITY." },
    { "A RED SQUARE ON THE SMALL MAP IS A RIVAL.", "PULL UP CLOSE AND PRESS C RIGHT TO RACE." },
    { "NITROUS FILLS UP BY ITSELF,", "AND MUCH FASTER WHILE YOU SLIDE." },
    { "WATER ON ONE SIDE MEANS YOU ARE ON THE", "SOUTH RING. IT IS FLAT, AND GOOD FOR SPEED." },
    { "IN A DRIFT EVENT, HITTING ANYTHING LOSES", "THE SLIDE YOU ARE IN. END IT CLEANLY." },
    { "REDLINE SELLS PARTS. ENOUGH OF THEM LIFT", "YOUR VEHICLE INTO A HIGHER TIER." },
    { "LOOKS COUNT: THE BETTER YOUR VEHICLE", "LOOKS, THE MORE REP A RACE GIVES YOU." },
    { "IN A DRAG RACE, HOLD THE REVS IN THE", "GREEN UNTIL GO. THEN SHIFT WITH Z." },
    { "AT DIALED IN, BETTER PARTS OPEN MORE", "SETTINGS. THE DYNO SHOWS YOUR POWER." },
    { "SPONSORS IN EVERY AREA OFFER ONE DEAL A", "CHAPTER. SIGN WITH R, THEN WIN FOR DOUBLE OR MORE." },
    { "BRAKES OF LEVEL 2 BRING ABS, LEVEL 3", "TRACTION CONTROL. TURN BOTH OFF TO DRIFT." },
    { "FAST OVER THE TOP OF A HILL AND YOU WILL", "FLY. LAND STRAIGHT." },
    { "GRASS IS SLIPPERY. KEEP YOUR WHEELS ON", "THE ROAD WHEN IT COUNTS." },
    { "SUVS AND MEDIUM TRUCKS ARE HEAVY CLASS", "AND HAVE RACES OF THEIR OWN." },
    { "LOOKS, PERFORMANCE AND DRIVER RANK EACH", "PAY A REWARD THREE TIMES ON THE WAY UP." },
    { "EVERY CLASS AND TIER HAS ITS OWN RACES.", "CHANGE VEHICLE AND THE CITY CHANGES TOO." },
    { "STUCK IN A RACE? PRESS START AND PICK", "BACK ON THE ROUTE." },
    { "BIG BRAKES WIN CIRCUITS. POWER AND LONG", "GEARS WIN ON THE RING ROAD." },
    { "S TIER IS HARDLY QUICKER THAN A.", "YOU PAY FOR THE STARES." },
    { "C UP CHANGES THE CAMERA.", "HOLD C DOWN TO LOOK BACK." },
    { "BASSLINE FITS A STEREO. D-PAD UP, OR", "THE OPTIONS, TURN IT ON OR OFF." },
    { "GALLUCCI BUILDS THE MOST EXPENSIVE", "VEHICLE IN TOWN. START SAVING." },
};

static struct { float x, z, t; bool cash; } pop;        /* the last one found flies up and fades */

static bool has(const uint8_t *bits, int k) { return bits[k >> 3] >> (k & 7) & 1; }
static int count(const uint8_t *bits, int n) { int c = 0; for (int k = 0; k < n; k++) c += has(bits, k); return c; }
int finds_cash(void) { return count(me.cash_found, NUM_CASH); }
int finds_tips(void) { return count(me.tips_found, NUM_TIPS); }

/* on the hillside: beside the middle of a road, so far along it in percent */
static const struct { uint8_t road, at; int8_t right; } HILL_CASH[NUM_HILL_CASH] = {
    { HS_SHORE_N, 40, 5 }, { HS_SHORE_S, 70, -5 }, { HS_HIGH_W, 50, 3 }, { HS_CHAPEL, 45, -2 }, { HS_STEPS, 50, 2 }, { HS_LANTERN, 60, 0 }, { HS_WELL_W, 50, 2 }, { HS_MILL_W, 50, -2 },
    { HS_MILL_N, 40, 2 }, { HS_WELL_S, 50, -2 }, { HS_STACK, 25, 3 }, { HS_STACK, 72, -3 }, { HS_NORTH_W, 45, 5 }, { HS_NORTH_E, 55, -5 }, { HS_RIDGE, 50, 5 }, { HS_SNAKE_A, 50, -2 },
    { HS_SNAKE_B, 50, 2 }, { HS_GOAT, 50, 0 }, { HS_CANYON, 30, 5 }, { HS_CANYON, 70, -5 }, { HS_VALE_W, 50, 3 }, { HS_WOODS_W, 60, -5 }, { HS_TERRACE, 55, 2 }, { HS_WOODS_E, 45, 5 },
};
static const int16_t *hill_cash_at(int k)
{
    static int16_t at[NUM_HILL_CASH][2]; static bool ready;
    if (!ready) for (int q = 0; q < NUM_HILL_CASH; q++) { float x, z, h; road_at(HILL_CASH[q].road, road_length(HILL_CASH[q].road) * HILL_CASH[q].at * .01f, HILL_CASH[q].right, &x, &z, &h); at[q][0] = lrintf(x); at[q][1] = lrintf(z); }
    ready = true; return at[k];
}
int finds_hill_cash(void) { return count(me.hill_cash, NUM_HILL_CASH); }

static float away2(const car_t *c, const int16_t *p) { float x = c->x - p[0], z = c->z - p[1]; return x * x + z * z; }

bool finds_step(const car_t *car, float dt)
{
    const float R2 = 3.4f * 3.4f;       /* a car at full speed moves 3 m a frame */
    if (pop.t > 0) pop.t -= dt;
    if (game.area == WORLD_HILLS) {
        for (int k = 0; k < NUM_HILL_CASH; k++) if (!has(me.hill_cash, k) && away2(car, hill_cash_at(k)) < R2) {
            me.hill_cash[k >> 3] |= 1 << (k & 7); const int worth = 300 + k % 4 * 100, n = finds_hill_cash(); me.cash += worth + (n == NUM_HILL_CASH ? ALL_CASH : 0);
            if (n == NUM_HILL_CASH) sprintf(game.note, "ALL HILLSIDE CASH: +$$%d", worth + ALL_CASH); else sprintf(game.note, "+$$%d   CASH %d OF %d", worth, n, NUM_HILL_CASH);
            game.note_t = n == NUM_HILL_CASH ? 6 : 2.5f; pop.x = hill_cash_at(k)[0]; pop.z = hill_cash_at(k)[1]; pop.t = 1; pop.cash = true; sound_play(SND_BUY); return true;
        }
        return false;
    }
    if (game.area != WORLD_CITY || car->y > city_height(car->x, car->z) + 3) return false;     /* on the bridge, over the street */
    for (int k = 0; k < NUM_CASH; k++) if (!has(me.cash_found, k) && (!DEMO || demo_cash(k)) && away2(car, CASH_AT[k]) < R2) {
        me.cash_found[k >> 3] |= 1 << (k & 7); int worth = k >= HIDDEN ? 1000 : 150 + k % 4 * 50, n = finds_cash(); me.cash += worth;
        if (n == NUM_CASH) { me.cash += ALL_CASH; sprintf(game.note, "ALL CASH FOUND: +$$%d", worth + ALL_CASH); }
        else if (DEMO && n >= DEMO_CASH) sprintf(game.note, "+$$%d   %d MORE " DEMO_SAYS, worth, NUM_CASH - DEMO_CASH);
        else sprintf(game.note, "+$$%d   CASH %d OF %d", worth, n, DEMO ? DEMO_CASH : NUM_CASH);
        game.note_t = n == NUM_CASH ? 6 : 2.5f; pop.x = CASH_AT[k][0]; pop.z = CASH_AT[k][1]; pop.t = 1; pop.cash = true; sound_play(SND_BUY); return true;
    }
    for (int k = 0; k < NUM_TIPS; k++) if (!has(me.tips_found, k) && away2(car, TIP_AT[k]) < R2) {
        me.tips_found[k >> 3] |= 1 << (k & 7); game.tip = k; game.tip_t = 9; pop.x = TIP_AT[k][0]; pop.z = TIP_AT[k][1]; pop.t = 1; pop.cash = false; sound_play(SND_CHECK); return true;
    }
    return false;
}

static holo_t holo(bool cash, float x, float z, float gone)
{
    return cash ? (holo_t){ HOLO_FIND, ICON_CASH, x, z, .half = gone, .r = 90, .g = 255, .b = 120 } : (holo_t){ HOLO_FIND, ICON_TIP, x, z, .half = gone, .r = 255, .g = 190, .b = 60 };
}

int finds_holos(const car_t *car, holo_t *h, int max)
{
    const float FAR2 = 170 * 170; int n = 0;
    if (pop.t > 0 && n < max) h[n++] = holo(pop.cash, pop.x, pop.z, 1 - pop.t);
    if (game.area == WORLD_HILLS) {
        for (int k = 0; k < NUM_HILL_CASH && n < max; k++) if (!has(me.hill_cash, k) && away2(car, hill_cash_at(k)) < FAR2) h[n++] = holo(true, hill_cash_at(k)[0], hill_cash_at(k)[1], 0);
        return n;
    }
    if (game.area != WORLD_CITY) return n;
    for (int k = 0; k < NUM_CASH && n < max; k++) if (!has(me.cash_found, k) && (!DEMO || demo_cash(k)) && away2(car, CASH_AT[k]) < FAR2) h[n++] = holo(true, CASH_AT[k][0], CASH_AT[k][1], 0);
    for (int k = 0; k < NUM_TIPS && n < max; k++) if (!has(me.tips_found, k) && away2(car, TIP_AT[k]) < FAR2) h[n++] = holo(false, TIP_AT[k][0], TIP_AT[k][1], 0);
    return n;
}
