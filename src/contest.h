#ifndef SR_CONTEST_H
#define SR_CONTEST_H
/* What the contests among the special events have that races do not: cones and the gates they make, a quarter mile measured piece by
   piece, and roads one can fall off. Plain C with no N64 calls; race.c calls it. */
#include "race.h"

/* the special events. Wins are saved by these numbers: only add at the end, 16 at most */
enum { SP_SHOWDOWN, SP_CUP, SP_SPEED, SP_STRIP, SP_CONES, SP_OUTRUN, SP_DOWNHILL, SP_RALLY, SP_SHOW, SP_DYNO, SP_COURIER, SP_BARN, SP_NEEDLE, SP_DERBY, SP_KINDS };
/* makes up EVENTS[SPECIAL] for those that are races, for somebody of this class and tier. False: it is not a race. Cups are made up below */
bool special_make(int kind, int cls, int tier, unsigned seed);

/* A tournament of the Street Cup, see cup.h: some of the usual races of a class and tier, one after the other, against the same three */
#define CUP_CUPS  3             /* for each class and tier, each longer and harder than the one before */
#define CUP_RACES 5             /* in the longest */
typedef struct { int cls, tier, cup, races; unsigned seed; short race[CUP_RACES]; const char *rival[RACERS - 1]; uint8_t veh[RACERS - 1]; } cup_plan_t;
void cup_plan(cup_plan_t *p, int cls, int tier, int cup, unsigned seed, unsigned open);        /* open: the venues that can be raced in, a bit each */
void cup_race(const cup_plan_t *p, int round);          /* makes up EVENTS[SPECIAL] for this one of its races, from 0 */

#define CONES 160
#define GATES 48
typedef struct { float x, y, z, vx, vy, vz, spin; bool down; } cone_t;
typedef struct {
    int ncone; cone_t cone[CONES];
    int ngate, next; struct { float at, off; } gate[GATES];         /* between two cones: how far along the route its middle is, and how far beside it */
    int hits, missed; float penalty, penalty_t; const char *why;    /* seconds added so far; since the last of them; what for */
    /* the quarter mile. All times from when the car moved off, but for react, which counts from the green light */
    bool launched, foul; float react, go, t60, t100, t8, t4, trap;  /* trap: m/s over the line */
    bool over; float over_t;                                        /* over the edge, and for how long */
} contest_t;
extern contest_t contest;

#define CONE_COSTS 1.0f         /* seconds for a cone, */
#define GATE_COSTS 2.0f         /* and for driving round a gate */
#define FOUL_COSTS 1.0f         /* and for going before it is green */
#define GATE_HALF  2.8f

void contest_begin(const event_t *e);               /* once the route is laid out and the cars stand on it */
void contest_step(const event_t *e, float dt);
bool contest_waits(void);                           /* the quarter mile: still at the line, revving */
void contest_launch(void);                          /* the player lets the clutch in */
float contest_lane(float at);                       /* how far beside the route the next gate is, for a computer at the wheel */
void contest_strip(const carspec_t *s, float *t60, float *t100, float *t8, float *t4, float *trap);      /* what a car can do without a mistake */
#endif
