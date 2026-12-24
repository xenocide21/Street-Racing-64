#ifndef SR_SOUND_H
#define SR_SOUND_H
#include "car.h"
void sound_init(void);
void sound_car(const car_t *c, int vehicle, float throttle, bool paused);
enum { SND_COUNT, SND_GO, SND_CHECK, SND_MOVE, SND_NO, SND_BUY, SND_WIN, SND_LOSE, NUM_SND };
void sound_play(int which);
void sound_land(float v);                /* coming down after a leap, at v m/s */
void sound_turbo(float boost, float psi, float flow);    /* boost 0..1 of psi; flow 0: the throttle is shut and it blows off */
void sound_radio(float volume);         /* the car stereo; 0 is off */
void sound_rival(const car_t *rival, int vehicle, float dist, float side);      /* the nearest one's engine; NULL for none. side: +1 is right */
#endif
