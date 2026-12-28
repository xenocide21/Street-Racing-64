#ifndef SR_RACE_H
#define SR_RACE_H
/*
 * Street races: the routes, the rivals and who is where. Plain C with no N64 calls;
 * tools/racesim.c runs it on a PC. Racer 0 is the player.
 */
#include "car.h"
#include "garage.h"

#define RACERS     4
/* The races come in sets: one for each class and tier, street C to S and then heavy C to S. */
#define SETS        8
#define SET_RACES   10                  /* in the city */
#define SET_SPONSORS 4                  /* at the raceway, and as many on the hillside, at the airport and at the rally park */
#define CITY_EVENTS (SETS * SET_RACES)
#define DUEL        CITY_EVENTS         /* the event made up when a rival is challenged in traffic */
#define TRACK_EVENT (DUEL + 1)          /* the first of the sponsors' races at the raceway */
#define TRACK_EVENTS (SETS * SET_SPONSORS)
#define BOSS        (TRACK_EVENT + TRACK_EVENTS)     /* made up for the campaign, see chapters.h */
#define HILL_EVENT  (BOSS + 1)          /* the first of the hillside's races; they came later, so they stand behind the others */
#define SET_HILLS   5
#define HWAY_EVENT  (HILL_EVENT + SETS * SET_HILLS)     /* and the first of the highway's */
#define SET_HWAY    5
#define AIR_EVENT   (HWAY_EVENT + SETS * SET_HWAY)      /* and of the airport's */
#define SET_AIR     5
#define HILL_SPONSOR (AIR_EVENT + SETS * SET_AIR)       /* the first of the sponsors' races on the hillside, */
#define AIR_SPONSOR (HILL_SPONSOR + SETS * SET_SPONSORS)        /* and of those at the airport */
#define HWAY_SPEED  (AIR_SPONSOR + SETS * SET_SPONSORS) /* the speed traps on the highway, one a set */
#define RALLY_EVENT (HWAY_SPEED + SETS) /* the sponsors' races at the rally park, up on the hillside */
#define ENDURO_EVENT (RALLY_EVENT + SETS * SET_SPONSORS)        /* the endurance races on the speedway, see pits.h */
#define SET_ENDURO  2                   /* a short one and a long one */
#define NUM_EVENTS  (ENDURO_EVENT + SETS * SET_ENDURO)
#define SET_ALL     (SET_RACES + SET_SPONSORS + SET_HILLS + SET_HWAY + SET_AIR + 3 * SET_SPONSORS + 1)    /* the races of a set, everywhere but the endurance races */
#define SPECIAL     NUM_EVENTS          /* made up for the special events, see special.h. Behind all the others, and never in the save */
#define CLUB_X (-31.4f)         /* where the sponsors wait on the hillside, */
#define CLUB_Z 213.7f
#define RALLY_BESIDE 6.0f       /* at the rally park: this far beside the middle of its gate the sponsors wait, and as far on the other side the special event */
#define LOUNGE_X 3.2f           /* and in front of the terminal */
#define LOUNGE_Z 607.3f
#define PATH_MAX_  2760
#define PATH_STEP  4.0f         /* metres between points of a route */

typedef enum { RT_SPRINT, RT_CIRCUIT, RT_DRAG, RT_DRIFT, RT_DUEL, RT_SPEED, RT_TEST, RT_CONES, RT_OUTRUN, RT_DERBY, NUM_RACE_TYPES } race_type_t;      /* speed: alone past the speed traps, and what they show is added up. The last ones are in contest.h: a quarter mile against the clock, gates of cones, and getting away from a rival; derby: the last car that runs, see derby.h */

