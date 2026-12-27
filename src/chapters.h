#ifndef SR_CHAPTERS_H
#define SR_CHAPTERS_H
/* The campaign on paper: eight chapters, each with a crew, things to do and a boss. Plain C with no N64 calls;
 * src/campaign.c keeps the player's place in it. */
#include "race.h"

#define CHAPTERS 8
#define GOALS    6

typedef enum { GOAL_NONE, GOAL_WIN, GOAL_DUEL, GOAL_DEAL, GOAL_LEVELS, GOAL_ALL, GOAL_LOOKS, GOAL_PERF, GOAL_RANK, GOAL_STEREO, GOAL_OWN_HEAVY, GOAL_PLUS, GOAL_SPECIAL } goal_kind_t;
#define OF(type) (1 << (type))
#define OF_ANY   (OF(RT_SPRINT) | OF(RT_CIRCUIT) | OF(RT_DRAG) | OF(RT_DRIFT))
typedef struct { goal_kind_t kind; short n; const char *text; uint8_t types, cls, tier; } goal_t;     /* a win counts once for each race, of these types, this class (0: any) and at least this tier. GOAL_SPECIAL: types is the kind of special event and one more, 0 for any */

typedef struct {
    const char *title, *crew, *boss, *mate[2];      /* the mates turn up in the traffic */
    const char *intro[3], *taunt, *outro[3];
    goal_t goal[GOALS];
    uint8_t cls, tier;                              /* what the boss races against: a class (0: any), and the lowest tier */
    race_type_t type; int n; signed char at[8][2]; int layout, laps; float hard; uint8_t pick;        /* the boss's race, and which vehicle of the tier */
    int cash, rep; uint8_t slip[2];                 /* for beating the boss: also a vehicle, for a street and a heavy driver, or 0 */
    uint8_t looks;                                  /* what the sponsors want to see before they sign */
} chapter_t;
extern const chapter_t CHAPTER[CHAPTERS];

/* makes up EVENTS[BOSS]: this chapter's boss against somebody of this class and tier. Again: the chapter was won before */
void race_boss(int chapter, int cls, int tier, bool again);
/* where the boss waits in the city */
void boss_spot(int chapter, float *x, float *z, float *h);
/* what a signed sponsor pays for a win, for the k-th race of the four: this many times the prize, in tenths */
extern const uint8_t DEAL_PAYS[SET_SPONSORS];
#endif
