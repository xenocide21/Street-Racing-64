/* The console besides graphics and sound: files, time, controllers (as an OPX, so that pads have their triggers and rumble), the save chip. */
#include <libdragon.h>
#include <emscripten.h>
#include <malloc.h>
#include <string.h>
#include "netcart.h"
#include "hang.h"
#include "pads.h"
#include "opx.h"
#include "save.h"
#include "cine.h"
#include "game.h"
#include "race.h"
#include "front.h"

/* ---------------------------------------------------------------- files: all of them in one pack, which page/main.js puts into memory */
typedef struct { char name[40]; uint32_t at, size; } entry_t;
static const uint8_t *pack; static const entry_t *entry; static int entries;
EMSCRIPTEN_KEEPALIVE void web_pack(const uint8_t *p) { pack = p; memcpy(&entries, p + 4, 4); entry = (const entry_t *)(p + 8); }
static struct { const entry_t *e; uint32_t pos; } files[32];

static const entry_t *look_up(const char *f)
{
    if (!strncmp(f, "rom:", 4)) f += 4;
    for (int k = 0; k < entries; k++) if (!strcmp(entry[k].name, f)) return &entry[k];
    return NULL;
}
const void *web_file(const char *f, int *n) { const entry_t *e = look_up(f); assertf(e, "no %s", f); if (n) *n = e->size; return pack + e->at; }
int dfs_init(pi_addr_t base) { return DFS_ESUCCESS; }
int dfs_open(const char *f)
{
    const entry_t *e = look_up(f); if (!e) return DFS_ENOFILE;
    for (int k = 1; k < 32; k++) if (!files[k].e) { files[k].e = e; files[k].pos = 0; return k; }
    return DFS_ENOMEM;
}
int dfs_read(void *to, int size, int count, uint32_t h) { uint32_t n = size * count, left = files[h].e->size - files[h].pos; if (n > left) n = left; memcpy(to, pack + files[h].e->at + files[h].pos, n); files[h].pos += n; return n; }
int dfs_seek(uint32_t h, int off, int from) { files[h].pos = off + (from == SEEK_CUR ? files[h].pos : from == SEEK_END ? files[h].e->size : 0); return DFS_ESUCCESS; }
int dfs_close(uint32_t h) { files[h].e = NULL; return DFS_ESUCCESS; }
int dfs_size(uint32_t h) { return files[h].e->size; }
pi_addr_t dfs_rom_addr(const char *f) { return (uint32_t)web_file(f, NULL); }
void *asset_load(const char *f, int *n) { int size; const void *p = web_file(f, &size); void *to = memalign(16, size + 16); memcpy(to, p, size); if (n) *n = size; return to; }
void __asset_init_compression_lvl2(void) { }

/* ---------------------------------------------------------------- time and memory */
void timer_init(void) { }
kthread_t *kernel_init(void) { return NULL; }
void kthread_sleep(int64_t t) { }
int __boot_consoletype;
bool is_memory_expanded(void) { return true; }
uint64_t get_ticks_us(void) { return emscripten_get_now() * 1000; }
uint64_t get_ticks_ms(void) { return emscripten_get_now(); }
void *malloc_uncached(size_t n) { return memalign(16, n); }
void data_cache_hit_writeback(volatile const void *p, unsigned long n) { }
void data_cache_hit_writeback_invalidate(volatile void *p, unsigned long n) { }
void debug_assert_func_f(const char *file, int line, const char *func, const char *failed, const char *msg, ...)
{
    char why[256] = ""; if (msg) { va_list a; va_start(a, msg); vsnprintf(why, sizeof why, msg, a); va_end(a); }
    EM_ASM({ const T = p => { let s = ""; while (HEAPU8[p]) s += String.fromCharCode(HEAPU8[p++]); return s; }; Module.stopped(T($0) + ':' + $1 + ' ' + T($2) + ' ' + T($3)); }, file, line, failed, why); emscripten_force_exit(1); __builtin_trap();
}

char *vasnprintf(char *buf, size_t *n, const char *f, va_list a)
{
    va_list b; va_copy(b, a); const int len = vsnprintf(buf, *n, f, b); va_end(b); if (len >= (int)*n) { buf = malloc(len + 1); vsnprintf(buf, len + 1, f, a); }
    *n = len; return buf;
}

