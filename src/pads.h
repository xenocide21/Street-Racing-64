#ifndef SR_PADS_H
#define SR_PADS_H
/*
 * Controllers with analog pedals and rumble, over an Orion Peripheral Expansion (OPX) in the EXT port:
 * github.com/xenocide21/Orion-Peripheral-Expansion. opx.c, opx.h and opx_protocol.h are its library, unchanged.
 *
 * The game has a layout of its own for these. Gas and brake are always on the triggers, the handbrake is on the left
 * bumper, and in menus A and B are where they are on an Xbox pad. A and X are free for going into places and the map,
 * except on controllers that measure how hard those are pressed: there they are pedals too. Texts name the buttons as
 * they are printed on the controller in use (CROSS, R1), if OPX knows it, and as on an Xbox pad otherwise.
 *
 * OPX also plays the same controller as a normal N64 one in port 1. That counts only while nothing on the controller is
 * touched, so a keyboard next to it still works. Without OPX all of this does nothing and the N64 layout is in use.
 */
#include <libdragon.h>
#include "car.h"

void pads_init(void);                   /* before the kernel starts, like the NetCart's */
void pads_poll(float dt);               /* once per frame */
void pads_poll_ahead(void);             /* shortly before that: reads while the game does other things */
bool pads_on(void);                     /* player 1's controller is there, through OPX */
bool pads_pressure(void);               /* its buttons measure how hard they are pressed */
const char *pads_name(void);
bool pads_analog(void);                 /* its triggers have a way to go; Switch pads' are on or off */
const char *pads_key(uint32_t button);  /* what is printed on an OPX_BTN_... */
/* the N64 buttons that this controller's stand for now, held and just pressed; as they were if nothing is touched */
void pads_buttons(joypad_buttons_t *held, joypad_buttons_t *pressed, bool driving);
bool pads_open(void);           /* photo mode: the button that stands for L, just pressed */
/* a text that names N64 buttons, with this controller's names if there is one; until the next call */
const char *pads_text(const char *s, bool driving);
/* the same for "A:", "B:", "START:", "PRESS START" and "PRESS A", which mean one thing everywhere; hud_text() does this itself */
const char *pads_hint(const char *s);
extern bool pads_driving;               /* the player drives, as pads_buttons() was told: not in a menu */
bool pads_drive(carinput_t *in);        /* fills in pedals and steering; false: nothing touched, in is as it was */
bool pads_horn(void);                   /* the left stick is pressed in: only these controllers have a horn */
void pads_rumble(float heavy, float light);     /* 0 to 1, until the next call */
#endif
