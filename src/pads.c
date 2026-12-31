#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "opx.h"
#include "pads.h"

#define FULL_PRESS 200          /* of 255: a thumb need not press as hard as it can for full gas */
#define HOLD .25f               /* s: port 1 can be a frame behind, and there the triggers are Z and R */

static int slot = -1; static carinput_t now; static float touched; static uint32_t down, fresh;     /* the pad in use; its buttons, and those just pressed */
static bool plain;              /* A, B and START are called just that */
bool pads_driving;

/* triggers and the right stick as buttons, beside OPX's own bits */
#define B_LT (1u << 24)
#define B_RT (1u << 25)
#define B_RUP (1u << 26)
#define B_RDOWN (1u << 27)
#define B_RLEFT (1u << 28)
#define B_RRIGHT (1u << 29)

/* the part of a trigger or a stick beyond its slack, 0 to 1 */
static float past(float v, float slack) { return v <= slack ? 0 : fminf(1, (v - slack) / (1 - slack)); }

static float trigger(int s, uint32_t axis, uint32_t button)
{
    if (opx_get_device_info(s)->axes & axis) return past(opx_get_axis(s, axis) / 65535.0f, .06f);
    return opx_get_button(s, button);
}
#define GAS(s) trigger(s, OPX_AXIS_RT, OPX_BTN_R2)
#define BRAKE(s) trigger(s, OPX_AXIS_LT, OPX_BTN_L2)

/* the buttons, with the triggers and the right stick as such */
static uint32_t buttons(int s)
{
    const int rx = opx_get_axis(s, OPX_AXIS_RX), ry = opx_get_axis(s, OPX_AXIS_RY), half = 16384;
    return (opx_get_device(s)->pad.buttons & 0xffff) | (GAS(s) > .5f) * B_RT | (BRAKE(s) > .5f) * B_LT | (ry > half) * B_RUP | (ry < -half) * B_RDOWN | (rx < -half) * B_RLEFT | (rx > half) * B_RRIGHT;
}
/* how far its stick or a trigger is moved */
static float moved(int s) { return fmaxf(past(abs(opx_get_axis(s, OPX_AXIS_LX)) / 32767.0f, .15f), fmaxf(GAS(s), BRAKE(s))); }
static bool is_ours(int s) { return opx_get_n64_port(s) == 1 && opx_get_device_info(s)->type == OPX_TYPE_GAMEPAD; }

/* Several gamepads can be player 1's: the one in use counts, with its own layout and names. Another takes over with a button
   while this one has none held (its stick may drift), or with its stick or a trigger while this one is at rest */
