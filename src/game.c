#include <math.h>
#include <string.h>
#include "awards.h"
#include "extras.h"
#include "bowl.h"
#include "enduro.h"
#include "pits_show.h"
#include "campaign.h"
#include "cup.h"
#include "demo.h"
#include "city.h"
#include "city_yards.h"
#include "game.h"
#include "derby_show.h"
#include "finds.h"
#include "front.h"
#include "roads.h"
#include "home.h"
#include "nav.h"
#include "netplay.h"
#include "track.h"
#include "sound.h"
#include "special.h"
#include "police_show.h"
#include "police.h"
#include "streets.h"
#include "traffic.h"
#include "tune.h"
#include "tuner.h"
#include "ui.h"

#ifndef TRAFFIC
#define TRAFFIC 14
#endif
#define RACE_TRAFFIC (TRAFFIC < 6 ? TRAFFIC : 6)

game_t game;
place_t places[NUM_PLACES];
/* what each place pays, as a share of the prize */
static const float SHARE[DERBY_CARS] = { 1, .5f, .25f, .1f, .05f };     /* fifth and worse only happens in a derby */

static enum { DO_NOTHING, DO_RACE, DO_SHOP, DO_RACEWAY, DO_BOWL, DO_CUP, DO_ENDURO, DO_HOME, DO_LEAVE_HOME, DO_LEAVE_SHOP, DO_CITY, DO_CROSS, DO_PLAY, DO_NEW, DO_TITLE, DO_LOBBY, DO_NET } wait_for;       /* happens when the screen is black */
static int race_event; static bool fading; static void then(int what); static unsigned duel_seed = 7;

static int my_class(void) { return vehicle_class(me.cur); }
static int my_tier(void) { return ride_tier(me.cur, &me.ride[me.cur]); }
bool game_may_enter(int e) { if (DEMO && demo_locked(e)) return false; if (e == BOSS) return campaign_boss_takes(my_class(), my_tier()); return (me.rep >= EVENTS[e].need || campaign_opens(e)) && EVENTS[e].cls == my_class() && EVENTS[e].tier == my_tier(); }
static bool on_hills(void) { return game.area == WORLD_HILLS; }
static bool on_highway(void) { return game.area == WORLD_HIGHWAY; }
static bool on_airport(void) { return game.area == WORLD_AIRPORT; }
int game_sponsor(int k) { return (game.mode == G_RACEWAY && game.rally ? RALLY_EVENT : on_hills() ? HILL_SPONSOR : on_airport() ? AIR_SPONSOR : TRACK_EVENT) + game.set * SET_SPONSORS + k; }
static bool in_city(void) { return game.area == WORLD_CITY; }
int game_races(void) { return on_airport() ? SET_AIR : on_highway() ? SET_HWAY + 1 : on_hills() ? SET_HILLS : SET_RACES; }
int game_race(int k)
{
    if (on_highway() && k == SET_HWAY) return HWAY_SPEED + game.set;           /* the speed traps came later and stand behind the others */
    return (on_airport() ? AIR_EVENT + game.set * SET_AIR : on_highway() ? HWAY_EVENT + game.set * SET_HWAY : on_hills() ? HILL_EVENT + game.set * SET_HILLS : game.set * SET_RACES) + k;
}
/* where a point of the area we are in lies on the picture of the whole map: PLACE and B in tools/world_map.py */
void game_whole(float x, float z, float *px, float *py)
{
    if (on_airport()) z -= 1436; else if (on_hills()) { const float t = x; x = 364 - z; z = 1515 + t; }
    *px = (x + 1070) / 10; *py = (z + 2210) / 10;
}
int game_won(int first, int n) { int won = 0; for (int e = first; e < first + n; e++) won += *place_of(e) == 1; return won; }
int game_medals(int first, int n, int *of) { int got = 0; *of = 0; for (int e = first; e < first + n; e++) if (race_trial(e)) { ++*of; got += race_medal(e, *best_of(e)) > MEDAL_NONE; } return got; }
const char *race_rule(int e)         /* whose race it is, in words */
{
    static char b[16]; sprintf(b, "%s %c", EVENTS[e].cls == CLASS_HEAVY ? "HEAVY" : "STREET", " CBAS"[EVENTS[e].tier]); return b;
}
const char *game_tier(void)
{
    static char b[16]; sprintf(b, "%s %s", my_class() == CLASS_HEAVY ? "HEAVY" : "STREET", ride_tier_name(me.cur, &me.ride[me.cur])); return b;
}

/* the races for what the player drives take their places in the area; says whether they are others than before */
static bool gather_races(void)
{
    static const color_t C[NUM_RACE_TYPES] = { { 60, 225, 255, 255 }, { 120, 255, 120, 255 }, { 255, 200, 50, 255 }, { 255, 90, 220, 255 }, { 255, 70, 70, 255 }, { 255, 140, 40, 255 }, { 255, 110, 60, 255 } };
    static const uint8_t ICON[NUM_RACE_TYPES] = { ICON_FLAGS, ICON_LOOP, ICON_TREE, ICON_SLIDE, ICON_DUEL, ICON_GAUGE, ICON_CRASH };
    static const char *const TYPE[NUM_RACE_TYPES] = { "SPRINT", "CIRCUIT", "DRAG", "DRIFT", "DUEL", "SPEED TRAPS", "DERBY" };
    const int set = race_set(my_class(), my_tier()); if (set == game.set) return false;
    game.set = set; game.pick = 0; if (game.target < SET_RACES) game.target = -1;
    for (int k = 0; k < SET_RACES; k++) { if (k >= game_races()) { places[k].gone = true; continue; } int e = game_race(k), t = EVENTS[e].type; places[k] = (place_t){ EVENTS[e].name, TYPE[t], ICON[t], e, -1, .color = C[t] }; race_start_spot(e, &places[k].x, &places[k].z, &places[k].h); }
    return true;
}