static float fps = 30, limit = 30;
EM_ASYNC_JS(void, js_turn, (double ms), { await Module.turn(ms); });
#ifdef SR_PC
void pc_frame(void); void pc_input(int *kind, int *keys, int32_t *buttons, bool wheel); uint32_t net_io_read(uint32_t a); void net_io_write(uint32_t a, uint32_t v); void net_dma(void *ram, uint32_t a, int n, bool out);
float web_limit(void);
#define demo_frame pc_frame
#define NET_WINDOW(a) ((a) >> 16 == 0x1fe0)
#else
void demo_frame(void);
#define NET_WINDOW(a) 0
#define net_io_read(a) 0
#define net_io_write(a, v)
#define net_dma(ram, a, n, out)
#endif
void web_wait_for_turn(void)
{
    demo_frame();
    
#ifdef SR_PC
    limit = web_limit();
#endif
    js_turn(1000 / limit); static double last; const double now = emscripten_get_now(); if (last && now > last) fps += (1000 / (now - last) - fps) * .1; last = now;
}
void display_set_fps_limit(float f) { limit = f; }
float display_get_fps(void) { return fps; }

/* ---------------------------------------------------------------- controllers. The game reads pads through opx.c; that finds an adapter here, whose first slot is the pad in use, or the keyboard */
enum { K_UP = 1, K_DOWN = 2, K_LEFT = 4, K_RIGHT = 8, K_OK = 16, K_BACK = 32, K_BRAKE = 64, K_NITRO = 128, K_MAP = 256, K_VIEW = 512, K_BEHIND = 1024, K_ACT = 2048, K_STEREO = 4096, K_FRAMES = 8192, K_Z = 16384, K_R = 32768, K_PAUSE = 65536, K_TRIAL = 131072, K_HORN = 262144, K_W = 524288, K_S = 1048576, K_A = 2097152, K_D = 4194304 };      /* page/input.js has the same list */
static struct { int32_t kind, keys, buttons, lx, ly, rx, ry, lt, rt, family, model, count; } in;      /* kind: 1 the keyboard, 2 a pad, 3 the buttons on a touch screen: those are keys too, and lx to ry are its two sticks */
EM_JS(void, js_input, (void *to), { Module.input.read(HEAP32, to >> 2); });
EM_JS(void, js_input_name, (char *to, int n), { const s = Module.input.name(); for (let k = 0; k < n; k++) HEAPU8[to + k] = k < s.length && k < n - 1 ? s.charCodeAt(k) : 0; });
EM_JS(void, js_rumble, (float a, float b), { Module.input.rumble(a, b); });
static opx_record_t rec; static opx_info_t about; static bool wheel;          /* driving: the arrows are wheel and pedals; if not, they move about */
volatile uint32_t web_pi[8];
EM_JS(void, js_scene, (int what), { Module.input.scene(what); });
bool web_keyboard(void) { return in.kind == 1; }
bool web_touch(void) { return in.kind == 3; }
bool web_photo;
static bool drag(void) { return race.state != RACE_OFF && race_drag(&EVENTS[race.event]); }
/* what page/touch.js needs to know to show the right buttons: 0 menus, 1 driving, 2 photo mode, 3 the film and the title, where a tap anywhere will do; and what else is there to press */
static void scene(void)
{
    static int was = -1; const int e = game.near >= 0 ? places[game.near].event : -1;
    const bool trial = wheel && game.mode == G_FREE && e >= 0 && race_trial(e) && game_may_enter(e);
    const int is = (cine_on() || (game.mode == G_FRONT && game.page == FRONT_TITLE) ? 3 : web_photo ? 2 : wheel) | (wheel && drag()) << 2 | trial << 3 | !!me.ride[me.cur].stereo << 4 | !!me.ride[me.cur].hydro << 5;
    if (is != was) js_scene(was = is);
}

