/*
 * The NetCart, as src/netcart.c finds it in the cartridge slot: its registers and packet memory. After the reference model of N64-NetCart
 * (reference-emulator/src/netcart_dev.c, MIT). The other half, which speaks with the other players, is page/netcart-esp32.js, the same as in
 * NetCart Desktop; it comes in through the nc_ functions below.
 *
 * On the network everybody is an N64: numbers have their highest byte first there. turn() turns what goes out and what comes in.
 */
#include <libdragon.h>
#include <emscripten.h>
#include <stddef.h>
#include <string.h>
#include "car.h"
#include "garage.h"
#include "netcart.h"
#include "netplay.h"
#include "race.h"
#include "traffic.h"

#define SLOTS 4
#define MTU 1400
enum { R_KEY = 0x00, R_ID = 0x04, R_VERSION = 0x08, R_CAPS = 0x0C, R_STATUS = 0x10, R_CONTROL = 0x14, R_SESSION = 0x18, R_RTT = 0x1C, R_CMD = 0x20, R_ARG0 = 0x24, R_ARG1 = 0x28, R_RESULT = 0x2C, R_ERROR = 0x30, R_GAME_ID = 0x34, R_GAME_VER = 0x38,
       R_TX_DEST = 0x40, R_TX_LEN = 0x44, R_TX_GO = 0x48, R_TX_FREE = 0x4C, R_RX_COUNT = 0x50, R_RX_SRC = 0x54, R_RX_LEN = 0x58, R_RX_POP = 0x5C, R_LOBBY_COUNT = 0x60, W_TX = 0x1000, W_RX = 0x1800, W_INFO = 0x2000, W_PARAM = 0x2800 };
enum { EV_TX = 1, EV_CMD = 2, EV_RXPOP = 4, EV_LOCK = 8, EV_RESET = 16, EV_CTRL = 32 };
typedef struct { uint32_t peer, len; uint8_t data[MTU]; } slot_t;
static struct {
    bool open, busy, error_flag, info_changed; int stage;
    uint32_t esp, session, rtt, result, error, id, ver, cmd, arg0, arg1, dest, len, lobbies, backlog, events, tx_head, tx_tail, rx_head, rx_tail;
    uint8_t window[0x800], info[0x800], param[0x100]; slot_t tx[SLOTS], rx[SLOTS];
} n = { .events = EV_RESET | EV_LOCK };

static uint32_t waiting(void) { return n.rx_head - n.rx_tail; }
static void wrong(int code) { n.error = code; n.error_flag = true; }

uint32_t net_io_read(uint32_t a)
{
    if (!n.open) return (a & 0xffff) * 0x10001;
    const slot_t *r = &n.rx[n.rx_tail % SLOTS];
    switch (a & 0xffff) {
    case R_ID: return 0x4e455443;
    case R_VERSION: return 1;
    case R_CAPS: return 4 | MTU << 4 | SLOTS << 16 | SLOTS << 24;
    case R_STATUS: return (n.esp & 7) | !!waiting() << 3 | (n.tx_head - n.tx_tail >= SLOTS) << 4 | n.busy << 5 | n.error_flag << 6 | n.info_changed << 7;
    case R_SESSION: return n.session;
    case R_RTT: return n.rtt;
    case R_RESULT: return n.result;
    case R_ERROR: return n.error;
    case R_TX_FREE: return SLOTS - (n.tx_head - n.tx_tail);
    case R_RX_COUNT: return waiting() + n.backlog;
    case R_RX_SRC: return waiting() ? r->peer : 0;
    case R_RX_LEN: return waiting() ? r->len : 0;
    case R_LOBBY_COUNT: return n.lobbies;
    }
    return 0;
}

void net_io_write(uint32_t a, uint32_t v)
{
    a &= 0xffff;
    if (a == R_KEY) {
        if (v == 0xffffffff) { if (n.open) n.events |= EV_LOCK; n.open = false; n.stage = 0; }
        else if (v == 0x4e455443) n.stage = 1;
        else if (v == 0x41525433 && n.stage == 1) { if (!n.open) n.events |= EV_LOCK; n.open = true; n.stage = 0; }
        else n.stage = 0;
        return;
    }
    if (n.open) switch (a) {
    case R_CONTROL: if (v & 1) n.events |= EV_RESET; if (v & 2) { n.error_flag = false; n.events |= EV_CTRL; } if (v & 4) n.info_changed = false; break;
    case R_CMD: if (n.busy) { n.result = 1; break; } n.cmd = v; n.busy = true; n.result = 0; n.events |= EV_CMD; break;
    case R_ARG0: n.arg0 = v; break;
    case R_ARG1: n.arg1 = v; break;
    case R_GAME_ID: n.id = v; break;
    case R_GAME_VER: n.ver = v; break;
    case R_TX_DEST: n.dest = v & 255; break;
    case R_TX_LEN: n.len = v; break;
    case R_TX_GO: {
        if (n.len < 1 || n.len > MTU) { wrong(0x0a); break; } if (n.tx_head - n.tx_tail >= SLOTS) { wrong(0x0b); break; }
        slot_t *s = &n.tx[n.tx_head++ % SLOTS]; s->peer = n.dest; s->len = n.len; memcpy(s->data, n.window, n.len); n.events |= EV_TX; break; }
    case R_RX_POP: if (waiting()) { n.rx_tail++; n.events |= EV_RXPOP; } break;
    }
}

