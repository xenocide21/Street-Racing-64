#ifndef SR_SAVE_H
#define SR_SAVE_H
/* What the player owns and has done, kept in the cartridge's SRAM. */
#include <stdbool.h>
#include <stdint.h>
#include "garage.h"

#define MAX_EVENTS 16
#define MAX_RIDES  12

typedef struct {
    uint32_t magic; uint16_t version, size; uint32_t turn;      /* the copy with the higher turn is the newer */
    int32_t cash, rep; uint16_t races, wins;
    uint8_t cur, radio; uint16_t rewards;                       /* which vehicle; the stereo is on; milestones paid out, one bit each */
    float rank;                                                 /* 0..100: how well races go, the newest counting most */
    ride_t ride[MAX_RIDES];
    float best[MAX_EVENTS]; uint8_t place[MAX_EVENTS];          /* best time (or drift score) and place, 0 for never */
    uint8_t spare[76];                                          /* for later steps; zero */
    uint32_t sum;
} profile_t;
_Static_assert(sizeof(ride_t) == 24 && sizeof(profile_t) == 480, "the save's layout changed: raise SAVE_VERSION");
extern profile_t me;

bool save_load(void);       /* false: a new game */
bool save_store(void);      /* false: this cartridge has nowhere to save */
#endif
