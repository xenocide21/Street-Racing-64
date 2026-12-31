#ifndef SR_UI_H
#define SR_UI_H
/* The screens of the race game: the arrow, race information, prompts, the map, the shop, results. */
#include "car.h"
bool ui_draw(const car_t *c, bool paused, const char *hint);              /* true: the dials are not wanted */
void ui_minimap(int x, int y, int size, int s0, int t0);        /* routes and places; s0, t0: the map pixel in its top left */
void ui_layout(int layout, float x, float y, float scale);        /* the raceway from above, with this way round lit; scale: pixels a metre */
void ui_init(void);
void ui_forget(void);        /* the big map's picture, see hud_forget */
void ui_fade(void);
void ui_arrival(int world);              /* on a black picture, while an area comes in from the cartridge */
const char *ui_money(char *b, int v);
const char *ui_clock(char *b, float t);
const char *ui_rank(float rank);         /* a letter for the driver rank */
void ui_badge(int make, float x, float y);       /* a maker's badge, 32 px */
#endif
