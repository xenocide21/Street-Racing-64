#ifndef SR_GARAGE_H
#define SR_GARAGE_H
/* The vehicles, what a player's parts and looks do to one, and its scores. Plain C with no N64 calls. */
#include <stdbool.h>
#include <stdint.h>
#include "car.h"

enum { V_TENSHI, V_NORDEN, V_ESTATE, V_RANCHER, V_OUTLAW, V_RONIN, V_TERRANE, V_HAULMASTER, V_PARCEL, V_WASP,
       V_GRILLO, V_ARASHI, V_N60, V_VIGILANTE, V_KOMET, V_RAIJIN, V_TANUKI, V_RIDGEBACK, V_COPPERHEAD, V_SANDSTORM,
       V_KURIER, V_IRONSIDE, V_YAMA, V_SIDEWINDER, V_GIPFEL, V_MASTINO, V_FRECCIA, V_TEMPESTA, V_COMET, V_IMPERATORE,
       NUM_VEHICLES };          /* saved, and the order of tools/gen_car.py: only add at the end */
enum { MAKE_KAZE, MAKE_NORDEN, MAKE_BRANNOCK, MAKE_ORYX, MAKE_HALCYON, MAKE_WASP, MAKE_HOSHU, MAKE_STRAUBEN, MAKE_ALBARO, MAKE_GALLUCCI, NUM_MAKES };      /* the order of the badges in tools/gen_tex.py */
enum { KIND_CAR, KIND_LIGHT, KIND_MEDIUM, KIND_SUV, KIND_EXOTIC, NUM_KINDS };
enum { TIER_C = 1, TIER_B, TIER_A, TIER_S };
enum { CLASS_STREET = 1, CLASS_HEAVY = 2, CLASS_ANY = 3 };       /* who races whom: SUVs and medium trucks are heavy, the rest is street */

enum { PART_ENGINE, PART_TURBO, PART_TYRES, PART_BRAKES, PART_WEIGHT, PART_NITROUS, PART_GEARBOX, PART_SUSPENSION, NUM_PARTS };      /* saved: only add at the end */
#define MAX_LEVEL 3
#define MAX_SETTINGS 23          /* room for what src/tune.h lists */

/* one vehicle a player may own, as it is kept in the save */
typedef struct {
    uint8_t own, part[8];
    uint8_t paint, finish, decal, decal_col, kit, wing, scoop, wide, rims, tint, neon, stereo;
    uint8_t spare[3];
    uint8_t profile; int8_t tune[MAX_SETTINGS];     /* which profile it runs, and the player's own settings */
    /* since version 8 of the save. The same numbers as in look_t of render.h; 0 is always what it had before there was a choice */
    uint8_t style, front, rear, skirt, hood, carbon, trunk, roof, mirror, head, head_col, tail, exhaust, visor, rim;
    uint8_t hydro;              /* hydraulics: 0 to 3 */
    uint8_t spare2[8];
} ride_t;

typedef struct {
    uint8_t make; const char *model, *body; uint8_t kind, tier; int price, rep;       /* rep: how much it takes before the dealer sells it to you */
    float gain;                 /* how much parts help: the better the car, the less there is left to find */
    carspec_t spec;
} vehicle_t;
enum { VOICE_FOUR, VOICE_BOXER, VOICE_ROTARY, VOICE_V8, VOICE_SIX, VOICE_TWELVE, VOICE_DIESEL, VOICE_TEN, VOICE_TWIN, NUM_VOICES };     /* what an engine sounds like; the order of tools/gen_audio.py */
extern const uint8_t VOICE[NUM_VEHICLES];
extern const char *const VOICE_NAME[NUM_VOICES];
extern const vehicle_t VEHICLES[NUM_VEHICLES];
extern const char *const MAKE_NAME[NUM_MAKES], *const KIND_NAME[NUM_KINDS];
int vehicle_class(int v);
enum { DRIVE_REAR = 1, DRIVE_FRONT = 2, DRIVE_ALL = 4, DRIVE_ANY = 7 };          /* which wheels the engine turns; bits, so that an event can take several */
int vehicle_drive(int v);
const char *drive_name(int drive);          /* "RWD" */

carspec_t spec_tune(const carspec_t *base, float gain, float power, float grip, float brakes, float weight, float nitro, float gearbox, float suspension);     /* each 0..1 */
carspec_t ride_spec(int vehicle, const ride_t *r);
carspec_t level_spec(int vehicle, float level, float bias);        /* a rival's: parts from 0 to 1, power traded for grip by the bias */
void spec_size(carspec_t *s, int vehicle, int kit, int wide);       /* as big as the vehicle is with that kit and those wheels, and driven by its own */
int score_perf(const carspec_t *s);         /* the first car straight from the shop is 100 */
/* The tier it races in, and whether it has earned a plus there. Parts lift a vehicle one tier above its own: C, C+, B, and B, B+, A, A+.
 * Tiers A and S stay what they are and earn a plus. The TENSHI alone goes on to B+, for reasons nobody can explain. plus may be NULL. */
int tier_of(int vehicle, const carspec_t *s, bool *plus);
int ride_tier(int vehicle, const ride_t *r);
int ride_grade(int vehicle, const ride_t *r);       /* the same as one number: tier * 2, and 1 for a plus. B+ is GRADE(TIER_B, 1) */
#define GRADE(tier, plus) ((tier) * 2 + (plus))
const char *grade_name(int grade);
const char *ride_tier_name(int vehicle, const ride_t *r);           /* "B", "A+" */
int score_looks(const ride_t *r);
#endif
