#ifndef SR_PADS_H
#define SR_PADS_H
/*
 * Controllers with analog pedals and rumble, over an Orion Peripheral Expansion (OPX) in the EXT port:
 * github.com/xenocide21/Orion-Peripheral-Expansion. opx.c, opx.h and opx_protocol.h are its library, unchanged.
 *
 * OPX also plays the same controller as a normal N64 one in port 1. The menus use only that, and driving does too while
 * nothing on the controller's own pedals, stick or shoulder buttons is touched, so a keyboard next to it still works.
 * Without OPX all of this does nothing.
 */
#include "car.h"

void pads_init(void);                   /* before the kernel starts, like the NetCart's */
void pads_poll(float dt);               /* once per frame */
void pads_poll_ahead(void);             /* shortly before that: reads while the game does other things */
bool pads_on(void);                     /* player 1's controller is there, through OPX */
bool pads_pressure(void);               /* its buttons measure how hard they are pressed */
const char *pads_name(void);
bool pads_drive(carinput_t *in);        /* fills in pedals and steering; false: nothing touched, in is as it was */
void pads_rumble(float heavy, float light);     /* 0 to 1, until the next call */
#endif