#ifdef SR_PC
#define PICTURE THIRTIETHS
#else
#define PICTURE 1
#endif
static void keyboard(uint32_t k)
{
    static float turn; const int way = !!(k & K_RIGHT) - !!(k & K_LEFT), up = !!(k & K_UP) - !!(k & K_DOWN); uint32_t b = 0;
    /* what Enter and Escape mean goes by the page they were pressed on, for as long as they are held */
    static uint32_t was, ok, back; if (k & ~was & K_OK) ok = cine_on() || (game.mode == G_FRONT && !game.page) ? OPX_BTN_START : OPX_BTN_SOUTH; if (k & ~was & K_BACK) back = wheel ? OPX_BTN_START : OPX_BTN_EAST; was = k;
    if (k & K_OK && !(wheel && ok == OPX_BTN_SOUTH)) b |= ok; if (k & K_BACK) b |= back;
    const int lx = in.lx, ly = in.ly, rx = in.rx, ry = in.ry; const bool touch = in.kind == 3;
    in.lx = in.ly = in.lt = in.rt = in.rx = in.ry = 0;
    if (wheel) {
        /* a key is all or nothing: the wheel follows it, quicker back than out */
        const float to = way, step = (to == 0 || to * turn < 0 ? 7 : 3.6f) / 30 * PICTURE; turn = turn < to ? fminf(to, turn + step) : fmaxf(to, turn - step); in.lx = turn * 32767; if (touch) { in.lx = lx; turn = 0; }
        if (k & K_UP) in.rt = 65535; if (k & K_DOWN) in.lt = 65535;
        if (k & K_BRAKE) { b |= OPX_BTN_L1; in.ly = touch ? ly : up * 32767; }        /* for the hydraulics */
        if (k & K_NITRO) b |= OPX_BTN_R1; if (k & K_MAP) b |= OPX_BTN_WEST; if (k & K_VIEW) b |= OPX_BTN_NORTH; if (k & K_BEHIND) b |= OPX_BTN_EAST; if (k & K_ACT) b |= OPX_BTN_SOUTH;
        if (k & K_STEREO) b |= OPX_BTN_UP; if (k & K_TRIAL) b |= OPX_BTN_DOWN; if (k & K_HORN) b |= OPX_BTN_L3; if (k & K_PAUSE) b |= OPX_BTN_START;
    } else {
        turn = 0; in.lx = way * 32767; in.ly = up * 32767;
        if (web_photo) { if (k & K_TRIAL) b |= OPX_BTN_L1; if (k & K_HORN) b |= OPX_BTN_RIGHT; if (k & (K_W | K_A | K_S | K_D)) { in.lx = in.ly = 0; in.rx = (!!(k & K_D) - !!(k & K_A)) * 32767; in.ry = (!!(k & K_W) - !!(k & K_S)) * 32767; } }       /* the doors and the hydraulics; the letters move the camera */
        if (touch && web_photo) { in.lx = lx; in.ly = ly; in.rx = rx; in.ry = ry; }
        if (k & K_R) b |= OPX_BTN_R1; if (k & K_Z) in.lt = 65535; if (k & K_MAP) b |= OPX_BTN_WEST; if (k & K_VIEW) b |= OPX_BTN_NORTH; if (k & K_PAUSE) b |= OPX_BTN_START;
    }
    in.buttons = b;
}
void joypad_init(void) { }
void joypad_poll(void)
{
    static int was; wheel = pads_driving; scene(); js_input(&in);
#ifdef SR_PC
    pc_input(&in.kind, &in.keys, &in.buttons, wheel);
#endif
    if (in.kind == 1 || in.kind == 3) keyboard(in.keys);
    if (was != in.kind * 1000 + in.count) {
        was = in.kind * 1000 + in.count; static uint16_t n; n++; memset(&about, 0, sizeof about);
        if (in.kind) about = (opx_info_t){ .type = OPX_TYPE_GAMEPAD, .link = OPX_CONN_VIRTUAL, .connection = n, .buttons = 0xffff, .axes = OPX_AXIS_LX | OPX_AXIS_LY | OPX_AXIS_RX | OPX_AXIS_RY | OPX_AXIS_LT | OPX_AXIS_RT, .feedback = in.kind == 2 ? OPX_FB_LARGE | OPX_FB_SMALL : 0, .port = 1, .family = in.family, .model = in.model, .connection_end = n };
        js_input_name(about.name, sizeof about.name); if (!in.kind) rec.connection = 0;
    }
    rec = (opx_record_t){ .type = about.type, .flags = in.kind ? OPX_FLAG_CONNECTED : 0, .connection = about.connection, .pad = { .buttons = in.buttons, .lx = in.lx, .ly = in.ly, .rx = in.rx, .ry = in.ry, .lt = in.lt, .rt = in.rt } };
}
joypad_inputs_t joypad_get_inputs(joypad_port_t p) { joypad_inputs_t j = { 0 }; if (p == JOYPAD_PORT_1) { j.stick_x = in.lx * 85 / 32768; j.stick_y = in.ly * 85 / 32768; } return j; }
joypad_buttons_t joypad_get_buttons_pressed(joypad_port_t p) { return (joypad_buttons_t){ 0 }; }

