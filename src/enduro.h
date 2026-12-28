#ifndef SR_ENDURO_H
#define SR_ENDURO_H
/* The speedway's own gate at the airport: the endurance races one can enter there at any time, a short one and a long one for each class and tier. The rules are in pits.h. */
#include "race.h"
#define ENDURO_X (-412.0f)      /* where one stops in front of the gate: PIT_GATE in tools/airport_plan.py */
#define ENDURO_Z (-200.0f)
int  enduro_event(int k);       /* the k-th of the vehicle's class and tier */
int  enduro_minutes(int k);     /* about how long it takes */
void enduro_screen(void);       /* the list; game.pick is the line */
#endif
