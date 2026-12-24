#ifndef SR_GAME_H
#define SR_GAME_H
/* What is going on: driving about, the map, the shop, a race, its results. */
#include <libdragon.h>
#include "car.h"
#include "race.h"
#include "save.h"
#include "render.h"

typedef enum { G_FREE, G_MAP, G_SHOP, G_RACE, G_RESULTS } gmode_t;

typedef struct { const char *name, *what; int icon, event; float x, z, h; color_t color; } place_t;     /* event: -1 for a shop */
#define NUM_PLACES (NUM_EVENTS + 1)
extern place_t places[NUM_PLACES];

typedef struct {
    gmode_t mode;
    int near;                   /* the place the player is at, or -1 */
    int target;                 /* where the arrow points, or -1 */
    int cursor;                 /* in the map and the shop */
    float fade;                 /* 1 is black */
    carspec_t spec, next;       /* the player's car, and with the part under the cursor */
    float t100, next100;        /* seconds to 100 km/h for both */
    int prize, place; bool best; float shown;                /* results; seconds they have been up */
    bool arrow; float aim;      /* the way to go: an angle from the car's nose, left is positive */
    bool saved;                 /* the last save worked */
} game_t;
extern game_t game;

typedef struct { const char *name, *line; int price[MAX_LEVEL]; } part_t;
extern const part_t PARTS[NUM_PARTS];

void game_init(void);
/* one frame of menus and rules; says whether the world stands still */
bool game_step(car_t *car, joypad_buttons_t press, int sx, int sy, float dt);
bool game_drives(void);         /* the player has the wheel */
void game_leave_race(void);
bool game_camera(const car_t *car, float time, camera_t *cam);      /* the shop has its own */
#endif
