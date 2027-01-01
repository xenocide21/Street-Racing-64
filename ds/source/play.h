#ifndef PLAY_H
#define PLAY_H
#include <stdint.h>
#include "car.h"
enum { RIVALS = 3, TRAFFIC = 10, COPS = 3, COP = RIVALS + TRAFFIC, NPCS = COP + COPS };
typedef struct {
    bool on, brake, loose; int look; float x, y, z, sh, ch, v, gx, gz;      /* what is drawn */
    float vx, vz, r, h, still;                          /* knocked loose */
    float p[4][2], len, t, cruise, gap, stuck; int ni, nj, di, dj, next, lane, way; bool turning;       /* traffic: the curve it is on */
    float at, side, goal, skill, time;                  /* a rival: metres along the route, and how far to the left of it */
    int chase; float ox, oz, late;             /* a police car: 1 after the player, `at` the so manieth point of its trail, steering for ox, oz at the speed `goal` */
    float hp, back, seen;       /* what is left of it, 0..1; seconds it still backs up; until the next hit counts */
    bool rival;                 /* somebody in the traffic who wants a race */
} npc_t;
extern npc_t npc[NPCS];
void npc_init(void);
void npc_step(car_t *me, const carspec_t *spec, float dt);
extern float knock;                 /* how hard the last touch was, for the sound; whoever plays it clears it */

enum { FREE, COUNT, RACE, DONE };
#define PATH_MOST 1390
enum { EVENTS = 112, DUEL = EVENTS, BOSS, CUP_RACE }; enum { SPRINT, CIRCUIT, DRAG, SPEED };      /* duel and boss are made up when they are needed */
typedef struct { const char *name, *who[RIVALS]; uint8_t kind, cls, tier, n; int8_t at[8][2]; int laps, dist; float hard; int prize, need, rep; uint8_t veh[RIVALS]; uint8_t layout; short target[3]; } event_t;       /* layout: on the highway; target: km/h of all four speed traps together */
extern event_t EVENT[EVENTS + 3];
#define STEP race.step          /* metres between two points of a route: 4 in the city, 8 on the highway */
#define LINE_AT race.from
typedef struct { int state, event, n, place, corners, lap; float step, from, sum; int gate, flash; float round, lead;     /* a lap's metres */ float x[PATH_MOST], z[PATH_MOST], sx[PATH_MOST], sz[PATH_MOST], lim[PATH_MOST]; float bend[PATH_MOST];      /* how fast a rival may go there, and through the bend itself */ float line, t, at, time, off; struct { float x, z, dx, dz, ex, ez; int k; } turn[32]; } race_t;
extern race_t race;
extern float race_pace;              /* how much quicker the player's vehicle is than the first one */
extern float race_dash[256];         /* how far it gets from a standing start, each tenth of a second, for the drag races; whoever starts one fills it */
extern float race_pull[40];          /* and how it speeds up at each 3 m/s, for the highway */
int race_rivals(int event); int race_vehicle(int cls, int tier, int k); void race_duel(const car_t *c, int cls, int tier, float hard, int who);
float race_gate(int k);             /* where the k-th speed trap of a race is */
int highway_points(const short (**p)[2]);
void race_lay(int event);           /* works the route out */
void race_spot(int event, float *x, float *z, float *sh, float *ch);      /* where it starts */
void race_start(car_t *me, int event); void race_step(car_t *me, float dt); void race_back(car_t *me); void race_quit(void);

/* the police, after the N64 game's police.c: they see who drives too fast, follow the way the player took, and give up when nobody sees it for long enough */
enum { SCAN_NONE, SCAN_WARN, SCAN_CHASE, SCAN_BACKUP, SCAN_LOST, SCAN_FOUND, SCAN_AWAY, SCAN_CAUGHT, SCAN_DOWN };
typedef struct { bool chase, seen; float heat, time, hidden, caught, rest; int most, down, spot, scan; float hurt, shown;       /* the health of the one that was hit last, and how long to show it */ } police_t; extern police_t police;
enum { SPOTS = 12 }; extern const float SPOT[SPOTS][3]; extern float spot_rest[SPOTS];     /* seconds until a used one hides somebody again */
void police_step(const car_t *me, float dt); void police_gone(void); int police_rep(void); int police_fine(int cash, int tier);
#endif