/* the shops, the garage and the way out of the area the player drives about in */
static void gather_places(void)
{
    static const uint8_t PAD[NUM_SHOPS] = { [SHOP_PERF] = PAD_PEAK, [SHOP_DEALER] = PAD_VISTA, [SHOP_BODY] = PAD_VINE, [SHOP_PAINT] = PAD_LACQUER, [SHOP_AUDIO] = PAD_OWL, [SHOP_TUNE] = PAD_BARN };
    static const char *const NAME[NUM_SHOPS] = { [SHOP_PERF] = "PEAK POWER", [SHOP_DEALER] = "VISTA AUTO", [SHOP_BODY] = "VINE AND CO", [SHOP_PAINT] = "LACQUER", [SHOP_AUDIO] = "NIGHT OWL", [SHOP_TUNE] = "DYNO BARN" }; static const float YARD[][3] = { YARD_SHOPS };        /* the last ones are inside buildings of the city */
    const bool hills = on_hills(), city = in_city();
    for (int k = 0; k < NUM_SHOPS; k++) {
        place_t *p = &places[SHOP_PLACE + k]; *p = (place_t){ SHOPS[k].name, SHOPS[k].what, SHOPS[k].icon, -1, k, SHOPS[k].x, SHOPS[k].z, 3.14159f, SHOPS[k].color };
        if (k >= SHOP_CARBON) { const float *y = YARD[k - SHOP_CARBON]; p->x = y[0]; p->z = y[1]; p->h = y[2]; p->gone = !city; continue; }
        if (hills) { p->name = NAME[k]; road_pad(PAD[k], &p->x, &p->z, &p->h); }
        p->gone = on_highway() || on_airport();
    }
    places[RACEWAY] = (place_t){ "SR64 RACEWAY", "SPONSOR RACES", ICON_CHEQUERS, -1, -1, 374, 82, 3.14159f, { 255, 206, 70, 255 }, .gone = on_highway() };
    if (hills) { place_t *p = &places[RACEWAY]; p->name = "SUMMIT CLUBHOUSE"; p->x = CLUB_X; p->z = CLUB_Z; }
    if (on_airport()) { place_t *p = &places[RACEWAY]; p->name = "VIP LOUNGE"; p->x = LOUNGE_X; p->z = LOUNGE_Z; }
    places[DERBY_PLACE] = (place_t){ "THE RUST BOWL", "DEMOLITION DERBIES", ICON_CRASH, -1, -1, BOWL_X, BOWL_Z, 3.14159f, { 255, 130, 50, 255 }, .gone = !city };
    float rx, rz, rh; road_pad(PAD_RALLY, &rx, &rz, &rh);         /* the sponsors on one side of the arch, the special event on the other */
    places[RALLY_PLACE] = (place_t){ "MUDHOUND RALLY PARK", "SPONSOR RALLIES", ICON_CHEQUERS, -1, -1, rx - RALLY_BESIDE * cosf(rh), rz + RALLY_BESIDE * sinf(rh), rh, { 240, 150, 70, 255 }, .gone = !hills };
    places[CUP_PLACE] = (place_t){ "THE STREET CUP", "TOURNAMENTS", ICON_TROPHY, -1, -1, CUP_X, CUP_Z, 3.14159f, { 255, 214, 90, 255 }, .gone = !city };
    places[ENDURO_PLACE] = (place_t){ "THE SPEEDWAY", "ENDURANCE RACES", ICON_WRENCH, -1, -1, ENDURO_X, ENDURO_Z, 3.14159f, { 255, 206, 70, 255 }, .gone = !on_airport() };
    places[HOME] = (place_t){ hills ? "HILLSIDE GARAGE" : "YOUR GARAGE", "ALL YOUR VEHICLES", ICON_HOME, -1, -1, 61.75f, 197, 3.14159f, { 255, 206, 110, 255 }, .gone = on_highway() };
    if (on_airport()) { place_t *p = &places[HOME]; p->name = "HANGAR 5"; p->x = 534; p->z = 240; p->h = 1.5708f; }        /* the one that is open at both ends */
    if (hills) road_pad(PAD_HOME, &places[HOME].x, &places[HOME].z, &places[HOME].h);
    places[BRIDGE] = (place_t){ hills ? "DOWNTOWN" : "THE HILLSIDE", "OVER THE BRIDGE", ICON_CHEVRON, -1, -1, hills ? -505 : 214, hills ? 150 : 158, 0, { 120, 220, 150, 255 } };
    if (on_highway()) places[BRIDGE] = (place_t){ "AIRPORT", "THROUGH THE GATE", ICON_CHEVRON, -1, -1, -2, -782, 0, { 190, 150, 255, 255 } };
    if (on_airport()) places[BRIDGE] = (place_t){ "HIGHWAY", "OUT OF THE AIRPORT", ICON_CHEVRON, -1, -1, 0, 606, 0, { 255, 190, 70, 255 } };
    places[WAY_WEST] = (place_t){ city ? "HIGHWAY WEST" : "DOWNTOWN", city ? "ONTO THE HIGHWAY" : "OFF THE HIGHWAY", ICON_CHEVRON, -1, -1, city ? -420 : -556, city ? 20 : 9, 0, { 255, 190, 70, 255 }, .gone = hills || on_airport() };
    places[WAY_EAST] = (place_t){ city ? "HIGHWAY EAST" : "BRIDGE", city ? "ONTO THE HIGHWAY" : "OFF THE HIGHWAY", ICON_CHEVRON, -1, -1, city ? 404 : 638, city ? 250 : 208, 0, { 255, 190, 70, 255 }, .gone = hills || on_airport() };
    special_place(); game.set = -1; gather_races();
}

/* The ways between the areas: drive into the box in one, and be at that place in the other. The first one into an area is where one starts there. */
static const struct { uint8_t from, to; short x0, z0, x1, z1; float x, y, z, h; } WAYS[] = {
    { WORLD_CITY, WORLD_HILLS, 190, 416, 240, 999, -496, ON_GROUND, 153.5f, 1.5708f }, { WORLD_HILLS, WORLD_CITY, -999, 136, -520, 164, 217.8f, 99, 398, 3.14159f },
    { WORLD_CITY, WORLD_HIGHWAY, -999, 4, -440, 36, -574, ON_GROUND, 8, -1.505f }, { WORLD_HIGHWAY, WORLD_CITY, -561, -10, -500, 28, -424, ON_GROUND, 23, 1.5708f },
    { WORLD_CITY, WORLD_HIGHWAY, 420, 234, 999, 266, 654, ON_GROUND, 213.5f, 1.383f }, { WORLD_HIGHWAY, WORLD_CITY, 590, 186, 643, 226, 404, ON_GROUND, 247, -1.5708f },
    { WORLD_HIGHWAY, WORLD_AIRPORT, -14, -999, 10, -786, 3.2f, ON_GROUND, 598, 3.14159f }, { WORLD_AIRPORT, WORLD_HIGHWAY, -14, 612, 14, 999, -5.2f, ON_GROUND, -772, 0 },
};
#define NUM_WAYS (int)(sizeof WAYS / sizeof *WAYS)
static int way_at(const car_t *c) { for (int k = 0; k < NUM_WAYS; k++) if (WAYS[k].from == game.area && c->x > WAYS[k].x0 && c->x < WAYS[k].x1 && c->z > WAYS[k].z0 && c->z < WAYS[k].z1) return k; return -1; }
static int crossing;
static void not_yet(int e) { if (DEMO && demo_locked(e)) demo_ask(race_venue(e) == AT_DRIFT ? ASK_DRIFT : ASK_RACEWAY); else sound_play(SND_NO); }

/* In a shared city everyone follows the host: what is open there is open to all. */
int game_closed(int world)
{
    const venue_t v = world == WORLD_HILLS ? ON_HILLS : world == WORLD_AIRPORT ? AT_AIRPORT : IN_CITY;
    return campaign_open(v) || (game_together() && netplay.on && netplay.chapters >= campaign_needs(v)) ? 0 : campaign_needs(v);
}

/* A closed way has a fence of light across it, some metres before the box. Returns its line, with its height in at, or false when the way k is open or not from here. */
static bool way_fence(int k, gate_t *g)
{
    if (WAYS[k].from != game.area || !game_closed(WAYS[k].to)) return false;
    const bool south = WAYS[k].to == WORLD_HILLS;
    *g = (gate_t){ .x = south ? 214 : -2, .z = south ? 404 : -778, .h = south ? 0 : 3.14159f, .half = south ? 7 : 9 };
    g->at = city_surface(g->x, 99, g->z).y;
    return true;
}
/* Nobody drives through it. Seconds of notice before it: what opens the way */
static void way_stops(car_t *c)
{
    gate_t g;
    for (int k = 0; k < NUM_WAYS; k++) if (way_fence(k, &g) && c->x > WAYS[k].x0 && c->x < WAYS[k].x1) {
        const float s = cosf(g.h) > 0 ? 1 : -1, left = (g.z - c->z) * s;         /* metres to go */
        if (left < 60 && c->y > g.at - 4 && game.note_t <= .1f) { const int ch = game_closed(WAYS[k].to); const char *what = WAYS[k].to == WORLD_HILLS ? "THE HILLSIDE" : "THE AIRPORT"; if (DEMO) sprintf(game.note, "%s IS " DEMO_SAYS, what); else sprintf(game.note, "%s OPENS WHEN YOU BEAT %s", what, CHAPTER[ch - 1].boss); game.note_t = 1; }
        if (left < 2.4f) { c->z = g.z - 2.4f * s; if (c->vz * s > 0) { if (c->vz * s > 4) sound_play(SND_NO); c->vz *= -.25f; c->vx *= .7f; c->speed = c->vx * sinf(c->h) + c->vz * cosf(c->h); } }
    }
}
void game_arrive(car_t *car) { for (int k = 0; k < NUM_WAYS; k++) if (WAYS[k].to == game.area) { place_car_at(car, WAYS[k].x, WAYS[k].y, WAYS[k].z, WAYS[k].h); return; } }

/* back on the nearest road, or in a race where it left the route */
void game_back(car_t *car)
{
    float x, z, h, y = ON_GROUND; const float n = car->nitro;
    if (race.state != RACE_OFF) { race_point(race.r[0].at, &x, &z, &h); y = race_height(race.r[0].at); }
    else if (!isfinite(car->x + car->z)) { game_arrive(car); return; }
    else if (in_city()) street_near(car->x, car->z, &x, &z, &h);
    else { int r = 0; float along = 0; road_snap(car->x, car->z, &r, &along); road_at(r, along, road_half(r) * .45f, &x, &z, &h); }
    place_car_at(car, x, y, z, h); car->nitro = isfinite(n) ? n : 1;
}
/* true when a car has got out of the world, which nothing should let it do. And whoever pushes against something for a while is told of the way out */
bool game_stuck(const car_t *c, const carinput_t *in, float dt)
{
    static float still; if (!isfinite(c->x + c->y + c->z)) return true;
    if (game.fade > .05f) return false;                 /* on the way to another area */
    const float w = (streets.gw - 1) * 2, d = (streets.gh - 1) * 2; if (c->x < streets.x0 + 2 || c->z < streets.z0 + 2 || c->x > streets.x0 + w || c->z > streets.z0 + d || c->y < city_surface(c->x, c->y, c->z).y - 6) return true;
    still = (in->throttle > .5f || in->brake > .5f) && !in->handbrake && c->speed < 1 && c->wreck <= 0 && !(pits.on && pits.car[0].state > PIT_CALLED) ? still + dt : 0;
    if (still > 4 && game.note_t <= 0) { strcpy(game.note, game.trial ? "STUCK? START: START AGAIN" : race.state != RACE_OFF ? "STUCK? START: BACK ON THE ROUTE" : "STUCK? START: BACK ON THE ROAD"); game.note_t = 4; still = -8; }
    return false;
}

