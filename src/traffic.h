#ifndef SR_TRAFFIC_H
#define SR_TRAFFIC_H
#include "render.h"
#define MAX_TRAFFIC 20
void traffic_init(int n, float clear);      /* none of them closer than this at first */
void traffic_step(car_t *const *cars, const carspec_t *const *specs, int n, float dt);     /* the player and the racers; the player first */
int  traffic_draw(drawcar_t *out);
/* a rival who drives about in the traffic until challenged; veh -1 for none */
void traffic_rival(int veh, const look_t *look);
bool traffic_find_rival(float *x, float *z);
void traffic_positions(float (*xz)[2], int *n);
#endif
