#ifndef SR_DERBY_H
#define SR_DERBY_H
/*
 * The demolition derby: eight vehicles of one class and tier in a ring, until one still runs. Each has health and armor
 * from what it is and what was done to it, hits take health from both sides, and who keeps out of trouble for too long is out.
 * Plain C with no N64 calls; tools/derbysim.c runs whole derbies on a PC. Car 0 is the player's, and is moved by the caller.
 */
#include "race.h"

#define DERBY_CARS 8
#define DERBY_WARN 20.0f        /* seconds without a hit until the referee calls a car, */
#define DERBY_LATE 30.0f        /* and until it is out */

/* what a vehicle brings into the ring: health in points, and the share of every hit that its armor takes */
typedef struct { float health, armor; } tough_t;
tough_t derby_tough(int veh, const carspec_t *s, int kit, int wide, float frame);     /* frame: how much was done to its suspension, 0 to 1 */

typedef struct {
    car_t *c; carspec_t own, now; int veh; carinput_t in;       /* now: as it runs with the damage it has */
    const char *name; tough_t t; float frame;
    float hp, front, rear, bent;        /* health left; how far each end is crushed, 0 to 1; how far it leans to its worse side, -1 to 1 */
    float quiet;                /* seconds since it last hit somebody, or was hit */
    float out; bool late;       /* when it was put out, 0 as long as it runs; by the referee */
    int place, last, kills; float dealt;        /* last: who hit it last, or -1 */
    /* its driver */
    int target; float think, back, stuck, chase, cross, turn; bool tail;
} derby_car_t;

typedef struct { float x, y, z, power; int a, b; } derby_hit_t;        /* b -1: a wall */
typedef struct {
    bool on; float mean;        /* 0 to 1: how hard the others go at the player */
    int left; unsigned seed;
    derby_car_t car[DERBY_CARS];
    derby_hit_t hit[6]; int hits;       /* this frame's, for the sparks and the noise */
    int fell[DERBY_CARS], nfell;        /* who was put out, in that order */
} derby_t;
extern derby_t derby;

/* fills in an event for a derby of this class and tier; hard as in event_t. The pay is up to the caller */
void derby_event(event_t *e, int cls, int tier, float hard);
/* race_begin and race_step call these for an event of type RT_DERBY */
void derby_begin(const event_t *e, car_t *player, const carspec_t *spec, unsigned seed);
void derby_step(float dt);
void derby_dress(int k, int kit, int wide, int suspension);     /* what a car wears counts, too: the player's before the start */
void derby_drive_player(carinput_t *in);        /* what the pedals do in the car as it is: nothing once it is out */
void derby_autopilot(carinput_t *in, float dt);         /* a rival's brain in the player's seat */
#endif