typedef struct {
    const char *name, *rival[RACERS - 1];
    race_type_t type; uint8_t cls, tier;    /* whose race it is */
    int n; signed char at[8][2];        /* the junctions where it starts, turns and ends; a circuit's corners, from the first after the line */
    int prize; float hard;              /* 0 the easiest of its set, 1 the hardest: how well the rivals drive, and how much is done to their vehicles */
    int need, rep;                      /* rep needed to enter; rep for a win */
    uint8_t veh[RACERS - 1];            /* what the rivals drive */
    int laps, target[RACERS - 1];       /* of a circuit; the rivals' scores in a drift event or past speed traps */
    int layout, bonus;                  /* at the raceway, on the hillside and on the highway: which way it goes (track.h); and what the sponsor adds for the first win */
    int dist;                           /* of a drag race, metres; 0: a quarter mile */
    uint8_t traffic;                    /* how many others are on the road; 0: as usual */
    bool edge;                          /* a road down the hill without a rail to hold you: over the edge is the end */
    bool pits;                          /* an endurance race: tires and tanks do not last, see pits.h */
} event_t;
extern event_t EVENTS[NUM_EVENTS + 1];
extern const uint8_t OLD_EVENT[20];     /* the numbers races had in older saves */
int race_set(int cls, int tier);        /* which set; its races are EVENTS[set * SET_RACES ...], EVENTS[TRACK_EVENT + set * SET_SPONSORS ...] EVENTS[HILL_EVENT + set * SET_HILLS ...], EVENTS[HWAY_EVENT + set * SET_HWAY ...] and EVENTS[HWAY_SPEED + set] */
typedef enum { IN_CITY, AT_RACEWAY, ON_HILLS, ON_HIGHWAY, AT_AIRPORT, AT_DRIFT, AT_DERBY, AT_RALLY } venue_t;
bool race_scored(const event_t *e);     /* alone, against scores to beat: a drift event, speed traps; and by the clock, see race_timed */
bool race_timed(const event_t *e);      /* the score is a time: minus so many hundredths of a second, so that more is better here, too */
venue_t race_venue(int event);
float race_time(const event_t *e);      /* seconds a drift run may take */
/* Time trials: every race of the save that is won by coming in first has times for bronze, silver and gold, in src/medal_table.h.
   tools/racesim.c works them out: run it again after adding races, or changing how vehicles drive. A race without times has no medals and no trial. */
typedef enum { MEDAL_NONE, MEDAL_BRONZE, MEDAL_SILVER, MEDAL_GOLD, NUM_MEDALS } medal_t;
extern const char *const MEDAL_NAME[NUM_MEDALS];
bool race_trial(int event);             /* it has them */
float race_medal_time(int event, medal_t m);        /* seconds */
medal_t race_medal(int event, float time);          /* what this time is worth; 0 is no time yet */

#define CHECKS 20
typedef struct { float at, x, z, h, half, y; } gate_t;       /* a line across the road; half its width */

typedef enum { RACE_OFF, RACE_GRID, RACE_ON, RACE_DONE } race_state_t;

typedef struct {
    car_t *c; const carspec_t *spec; carinput_t in; int veh;
    float at;                   /* metres along the route */
    float off;                  /* metres beside it, left is positive */
    float finish;               /* time over the line; 0 until then */
    bool parked;                /* after the race */
    float lane, stuck, back, wedged;
    float goal, line, cap;      /* how far beside the route it means to drive, and does by now, see plan() in race.c; and the most it may do behind something */
    int place;                  /* 1..4 */
    const char *name; float score;      /* what the board calls it; drift points */
    int id; bool human, remote; /* online: its number in race_field; somebody drives it, but not here: race_remote moves it */
    float base; int full;       /* an endurance race: the metres of the laps the route has started over for, and how often it came past the line */
} racer_t;

