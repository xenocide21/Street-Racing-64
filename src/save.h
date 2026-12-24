#ifndef SR_SAVE_H
#define SR_SAVE_H
/* What the player owns and has done, kept in the cartridge's SRAM. */
#include <stdbool.h>
#include <stdint.h>
#include "garage.h"

#define MAX_EVENTS 13            /* the city's, and the duel's unused place; the raceway's are kept apart */
#define MAX_RIDES  40            /* room for a garage that grows */

typedef struct {
    uint32_t magic; uint16_t version, size; uint32_t turn;      /* the copy with the higher turn is the newer */
    int32_t cash, rep; uint16_t races, wins;
    uint8_t cur, radio; uint16_t rewards;                       /* which vehicle; the stereo is on; milestones paid out, one bit each */
    float rank;                                                 /* 0..100: how well races go, the newest counting most */
    ride_t ride[MAX_RIDES];
    float best[16]; uint8_t place[16];          /* best time (or drift score) and place, 0 for never */
    float tbest[8]; uint8_t tplace[8];                          /* the same for the raceway */
    uint8_t cash_found[8], tips_found[4];                       /* what was picked up in the city, one bit each */
    uint8_t spare[52];                                          /* for later steps; zero */
    uint32_t sum;
} profile_t;
_Static_assert(sizeof(ride_t) == 48 && sizeof(profile_t) == 2140, "the save's layout changed: raise SAVE_VERSION");
extern profile_t me;
static inline float *best_of(int event) { return event < MAX_EVENTS ? &me.best[event] : &me.tbest[event - MAX_EVENTS]; }
static inline uint8_t *place_of(int event) { return event < MAX_EVENTS ? &me.place[event] : &me.tplace[event - MAX_EVENTS]; }

bool save_load(void);       /* false: a new game */
bool save_store(void);      /* false: this cartridge has nowhere to save */
#endif
