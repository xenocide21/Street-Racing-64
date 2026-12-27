/* libopx for libdragon, see opx.h. SPDX-License-Identifier: MIT */
#include <libdragon.h>
#include <string.h>
#include "opx.h"

#define PI_STATUS   ((volatile uint32_t*)0xA4600010)
#define PI_DOM2     ((volatile uint32_t*)0xA4600024)    /* latency, pulse width, page size, release */
#define MISSES      30                                  /* bad reads in a row until OPX counts as gone */

static bool present;
static bool ahead;                                      /* a snapshot is on its way */
static int misses;
static opx_snapshot_t incoming __attribute__((aligned(16)));
static opx_snapshot_t snap;
static opx_info_t info[OPX_SLOTS] __attribute__((aligned(16)));
static opx_feedback_t outgoing __attribute__((aligned(16)));
static uint32_t running;                                /* slots with feedback to keep alive */

static uint32_t rd(uint32_t reg) { return io_read(OPX_BASE + reg); }
static void wr(uint32_t reg, uint32_t value)
{
    io_write(OPX_BASE + reg, value);
    /* leave the bus idle: with libdragon's kernel running, a DMA started now
     * could otherwise wait for an interrupt that never comes */
    while (*PI_STATUS & 3) {}
}

/* not dma_read() and dma_write(): they force the address above 0x10000000 */
static void fetch(void* to, uint32_t offset, int size)
{
    data_cache_hit_writeback_invalidate(to, size);
    dma_read_async(to, OPX_BASE + offset, size);
}

static void forget(void)
{
    present = ahead = false; misses = 0; running = 0;
    memset(&snap, 0, sizeof snap);
    memset(info, 0, sizeof info);
}

bool opx_init(void)
{
    forget();
    PI_DOM2[0] = 0x05; PI_DOM2[1] = 0x0C; PI_DOM2[2] = 0x0D; PI_DOM2[3] = 0x02;
    wr(OPX_REG_KEY, OPX_KEY_1);
    wr(OPX_REG_KEY, OPX_KEY_2);
    /* an empty bus gives the address back, so neither can match by accident */
    if (rd(OPX_REG_ID) != OPX_ID || rd(OPX_REG_ID_INV) != OPX_ID_INV) return false;
    if (rd(OPX_REG_VERSION) >> 24 != OPX_PROTOCOL_MAJOR) { wr(OPX_REG_KEY, OPX_KEY_LOCK); return false; }
    present = true;
    return true;
}

void opx_shutdown(void)
{
    if (present) wr(OPX_REG_KEY, OPX_KEY_LOCK);         /* locking stops the feedback */
    forget();
}

bool opx_detect(void) { return present; }
uint32_t opx_get_version(void) { return present ? rd(OPX_REG_VERSION) : 0; }
uint32_t opx_get_capabilities(void) { return present ? rd(OPX_REG_CAPS) : 0; }

/* The information area has no latch: a record counts only when its two
 * connection counts agree with each other and with the snapshot. */
static void refresh_info(void)
{
    bool stale = false;
    for (int s = 0; s < OPX_SLOTS; s++) {
        if (info[s].connection == snap.slot[s].connection && info[s].type == snap.slot[s].type) continue;
        running &= ~(1u << s);                          /* what was set was for another device */
        stale = true;
    }
    if (!stale) return;
    fetch(info, OPX_AREA_INFO, sizeof info);
    dma_wait();
    for (int s = 0; s < OPX_SLOTS; s++) {
        if (info[s].connection == info[s].connection_end && info[s].connection == snap.slot[s].connection
            && info[s].type == snap.slot[s].type) continue;
        memset(&info[s], 0, sizeof info[s]);            /* changed just now: empty until the next poll */
        memset(&snap.slot[s], 0, sizeof snap.slot[s]);
        snap.header.connected &= ~(1u << s);
    }
}

