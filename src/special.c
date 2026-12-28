#include <math.h>
#include <string.h>
#include "special.h"
#include "awards.h"
#include "campaign.h"
#include "city.h"
#include "derby.h"
#include "extras.h"
#include "game.h"
#include "hud.h"
#include "nav.h"
#include "netplay.h"
#include "pads.h"
#include "roads.h"
#include "sound.h"
#include "streets.h"
#include "track.h"
#include "traffic.h"
#include "ui.h"

special_t special = { .won = -1 };

/* pays: tenths of the tier's base. weight: how often it comes up; 0 for those that are not there yet. mins: how long it waits */
static const struct { const char *name, *rules[4]; uint8_t icon, pays, weight, mins; color_t color; } KIND[SP_KINDS] = {
    [SP_SHOWDOWN] = { "MIDNIGHT HIGHWAY SHOWDOWN", { "FOUR CARS, ONE SPRINT DOWN THE SR64 EXPRESS WAY,", "IN HEAVY TRAFFIC. EVERYBODY BRINGS A PINK SLIP.", "WIN, AND ONE OF THE OTHER THREE CARS IS YOURS.", "LOSE, AND YOURS IS GONE FOR GOOD." }, ICON_DEAL, 0, 2, 6, { 255, 90, 160, 255 } },
    [SP_CUP] = { "STREET CUP", { "THREE RACES AGAINST THE SAME THREE RIVALS.", "10 POINTS FOR A WIN, THEN 6, 3 AND 1.", "WHOEVER HAS THE MOST AT THE END TAKES THE CUP.", "" }, ICON_TROPHY, 26, 4, 5, { 255, 206, 70, 255 } },
    [SP_SPEED] = { "HIGHWAY SPEED RUN", { "FOUR SPEED TRAPS ON THE HIGHWAY, IN HEAVY TRAFFIC.", "WHAT THEY SHOW IS ADDED UP.", "DO NOT LIFT.", "" }, ICON_GAUGE, 13, 4, 5, { 255, 140, 40, 255 } },
    [SP_STRIP] = { "QUARTER MILE TEST", { "HOLD THE REVS IN THE GREEN, LAUNCH WHEN THE LIGHT", "TURNS GREEN, THEN SHIFT. YOUR REACTION COUNTS TOO.", "TOO EARLY IS A RED LIGHT: ONE SECOND ON TOP.", "0-60, 0-100, 1/8 AND 1/4 MILE GO IN YOUR RECORDS." }, ICON_TREE, 10, 4, 5, { 120, 255, 120, 255 } },
    [SP_CONES] = { "AUTOCROSS", { "ONE CAR, ONE LAP, AND CONES ALL THE WAY.", "DRIVE THROUGH EVERY GATE, AS FAST AS YOU CAN.", "A CONE COSTS A SECOND, A MISSED GATE TWO.", "" }, ICON_CONE, 11, 4, 5, { 255, 150, 50, 255 } },
    [SP_OUTRUN] = { "OUTRUN", { "NO ROUTE AND NO FINISH LINE.", "GET IN FRONT OF YOUR RIVAL, THEN GET AWAY.", "GO WHEREVER YOU LIKE. STAY CLOSE IF YOU ARE BEHIND.", "" }, ICON_DUEL, 13, 4, 5, { 255, 70, 70, 255 } },
    [SP_DOWNHILL] = { "DRIFT OR DIE", { "DOWN THE HILLSIDE, SIDEWAYS, FOR POINTS.", "THE RAILS WILL NOT HOLD YOU TONIGHT:", "HIT ONE HARD AND YOU GO OVER THE EDGE.", "OVER THE EDGE IS OUT, AT ONCE." }, ICON_SLIDE, 15, 4, 5, { 255, 90, 220, 255 } },
    [SP_RALLY] = { "DIRT RALLY", { "TWO LAPS OF THE RALLY PARK, FOUR CARS, ALL DIRT.", "LOOSE GROUND: BRAKE EARLY AND LET IT SLIDE.", "LAND STRAIGHT AFTER THE JUMPS.", "" }, ICON_LOOP, 14, 4, 8, { 210, 150, 90, 255 } },
    [SP_SHOW] = { "CAR SHOW", { "THREE JUDGES, FOUR CARS, NO DRIVING.", "THEY LOOK AT THE STYLE, AT TONIGHT'S THEME,", "AND AT HOW WELL THE CROWD KNOWS YOU.", "" }, ICON_BRUSH, 8, 3, 5, { 190, 150, 255, 255 } },
    [SP_DYNO] = { "DYNO CONTEST", { "WHO MAKES THE MOST POWER ON THE ROLLERS?", "THE REVS CLIMB. PRESS A WHERE THE POWER PEAKS:", "TOO EARLY AND SOME IS LEFT, TOO LATE AND IT DROPS.", "ONE PULL EACH." }, ICON_WRENCH, 7, 3, 5, { 90, 200, 255, 255 } },
    [SP_COURIER] = { "COURIER RUN", { "A PARCEL HAS TO CROSS TOWN, NOW.", "FOLLOW THE ARROW AND BEAT THE CLOCK.", "IT IS FRAGILE: EVERY KNOCK COSTS A PART OF THE PAY.", "" }, ICON_FLAGS, 8, 3, 4, { 110, 220, 255, 255 } },
    [SP_BARN] = { "BARN FIND", { "SOMEBODY LEFT A CAR AROUND HERE YEARS AGO.", "NOBODY KNOWS WHERE, BUT THE LOCALS SHOUT", "WARMER AND COLDER. FIND IT AND IT IS YOURS.", "" }, ICON_CAR, 9, 2, 4, { 220, 190, 120, 255 } },
    [SP_NEEDLE] = { "NEAR MISS HUNT", { "PASS THE TRAFFIC AS CLOSE AS YOU DARE.", "ONLY COUNTS ABOVE 80 KM/H, AND WITHOUT TOUCHING.", "TOUCH A CAR AND YOU LOSE ONE.", "" }, ICON_TIP, 9, 3, 4, { 120, 255, 190, 255 } },
    [SP_DERBY] = { "DEMOLITION DERBY", { "EIGHT CARS IN A RING. THE LAST ONE ROLLING WINS.", "HIT THE OTHERS WHERE IT HURTS, SAVE YOUR RADIATOR.", "SIZE, BODY KITS AND SUSPENSION PARTS TAKE HITS.", "HIDE FOR 30 SECONDS AND YOU ARE OUT." }, ICON_CRASH, 16, 4, 5, { 255, 120, 60, 255 } },
};
static const int BASE[5] = { 0, 1100, 2600, 6000, 14000 };
static const uint8_t SHARE[4] = { 10, 5, 2, 0 }, CUP_POINTS[4] = { 10, 6, 3, 1 };
#define FIRST_AFTER 70.0f       /* seconds of driving about until the first, */
#define NEXT_AFTER 150.0f       /* and at least this many after the last; up to twice that */

