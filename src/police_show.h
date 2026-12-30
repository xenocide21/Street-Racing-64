#ifndef SR_POLICE_SHOW_H
#define SR_POLICE_SHOW_H
/* What one sees and hears of the police (police.h), and what a chase brings or costs */
#include "police.h"
#include "render.h"
#include "traffic.h"

/* each frame, still: the world stands. Brings the police in when the player drives about alone, and takes them away otherwise */
void cops_step(car_t *car, const carspec_t *spec, bool still, float dt);
bool cops_chase(void);                  /* they are after the player: no shops and no races now */
bool cops_about(void);                  /* there is police where the player drives now */
int  cops_meet(meet_t *who);            /* for traffic_step; room for MAX_COPS */
int  cops_cars(drawcar_t *to);          /* the same */
void cops_effects(float dt);
void cops_sound(const car_t *car, float facing, bool quiet);           /* the siren */
const car_t *cops_engine(const car_t *car, float *far, int *veh);      /* one that is closer than far */
int  cops_holos(const car_t *car, holo_t *h);           /* the domes near by; room for 6 */
bool cops_hideout(const car_t *car, float *x, float *z);        /* the nearest one that works, for the arrow */
int  cops_obstacles(obstacle_t *to);    /* for race_step; room for MAX_COPS */
void cops_grid(const car_t *car);       /* a street race is about to start */
int  rovers_cars(drawcar_t *to, look_t *looks);         /* the others after a street race: police.h. looks: of racers 0 to 3 */
int  rovers_meet(meet_t *who);          /* for traffic_step; room for RACERS - 1 */
void cops_hud(void);                    /* the heat, and what is left of each police car */
typedef struct { char text[64]; float t; bool good; } scanner_t;
extern scanner_t scanner;               /* what it says, and how long that stays up */
#endif
