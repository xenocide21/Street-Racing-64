#ifndef SR_GAME_H
#define SR_GAME_H
/* What is going on: driving about, the map, the shop, a race, its results. */
#include <libdragon.h>
#include "car.h"
#include "race.h"
#include "save.h"
#include "shop.h"
#include "render.h"

typedef enum { G_FREE, G_MAP, G_SHOP, G_RACE, G_RESULTS, G_RACEWAY, G_HOME } gmode_t;

typedef struct { const char *name, *what; int icon, event, shop; float x, z, h; color_t color; } place_t;     /* event: -1 for a shop, the raceway or the garage */
#define NUM_PLACES (CITY_EVENTS + NUM_SHOPS + 2)
#define RACEWAY (NUM_PLACES - 2)
#define HOME (NUM_PLACES - 1)           /* the player's garage */
extern place_t places[NUM_PLACES];

typedef struct {
    gmode_t mode;
    int near;                   /* the place the player is at, or -1 */
    int target;                 /* where the arrow points, or -1 */
    int cursor;                 /* in the map */
    look_t rival;               /* what the one in the traffic looks like */
    bool duel;                  /* a rival is near enough to challenge */
    float fade;                 /* 1 is black */
    carspec_t spec;             /* the player's car */
    int pick;                   /* in the raceway's list */
    int prize, bonus, rep, place; bool best; float shown;                /* results; seconds they have been up */
    bool arrow; float aim;      /* the way to go: an angle from the car's nose, left is positive */
    bool saved;                 /* the last save worked */
    char note[56]; float note_t;        /* news for the player, and how long it stays */
    int tip; float tip_t;       /* the tip on screen, and how long it stays */
} game_t;
extern game_t game;

extern const char *const CLASS_NAME[4];
const char *race_rule(int event);
bool game_may_enter(int event);         /* enough rep, and in the right class */
void game_changed(void);                /* the player bought something: work out the car again, hand out rewards, save */
void game_init(void);
/* one frame of menus and rules; says whether the world stands still */
bool game_step(car_t *car, joypad_buttons_t press, bool nitrous, int sx, int sy, float dt);
bool game_drives(void);         /* the player has the wheel */
void game_leave_race(void);
int game_perf(void);            /* the vehicle's performance score */
bool game_camera(const car_t *car, float time, camera_t *cam);      /* the shop and the garage have their own */
#endif
