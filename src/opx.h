/*
 * libopx: the driver for N64 games that use OPX (protocol 0.1).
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
