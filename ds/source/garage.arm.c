#include <stddef.h>
#include "garage.h"
#include "car_sizes.h"

const char *const MAKE_NAME[NUM_MAKES] = { "KAZE", "NORDEN", "BRANNOCK", "ORYX", "HALCYON", "WASP", "HOSHU", "STRAUBEN", "ALBARO", "GALLUCCI" };
const char *const KIND_NAME[NUM_KINDS] = { "CARS", "LIGHT TRUCKS", "MEDIUM TRUCKS", "SUVS", "EXOTICS" };
int vehicle_class(int v) { return VEHICLES[v].kind == KIND_MEDIUM || VEHICLES[v].kind == KIND_SUV ? CLASS_HEAVY : CLASS_STREET; }

/* The ladder: a vehicle with every part is about as quick as one a tier up with none. S is hardly any quicker than A; it is there to be seen in. */
const vehicle_t VEHICLES[NUM_VEHICLES] = {
    /*                 make            model          body                 kind         tier      price  rep   gain   mass torque redline final mu     brake  drag  nitro  shift stiff */
    [V_TENSHI]     = { MAKE_KAZE,      "TENSHI",     "COUPE",             KIND_CAR,    TIER_C,      0,   0, 1.12f, { "", 1180,  182, 7200, 4.30f, 1.16f, 0.98f, 0.44f,  2300, 0.17f, 1.0f } },
    [V_NORDEN]     = { MAKE_NORDEN,    "N40",        "SEDAN",             KIND_CAR,    TIER_C,   4500,   0, 0.95f, { "", 1330,  225, 6900, 4.10f, 1.20f, 1.02f, 0.45f,  2500, 0.17f, 1.1f } },
    [V_ESTATE]     = { MAKE_NORDEN,    "N40 ESTATE", "WAGON",             KIND_CAR,    TIER_C,   6000,  20, 0.95f, { "", 1420,  262, 6800, 4.05f, 1.21f, 1.04f, 0.46f,  2700, 0.16f, 1.1f } },
    [V_RANCHER]    = { MAKE_BRANNOCK,  "RANCHER",    "PICKUP",            KIND_LIGHT,  TIER_C,   7500,  30, 0.95f, { "", 1480,  300, 6000, 3.90f, 1.17f, 0.98f, 0.55f,  3000, 0.18f, 0.9f } },
    [V_OUTLAW]     = { MAKE_BRANNOCK,  "OUTLAW",     "FASTBACK",          KIND_CAR,    TIER_B,  16000, 180, 0.62f, { "", 1460,  430, 6400, 3.70f, 1.38f, 1.16f, 0.45f,  3900, 0.14f, 1.2f } },
    [V_RONIN]      = { MAKE_KAZE,      "RONIN",      "SPORTS CAR",        KIND_CAR,    TIER_A,  34000, 640, 0.46f, { "", 1290,  430, 8200, 4.00f, 1.66f, 1.40f, 0.38f,  4600, 0.09f, 1.8f } },
    [V_TERRANE]    = { MAKE_ORYX,      "TERRANE",    "FAMILY SUV",        KIND_SUV,    TIER_C,   9000,  15, 0.90f, { "", 1950,  370, 6000, 3.95f, 1.12f, 0.96f, 0.62f,  3900, 0.18f, 0.8f } },
    [V_HAULMASTER] = { MAKE_BRANNOCK,  "HAULMASTER", "WORK TRUCK",        KIND_MEDIUM, TIER_B,  17000, 160, 0.66f, { "", 2650,  790, 5000, 3.90f, 1.25f, 1.05f, 0.8f,  6700, 0.18f, 0.9f } },
    [V_PARCEL]     = { MAKE_HALCYON,   "PARCEL",     "VAN",               KIND_MEDIUM, TIER_C,   5000,   0, 1.05f, { "", 1640,  262, 6200, 4.20f, 1.10f, 0.94f, 0.66f,  3200, 0.18f, 0.8f } },
    [V_WASP]       = { MAKE_WASP,      "T3",         "THREE-WHEELER",     KIND_EXOTIC, TIER_C,   9500,  40, 0.92f, { "",  720,  108, 9200, 4.60f, 1.22f, 1.02f, 0.4f,  1500, 0.12f, 1.6f } },
    [V_GRILLO]     = { MAKE_ALBARO,    "GRILLO",     "HOT HATCH",         KIND_CAR,    TIER_C,   5200,  10, 0.97f, { "",  980,  158, 7400, 4.45f, 1.20f, 1.01f, 0.45f,  2000, 0.16f, 1.2f } },
    [V_ARASHI]     = { MAKE_HOSHU,     "ARASHI",     "RALLY SEDAN",       KIND_CAR,    TIER_B,  18500, 200, 0.60f, { "", 1310,  372, 7000, 3.95f, 1.42f, 1.18f, 0.45f,  3600, 0.13f, 1.4f } },
    [V_N60]        = { MAKE_NORDEN,    "N60",        "SPORTS SEDAN",      KIND_CAR,    TIER_B,  21000, 220, 0.60f, { "", 1620,  500, 6700, 3.60f, 1.39f, 1.20f, 0.41f,  4300, 0.12f, 1.3f } },
    [V_VIGILANTE]  = { MAKE_BRANNOCK,  "VIGILANTE",  "MUSCLE CAR",        KIND_CAR,    TIER_A,  36000, 640, 0.46f, { "", 1640,  700, 6600, 3.55f, 1.60f, 1.36f, 0.42f,  5900, 0.1f, 1.6f } },
    [V_KOMET]      = { MAKE_STRAUBEN,  "KOMET",      "REAR-ENGINE COUPE", KIND_CAR,    TIER_A,  42000, 720, 0.45f, { "", 1340,  425, 8300, 3.95f, 1.68f, 1.44f, 0.37f,  4750, 0.08f, 1.8f } },
    [V_RAIJIN]     = { MAKE_KAZE,      "RAIJIN",     "SUPER COUPE",       KIND_CAR,    TIER_S, 260000,1480, 0.44f, { "", 1420,  505, 8200, 3.75f, 1.70f, 1.44f, 0.375f,  5200, 0.08f, 1.9f } },
    [V_TANUKI]     = { MAKE_HOSHU,     "TANUKI",     "MINI TRUCK",        KIND_LIGHT,  TIER_C,   4800,   0, 1.00f, { "", 1020,  162, 7300, 4.40f, 1.15f, 0.98f, 0.5f,  2050, 0.17f, 1.0f } },
    [V_RIDGEBACK]  = { MAKE_BRANNOCK,  "RIDGEBACK",  "FULL-SIZE PICKUP",  KIND_LIGHT,  TIER_B,  17500, 170, 0.64f, { "", 1980,  615, 5900, 3.75f, 1.33f, 1.12f, 0.56f,  5200, 0.16f, 1.0f } },
    [V_COPPERHEAD] = { MAKE_BRANNOCK,  "COPPERHEAD", "SPORT TRUCK",       KIND_LIGHT,  TIER_A,  38000, 640, 0.46f, { "", 1690,  740, 6300, 3.60f, 1.58f, 1.35f, 0.45f,  6100, 0.1f, 1.5f } },
    [V_SANDSTORM]  = { MAKE_ORYX,      "SANDSTORM",  "DESERT RACER",      KIND_LIGHT,  TIER_S, 230000,1400, 0.44f, { "", 1720,  790, 6400, 3.65f, 1.62f, 1.36f, 0.47f,  6400, 0.09f, 1.5f } },
    [V_KURIER]     = { MAKE_NORDEN,    "KURIER",     "SPORT VAN",         KIND_MEDIUM, TIER_A,  39000, 600, 0.46f, { "", 2100,  790, 6200, 3.60f, 1.50f, 1.28f, 0.52f,  7300, 0.11f, 1.4f } },
    [V_IRONSIDE]   = { MAKE_BRANNOCK,  "IRONSIDE",   "RACE TRUCK",        KIND_MEDIUM, TIER_S, 240000,1400, 0.44f, { "", 3000, 1330, 5400, 3.60f, 1.52f, 1.30f, 0.62f, 10700, 0.1f, 1.4f } },
    [V_YAMA]       = { MAKE_HOSHU,     "YAMA",       "CROSSOVER",         KIND_SUV,    TIER_B,  18000, 160, 0.64f, { "", 1690,  500, 6200, 3.80f, 1.27f, 1.08f, 0.52f,  4500, 0.15f, 1.0f } },
    [V_SIDEWINDER] = { MAKE_ORYX,      "SIDEWINDER", "OFF-ROADER",        KIND_SUV,    TIER_B,  19500, 190, 0.66f, { "", 1780,  545, 5900, 3.95f, 1.24f, 1.06f, 0.64f,  4900, 0.16f, 0.9f } },
    [V_GIPFEL]     = { MAKE_STRAUBEN,  "GIPFEL",     "SPORT SUV",         KIND_SUV,    TIER_A,  44000, 680, 0.45f, { "", 2080,  790, 6400, 3.55f, 1.52f, 1.32f, 0.48f,  7200, 0.1f, 1.5f } },
    [V_MASTINO]    = { MAKE_GALLUCCI,  "MASTINO",    "SUPER SUV",         KIND_SUV,    TIER_S, 320000,1560, 0.44f, { "", 2150,  860, 6700, 3.50f, 1.54f, 1.34f, 0.455f,  7600, 0.09f, 1.6f } },
    [V_FRECCIA]    = { MAKE_ALBARO,    "FRECCIA",    "MID-ENGINE COUPE",  KIND_EXOTIC, TIER_B,  22000, 220, 0.60f, { "", 1060,  288, 7600, 4.10f, 1.46f, 1.22f, 0.4f,  3000, 0.13f, 1.5f } },
    [V_TEMPESTA]   = { MAKE_GALLUCCI,  "TEMPESTA",   "SUPERCAR",          KIND_EXOTIC, TIER_A,  60000, 880, 0.44f, { "", 1360,  465, 8300, 3.90f, 1.69f, 1.44f, 0.365f,  4900, 0.08f, 1.9f } },
    [V_COMET]      = { MAKE_HALCYON,   "COMET GT",   "ENDURANCE RACER",   KIND_EXOTIC, TIER_A,  56000, 840, 0.45f, { "", 1240,  520, 7000, 3.65f, 1.67f, 1.41f, 0.36f,  4600, 0.09f, 1.8f } },
    [V_IMPERATORE] = { MAKE_GALLUCCI,  "IMPERATORE", "HYPERCAR",          KIND_EXOTIC, TIER_S, 750000,2000, 0.43f, { "", 1330,  490, 8600, 3.70f, 1.73f, 1.47f, 0.36f,  4950, 0.07f, 2.0f } },
};

