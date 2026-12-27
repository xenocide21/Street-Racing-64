/*
 * libopx: the driver for N64 games that use OPX (protocol 0.2).
 *
 * Add opx.c, opx.h and opx_protocol.h to a libdragon game, then:
 *
 *   opx_init();                                  // once, at the start
 *   if (opx_poll()) {                            // once per frame
 *       int gas = opx_get_axis(0, OPX_AXIS_RT);              // 0 to 65535
 *       int push = opx_get_pressure(0, OPX_PRESSURE_SOUTH);  // 0 to 255, or OPX_NOT_SUPPORTED
 *       opx_set_rumble(0, 30000, 0);
 *   }
 *
 * Every function may be called without an OPX: it then says so, or does
 * nothing. Slots go from 0 to 7. Read the ordinary controller as before for
 * players that have no OPX device.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef OPX_H
#define OPX_H

#include <stdbool.h>
#include <stdint.h>
#include "opx_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OPX_NOT_SUPPORTED (-1)

/* Unlocks OPX and checks for it. False if there is none, or if its protocol
 * is one this driver does not know. May be called again later. It sets the
 * PI's timing for domain 2 to the usual values for save chips. */
bool opx_init(void);
/* Stops all feedback and locks OPX. */
void opx_shutdown(void);
/* True after a successful opx_init(), until OPX stops answering. */
bool opx_detect(void);
uint32_t opx_get_version(void);         /* the VERSION register, 0 without OPX */
uint32_t opx_get_capabilities(void);    /* the CAPS register, 0 without OPX */

/* Reads the state of every device; the functions below answer from it. Call it
 * once per frame. It also keeps feedback running: OPX stops the motors by
 * itself when a game no longer calls. False if there is nothing new to use. */
bool opx_poll(void);
/* Optional: starts reading without waiting, and the next opx_poll() takes what
 * this read. Call it a little before opx_poll(), for example when the picture
 * is done, and OPX costs the game almost no time. */
void opx_poll_ahead(void);

int  opx_get_device_count(void);
bool opx_connected(int slot);
/* 0 to 7 for the first device of this kind (OPX_TYPE_...) from a slot on, or -1 */
int  opx_find_device(int type, int from);
/* What the device is and has; NULL for an empty slot */
const opx_info_t* opx_get_device_info(int slot);
/* Its complete last record; NULL for an empty slot */
const opx_record_t* opx_get_device(int slot);
/* The controller port, 1 to 4, at which OPX also plays this device as a normal
 * N64 controller; 0 for none. Do not read that port as another player. */
int  opx_get_n64_port(int slot);

/* Which controller it is: OPX_MODEL_..., or 0 if OPX does not know. A pad of
 * another brand has the model it behaves as, and its own name in the device
 * information. */
int  opx_get_model(int slot);
int  opx_get_family(int slot);                      /* OPX_FAMILY_... */
/* What is printed on this controller, for hints on the screen: "A", "CROSS",
 * "RB", "R1", "ZR". For an unknown controller the names of an Xbox pad. */
const char* opx_button_name(int slot, uint32_t button);     /* one OPX_BTN_... */

/* What a game asks of a controller. Whatever is left at 0 does not matter:
 *
 *   static const opx_need_t need = { .axes = OPX_AXIS_RX | OPX_AXIS_RY };   // a second stick
 *   int pad = opx_find(&need, 0);                                           // -1: nobody has one
 *
 * Ask for what the game uses rather than for models: then controllers that do
 * not exist yet work as well. */
typedef struct {
    uint8_t  type;              /* OPX_TYPE_... */
    uint8_t  family;            /* OPX_FAMILY_... */
    uint16_t axes;              /* OPX_AXIS_..., all of them */
    uint32_t buttons;           /* OPX_BTN_..., all of them */
    uint16_t pressure;          /* bits 1 << OPX_PRESSURE_...: measured, not on or off */
    uint16_t feedback;          /* OPX_FB_..., all of them */
    const uint16_t* models;     /* any of these OPX_MODEL_..., with a 0 at the end */
} opx_need_t;

/* why a controller does not do, to tell the player */
#define OPX_MISSING_DEVICE      (1u << 0)       /* empty slot, or no OPX */
#define OPX_MISSING_TYPE        (1u << 1)
#define OPX_MISSING_MODEL       (1u << 2)       /* not one of the models, or of the family */
#define OPX_MISSING_BUTTONS     (1u << 3)
#define OPX_MISSING_AXES        (1u << 4)
#define OPX_MISSING_PRESSURE    (1u << 5)
#define OPX_MISSING_FEEDBACK    (1u << 6)
uint32_t opx_missing(int slot, const opx_need_t* need);     /* 0: it has everything */
int  opx_find(const opx_need_t* need, int from);            /* first slot that has everything, or -1 */

/* Gamepads, wheels and flight sticks */
bool opx_get_button(int slot, uint32_t button);     /* OPX_BTN_... */
/* One OPX_AXIS_...: sticks and steering -32768 to 32767, triggers and pedals 0
 * to 65535, the shifter -1 to 8. 0 if the device has no such axis: its
 * information says which it has. */
int  opx_get_axis(int slot, uint32_t axis);
/* 0 to 255, or OPX_NOT_SUPPORTED if the controller does not measure it */
int  opx_get_pressure(int slot, int index);         /* OPX_PRESSURE_... */

/* Both last until the next call for the slot. All zero stops. */
void opx_set_rumble(int slot, uint16_t large, uint16_t small);
void opx_set_force_feedback(int slot, const opx_feedback_t* feedback);

#ifdef __cplusplus
}
#endif
#endif
