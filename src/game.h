#ifndef SR_GAME_H
#define SR_GAME_H
/* What is going on: driving about, the map, the shop, a race, its results. */
#include <libdragon.h>
#include "car.h"
#include "race.h"
#include "save.h"
#include "shop.h"
#include "render.h"

typedef enum { G_FREE, G_MAP, G_SHOP, G_RACE, G_RESULTS, G_RACEWAY, G_HOME, G_STORY, G_FRONT, G_CARD, G_BOWL, G_CUP, G_ENDURO } gmode_t;

typedef struct { const char *name, *what; int icon, event, shop; float x, z, h; color_t color; bool gone; } place_t;     /* event: -1 for a shop, the raceway, the garage or a way to another area; gone: not in this area */
#define SHOP_PLACE SET_RACES            /* the first shop; the races of the vehicle's set come before */
#define NUM_PLACES (SET_RACES + NUM_SHOPS + 11)
#define RALLY_PLACE (NUM_PLACES - 9)    /* the gate of the rally park, only on the hillside */
#define CUP_PLACE (NUM_PLACES - 10)     /* the Street Cup's hall, only in the city: cup.h */
#define ENDURO_PLACE (NUM_PLACES - 11)  /* the gate of the speedway, only at the airport: enduro.h */
#define DERBY_PLACE (NUM_PLACES - 8)    /* the Rust Bowl's gate, only in the city: bowl.h */
#define RACEWAY (NUM_PLACES - 7)
#define HOME (NUM_PLACES - 6)           /* the player's garage, one in each area */
#define BRIDGE (NUM_PLACES - 5)         /* the way between the city and the hillside: driving over it is enough. On the highway: to the airport, and at the airport back */
#define WAY_WEST (NUM_PLACES - 4)       /* and those between the city and the highway */
#define WAY_EAST (NUM_PLACES - 3)
#define SPECIAL_PLACE (NUM_PLACES - 2)  /* the special event, gone while there is none: special.h */
#define BOSS_PLACE (NUM_PLACES - 1)     /* only there while the chapter's boss waits: go by game.places */
extern place_t places[NUM_PLACES];

typedef struct {
    gmode_t mode;
    int heading;                /* the layout of the race that is being loaded, or 0 */
    int area;                   /* where the player drives about: WORLD_CITY, WORLD_HILLS, WORLD_HIGHWAY or WORLD_AIRPORT */
    int places;                 /* how many there are now */
    bool bench;                 /* the title's options ask for the benchmark; main.c starts it */
    int page;                   /* of the campaign, see campaign.h; or of the menus, see front.h */
    bool online;                /* with others, over NetCart: always from its lobby */
    bool joined, friendly;      /* the race is with other players; and for nothing but the win */
    bool quick;                 /* Quickplay: races from the lobby, for nothing but the win */
    int near;                   /* the place the player is at, or -1 */
    int target;                 /* where the arrow points, or -1 */
    int cursor;                 /* in the map */
    look_t rival;               /* what the one in the traffic looks like */
    bool duel;                  /* a rival is near enough to challenge */
    float fade;                 /* 1 is black */
    carspec_t spec;             /* the player's car */
    float psi, boost;           /* the most boost its turbo makes, 0 without one; how much of that there is now, 0 to 1 */
    int set;                    /* the races on offer: those for the class and tier of the vehicle, see race_set */
    int pick;                   /* in the raceway's list, the Rust Bowl's, the Street Cup's or the speedway's */
    bool rally;                 /* that list is the rally park's */
    int bowl;                   /* which of the Rust Bowl's derbies this one is, from 1; 0: none of them */
    bool street;                /* the race is one in the streets, against the law: the police come, and it ends without a stop */
    struct { float t; int place, cash, rep; char name[32], more[32]; } done;       /* what a street race brought, at the side of the picture: seconds left of it. place 0: caught by the police */
    bool trial;                 /* the race is driven alone, for its medals: see race_trial */
    medal_t medal; int medal_pays, rep_medal;      /* a better medal than before, with this last run; and what it brought */
    float split, split_t;       /* a time trial, at the last checkpoint: seconds behind the best run; how long that stays up */
    int prize, bonus, deal, rep, place; bool best; float shown;                /* results; seconds they have been up */
    bool arrow; float aim;      /* the way to go: an angle from the car's nose, left is positive */
    bool hide;                  /* it shows the way to a hiding spot */
    bool saved;                 /* the last save worked */
    bool whole; float whole_y;          /* the map shows the whole game's world, from this line of its picture on */
    char note[56]; float note_t;        /* news for the player, and how long it stays */
    char next_note[56];         /* follows it */
    int tip; float tip_t;       /* the tip on screen, and how long it stays */
} game_t;
extern game_t game;

const char *race_rule(int event);
int  game_closed(int world);            /* the chapter whose boss has to be beaten before the way into that area opens, 0: it is open */
bool game_may_enter(int event);         /* enough rep, and of the class and tier */
int game_sponsor(int k);                /* the event of the k-th sponsor race on offer */
#define WHOLE_H 439                     /* lines of that picture, 10 m each */
void game_whole(float x, float z, float *px, float *py);
int game_won(int first, int n);         /* how many of these events were won */
int game_medals(int first, int n, int *of);      /* how many have a medal, and how many there are to have */
void game_back(car_t *car);              /* onto the nearest road, or in a race where it left the route */
bool game_stuck(const car_t *car, const carinput_t *in, float dt);       /* it is off the map; and says how to get back when it pushes against something for long */
void game_arrive(car_t *car);            /* puts the car where one comes into the area */
void game_go(int area);                 /* at once: for the benchmark, and tests */
const char *game_tier(void);            /* "STREET B+": what the player is driving */
void game_changed(void);                /* the player bought something: work out the car again, hand out rewards, save */
void game_init(void);
/* one frame of menus and rules; says whether the world stands still */
bool game_step(car_t *car, joypad_buttons_t press, bool nitrous, int sx, int sy, float dt);
bool game_drives(void);         /* the player has the wheel */
void game_leave_race(void);
void game_busted(void);         /* the police have stopped the player */
void game_again(void);          /* the same race from its start */
int game_races(void), game_race(int k);  /* the races on offer in this area: how many, and the k-th one's event */
int game_race_holos(holo_t *h);     /* the race under way: what stands on its route. Room for 40 */
void game_race_aim(const car_t *car, float dt);     /* and turns the arrow */
void game_title(void);          /* back to the title screen */
bool game_together(void);       /* in a city shared with other players */
int game_suits(int race_type);  /* the profile that AUTO picks for it */
bool game_cut_off(void);        /* the session has ended under a race or the lobby */
void game_front(int page);      /* there at once, the screen still black */
int game_skill(void);           /* the difficulty of races now: the player's own setting, or in a lobby the host's */
int game_perf(void);            /* the vehicle's performance score */
bool game_camera(const car_t *car, float time, camera_t *cam);      /* the shop and the garage have their own */
#endif
