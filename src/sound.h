#ifndef SR_SOUND_H
#define SR_SOUND_H
#include "car.h"
void sound_init(void);
void sound_car(const car_t *c, const carspec_t *s, float throttle, bool paused);
#endif
