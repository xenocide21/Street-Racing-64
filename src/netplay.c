#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "netplay.h"
#include "streets.h"

#define GAME_ID  0x53523634u    /* "SR64" */
#define GAME_VER 1              /* raise it with any change to the packets, the races or how vehicles drive */
#define RATE     (1 / 15.0f)
#define PATIENCE 12.0f          /* seconds the start waits for a console that does not answer */

#ifndef CLAMP
#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#endif

netplay_t netplay;

/* All consoles are alike, so packets are the structures themselves. */
enum { PK_SEAT = 'S', PK_ROOM = 'R', PK_CARS = 'C' };
typedef struct { uint8_t kind, round, racing, ready, veh, pad[3]; } pk_seat_t;             /* everyone to everyone */
typedef struct { uint8_t kind, round, run, event, n, seat[RACERS], veh[RACERS]; netpick_t pick; float clock; } pk_room_t;     /* the host to everyone: the lobby, and the start of a race */
typedef struct { uint8_t id, flags, gear, pad; int8_t steer, pitch, roll, slip; uint16_t rpm, pad2; float x, y, z, h, vx, vy, vz, r, at, finish, score; } pk_car_t;
typedef struct { uint8_t kind, round, n, pad; float clock; pk_car_t car[RACERS]; } pk_cars_t;
enum { CF_BRAKE = 1, CF_NITRO = 2, CF_AIR = 4, CF_PARKED = 8 };

static int doing, event, round_, starts, list[RACERS]; static bool in_race, has_clock; static float since, waited;
static struct { uint8_t round, racing; } at_[NET_MAX_NODES];
static float stamp[RACERS];             /* the clock of the newest news of each car, by its number */
static struct { float x, z, h, y; bool set; } ghost[RACERS];      /* where a car should be, by racer; it is drawn on its way there */

