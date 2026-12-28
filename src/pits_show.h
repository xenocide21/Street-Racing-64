#ifndef SR_PITS_SHOW_H
#define SR_PITS_SHOW_H
/* The endurance races as one sees and hears them: the crews, the car on its jack, the gauges for tires and fuel, and what the crew says. The rules are in pits.h. */
#include "pits.h"
#include "render.h"
void pits_cars(drawcar_t *cars, int n);         /* the first n are the racers: those at their boxes are lifted */
void pits_effects(float dt);                    /* puts the crews in their places, and makes the noise and the sparks */
int  pits_holos(holo_t *h);                     /* the way in and the box, when the player has to stop. Room for 3 */
bool pits_aim(float *x, float *z);              /* where the arrow points instead of along the track */
void pits_info(void);                           /* on the screen */
#endif