/* the chapter's boss takes a place in the city, and nowhere else, once every goal is met, and drives something of the player's tier */
static void gather_boss(void)
{
    campaign_check(); const bool there = campaign_boss() && in_city(), was = game.places == NUM_PLACES; const int ch = campaign_chapter();
    game.places = there ? NUM_PLACES : NUM_PLACES - 1; if (!there && game.target == BOSS_PLACE) game.target = -1;
    if (!there) return;
    race_boss(ch, my_class(), my_tier(), campaign_won());
    places[BOSS_PLACE] = (place_t){ CHAPTER[ch].boss, "BOSS", ICON_CROWN, BOSS, -1, .color = { 255, 160, 40, 255 } }; boss_spot(ch, &places[BOSS_PLACE].x, &places[BOSS_PLACE].z, &places[BOSS_PLACE].h);
    if (!was && !campaign_won()) { game.target = BOSS_PLACE; sprintf(game.next_note, "%s WANTS TO RACE YOU", CHAPTER[ch].boss); }
}

/* how far the player's rep has come through what the tier asks for */
static float rep_level(void)
{
    static const short LO[5] = { 0, 0, 120, 400, 900 }, HI[5] = { 1, 160, 400, 900, 1600 }; int t = my_tier();
    return fmaxf(0, fminf(.9f, (float)(me.rep - LO[t]) / (HI[t] - LO[t])));
}

/* a new rival joins the traffic: who it is follows from the seed, so the race later gets the same one */
static void new_rival(const car_t *car)
{
    static const car_t NOWHERE; duel_seed = duel_seed * 1664525u + 1013904223u + me.races;
    race_duel(car ? car : &NOWHERE, my_class(), my_tier(), rep_level(), duel_seed); campaign_duel(duel_seed);
    look_t l; look_random(&l, duel_seed, my_tier() > 3 ? 3 : my_tier()); if (!l.neon.a) l.neon = RGBA32(255, 60, 60, 255); game.rival = l; traffic_rival(EVENTS[DUEL].veh[0], &l);
}

int game_perf(void) { carspec_t s = ride_spec(me.cur, &me.ride[me.cur]); return score_perf(&s); }

/* the three scores each pay out three times on the way up */
static void rewards(void)
{
    static const struct { const char *what; int at[3]; } GOAL[3] = { { "LOOKS", { 25, 60, 100 } }, { "PERFORMANCE", { 125, 160, 200 } }, { "DRIVER RANK", { 35, 60, 82 } } };
    static const int CASH_[3] = { 800, 2500, 6000 };
    const int v[3] = { score_looks(&me.ride[me.cur]), game_perf(), (int)me.rank };
    for (int g = 0; g < 3; g++) for (int k = 0; k < 3; k++) if (v[g] >= GOAL[g].at[k] && !(me.rewards >> (g * 3 + k) & 1)) {
        me.rewards |= 1 << (g * 3 + k); me.cash += CASH_[k]; me.rep += 5 + 5 * k;
        sprintf(game.note, "%s REWARD %d: +$$%d", GOAL[g].what, k + 1, CASH_[k]); game.note_t = 5;
    }
}

/* the player's vehicle, set up for this kind of race; or for the street, when type is -1 */
int game_suits(int type)
{
    static const uint8_t SUITS[NUM_RACE_TYPES] = { P_SPRINT, P_CIRCUIT, P_DRAG, P_DRIFT, P_SPRINT, P_SPRINT, [RT_TEST] = P_DRAG, [RT_CONES] = P_CIRCUIT, [RT_OUTRUN] = P_SPRINT, P_STREET };
    return type < 0 ? P_STREET : SUITS[type];
}
static void set_up(int type)
{
    const int suits = game_suits(type); game.spec = tuned_spec(me.cur, &me.ride[me.cur], suits); game.psi = ride_psi(me.cur, &me.ride[me.cur], suits);
}

void game_changed(void)
{
    set_up(-1); rewards();
    if (gather_races()) sprintf(game.next_note, on_airport() ? "%s: NEW RACES AT THE AIRPORT" : on_highway() ? "%s: NEW RACES ON THE HIGHWAY" : on_hills() ? "%s: NEW RACES ON THE HILL" : "%s: NEW RACES IN THE CITY", race_rule(game_race(0)));
    gather_boss();
    game.saved = save_store();
}

/* into the other area, if the player is not there already; the car has to be put somewhere after it */
static void go_to(int area)
{
    if (world_now != area) render_world(area);
    if (game.area != area) { game.area = area; game.target = game.near = -1; gather_places(); }
}
void game_go(int area) { go_to(area); }

static bool beaten;            /* the race just won was against the boss: the story goes on after the results */

/* into the city with whoever `me` is now */
static void begin(void)
{
    game = (game_t){ .near = -1, .places = NUM_PLACES - 1, .target = me.races ? -1 : 0, .fade = 1, .saved = true, .set = -1 };
    int first = game.target; beaten = false; special_forget(); gather_places(); game.target = first;
#ifdef CHAPTER_AT       /* 0 to 8; with GOALS_MET its boss waits */
    me.story = (campaign_t){ .chapter = CHAPTER_AT, .unseen = CHAPTER_AT < 8, .met = 1 };
#endif
#ifdef GOALS_MET
    me.story.done = GOALS_MET; me.story.unseen = 0;
#endif
    set_up(-1); gather_boss(); new_rival(NULL);
}

void game_init(void)
{
    save_load();
#ifdef CASH
    me.cash = CASH;
#endif
#ifdef REP
    me.rep = REP;
#endif
#ifdef START_PARTS
    for (int k = 0; k < NUM_PARTS; k++) me.ride[0].part[k] = START_PARTS;
#endif
#ifdef OWN      /* the first so many vehicles, dressed up a little */
    for (int v = 0; v < OWN; v++) me.ride[v] = (ride_t){ .own = 1, .paint = (v * 5 + 3) % 12, .wing = v % 3, .kit = v % 4 == 1 };
#endif
#ifdef RIDE
    me.cur = RIDE; me.ride[RIDE].own = 1;
#endif
#ifdef DRESS
#include "../tools/trailer/hero.h"
#endif
#ifdef DRESS     /* for tests: what the vehicle wears, as in -DDRESS="r->kit=1;r->hood=2" */
    { ride_t *r = &me.ride[me.cur]; DRESS; }
#endif
#ifdef WITH_RADIO  /* for tests: the radio plays */
    me.ride[me.cur].stereo = 3; me.radio = 1;
#endif
    sound_levels(1 - me.set.quiet_music * .1f, 1 - me.set.quiet_fx * .1f);
    begin();
#if !defined(START_AT) && !defined(START_RACE) && !defined(START_DERBY) && !defined(AUTOBENCH) && !defined(SPOT)
    game_front(FRONT_TITLE);
#endif
#ifdef START_DERBY       /* and this into a derby, so hard, in the vehicle of RIDE */
    derby_event(&EVENTS[DUEL], vehicle_class(me.cur), my_tier(), START_DERBY); EVENTS[DUEL].prize = 2000; race_event = DUEL; then(DO_RACE);
#endif
#ifdef START_RACE
    race_event = START_RACE; then(DO_RACE);        /* for tests: straight into a race */
#endif
}

void game_front(int page) { game.mode = G_FRONT; game.page = page; game.fade = 1; }
void game_title(void)
{
    /* the host closes the city for everyone, and all are back in NetCart's lobby; a guest just leaves */
    if (game_together() && netplay.on && netplay.host) { netplay_do(NC_END_GAME, 0); return; }
    if (game_together()) { netplay_do(NC_LEAVE, 0); game.online = false; }
    then(DO_TITLE);
}
bool game_together(void) { return game.online && !game.quick; }

