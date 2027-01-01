#ifndef SR_TUNE_H
#define SR_TUNE_H
/* Setting a vehicle up: what can be adjusted with which parts, the ready-made profiles, and what each setting does to
   the driving model. Plain C with no N64 calls. */
#include "garage.h"

/* saved: only add at the end */
enum { T_HEIGHT, T_CAMBER, T_CASTER, T_SWAY, T_STIFF, T_BIAS, T_ABS, T_TC, T_TIMING, T_FUEL, T_REVS, T_BOOST, T_TURBO, T_FINAL, T_SPREAD, T_GEAR1, T_GEAR6 = T_GEAR1 + 5, T_FLOW, T_HEAT, NUM_SETTINGS };
_Static_assert(NUM_SETTINGS <= MAX_SETTINGS, "no room in the save");

/* AUTO picks the ready-made profile that suits the race; the rest are always that one */
enum { P_AUTO, P_STREET, P_CIRCUIT, P_SPRINT, P_DRAG, P_DRIFT, P_CUSTOM, NUM_PROFILES };
extern const char *const PROFILE_NAME[NUM_PROFILES];
extern const char *const PROFILE_ABOUT[NUM_PROFILES];

typedef struct {
    const char *name, *less, *more;     /* and what moving it down or up does */
    uint8_t part, from;                 /* which part opens it, and from which level */
    int8_t lo[MAX_LEVEL], hi[MAX_LEVEL];    /* how far it goes at each level */
} setting_t;
extern const setting_t SETTINGS[NUM_SETTINGS];

typedef struct { int8_t at[NUM_SETTINGS]; } tune_t;

bool tune_open(const ride_t *r, int setting, int *lo, int *hi);     /* false: the part for it is not fitted */
void tune_profile(tune_t *t, int vehicle, const ride_t *r, int profile);       /* the settings of a profile, within what the parts allow */
void tune_apply(carspec_t *s, int vehicle, const ride_t *r, const tune_t *t);
void tune_text(char *b, int setting, int value, const carspec_t *base, const carspec_t *tuned, const ride_t *r);       /* a value in its own unit; needs 24 bytes */
/* the vehicle as it drives: its parts and the profile chosen for it. `suits` is the profile AUTO stands for */
carspec_t tuned_spec(int vehicle, const ride_t *r, int suits);

/* the engine: how far timing and fuel are from where this much boost wants them; 0 is spot on */
void tune_engine(const ride_t *r, const tune_t *t, int *timing_off, int *fuel_off);
float tune_psi(const ride_t *r, const tune_t *t);
float ride_psi(int vehicle, const ride_t *r, int suits);       /* the most boost it makes with the profile it runs; 0 without a turbo */
#endif