const char *opx_button_name_of_pad(int slot, uint32_t button);          /* opx.c's own */
const char *opx_button_name(int slot, uint32_t button)
{
    if (in.kind == 3) switch (button) {         /* what stands on the buttons of page/touch.js */
    case OPX_BTN_SOUTH: return "A"; case OPX_BTN_EAST: return wheel ? "LOOK" : "B"; case OPX_BTN_WEST: case OPX_BTN_SELECT: return "MAP"; case OPX_BTN_NORTH: return "CAM"; case OPX_BTN_START: return wheel ? "MENU" : "A";
    case OPX_BTN_L1: return !wheel ? "DOORS" : drag() ? "SHIFT" : "DRIFT"; case OPX_BTN_R1: return wheel ? "NITRO" : "R"; case OPX_BTN_L2: return wheel ? "BRAKE" : "Z"; case OPX_BTN_R2: return "GAS"; case OPX_BTN_UP: return "RADIO"; case OPX_BTN_L3: return "HORN";
    default: return "?"; }
    if (in.kind != 1) return opx_button_name_of_pad(slot, button);
    switch (button) {
    case OPX_BTN_SOUTH: return wheel ? "E" : "ENTER"; case OPX_BTN_EAST: return wheel ? "C" : "ESC"; case OPX_BTN_WEST: return "M"; case OPX_BTN_NORTH: return "V"; case OPX_BTN_START: return wheel ? "ESC" : "ENTER";
    case OPX_BTN_L1: return "SPACE"; case OPX_BTN_R1: return wheel ? "SHIFT" : "R"; case OPX_BTN_L2: return wheel ? "DOWN" : "Z"; case OPX_BTN_R2: return "UP"; case OPX_BTN_SELECT: return "M"; case OPX_BTN_UP: return "T";
    }
    return "?";
}
uint32_t io_read(uint32_t a)
{
    if (NET_WINDOW(a)) return net_io_read(a);
    switch (a - OPX_BASE) { case OPX_REG_ID: return OPX_ID; case OPX_REG_ID_INV: return OPX_ID_INV; case OPX_REG_VERSION: return OPX_PROTOCOL_MAJOR << 24 | OPX_PROTOCOL_MINOR << 16; }
    return 0;
}
void io_write(uint32_t a, uint32_t v) { if (NET_WINDOW(a)) net_io_write(a, v); }
uint64_t dma_read_async(void *to, pi_addr_t from, unsigned long n)
{
    if (NET_WINDOW(from)) { net_dma(to, from, n, false); return 0; }
    if (from == OPX_BASE + OPX_AREA_SNAPSHOT) { static uint32_t seq; opx_snapshot_t *s = to; memset(s, 0, sizeof *s); s->header.sequence = s->header.sequence_end = ++seq; s->header.connected = in.kind != 0; s->slot[0] = rec; }
    else if (from == OPX_BASE + OPX_AREA_INFO) { memset(to, 0, n); memcpy(to, &about, sizeof about); }
    else memcpy(to, (const void *)(uintptr_t)from, n);
    return 0;
}
void dma_wait(void) { }
#ifdef SR_PC
void dma_read(void *to, pi_addr_t from, unsigned long n) { dma_read_async(to, from, n); }
void dma_write(const void *from, pi_addr_t to, unsigned long n) { dma_write_raw_async(from, to, n); }
#endif
uint64_t dma_write_raw_async(const void *from, pi_addr_t to, unsigned long n) { if (NET_WINDOW(to)) { net_dma((void *)from, to, n, true); return 0; } const opx_feedback_t *f = from; js_rumble(f->large / 65535.0f, f->small / 65535.0f); return 0; }