static float wait_t = FIRST_AFTER; static int last_kind = -1; static unsigned dice = 99;
static float rnd(void) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) * (1.0f / 16777216.0f); }
static ride_t *mine(void) { return &me.ride[me.cur]; }
static int my_class(void) { return vehicle_class(me.cur); }
static int my_tier(void) { return ride_tier(me.cur, mine()); }
const char *special_name(int kind) { return KIND[kind].name; }

/* the pages of the card: what it is, for pink slips two warnings, and what those that are no races do */
static enum { C_RULES, C_WARN, C_LAST, C_SHOW, C_DYNO, C_DONE } page; static bool rival_card, won_run; static float page_t;
static int judge[4][3], order[4], theme; static float rpm, power[4], peak; static bool pulled;
static int paid, paid_rep; static float records[5]; static uint8_t better;
static int owed = -1;          /* the vehicle that was lost, as long as it is still seen */

void special_forget(void) { if (owed >= 0) { me.ride[owed] = (ride_t){ 0 }; me.cur = V_TENSHI; owed = -1; } special = (special_t){ .won = -1 }; wait_t = FIRST_AFTER; special_place(); }

/* ---------------------------------------------------------------- when and where */
static bool can_enter(int v)         /* the showdown: a car worth it, driven at the back, and not the first one */
{
    return me.ride[v].own && v != V_TENSHI && vehicle_class(v) == CLASS_STREET && vehicle_drive(v) == DRIVE_REAR && ride_grade(v, &me.ride[v]) >= GRADE(TIER_B, 1);
}
bool special_suits(void)
{
    if (special.kind == SP_SHOWDOWN) return can_enter(me.cur);
    if (special.kind == SP_RALLY && my_class() != CLASS_HEAVY && vehicle_drive(me.cur) != DRIVE_ALL) return false;
    return !special.drive || vehicle_drive(me.cur) & special.drive;
}
const char *special_what(void)
{
    static char b[72]; const int m = special.left / 60, s = (int)special.left % 60;
    sprintf(b, "%s   ENDS IN %d:%02d", special.kind == SP_SHOWDOWN ? "RWD CARS, B+ OR BETTER, FOR PINKS" : special.kind == SP_RALLY ? "AWD CARS AND ANYTHING HEAVY" : special.drive ? special.drive == DRIVE_ALL ? "ONLY AWD" : special.drive == DRIVE_FRONT ? "ONLY FWD" : "ONLY RWD" : "OPEN TO ALL", m, s); return b;
}

static unsigned open_venues(void) { unsigned v = 1 << IN_CITY | 1 << AT_RACEWAY | 1 << ON_HIGHWAY; if (campaign_open(ON_HILLS)) v |= 1 << ON_HILLS; if (campaign_open(AT_AIRPORT)) v |= 1 << AT_AIRPORT; return v; }

static int pick_kind(void)
{
    const unsigned want = campaign_wants(); int all = 0, w[SP_KINDS]; const float rep = me.rep;
    for (int k = 0; k < SP_KINDS; k++) {
        w[k] = KIND[k].weight * 4; if (k == last_kind) w[k] = 0;
        if (k == SP_SHOWDOWN) { bool any = false; for (int v = 0; v < NUM_VEHICLES; v++) any |= can_enter(v); if (!any) w[k] = 0; }
        if (k == SP_DOWNHILL && !campaign_open(ON_HILLS)) w[k] = 0;
        if (k == SP_RALLY && !campaign_open(AT_RALLY)) w[k] = 0;
        if ((k == SP_DOWNHILL || k == SP_RALLY) && game.area == WORLD_HILLS) w[k] *= 3;
        if ((k == SP_SPEED || k == SP_NEEDLE) && game.area == WORLD_HIGHWAY) w[k] *= 3;
        if (k == SP_CUP && rep < 30) w[k] = 0;
        if (k == SP_NEEDLE && (extras || game.area == WORLD_AIRPORT)) w[k] = 0;
        if ((k == SP_COURIER || k == SP_BARN) && (game.area == WORLD_HIGHWAY || game.area == WORLD_AIRPORT)) w[k] = 0;
        if (k == SP_RALLY) { bool any = false; for (int v = 0; v < NUM_VEHICLES; v++) any |= me.ride[v].own && (vehicle_class(v) == CLASS_HEAVY || vehicle_drive(v) == DRIVE_ALL); if (!any) w[k] = 0; }
        if (want >> k & 1 && w[k]) w[k] += 60;       /* the chapter asks for it */
        all += w[k];
    }
    int at = rnd() * all; for (int k = 0; k < SP_KINDS; k++) if ((at -= w[k]) < 0) return k;
    return SP_STRIP;
}

/* somewhere on the road, not right here and not at the other end of everything, clear of the other places */
static bool pick_spot(const car_t *car)
{
    for (int tries = 0; tries < 60; tries++) {
        float x, z, h = 0;
        if (streets.nx) {
            const int i = rnd() * streets.nx, j = rnd() * (streets.nz - 1); if (i >= streets.nx || j >= streets.nz - 1) continue;
            x = streets.xs[i] + city_half_x(i) - 3; z = (streets.zs[j] + streets.zs[j + 1]) * .5f; h = 0; if (rnd() < .5f) { x = 2 * streets.xs[i] - x; h = 3.14159f; }
        } else { const int r = rnd() * road_count(); if (r >= road_count() || road_closed(r) || road_length(r) < 60) continue; road_at(r, road_length(r) * (.3f + .4f * rnd()), road_half(r) - 2.6f, &x, &z, &h); }
        const float d = hypotf(x - car->x, z - car->z), far = game.area == WORLD_HIGHWAY ? 1100 : 520; float nx, nz, dep; if (d < 90 || d > far || city_ground(x, z) || city_collide(x, city_height(x, z), z, 2.4f, &nx, &nz, &dep)) continue;
        bool clear = true; for (int k = 0; k < game.places; k++) if (k != SPECIAL_PLACE && !places[k].gone && hypotf(places[k].x - x, places[k].z - z) < 22) clear = false;
        if (clear) { special.x = x; special.z = z; special.h = h; return true; }
    }
    return false;
}

