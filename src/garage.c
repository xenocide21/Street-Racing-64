#include "garage.h"

/* The ladder: the first car with every part is about as quick as an intermediate one with none, and so on up. */
const vehicle_t VEHICLES[NUM_VEHICLES] = {
    /*                 make        model         kind          class          price  rep   gain    mass  torque redline final  mu     brake  drag   nitro shift  stiff */
    [V_TENSHI]     = { "KAZE",     "TENSHI",     "COUPE",      CLASS_STREET,     0,   0, 1.00f, { "", 1180, 182, 7200, 4.30f, 1.16f, 0.98f, 0.44f, 2300, .17f, 1.0f } },
    [V_NORDEN]     = { "NORDEN",   "S4",         "SEDAN",      CLASS_STREET,  4500,   0, 0.95f, { "", 1330, 225, 6900, 4.10f, 1.20f, 1.02f, 0.45f, 2500, .17f, 1.1f } },
    [V_ESTATE]     = { "NORDEN",   "S4 ESTATE",  "WAGON",      CLASS_STREET,  6000,  20, 0.95f, { "", 1420, 262, 6800, 4.05f, 1.21f, 1.04f, 0.46f, 2700, .16f, 1.1f } },
    [V_RANCHER]    = { "BRANNOCK", "RANCHER",    "LIGHT TRUCK", CLASS_STREET, 7500,  30, 0.95f, { "", 1480, 300, 6000, 3.90f, 1.17f, 0.98f, 0.55f, 3000, .18f, 0.9f } },
    [V_OUTLAW]     = { "BRANNOCK", "OUTLAW",     "FASTBACK",   CLASS_STREET, 16000,  90, 0.62f, { "", 1460, 430, 6400, 3.70f, 1.38f, 1.16f, 0.45f, 3900, .14f, 1.2f } },
    [V_RONIN]      = { "KAZE",     "RONIN",      "SPORTS CAR", CLASS_STREET, 34000, 220, 0.46f, { "", 1290, 430, 8200, 4.00f, 1.66f, 1.40f, 0.38f, 4600, .09f, 1.8f } },
    [V_TERRANE]    = { "ORYX",     "TERRANE",    "SUV",        CLASS_HEAVY,   9000,  15, 0.90f, { "", 1950, 370, 6000, 3.95f, 1.12f, 0.96f, 0.62f, 3900, .18f, 0.8f } },
    [V_HAULMASTER] = { "BRANNOCK", "HAULMASTER", "MEDIUM TRUCK", CLASS_HEAVY, 15000, 80, 0.75f, { "", 2650, 640, 5000, 3.90f, 1.14f, 0.96f, 0.80f, 6200, .20f, 0.8f } },
    [V_PARCEL]     = { "HALCYON",  "PARCEL",     "VAN",        CLASS_HEAVY,   5000,   0, 1.05f, { "", 1640, 262, 6200, 4.20f, 1.10f, 0.94f, 0.66f, 3200, .18f, 0.8f } },
    [V_WASP]       = { "WASP",     "T3",         "THREE-WHEELER", CLASS_HEAVY, 19000, 130, 0.60f, { "", 720, 158, 9200, 4.60f, 1.36f, 1.12f, 0.40f, 1900, .10f, 1.8f } },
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

carspec_t ride_spec(int v, const ride_t *r)
{
    const float k = 1.0f / MAX_LEVEL; const uint8_t *l = r->part;
    carspec_t s = spec_tune(&VEHICLES[v].spec, VEHICLES[v].gain, (l[PART_ENGINE] * .55f + l[PART_TURBO] * .45f) * k, l[PART_TYRES] * k, l[PART_BRAKES] * k, l[PART_WEIGHT] * k, l[PART_NITROUS] * k, l[PART_GEARBOX] * k, l[PART_SUSPENSION] * k);
    s.mu *= 1 + 0.015f * r->wide; s.torque *= 1 + 0.02f * l[PART_GEARBOX] * k;
    return s;
}

carspec_t level_spec(int v, float l, float bias)
{
    #define LIM(x) ((x) < 0 ? 0 : (x) > 1 ? 1 : (x))
    return spec_tune(&VEHICLES[v].spec, VEHICLES[v].gain, LIM(l - bias), LIM(l + bias), l, l, l, l, l);
}

int score_perf(const carspec_t *s)
{
    const carspec_t *b = &CAR_TUNES[TUNE_STOCK];
    return 100 * (.5f * (s->torque * s->redline / s->mass) / (b->torque * b->redline / b->mass) + .32f * s->mu / b->mu + .18f * s->brake / b->brake) + .5f;
}

int score_looks(const ride_t *r)
{
    static const uint8_t KIT[] = { 0, 15, 34 }, WING[] = { 0, 7, 16 }, STEREO[] = { 0, 5, 10, 16 };
    return KIT[r->kit % 3] + WING[r->wing % 3] + 7 * (r->scoop > 0) + 7 * r->wide + 6 * (r->rims > 0) + 5 * (r->tint > 0) + 14 * (r->neon > 0) + 10 * (r->decal > 0) + 9 * r->finish + STEREO[r->stereo & 3];
}
