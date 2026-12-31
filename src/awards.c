#include <math.h>
#include <string.h>
#include "bowl.h"
#include "cup.h"
#include "awards.h"
#include "contest.h"
#include "finds.h"
#include "hud.h"
#include "race.h"
#include "sound.h"
#include "ui.h"

enum { COLLECTION, TUNING, RACING, DRIVING, EXPLORING, SPECIALS, GROUPS };
static const char *const GROUP[GROUPS] = { "COLLECTION", "TUNING", "RACING", "DRIVING", "EXPLORING", "SPECIAL EVENTS" };
enum { A_OWN, A_OWN_TIER, A_OWN_CLASS, A_MAKES, A_PLUS, A_ONE, A_FLEET, A_LOOKS, A_LOOKERS, A_STEREO, A_KITS, A_PERF, A_WON_TYPE, A_WON_SPONSOR, A_WON_AT, A_WON, A_SETS, A_WINS, A_RACES, A_TALLY, A_BOSSES,
       A_RANK, A_DRIFT_BEST, A_KM, A_DRIFTED, A_FLAT_OUT, A_CASH_FOUND, A_TIPS, A_REP, A_MONEY, A_SPECIAL, A_SPECIALS, A_KINDS, A_PINKS, A_QUARTER, A_REACT, A_BOWL, A_MEDALS, A_CUPS };
