#ifndef SR_CUP_H
#define SR_CUP_H
/* The Street Cup's hall in the city: tournaments of three to five races against the same three rivals. Every class and tier has three
   cups, each longer and harder than the one before, and the player picks which of the vehicles to enter. A place at the front of a race
   earns points, one at the back costs some. Which races a cup is made of is worked out in contest.c: cup_plan. */
#include <libdragon.h>
#include "contest.h"
#define CUP_X 61.75f            /* where one stops in front of the hall: tools/gen_city.py prints it */
#define CUP_Z 83.75f

enum { CUP_NEVER, CUP_RACED, CUP_SECOND, CUP_WON };      /* the best so far in one of them; second place or better opens the next. Two bits each in the save */
typedef struct {
    bool on;                    /* the player is in one: from entering it until back in the city */
    cup_plan_t plan;
    int round;                  /* races that are over; the race under way is plan.race[round] */
    bool over;                  /* the last one is, too */
    int points[RACERS], got[RACERS], order[RACERS];      /* 0 is the player, then the rivals as in plan; got: in the latest race; order: who is first, second... */
    int came, place;            /* the player, in the latest race and in the cup so far */
    int veh; bool opened;       /* what was entered; this one opened the next cup */
} cup_t;
extern cup_t cup;

const char *cup_name(int c);
int  cup_won(void);             /* how many of the three, for the class and tier of the vehicle being driven */
int  cup_wins(void);            /* of all classes and tiers, of 24 */

void cup_open(void);            /* the player goes in */
typedef enum { CUP_STAY, CUP_LEAVE, CUP_ENTER } cup_does_t;
cup_does_t cup_step(joypad_buttons_t p, int dx, int dy);
void cup_screen(void);

void cup_next(void);            /* makes up the race that is about to start */
void cup_finish(void);          /* it is over: the points, and after the last one what the cup pays, in game.prize, game.bonus and game.rep */
void cup_left(void);            /* the player gave up on the way */
void cup_results(void);
#endif