const char *const VOICE_NAME[NUM_VOICES] = { "4-CYL", "BOXER", "ROTARY", "V8", "V6", "V12", "DIESEL", "V10", "V-TWIN" };
const uint8_t VOICE[NUM_VEHICLES] = {   /* the rest are fours */
    [V_ARASHI] = VOICE_BOXER, [V_TANUKI] = VOICE_BOXER, [V_YAMA] = VOICE_BOXER, [V_RONIN] = VOICE_ROTARY,
    [V_OUTLAW] = VOICE_V8, [V_VIGILANTE] = VOICE_V8, [V_RIDGEBACK] = VOICE_V8, [V_COPPERHEAD] = VOICE_V8, [V_SANDSTORM] = VOICE_V8, [V_COMET] = VOICE_V8, [V_GIPFEL] = VOICE_V8,
    [V_ESTATE] = VOICE_SIX, [V_N60] = VOICE_SIX, [V_KURIER] = VOICE_SIX, [V_KOMET] = VOICE_SIX, [V_RAIJIN] = VOICE_SIX, [V_RANCHER] = VOICE_SIX, [V_TERRANE] = VOICE_SIX, [V_SIDEWINDER] = VOICE_SIX,
    [V_TEMPESTA] = VOICE_TEN, [V_MASTINO] = VOICE_TWELVE, [V_IMPERATORE] = VOICE_TWELVE, [V_WASP] = VOICE_TWIN, [V_HAULMASTER] = VOICE_DIESEL, [V_IRONSIDE] = VOICE_DIESEL,
};

