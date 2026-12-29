#ifndef SR_POLICE_H
#define SR_POLICE_H
/*
 * The police. Four patrol cars drive about all over the map while the player does. Speeding or hitting things where it can see that raises the heat,
 * and when that is full a chase begins. The heat stays full as long as anybody sees the player, runs down while nobody does, and
 * much faster in a hiding spot; when it has gone, the player got away. The longer it takes, the more cars come. They can be
 * knocked out: each has health and loses it to the player's car, and to the walls and the traffic the player leads it into.
 * The player's car takes no damage. Plain C with no N64 calls; tools/copsim.c runs whole chases on a PC.
 */
#include <stdbool.h>
#include <stdint.h>
#include "car.h"
#include "race.h"

#define MAX_COPS 5
#define PATROLS 4               /* so many drive about all the time, all over the map */
#define COP_BACK 12.0f          /* seconds until another takes the place of one that was knocked out: the time to get to a hiding spot */
#define COP_STOP 3.0f           /* so long next to a police car without getting away, and the player is caught */

typedef struct { short a, b; float along; } way_t;      /* on a street from junction a to b, or in a net of roads on road a, b 1 or -1 for the way along it */
typedef struct {
    bool on, out;               /* there; knocked out */
    bool answers;               /* on its way to a street race somebody has reported */
    bool called, rail;          /* takes part in the chase; too far away to be seen, so it only runs along its street */
    car_t c; carspec_t own, now; int veh; carinput_t in;    /* now: as it runs with the damage it has */
    float hp, health, front, rear;                          /* health left, and at first; how far each end is crushed, 0 to 1 */
    float gone;                 /* seconds since it was knocked out */
    bool sees, siren, chasing;  /* the player; its lights are on; it follows the player's trail */
    float look, lost;           /* seconds until it looks again; since it saw the player */
    /* its driver */
    way_t way, next; int at; float waits;       /* seconds behind somebody who stands; below 0: it drives round them */
    float back, stuck, wedged, touched, seen, side, daring, haste, block;      /* daring: how much faster than carefully it takes a bend, 0 is not. haste: 0 to 1, how much it has to catch up. block: how far to the side it goes to be in the player's way */
} cop_t;

typedef enum { POLICE_CALM, POLICE_CHASE } police_mode_t;
/* what the scanner says */
typedef enum { SCAN_NONE, SCAN_WARN, SCAN_CHASE, SCAN_BACKUP, SCAN_LOST, SCAN_FOUND, SCAN_DOWN, SCAN_AWAY, SCAN_CAUGHT, SCAN_RACE, SCAN_QUIET } scan_t;       /* race: a street race was reported; quiet: they did not find it */
typedef struct { float x, z, y; } spot_t;       /* y: how high above the ground */
typedef struct { float x, y, z, power; int k; } cop_hit_t;

typedef struct {
    police_mode_t mode;
    float heat;                 /* 0 to 1 */
    bool seen;                  /* somebody sees the player now */
    float time, hidden;         /* seconds of this chase; since anybody saw the player */
    float caught;               /* 0 to 1: stopped by a police car */
    int most, down;             /* how many cars take part by now; how many were knocked out */
    int spot;                   /* the hiding spot the player is in, or -1 */
    float rest;                 /* seconds for which they look the other way */
    float answer;               /* seconds for which they still look for a street race that was reported; 0: none was */
    scan_t scan;                /* news of this frame */
    cop_t cop[MAX_COPS];
    cop_hit_t hit[4]; int hits; /* this frame's knocks, for the sparks and the noise */
    unsigned seed;
} police_t;
extern police_t police;

#define MAX_SPOTS 24
#define SPOT_R 5.0f             /* how large they are */
#define SPOT_REST 90.0f         /* seconds until one that was used works again */
int police_spots(const spot_t **s);             /* the hiding spots of the area one is in */
float police_spot_rest(int k);                  /* seconds until this one works again, 0: it does */

void police_reset(void);        /* nobody there, nothing going on */
void police_area(void);         /* the player has come into another area: a chase goes on there */
/* A street race. On the grid nobody bothers the racers, and no patrol stands in their way. Once it is under way it is reported if a patrol is within ear metres,
   and the nearest ones come: says how many. The heat is up from then on, and the first to see the player begins the chase */
void police_grid(const car_t *player);
int  police_alarm(const car_t *player, float ear);
float police_ear(void);         /* how far that is in this area */
/* When a street race is over its other cars do not stop either: they drive on along the roads, those that are not home yet over the line first, and are gone once they are out of sight */
extern cop_t rover[RACERS - 1];
void rovers_go(void);           /* takes them over from the race; before race_quit */
void rovers_step(car_t *player, const carspec_t *spec, const obstacle_t *traffic, int n, float dt);
void rovers_gone(void);
void police_among(car_t *c, const carspec_t *spec);         /* the police cars against somebody else's */
void police_enter(int cls, int tier, int skill);        /* what the player drives, and the difficulty: the cars and how many come go by them */
/* every frame while the player drives about; before traffic_step, which has the police cars among those it runs into */
void police_step(car_t *player, const carspec_t *spec, const obstacle_t *traffic, int n, float dt);
int  police_near(void);         /* the nearest car that still runs, or -1 */
int  police_window(void);       /* seconds until the next car comes, while all of them are knocked out; or 0 */
int  police_rep(void);          /* what getting away now would bring */
int  police_fine(int cash);     /* what being caught now costs, never more than there is */
bool police_line(float ax, float ay, float az, float bx, float by, float bz);  /* one can see the other */
void police_robot(const car_t *p, const carspec_t *spec, bool ram, carinput_t *in, float dt);     /* with AUTOPILOT: drives the player's car in a chase */
#endif