/* An online race: who is in it, the same on every console. The players come first, bots fill up the rest. */
typedef struct { bool on; int players, mine, round; uint8_t veh[RACERS]; char name[RACERS][17]; carspec_t spec[RACERS]; } race_field_t;
extern race_field_t race_field;
extern bool race_alone;         /* a time trial: nobody else on the grid. Set it before race_begin */
extern int race_stage;          /* how many chapters are won, 0 to 8: the rivals spend their money, too. Set it before race_begin */
typedef enum { SKILL_EASY, SKILL_NORMAL, SKILL_HARD, SKILL_EXTREME, NUM_SKILLS } skill_t;
extern int race_skill;          /* the difficulty: how fast, close and rough the rivals drive, never what they drive. Set it before race_begin, too */
extern const char *const SKILL_NAME[NUM_SKILLS];
int race_target(const event_t *e, int k, int skill);         /* the k-th score to beat in a drift event or past speed traps, on that level */
extern void (*race_remote)(int k, float dt);

/* the board: everybody by place. In a drift event the scores to beat are on it too, with k -1 */
typedef struct { const char *name; int k; float score; } board_t;
int race_board(board_t *row);           /* room for RACERS */

typedef struct {
    race_state_t state; int event, nr;  /* nr: how many race; drift events are driven alone */
    float clock;                /* below zero: the countdown */
    int n; float x[PATH_MAX_], z[PATH_MAX_], h[PATH_MAX_], y[PATH_MAX_];      /* the route; y only on the drift grounds, where it can cross itself */
    float line, end;            /* start and finish, in metres along it */
    int nturn; struct { float at, x, z, in, out, half, y; } turn[48];     /* sharp corners, for the arrows */
    int ncheck, passed; gate_t check[CHECKS];                   /* checkpoints; the last is the finish */
    int nfence; gate_t fence[28];       /* across the sections that are closed */
    racer_t r[RACERS];
    bool wrong_way, hold;       /* hold: the countdown waits for the other players */
    int lap; float lap_len;     /* counts from 1 */
    bool leads, apart; float gap, limit;        /* getting away: the player is in front; it is decided; metres between the two, and how many it takes */
    float score, banked, chain; bool lost; float trap, trap_at;     /* drift points so far, those that are safe, and the slide under way; just lost one to a wall; what the last speed trap showed, and when */
} race_t;
extern race_t race;

/* where to line up for an event, and facing which way */
void race_start_spot(int event, float *x, float *z, float *h);
void race_prepare(int event);
void race_size(int k, int kit, int wide);   /* the kit and wheels a rival wears, which make it wider */
void race_begin(int event, car_t *player, const carspec_t *spec);
/* moves the whole field this many metres down the route and lets it go (the benchmark starts at the worst place) */
void race_skip(float by);
void race_quit(void);
float race_par(const carspec_t *spec, float *traps);        /* a good time over the route that is laid out, for a car like this; and what its speeds at the checkpoints add up to in km/h, or NULL */
float race_rival_level(int k);          /* 0 to 1: how much was done to the vehicle of rival 1 to 3 */
bool race_drag(const event_t *e);       /* the player changes gear, and the revs count at the start */
/* what else is on the road: where, how fast, which way it points, and half its width and length */
typedef struct { float x, z, vx, vz, h, half, len; } obstacle_t;
/* one frame: works out places and drives the rivals (the caller moves the player's car). The obstacles have to stay put until the next one. */
float race_total(int k);                /* metres since the start of the route, all laps of an endurance race included */
float race_to_go(int k);                /* and to the finish */
void race_step(float dt, const obstacle_t *obstacle, int nobstacle);
/* what a rival would do in the player's seat: drives on after the finish, and tests */
void race_autopilot(carinput_t *in);
void race_point(float at, float *x, float *z, float *h);
float race_height(float at);            /* what to give city_surface() for a place on the route */
/* makes up EVENTS[DUEL]: a sprint from the street the car is on, turning corners as it goes, against somebody of this class and tier */
carspec_t race_rival_spec(int vehicle, int tier, float hard, float bias);        /* what a rival has made of it */
int race_vehicle(int cls, int tier, int k);      /* one of the vehicles that rivals of this class and tier drive */
void race_duel(const car_t *c, int cls, int tier, float hard, unsigned seed);
#endif