carspec_t spec_tune(const carspec_t *b, float gain, float power, float grip, float brakes, float weight, float nitro, float gearbox, float susp)
{
    const carspec_t *lo = &CAR_TUNES[TUNE_STOCK], *hi = &CAR_TUNES[TUNE_MAX];
    #define BY(f, t) (b->f * (1 + (hi->f / lo->f - 1) * (t) * gain))
    return (carspec_t){ .name = "", .mass = BY(mass, weight), .torque = BY(torque, power), .redline = BY(redline, power * .7f), .final = BY(final, power),
                        .mu = BY(mu, grip * .88f + susp * .12f), .brake = BY(brake, brakes), .drag = BY(drag, power), .nitro = BY(nitro, nitro),
                        .shift = BY(shift, gearbox), .stiff = BY(stiff, susp) };
    #undef BY
}

static const uint8_t DRIVE[NUM_VEHICLES] = {       /* the rest are rear-wheel drive */
    [V_TENSHI] = DRIVE_FRONT, [V_GRILLO] = DRIVE_FRONT, [V_PARCEL] = DRIVE_FRONT,
    [V_ESTATE] = DRIVE_ALL, [V_TERRANE] = DRIVE_ALL, [V_TANUKI] = DRIVE_ALL, [V_ARASHI] = DRIVE_ALL, [V_RIDGEBACK] = DRIVE_ALL, [V_YAMA] = DRIVE_ALL, [V_SIDEWINDER] = DRIVE_ALL,
    [V_GIPFEL] = DRIVE_ALL, [V_TEMPESTA] = DRIVE_ALL, [V_RAIJIN] = DRIVE_ALL, [V_SANDSTORM] = DRIVE_ALL, [V_MASTINO] = DRIVE_ALL,
};
int vehicle_drive(int v) { return DRIVE[v] ? DRIVE[v] : DRIVE_REAR; }
const char *drive_name(int d) { return d == DRIVE_FRONT ? "FWD" : d == DRIVE_ALL ? "AWD" : "RWD"; }