static void pick(void)
{
    static uint32_t held[OPX_SLOTS]; uint32_t bits[OPX_SLOTS] = { 0 }; int to = slot >= 0 && is_ours(slot) ? slot : -1;
    for (int s = 0; s < OPX_SLOTS; s++) if (is_ours(s)) { bits[s] = buttons(s); if (to < 0) to = s; }
    if (to >= 0 && !bits[to]) {
        const bool rests = moved(to) <= 0; const int from = to;
        for (int s = 0; s < OPX_SLOTS; s++) if (s != from && is_ours(s) && (bits[s] & ~held[s] || (rests && moved(s) > .1f))) { to = s; break; }
    }
    if (to != slot && slot >= 0 && opx_get_device_info(slot)) opx_set_rumble(slot, 0, 0);
    slot = to; down = to < 0 ? 0 : bits[to]; fresh = to < 0 ? 0 : down & ~held[to]; memcpy(held, bits, sizeof held);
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
const char *pads_key(uint32_t button) { return opx_button_name(slot, button); }
bool pads_analog(void) { return pads_on() && (opx_get_device_info(slot)->axes & OPX_AXIS_RT); }
/* A chooses and B goes back, wherever this controller has them: on Nintendo's they are the other way round */
static uint32_t choose(void) { return opx_get_family(slot) == OPX_FAMILY_NINTENDO ? OPX_BTN_EAST : OPX_BTN_SOUTH; }
static uint32_t back(void) { return OPX_BTN_SOUTH + OPX_BTN_EAST - choose(); }
const char *pads_name(void) { return pads_on() ? opx_get_device_info(slot)->name : ""; }
bool pads_pressure(void) { return pads_on() && opx_get_pressure(slot, OPX_PRESSURE_SOUTH) != OPX_NOT_SUPPORTED; }

void pads_poll(float dt)
{
    if (!opx_detect()) { slot = -1; return; }
    opx_poll(); touched -= dt; now = (carinput_t){ 0 }; pick();
    if (slot < 0) { touched = 0; return; }
    plain = !strcmp(pads_key(choose()), "A") && !strcmp(pads_key(back()), "B") && !strcmp(pads_key(OPX_BTN_START), "START");

    const float x = opx_get_axis(slot, OPX_AXIS_LX) / 32767.0f, a = past(fabsf(x), .15f), turn = .45f * a + .55f * a * a;      /* the N64 stick's curve */
    const float gas = GAS(slot), brake = BRAKE(slot); const bool soft = pads_pressure();
    now.steer = x < 0 ? turn : -turn;
    now.throttle = soft ? fmaxf(gas, button(OPX_BTN_SOUTH, OPX_PRESSURE_SOUTH)) : gas;
    now.brake = soft ? fmaxf(brake, button(OPX_BTN_WEST, OPX_PRESSURE_WEST)) : brake;
    now.handbrake = down & OPX_BTN_L1; now.nitro = down & OPX_BTN_R1; now.up = fresh & OPX_BTN_L1;
    if (turn > 0 || now.throttle > 0 || now.brake > 0 || down) touched = HOLD;
}

bool pads_horn(void) { return slot >= 0 && down & OPX_BTN_L3; }

/* what the controller's buttons are on an N64 one */
static joypad_buttons_t as_n64(uint32_t b, bool driving)
{
    const bool free = !pads_pressure();         /* A and X are no pedals */
    joypad_buttons_t n = { 0 };
    n.start = !!(b & OPX_BTN_START); n.r = !!(b & (OPX_BTN_R1 | B_RT)); n.z = !!(b & B_LT);
    n.d_up = !!(b & OPX_BTN_UP); n.d_down = !!(b & OPX_BTN_DOWN); n.d_left = !!(b & OPX_BTN_LEFT); n.d_right = !!(b & OPX_BTN_RIGHT);
    n.c_up = !!(b & (OPX_BTN_NORTH | B_RUP)); n.c_down = !!(b & B_RDOWN); n.c_left = !!(b & (OPX_BTN_SELECT | B_RLEFT)); n.c_right = !!(b & B_RRIGHT);
    if (free && (b & OPX_BTN_WEST)) n.c_left = 1;               /* also in menus: it closes the map that it opened */
    if (driving) { n.c_down |= !!(b & OPX_BTN_EAST); if (free && (b & OPX_BTN_SOUTH)) n.c_right = 1; }
    else { n.a = !!(b & choose()); n.b = !!(b & back()); }
    return n;
}

void pads_buttons(joypad_buttons_t *held, joypad_buttons_t *pressed, bool driving)
{
    pads_driving = driving; if (!pads_on() || touched <= 0) return;
    *held = as_n64(down, driving); *pressed = as_n64(fresh, driving);
}

bool pads_open(void) { return pads_on() && touched > 0 && (fresh & OPX_BTN_L1); }

const char *pads_text(const char *s, bool driving)
{
    if (!pads_on()) return s;
    const bool free = !pads_pressure();
    const char *const NAME[][2] = { { "C LEFT", pads_key(free ? OPX_BTN_WEST : OPX_BTN_SELECT) }, { "C RIGHT", free ? pads_key(OPX_BTN_SOUTH) : "R STICK RIGHT" }, { "C UP", pads_key(OPX_BTN_NORTH) }, { "C DOWN", pads_key(OPX_BTN_EAST) },
        { "C BUTTONS", "R STICK" }, { "L OR Z", pads_key(OPX_BTN_L1) }, { "Z", pads_key(driving ? OPX_BTN_L1 : OPX_BTN_L2) }, { "R", pads_key(OPX_BTN_R1) } };
    static char out[96]; int n = 0;
    for (const char *at = s; *at && n < (int)sizeof out - 16;) {
        const char *to = NULL; int len = 0;
        if (at == s || !isalnum((int)at[-1])) for (int k = 0; k < 8 && !to; k++) { len = strlen(NAME[k][0]); if (!strncmp(at, NAME[k][0], len) && !isalnum((int)at[len])) to = NAME[k][1]; }
        if (to) { strcpy(out + n, to); n += strlen(to); at += len; } else out[n++] = *at++;
    }
    out[n] = 0; return out;
}

const char *pads_hint(const char *s)
{
    if (!pads_on() || plain) return s;
    const char *const NAME[][2] = { { "A:", pads_key(choose()) }, { "B:", pads_key(back()) }, { "START:", pads_key(OPX_BTN_START) }, { "PRESS START", pads_key(OPX_BTN_START) }, { "PRESS A", pads_key(choose()) } };
    static char out[96]; int n = 0; bool any = false;
    for (const char *at = s; *at;) {
        int k = 5, len = 0;
        if (strchr("ABPS", *at) && (at == s || !isalnum((int)at[-1]))) for (k = 0; k < 5; k++) { len = strlen(NAME[k][0]); if (!strncmp(at, NAME[k][0], len) && !isalnum((int)at[len])) break; }
        if (n > (int)sizeof out - 24) return s;
        if (k < 5) { n += sprintf(out + n, k > 2 ? "PRESS %s" : "%s:", NAME[k][1]); at += len; any = true; } else out[n++] = *at++;
    }
    if (!any) return s;
    out[n] = 0;
    /* longer names: the gaps between the hints give way */
    for (char *gap; (gap = strstr(out, "   ")); ) memmove(gap, gap + 1, strlen(gap));
    return out;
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