void opx_poll_ahead(void)
{
    if (!present || ahead) return;
    fetch(&incoming, OPX_AREA_SNAPSHOT, sizeof incoming);
    ahead = true;
}

bool opx_poll(void)
{
    if (!present) return false;
    opx_poll_ahead();
    dma_wait();
    ahead = false;
    if (incoming.header.sequence != incoming.header.sequence_end) {
        if (++misses >= MISSES) forget();
        return false;
    }
    misses = 0;
    snap = incoming;
    refresh_info();
    running &= snap.header.connected;
    if (running) wr(OPX_REG_FEEDBACK_GO, running);
    return true;
}

bool opx_connected(int slot) { return (unsigned)slot < OPX_SLOTS && (snap.header.connected >> slot & 1); }
int opx_get_device_count(void) { return __builtin_popcount(snap.header.connected); }

int opx_find_device(int type, int from)
{
    for (int s = from < 0 ? 0 : from; s < OPX_SLOTS; s++) if (opx_connected(s) && snap.slot[s].type == type) return s;
    return -1;
}

const opx_info_t* opx_get_device_info(int slot) { return opx_connected(slot) ? &info[slot] : NULL; }
const opx_record_t* opx_get_device(int slot) { return opx_connected(slot) ? &snap.slot[slot] : NULL; }
int opx_get_n64_port(int slot) { return opx_connected(slot) ? info[slot].port : 0; }

int opx_get_model(int slot) { return opx_connected(slot) ? info[slot].model : OPX_MODEL_UNKNOWN; }
int opx_get_family(int slot) { return opx_connected(slot) ? info[slot].family : OPX_FAMILY_UNKNOWN; }

