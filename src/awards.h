#ifndef SR_AWARDS_H
#define SR_AWARDS_H
/* The achievements: some forty things to do, each in up to four steps, and every step pays a little. Most are counted from what the
 * save has always recorded, so a game that was begun before there were any gets what it has earned. */
#include <libdragon.h>
#include "car.h"
#include "save.h"

int  awards_all(int *cash, int *rep);       /* hands out all that is due at once; returns how many steps */
bool awards_step(char *note);               /* once a frame while driving about: looks at one of them; true: a step was reached and paid */
void awards_drive(const car_t *c, float dt, const float (*others)[2], int n);       /* counts what the player does at the wheel */
enum { TALLY_RIVALS, TALLY_TOP, TALLY_NEAR, TALLY_CRASHES, TALLY_AIR, TALLY_NITROUS };          /* me.tally */

/* the page of them, for the title's menu and the pause menu */
void awards_open(void);
void awards_move(int dx, int dy);
void awards_draw(void);
#endif
