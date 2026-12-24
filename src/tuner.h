#ifndef SR_TUNER_H
#define SR_TUNER_H
/* DIALED IN: the menus that set a vehicle up, and the dyno. src/tune.c has what the settings do. */
#include <libdragon.h>
#include "render.h"

void tuner_open(void);
bool tuner_step(joypad_buttons_t press, bool nitrous, int dx, int dy, float dt);        /* true: the player leaves */
void tuner_draw(void);

bool dyno_on(void);             /* a run is under way: the engine is heard */
float dyno_revs(void);
bool dyno_gas(void);            /* the throttle is open */
void dyno_smoke(const car_t *car, float dt);
void dyno_pose(drawcar_t *d, float time);       /* the vehicle on the rollers, wheels turning */
void dyno_camera(const car_t *car, float time, camera_t *cam);
#endif