void special_place(void)
{
    places[SPECIAL_PLACE] = (place_t){ KIND[special.kind].name, "SPECIAL EVENT", KIND[special.kind].icon, -1, -1, special.x, special.z, special.h, KIND[special.kind].color, .gone = !special.on || special.area != game.area };
    if (places[SPECIAL_PLACE].gone && game.target == SPECIAL_PLACE) game.target = -1;
}

int special_way(void) { return special.area == game.area ? SPECIAL_PLACE : game.area == WORLD_HIGHWAY ? WAY_EAST : BRIDGE; }        /* only the hillside has events one has to travel to: out of the city by the bridge */

static void end_it(void) { special.on = false; wait_t = NEXT_AFTER * (1 + rnd()); last_kind = special.kind; if (campaign_wants()) wait_t *= .4f; special_place(); }

static void arrive(const car_t *car)
{
    dice += me.races * 7919 + me.metres; 
#ifdef SPECIAL_AT        /* for tests: always this one, and right here; 99: one after the other, the next when a card is left */
    special.kind = SPECIAL_AT == 99 ? last_kind + 1 < SP_KINDS ? last_kind + 1 : 0 : SPECIAL_AT;
#else
    special.kind = pick_kind();
#endif
    const bool park = special.kind == SP_RALLY;          /* always at the rally park, wherever the player is */
    if (park) { road_pad(PAD_RALLY, &special.x, &special.z, &special.h); special.x += RALLY_BESIDE * cosf(special.h); special.z -= RALLY_BESIDE * sinf(special.h); } else if (!pick_spot(car)) { wait_t = 10; return; }
    special.area = park ? WORLD_HILLS : game.area;
#if defined(SPECIAL_AT) && !defined(SPECIAL_THERE)       /* SPECIAL_THERE: where it belongs after all */
    special.area = game.area;
    special.x = car->x; special.z = car->z; special.h = car->h;
#endif
    special.on = true; special.left = KIND[special.kind].mins * 60; special.seed = dice >> 4; special.round = 0; memset(special.points, 0, sizeof special.points); special.drive = 0;
    if (special.kind == SP_CUP && rnd() < .4f) special.drive = vehicle_drive(me.cur);
    special_place(); if (game.target < 0) game.target = special_way();
    sprintf(game.next_note, park ? "%s IS ON AT THE RALLY PARK" : "%s IS ON", KIND[special.kind].name);
}

/* what a win pays the vehicle at hand */
static void worth(void) { special.cls = my_class(); special.tier = my_tier(); special.prize = BASE[special.tier] * KIND[special.kind].pays / 10; special.rep = (8 + 5 * special.tier) * (KIND[special.kind].pays ? KIND[special.kind].pays : 40) / 10; }

static void pay(int place)          /* 1 to 4; into paid */
{
    const int share = place > 4 ? 0 : SHARE[place - 1]; paid = special.prize * share / 10; paid_rep = special.rep * share / 10 * (1 + score_looks(mine()) / 200.0f); 
    if (place == 1 && me.special[special.kind] < 250 && !extras) me.special[special.kind]++;
}

/* ---------------------------------------------------------------- vehicles that change hands */
static void take(int v, float level)
{
    if (me.ride[v].own) { game.bonus = VEHICLES[v].price / 2; return; }           /* has one: half its price instead */
    ride_t r = shop_fresh(v); const int n = level * MAX_LEVEL + .5f; for (int k = 0; k < NUM_PARTS; k++) r.part[k] = n > MAX_LEVEL ? MAX_LEVEL : n;
    r.paint = (int)(rnd() * 11); r.rims = rnd() * 3; me.ride[v] = r;
}
static void lose(void) { special.lost = true; owed = me.cur; if (me.pinks_lost < 250) me.pinks_lost++; }
bool special_keep(void)
{
    if (owed < 0) return save_store();
    const ride_t r = me.ride[owed]; me.ride[owed] = (ride_t){ 0 }; me.cur = V_TENSHI; const bool ok = save_store(); me.ride[owed] = r; me.cur = owed; return ok;
}
void special_settle(void)
{
    special.pinks = special.lost = false; special.won = -1; if (owed < 0) return;
    me.ride[owed] = (ride_t){ 0 }; me.cur = V_TENSHI; me.ride[V_TENSHI].own = 1; owed = -1; game_changed(); sprintf(game.next_note, "BACK IN YOUR FIRST CAR");
}

bool special_stakes(int e) { return (e == DUEL && special.pinks) || (e == SPECIAL && special.kind == SP_SHOWDOWN); }
void special_begin(int e)
{
    special.lost = false; special.won = -1; if (e != DUEL) special.pinks = false;
    if (special.run) { special.run = RUN_NONE; end_it(); }         /* a parcel does not wait for a race */
}
void special_left(int e)
{
    if (special_stakes(e)) { lose(); game.saved = special_keep(); }
    if (e == SPECIAL) end_it();
}

void special_finish(int place)
{
    game.prize = game.rep = 0; paid = paid_rep = 0; const int won = 1 + (int)(rnd() * (race.nr - 1)) % (race.nr > 1 ? race.nr - 1 : 1);
    if (race.event == DUEL) {
        game.rep = EVENTS[DUEL].rep * (place == 1); if (place == 1) { special.won = race.r[1].veh; take(special.won, race_rival_level(1)); if (me.pinks_won < 250) me.pinks_won++; } else lose();
        return;
    }
    if (special.kind == SP_CUP) {
        for (int k = 0; k < race.nr; k++) special.points[k] += CUP_POINTS[race.r[k].place - 1];
        if (++special.round < 3) return;         /* the prize comes at the end */
        place = 1; for (int k = 1; k < 4; k++) place += special.points[k] > special.points[0];
    }
    if (special.kind == SP_STRIP) {
        const float v[5] = { contest.foul ? 0 : contest.react, contest.t60, contest.t100, contest.t8, contest.t4 }; better = 0;
        for (int k = 0; k < 5; k++) { records[k] = v[k]; const int c = v[k] * 100 + .5f; if (c > 0 && (!me.strip[k] || c < me.strip[k])) { if (me.strip[k]) better |= 1 << k; me.strip[k] = c; } }
    }
    pay(special.kind == SP_OUTRUN && place > 1 ? 4 : place); game.prize = paid; game.rep = paid_rep; game.place = place;
    if (special.kind == SP_SHOWDOWN) { if (place == 1) { special.won = race.r[won].veh; take(special.won, race_rival_level(won)); if (me.pinks_won < 250) me.pinks_won++; } else lose(); }
    if (special.kind == SP_DERBY) game.bonus += BASE[special.tier] * derby.car[0].kills / 20;        /* the crowd pays for every wreck */
    if (special.kind == SP_STRIP) for (int k = 0; k < 5; k++) if (better >> k & 1) game.bonus += BASE[special.tier] / 10;           /* a record of one's own pays a little, too */
    end_it();
}

