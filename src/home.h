#ifndef SR_HOME_H
#define SR_HOME_H
/* The player's garage: every vehicle they own, parked in one hall. */
#include "render.h"
#include "save.h"

void home_open(void);
int home_vehicle(void);         /* the one that is looked at */
bool home_step(joypad_buttons_t press, int dx, int dy, float dt);      /* true: the player leaves, in me.cur */
int  home_cars(drawcar_t *cars);        /* all of them; the one being looked at comes first */
void home_camera(float time, camera_t *cam);
void home_draw(void);
#endif
