#ifndef SR_SHOP_H
#define SR_SHOP_H
/* The ten shops: what they sell, their menus, and how a vehicle looks with it. */
#include <libdragon.h>
#include "render.h"
#include "save.h"

enum { SHOP_PERF, SHOP_DEALER, SHOP_BODY, SHOP_PAINT, SHOP_AUDIO, SHOP_TUNE, SHOP_CARBON, SHOP_WHEELS, SHOP_LIGHTS, SHOP_HYDRO, NUM_SHOPS };
typedef struct { const char *name, *what, *about; int icon; float x, z; color_t color; } shop_t;       /* where its marker is */
extern const shop_t SHOPS[NUM_SHOPS];

void shop_open(int shop);
bool shop_step(joypad_buttons_t press, bool nitrous, int dx, int dy, float dt);        /* true: the player leaves */
void shop_draw(void);
void shop_camera(const car_t *car, int veh, float time, float dt, camera_t *cam);      /* looks at what is being changed */
int shop_opens(void);           /* OPEN_...: what is open to show it */
bool shop_shows_hydro(void);
bool shop_lamps_off(void);
/* what stands on the forecourt: the player's vehicle, or it with what is being looked at */
void shop_preview(int *veh, ride_t *ride);
void look_of(look_t *l, const ride_t *r);
void look_random(look_t *l, unsigned seed, int style);          /* style 0: everyday traffic, 1..3: ever wilder */
bool shop_can_afford_something(void);
bool shop_tuning(void);        /* it is the tuning shop: the vehicle stands on the dyno */
float shop_to100(const carspec_t *s);        /* seconds from 0 to 100 km/h */
ride_t shop_fresh(int vehicle);          /* as the dealer sells it */
#endif