bool game_drives(void) { return game.mode == G_FREE || (game.mode == G_RACE && race.state == RACE_ON); }
bool game_cut_off(void) { return game.online && !netplay.on; }
void game_leave_race(void) { if (game.mode == G_RACE && !game.quick) special_left(race.event); fading = true; wait_for = !game.quick ? DO_CITY : game_cut_off() ? DO_NET : DO_LOBBY; }
static void then(int what) { fading = true; wait_for = what; }
static void try_alone(int event) { sound_play(SND_CHECK); race_event = event; game.trial = true; then(DO_RACE); }
void game_again(void) { race_event = race.event; then(DO_RACE); }
static int entering;        /* the shop DO_SHOP goes into: game.near may be gone by then, the car rolls on while the screen fades */


/* The others' news may be on its way. In a speed trap run for money the slower ones can still score, so everybody gets to come in first, within reason. */
static bool all_in(void)
{
    const float since = race.clock - race.r[0].finish;
    if (!game.joined) return true;
    if (since <= .5f) return false;
    if (game.quick || !netplay.paid || EVENTS[race.event].type != RT_SPEED || since > 20) return true;
    for (int k = 1; k < race.nr; k++) if (race.r[k].remote && !race.r[k].finish) return false;          /* the cars of those who left do not count */
    return true;
}

/* A better time than ever, in a race or a time trial: it is kept, and pays for each medal that it reaches for the first time. A medal follows from the
   best time, so nothing else has to be saved */
static float split[CHECKS], best_split[CHECKS]; static int split_for = -1;          /* the checkpoints of this run, and those of the best one if it was driven since the console was switched on */
static bool new_time(int id, float t)
{
    static const float PART[NUM_MEDALS] = { 0, .10f, .15f, .25f };       /* of what a win pays */
    float *best = best_of(id); if (*best > 0 && t >= *best) return false;
    const medal_t had = race_medal(id, *best), now = race_medal(id, t); float part = 0; for (int m = had + 1; m <= now; m++) part += PART[m];
    *best = t; if (now > had) { game.medal = now; game.medal_pays = EVENTS[id].prize * part + .5f; me.cash += game.medal_pays; me.rep += game.rep_medal = EVENTS[id].rep * part + .5f; }
    memcpy(best_split, split, sizeof split); split_for = id; return true;
}

/* Races in the streets of the city, on the highway and on the hillside are against the law. Those at a place built for it are not, nor is what a sponsor or
   an organizer runs: the sponsors' races, the Street Cup and most special events. Where the cars themselves change hands there are no police either: being
   caught never costs a car. Time trials, Quickplay and a shared city stay as they were */
static bool in_the_street(int e)
{
    const venue_t v = race_venue(e); if (v != IN_CITY && v != ON_HIGHWAY && v != ON_HILLS) return false;
    if (game.trial || game.quick || game.online || game.bowl || cup.on || special_stakes(e) || (e >= HILL_SPONSOR && e < HILL_SPONSOR + SETS * SET_SPONSORS)) return false;
    return e != SPECIAL || special.kind == SP_SPEED || special.kind == SP_OUTRUN;
}

/* a street race is over, and nobody stops: the player drives on, and so do the others */
static bool nabbed;
static void next_stop(bool lost_boss)
{
    int owned = 0; for (int k = 0; k < NUM_PARTS; k++) owned += me.ride[me.cur].part[k];
    if (!owned && game.target < 0 && shop_can_afford_something()) game.target = SHOP_PLACE + SHOP_PERF;      /* first money: here is where to spend it */
    else if (lost_boss && in_city()) game.target = BOSS_PLACE;
}
static void drive_on(const car_t *car, bool caught)
{
    const event_t *e = &EVENTS[race.event]; typeof(game.done) *d = &game.done; const float t = race.r[0].finish; const bool points = race_scored(e);
    *d = (typeof(game.done)){ .t = 8, .place = caught ? 0 : game.place, .cash = game.prize + game.bonus + game.medal_pays, .rep = game.rep + game.rep_medal };
    if (race.event == DUEL || race.event == BOSS) snprintf(d->name, sizeof d->name, "AGAINST %s", e->rival[0]); else snprintf(d->name, sizeof d->name, "%s", e->name);
    if (caught) strcpy(d->more, "THE RACE IS LOST");
    else if (!game.saved) strcpy(d->more, "NOT SAVED: NO CHIP");
    else if (game.medal) sprintf(d->more, "%s MEDAL TIME", MEDAL_NAME[game.medal]);
    else if (game.best) strcpy(d->more, points ? "NEW BEST SCORE" : "NEW BEST TIME");
    else if (points) sprintf(d->more, "%d POINTS", (int)race.score);
    else if (race.event != SPECIAL && t > 0) { const int c = t * 100 + .5f; sprintf(d->more, "TIME %d:%02d.%02d", c / 6000, c / 100 % 60, c % 100); }
    const bool lost_boss = race.event == BOSS && !beaten && !campaign_won();
    rovers_go(); special_settle(); set_up(-1); race_quit(); gather_boss(); traffic_more(TRAFFIC); new_rival(car); game.street = false; game.mode = G_FREE; next_stop(lost_boss);
}
void game_busted(void) { nabbed = game.mode == G_RACE && game.street; }
static void race_lost(const car_t *car)
{
    game.prize = game.rep = game.bonus = game.medal_pays = game.rep_medal = 0; game.medal = MEDAL_NONE; game.best = false;
    me.races++; me.rank -= me.rank * .22f; special_left(race.event); game.saved = save_store(); drive_on(car, true);
}

static void finish_race(const car_t *car)
{
#ifdef ALWAYS_WIN        /* for tests */
    for (int k = 1; k < race.nr; k++) if (race.r[k].place < race.r[0].place) race.r[k].place++;
    race.r[0].place = 1;
#endif
    const racer_t *p = &race.r[0]; int id = race.event; const event_t *e = &EVENTS[id]; bool drift = race_scored(e);
    game.mode = G_RESULTS; game.shown = 0; game.place = p->place; game.best = false; game.bonus = game.deal = 0; game.medal = MEDAL_NONE; game.medal_pays = game.rep_medal = 0;
    game.friendly = game.joined && !game.quick && !netplay.paid; if (game.friendly) game.prize = game.rep = 0;
    if (game.quick || game.friendly) { sound_play(p->place == 1 ? SND_WIN : SND_LOSE); return; }
    if (game.trial) { game.prize = game.rep = 0; game.best = new_time(id, p->finish); game.saved = !game.best || save_store(); sound_play(game.best ? SND_WIN : SND_CHECK); return; }
    const bool pinks = id == DUEL && special.pinks, tournament = id == SPECIAL && cup.on, special_ = (id == SPECIAL && !cup.on) || pinks;
    const bool bowl = id == DUEL && game.bowl, duel = (id == DUEL && !bowl) || id == BOSS; float share = duel ? p->place == 1 : SHARE[p->place - 1], mark = drift ? race.score : p->finish;
    game.prize = e->prize * share; game.rep = e->rep * share * (1 + score_looks(&me.ride[me.cur]) / 200.0f) + .5f;
    if (tournament) cup_finish();
    else if (special_) special_finish(p->place);
    else if (bowl) bowl_finish(game.bowl - 1, p->place);
    else if (id == DUEL) game.rep = (game.rep + 1) / 2;           /* there is always another one round the corner */
    if (!duel && !special_ && !bowl && !tournament) {
        float *best = best_of(id); uint8_t *place = place_of(id);
        if (*place == 1) game.rep = (game.rep + 2) / 4;           /* everybody knows by now that you can win this one */
        if (!drift) game.best = new_time(id, mark); else if ((game.best = *best == 0 || mark > *best)) *best = mark;
        if (p->place == 1 && *place != 1) game.bonus = e->bonus;            /* a sponsor pays its bonus once */
        if (!*place || p->place < *place) *place = p->place;
        if (p->place == 1 && e->layout) game.deal = campaign_deal_won(id);
    }
    if (id == DUEL && !bowl && p->place == 1) { campaign_duel_won(); if (!extras) me.tally[TALLY_RIVALS]++; }
    /* driver rank: a running average of how races go; the harder ones reach higher */
    float level = fminf(1, (e->tier - 1) * .25f + e->hard * .25f), result = (duel ? (p->place == 1 ? 1 : .15f) : derby.on ? (DERBY_CARS - p->place) / 7.0f : fmaxf(0, RACERS - p->place) / 3.0f) * (62 + 38 * level); me.rank += (result - me.rank) * .22f;
    me.cash += game.prize + game.bonus + game.deal; me.races++; me.wins += p->place == 1; me.rep += game.rep;
    /* EVENTS[BOSS] stays as it is while the results show it */
    if (id == BOSS && p->place == 1 && !campaign_won()) { campaign_beaten(); beaten = true; game.next_note[0] = 0; for (venue_t v = IN_CITY; v <= AT_AIRPORT; v++) if (campaign_needs(v) == me.story.chapter) sprintf(game.next_note, "%s IS OPEN NOW", v == ON_HILLS ? "THE HILLSIDE" : "THE AIRPORT"); }
    rewards(); if (id != BOSS) gather_boss(); game.saved = special_keep(); sound_play(p->place == 1 ? SND_WIN : SND_LOSE);
    if (game.street) drive_on(car, false);
}

