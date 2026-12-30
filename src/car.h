#ifndef SR_CAR_H
#define SR_CAR_H
/*
 * The driving model. Plain C with no N64 calls, so tools/handling.c can test it on a PC.
 * Metres, seconds, kilograms. Heading 0 faces +z and grows to the left (toward +x).
 */
#include <stdbool.h>

typedef struct {
    const char *name;
    float mass;             /* kg */
    float torque;           /* peak, Nm */
    float redline;          /* rpm */
    float final;            /* final drive */
    float mu;               /* tyre grip */
    float brake;            /* braking, in g */
    float drag;             /* air drag, N per (m/s)^2 */
    float nitro;            /* extra force, N */
    float shift;            /* seconds a gear change takes */
    float stiff;            /* how little the body leans; 1 is stock */
    /* what a tuner changes; 0 is as it left the factory (src/tune.c) */
    float gear[6];          /* each ratio against the standard one: 0.05 is 5% shorter */
    float over;             /* the limiter raised: share of the red line above where the engine was made to stop */
    float tilt;             /* power moved up the revs (+) or down (-) */
    float turbo, spool;     /* share of the torque that waits for boost; share of the red line where it is all there */
    float front, rear;      /* cornering grip gained at each end */
    float low;              /* 1: slammed, -1: jacked up */
    float camber, caster;   /* 0..1 */
    float firm;             /* -1 soft .. 1 hard springs */
    float bias;             /* braking moved to the front (+) or the back (-), as a share */
    float abs, tc;          /* anti-lock brakes and traction control: 0 off, 1 on */
    float bottle, heat;     /* nitrous: how much faster it empties, and refills */
    float pull;             /* the share of the power that goes to the front wheels: 0 rear-wheel drive, 1 front, AWD_PULL all four */
    float half, nose, tail; /* its size: half the width, and how far it reaches forward and back from the middle; 0 is an ordinary car's */
} carspec_t;

#define AWD_PULL .42f
enum { TUNE_STOCK, TUNE_STREET, TUNE_MAX, NUM_TUNES };
extern const carspec_t CAR_TUNES[NUM_TUNES];

typedef struct { float steer, throttle, brake; bool handbrake, nitro, manual, up; } carinput_t;     /* steer: +1 is left; manual: up changes gear, once a press */

typedef struct { float y, gx, gz; int kind; bool banked; float room; } ground_t; /* the ground at a point: its height, how much it rises per metre toward +x and +z, and 0 road, 1 pavement, 2 grass, 3 dirt; whether it is a banked speedway, and how far up a car can go before its roof meets something, 0 for the sky */

typedef struct {
    float x, z, h;          /* position, heading */
    float vx, vz, r;        /* velocity, yaw rate */
    float y, vy;            /* the wheels' height, and how fast it changes */
    float air;              /* seconds since the wheels left the ground, 0 on it */
    float land;             /* how hard it just came down, m/s; whoever shows it clears it */
    float load;             /* 0..1.3: how heavily it sits on its tyres */
    float tpitch, troll;    /* how the ground under it tilts it */
    float pitch, roll;      /* the body on its springs */
    float vpitch, vroll;
    float steer;            /* front wheel angle */
    float spin_f, spin_r;   /* wheel rotation, rad */
    float rpm; int gear;    /* 0 is reverse */
    float shift;            /* seconds left in a gear change */
    float nitro;            /* 0..1 left */
    bool  nitro_on;
    float beta;             /* angle between nose and travel */
    float drift;            /* 0..1: the drift assist has hold of the car */
    float slip;             /* 0..1: how hard the rear tyres are sliding */
    float speed;            /* m/s along the ground */
    float drift_time, drift_score, drift_end;   /* the drift under way; seconds since the last one ended */
    bool lost;              /* a drift's points just went to a knock; whoever shows it clears it */
    float boost;            /* seconds left of the kick from a perfect launch or gear change */
    int   call; float call_t;   /* how the last manual change went (CALL_...), and seconds since */
    float hit;              /* strength of the last knock, decays */
    float hx, hz;           /* where it was */
    /* a heavy crash: nobody steers until it is over */
    float wreck, wreck_len; /* seconds of it left, and in all */
    float flip, flips;      /* how far the body has rolled over, rad, and how far it will */
    float from, turn;       /* its heading at the impact, and how far it spins round */
    float calm;             /* seconds until the next one can happen */
} car_t;

enum { CALL_NONE, CALL_PERFECT, CALL_EARLY, CALL_LATE };
#define LAUNCH_LO .58f       /* revs for a perfect launch, as a share of the red line */
#define LAUNCH_HI .76f
void car_call(car_t *c, int call);
float car_torque(const carspec_t *s, float rpm);     /* what the engine makes at full throttle, Nm */
float car_boost(const carspec_t *s, float rpm);      /* 0..1 of its boost */
float car_ratio(const carspec_t *s, int gear);

/* true if a disc at (x, z), at height y, touches something solid; gives the push-out normal and depth */
typedef bool (*car_collide_fn)(float x, float y, float z, float rad, float *nx, float *nz, float *depth);

void car_reset(car_t *c, float x, float z, float h);         /* on flat ground at height 0; the game uses place_car, in streets.h */
void car_tilt(const ground_t *g, float h, float *pitch, float *roll);     /* how a car facing h leans on that ground */
/* the steering of a D-pad, which only knows left, straight and right: `now` eases towards dir (-1, 0, 1), so a tap is a small correction */
float dpad_steer(float now, int dir, float dt);
void car_step(car_t *c, const carspec_t *s, const carinput_t *in, float grip, const ground_t *ground, car_collide_fn hit, float dt);
void car_impulse(car_t *c, const carspec_t *s, float px, float pz, float jx, float jz);    /* a shove at a world point */

void car_knock(car_t *c);   /* the car touched something: a drift's points are lost */

/* A heavy crash, when an impact changes the car's speed by dv (m/s) at once: it is thrown about for a couple of seconds and
   comes to rest on its wheels, turned by `turn`. car_step does the rest; collisions call it when they are hard enough. */
void car_wreck(car_t *c, float dv, float turn);
void car_wreck_by_car(car_t *c, float dv);
extern float car_gravity, car_tough;      /* 1; see extras.h */
#ifndef WRECK_CAR
#define WRECK_CAR  32.0f    /* what another car has to take off or add: about 185 km/h between two of a weight */
#endif
#define WRECK_WALL 32.0f    /* straight into a wall at 115 km/h; a car that comes in at less than 20 degrees scrapes along it instead */
#define WRECK_ANGLE .35f
/* where to draw a car that rolls over: moves its origin and gives the roll to add */
void car_flipped(const car_t *c, float *x, float *y, float *z, float *roll);

/* two bodies that touch: which way the first has to go, how far, and where they meet */
typedef struct { float x, z, h, half, nose, tail; } body_t;
body_t car_body(const car_t *c, const carspec_t *s);
bool car_touch(const body_t *a, const body_t *b, float *nx, float *nz, float *depth, float *px, float *pz);

/* two cars touching: pushes them apart and trades their momentum; returns how hard they met */
float car_bump(car_t *a, const carspec_t *sa, car_t *b, const carspec_t *sb);

#define CAR_HALF 0.92f      /* an ordinary car's size */
#define CAR_LONG 2.14f
/* How many thirtieths of a second a picture lasts: 1 on the console, about a half at 60 pictures a second (main.c). For what counts pictures instead of time */
extern float beat;
#endif