#define ALL -1          /* however many there are */
typedef struct { const char *name, *what; uint8_t group, kind, arg; short at[4]; } award_t;     /* what: the count goes in front. 0 in at: no such step */
/* Saved by their place in the list, four bits each: only add at the end. me.awards has room for 48, me.awards2 for 32 more */
static const award_t LIST[] = {
    { "GARAGE KEEPER", "VEHICLES OWNED", COLLECTION, A_OWN, 0, { 3, 8, 15, ALL } },
    { "HUMBLE BEGINNINGS", "TIER C VEHICLES OWNED", COLLECTION, A_OWN_TIER, TIER_C, { 2, 4, ALL } },
    { "GOOD TASTE", "TIER B VEHICLES OWNED", COLLECTION, A_OWN_TIER, TIER_B, { 1, 3, ALL } },
    { "FINE THINGS", "TIER A VEHICLES OWNED", COLLECTION, A_OWN_TIER, TIER_A, { 1, 3, ALL } },
    { "CROWN JEWELS", "TIER S VEHICLES OWNED", COLLECTION, A_OWN_TIER, TIER_S, { 1, 2, ALL } },
    { "STREET SMART", "STREET VEHICLES OWNED", COLLECTION, A_OWN_CLASS, CLASS_STREET, { 3, 8, 14, ALL } },
    { "HEAVY METAL", "HEAVY VEHICLES OWNED", COLLECTION, A_OWN_CLASS, CLASS_HEAVY, { 1, 3, 5, ALL } },
    { "BRAND LOYALTY", "MAKERS WITH EVERY MODEL OWNED", COLLECTION, A_MAKES, 0, { 1, 3, 6, ALL } },
    { "PLUS CLUB", "TUNED AS FAR AS THEY GO: A+ OR S+", COLLECTION, A_PLUS, 0, { 1, 3, 6, 10 } },

    { "BOLT BY BOLT", "LEVEL OF ALL PARTS IN ONE VEHICLE", TUNING, A_ONE, 0, { 1, 2, 3 } },
    { "STAGE ONE FLEET", "VEHICLES WITH ALL PARTS AT 1", TUNING, A_FLEET, 1, { 2, 5, 12, ALL } },
    { "STAGE TWO FLEET", "VEHICLES WITH ALL PARTS AT 2", TUNING, A_FLEET, 2, { 2, 5, 12, ALL } },
    { "STAGE THREE FLEET", "VEHICLES WITH ALL PARTS AT 3", TUNING, A_FLEET, 3, { 2, 5, 12, ALL } },
    { "HEAD TURNER", "LOOKS OF ONE VEHICLE", TUNING, A_LOOKS, 0, { 25, 50, 75, 100 } },
    { "CAR SHOW", "VEHICLES WITH 50 LOOKS", TUNING, A_LOOKERS, 50, { 2, 5, 10, 20 } },
    { "WALL OF SOUND", "VEHICLES WITH A STEREO", TUNING, A_STEREO, 0, { 1, 4, 10, 20 } },
    { "WIDER, LOWER", "VEHICLES WITH A BODY KIT", TUNING, A_KITS, 0, { 1, 4, 10, 20 } },
    { "PEAK PERFORMANCE", "PERFORMANCE OF ONE VEHICLE", TUNING, A_PERF, 0, { 130, 180, 240, 320 } },

    { "POINT TO POINT", "DIFFERENT SPRINTS WON", RACING, A_WON_TYPE, RT_SPRINT, { 3, 12, 30, ALL } },
    { "LAP AFTER LAP", "DIFFERENT CIRCUITS WON", RACING, A_WON_TYPE, RT_CIRCUIT, { 3, 15, 40, ALL } },
    { "CHRISTMAS TREE", "DIFFERENT DRAG RACES WON", RACING, A_WON_TYPE, RT_DRAG, { 2, 8, 16, ALL } },
    { "SMOKE MACHINE", "DIFFERENT DRIFT RACES WON", RACING, A_WON_TYPE, RT_DRIFT, { 2, 10, 20, ALL } },
    { "SMILE, PLEASE", "DIFFERENT SPEED TRAPS WON", RACING, A_WON_TYPE, RT_SPEED, { 1, 4, 8, ALL } },
    { "SPONSORED", "DIFFERENT SPONSOR RACES WON", RACING, A_WON_SPONSOR, 0, { 3, 15, 40, ALL } },
    { "KING OF THE HILL", "HILLSIDE RACES WON", RACING, A_WON_AT, ON_HILLS, { 3, 15, 35, ALL } },
    { "NIGHT SHIFT", "HIGHWAY RACES WON", RACING, A_WON_AT, ON_HIGHWAY, { 2, 8, 20, ALL } },
    { "CLEARED FOR TAKEOFF", "AIRPORT RACES WON", RACING, A_WON_AT, AT_AIRPORT, { 3, 15, 35, ALL } },
    { "COMPLETIONIST", "DIFFERENT RACES WON", RACING, A_WON, 0, { 25, 80, 180, ALL } },
    { "CLEAN SWEEP", "CLASSES AND TIERS WITH ALL WON", RACING, A_SETS, 0, { 1, 3, 5, ALL } },
    { "WINNER", "RACES WON, ALL TOLD", RACING, A_WINS, 0, { 10, 50, 150, 400 } },
    { "REGULAR", "RACES RUN", RACING, A_RACES, 0, { 25, 100, 300, 800 } },
    { "RIVALRY", "RIVALS BEATEN IN TRAFFIC", RACING, A_TALLY, TALLY_RIVALS, { 3, 15, 50, 150 } },
    { "WHO RUNS THIS CITY", "BOSSES BEATEN", RACING, A_BOSSES, 0, { 1, 3, 5, 8 } },
    { "WELL KNOWN", "DRIVER RANK", RACING, A_RANK, 0, { 30, 50, 70, 85 } },
    { "SIDEWAYS SCORE", "POINTS IN ONE DRIFT RACE", RACING, A_DRIFT_BEST, 0, { 1500, 3000, 5000, 8000 } },

    { "ROAD TRIP", "KM DRIVEN", DRIVING, A_KM, 0, { 25, 150, 600, 2000 } },
    { "SMOKE SIGNALS", "KM DRIFTED", DRIVING, A_DRIFTED, 0, { 1, 8, 30, 100 } },
    { "TOP SPEED", "KM/H REACHED", DRIVING, A_TALLY, TALLY_TOP, { 200, 260, 320, 380 } },
    { "FLAT OUT", "MINUTES ABOVE 200 KM/H", DRIVING, A_FLAT_OUT, 0, { 2, 15, 60, 180 } },
    { "THREADING THE NEEDLE", "NEAR MISSES", DRIVING, A_TALLY, TALLY_NEAR, { 20, 150, 600, 2000 } },
    { "CRASH TEST", "HEAVY CRASHES WALKED AWAY FROM", DRIVING, A_TALLY, TALLY_CRASHES, { 1, 10, 40, 100 } },
    { "FLYING LESSONS", "SECONDS IN THE AIR", DRIVING, A_TALLY, TALLY_AIR, { 10, 60, 240, 600 } },
    { "BLUE FLAME", "SECONDS ON NITROUS", DRIVING, A_TALLY, TALLY_NITROUS, { 30, 300, 1200, 3600 } },

    { "FINDERS KEEPERS", "CASH HOLOGRAMS FOUND", EXPLORING, A_CASH_FOUND, 0, { 10, 25, 50, ALL } },
    { "GOOD LISTENER", "TIPS FOUND", EXPLORING, A_TIPS, 0, { 5, 12, 18, ALL } },
    { "REPUTATION", "REP", EXPLORING, A_REP, 0, { 100, 400, 900, 1800 } },
    { "HIGH ROLLER", "THOUSAND DOLLARS HELD AT ONCE", EXPLORING, A_MONEY, 0, { 25, 100, 300, 1000 } },

    { "SOMETHING SPECIAL", "SPECIAL EVENTS WON", SPECIALS, A_SPECIALS, 0, { 1, 10, 30, 80 } },
    { "JACK OF ALL TRADES", "DIFFERENT KINDS WON", SPECIALS, A_KINDS, 0, { 3, 6, 9, 12 } },
    { "MIDNIGHT EXPRESS", "HIGHWAY SHOWDOWNS WON", SPECIALS, A_SPECIAL, SP_SHOWDOWN, { 1, 3, 6 } },
    { "PINK SLIP COLLECTOR", "VEHICLES WON FROM OTHERS", SPECIALS, A_PINKS, 0, { 1, 4, 10 } },
    { "SILVERWARE", "CUPS WON", SPECIALS, A_SPECIAL, SP_CUP, { 1, 4, 10, 25 } },
    { "FAST LANE", "SPEED RUNS ON THE HIGHWAY WON", SPECIALS, A_SPECIAL, SP_SPEED, { 1, 4, 10 } },
    { "TREE HUGGER", "QUARTER MILE TESTS WON", SPECIALS, A_SPECIAL, SP_STRIP, { 1, 4, 10 } },
    { "ELEVEN AND CHANGE", "A QUARTER MILE UNDER 14, 12, 10.5, 9.5 S", SPECIALS, A_QUARTER, 0, { 1, 2, 3, 4 } },
    { "WIDE AWAKE", "REACTION UNDER .40, .25, .15 S", SPECIALS, A_REACT, 0, { 1, 2, 3 } },
    { "CONE COLLECTOR", "AUTOCROSS COURSES WON", SPECIALS, A_SPECIAL, SP_CONES, { 1, 4, 10 } },
    { "GONE", "RIVALS OUTRUN AT EVENTS", SPECIALS, A_SPECIAL, SP_OUTRUN, { 1, 4, 10 } },
    { "NERVES OF STEEL", "DRIFT OR DIE RUNS WON", SPECIALS, A_SPECIAL, SP_DOWNHILL, { 1, 4, 10 } },
    { "MUD ON THE DOORS", "DIRT RALLIES WON", SPECIALS, A_SPECIAL, SP_RALLY, { 1, 4, 10 } },
    { "BEST IN SHOW", "CAR SHOWS WON", SPECIALS, A_SPECIAL, SP_SHOW, { 1, 4, 10 } },
    { "DYNO DAY", "DYNO CONTESTS WON", SPECIALS, A_SPECIAL, SP_DYNO, { 1, 4, 10 } },
    { "SAME DAY DELIVERY", "PARCELS DELIVERED", SPECIALS, A_SPECIAL, SP_COURIER, { 1, 5, 15 } },
    { "BARN FIND", "FORGOTTEN VEHICLES FOUND", SPECIALS, A_SPECIAL, SP_BARN, { 1, 3 } },
    { "HAIR'S BREADTH", "NEAR MISS HUNTS WON", SPECIALS, A_SPECIAL, SP_NEEDLE, { 1, 4, 10 } },
    { "LAST CAR ROLLING", "DEMOLITION DERBIES WON", SPECIALS, A_SPECIAL, SP_DERBY, { 1, 5, 15, 40 } },
    { "BOWL REGULAR", "DIFFERENT DERBIES WON AT THE RUST BOWL", SPECIALS, A_BOWL, 0, { 4, 8, 16, 32 } },
    { "AGAINST THE CLOCK", "RACES WITH A MEDAL TIME", RACING, A_MEDALS, MEDAL_BRONZE, { 5, 40, 120, ALL } },
    { "GOLD STANDARD", "RACES WITH A GOLD MEDAL TIME", RACING, A_MEDALS, MEDAL_GOLD, { 1, 15, 60, ALL } },
    { "TROPHY CABINET", "DIFFERENT CUPS WON AT THE STREET CUP", SPECIALS, A_CUPS, 0, { 3, 8, 16, 24 } },
};
#define NUM_AWARDS (int)(sizeof LIST / sizeof *LIST)
_Static_assert(sizeof LIST / sizeof *LIST <= (sizeof me.awards + sizeof me.awards2) * 2, "no room for more in the save");
static const int PAYS[4] = { 500, 2000, 6000, 20000 }; static const uint8_t REP_[4] = { 2, 4, 7, 12 };

