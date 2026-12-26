#include <math.h>
#include "opx.h"
#include "pads.h"

#define FULL_PRESS 200          /* of 255: a thumb need not press as hard as it can for full gas */
#define HOLD .25f               /* s: port 1 can be a frame behind, and there the triggers are Z and R */

static int slot = -1; static carinput_t now; static float touched; static bool shift_held;

/* the part of a trigger or a stick beyond its slack, 0 to 1 */
static float past(float v, float slack) { return v <= slack ? 0 : fminf(1, (v - slack) / (1 - slack)); }

static float trigger(uint32_t axis, uint32_t button)
{
    if (opx_get_device_info(slot)->axes & axis) return past(opx_get_axis(slot, axis) / 65535.0f, .06f);
    return opx_get_button(slot, button);
}

/* by how hard it is pressed, if the controller measures that */
static float button(uint32_t which, int index)
{
    const int p = opx_get_pressure(slot, index);
    return p == OPX_NOT_SUPPORTED ? opx_get_button(slot, which) : past((float)p / FULL_PRESS, .04f);
}

void pads_init(void) { opx_init(); }
void pads_poll_ahead(void) { opx_poll_ahead(); }
bool pads_on(void) { return slot >= 0; }
const char *pads_name(void) { return pads_on() ? opx_get_device_info(slot)->name : ""; }
bool pads_pressure(void) { return pads_on() && opx_get_pressure(slot, OPX_PRESSURE_SOUTH) != OPX_NOT_SUPPORTED; }

void pads_poll(float dt)
{
    if (!opx_detect()) { slot = -1; return; }
    opx_poll(); slot = -1; touched -= dt; now = (carinput_t){ 0 };
    for (int s = 0; s < OPX_SLOTS && slot < 0; s++) if (opx_get_n64_port(s) == 1 && opx_get_device_info(s)->type == OPX_TYPE_GAMEPAD) slot = s;
    if (slot < 0) { touched = 0; return; }

    const float x = opx_get_axis(slot, OPX_AXIS_LX) / 32767.0f, a = past(fabsf(x), .15f), turn = .45f * a + .55f * a * a;      /* the N64 stick's curve */
    const bool l1 = opx_get_button(slot, OPX_BTN_L1);
    now.steer = x < 0 ? turn : -turn;
    now.throttle = fmaxf(trigger(OPX_AXIS_RT, OPX_BTN_R2), button(OPX_BTN_SOUTH, OPX_PRESSURE_SOUTH));
    now.brake = fmaxf(trigger(OPX_AXIS_LT, OPX_BTN_L2), button(OPX_BTN_WEST, OPX_PRESSURE_WEST));
    now.handbrake = l1; now.nitro = opx_get_button(slot, OPX_BTN_R1); now.up = l1 && !shift_held; shift_held = l1;
    if (turn > 0 || now.throttle > 0 || now.brake > 0 || l1 || now.nitro) touched = HOLD;
}

bool pads_drive(carinput_t *in)
{
    if (!pads_on() || touched <= 0) return false;
    *in = now; return true;
}

void pads_rumble(float heavy, float light)
{
    static int sent = -1; static uint8_t to;
    if (!pads_on()) { sent = -1; return; }
    if (!(opx_get_device_info(slot)->feedback & (OPX_FB_LARGE | OPX_FB_SMALL))) return;
    /* in sixteenths, so that it is sent only when it can be felt */
    const int h = fminf(1, heavy) * 15 + .5f, l = fminf(1, light) * 15 + .5f, connection = opx_get_device_info(slot)->connection;
    if (sent == h * 16 + l && to == (uint8_t)(slot * 31 + connection)) return;
    sent = h * 16 + l; to = slot * 31 + connection; opx_set_rumble(slot, h * 4369, l * 4369);
}