static float wrap(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
static void say(const char *s) { snprintf(netplay.say, sizeof netplay.say, "%s", s); netplay.say_t = 5; }
color_t netplay_color(int s) { static const color_t C[] = { { 255, 130, 60, 255 }, { 90, 160, 255, 255 }, { 160, 240, 60, 255 }, { 240, 90, 170, 255 } }; return C[s & 3]; }
int netplay_paint(int s) { static const uint8_t P[] = { 0, 1, 8, 7 }; return P[s & 3]; }
int netplay_seat(int id) { return list[id & 3]; }

void netplay_init(void) { net_set_game(GAME_ID, GAME_VER); net_present(); }

void netplay_do(int c, uint32_t arg) { if (!doing && net_command(c, arg, 0)) doing = c; }
int netplay_doing(void) { return doing; }

/* ---------------------------------------------------------------- who drives what */
static bool racing(int seat) { return seat == netplay.seat ? in_race : netplay.player[seat].here && at_[seat].racing && at_[seat].round == round_; }
static int driver(int id)
{
    if (id < race_field.players && racing(list[id])) return list[id];
    for (int s = 0; s < NET_MAX_NODES; s++) if (racing(s)) return s;
    return netplay.seat;
}
static void share_out(void) { for (int k = 1; k < race.nr; k++) { const bool r = driver(race.r[k].id) != netplay.seat; if (r && !race.r[k].remote) ghost[k].set = false; race.r[k].remote = r; } }

/* moves a car that somebody else drives: on from its last news, and off the error a little at a time.
   A knock that car_bump gave it here counts until the next news. */
static void remote(int k, float dt)
{
    car_t *c = race.r[k].c; typeof(ghost[0]) *g = &ghost[k];
    if (!g->set) { g->x = c->x; g->z = c->z; g->h = c->h; g->y = c->y; g->set = true; }
    const float keep = expf(-7 * dt), ex = (c->x - g->x) * keep, ez = (c->z - g->z) * keep, eh = wrap(c->h - g->h) * keep, a = c->r * dt, s = sinf(a), co = cosf(a), vx = c->vx * co + c->vz * s, vz = c->vz * co - c->vx * s;
    c->vx = vx; c->vz = vz; g->x += vx * dt; g->z += vz * dt; g->h = wrap(g->h + a);
    c->x = g->x + ex; c->z = g->z + ez; c->h = wrap(g->h + eh); c->speed = sqrtf(vx * vx + vz * vz);
    const ground_t on = city_surface(c->x, c->z); float tp, tr; car_tilt(&on, c->h, &tp, &tr); const float ease = fminf(1, 14 * dt);
    if (c->air > 0) { c->vy -= 9.81f * dt; c->y += c->vy * dt; if (c->y < on.y) { c->y = on.y; c->air = 0; } else c->air += dt; }
    else c->y += (on.y - c->y) * fminf(1, 20 * dt);
    c->tpitch += (tp - c->tpitch) * ease; c->troll += (tr - c->troll) * ease;
    c->spin_f = fmodf(c->spin_f + c->speed * dt / .31f, 6.2831853f); c->spin_r = c->spin_f; c->hit *= expf(-5 * dt); c->lost = false;
}

/* ---------------------------------------------------------------- packets in */
static void car_news(const pk_car_t *p, float clock)
{
    int k = 0; while (k < race.nr && race.r[k].id != p->id) k++;
    if (!k || k == race.nr || !race.r[k].remote || clock <= stamp[p->id]) return;
    if (!isfinite(p->x + p->z + p->h + p->vx + p->vz + p->r + p->y + p->vy + p->at + p->finish + p->score)) return;
    stamp[p->id] = clock; racer_t *r = &race.r[k]; car_t *c = r->c; const float late = CLAMP(race.clock - clock, 0, .4f), a = p->r * late;
    c->r = CLAMP(p->r, -9, 9); c->vx = p->vx * cosf(a) + p->vz * sinf(a); c->vz = p->vz * cosf(a) - p->vx * sinf(a);
    ghost[k].x = p->x + (p->vx + c->vx) * .5f * late; ghost[k].z = p->z + (p->vz + c->vz) * .5f * late; ghost[k].h = wrap(p->h + a); ghost[k].set = true;
    if (p->flags & CF_AIR) { c->y = p->y + p->vy * late - 4.9f * late * late; c->vy = p->vy - 9.81f * late; c->air = fmaxf(c->air, .05f); } else c->air = 0;
    const float dx = c->x - ghost[k].x, dz = c->z - ghost[k].z;
    if (dx * dx + dz * dz > 14 * 14) { c->x = ghost[k].x; c->z = ghost[k].z; c->h = ghost[k].h; c->y = p->y; }       /* too far out to glide there */
    c->rpm = p->rpm; c->gear = p->gear; c->steer = p->steer * .01f; c->pitch = p->pitch * .002f; c->roll = p->roll * .002f; c->slip = p->slip * .01f; c->nitro_on = p->flags & CF_NITRO;
    r->in.brake = p->flags & CF_BRAKE ? 1 : 0; r->in.handbrake = false; r->parked = p->flags & CF_PARKED; if (fabsf(r->at - p->at) > 24) r->at = p->at;
    r->score = p->score; if (p->finish > 0) r->finish = p->finish;
}

static void begin(const uint8_t *seat, const uint8_t *veh, int n)
{
    race_field_t *f = &race_field; *f = (race_field_t){ .on = true, .players = n, .round = round_ };
    for (int k = 0; k < n; k++) {
        list[k] = seat[k] & 3; f->veh[k] = veh[k] % NUM_VEHICLES; if (list[k] == netplay.seat) f->mine = k;
        strcpy(f->name[k], netplay.player[list[k]].name);
    }
    for (int k = 0; k < RACERS; k++) { stamp[k] = -99; ghost[k].set = false; }
    netplay.ready = false; starts = 1; has_clock = false; waited = 0;
}

static void packet(int src, const uint8_t *b, int n)
{
    const float trip = net_rtt_ms() * .0005f;
    if (b[0] == PK_SEAT && n >= (int)sizeof(pk_seat_t)) {
        pk_seat_t p; memcpy(&p, b, sizeof p); netplayer_t *q = &netplay.player[src];
        at_[src].round = p.round; at_[src].racing = p.racing; q->racing = p.racing; q->ready = p.ready; q->veh = p.veh % NUM_VEHICLES;
    } else if (b[0] == PK_ROOM && n >= (int)sizeof(pk_room_t) && !netplay.host && src == net_host()) {
        pk_room_t p; memcpy(&p, b, sizeof p); if (p.event >= NUM_EVENTS || p.n > RACERS) return;
        if (p.pick.race < SET_RACES + SET_SPONSORS && p.pick.tier >= TIER_C && p.pick.tier <= TIER_S && (p.pick.cls == CLASS_STREET || p.pick.cls == CLASS_HEAVY)) netplay.pick = p.pick;
        bool listed = false; for (int k = 0; k < p.n; k++) listed |= p.seat[k] == netplay.seat;
        if (p.round != round_ && listed && !in_race && !starts) { round_ = p.round; event = p.event; begin(p.seat, p.veh, p.n); }
        if (p.run && in_race && race.hold && p.round == round_) { race.hold = false; race.clock = p.clock + trip; has_clock = true; }
    } else if (b[0] == PK_CARS && n >= (int)offsetof(pk_cars_t, car)) {
        static pk_cars_t p; memcpy(&p, b, n < (int)sizeof p ? n : (int)sizeof p);
        if (!in_race || race.hold || p.round != round_ || p.n > RACERS || n < (int)(offsetof(pk_cars_t, car) + p.n * sizeof(pk_car_t)) || !isfinite(p.clock)) return;
        /* one clock for all: the host's. Not touched once this player's time stands */
        if (!netplay.host && src == net_host() && has_clock && !race.r[0].finish) { const float off = p.clock + trip - race.clock; if (fabsf(off) > .5f) race.clock += off; else race.clock += off * .05f; }
        for (int k = 0; k < p.n; k++) if (p.car[k].id < RACERS) car_news(&p.car[k], p.clock);
    }
}

void netplay_receive(float dt)
{
    if (!net_present()) return;
    if (netplay.say_t > 0) netplay.say_t -= dt;
    if (doing) { const int r = net_command_result(); if (r != NET_RUNNING) { if (r != NET_OK) say(net_error_text(r)); doing = 0; } }
    const int state = net_state(); const bool was = netplay.on; netplay.on = state == NS_GAME;
    if (state == NS_ERROR) { say(net_error_text(net_error())); net_clear_error(); }
    if (!netplay.on) {
        if (was) { race_field.on = false; race.hold = false; for (int k = 0; k < RACERS; k++) race.r[k].remote = false; in_race = false; starts = 0; }
        return;
    }
    if (!was) { netpick_t pick = netplay.pick; netplay = (netplay_t){ .on = true, .pick = pick }; memset(at_, 0, sizeof at_); round_ = starts = 0; in_race = false; race_remote = remote; }
    netplay.host = net_is_host(); netplay.seat = net_node();
    const unsigned peers = net_peers(); static float roster; roster -= dt;
    for (int s = 0; s < NET_MAX_NODES; s++) {
        netplayer_t *p = &netplay.player[s]; const bool here = peers >> s & 1;
        if (here && (!p->here || roster <= 0)) {
            net_player_t q; if (net_player(s, &q)) { int n = 0; for (; q.name[n]; n++) { char c = q.name[n]; if (c >= 'a' && c <= 'z') c -= 32; p->name[n] = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' ? c : ' '; } p->name[n] = 0; }
            if (!p->name[0]) sprintf(p->name, "PLAYER %d", s + 1);
        }
        if (!here && p->here) { char b[40]; snprintf(b, sizeof b, "%s LEFT", p->name); say(b); at_[s].racing = 0; p->ready = p->racing = false; }
        p->here = here;
    }
    if (roster <= 0) roster = 2;
    static uint8_t buf[NET_MTU]; int src, n; for (int k = 0; k < 16 && (n = net_recv(buf, sizeof buf, &src)) > 0; k++) if (src >= 0 && src < NET_MAX_NODES && src != netplay.seat) packet(src, buf, n);
    if (in_race) {
        share_out();
        if (netplay.host && race.hold) {        /* off once everyone has the race set up */
            waited += dt; bool all = true; for (int k = 0; k < race_field.players; k++) all &= racing(list[k]) || !netplay.player[list[k]].here;
            if (all || waited > PATIENCE) { race.hold = false; since = 0; }
        } else if (race.hold) { waited += dt; if (waited > 2 * PATIENCE) race.hold = false; }
    }
}

/* ---------------------------------------------------------------- packets out */
void netplay_send(float dt)
{
    if (!netplay.on) return;
    netplayer_t *me = &netplay.player[netplay.seat]; me->veh = netplay.veh; me->ready = netplay.ready; me->racing = in_race;
    static float slow; slow -= dt; since -= dt;
    if (slow <= 0 || (in_race && race.hold && since <= 0)) {
        slow = .2f; pk_seat_t p = { PK_SEAT, round_, in_race, netplay.ready, netplay.veh }; net_send(NET_BROADCAST, &p, sizeof p);
        if (netplay.host) {
            pk_room_t r = { PK_ROOM, round_, in_race && !race.hold, event, race_field.on ? race_field.players : 0, .pick = netplay.pick, .clock = race.clock };
            for (int k = 0; k < r.n; k++) { r.seat[k] = list[k]; r.veh[k] = race_field.veh[k]; }
            net_send(NET_BROADCAST, &r, sizeof r);
        }
    }
    if (since > 0) return;
    since = fmaxf(since + RATE, 0);
    if (!in_race || race.hold) return;
    static pk_cars_t p; p = (pk_cars_t){ .kind = PK_CARS, .round = round_, .clock = race.clock };
    for (int k = 0; k < race.nr; k++) {
        const racer_t *r = &race.r[k]; const car_t *c = r->c; if (r->remote) continue;
        #define B(v, s) (int8_t)CLAMP((v) * (s), -127, 127)
        p.car[p.n++] = (pk_car_t){ .id = r->id, .flags = (r->in.brake > 0 || r->in.handbrake) * CF_BRAKE | c->nitro_on * CF_NITRO | (c->air > 0) * CF_AIR | r->parked * CF_PARKED, .gear = c->gear, .steer = B(c->steer, 100), .pitch = B(c->pitch, 500), .roll = B(c->roll, 500), .slip = B(c->slip, 100),
            .rpm = c->rpm, .x = c->x, .y = c->y, .z = c->z, .h = c->h, .vx = c->vx, .vy = c->vy, .vz = c->vz, .r = c->r, .at = r->at, .finish = r->finish, .score = r->score };
    }
    net_send(NET_BROADCAST, &p, offsetof(pk_cars_t, car) + p.n * sizeof(pk_car_t));
#ifdef NETCHECK        /* for tests: where this console shows every car, and what its board says */
    struct { uint8_t kind, round, nr, pad; float clock; struct { uint8_t id, place, remote, pad; float x, z, h, finish; } c[RACERS]; } d = { 'D', round_, race.nr, 0, race.clock };
    for (int k = 0; k < race.nr; k++) { const racer_t *r = &race.r[k]; d.c[k].id = r->id; d.c[k].place = r->place; d.c[k].remote = r->remote; d.c[k].x = r->c->x; d.c[k].z = r->c->z; d.c[k].h = r->c->h; d.c[k].finish = r->finish; }
    net_send(NET_BROADCAST, &d, sizeof d);
#endif
}

/* ---------------------------------------------------------------- races */
bool netplay_all_ready(void) { for (int s = 0; s < NET_MAX_NODES; s++) if (s != netplay.seat && netplay.player[s].here && (!netplay.player[s].ready || netplay.player[s].racing)) return false; return true; }

void netplay_start(int e)
{
    uint8_t seat[RACERS], veh[RACERS]; int n = 0; round_ = round_ % 250 + 1; event = e;
    for (int s = 0; s < NET_MAX_NODES; s++) if (netplay.player[s].here) { seat[n] = s; veh[n++] = s == netplay.seat ? netplay.veh : netplay.player[s].veh; }
    begin(seat, veh, n);
}

bool netplay_begins(int *e) { if (starts != 1) return false; starts = 2; *e = event; return true; }
void netplay_in_race(bool in) { in_race = in && netplay.on; if (!in) race_field.on = false; starts = 0; since = 0; if (in_race) share_out(); }