/* ---------------------------------------------------------------- the save chip: 32 KB that are byte for byte what the cartridge would have, so that the full game can load them */
static uint8_t chip[32768];
EM_JS(void, js_chip_load, (uint8_t *to, int n), { Module.save.load(HEAPU8.subarray(to, to + n)); });
EM_JS(void, js_chip_store, (const uint8_t *from, int n), { Module.save.store(HEAPU8.slice(from, from + n)); });
static uint32_t checksum(const uint8_t *b, size_t n) { uint32_t s = 2166136261u; for (size_t k = 0; k < n; k++) s = (s ^ b[k]) * 16777619u; return s; }
static void turn_bytes(void *p, int size, int n) { uint8_t *b = p; for (; n--; b += size) for (int k = 0; k < size / 2; k++) { const uint8_t t = b[k]; b[k] = b[size - 1 - k]; b[size - 1 - k] = t; } }
static void turn_profile(profile_t *p)
{
    #define TURN(m) turn_bytes(&p->m, sizeof p->m, 1)
    #define TURNS(m) turn_bytes(p->m, sizeof p->m[0], sizeof p->m / sizeof p->m[0])
    TURN(magic); TURN(version); TURN(size); TURN(turn); TURN(cash); TURN(rep); TURN(races); TURN(wins); TURN(rewards); TURN(rank); TURNS(best); TURN(metres); TURN(drifted); TURN(flat_out); TURNS(tally); TURNS(strip); TURN(sum);
}
/* the settings are bits, counted from the other end there */
static uint8_t set_to_chip(settings_t s) { return s.no_police << 5 | s.pinks << 4 | s.skill << 2 | s.dpad << 1 | s.mph; }
static settings_t set_from_chip(settings_t s, uint8_t b) { s.no_police = b >> 5; s.pinks = b >> 4; s.skill = b >> 2; s.dpad = b >> 1; s.mph = b; return s; }
_Static_assert(sizeof(settings_t) == 3 && offsetof(settings_t, quiet_fx) == 1, "the settings changed: see set_to_chip");
void sram_init(void) { js_chip_load(chip, sizeof chip); }
int sram_detect(void) { return sizeof chip; }
/* the demo of 0.25.0 left saves of version 7: a vehicle took 48 bytes. What comes before the vehicles and after them is as it is now */
#define OLD7 3948
static void old7_from_chip(uint8_t *b)
{
    static profile_t q; const size_t ride = offsetof(profile_t, ride), best = ride + MAX_RIDES * 48, rest = offsetof(profile_t, spare) + 4 - offsetof(profile_t, best), end = OLD7 - 4; uint32_t sum; _Static_assert(MAX_EVENTS == 368, "save version 7 had 368 races");
    const uint32_t is = checksum(b, end); memcpy(&sum, b + end, 4); turn_bytes(&sum, 4, 1); if (best + rest != end) return;
    memset(&q, 0, sizeof q); memcpy(&q, b, ride); memcpy(q.best, b + best, rest); turn_profile(&q); q.set = set_from_chip(q.set, ((uint8_t *)&q.set)[2]);
    memcpy(b, &q, ride); memcpy(b + best, q.best, rest); const uint32_t now = checksum(b, end) + (sum != is); memcpy(b + end, &now, 4);
}
int sram_read(void *to, size_t at, size_t n)
{
    memcpy(to, chip + at, n); if (n == OLD7 && n != sizeof(profile_t)) { old7_from_chip(to); return n; } if (n != sizeof(profile_t)) return n;
    profile_t *p = to; const size_t end = offsetof(profile_t, sum); const uint32_t is = checksum(to, end); turn_profile(p); const bool good = p->sum == is;
    p->set = set_from_chip(p->set, ((uint8_t *)&p->set)[2]); p->sum = checksum(to, end) + !good; return n;
}
int sram_write(const void *from, size_t at, size_t n)
{
    if (n == sizeof(profile_t)) {
        static profile_t q; q = *(const profile_t *)from; const uint8_t b = set_to_chip(q.set); ((uint8_t *)&q.set)[2] = b; turn_profile(&q); q.sum = checksum((uint8_t *)&q, offsetof(profile_t, sum)); turn_bytes(&q.sum, 4, 1); memcpy(chip + at, &q, n);
    } else memcpy(chip + at, from, n);
    js_chip_store(chip, sizeof chip); return n;
}

/* ---------------------------------------------------------------- no NetCart, and no graphics chip that stops */
#ifndef SR_PC
bool net_present(void) { return false; }
void net_set_game(uint32_t id, uint32_t ver) { }
int net_state(void) { return NS_IDLE; }
bool net_is_host(void) { return false; }
bool net_linked(void) { return false; }
int net_node(void) { return -1; }
int net_host(void) { return -1; }
unsigned net_peers(void) { return 0; }
unsigned net_ready_mask(void) { return 0; }
unsigned net_rtt_ms(void) { return 0; }
int net_error(void) { return 0; }
void net_clear_error(void) { }
bool net_command(int c, uint32_t a, uint32_t b) { return false; }
int net_command_result(void) { return NE_RADIO_FAULT; }
const char *net_error_text(int c) { return ""; }
int net_lobby_count(void) { return 0; }
bool net_lobby(int k, net_lobby_t *o) { return false; }
bool net_player(int k, net_player_t *o) { return false; }
bool net_send(int to, const void *p, int n) { return false; }
int net_recv(void *p, int n, int *from) { return 0; }
#endif
uint8_t hang_seen;
void hang_load(bool c) { }

/* for tests: build.js --out DIR --define "START_AT=web_test(0)" --define "CASH=web_test(1)", then ?test=16,9000 */
EM_JS(int, web_test, (int k), { return +((new URLSearchParams(location.search).get('test') || "").split(',')[k] || 0); });
