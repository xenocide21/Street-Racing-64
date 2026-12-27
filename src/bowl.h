#ifndef SR_BOWL_H
#define SR_BOWL_H
/* The Rust Bowl's gate in the city: the derbies one can enter there at any time, four for each class and tier, each harder than the one before. */
#include "race.h"
#define BOWL_DERBIES 4
#define BOWL_X (-71.75f)        /* where one stops in front of the gate: tools/gen_city.py prints it */
#define BOWL_Z 197.0f
enum { BOWL_NEVER, BOWL_RACED, BOWL_TOP, BOWL_WON };     /* the best so far in one of them; top: among the first three, which opens the next. Two bits each in the save */
int  bowl_best(int k);          /* of the vehicle's class and tier, as all of these */
int  bowl_won(void);            /* how many of the four */
bool bowl_open(int k);
int  bowl_wins(void);           /* of all classes and tiers, of 32 */
void bowl_event(int k);         /* makes it up in EVENTS[DUEL] */
void bowl_finish(int k, int place);     /* bookkeeping, and what comes on top of the prize: game.bonus */
void bowl_screen(void);         /* the list; game.pick is the line */
#endif