bool special_goes_on(void)
{
    if (race.event != SPECIAL || special.kind != SP_CUP || special.round < 1 || special.round > 2) return false;
    special_make(SP_CUP, special.cls, special.tier, special.seed, special.round, special.drive ? special.drive : DRIVE_ANY, open_venues()); return true;
}

/* ---------------------------------------------------------------- while driving about */
static void run_over(bool good)
{
    char m[16]; const int kind = special.kind; const bool barn = special.run == RUN_BARN; special.run = RUN_NONE; int place = good ? 1 : 4;
    if (kind == SP_NEEDLE) place = special.count >= special.want ? 1 : special.count >= special.want * 2 / 3 ? 2 : special.count >= special.want / 3 ? 3 : 4;
    pay(place); if (kind == SP_COURIER) paid = paid * special.care / 100;
    if (barn && good) {         /* something modest, unless one is lucky */
        int list[NUM_VEHICLES], n = 0; const int top = rnd() < .12f ? TIER_A : rnd() < .4f ? TIER_B : TIER_C;
        for (int t = top; t >= TIER_C && !n; t--) for (int v = 0; v < NUM_VEHICLES; v++) if (!me.ride[v].own && VEHICLES[v].tier == t) list[n++] = v;
        if (n) { const int v = list[(int)(rnd() * n) % n]; me.ride[v] = shop_fresh(v); paid = 0; sprintf(game.next_note, "YOU FOUND A %s! IT IS IN YOUR GARAGE", VEHICLES[v].model); }
        else good = barn;
        if (!n) { sprintf(game.next_note, "FOUND! A COLLECTOR PAYS %s", ui_money(m, paid)); }
    } else if (place < 4) { sprintf(game.next_note, kind == SP_COURIER ? "DELIVERED, %d%% WHOLE: +%s, +%d REP" : "%d NEAR MISSES: +%s, +%d REP", kind == SP_COURIER ? special.care : special.count, ui_money(m, paid), paid_rep); }
    else { sprintf(game.next_note, kind == SP_COURIER ? "TOO LATE. NO PAY" : barn ? "NOBODY FOUND IT THIS TIME" : "ONLY %d NEAR MISSES", special.count); }
    me.cash += paid; me.rep += paid_rep; sound_play(place < 4 ? SND_WIN : SND_LOSE); if (game.target >= 0) game.target = -1;
    end_it();
}

static void run_begin(const car_t *car)
{
    game.note_t = 0; game.next_note[0] = 0; special.t = 0; special.count = 0; special.care = 100; special.on = false; special_place();
    if (special.kind == SP_COURIER) {
        int to = -1; for (int tries = 0; tries < 80; tries++) { const int k = rnd() * (SHOP_PLACE + NUM_SHOPS); const float d = hypotf(places[k].x - car->x, places[k].z - car->z); if (!places[k].gone && d > 260 && d < 640) { to = k; break; } }
        if (to < 0) for (int k = 0; k < SHOP_PLACE + NUM_SHOPS; k++) if (!places[k].gone && (to < 0 || hypotf(places[k].x - car->x, places[k].z - car->z) > hypotf(places[to].x - car->x, places[to].z - car->z))) to = k;
        nav_route(car->x, car->z, car->h, places[to].x, places[to].z); special.run = RUN_COURIER; special.gx = places[to].x; special.gz = places[to].z; game.target = to; special.all = 9 + nav.left / (15.5f + 1.7f * my_tier()); special.want = to;
    } else if (special.kind == SP_BARN) {
        const special_t was = special; game.target = -1; if (!pick_spot(car)) { special.x = car->x + 200; } special.gx = special.x; special.gz = special.z; special.x = was.x; special.z = was.z; special.h = was.h;
        special.run = RUN_BARN; special.all = 100; special.far = 9999;
    } else { special.run = RUN_NEEDLE; special.all = 75; special.want = game.area == WORLD_HIGHWAY ? 12 : 7; special.far = me.tally[TALLY_NEAR]; game.target = -1; }
    sound_play(SND_GO);
}

static bool running(car_t *car, float dt)
{
    if (game.area != special.area) { run_over(false); return true; }
    static float hurt; special.t += dt; const float d = hypotf(special.gx - car->x, special.gz - car->z);
    const bool knock = car->hit > 2.5f && hurt <= 0; hurt = car->hit > 1 ? .5f : hurt - dt;
    if (special.run == RUN_COURIER) {
        if (knock) { special.care -= fminf(35, 4 + car->hit * 2.2f); if (special.care < 0) special.care = 0; sound_play(SND_NO); }
        game.target = special.want; if (d < 9) { run_over(true); return true; }
    } else if (special.run == RUN_BARN) { special.far = d; if (d < 8) { run_over(true); return true; } }
    else {
        const int now = me.tally[TALLY_NEAR] - (int)special.far; if (now > 0) { special.count += now; special.far += now; sound_play(SND_CHECK); }
        if (knock && special.count > 0) { special.count--; sound_play(SND_NO); }
        if (special.count >= special.want) { run_over(true); return true; }
    }
    if (special.t >= special.all) { run_over(false); return true; }
    return false;
}

bool special_free(car_t *car, float dt)
{
    if (game.online || game.quick) { if (special.on || special.run) { special.run = RUN_NONE; end_it(); } return false; }
    if (special.run) return running(car, dt);
    if (special.on) {
        if (special.area != game.area) {
            const bool aim = game.target == special_way(); if ((special.left -= dt) > 0) return false;
            if (special.kind == SP_RALLY) { sprintf(game.next_note, "%s IS OVER", KIND[special.kind].name); if (aim) game.target = -1; } end_it(); return false;
        }
        if (game.near != SPECIAL_PLACE && (special.left -= dt) <= 0) { sprintf(game.next_note, "%s IS OVER", KIND[special.kind].name); end_it(); }
        return false;
    }
#ifdef SPECIAL_AT
    arrive(car); return false;
#endif
    if (me.races < 2) return false;           /* one thing at a time for somebody new */
    if (car->speed > 2) wait_t -= dt;
    if (wait_t <= 0) arrive(car);
    return false;
}