_Static_assert(sizeof CAR_SIZE / sizeof CAR_SIZE[0] == NUM_VEHICLES, "run tools/gen_car.py");
void spec_size(carspec_t *s, int v, int kit, int wide) { const float *z = CAR_SIZE[v][kit % 3], t = z[3] + .057f * wide; s->half = z[0] > t ? z[0] : t; s->nose = z[1]; s->tail = z[2]; s->pull = vehicle_drive(v) == DRIVE_FRONT ? 1 : vehicle_drive(v) == DRIVE_ALL ? AWD_PULL : 0; }

carspec_t ride_spec(int v, const ride_t *r)
{
    const float k = 1.0f / MAX_LEVEL; const uint8_t *l = r->part;
    carspec_t s = spec_tune(&VEHICLES[v].spec, VEHICLES[v].gain, (l[PART_ENGINE] * .55f + l[PART_TURBO] * .45f) * k, l[PART_TYRES] * k, l[PART_BRAKES] * k, l[PART_WEIGHT] * k, l[PART_NITROUS] * k, l[PART_GEARBOX] * k, l[PART_SUSPENSION] * k);
    s.mu *= 1 + 0.015f * r->wide; s.torque *= 1 + 0.02f * l[PART_GEARBOX] * k;
    spec_size(&s, v, r->kit, r->wide % 3);
    return s;
}