static bool sponsored(int e) { return (e >= TRACK_EVENT && e < TRACK_EVENT + SETS * SET_SPONSORS) || (e >= HILL_SPONSOR && e < AIR_SPONSOR + SETS * SET_SPONSORS) || (e >= RALLY_EVENT && e < RALLY_EVENT + SETS * SET_SPONSORS); }
static int low_part(const ride_t *r) { int low = MAX_LEVEL; for (int k = 0; k < NUM_PARTS; k++) if (r->part[k] < low) low = r->part[k]; return low; }

/* how far the player is, and how many there are in all */
static int have(const award_t *a, int *all)
{
    int n = 0, of = 0;
    switch (a->kind) {
    case A_OWN: case A_OWN_TIER: case A_OWN_CLASS: case A_FLEET:
        for (int v = 0; v < NUM_VEHICLES; v++) {
            if ((a->kind == A_OWN_TIER && VEHICLES[v].tier != a->arg) || (a->kind == A_OWN_CLASS && vehicle_class(v) != a->arg)) continue;
            of++; n += me.ride[v].own && (a->kind != A_FLEET || low_part(&me.ride[v]) >= a->arg);
        }
        break;
    case A_MAKES: for (int m = 0; m < NUM_MAKES; m++) { bool every = true, any = false; for (int v = 0; v < NUM_VEHICLES; v++) if (VEHICLES[v].make == m) { any = true; every &= me.ride[v].own; } of += any; n += any && every; } break;
    case A_PLUS: for (int v = 0; v < NUM_VEHICLES; v++) if (me.ride[v].own) { const int g = ride_grade(v, &me.ride[v]); n += g == GRADE(TIER_A, 1) || g == GRADE(TIER_S, 1) || (v == V_TENSHI && g == GRADE(TIER_B, 1)); } break;
    case A_ONE: for (int v = 0; v < NUM_VEHICLES; v++) if (me.ride[v].own && low_part(&me.ride[v]) > n) n = low_part(&me.ride[v]); break;
    case A_LOOKS: for (int v = 0; v < NUM_VEHICLES; v++) if (me.ride[v].own && score_looks(&me.ride[v]) > n) n = score_looks(&me.ride[v]); break;
    case A_LOOKERS: for (int v = 0; v < NUM_VEHICLES; v++) n += me.ride[v].own && score_looks(&me.ride[v]) >= a->arg; break;
    case A_STEREO: for (int v = 0; v < NUM_VEHICLES; v++) n += me.ride[v].own && me.ride[v].stereo; break;
    case A_KITS: for (int v = 0; v < NUM_VEHICLES; v++) n += me.ride[v].own && me.ride[v].kit; break;
    case A_PERF: for (int v = 0; v < NUM_VEHICLES; v++) if (me.ride[v].own) { const carspec_t s = ride_spec(v, &me.ride[v]); const int p = score_perf(&s); if (p > n) n = p; } break;
    case A_WON: case A_WON_TYPE: case A_WON_SPONSOR: case A_WON_AT:
        for (int e = 0; e < NUM_EVENTS; e++) {
            if (e == DUEL || e == BOSS || !EVENTS[e].cls || (a->kind == A_WON_TYPE && EVENTS[e].type != a->arg) || (a->kind == A_WON_SPONSOR && !sponsored(e)) || (a->kind == A_WON_AT && race_venue(e) != a->arg)) continue;
            of++; n += me.place[e] == 1;
        }
        break;
    case A_SETS: { bool every[SETS + 1]; memset(every, true, sizeof every); of = SETS; for (int e = 0; e < NUM_EVENTS; e++) if (e != DUEL && e != BOSS && EVENTS[e].cls && me.place[e] != 1) every[race_set(EVENTS[e].cls, EVENTS[e].tier)] = false; for (int s = 0; s < SETS; s++) n += every[s]; break; }
    case A_WINS: n = me.wins; break;
    case A_RACES: n = me.races; break;
    case A_TALLY: n = me.tally[a->arg]; break;
    case A_BOSSES: n = me.story.chapter; break;
    case A_RANK: n = me.rank; break;
    case A_DRIFT_BEST: for (int e = 0; e < NUM_EVENTS; e++) if (EVENTS[e].type == RT_DRIFT && e != BOSS && me.best[e] > n) n = me.best[e]; break;
    case A_KM: n = me.metres / 1000; break;
    case A_DRIFTED: n = me.drifted / 1000; break;
    case A_FLAT_OUT: n = me.flat_out / 60; break;
    case A_CASH_FOUND: n = finds_cash() + finds_hill_cash(); of = NUM_CASH + NUM_HILL_CASH; break;
    case A_TIPS: n = finds_tips(); of = NUM_TIPS; break;
    case A_REP: n = me.rep; break;
    case A_MONEY: n = me.cash / 1000; break;
    case A_SPECIAL: n = me.special[a->arg]; break;
    case A_SPECIALS: for (int k = 0; k < SP_KINDS; k++) n += me.special[k]; break;
    case A_KINDS: for (int k = 0; k < SP_KINDS; k++) n += me.special[k] > 0; break;
    case A_BOWL: n = bowl_wins(); break;
    case A_MEDALS: for (int e = 0; e < NUM_EVENTS; e++) if (race_trial(e)) { of++; n += race_medal(e, me.best[e]) >= a->arg; } break;
    case A_CUPS: n = cup_wins(); break;
    case A_PINKS: n = me.pinks_won; break;
    case A_QUARTER: { static const short TO[4] = { 1400, 1200, 1050, 950 }; for (int k = 0; k < 4; k++) n += me.strip[4] && me.strip[4] < TO[k]; break; }
    case A_REACT: { static const short TO[3] = { 40, 25, 15 }; for (int k = 0; k < 3; k++) n += me.strip[0] && me.strip[0] < TO[k]; break; }
    }
    *all = of; return n;
}
static int step_at(const award_t *a, int s, int all) { return s > 3 || !a->at[s] ? 0 : a->at[s] == ALL ? all : a->at[s]; }
static uint8_t *kept(int k) { return k < 48 ? &me.awards[k >> 1] : &me.awards2[(k - 48) >> 1]; }
static bool got(int k, int s) { return *kept(k) >> ((k & 1) * 4 + s) & 1; }