int special_holos(holo_t *h)
{
    if (special.run != RUN_BARN || special.far > 45) return 0;
    *h = (holo_t){ HOLO_FIND, ICON_CAR, special.gx, special.gz, .r = 255, .g = 210, .b = 110 }; return 1;
}

/* ---------------------------------------------------------------- the card */
void special_card(bool rival)
{
    rival_card = rival; page = C_RULES; page_t = 0; paid = paid_rep = 0; won_run = false; if (rival) return;
    worth(); theme = special.seed % 4;
}

float special_revs(void) { return game.mode == G_CARD && page == C_DYNO && !pulled ? rpm : 0; }
static float hp_at(const carspec_t *s, float r) { return r > s->redline ? .55f * car_torque(s, s->redline) * s->redline * (1 / 7127.0f) : car_torque(s, r) * r * (1 / 7127.0f); }        /* Nm times revs a minute, in horsepower */
static float hp_peak(const carspec_t *s) { float best = 0; for (int k = 20; k <= 100; k++) best = fmaxf(best, hp_at(s, s->redline * k * .01f)); return best; }

static void rank_all(const float *v) { for (int k = 0; k < 4; k++) order[k] = k; for (int a = 0; a < 3; a++) for (int b = a + 1; b < 4; b++) if (v[order[b]] > v[order[a]]) { const int t = order[a]; order[a] = order[b]; order[b] = t; } }
static int my_place(void) { for (int k = 0; k < 4; k++) if (!order[k]) return k + 1; return 4; }

static void show_begin(void)
{
    /* the player: style, tonight's theme, and the crowd. The others are as good as their tier, more or less */
    const ride_t *r = mine(); const int looks = score_looks(r); float all[4];
    judge[0][0] = fminf(10, looks / 9.0f + .5f);
    judge[0][1] = fminf(10, theme == 0 ? 1 + 3 * r->stereo : theme == 1 ? 1 + 3 * (r->neon > 0) + 2 * (r->tint > 0) + 2 * (r->finish > 0) + 2 * (r->paint > 0) : theme == 2 ? 1 + 3 * (r->kit > 0) + 2 * (r->wing > 0) + 2 * (r->wide > 0) + 2 * (r->scoop > 0) : 1 + 3 * (r->decal > 0) + 3 * (r->rims > 0) + 2 * (r->finish > 0) + 1 * (r->neon > 0));
    judge[0][2] = fminf(10, 1 + me.rank / 11);
    for (int k = 1; k < 4; k++) for (int j = 0; j < 3; j++) judge[k][j] = CLAMP(.6f + special.tier * 1.75f + (3 - k) * .8f + rnd() * 2.4f, 1, 10);
    for (int k = 0; k < 4; k++) all[k] = judge[k][0] + judge[k][1] + judge[k][2] + (k ? 0 : .5f);
    rank_all(all);
}
static void dyno_begin(void)
{
    peak = hp_peak(&game.spec); rpm = 1500; pulled = false; power[0] = 0;
    for (int k = 1; k < 4; k++) { const carspec_t s = level_spec(race_vehicle(special.cls, special.tier, special.seed + k), (special.tier == TIER_C ? .30f : special.tier == TIER_B ? .45f : .7f) * (1 - .25f * (k - 1)), 0); power[k] = hp_peak(&s) * .97f; }
}

static card_t start_race(void)
{
    special_make(special.kind, special.cls, special.tier, special.seed, 0, special.drive ? special.drive : DRIVE_ANY, open_venues());
    if (special.kind == SP_SHOWDOWN) for (int k = 0; k < 3; k++) if (EVENTS[SPECIAL].veh[k] == me.cur) for (int v = 0; v < NUM_VEHICLES; v++) {       /* nobody brings what the player has come in */
        const uint8_t *w = EVENTS[SPECIAL].veh; if (v == me.cur || v == w[0] || v == w[1] || v == w[2] || VEHICLES[v].tier != VEHICLES[me.cur].tier || vehicle_class(v) != CLASS_STREET || vehicle_drive(v) != DRIVE_REAR || v == V_TENSHI) continue;
        EVENTS[SPECIAL].veh[k] = v; break;
    }
    return CARD_RACE;
}
static card_t done(int place) { pay(place); me.cash += paid; me.rep += paid_rep; sound_play(place == 1 ? SND_WIN : SND_LOSE); game.saved = save_store(); page = C_DONE; page_t = 0; end_it(); return CARD_STAY; }

static car_t *wheel;             /* the player's car, for the runs */
card_t special_step(joypad_buttons_t p, float dt)
{
    page_t += dt; const bool back = p.b || p.start;
    switch (page) {
    case C_RULES:
#if defined(SPECIAL_AT) && SPECIAL_AT == 99
        if (back && !rival_card) end_it();
#endif
        if (back) { sound_play(SND_MOVE); return CARD_LEAVE; }
        if (!p.a) break;
        if (rival_card) { if (page_t < .5f) break; sound_play(SND_CHECK); return CARD_DUEL; }
        if (!special_suits()) { sound_play(SND_NO); break; }
        sound_play(SND_CHECK); page_t = 0;
        switch (special.kind) {
        case SP_SHOWDOWN: page = C_WARN; break;
        case SP_SHOW: show_begin(); page = C_SHOW; break;
        case SP_DYNO: dyno_begin(); page = C_DYNO; break;
        case SP_COURIER: case SP_BARN: case SP_NEEDLE: run_begin(wheel); return CARD_LEAVE;
        default: return start_race();
        }
        break;
    case C_WARN: if (back) { sound_play(SND_MOVE); return CARD_LEAVE; } if (p.a && page_t > .8f) { sound_play(SND_CHECK); page = C_LAST; page_t = 0; } break;
    case C_LAST: if (back) { sound_play(SND_MOVE); return CARD_LEAVE; } if (p.r && page_t > .8f) { sound_play(SND_GO); return start_race(); } break;      /* another button, so that nobody taps through both */
    case C_SHOW: { static int told; const int shown = page_t / 1.1f; if (shown != told) { told = shown; if (shown > 0 && shown <= 3) sound_play(SND_CHECK); } if (page_t > 4.4f || (p.a && page_t > .5f)) return done(my_place()); break; }
    case C_DYNO:
        if (pulled) { if (page_t > 1.6f) return done(my_place()); break; }
        rpm += game.spec.redline * dt * (.16f + .30f * rpm / game.spec.redline); power[0] = hp_at(&game.spec, rpm);
        if (p.a || rpm > game.spec.redline * 1.12f) { pulled = true; page_t = 0; rank_all(power); sound_play(SND_CHECK); }
        break;
    case C_DONE: if (page_t > .6f && (p.a || back)) { sound_play(SND_MOVE); return CARD_LEAVE; } break;
    }
    return CARD_STAY;
}

