#ifndef SR_SPECIAL_H
#define SR_SPECIAL_H
/* Special events: now and then one turns up somewhere on the road and waits a few minutes. This keeps the time, draws the card one signs,
   runs the ones that are no races, and pays. What happens in a race for them is in contest.h. */
#include <libdragon.h>
#include "car.h"
#include "contest.h"
#include "render.h"

typedef struct {
    int kind;                   /* SP_...; only counts while there is one: on */
    bool on; float left;        /* it waits at places[SPECIAL_PLACE], seconds */
    int area; float x, z, h; unsigned seed;
    int cls, tier, drive, prize, rep;           /* who may enter: a class and tier, 0 for any, a drive; and what a win pays */
    int round, points[4];       /* of a cup */
    bool pinks;                 /* the race under way is for the vehicles themselves */
    bool lost;                  /* and the player's is gone */
    int won;                    /* the vehicle just won, or -1 */
    /* something to do while driving about */
    enum { RUN_NONE, RUN_COURIER, RUN_BARN, RUN_NEEDLE } run; float t, all, far; int count, want, care; float gx, gz;
} special_t;
extern special_t special;

const char *special_name(int kind);
const char *special_what(void);             /* one line for the map: who may enter, how long it stays */
bool special_suits(void);                   /* the player's vehicle may enter */
void special_forget(void);                  /* a new game, or into the menus */
/* once a frame while driving about: brings events, takes them away, watches over what is under way. True: something to save */
bool special_free(car_t *car, float dt);
int  special_way(void);                      /* the place that leads to the event: itself, or the way towards its area */
void special_place(void);                   /* puts the marker on the map, or takes it off */
int  special_holos(holo_t *h);              /* what a run shows on the road, one at most */

/* the card. For the rival in the traffic it asks if it shall be for pink slips */
void special_wheel(car_t *car);            /* whose card it is */
void special_card(bool rival);
typedef enum { CARD_STAY, CARD_LEAVE, CARD_RACE, CARD_DUEL } card_t;
card_t special_step(joypad_buttons_t p, float dt);
void special_draw(void);
float special_revs(void);                   /* what the engine does on the dyno; 0 when it is off */

/* races */
void special_begin(int event);              /* a race is about to start, of any kind */
void special_finish(int place);             /* it is over: sets game.prize and game.rep, and pays all but those */
bool special_goes_on(void);                 /* another round follows; makes it up */
bool special_stakes(int event);             /* whoever loses or leaves this one is without a car */
void special_left(int event);               /* the player gave up */
bool special_keep(void);                    /* saves, with the lost vehicle gone; it is still seen until special_settle */
void special_settle(void);                  /* the results are over: the player is in the first car again */
void special_hud(void);                     /* on top of the race's */
void special_results(void);                 /* the lower half of the results */
#endif
