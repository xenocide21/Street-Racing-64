#ifndef SR_DERBY_SHOW_H
#define SR_DERBY_SHOW_H
/* What the player sees and hears of a demolition derby; the derby itself is in derby.h */
#include "derby.h"
#include "hud.h"
#include "render.h"
void derby_dress_up(void);                      /* paints and kits for everybody, right after race_begin */
void derby_worn(drawcar_t *d, int k);           /* bends a car the way it was hit; the player's too */
int derby_cars(drawcar_t *to);                  /* the other seven */
void derby_effects(float dt);                   /* dust, smoke, fire, sparks and the crashes of the others */
void derby_info(void);                          /* on the screen while it is on, */
void derby_results(void);                       /* and the table afterwards */
#endif
