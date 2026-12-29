#ifndef SR_TRAFFIC_H
#define SR_TRAFFIC_H
#include "render.h"
#include "race.h"
#define MAX_TRAFFIC 20
void traffic_init(int n, float clear);      /* none of them closer than this at first */
/* everybody else on the road, this console's player first. mine: driven here, so what it hits is worked out here;
   player: traffic keeps to where these are; siren: they pull over for it; racing: nobody waits at red lights */
typedef struct { car_t *c; const carspec_t *spec; bool mine, player, siren; } meet_t;
void traffic_more(int n);         /* the streets fill up again after a race, without taking anybody away who is there */
void traffic_step(const meet_t *who, int n, bool racing, float dt);
int  traffic_draw(drawcar_t *out);
/* a rival who drives about in the traffic until challenged; veh -1 for none */
void traffic_rival(int veh, const look_t *look);
bool traffic_find_rival(float *x, float *z);
void traffic_positions(float (*xz)[2], int *n);
void traffic_obstacles(obstacle_t *o, int *n);          /* the same cars, for race_step. Room for MAX_TRAFFIC */
void traffic_hide(bool on);     /* out of this console's way for a while: neither seen nor hit */

/* Shared over NetCart. One console runs the traffic and sends it; the others move it on along the same streets in between.
   Car 0, the rival, is each console's own and not part of this. */
typedef struct { uint8_t bits, veh, look, v; union { struct { uint8_t cell, dir; uint16_t t; } rail; struct { int16_t x, z, h, vx, vz, r; } loose; }; } pk_traffic_t;
void traffic_runs(bool here);           /* here: this console decides, as it always does without others */
bool traffic_ran(void);                 /* there are cars about that this console could take over */
int  traffic_pack(pk_traffic_t *out);   /* room for MAX_TRAFFIC; car k is out[k - 1] */
void traffic_unpack(const pk_traffic_t *in, int n, float late);
int  traffic_hits(pk_traffic_t *out, uint8_t *which);          /* cars that this console's player just hit, for the console that runs them. Room for 4 */
void traffic_take_hit(int k, const pk_traffic_t *in);
bool traffic_rival_car(car_t *c, int *veh);     /* the rival, as others see it */
#endif