carspec_t level_spec(int v, float l, float bias)
{
    #define LIM(x) ((x) < 0 ? 0 : (x) > 1 ? 1 : (x))
    carspec_t s = spec_tune(&VEHICLES[v].spec, VEHICLES[v].gain, LIM(l - bias), LIM(l + bias), l, l, l, l, l); spec_size(&s, v, 0, 0); return s;
}

int score_perf(const carspec_t *s)
{
    const carspec_t *b = &CAR_TUNES[TUNE_STOCK];
    return 100 * (.5f * (s->torque * s->redline / s->mass) / (b->torque * b->redline / b->mass) + .32f * s->mu / b->mu + .18f * s->brake / b->brake) + .5f;
}

int tier_of(int v, const carspec_t *s, bool *plus)
{
    /* the scores that take a vehicle of tier C, B, A or S up a step each: to a plus, to the next tier, and to the plus of that. Heavy vehicles score lower */
    static const short UP[2][5][3] = { { { 0 }, { 125, 150, 999 }, { 170, 195, 222 }, { 244, 999, 999 }, { 256, 999, 999 } }, { { 0 }, { 112, 135, 999 }, { 155, 172, 193 }, { 218, 999, 999 }, { 220, 999, 999 } } };
    const int score = score_perf(s), own = VEHICLES[v].tier; const short *up = UP[vehicle_class(v) == CLASS_HEAVY][own];
    int steps = 0; while (steps < 3 && score >= (v == V_TENSHI && steps == 2 ? 200 : up[steps])) steps++;
    if (plus) *plus = steps & 1;
    return own + (steps >> 1);
}

int ride_tier(int v, const ride_t *r) { carspec_t s = ride_spec(v, r); return tier_of(v, &s, NULL); }
int ride_grade(int v, const ride_t *r) { carspec_t s = ride_spec(v, r); bool plus; const int t = tier_of(v, &s, &plus); return GRADE(t, plus); }
const char *grade_name(int g) { static const char *const NAME[] = { "", "", "C", "C+", "B", "B+", "A", "A+", "S", "S+" }; return NAME[g]; }
const char *ride_tier_name(int v, const ride_t *r) { return grade_name(ride_grade(v, r)); }

int score_looks(const ride_t *r)
{
    static const uint8_t KIT[] = { 0, 15, 34 }, WING[] = { 0, 7, 16, 8, 10, 18, 20, 23, 8, 12 }, STEREO[] = { 0, 5, 10, 16 }, HOOD[] = { 0, 5, 6, 7, 8, 10, 12 }, RIM[] = { 0, 5, 5, 6, 6, 7, 8, 9, 11 };
    const int kit = KIT[r->kit % 3] + 2 * (r->kit ? r->style % 5 : 0), parts = (r->front > 1) + (r->rear > 1) + (r->skirt > 1); int carbon = 0; for (int k = 0; k < 6; k++) carbon += r->carbon >> k & 1;
    return kit + (r->kit ? 2 : 5) * parts + WING[r->wing % 10] + 7 * (r->scoop > 0) + 7 * r->wide + 6 * (r->rims > 0) + 5 * (r->tint > 0) + 14 * (r->neon > 0) + 10 * (r->decal > 0) + 9 * r->finish + STEREO[r->stereo & 3]
        + HOOD[r->hood % 7] + RIM[r->rim % 9] + 5 * carbon + 5 * (r->roof > 0) + 3 * (r->mirror > 0) + 4 * (r->head > 0) + 4 * (r->head_col > 0) + 4 * (r->tail > 0) + 3 * (r->exhaust > 0) + 2 * (r->visor > 0) + 5 * (r->hydro & 3);
}
