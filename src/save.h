#ifndef SR_SAVE_H
#define SR_SAVE_H
/* What the player owns and has done, kept in the cartridge's SRAM. */
#include <stdbool.h>
#include <stdint.h>
#include "car.h"

enum { PART_ENGINE, PART_TURBO, PART_TYRES, PART_BRAKES, PART_WEIGHT, PART_NITROUS, NUM_PARTS };
#define MAX_LEVEL 3
#define MAX_EVENTS 16

typedef struct {
    uint32_t magic; uint16_t version, size; uint32_t turn;      /* the copy with the higher turn is the newer */
    int32_t cash, rep; uint16_t races, wins;
    uint8_t part[8], paint, pad[3];
    float best[MAX_EVENTS]; uint8_t place[MAX_EVENTS];          /* best time and place, 0 for never */
    uint8_t spare[152];                                         /* for later steps; zero */
    uint32_t sum;
} profile_t;
_Static_assert(sizeof(profile_t) == 272, "the save's layout changed: raise SAVE_VERSION");
extern profile_t me;

bool save_load(void);       /* false: a new game */
bool save_store(void);      /* false: this cartridge has nowhere to save */
#endif