#define GOLD_ RGBA32(255, 206, 70, 255)
static void check_row(float y, const char *what, bool ok) { hud_flat(); hud_box(52, y - 7, 60, y + 1, ok ? RGBA32(90, 230, 120, 255) : RGBA32(255, 80, 90, 255)); hud_text(F_SMALL, ok ? S_GREEN : S_RED, ALIGN_LEFT, 66, y, what); }

void special_draw(void)
{
    static const char *const THEME[4] = { "BASS", "NEON AND PAINT", "BODYWORK", "WHEELS AND DECALS" };
    char b[96], m[20]; const vehicle_t *v = &VEHICLES[me.cur]; const color_t c = rival_card ? RGBA32(255, 70, 70, 255) : KIND[special.kind].color; const bool risk = page == C_WARN || page == C_LAST;
    hud_flat(); hud_box(20, 34, 300, 214, RGBA32(6, 8, 20, 232)); hud_box(20, 34, 300, 37, risk ? RGBA32(255, 50, 60, 255) : c);
    if (rival_card) {
        const event_t *e = &EVENTS[DUEL]; const vehicle_t *w = &VEHICLES[e->veh[0]];
        hud_text(F_HEAD, S_RED, ALIGN_CENTER, 160, 56, "RACE FOR PINK SLIPS"); sprintf(b, e->type == RT_OUTRUN ? "%s WANTS TO OUTRUN YOU" : "%s WANTS TO RACE YOU", e->rival[0]); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 72, b);
        hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 94, 92, "WIN, AND YOU GET"); hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 226, 92, "LOSE, AND YOURS IS GONE"); ui_badge(w->make, 78, 98); ui_badge(v->make, 210, 98);
        hud_text(F_HEAD, S_GREEN, ALIGN_CENTER, 94, 146, w->model); hud_text(F_HEAD, S_RED, ALIGN_CENTER, 226, 146, v->model); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 94, 158, w->body); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 226, 158, v->body);
        if (me.ride[e->veh[0]].own) { sprintf(b, "YOU HAVE ONE: %s INSTEAD", ui_money(m, w->price / 2)); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 174, b); }
        hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 188, "THE OPTIONS TURN THIS OFF: RIVALS RACE FOR CASH"); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 204, "A: RACE FOR PINKS    B: NOT TODAY"); return;
    }
    if (risk) {
        hud_text(F_HEAD, S_RED, ALIGN_CENTER, 160, 58, page == C_WARN ? "THIS RACE IS FOR PINK SLIPS" : "LAST CHANCE TO TURN BACK"); ui_badge(v->make, 144, 66); hud_text(F_HEAD, S_WHITE, ALIGN_CENTER, 160, 114, v->model);
        if (page == C_WARN) {
            sprintf(b, "ANYTHING BUT FIRST PLACE AND YOUR %s IS GONE,", v->model); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 134, b); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 146, "WITH EVERY PART ON IT. LEAVING THE RACE IS LOSING."); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 158, "YOU DRIVE HOME IN YOUR FIRST CAR.");
            hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 200, "A: I UNDERSTAND    B: KEEP MY CAR");
        } else {
            sprintf(b, "REALLY PUT YOUR %s ON THE LINE?", v->model); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 138, b); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 152, "THERE IS NO WAY TO GET IT BACK."); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 200, pads_text("R: RACE FOR PINKS    B: KEEP MY CAR", false));
        }
        return;
    }
    hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 54, KIND[special.kind].name);
    if (page == C_RULES) {
        if (special.kind == SP_SHOW) { sprintf(b, "TONIGHT'S THEME: %s", THEME[theme]); hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 122, b); }
        for (int k = 0; k < 4; k++) if (KIND[special.kind].rules[k][0]) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 74 + k * 12, KIND[special.kind].rules[k]);
        if (special.kind == SP_SHOWDOWN) { check_row(132, "REAR-WHEEL DRIVE", vehicle_drive(me.cur) == DRIVE_REAR && my_class() == CLASS_STREET); check_row(144, "B+ OR BETTER", ride_grade(me.cur, mine()) >= GRADE(TIER_B, 1)); check_row(156, "NOT YOUR FIRST CAR", me.cur != V_TENSHI); }
        else if (special.kind == SP_RALLY) check_row(138, "ALL-WHEEL DRIVE, OR HEAVY CLASS", special_suits());
        else if (special.drive) { sprintf(b, "%s ONLY", drive_name(special.drive)); check_row(138, b, special_suits()); }
        else { sprintf(b, "OPEN TO ALL. YOU ENTER IN %s", game_tier()); check_row(138, b, true); }
        if (special.kind == SP_SHOWDOWN) hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 174, "WIN: A CAR AND A LOT OF REP"); else if (special.kind == SP_BARN) hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 174, "FIND IT: A CAR FOR YOUR GARAGE");
        else { sprintf(b, "WIN %s AND %d REP", ui_money(m, special.prize), special.rep); hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 168, b); if (me.special[special.kind]) { sprintf(b, "WON %d TIME%s SO FAR", me.special[special.kind], me.special[special.kind] == 1 ? "" : "S"); hud_text(F_SMALL, S_DIM, ALIGN_CENTER, 160, 180, b); } }
        sprintf(b, special_suits() ? "A: ENTER    B: LEAVE" : "COME BACK IN SOMETHING THAT FITS    B: LEAVE"); hud_text(F_SMALL, special_suits() ? S_WHITE : S_RED, ALIGN_CENTER, 160, 202, b); return;
    }
    const bool show = special.kind == SP_SHOW; const int shown = page == C_DONE ? 3 : (int)(page_t / 1.1f);
    static const char *const WHO[2][3] = { { "VELVET", "CHROME", "DEE DEE" }, { "TORQUE", "BIG BLOCK", "SPOOL" } };
    if (show) { static const char *const J[3] = { "STYLE", "THEME", "CROWD" }; for (int j = 0; j < 3; j++) hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 162 + j * 36, 76, J[j]); hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 280, 76, "ALL"); }
    for (int q = 0; q < 4; q++) {
        const int k = page == C_DONE || (page == C_DYNO && pulled) ? order[q] : q, y = 92 + q * 16, st = k ? S_WHITE : S_GOLD; hud_text(F_SMALL, st, ALIGN_LEFT, 48, y, k ? WHO[!show][k - 1] : "YOU");
        if (show) { int all = 0; for (int j = 0; j < 3; j++) if (shown > j) { all += judge[k][j]; sprintf(b, "%d", judge[k][j]); hud_text(F_SMALL, st, ALIGN_CENTER, 162 + j * 36, y, b); } sprintf(b, "%d", all); hud_text(F_SMALL, st, ALIGN_RIGHT, 280, y, b); }
        else { sprintf(b, "%d HP", (int)power[k]); hud_text(F_SMALL, st, ALIGN_RIGHT, 272, y, b); }
    }
    if (page == C_DYNO) {
        const float red = game.spec.redline, t = CLAMP(rpm / red, 0, 1.12f) / 1.12f; hud_flat(); hud_box(48, 164, 272, 178, RGBA32(30, 36, 62, 255)); hud_box(48 + 224 / 1.12f, 164, 272, 178, RGBA32(140, 30, 40, 255)); hud_box(48, 167, 48 + 224 * t, 175, RGBA32(90, 200, 255, 255));
        sprintf(b, "%d RPM", (int)rpm / 50 * 50); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 48, 190, b); sprintf(b, "THE BEST IT HAS IS %d HP", (int)peak); if (pulled) hud_text(F_SMALL, S_BLUE, ALIGN_RIGHT, 272, 190, b); hud_text(F_HEAD, S_GOLD, ALIGN_CENTER, 160, 208, pulled ? power[0] > peak * .985f ? "PERFECT PULL" : rpm > red ? "TOO LATE" : "THE PULL IS IN" : "PRESS A AT THE PEAK");
    }
    if (page == C_DONE) {
        const int place = my_place(); hud_text(F_HEAD, place == 1 ? S_GOLD : S_WHITE, ALIGN_CENTER, 160, 172, place == 1 ? show ? "BEST IN SHOW" : "MOST POWER OF THE NIGHT" : place == 2 ? "SECOND PLACE" : place == 3 ? "THIRD PLACE" : "NO PRIZE THIS TIME");
        sprintf(b, "%s   +%d REP", ui_money(m, paid), paid_rep); if (paid) hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 186, b); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 204, "A: CONTINUE");
    }
}
void special_wheel(car_t *c) { wheel = c; }

