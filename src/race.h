#ifndef SR_RACE_H
#define SR_RACE_H
/*
 * Street races: the routes, the rivals and who is where. Plain C with no N64 calls;
 * tools/racesim.c runs it on a PC. Racer 0 is the player.
 */
#include "car.h"

#define RACERS     4
#define NUM_EVENTS 3
#define PATH_MAX_  640
#define PATH_STEP  4.0f         /* metres between points of a route */

typedef struct {
    const char *name, *rival[RACERS - 1];
    int n; signed char at[8][2];        /* the junctions where it starts, turns and ends */
    int prize; float level;             /* how good the rivals' cars are: 0 stock, 1 maxed */
} event_t;
extern const event_t EVENTS[NUM_EVENTS];

#define CHECKS 5
typedef struct { float at, x, z, h, half; } gate_t;       /* a line across the road; half its width */

typedef enum { RACE_OFF, RACE_GRID, RACE_ON, RACE_DONE } race_state_t;

typedef struct {
    car_t *c; const carspec_t *spec; carinput_t in;
    float at;                   /* metres along the route */
    float off;                  /* metres beside it, left is positive */
    float finish;               /* time over the line; 0 until then */
    float lane, dodge, stuck, back;
    int place;                  /* 1..4 */
} racer_t;

typedef struct {
    race_state_t state; int event;
    float clock;                /* below zero: the countdown */
    int n; float x[PATH_MAX_], z[PATH_MAX_], h[PATH_MAX_];      /* the route */
    float line, end;            /* start and finish, in metres along it */
    int nturn; struct { float at, x, z, in, out, half; } turn[8];     /* sharp corners, for the arrows */
    int ncheck, passed; gate_t check[CHECKS];                   /* checkpoints; the last is the finish */
    racer_t r[RACERS];
    bool wrong_way;
} race_t;
extern race_t race;

/* where to line up for an event, and facing which way */
void race_start_spot(int event, float *x, float *z, float *h);
void race_begin(int event, car_t *player, const carspec_t *spec);
void race_quit(void);
/* one frame: works out places and drives the rivals (the caller moves the player's car). Obstacles are other traffic. */
void race_step(float dt, const float (*obstacle)[2], int nobstacle);
/* what a rival would do in the player's seat: drives on after the finish, and tests */
void race_autopilot(carinput_t *in);
void race_point(float at, float *x, float *z, float *h);
/* a car between stock (0) and maxed (1) */
carspec_t spec_mix(float power, float grip, float brakes, float weight, float nitro);
#endif