int game_skill(void) { return game.online && netplay.on && netplay.mode == NM_RACES && !netplay.host ? netplay.room_skill : set_skill(&me.set); }

static void act(car_t *car)
{
    hud_forget();
    rovers_gone();
    switch (wait_for) {
    case DO_RACE: {
        if (game.joined) game.trial = false;
        special_begin(race_event); if (cup.on) cup_next(); if (game.bowl) bowl_event(game.bowl - 1);
        const int world = (const uint8_t[]){ [IN_CITY] = WORLD_CITY, [AT_RACEWAY] = WORLD_TRACK, [ON_HILLS] = WORLD_HILLS, [ON_HIGHWAY] = WORLD_HIGHWAY, [AT_AIRPORT] = WORLD_AIRPORT, [AT_DRIFT] = WORLD_DRIFT, [AT_DERBY] = WORLD_DERBY, [AT_RALLY] = WORLD_RALLY }[race_venue(race_event)]; game.heading = EVENTS[race_event].layout; if (world != world_now) render_world(world);
        set_up(EVENTS[race_event].type); if (!game.joined) netplay_in_race(false); race_skill = game.joined ? netplay.skill : game_skill(); race_stage = game.joined ? netplay.stage : game.quick ? 0 : me.story.chapter; race.r[0].veh = me.cur; race_alone = game.trial; game.split_t = 0; game.street = in_the_street(race_event); nabbed = false; game.done.t = 0; race_begin(race_event, car, &game.spec); if (game.street) cops_grid(car); if (derby.on) derby_dress_up(); if (game.joined) netplay_in_race(true);
#ifdef SKIP
        race_skip(SKIP);
#endif
        int t = EVENTS[race_event].type; traffic_rival(-1, NULL);
        const bool alone = world == WORLD_TRACK || world == WORLD_DRIFT || world == WORLD_DERBY || world == WORLD_RALLY;
        if (game_together() && !alone) traffic_hide(game.trial || t == RT_DRAG || world == WORLD_AIRPORT);       /* the others are still out there: the traffic stays, but a drag strip is clear */
        else traffic_init(game.online || game.trial || t == RT_DRAG || t == RT_TEST || alone || (world == WORLD_AIRPORT && t != RT_OUTRUN) ? 0 : EVENTS[race_event].traffic && TRAFFIC ? EVENTS[race_event].traffic : t == RT_DRIFT ? 3 : world == WORLD_HILLS ? RACE_TRAFFIC - 2 : RACE_TRAFFIC, 70);
        game.mode = G_RACE; game.near = game.target = -1; game.duel = false; break; }
    case DO_SHOP: { const place_t *p = &places[game.near = entering]; place_car(car, p->x, p->z, p->h); game.mode = G_SHOP; shop_open(p->shop); if (game.target == game.near) game.target = -1; break; }
    case DO_BOWL: game.mode = G_BOWL; game.pick = 0; while (game.pick < BOWL_DERBIES - 1 && bowl_best(game.pick) == BOWL_WON) game.pick++; if (!bowl_open(game.pick)) game.pick--; if (game.target == DERBY_PLACE) game.target = -1; break;
    case DO_ENDURO: game.mode = G_ENDURO; game.pick = *place_of(enduro_event(0)) == 1; if (game.target == ENDURO_PLACE) game.target = -1; break;
    case DO_CUP: cup_open(); game.mode = G_CUP; if (game.target == CUP_PLACE) game.target = -1; break;
    case DO_RACEWAY: game.mode = G_RACEWAY; if (game.rally != (entering == RALLY_PLACE)) { game.rally = !game.rally; game.pick = 0; } if (game.pick >= SET_SPONSORS) game.pick = 0; if (game.target == entering) game.target = -1; break;
    case DO_HOME: render_world(WORLD_HALL); home_open(); game.mode = G_HOME; if (game.target == HOME) game.target = -1; break;
    case DO_LEAVE_HOME: { const place_t *p = &places[HOME]; render_world(game.area); gather_places(); gather_boss(); place_car(car, p->x, p->z, p->h); set_up(-1); new_rival(car); traffic_init(game_together() ? 1 : TRAFFIC, 50); game.mode = G_FREE; break; }
    case DO_LEAVE_SHOP: game.mode = G_FREE; new_rival(car); break;
    case DO_CITY: {
        const bool same = game_together() && world_now == game.area; netplay_in_race(false); game.joined = game.friendly = false;
        if (world_now != game.area) {         /* back to the gate of the raceway, the Rust Bowl, the Street Cup or the rally park, or to where the way to the drift grounds began */
            const bool drift = world_now == WORLD_DRIFT && race.event != SPECIAL; const place_t *gate = &places[cup.on ? CUP_PLACE : game.bowl ? DERBY_PLACE : world_now == WORLD_RALLY ? RALLY_PLACE : RACEWAY]; float x = gate->x, z = gate->z, h = gate->h;
            render_world(game.area); if (drift) race_start_spot(race.event, &x, &z, &h); if (race.event == SPECIAL && !cup.on) { x = special.x; z = special.z; h = special.h; } place_car(car, x, z, h);
        } else if (cup.on) place_car(car, places[CUP_PLACE].x, places[CUP_PLACE].z, places[CUP_PLACE].h);
        else if (contest.over) { float x, z, h; race_start_spot(race.event, &x, &z, &h); place_car(car, x, z, h); }        /* they pulled it out, and up again */
        special_settle(); game.bowl = 0; cup.on = game.trial = game.street = false;
        const bool lost_boss = game.mode == G_RESULTS && race.event == BOSS && !beaten && !campaign_won();
        set_up(-1); race_quit(); gather_boss(); new_rival(car); if (same) traffic_hide(false); else traffic_init(game_together() ? 1 : TRAFFIC, 50);
        game.mode = G_FREE;
        if (beaten) { beaten = false; game.mode = G_STORY; game.page = PAGE_OUTRO; }
        next_stop(lost_boss);
        break; }
    case DO_CROSS: {
        /* on over the bridge or down the road, as fast as before */
        const float v = car->speed, rpm = car->rpm; const int gear = car->gear; const typeof(WAYS[0]) *w = &WAYS[crossing]; const bool boss = w->to == WORLD_CITY && campaign_boss() && !campaign_won(), event = special.on && special.area != game.area && game.target == special_way(); go_to(w->to);
        place_car_at(car, w->x, w->y, w->z, w->h);
        car->speed = v; car->vx = sinf(car->h) * v; car->vz = cosf(car->h) * v; car->gear = gear; car->rpm = rpm;
        gather_boss(); if (boss) game.target = BOSS_PLACE;
        if (event) game.target = special_way();          /* on to where it is */
        new_rival(car); traffic_init(game_together() ? 1 : TRAFFIC, 70);
        break; }
    case DO_PLAY: case DO_NEW:
        if (wait_for == DO_NEW) { extras_forget(); save_new(); }
        begin(); front_place(car); game.online = netplay.on && netplay.mode == NM_CITY; if (game.online) place_car(car, car->x, car->z + 7 * netplay.seat, car->h);      /* one behind the other */
#ifdef CITY_ON          /* for tests: a shared city begins in this area */
        if (game.online) go_to(CITY_ON);
#endif
#ifdef CITY_AT          /* for tests: a shared city begins at this place */
        if (game.online) place_car(car, places[CITY_AT].x + 3 * netplay.seat, places[CITY_AT].z, places[CITY_AT].h);
#endif
#ifdef TRAILER_NET      /* for the trailer: four players in four different vehicles, done up */
#ifdef DRESS            /* the finale: each console has a ROM of its own */
        if (game.online) { ride_t *r = &me.ride[me.cur = RIDE]; r->own = 1; DRESS; game_changed(); } else
#endif
        if (game.online) {
            static const struct { uint8_t veh, paint, kit, wing, neon, decal; } R[4] = { { V_TENSHI, 3, 1, 2, 2, 2 }, { V_GRILLO, 6, 1, 1, 4, 1 }, { V_NORDEN, 9, 2, 2, 1, 3 }, { V_WASP, 12, 0, 0, 3, 0 } }; const typeof(R[0]) *q = &R[netplay.seat];
            ride_t *r = &me.ride[me.cur = q->veh]; r->own = 1; r->paint = q->paint; r->kit = q->kit; r->wing = q->wing; r->neon = q->neon; r->decal = q->decal; r->wide = 1; game_changed();
        }
#endif
#ifdef GUESTS_RIDE      /* and the guests come in another vehicle */
        if (game.online && !netplay.host) { me.ride[GUESTS_RIDE].own = 1; me.cur = GUESTS_RIDE; game_changed(); }
#endif
        traffic_init(game.online ? 1 : TRAFFIC, 22);          /* shared traffic comes by itself */
        if (campaign_intro_due()) { game.mode = G_STORY; game.page = PAGE_INTRO; }
        if (!extras) {          /* a save from before there were achievements has earned some already */
            int cash, rep; const bool any = awards_all(&cash, &rep); char m[16];
            if (any) { sprintf(game.next_note, "ACHIEVEMENTS: %s AND %d REP", ui_money(m, cash), rep); game.saved = save_store(); }
        }
        break;
    case DO_TITLE: case DO_LOBBY: case DO_NET: {
        const bool lobby = wait_for == DO_LOBBY, net = wait_for == DO_NET, back = game.mode == G_FRONT; game.bowl = 0; cup.on = false; game.trial = false; race_quit(); netplay_in_race(false); go_to(WORLD_CITY);
        save_quick(lobby); if (lobby != game.quick) { begin(); game.quick = lobby; }
        game.online = lobby && netplay.on; game.joined = false; front_lobby();
        traffic_rival(-1, NULL); front_place(car); traffic_init(TRAFFIC, 40); game.near = game.target = -1; game.duel = false; game_front(lobby ? FRONT_LOBBY : net ? FRONT_NET : back ? FRONT_MENU : FRONT_TITLE);
        break; }
    default: break;
    }
    wait_for = DO_NOTHING; fading = false;
}