/* the first step of one that is due, marked and paid; or -1. A step that is reached stays reached */
static int pay(int k)
{
    int all; const int n = have(&LIST[k], &all);
    for (int s = 0; s < 4; s++) { const int to = step_at(&LIST[k], s, all); if (to && n >= to && !got(k, s)) { *kept(k) |= 1 << ((k & 1) * 4 + s); me.cash += PAYS[s]; me.rep += REP_[s]; return s; } }
    return -1;
}

int awards_all(int *cash, int *rep)
{
    int n = 0; const int c = me.cash, r = me.rep;
    for (int k = 0; k < NUM_AWARDS; k++) while (pay(k) >= 0) n++;
    *cash = me.cash - c; *rep = me.rep - r; return n;
}

bool awards_step(char *note)
{
    static const char *const N[4] = { "I", "II", "III", "IV" }; static int k; if (++k >= NUM_AWARDS) k = 0;
    const int s = pay(k); if (s < 0) return false;
    sprintf(note, "%s %s: +$$%d, +%d REP", LIST[k].name, N[s], PAYS[s], REP_[s]); return true;
}

void awards_drive(const car_t *c, float dt, const float (*others)[2], int n)
{
    static float way, slid, fast, air, blue; static bool crashed, close[32]; const float v = c->speed > 0 ? c->speed : -c->speed;
    #define COUNT(x, add, to) x += (add); if (x >= 1) { const int whole = x; x -= whole; to += whole; }
    COUNT(way, v * dt, me.metres);
    if (v > 9 && fabsf(c->beta) > .2f && fabsf(c->beta) < 1.5f && c->air < .1f && c->wreck <= 0) { COUNT(slid, v * dt, me.drifted); }
    if (v > 200 / 3.6f) { COUNT(fast, dt, me.flat_out); }
    if (c->air > .12f && c->wreck <= 0) { COUNT(air, dt, me.tally[TALLY_AIR]); }
    if (c->nitro_on) { COUNT(blue, dt, me.tally[TALLY_NITROUS]); }
    if (c->wreck <= 0 && c->air < .1f && v * 3.6f > me.tally[TALLY_TOP]) me.tally[TALLY_TOP] = v * 3.6f;
    if (c->wreck > 0 && !crashed) me.tally[TALLY_CRASHES]++;
    crashed = c->wreck > 0;
    /* past somebody at more than 80 km/h, with less than a metre between them */
    for (int k = 0; k < n && k < 32; k++) {
        const float dx = others[k][0] - c->x, dz = others[k][1] - c->z, d = dx * dx + dz * dz, ahead = dx * sinf(c->h) + dz * cosf(c->h);
        if (d > 9 * 9) close[k] = false;
        else if (!close[k] && d < 2.9f * 2.9f && fabsf(ahead) < 2 && v > 80 / 3.6f && c->hit < .5f && c->wreck <= 0) { close[k] = true; me.tally[TALLY_NEAR]++; }
    }
}

