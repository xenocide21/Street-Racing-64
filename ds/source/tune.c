#include <math.h>
#include <stdio.h>
#include "tune.h"

const char *const PROFILE_NAME[NUM_PROFILES] = { "AUTO", "STREET", "CIRCUIT", "SPRINT", "DRAG", "DRIFT", "CUSTOM" };
const char *const PROFILE_ABOUT[NUM_PROFILES] = { "SETS ITSELF UP FOR EACH RACE", "A BIT OF EVERYTHING", "GRIP: ABS AND TRACTION CONTROL", "LONG GEARS AND TOP SPEED", "LAUNCH AND SHORT GEARS", "SLIDES EASILY, NO HELPERS", "YOUR OWN SETTINGS" };

const setting_t SETTINGS[NUM_SETTINGS] = {
    [T_HEIGHT] = { "RIDE HEIGHT",  "LOWER: GRIP ON SMOOTH ROADS", "HIGHER: SOAKS UP BUMPS",     PART_SUSPENSION, 1, { -2, -4, -5 }, { 2, 4, 5 } },
    [T_CAMBER] = { "CAMBER",       "UPRIGHT: BRAKES AND PULLS",   "LEANING: CORNERS HARDER",    PART_SUSPENSION, 1, { 0, 0, 0 }, { 2, 4, 5 } },
    [T_CASTER] = { "CASTER",       "LESS: TURNS IN QUICKER",      "MORE: STEADY AT SPEED",      PART_SUSPENSION, 3, { 0, 0, -2 }, { 0, 0, 5 } },
    [T_SWAY]   = { "SWAY BARS",    "FRONT: SAFE, PUSHES WIDE",    "REAR: TURNS IN, SLIDES",     PART_SUSPENSION, 2, { 0, -3, -5 }, { 0, 3, 5 } },
    [T_STIFF]  = { "STIFFNESS",    "SOFT: CALM OVER CRESTS",      "STIFF: QUICK TO ANSWER",     PART_SUSPENSION, 3, { 0, 0, -5 }, { 0, 0, 5 } },
    [T_BIAS]   = { "BRAKE BIAS",   "REAR: NOSE TURNS IN",         "FRONT: STAYS STRAIGHT",      PART_BRAKES, 1, { -3, -4, -5 }, { 3, 4, 5 } },
    [T_ABS]    = { "ABS",          "OFF",                         "ON: STEER WHILE BRAKING",    PART_BRAKES, 2, { 0, 0, 0 }, { 0, 1, 1 } },
    [T_TC]     = { "TRACTION CTRL", "OFF: DRIFTS",                "ON: NO WHEELSPIN, NO DRIFTS", PART_BRAKES, 3, { 0, 0, 0 }, { 0, 0, 1 } },
    [T_TIMING] = { "TIMING",       "LATER: SAFE WITH BOOST",      "EARLIER: POWER, THEN KNOCK", PART_ENGINE, 1, { -2, -4, -5 }, { 2, 4, 5 } },
    [T_FUEL]   = { "FUEL MIX",     "LEANER",                      "RICHER: BOOST NEEDS IT",     PART_ENGINE, 2, { 0, -3, -5 }, { 0, 3, 5 } },
    [T_REVS]   = { "REV LIMIT",    "STANDARD",                    "HIGHER: HOLDS GEARS LONGER", PART_ENGINE, 3, { 0, 0, 0 }, { 0, 0, 5 } },
    [T_BOOST]  = { "BOOST",        "LESS: ANSWERS SOONER",        "MORE POWER, MORE LAG",       PART_TURBO, 1, { -2, -4, -5 }, { 2, 4, 5 } },
    [T_TURBO]  = { "TURBO SIZE",   "SMALL: EARLY PULL",           "LARGE: PULLS AT THE TOP",    PART_TURBO, 2, { 0, -3, -5 }, { 0, 3, 5 } },
    [T_FINAL]  = { "FINAL DRIVE",  "LONG: TOP SPEED",             "SHORT: PULLS AWAY HARDER",   PART_GEARBOX, 1, { -3, -4, -5 }, { 3, 4, 5 } },
    [T_SPREAD] = { "GEAR SPREAD",  "CLOSE TOGETHER",              "FAR APART",                  PART_GEARBOX, 2, { 0, -3, -5 }, { 0, 3, 5 } },
    #define G(n) { n " GEAR", "LONGER", "SHORTER", PART_GEARBOX, 3, { 0, 0, -4 }, { 0, 0, 4 } }
    [T_GEAR1] = G("1ST"), [T_GEAR1 + 1] = G("2ND"), [T_GEAR1 + 2] = G("3RD"), [T_GEAR1 + 3] = G("4TH"), [T_GEAR1 + 4] = G("5TH"), [T_GEAR6] = G("6TH"),
    #undef G
    [T_FLOW]   = { "FLOW",         "GENTLE, LASTS LONGER",        "HARD, GONE SOONER",          PART_NITROUS, 1, { -2, -4, -5 }, { 2, 4, 5 } },
    [T_HEAT]   = { "BOTTLE HEAT",  "COOL: A STRONGER HIT",        "HOT: REFILLS FASTER",        PART_NITROUS, 2, { 0, -3, -5 }, { 0, 3, 5 } },
};

