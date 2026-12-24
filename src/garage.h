#ifndef SR_GARAGE_H
#define SR_GARAGE_H
/* The vehicles, what a player's parts and looks do to one, and its scores. Plain C with no N64 calls. */
#include <stdint.h>
#include "car.h"

enum { V_TENSHI, V_NORDEN, V_ESTATE, V_RANCHER, V_OUTLAW, V_RONIN, V_TERRANE, V_HAULMASTER, V_PARCEL, V_WASP, NUM_VEHICLES };      /* the order of tools/gen_car.py */
enum { CLASS_STREET = 1, CLASS_HEAVY = 2, CLASS_ANY = 3 };

enum { PART_ENGINE, PART_TURBO, PART_TYRES, PART_BRAKES, PART_WEIGHT, PART_NITROUS, PART_GEARBOX, PART_SUSPENSION, NUM_PARTS };      /* saved: only add at the end */
#define MAX_LEVEL 3
#define MAX_SETTINGS 23          /* room for what src/tune.h lists */

/* one vehicle a player may own, as it is kept in the save */
typedef struct {
    uint8_t own, part[8];
    uint8_t paint, finish, decal, decal_col, kit, wing, scoop, wide, rims, tint, neon, stereo;
    uint8_t spare[3];
    uint8_t profile; int8_t tune[MAX_SETTINGS];     /* which profile it runs, and the player's own settings */
} ride_t;

typedef struct {
    const char *make, *model, *kind; uint8_t cls; int price, rep;       /* rep: how much it takes before the dealer sells it to you */
    float gain;                 /* how much parts help: the better the car, the less there is left to find */
    carspec_t spec;
} vehicle_t;
extern const vehicle_t VEHICLES[NUM_VEHICLES];

carspec_t spec_tune(const carspec_t *base, float gain, float power, float grip, float brakes, float weight, float nitro, float gearbox, float suspension);     /* each 0..1 */
carspec_t ride_spec(int vehicle, const ride_t *r);
carspec_t level_spec(int vehicle, float level, float bias);        /* a rival's: parts from 0 to 1, power traded for grip by the bias */
int score_perf(const carspec_t *s);         /* the first car straight from the shop is 100 */
int score_looks(const ride_t *r);
#endif