/* the nearest place on the map in the direction the stick was pushed */
static int map_move(int from, int dx, int dy)
{
    int best = from; float bd = 1e9f;
    for (int k = 0; k < game.places; k++) {
        float x = places[k].x - places[from].x, z = places[k].z - places[from].z, along = x * dx + z * dy, side = fabsf(x * dy) + fabsf(z * dx);
        if (k == from || along < 4 || places[k].gone) continue;
        float d = along + side * 2.2f; if (d < bd) { bd = d; best = k; }
    }
    return best;
}

/* gates, closed roads and the arrows at the next turns */
int game_race_holos(holo_t *h)
{
    int n = 0; const bool cones = EVENTS[race.event].type == RT_CONES;
    if (cones) for (int k = contest.next; k < contest.ngate && k < contest.next + 2; k++) {        /* the two next gates among the cones */
        float x, z, a; race_point(contest.gate[k].at, &x, &z, &a); const float o = contest.gate[k].off; const bool now = k == contest.next;
        h[n++] = (holo_t){ HOLO_GATE, ICON_CHEVRON, x + cosf(a) * o, z - sinf(a) * o, a, GATE_HALF, .y = race_height(contest.gate[k].at), .low = true, .r = now ? 120 : 60, .g = now ? 255 : 150, .b = now ? 140 : 255 };
    }
    for (int k = cones && race.passed < race.ncheck ? race.ncheck - 1 : race.passed; k < race.ncheck && k < race.passed + 2; k++) { const gate_t *g = &race.check[k]; bool end = k == race.ncheck - 1; h[n++] = (holo_t){ HOLO_GATE, end ? ICON_CHEQUERS : ICON_CHEVRON, g->x, g->z, g->h, g->half, .y = g->y, .low = streets.floors && city_ceiling(g->x, g->y + 1, g->z) < 100, .r = end ? 255 : 60, .g = 225, .b = end ? 120 : 255 }; }
    for (int k = 0; k < race.nfence; k++) { const gate_t *g = &race.fence[k]; h[n++] = (holo_t){ HOLO_FENCE, 0, g->x, g->z, g->h, g->half, .r = 255, .g = 50, .b = 60 }; }
    for (int k = 0, m = 0; k < race.nturn && m < 2; k++) if (race.turn[k].at > race.r[0].at - 25) {
        float in = race.turn[k].in, o = race.turn[k].half + 2; m++;
        h[n++] = (holo_t){ HOLO_ARROWS, ICON_CHEVRON, race.turn[k].x + sinf(in) * o, race.turn[k].z + cosf(in) * o, in, .y = race.turn[k].y, .low = streets.floors && city_ceiling(race.turn[k].x, race.turn[k].y + 1, race.turn[k].z) < 100, .left = sinf(race.turn[k].out - in) > 0, .r = 255, .g = 60, .b = 90 };
    }
    return n;
}

static void aim_at(const car_t *car, float ax, float az, float dt)
{
    float a = atan2f(ax - car->x, az - car->z) - car->h - game.aim; while (a > 3.14159f) a -= 6.2831853f; while (a < -3.14159f) a += 6.2831853f;
    game.aim += a * fminf(1, 9 * dt); if (game.aim > 3.14159f) game.aim -= 6.2831853f; if (game.aim < -3.14159f) game.aim += 6.2831853f;
}
void game_race_aim(const car_t *car, float dt) { float x, z, h; race_point(race.r[0].at + 22 + car->speed * .9f, &x, &z, &h); game.arrow = true; aim_at(car, x, z, dt); }