static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

bool tune_open(const ride_t *r, int k, int *lo, int *hi)
{
    const setting_t *s = &SETTINGS[k]; int l = r->part[s->part];
    *lo = *hi = 0; if (l < s->from) return false;
    if (l > MAX_LEVEL) l = MAX_LEVEL;
    *lo = s->lo[l - 1]; *hi = s->hi[l - 1]; return true;
}

/* boost, 0..1.2: what the turbo part gives, and the dial on it */
static float boost_of(const ride_t *r, const tune_t *t) { int l = r->part[PART_TURBO]; return l ? l * .30f + t->at[T_BOOST] * .04f : 0; }
float tune_psi(const ride_t *r, const tune_t *t) { return boost_of(r, t) * 20; }

/* more boost wants richer fuel and less timing. Rounded, so that there is a best place to find on the dyno */
static void ideal(const ride_t *r, const tune_t *t, int *timing, int *fuel)
{
    float b = boost_of(r, t); *timing = roundf(4 - 6 * b); *fuel = roundf(-2 + 5 * b);
}

void tune_engine(const ride_t *r, const tune_t *t, int *timing, int *fuel) { ideal(r, t, timing, fuel); *timing = t->at[T_TIMING] - *timing; *fuel = t->at[T_FUEL] - *fuel; }

static float mixture(int timing, int fuel) { return 1 - (timing > 0 ? .012f : .0035f) * timing * timing - (fuel < 0 ? .006f : .003f) * fuel * fuel; }

/* for a vehicle with every part; with fewer, each goes as far as it can */
static const tune_t READY[NUM_PROFILES] = {
    #define SET(...) { .at = { __VA_ARGS__ } }
    [P_STREET]  = SET([T_HEIGHT] = 0,  [T_CAMBER] = 2, [T_CASTER] = 1, [T_ABS] = 1, [T_BOOST] = 2, [T_TURBO] = -2, [T_FINAL] = 1, [T_REVS] = 3),
    [P_CIRCUIT] = SET([T_HEIGHT] = -4, [T_CAMBER] = 5, [T_CASTER] = 1, [T_SWAY] = 1, [T_STIFF] = 2, [T_ABS] = 1, [T_TC] = 1, [T_BOOST] = 4, [T_TURBO] = -2, [T_FINAL] = 1, [T_REVS] = 5),
    [P_SPRINT]  = SET([T_HEIGHT] = -1, [T_CAMBER] = 3, [T_CASTER] = 2, [T_ABS] = 1, [T_TC] = 1, [T_BOOST] = 5, [T_FINAL] = -1, [T_REVS] = 5, [T_FLOW] = 2),
    [P_DRAG]    = SET([T_HEIGHT] = 1,  [T_CASTER] = 4, [T_STIFF] = -3, [T_TC] = 1, [T_ABS] = 1, [T_BOOST] = 5, [T_TURBO] = 2, [T_FINAL] = 3, [T_REVS] = 5, [T_FLOW] = 5, [T_HEAT] = -5),
    [P_DRIFT]   = SET([T_HEIGHT] = -2, [T_CAMBER] = 3, [T_SWAY] = 5, [T_STIFF] = 2, [T_BIAS] = -2, [T_BOOST] = 2, [T_TURBO] = -5, [T_FINAL] = 3, [T_REVS] = 5, [T_HEAT] = 3),
    #undef SET
};

void tune_profile(tune_t *t, int v, const ride_t *r, int profile)
{
    (void)v;
    if (profile == P_CUSTOM) for (int k = 0; k < NUM_SETTINGS; k++) t->at[k] = r->tune[k];
    else *t = READY[profile == P_AUTO ? P_STREET : profile];
    #define FIT(k) { int lo, hi; tune_open(r, k, &lo, &hi); t->at[k] = clampi(t->at[k], lo, hi); }
    for (int k = 0; k < NUM_SETTINGS; k++) FIT(k);
    if (profile != P_CUSTOM) { int a, b; ideal(r, t, &a, &b); t->at[T_TIMING] = a; t->at[T_FUEL] = b; FIT(T_TIMING); FIT(T_FUEL); }       /* these know their engine */
    #undef FIT
}

