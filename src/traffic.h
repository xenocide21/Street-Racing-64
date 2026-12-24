#ifndef SR_TRAFFIC_H
#define SR_TRAFFIC_H
#include "render.h"
#define MAX_TRAFFIC 20
void traffic_init(int n);
void traffic_step(car_t *player, const carspec_t *spec, float dt);
int  traffic_draw(drawcar_t *out);
void traffic_positions(float (*xz)[2], int *n);
#endif
