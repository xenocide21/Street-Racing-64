#ifndef SR_PITS_H
#define SR_PITS_H
/*
 * The endurance races on the airport's speedway: tires that wear, tanks that run dry, and the pit lane in front of the stand.
 * Plain C with no N64 calls; tools/racesim.c runs it on a PC. What it looks and sounds like is in pits_show.c.
 */
#include "race.h"

/* the pit lane lies inside the straight in front of the stand and is driven toward +x, as the race is; tools/airport_plan.py has the same numbers */
#define PIT_IN    (-600.0f)     /* here it leaves the track, */
#define PIT_FROM  (-552.0f)     /* from here on the limit counts, */
#define PIT_TO    (-344.0f)     /* to here, */
#define PIT_OUT   (-300.0f)     /* and here it is back on the track */
#define PIT_LANE  (-314.0f)     /* z of its middle, */
#define PIT_BOXES (-322.0f)     /* and of the boxes */
#define PIT_EDGE  (-304.5f)     /* its side toward the track: the wall */
#define PIT_LIMIT 22.3f         /* 80 km/h */
#define PIT_TIRES 5.2f          /* seconds on the jack */
#define PIT_FILL  8.0f          /* seconds for an empty tank */
#define PIT_WORN  .30f          /* tread and fuel at which the crew calls the driver in */
#define PIT_LOW   .25f

typedef enum { PIT_RACING, PIT_CALLED, PIT_INLANE, PIT_BOX, PIT_LEAVING } pit_state_t;
typedef struct {
    float tread, fuel;          /* 0 to 1 */
    carspec_t now; const carspec_t *full;       /* what the car can do with these tires and this tank, and with fresh ones */
    pit_state_t state; float t;                 /* seconds the crew has been at it */
    bool tires; float need;     /* it gets a new set; and how full a rival wants its tank */
    int stops; float still;     /* how often it has stopped, and for how long in all */
    float lost;                 /* metres its stops have cost it */
    float lap_fuel, lap_tread;  /* what a lap takes, */
    float at_fuel, at_tread;    /* and what there was at the line */
    float work, turned;         /* how hard its engine and its tires work just now, 0 to 1 */
    float choice;               /* how far a rival dares to run its tires down */
    float idle;                 /* seconds a rival has been standing where it should not */
    bool asked;                 /* it has made up its mind about this lap */
    bool eager;                 /* the player lets go of the gas before it counts as the wish to leave */
} pit_car_t;
typedef struct { bool on, over; pit_car_t car[RACERS]; } pits_t;       /* over: the winner is home, so everybody stops at the line */
extern pits_t pits;

float pit_box_x(int k);                 /* the middle of a racer's box */
bool pit_in_lane(const car_t *c);       /* where the limit counts */
float pit_grip(float tread);            /* the share of its grip a tire has left */
int pits_laps_left(int k);              /* what is still to be driven, the lap under way included */
float pits_lasts(int k);                /* how many laps the tank or the tires last, whichever is less */

void pits_begin(void);                  /* after the grid is set up */
void pits_step(float dt);               /* wear, and the crews' work; once a frame, from race_step */
void pits_lap(int k);                   /* it came past the line */
/* A rival on its way in, at its box, or on its way out. False: it races. *fast is how fast it may go meanwhile */
bool pits_steer(int k, carinput_t *in, float *fast, float dt);
void pits_drive_player(carinput_t *in, bool gas);       /* the limiter, and the crew holding the car; gas: the pedal is down */
#endif
