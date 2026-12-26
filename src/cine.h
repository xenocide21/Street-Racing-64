#ifndef SR_CINE_H
#define SR_CINE_H
/*
 * The opening film and the demonstrations of attract mode. Nothing in them is a recording: every shot puts real vehicles in the
 * real city, raceway or garage, drives them with the game's own physics, and moves a camera along a spline.
 */
#include <stdbool.h>
#include "render.h"

enum { CINE_FILM, CINE_DEMO };
void cine_start(int which);             /* CINE_DEMO: a few races, then the film */
bool cine_on(void);
void cine_stop(void);
/* one frame of it, from the vehicles to the last letter, everything but render_end. False: it is over, nothing was drawn */
bool cine_frame(float dt);
void cine_where(char *to, int size);    /* the shot and the tenths of a second, for the page of hang.c */
bool cine_demo(void);                   /* a demonstration is on */
#endif