void tune_apply(carspec_t *s, int v, const ride_t *r, const tune_t *t)
{
    #define AT(k) ((float)t->at[k])
    int a, b; tune_t stock = { 0 };
    tune_engine(r, &stock, &a, &b); float was = mixture(a, b);
    tune_engine(r, t, &a, &b); s->torque *= mixture(a, b) / was;
    s->tilt = .03f * AT(T_TIMING);
    s->over = .012f * AT(T_REVS); s->redline *= 1 + s->over;
    if (r->part[PART_TURBO]) {
        s->turbo = .10f + .05f * r->part[PART_TURBO] + .012f * AT(T_BOOST) + .012f * AT(T_TURBO); s->spool = .52f + .012f * AT(T_BOOST) + .028f * AT(T_TURBO);
        s->torque *= 1 + .011f * AT(T_BOOST) * (.6f + .4f * VEHICLES[v].gain) + .008f * AT(T_TURBO);
    }
    s->final *= 1 + .028f * AT(T_FINAL);
    for (int g = 0; g < 6; g++) s->gear[g] = .012f * AT(T_SPREAD) * (2.5f - g) / 2.5f + .02f * AT(T_GEAR1 + g);
    s->low = -.2f * AT(T_HEIGHT); s->camber = .2f * AT(T_CAMBER); s->caster = .2f * AT(T_CASTER); s->firm = .2f * AT(T_STIFF);
    s->front = .005f * AT(T_SWAY); s->rear = -.006f * AT(T_SWAY);
    s->bias = .02f * AT(T_BIAS); s->abs = AT(T_ABS); s->tc = AT(T_TC);
    s->nitro *= 1 + .08f * AT(T_FLOW) - .012f * AT(T_HEAT); s->bottle = .10f * AT(T_FLOW); s->heat = .09f * AT(T_HEAT);
    #undef AT
}

carspec_t tuned_spec(int v, const ride_t *r, int suits)
{
    carspec_t s = ride_spec(v, r); tune_t t; int p = r->profile < NUM_PROFILES ? r->profile : P_AUTO;
    tune_profile(&t, v, r, p == P_AUTO ? suits : p); tune_apply(&s, v, r, &t); return s;
}

void tune_text(char *b, int k, int v, const carspec_t *base, const carspec_t *s, const ride_t *r)
{
    tune_t t = { 0 };
    switch (k) {
    case T_HEIGHT: sprintf(b, "%+d MM", v * 8); break;
    case T_CAMBER: sprintf(b, "%.1f DEG", -.5f - v * .6f); break;
    case T_CASTER: sprintf(b, "%.1f DEG", 4 + v * .6f); break;
    case T_SWAY:   if (v) sprintf(b, "%s +%d", v > 0 ? "REAR" : "FRONT", v > 0 ? v : -v); else sprintf(b, "EVEN"); break;
    case T_STIFF:  sprintf(b, "%d%%", 100 + v * 10); break;
    case T_BIAS:   sprintf(b, "%d%% FRONT", 64 + v * 2); break;
    case T_ABS: case T_TC: sprintf(b, v ? "ON" : "OFF"); break;
    case T_TIMING: sprintf(b, "%d DEG", 24 + v * 2); break;
    case T_FUEL:   sprintf(b, "%.1f:1", 12.9f - v * .3f); break;
    case T_REVS:   sprintf(b, "%d RPM", (int)(s->redline / 50 + .5f) * 50); break;
    case T_BOOST:  t.at[T_BOOST] = v; sprintf(b, "%.1f PSI", tune_psi(r, &t)); break;
    case T_TURBO:  sprintf(b, "%d MM", 58 + v * 3); break;
    case T_FINAL:  sprintf(b, "%.2f", base->final * (1 + .028f * v)); break;
    case T_SPREAD: if (v) sprintf(b, "%s %d", v > 0 ? "WIDE" : "CLOSE", v > 0 ? v : -v); else sprintf(b, "STANDARD"); break;
    case T_FLOW:   sprintf(b, "%d%%", 100 + v * 8); break;
    case T_HEAT:   sprintf(b, "%d PSI", 950 + v * 30); break;
    default: {      /* a gear: its ratio, and how fast it goes */
        int g = k - T_GEAR1 + 1; float ratio = car_ratio(s, g) / s->final; sprintf(b, "%.2f  %d KM/H", ratio, (int)(s->redline / 9.549f / car_ratio(s, g) * .31f * 3.6f)); }
    }
}

float ride_psi(int v, const ride_t *r, int suits)
{
    tune_t t; int p = r->profile < NUM_PROFILES ? r->profile : P_AUTO;
    tune_profile(&t, v, r, p == P_AUTO ? suits : p); return tune_psi(r, &t);
}