/* ---------------------------------------------------------------- on top of the race */
static void speed_text(char *b, float ms) { sprintf(b, me.set.mph ? "%d MPH" : "%d KM/H", (int)(ms * (me.set.mph ? 2.23694f : 3.6f) + .5f)); }

void special_hud(void)
{
    char b[64], t[20]; const event_t *e = &EVENTS[race.event];
    if (game.mode == G_FREE) {
        if (!special.run) return;
        const int left = special.all - special.t; hud_flat(); hud_box(190, 106, 304, special.run == RUN_BARN ? 143 : 133, RGBA32(6, 8, 20, 190)); sprintf(b, "%d:%02d", left / 60, left % 60); hud_text(F_HEAD, left < 10 ? S_RED : S_WHITE, ALIGN_CENTER, 247, 119, b);
        if (special.run == RUN_COURIER) sprintf(b, "PARCEL %d%% WHOLE", special.care); else if (special.run == RUN_NEEDLE) sprintf(b, "NEAR MISSES %d/%d", special.count, special.want); else sprintf(b, "THE BARN CAR");
        hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 247, 129, b);
        if (special.run == RUN_BARN) { static float was, mark; static int trend; if (fabsf(special.t - mark) > .5f) { trend = special.far < was - .5f ? 1 : special.far > was + .5f ? -1 : 0; was = special.far; mark = special.t; } hud_text(F_SMALL, special.far < 60 ? S_RED : trend > 0 ? S_GOLD : S_BLUE, ALIGN_CENTER, 247, 139, special.far < 60 ? "HOT! IT IS RIGHT HERE" : trend > 0 ? "WARMER" : trend < 0 ? "COLDER" : "DRIVE AROUND"); }
        return;
    }
    if (race.state == RACE_DONE) return;
    switch (e->type) {
    case RT_OUTRUN: {
        const float w = 120 * fminf(1, race.gap / race.limit); hud_flat(); hud_box(98, 196, 222, 206, RGBA32(6, 8, 20, 215)); hud_box(100, 198, 100 + w, 204, race.leads ? RGBA32(110, 255, 140, 255) : RGBA32(255, 80, 80, 255));
        sprintf(b, "%d OF %d M %s", (int)race.gap, (int)race.limit, race.leads ? "AWAY" : "BEHIND"); hud_text(F_HEAD, race.leads ? S_GREEN : S_RED, ALIGN_CENTER, 160, 192, b); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 216, race.leads ? "LOSE THEM" : "GET IN FRONT"); break; }
    case RT_CONES:
        sprintf(b, "GATE %d/%d", contest.next, contest.ngate); hud_text(F_HEAD, S_GOLD, ALIGN_RIGHT, 302, 64, b); if (contest.penalty > 0) { sprintf(b, "+%d S", (int)contest.penalty); hud_text(F_HEAD, S_RED, ALIGN_RIGHT, 302, 78, b); }
        if (contest.penalty_t < 1.4f) { sprintf(b, "%s +%d S", contest.why, contest.why[0] == 'C' ? (int)CONE_COSTS : (int)GATE_COSTS); hud_text(F_HEAD, S_RED, ALIGN_CENTER, 160, 58, b); }
        break;
    case RT_TEST: {
        static const char *const N[4] = { "0-60 MPH", "0-100 MPH", "1/8 MILE", "1/4 MILE" }; const float v[4] = { contest.t60, contest.t100, contest.t8, contest.t4 };
        if (!contest.launched) {        /* the tree: red until it is green */
            const bool green = race.clock >= 0; hud_flat(); hud_box(142, 70, 178, 118, RGBA32(6, 8, 20, 230)); for (int k = 0; k < 3; k++) for (int s = 0; s < 2; s++) hud_box(146 + s * 16, 74 + k * 14, 158 + s * 16, 84 + k * 14, green && k == 2 ? RGBA32(80, 255, 110, 255) : !green && k < 2 ? RGBA32(255, 60, 50, 255) : RGBA32(50, 54, 74, 255));
            hud_text(F_HEAD, green ? S_GREEN : S_WHITE, ALIGN_CENTER, 160, 134, green ? "GO!" : "WAIT FOR GREEN"); break;
        }
        if (contest.penalty_t < 1.6f) hud_text(F_HEAD, S_RED, ALIGN_CENTER, 160, 58, "RED LIGHT +1 S"); else if (race.clock - contest.go < 1.6f) { sprintf(b, "REACTION %.2f", contest.react); hud_text(F_HEAD, contest.react < .25f ? S_GREEN : S_GOLD, ALIGN_CENTER, 160, 58, b); }
        for (int k = 0; k < 4; k++) { sprintf(b, "%s  ", N[k]); if (v[k] > 0) sprintf(t, "%.2f", v[k]); else strcpy(t, "--"); strcat(b, t); hud_text(F_SMALL, v[k] > 0 ? S_GOLD : S_DIM, ALIGN_RIGHT, 302, 62 + k * 10, b); }
        break; }
    case RT_DRIFT: if (contest.over) hud_text(F_BIG, S_RED, ALIGN_CENTER, 160, 62, "OVER THE EDGE"); break;
    default: break;
    }
    if (race.event == SPECIAL && special.kind == SP_CUP && race.clock < 0 && race.clock > -4.2f) { sprintf(b, "ROUND %d OF 3", special.round + 1); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 74, b); }
    if (special_stakes(race.event)) hud_text(F_SMALL, S_RED, ALIGN_CENTER, 160, 232, "FOR PINK SLIPS");
}