const char* opx_button_name(int slot, uint32_t button)
{
    /* bits 0 to 17; select, start and the last one differ between models */
    static const char* const names[3][18] = {
        { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "UP", "DOWN", "LEFT", "RIGHT", "BACK", "START", "LS", "RS", "GUIDE", "SHARE" },
        { "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "UP", "DOWN", "LEFT", "RIGHT", "SELECT", "START", "L3", "R3", "PS", "TOUCHPAD" },
        { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "UP", "DOWN", "LEFT", "RIGHT", "MINUS", "PLUS", "L STICK", "R STICK", "HOME", "CAPTURE" },
    };
    int bit = button ? __builtin_ctz(button) : 32, family = opx_get_family(slot);
    if (bit == 18 || bit == 19) return bit == 18 ? "SHIFT UP" : "SHIFT DOWN";
    if (bit > 19) return "?";
    switch (opx_get_model(slot)) {
    case OPX_MODEL_XBOX:
        if (bit == 4 || bit == 5) return bit == 4 ? "WHITE" : "BLACK";
        if (bit == 6 || bit == 7) return bit == 6 ? "L" : "R";
        break;
    case OPX_MODEL_XBOX_ONE: case OPX_MODEL_XBOX_ONE_S: case OPX_MODEL_XBOX_SERIES: case OPX_MODEL_XBOX_ELITE: case OPX_MODEL_XBOX_ELITE_2:
    case OPX_MODEL_XBOX_ADAPTIVE: case OPX_MODEL_STEAM_DECK: case OPX_MODEL_STEAM_2:
        if (bit == 12 || bit == 13) return bit == 12 ? "VIEW" : "MENU";
        break;
    case OPX_MODEL_STADIA:
        if (bit == 12 || bit == 13) return bit == 12 ? "OPTIONS" : "MENU";
        break;
    case OPX_MODEL_PS4:
        if (bit == 12 || bit == 13) return bit == 12 ? "SHARE" : "OPTIONS";
        break;
    case OPX_MODEL_PS5: case OPX_MODEL_PS5_EDGE: case OPX_MODEL_PS5_ACCESS:
        if (bit == 12 || bit == 13) return bit == 12 ? "CREATE" : "OPTIONS";
        break;
    }
    return names[family == OPX_FAMILY_PLAYSTATION ? 1 : family == OPX_FAMILY_NINTENDO ? 2 : 0][bit];
}

uint32_t opx_missing(int slot, const opx_need_t* need)
{
    const opx_info_t* d = opx_get_device_info(slot);
    if (!d) return OPX_MISSING_DEVICE;
    uint32_t out = 0;
    if (need->type && d->type != need->type) out |= OPX_MISSING_TYPE;
    if (need->family && d->family != need->family) out |= OPX_MISSING_MODEL;
    if (need->models) {
        const uint16_t* m = need->models;
        while (*m && *m != d->model) m++;
        if (!*m) out |= OPX_MISSING_MODEL;
    }
    if (need->buttons & ~d->buttons) out |= OPX_MISSING_BUTTONS;
    if (need->axes & ~d->axes) out |= OPX_MISSING_AXES;
    if (need->pressure & ~d->pressure) out |= OPX_MISSING_PRESSURE;
    if (need->feedback & ~d->feedback) out |= OPX_MISSING_FEEDBACK;
    return out;
}

int opx_find(const opx_need_t* need, int from)
{
    for (int s = from < 0 ? 0 : from; s < OPX_SLOTS; s++) if (!opx_missing(s, need)) return s;
    return -1;
}

/* the record, if it has the layout of a gamepad */
static const opx_record_t* pad(int slot)
{
    const opx_record_t* r = opx_get_device(slot);
    return r && (r->type == OPX_TYPE_GAMEPAD || r->type == OPX_TYPE_WHEEL || r->type == OPX_TYPE_FLIGHT) ? r : NULL;
}

bool opx_get_button(int slot, uint32_t button)
{
    const opx_record_t* r = pad(slot);
    return r && (r->pad.buttons & button);
}

int opx_get_axis(int slot, uint32_t axis)
{
    const opx_record_t* r = pad(slot);
    if (!r || !(info[slot].axes & axis)) return 0;
    switch (axis) {
    case OPX_AXIS_LX:        return r->pad.lx;
    case OPX_AXIS_LY:        return r->pad.ly;
    case OPX_AXIS_RX:        return r->pad.rx;
    case OPX_AXIS_RY:        return r->pad.ry;
    case OPX_AXIS_LT:        return r->pad.lt;
    case OPX_AXIS_RT:        return r->pad.rt;
    case OPX_AXIS_STEER:     return r->pad.steer;
    case OPX_AXIS_ACCEL:     return r->pad.accel;
    case OPX_AXIS_BRAKE:     return r->pad.brake;
    case OPX_AXIS_CLUTCH:    return r->pad.clutch;
    case OPX_AXIS_HANDBRAKE: return r->pad.handbrake;
    case OPX_AXIS_SHIFTER:   return r->pad.gear;
    default:                 return 0;
    }
}

int opx_get_pressure(int slot, int index)
{
    const opx_record_t* r = pad(slot);
    if (!r || (unsigned)index >= OPX_PRESSURE_COUNT || !(info[slot].pressure >> index & 1)) return OPX_NOT_SUPPORTED;
    return r->pad.pressure[index];
}

void opx_set_force_feedback(int slot, const opx_feedback_t* feedback)
{
    if (!opx_connected(slot)) return;
    static const opx_feedback_t none;
    outgoing = *feedback;
    data_cache_hit_writeback(&outgoing, sizeof outgoing);
    dma_write_raw_async(&outgoing, OPX_BASE + OPX_AREA_FEEDBACK + slot * sizeof outgoing, sizeof outgoing);
    dma_wait();
    wr(OPX_REG_FEEDBACK_GO, 1u << slot);
    if (memcmp(feedback, &none, sizeof none)) running |= 1u << slot; else running &= ~(1u << slot);
}

void opx_set_rumble(int slot, uint16_t large, uint16_t small)
{
    opx_feedback_t f = { .large = large, .small = small };
    opx_set_force_feedback(slot, &f);
}
