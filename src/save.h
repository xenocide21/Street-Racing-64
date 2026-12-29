#ifndef SR_SAVE_H
#define SR_SAVE_H
/* What the player owns and has done, kept in the cartridge's SRAM. */
#include <stdbool.h>
#include <stdint.h>
#include "garage.h"

#define MAX_EVENTS 368           /* room for the races of race.h */
#define MAX_RIDES  40            /* room for a garage that grows */

/* where the player is in the campaign; all zero at the start. See campaign.h */
typedef struct {
    uint8_t chapter, done;          /* 8: all won; the goals met, one bit each */
    uint8_t duels;                  /* won in this chapter */
    uint8_t deal, paid;             /* the event signed for and one more, 0 for none; it was won */
    uint8_t unseen, met;            /* the chapter's opening is still to be shown; the first one was */
    uint8_t deal_high;              /* the rest of the deal's number: there are more than 255 races now */
} campaign_t;

/* zero is how the game comes: full volume, km/h, the stick, normal difficulty, rivals race for money (skill counts from there: normal, hard, extreme, easy; see set_skill). The bits are placed so that mph is where it was as a whole byte */
typedef struct { uint8_t quiet_music, quiet_fx, : 2, no_police : 1, pinks : 1, skill : 2, dpad : 1, mph : 1; } settings_t;      /* the first two: steps of ten turned down */

static inline int set_skill(const settings_t *s) { return (s->skill + 1) & 3; }      /* the difficulty as race.h counts it, easy first */

typedef struct {
    uint32_t magic; uint16_t version, size; uint32_t turn;      /* the copy with the higher turn is the newer */
    int32_t cash, rep; uint16_t races, wins;
    uint8_t cur, radio; uint16_t rewards;                       /* which vehicle; the stereo is on; milestones paid out, one bit each */
    float rank;                                                 /* 0..100: how well races go, the newest counting most */
    ride_t ride[MAX_RIDES];
    float best[MAX_EVENTS]; uint8_t place[MAX_EVENTS];          /* best time (or drift score) and place in each race, 0 for never */
    uint8_t cash_found[8], tips_found[4];                       /* what was picked up in the city, one bit each */
    campaign_t story;
    settings_t set;
    uint8_t hill_cash[4];                                       /* the same, on the hillside */
    uint8_t awards[24];                                         /* which steps of the achievements were reached, see awards.h */
    uint32_t metres, drifted, flat_out, tally[6];               /* what the achievements count that nothing else does */
    uint8_t awards2[16];                                        /* the achievements after the first 48 */
    uint8_t special[16];                                        /* special events won, by kind: see contest.h */
    uint16_t strip[5];                                          /* the best of the quarter mile test: reaction, 0-60, 0-100, an eighth, a quarter; hundredths of a second, 0 for none */
    uint8_t pinks_won, pinks_lost;                              /* vehicles */
    uint8_t derby[8];                                           /* kept for the demolition derby */
    uint8_t cups[8];                                            /* the Street Cup, by class and tier: two bits a cup, see cup.h */
    uint8_t spare[68];                                          /* for later steps; zero */
    uint32_t sum;
} profile_t;
_Static_assert(sizeof(ride_t) == 72 && sizeof(profile_t) == 4972, "the save's layout changed: raise SAVE_VERSION");
extern profile_t me;
static inline float *best_of(int event) { return &me.best[event]; }
static inline uint8_t *place_of(int event) { return &me.place[event]; }

void save_detect(void);
bool save_load(void);       /* false: a new game */
void save_new(void);        /* a new game in memory; the settings stay. The old one is kept until the next save_store */
void save_quick(bool on);   /* Quickplay: `me` is somebody with nothing but stock vehicles, and nothing is saved, until it is off again */
bool save_store(void);      /* false: this cartridge has nowhere to save */
#endif