void special_results(void)
{
    char b[96], m[20], t[16]; const bool more = race.event == SPECIAL && special.kind == SP_CUP && special.round < 3 && special.round > 0; const event_t *e = &EVENTS[race.event];
    if (special.won >= 0) {         /* round and round it goes, and stops at the one that is won */
        const int cars = race.nr - 1; int v = special.won; if (cars > 1 && game.shown < 2.2f) v = race.r[1 + (int)(game.shown * game.shown * -2.2f + game.shown * 11) % cars].veh;
        const bool set = cars < 2 || game.shown >= 2.2f; ui_badge(VEHICLES[v].make, 84, 146); hud_text(F_HEAD, set ? S_GREEN : S_WHITE, ALIGN_LEFT, 124, 160, VEHICLES[v].model); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 124, 171, VEHICLES[v].body);
        if (set) { if (game.bonus) { sprintf(b, "YOU HAVE ONE: %s INSTEAD", ui_money(m, game.bonus)); hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 187, b); } else hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 187, "IT IS YOURS, AND IN YOUR GARAGE"); }
    } else if (special.lost) {
        sprintf(b, "YOUR %s IS GONE", VEHICLES[me.cur].model); hud_text(F_HEAD, S_RED, ALIGN_CENTER, 160, 158, b); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 172, "YOUR FIRST CAR TAKES YOU HOME");
    } else if (special.kind == SP_CUP) {
        int o[4] = { 0, 1, 2, 3 }; for (int a = 0; a < 3; a++) for (int c = a + 1; c < 4; c++) if (special.points[o[c]] > special.points[o[a]]) { const int q = o[a]; o[a] = o[c]; o[c] = q; }
        sprintf(b, more ? "AFTER ROUND %d OF 3" : "THE CUP IS DECIDED", special.round); hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 148, b);
        for (int k = 0; k < 4; k++) { sprintf(b, "%s %d", o[k] ? race.r[o[k]].name : "YOU", special.points[o[k]]); hud_text(F_SMALL, o[k] ? S_WHITE : S_GOLD, k & 1 ? ALIGN_RIGHT : ALIGN_LEFT, k & 1 ? 240 : 82, 160 + (k >> 1) * 11, b); }
        if (!more) { sprintf(b, "%s   +%d REP", ui_money(m, game.prize), game.rep); hud_text(F_SMALL, S_GREEN, ALIGN_CENTER, 160, 185, b); }
    } else {
        sprintf(b, "%s   +%d REP", ui_money(m, (game.prize + game.bonus) * fminf(1, game.shown * .8f)), game.rep); hud_text(F_HEAD, S_GREEN, ALIGN_CENTER, 160, 151, b);
        if (e->type == RT_TEST) {
            static const char *const N[5] = { "REACTION", "0-60", "0-100", "1/8", "1/4" }; for (int k = 0; k < 5; k++) { if (records[k] > 0) sprintf(t, "%.2f", records[k]); else strcpy(t, k ? "--" : "RED"); sprintf(b, "%s %s", N[k], t); hud_text(F_SMALL, better >> k & 1 ? S_GOLD : S_WHITE, ALIGN_CENTER, k < 2 ? 114 + k * 88 : 98 + (k - 2) * 62, k < 2 ? 163 : 174, b); }
            speed_text(t, contest.trap); sprintf(b, better ? "%s OVER THE LINE. NEW RECORDS!" : "%s OVER THE LINE", t); hud_text(F_SMALL, better ? S_GOLD : S_DIM, ALIGN_CENTER, 160, 186, b);
        } else if (e->type == RT_CONES) { sprintf(b, "%d CONES HIT, %d GATES MISSED: +%d S", contest.hits, contest.missed, (int)contest.penalty); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 168, b); if (!contest.hits && !contest.missed) hud_text(F_SMALL, S_GOLD, ALIGN_CENTER, 160, 180, "A CLEAN RUN"); }
        else if (contest.over) { hud_text(F_SMALL, S_RED, ALIGN_CENTER, 160, 168, "OVER THE EDGE: NO POINTS"); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 180, "THEY HAULED YOU BACK UP"); }
        else if (e->type == RT_DERBY && derby.car[0].kills) { sprintf(b, "%d WRECKED BY YOU: %s INCLUDED", derby.car[0].kills, ui_money(m, game.bonus)); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 172, b); }
        else { sprintf(b, "REP %ld   WON %d SO FAR", (long)me.rep, me.special[special.kind]); hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 172, b); }
    }
    if (game.shown > (special.won >= 0 && race.nr > 2 ? 2.8f : 1)) hud_text(F_SMALL, S_WHITE, ALIGN_CENTER, 160, 199, !game.saved ? "NOT SAVED: NO SAVE CHIP    A: CONTINUE" : more ? "A: NEXT ROUND" : "A: CONTINUE");
}
