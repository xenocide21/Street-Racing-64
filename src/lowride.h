#ifndef SR_LOWRIDE_H
#define SR_LOWRIDE_H
#include "render.h"
/* Hydraulics, and the doors, hoods and trunks that open: how the player's vehicle stands, for the picture only */
enum { POSE_FLAT, POSE_UP, POSE_NOSE, POSE_SIDE, POSE_CORNER, NUM_POSES };

/* level: 0 none, 1 all at once, 2 ends and sides, 3 each corner, and it hops. held: the player works it, x and y the stick, -1 to 1 */
void hydro_drive(int level, bool held, float x, float y, bool hop, float dt);
void hydro_show(int level, float time, float dt);       /* it dances by itself, in the shop */
void hydro_hold(int level, int pose, float dt);         /* stands still in a pose, for a photo */
bool hydro_up(void);                                     /* it is off its usual height */

void open_set(int which);                                /* OPEN_... that should be open; the rest shuts */
void open_step(float dt);
void lowride_pose(drawcar_t *d);
#endif