bool game_step(car_t *car, joypad_buttons_t p, bool nitrous, int sx, int sy, float dt)
{
    hud_make_room();
    /* the stick as buttons, for the menus */
    static int wx, wy; static float held; int nx = sx > 45 ? 1 : sx < -45 ? -1 : 0, ny = sy < -45 ? 1 : sy > 45 ? -1 : 0, mx = nx != wx ? nx : 0, my = ny != wy ? ny : 0;
    held = nx || ny ? (mx || my ? 0 : held + dt) : 0; if (held > .45f) { mx = nx; my = ny; held -= .12f; }        /* held over: keeps going */
    wx = nx; wy = ny;
    if (p.d_down || p.d_up) my = p.d_down ? 1 : -1;
    if (p.d_left || p.d_right) mx = p.d_right ? 1 : -1;
    if (my) mx = 0;

    if (fading) { game.fade = fminf(1, game.fade + dt * 5); if (game.fade >= 1) act(car); p = (joypad_buttons_t){ 0 }; mx = my = 0; }
    else game.fade = fmaxf(0, game.fade - dt * 3);

    if (game.note_t > 0) game.note_t -= dt;
    else if (game.mode == G_FREE && game.near < 0 && campaign_news(game.note)) game.note_t = 4;
    else if (game.next_note[0] && game.mode == G_FREE && game.near < 0) { strcpy(game.note, game.next_note); game.next_note[0] = 0; game.note_t = 5; }
    else if (game.tip_t > 0 && game.mode == G_FREE && game.near < 0 && !game.duel) game.tip_t -= dt;       /* it waits while something else is in its place */

    const bool racing = game.mode == G_RACE || game.mode == G_RESULTS; static bool told; if (!game_cut_off() || !racing) told = false;
    if (game_cut_off() && racing) {        /* a race goes on to its end, against bots in the cars of the others */
        if (!told) { told = true; snprintf(netplay.say, sizeof netplay.say, "CONNECTION LOST. FINISH YOUR RACE"); netplay.say_t = 5; }
    } else if (game_cut_off() && wait_for != DO_NET) {
        /* in the city a player whose link is gone just drives on alone */
        if (game.quick || net_linked()) then(DO_NET); else { game.online = false; strcpy(game.note, "CONNECTION LOST. YOU DRIVE ON ALONE"); game.note_t = 6; }
    }
    if (game_together() && !fading && netplay_begins(&race_event)) { game.joined = true; sound_play(SND_CHECK); then(DO_RACE); }
    static int said; static int passed;
    switch (game.mode) {
    case G_FREE: {
        if (finds_step(car, dt)) game.saved = save_store();
        if (!extras && game.note_t <= 0 && !game.next_note[0] && awards_step(game.note)) { game.note_t = 5; sound_play(SND_WIN); game.saved = save_store(); }
        game.near = -1;
        for (int k = 0; k < game.places; k++) { float dx = car->x - places[k].x, dz = car->z - places[k].z; if (!places[k].gone && k != BRIDGE && k != WAY_WEST && k != WAY_EAST && dx * dx + dz * dz < 5.5f * 5.5f && car->y < city_height(places[k].x, places[k].z) + 3) game.near = k; }
        const bool chased = cops_chase(); if (chased) { if (game.near >= 0 && game.note_t <= 0) { strcpy(game.note, "LOSE THE POLICE FIRST"); game.note_t = 2; } game.near = -1; }
        if (game.done.t > 0) game.done.t -= dt; else if (beaten && !chased && !fading) { beaten = false; game.mode = G_STORY; game.page = PAGE_OUTRO; break; }         /* a boss beaten in the streets: the story goes on once the police are gone */
        way_stops(car); if (!fading && !chased && special_free(car, dt)) game.saved = save_store();
        if (!fading && way_at(car) >= 0) { crossing = way_at(car); then(DO_CROSS); }
        float rx, rz; bool out = traffic_find_rival(&rx, &rz); game.duel = game.near < 0 && out && (rx - car->x) * (rx - car->x) + (rz - car->z) * (rz - car->z) < 17 * 17;
#ifdef DUEL_ANYWHERE
        game.duel = game.near < 0;
#endif
        if (chased) game.duel = false;
        if (game_together()) {
            if (netplay.asked.on) {         /* somebody wants company */
                game.duel = false; if (!netplay.asked.yes && (p.c_right || p.c_left)) { netplay_answer(p.c_right); sound_play(p.c_right ? SND_CHECK : SND_MOVE); }
                if (game.near < 0 || !netplay.asked.yes) p.c_right = p.c_left = 0;
            } else if (netplay.asking.on) {
                typeof(netplay.asking) *q = &netplay.asking; const bool all = ((q->yes | q->no) & q->with) == q->with;
                if (p.c_left || game.near < 0) { q->on = false; sound_play(SND_MOVE); }
                else if (p.c_right || all || q->left <= 0) { q->on = false; race_event = q->event; if (q->yes) netplay_start(q->event, q->yes); else { sound_play(SND_CHECK); then(DO_RACE); } }
                p.c_right = p.c_left = 0;
            }
        }
        const unsigned beside = game.near >= 0 ? netplay_beside(car) : 0;
        if (game.near >= 0 && p.c_right) {
            int e = places[game.near].event;
            if (game.near == SPECIAL_PLACE) { sound_play(SND_CHECK); special_wheel(car); special_card(false); game.mode = G_CARD; break; }
            if (e < 0) { sound_play(SND_CHECK); entering = game.near; then(game.near == RACEWAY || game.near == RALLY_PLACE ? DO_RACEWAY : game.near == DERBY_PLACE ? DO_BOWL : game.near == CUP_PLACE ? DO_CUP : game.near == ENDURO_PLACE ? DO_ENDURO : game.near == HOME ? DO_HOME : DO_SHOP); }
            else if (!game_may_enter(e)) not_yet(e);
            else if (beside && e != BOSS) { sound_play(SND_CHECK); netplay_ask(e, beside); }
            else { sound_play(SND_CHECK); race_event = e; then(DO_RACE); }
        }
        else if (game.near >= 0 && p.d_down && race_trial(places[game.near].event) && !netplay.asking.on) { if (game_may_enter(places[game.near].event)) try_alone(places[game.near].event); else not_yet(places[game.near].event); }
        else if (game.duel && p.c_right) { sound_play(SND_CHECK); race_duel(car, my_class(), my_tier(), rep_level(), duel_seed); campaign_duel(duel_seed); race_event = DUEL; if (me.set.pinks && me.cur != V_TENSHI && !game.online && !extras) { special_card(true); game.mode = G_CARD; } else then(DO_RACE); }
        else if (p.c_left) { game.mode = G_MAP; game.whole = false; game.cursor = game.target >= 0 ? game.target : 0; sound_play(SND_MOVE); }
        said = 4; passed = 0;
        break; }
    case G_MAP:
        if (game.whole) {       /* the map of everything: it only moves up and down */
            game.whole_y = CLAMP(game.whole_y + ny * 220 * dt + (p.d_down - p.d_up) * 60, 0, WHOLE_H - 240);
            if (p.z || p.b || p.c_left || p.start) { game.whole = false; sound_play(SND_MOVE); }
            break;
        }
        if (p.z) { float x, y; game.whole = true; game_whole(car->x, car->z, &x, &y); game.whole_y = CLAMP(y - 120, 0, WHOLE_H - 240); sound_play(SND_CHECK); break; }
        if (mx || my) { int to = map_move(game.cursor, mx, my); if (to != game.cursor) { game.cursor = to; sound_play(SND_MOVE); } }
        if (p.a) { game.target = game.target == game.cursor ? -1 : game.cursor; sound_play(SND_CHECK); game.mode = G_FREE; }
        else if (DEMO && p.r && campaign_chapter()) demo_ask(ASK_END);
        else if (p.r) { game.mode = G_STORY; game.page = PAGE_GOALS; sound_play(SND_CHECK); }
        else if (p.b || p.c_left || p.start) game.mode = G_FREE;
        break;
    case G_STORY:
        if (DEMO && game.page == PAGE_DEMO) { demo_step(p.a, p.b || p.start || p.c_left); break; }
        if (game.fade > .1f || !(p.a || p.b || p.start || p.c_left)) break;
        sound_play(SND_CHECK);
        if (game.page == PAGE_GOALS) { if (p.a && campaign_boss()) { game.target = in_city() ? BOSS_PLACE : on_hills() || on_airport() ? BRIDGE : WAY_EAST; game.mode = G_FREE; } else game.mode = p.start || p.c_left ? G_FREE : G_MAP; }
        else if (game.page == PAGE_OUTRO && campaign_intro_due()) game.page = PAGE_INTRO;
        else if (DEMO && game.page == PAGE_OUTRO) { game.mode = G_FREE; demo_ask(ASK_END); }
        else { if (game.page == PAGE_INTRO) { campaign_intro_seen(); game.saved = save_store(); } game.mode = G_FREE; }
        break;
    case G_CARD:
        if (fading) break;
        switch (special_step(p, dt)) {
        case CARD_LEAVE: game.mode = G_FREE; break;
        case CARD_RACE: race_event = SPECIAL; then(DO_RACE); break;
        case CARD_DUEL: special.pinks = true; race_event = DUEL; then(DO_RACE); break;
        default: break;
        }
        break;
    case G_BOWL:
        if (my) { const int to = game.pick + my; if (to >= 0 && to < BOWL_DERBIES) { game.pick = to; sound_play(SND_MOVE); } }
        if (p.b || p.start) { sound_play(SND_MOVE); game.mode = G_FREE; }
        else if (DEMO && p.a) demo_ask(ASK_BOWL);
        else if (p.a) { if (!bowl_open(game.pick)) sound_play(SND_NO); else { sound_play(SND_CHECK); game.bowl = game.pick + 1; race_event = DUEL; then(DO_RACE); } }
        break;
    case G_CUP:
        if (fading) break;
        switch (cup_step(p, mx, my)) { case CUP_LEAVE: game.mode = G_FREE; break; case CUP_ENTER: race_event = SPECIAL; then(DO_RACE); break; default: break; }
        break;
    case G_ENDURO:         /* alone, also in a shared city: a race that long is not one to be asked into on the road */
        if (my) { const int to = game.pick + my; if (to >= 0 && to < SET_ENDURO) { game.pick = to; sound_play(SND_MOVE); } }
        if (p.b || p.start) { sound_play(SND_MOVE); game.mode = G_FREE; }
        else if (p.a) { if (!game_may_enter(enduro_event(game.pick))) sound_play(SND_NO); else { sound_play(SND_CHECK); race_event = enduro_event(game.pick); then(DO_RACE); } }
        break;
    case G_RACEWAY:
        if (my) { int to = game.pick + my; if (to >= 0 && to < SET_SPONSORS) { game.pick = to; sound_play(SND_MOVE); } }
        if (p.b || p.start) { sound_play(SND_MOVE); game.mode = G_FREE; }
        else if (DEMO && (p.r || p.z || p.a)) demo_ask(ASK_RACEWAY);
        else if (p.r) { bool ok = campaign_sign(game_sponsor(game.pick)); sound_play(ok ? SND_CHECK : SND_NO); if (ok) game.saved = save_store(); }
        else if (p.z && race_trial(game_sponsor(game.pick))) { if (game_may_enter(game_sponsor(game.pick))) try_alone(game_sponsor(game.pick)); else sound_play(SND_NO); }
        else if (p.a) { if (!game_may_enter(game_sponsor(game.pick))) sound_play(SND_NO); else if (netplay_beside(car)) { sound_play(SND_CHECK); netplay_ask(game_sponsor(game.pick), netplay_beside(car)); game.mode = G_FREE; } else { sound_play(SND_CHECK); race_event = game_sponsor(game.pick); then(DO_RACE); } }
        break;
    case G_FRONT:
        front_place(car);
        switch (front_step(p, mx, my, dt)) {
        case FRONT_PLAY: then(DO_PLAY); break;
        case FRONT_NEW: then(DO_NEW); break;
        case FRONT_ENTER_LOBBY: then(DO_LOBBY); break;
        case FRONT_LEAVE_LOBBY: then(DO_TITLE); break;
        case FRONT_BENCH: game.bench = true; break;
        case FRONT_RACE: me.cur = front_vehicle(); race_event = front_race(); then(DO_RACE); break;
        default: break;
        }
        if (game.quick && !fading) { me.cur = front_vehicle(); if (game.online) me.ride[me.cur].paint = netplay_paint(netplay.seat); }
        if (game.online && !fading) { netplay.veh = me.cur; if (netplay_begins(&race_event)) { game.joined = true; me.cur = race_field.veh[race_field.mine]; me.ride[me.cur].paint = netplay_paint(netplay.seat); sound_play(SND_GO); then(DO_RACE); } }
        break;
    case G_HOME: if (home_step(p, mx, my, dt)) then(DO_LEAVE_HOME); break;
    case G_SHOP: if (shop_step(p, nitrous, mx, my, dt)) then(DO_LEAVE_SHOP); break;
    case G_RACE:
        if (race.state == RACE_GRID && EVENTS[race.event].type != RT_TEST) { int n = ceilf(-race.clock); if (n < said && n <= 3 && n > 0) { said = n; sound_play(SND_COUNT); } if (n > 3) said = 4; }
        else if (said && race.state != RACE_GRID) { said = 0; sound_play(SND_GO); }
        if (race.passed > passed && race.passed < race.ncheck) sound_play(SND_CHECK);
        for (int k = passed; k < race.passed; k++) { split[k] = race.clock; if (game.trial && split_for == race.event && k < race.ncheck - 1) { game.split = split[k] - best_split[k]; game.split_t = 3; } }
        if (game.split_t > 0) game.split_t -= dt;
        passed = race.passed;
        if (nabbed) { nabbed = false; race_lost(car); break; }
        if (race.state == RACE_DONE && all_in() && (!derby.on || race.clock > race.r[0].finish + 2.8f)) finish_race(car);
        break;
    case G_RESULTS:
        game.shown += dt; said = 4; passed = 0; if (game.quick || game.friendly) game.place = race.r[0].place;      /* news of who was first can come late */
        if (game.shown > (special.won >= 0 && race.nr > 2 ? 2.8f : 1) && p.a) { if (cup.on && !cup.over) then(DO_RACE); else game_leave_race(); }
        else if (game.shown > 1 && p.b && !game.joined && race.event != SPECIAL && (race.event != DUEL || derby.on) && !beaten) game_again();
        break;
    }

    /* the way to go */
    game.arrow = game.hide = false; float ax = 0, az = 0, hx = 0, hz = 0; const bool hiding = game.mode == G_FREE && cops_hideout(car, &hx, &hz);
    if (game.mode == G_RACE && derby.on) {        /* to the nearest car that still runs */
        float best = 1e9f; for (int k = 1; k < DERBY_CARS; k++) { const car_t *c = derby.car[k].c; const float d = hypotf(c->x - car->x, c->z - car->z); if (!derby.car[k].out && d < best) { best = d; ax = c->x; az = c->z; } } game.arrow = best < 1e8f && best > 14 && !derby.car[0].out;
    } else if (game.mode == G_RACE && EVENTS[race.event].type == RT_OUTRUN) {       /* to the rival; and away from it any way will do */
        ax = race.r[1].c->x; az = race.r[1].c->z; game.arrow = !race.leads;
    } else if (game.mode == G_RACE) { float h; race_point(race.r[0].at + 22 + car->speed * .9f, &ax, &az, &h); pits_aim(&ax, &az); game.arrow = true; }
    else if ((game.mode == G_FREE && game.target >= 0 && game.near < 0) || game.mode == G_MAP || hiding) {
        static int tick, last = -1; const int to = game.mode == G_MAP ? game.cursor : hiding ? NUM_PLACES : game.target; game.hide = hiding;
        if (!hiding) hx = places[to].x, hz = places[to].z;
        nav.most = game.mode == G_MAP ? NAV_MAX : 64; if (to != last || tick++ % 8 == 0) nav_route(car->x, car->z, car->h, hx, hz);
        last = to; nav_ahead(18 + car->speed * .8f, &ax, &az); if (hiding) { const float d = hypotf(hx - car->x, hz - car->z); if (d < 45) { ax = hx; az = hz; nav.left = d; } }          /* the streets do not go in there */ game.arrow = game.mode == G_FREE;
    }
    if (game.arrow) aim_at(car, ax, az, dt);

    /* and the holograms */
    static holo_t h[NUM_PLACES + 106]; int n = 0;
    if (game.mode == G_FREE || game.mode == G_MAP)
        for (int k = 0; k < game.places; k++) {
            if (places[k].gone) continue;
            color_t c = places[k].color; if (places[k].event >= 0 && !game_may_enter(places[k].event)) c = RGBA32(110, 112, 130, 255);        /* not yet */
            h[n++] = (holo_t){ HOLO_PLACE, places[k].icon, places[k].x, places[k].z, .r = c.r, .g = c.g, .b = c.b };
        }
    gate_t g; if (game.mode == G_FREE) for (int k = 0; k < NUM_WAYS; k++) if (way_fence(k, &g)) {
        h[n++] = (holo_t){ HOLO_GATE, ICON_CHEVRON, g.x, g.z, g.h, g.half, .r = 255, .g = 60, .b = 70, .y = g.at };
        h[n++] = (holo_t){ HOLO_FENCE, 0, g.x, g.z, g.h, g.half, .r = 255, .g = 50, .b = 60, .y = g.at };
    }
    if (game.mode == G_FREE) { n += cops_holos(car, h + n); n += finds_holos(car, h + n, 12); n += special_holos(h + n); }
    float tx, tz; if (game.mode == G_FREE && traffic_find_rival(&tx, &tz)) h[n++] = (holo_t){ HOLO_TAG, ICON_DUEL, tx, tz, .r = 255, .g = 70, .b = 70 };
    if (game.mode == G_RACE || game.mode == G_RESULTS) {
        n = game_race_holos(h); n += pits_holos(h + n);
        for (int k = 0, m = 0; k < contest.ncone && m < 48; k++) {        /* the cones near by; those hit lie about */
            const cone_t *q = &contest.cone[k]; const float dx = q->x - car->x, dz = q->z - car->z; if (dx * dx + dz * dz > 75 * 75) continue;
            h[n++] = (holo_t){ HOLO_CONE, ICON_CONE, q->x, q->z, q->down ? q->spin : 0, .y = q->y, .r = 255, .g = 116, .b = 24 }; m++;
        }
    }
    render_holos(h, n);
    return game.mode == G_MAP || game.mode == G_SHOP || game.mode == G_RACEWAY || game.mode == G_HOME || game.mode == G_STORY || game.mode == G_CARD || game.mode == G_BOWL || game.mode == G_CUP || game.mode == G_ENDURO;
}

bool game_camera(const car_t *car, float time, camera_t *cam)
{
    if (game.mode == G_HOME) { home_camera(time, cam); return true; }
    if (game.mode == G_FRONT) { front_camera(car, time, cam); return true; }
    if (game.mode != G_SHOP) return false;
    if (shop_tuning()) { dyno_camera(car, time, cam); return true; }
    static float was; int veh; ride_t r; shop_preview(&veh, &r); shop_camera(car, veh, time, CLAMP(time - was, 0, .1f), cam); was = time;
    return true;
}