/* ---------------------------------------------------------------- the page */
static int group, at, top;
static int nth(int g, int i) { for (int k = 0; k < NUM_AWARDS; k++) if (LIST[k].group == g && !i--) return k; return -1; }
static int members(int g) { int n = 0; for (int k = 0; k < NUM_AWARDS; k++) n += LIST[k].group == g; return n; }
void awards_open(void) { group = at = top = 0; }
#define ROWS 8
void awards_move(int dx, int dy)
{
    if (!dx && !dy) return;
    sound_play(SND_MOVE); if (dx) { group = (group + dx + GROUPS) % GROUPS; at = top = 0; }
    if (dy) { const int n = members(group); at = (at + dy + n) % n; if (at < top) top = at; if (at >= top + ROWS) top = at - ROWS + 1; }
}

void awards_draw(void)
{
    static const color_t PIP[4] = { { 205, 130, 74, 255 }, { 200, 210, 226, 255 }, { 255, 206, 70, 255 }, { 90, 220, 255, 255 } }, OFF = { 52, 60, 92, 255 }, GOLD = { 255, 206, 70, 255 };
    /* what is due but not paid yet counts as done, too: before a game goes on after an update, that can be a lot */
    int steps = 0, have_ = 0; char b[64], m[16]; bool done[NUM_AWARDS][4]; for (int k = 0; k < NUM_AWARDS; k++) { int all; const int now = have(&LIST[k], &all); for (int s = 0; s < 4; s++) if (LIST[k].at[s]) { steps++; have_ += done[k][s] = got(k, s) || now >= step_at(&LIST[k], s, all); } }
    hud_flat(); hud_box(12, 12, 308, 228, RGBA32(6, 8, 20, 225)); hud_box(12, 12, 308, 14, GOLD);
    hud_text(F_HEAD, S_GOLD, ALIGN_LEFT, 20, 32, "ACHIEVEMENTS"); sprintf(b, "%d OF %d", have_, steps); hud_text(F_SMALL, S_WHITE, ALIGN_RIGHT, 300, 30, b);
    sprintf(b, "<   %s   >", GROUP[group]); hud_text(F_SMALL, S_BLUE, ALIGN_CENTER, 160, 47, b); HOT_PRESS(80, 37, 160, 51, PRESS_LEFT); HOT_PRESS(160, 37, 240, 51, PRESS_RIGHT);
    const int n = members(group);
    for (int i = 0; i < ROWS && top + i < n; i++) {
        const int k = nth(group, top + i); const award_t *a = &LIST[k]; const bool on = top + i == at; const float y = 62 + i * 17; PC_ONLY(pc_hot(16, y - 9, 304, y + 8, HOT_DOWN, top + i, at, false);) int all, now = have(a, &all), next = 0, last = 0;
        for (int s = 3; s >= 0; s--) if (a->at[s]) { if (!last) last = step_at(a, s, all); if (!done[k][s]) next = step_at(a, s, all); }
        hud_flat(); hud_box(16, y - 9, 304, y + 6, on ? RGBA32(255, 206, 70, 60) : RGBA32(30, 36, 62, 150)); if (on) hud_box(16, y - 9, 18, y + 6, GOLD);
        for (int s = 0; s < 4; s++) if (a->at[s]) hud_box(246 + s * 14, y - 5, 256 + s * 14, y + 2, done[k][s] ? PIP[s] : OFF);
        hud_text(F_SMALL, on ? S_GOLD : next ? S_WHITE : S_GREEN, ALIGN_LEFT, 24, y + 1, a->name);
        if (next) sprintf(b, "%d/%d", now < next ? now : next, next); else sprintf(b, "%d", now > last ? now : last);
        hud_text(F_SMALL, next ? S_DIM : S_GREEN, ALIGN_RIGHT, 238, y + 1, b);
        if (on) {
            hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 20, 207, a->what); int s = 0; while (s < 4 && (!a->at[s] || done[k][s])) s++;
            if (s < 4) sprintf(b, "THE NEXT STEP PAYS %s AND %d REP", ui_money(m, PAYS[s]), REP_[s]); else strcpy(b, "ALL DONE");
            hud_text(F_SMALL, s < 4 ? S_BLUE : S_GREEN, ALIGN_LEFT, 20, 219, b);
        }
    }
    if (n > ROWS) { sprintf(b, "%d-%d OF %d", top + 1, top + ROWS < n ? top + ROWS : n, n); hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 300, 47, b); }
    hud_text(F_SMALL, S_DIM, ALIGN_RIGHT, 300, 219, "B: BACK");
}