/* out: from memory into the cart */
void net_dma(void *ram, uint32_t a, int size, bool out)
{
    a &= 0xffff; if (!n.open) return;
    if (out) { if (a == W_TX && size <= 0x800) memcpy(n.window, ram, size); else if (a == W_PARAM && size <= 0x100) memcpy(n.param, ram, size); return; }
    if (a >= W_INFO && a + size <= W_INFO + 0x800) memcpy(ram, n.info + a - W_INFO, size);
    else if (a == W_RX && waiting()) memcpy(ram, n.rx[n.rx_tail % SLOTS].data, size > MTU ? MTU : size);
}

/* ---------------------------------------------------------------- the other half's side: numbers as in emu/netcart-esp32.js */
EMSCRIPTEN_KEEPALIVE void nc_enable(int on) { }          /* always plugged in: it is not there to be shared */
EMSCRIPTEN_KEEPALIVE uint32_t nc_events(void) { const uint32_t e = n.events; n.events = 0; return e; }
EMSCRIPTEN_KEEPALIVE uint32_t nc_get(int f) { switch (f) { case 0: return !n.open; case 1: return n.cmd; case 2: return n.arg0; case 3: return n.arg1; case 4: return n.id; case 5: return n.ver; case 11: return n.session; } return 0; }
EMSCRIPTEN_KEEPALIVE void nc_set(int f, uint32_t v)
{
    switch (f) { case 10: n.esp = v; break; case 11: n.session = v; break; case 12: n.rtt = v; break; case 13: n.result = v; n.busy = false; break; case 14: n.error = v; n.error_flag = v; break; case 15: n.lobbies = v; break; case 17: n.info_changed = v; break; case 18: n.backlog = v; break; }
}
EMSCRIPTEN_KEEPALIVE uint32_t nc_tx_take(uint8_t *to) { if (n.tx_head == n.tx_tail) return 0; const slot_t *s = &n.tx[n.tx_tail++ % SLOTS]; memcpy(to, s->data, s->len); return s->peer << 16 | s->len; }
EMSCRIPTEN_KEEPALIVE int nc_rx_put(uint32_t from, const uint8_t *p, uint32_t len) { if (len < 1 || len > MTU || waiting() >= SLOTS) return 0; slot_t *s = &n.rx[n.rx_head++ % SLOTS]; s->peer = from; s->len = len; memcpy(s->data, p, len); return 1; }
EMSCRIPTEN_KEEPALIVE void nc_rx_clear(void) { n.rx_tail = n.rx_head; n.backlog = 0; }
EMSCRIPTEN_KEEPALIVE void nc_info_write(uint32_t at, const uint8_t *p, uint32_t len) { if (at < 0x800) memcpy(n.info + at, p, len > 0x800 - at ? 0x800 - at : len); }
EMSCRIPTEN_KEEPALIVE void nc_param_read(uint8_t *to) { memcpy(to, n.param, sizeof n.param); }

/* ---------------------------------------------------------------- the packets of src/netplay.c, number by number: b(yte), h(alf), w(ord). Both ways are the same */
#define CAR "bbbbbbbbhhwwwwwwwwwww"
_Static_assert(sizeof(pk_traffic_t) == 16 && RACERS == 4, "the packets changed: see src/netplay.c");
static uint8_t *turn_by(uint8_t *p, const uint8_t *end, const char *f)
{
    for (; *f && p < end; f++) {
        const int size = *f == 'w' ? 4 : *f == 'h' ? 2 : 1; if (p + size > end) return NULL;
        for (int k = 0; k < size / 2; k++) { const uint8_t t = p[k]; p[k] = p[size - 1 - k]; p[size - 1 - k] = t; }
        p += size;
    }
    return p;
}
/* rail or loose: the union's halves are one byte pair in the rail, two of them single bytes, so it goes by the kind of car */
static uint8_t *turn_flow(uint8_t *p, const uint8_t *end, int cars)
{
    for (int k = 0; k < cars && p && p < end; k++) p = turn_by(p, end, p[0] & 2 /* B_LOOSE */ ? "bbbbhhhhhh" : "bbbbbbhbbbbbbbb");
    return p;
}
static void turn(uint8_t *b, int len)
{
    uint8_t *const end = b + len, *p;
    switch (b[0]) {
    case 'S': break;            /* bytes only */
    case 'O': turn_by(b + 8, end, "w"); break;
    case 'R': turn_by(b + 14, end, "hw"); break;
    case 'A': turn_by(b + 4, end, "h"); break;
    case 'C': for (p = turn_by(b + 6, end, "hw"); p && p < end; ) p = turn_by(p, end, CAR); break;
    case 'T': p = turn_by(b + 4, end, "w"); turn_flow(p, end, b[1]); break;
    case 'H': turn_flow(b + 8, end, 4); break;
    case 'D': for (p = turn_by(b + 4, end, "w"); p && p < end; ) p = turn_by(p, end, "bbbbwwww"); break;           /* NETCHECK's */
    case 'E': for (p = b + 4; p && p < end; ) p = turn_by(p, end, "w"); break;
    }
}
bool net_send_bytes(int dest, const void *data, int len); int net_recv_bytes(void *buf, int cap, int *src);
bool net_send(int dest, const void *data, int len) { static uint8_t b[NET_MTU]; if (len <= 0 || len > NET_MTU) return false; memcpy(b, data, len); turn(b, len); return net_send_bytes(dest, b, len); }
int net_recv(void *buf, int cap, int *src) { const int len = net_recv_bytes(buf, cap, src); if (len > 0) turn(buf, len); return len; }
