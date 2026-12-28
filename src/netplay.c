#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "city.h"
#include "netplay.h"
#include "shop.h"
#include "streets.h"
#include "tune.h"

#define GAME_ID  0x53523634u    /* "SR64" */
#define GAME_VER 13             /* raise it with any change to the packets, the races or how vehicles drive */
#define RATE     (1 / 15.0f)
#define SILENCE  2.0f           /* seconds without a word in a race until others drive that player's car on. It is given back when they are heard again */
#define PATIENCE 12.0f          /* seconds the start waits for a console that does not answer */


netplay_t netplay;

/* All consoles are alike, so packets are the structures themselves. */
enum { PK_SEAT = 'S', PK_ROOM = 'O', PK_RACE = 'R', PK_CARS = 'C', PK_ASK = 'A', PK_TRAFFIC = 'T', PK_HIT = 'H' };
typedef struct { uint8_t kind, lead, round, racing, ready, veh, where, free, to_lead, to_ask, yes, pad; ride_t ride; } pk_seat_t;             /* everyone to everyone */
typedef struct { uint8_t kind, mode, chapters, skill; netpick_t pick; uint8_t pad2; float weather; } pk_room_t;               /* the host to everyone */
typedef struct { uint8_t kind, round, run, n, paid, seat[RACERS], veh[RACERS], stage /* and the difficulty in the high half */; uint16_t event; float clock; } pk_race_t;     /* a leader to everyone: the start of a race */
typedef struct { uint8_t kind, id, with, paid; uint16_t event; } pk_ask_t;                                                    /* a leader to everyone: who comes along? */
typedef struct { uint8_t id, flags, gear, veh; int8_t steer, pitch, roll, slip; uint16_t rpm, seed; float x, y, z, h, vx, vy, vz, r, at, finish, score; } pk_car_t;
typedef struct { uint8_t kind, lead, round, n, where, pad; uint16_t seq; float clock; pk_car_t car[RACERS]; } pk_cars_t;      /* round 0: in no race with others. The player's own car comes first */
typedef struct { uint8_t kind, n, pad[2]; float signals; pk_traffic_t car[MAX_TRAFFIC]; } pk_flow_t;                         /* from the console that runs the traffic */
typedef struct { uint8_t kind, n, which[4], pad[2]; pk_traffic_t car[4]; } pk_hit_t;                                         /* to it, when somebody else hits one */
enum { CF_BRAKE = 1, CF_NITRO = 2, CF_AIR = 4, CF_PARKED = 8, CF_STYLE = 16, CF_WRECK = 64 };      /* in a heavy crash, steer is how far it has rolled over; style: of a bot's looks, 1 to 3; 0 is the player's own vehicle */

typedef struct { float x, z, h; bool set; } ghost_t;      /* where a car should be; it is drawn on its way there */
static int doing, event, lead, round_, starts, list[RACERS]; static bool in_race, has_clock; static float since, waited;
static uint8_t begun[NET_MAX_NODES], count, ask_id, to_lead, to_ask; static bool to_yes;        /* the last race of each leader; this one's races and questions; the last answer given */
#define OPEN_ROAD(w) ((w) == AT_CITY || (w) == AT_HILLS || (w) == AT_HIGHWAY || (w) == AT_AIR)
static struct { uint8_t lead, round, racing, where; uint16_t seq; bool any; float quiet; } at_[NET_MAX_NODES];
static float stamp[RACERS], asked_t;    /* the clock of the newest news of each car, by its number */
static ghost_t ghost[RACERS];           /* by racer */
typedef struct { bool on, own, apart; int veh, seed, style; car_t c; carspec_t spec; look_t look; ghost_t g; bool brake; } visitor_t;
static visitor_t visitor[NET_MAX_NODES][RACERS];
static bool runs; static float silence;         /* this console runs the traffic; seconds since another did */

static float wrap(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
static void say(const char *s) { snprintf(netplay.say, sizeof netplay.say, "%s", s); netplay.say_t = 5; }
color_t netplay_color(int s) { static const color_t C[] = { { 255, 130, 60, 255 }, { 90, 160, 255, 255 }, { 160, 240, 60, 255 }, { 240, 90, 170, 255 } }; return C[s & 3]; }
int netplay_paint(int s) { static const uint8_t P[] = { 0, 1, 8, 7 }; return P[s & 3]; }
int netplay_seat(int id) { return list[id & 3]; }

void netplay_init(void) { net_set_game(GAME_ID, GAME_VER); net_present(); }

void netplay_do(int c, uint32_t arg) { if (!doing && net_command(c, arg, 0)) doing = c; }
int netplay_doing(void) { return doing; }

/* ---------------------------------------------------------------- who drives what */
static uint8_t out;             /* the seats that dropped out of the race under way */
static bool racing(int seat) { return seat == netplay.seat ? in_race : netplay.player[seat].here && at_[seat].racing && at_[seat].round == round_ && at_[seat].lead == lead && (race.hold || at_[seat].quiet < SILENCE); }
bool netplay_drives(int id) { return id < race_field.players && racing(list[id & 3]); }
/* whose clock counts and who says go: the leader, or the lowest seat in the race when that one is gone */
static int chief(void) { if (racing(lead)) return lead; for (int s = 0; s < NET_MAX_NODES; s++) if (racing(s)) return s; return netplay.seat; }
static int driver(int id)
{
    if (id < race_field.players && racing(list[id])) return list[id];
    for (int s = 0; s < NET_MAX_NODES; s++) if (racing(s)) return s;
    return netplay.seat;
}
static void share_out(void) { for (int k = 1; k < race.nr; k++) { const bool r = driver(race.r[k].id) != netplay.seat; if (r && !race.r[k].remote) ghost[k].set = false; race.r[k].remote = r; } }

/* moves a car that somebody else drives: on from its last news, and off the error a little at a time.
   A knock that car_bump gave it here counts until the next news. */
static void move(car_t *c, ghost_t *g, float dt)
{
    if (!g->set) { g->x = c->x; g->z = c->z; g->h = c->h; g->set = true; }
    const float keep = expf(-7 * dt), ex = (c->x - g->x) * keep, ez = (c->z - g->z) * keep, eh = wrap(c->h - g->h) * keep, a = c->r * dt, s = sinf(a), co = cosf(a), vx = c->vx * co + c->vz * s, vz = c->vz * co - c->vx * s;
    c->vx = vx; c->vz = vz; g->x += vx * dt; g->z += vz * dt; g->h = wrap(g->h + a);
    c->x = g->x + ex; c->z = g->z + ez; c->h = wrap(g->h + eh); c->speed = sqrtf(vx * vx + vz * vz);
    const ground_t on = city_surface(c->x, c->y, c->z); float tp, tr; car_tilt(&on, c->h, &tp, &tr); const float ease = fminf(1, 14 * dt);
    if (c->wreck > 0) { c->flip = wrap(c->flip + c->flips * dt); c->wreck = fmaxf(0, c->wreck - dt); if (c->wreck <= 0) c->flip = 0; }
    if (c->air > 0) { c->vy -= 9.81f * dt; c->y += c->vy * dt; if (c->y < on.y) { c->y = on.y; c->air = 0; } else c->air += dt; }
    else c->y += (on.y - c->y) * fminf(1, 20 * dt);
    c->tpitch += (tp - c->tpitch) * ease; c->troll += (tr - c->troll) * ease;
    c->spin_f = fmodf(c->spin_f + c->speed * dt / .31f, 6.2831853f); c->spin_r = c->spin_f; c->hit *= expf(-5 * dt); c->lost = false;
}

static void remote(int k, float dt) { move(race.r[k].c, &ghost[k], dt); }

/* ---------------------------------------------------------------- packets in */
static bool sound(const pk_car_t *p) { return isfinite(p->x + p->z + p->h + p->vx + p->vz + p->r + p->y + p->vy + p->at + p->finish + p->score); }
static void news(car_t *c, ghost_t *g, const pk_car_t *p, float late)
{
    const float a = p->r * late; const bool wreck = p->flags & CF_WRECK, was = c->wreck > 0;
    if (wreck) { const float to = p->steer * (3.14159265f / 127); if (!was) c->flip = to; c->flips = wrap(to - c->flip) * 15; c->wreck = .4f; } else c->wreck = c->flip = 0;
    c->r = CLAMP(p->r, -9, 9); c->vx = p->vx * cosf(a) + p->vz * sinf(a); c->vz = p->vz * cosf(a) - p->vx * sinf(a);
    g->x = p->x + (p->vx + c->vx) * .5f * late; g->z = p->z + (p->vz + c->vz) * .5f * late; g->h = wrap(p->h + a); g->set = true;
    if (p->flags & CF_AIR) { c->y = p->y + p->vy * late - 4.9f * late * late; c->vy = p->vy - 9.81f * late; c->air = fmaxf(c->air, .05f); } else c->air = 0;
    const float dx = c->x - g->x, dz = c->z - g->z;
    if (dx * dx + dz * dz > 14 * 14) { c->x = g->x; c->z = g->z; c->h = g->h; c->y = p->y; }       /* too far out to glide there */
    else if (fabsf(c->y - p->y) > 3) c->y = p->y;       /* on the road above or below */
    c->rpm = p->rpm; c->gear = p->gear; c->steer = wreck ? 0 : p->steer * .01f; c->pitch = p->pitch * .002f; c->roll = p->roll * .002f; c->slip = p->slip * .01f; c->nitro_on = p->flags & CF_NITRO;
}

static void car_news(const pk_car_t *p, float clock)
{
    int k = 0; while (k < race.nr && race.r[k].id != p->id) k++;
    if (!k || k == race.nr || !race.r[k].remote || clock <= stamp[p->id]) return;
    stamp[p->id] = clock; racer_t *r = &race.r[k]; news(r->c, &ghost[k], p, CLAMP(race.clock - clock, 0, .4f));
    r->in.brake = p->flags & CF_BRAKE ? 1 : 0; r->in.handbrake = false; r->parked = p->flags & CF_PARKED; if (fabsf(r->at - p->at) > 24) r->at = p->at;
    r->score = p->score; if (p->finish > 0) r->finish = p->finish;
}

/* a car of somebody who is not in a race with this player */
static void visit(int seat, int k, const pk_car_t *p, float late)
{
    visitor_t *v = &visitor[seat][k]; const int veh = p->veh % NUM_VEHICLES, style = p->flags / CF_STYLE & 3; const bool fresh = !v->on || v->veh != veh || v->seed != p->seed;
    if (fresh) { *v = (visitor_t){ .on = true, .veh = veh, .seed = p->seed, .style = style, .spec = VEHICLES[veh].spec }; v->c.x = p->x; v->c.z = p->z; v->c.h = p->h; v->c.y = p->y; if (style) look_random(&v->look, p->seed, style); }
    v->own = !k; if (!style) look_of(&v->look, &netplay.player[seat].ride);
    spec_size(&v->spec, veh, v->look.kit, v->look.wide); news(&v->c, &v->g, p, late); v->brake = p->flags & CF_BRAKE;
}

static void begin(const uint8_t *seat, const uint8_t *veh, int n)
{
    race_field_t *f = &race_field; *f = (race_field_t){ .on = true, .players = n, .round = round_ };
    for (int k = 0; k < n; k++) {
        list[k] = seat[k] & 3; f->veh[k] = veh[k] % NUM_VEHICLES; if (list[k] == netplay.seat) f->mine = k;
        strcpy(f->name[k], netplay.player[list[k]].name);
        f->spec[k] = tuned_spec(f->veh[k], &netplay.player[list[k]].ride, game_suits(EVENTS[event].type));
    }
    for (int k = 0; k < RACERS; k++) { stamp[k] = -99; ghost[k].set = false; }
    netplay.ready = false; netplay.asked.on = netplay.asking.on = false; starts = 1; has_clock = false; waited = 0; out = 0;
}

static void packet(int src, const uint8_t *b, int n)
{
    const float trip = net_rtt_ms() * .0005f;
    if (b[0] == PK_SEAT && n >= (int)sizeof(pk_seat_t)) {
        pk_seat_t p; memcpy(&p, b, sizeof p); netplayer_t *q = &netplay.player[src];
        at_[src].lead = p.lead; at_[src].round = p.round; at_[src].racing = p.racing; q->racing = p.racing; q->ready = p.ready; q->veh = p.veh % NUM_VEHICLES; q->where = p.where; q->free = p.free;
        q->ride = p.ride; for (int k = 0; k < NUM_PARTS; k++) if (q->ride.part[k] > MAX_LEVEL) q->ride.part[k] = MAX_LEVEL; if (q->ride.profile >= NUM_PROFILES) q->ride.profile = 0;
        if (netplay.asking.on && p.to_lead == netplay.seat && p.to_ask == ask_id && (netplay.asking.with >> src & 1)) { if (p.yes) netplay.asking.yes |= 1 << src; else netplay.asking.no |= 1 << src; }
    } else if (b[0] == PK_ROOM && n >= (int)sizeof(pk_room_t) && !netplay.host && src == net_host()) {
        pk_room_t p; memcpy(&p, b, sizeof p); netplay.mode = p.mode == NM_CITY ? NM_CITY : NM_RACES; netplay.chapters = p.chapters; netplay.room_skill = p.skill & 3; if (isfinite(p.weather)) netplay.sky = p.weather;
        if (p.pick.race < SET_RACES + SET_SPONSORS + SET_HILLS + SET_HWAY + SET_AIR + 2 * SET_SPONSORS && p.pick.tier >= TIER_C && p.pick.tier <= TIER_S && (p.pick.cls == CLASS_STREET || p.pick.cls == CLASS_HEAVY)) netplay.pick = p.pick;
    } else if (b[0] == PK_RACE && n >= (int)sizeof(pk_race_t)) {
        pk_race_t p; memcpy(&p, b, sizeof p); if (p.event >= NUM_EVENTS || p.n > RACERS) return;
        bool listed = false; for (int k = 0; k < p.n; k++) listed |= p.seat[k] == netplay.seat;
        if (listed && !in_race && !starts && p.round != begun[src] && !p.run) { lead = src; begun[src] = round_ = p.round; event = p.event; netplay.paid = p.paid; netplay.stage = p.stage & 15; netplay.skill = p.stage >> 4 & 3; begin(p.seat, p.veh, p.n); }
        if (p.run && in_race && race.hold && p.round == round_ && (src == lead || src == chief())) { race.hold = false; race.clock = p.clock + trip; has_clock = true; }
    } else if (b[0] == PK_CARS && n >= (int)offsetof(pk_cars_t, car)) {
        static pk_cars_t p; memcpy(&p, b, n < (int)sizeof p ? n : (int)sizeof p);
        if (p.n > RACERS || n < (int)(offsetof(pk_cars_t, car) + p.n * sizeof(pk_car_t)) || !isfinite(p.clock)) return;
        if (at_[src].any && (int16_t)(p.seq - at_[src].seq) <= 0) return;           /* overtaken on the way */
        for (int k = 0; k < p.n; k++) if (!sound(&p.car[k])) return;
        at_[src].any = true; at_[src].seq = p.seq; at_[src].quiet = 0; at_[src].where = p.where;
        if (in_race && p.round == round_ && p.lead == lead) {
            for (int k = 0; k < RACERS; k++) visitor[src][k].on = false;
            if (race.hold) return;
            /* one clock for all: the leader's. Not touched once this player's time stands */
            if (src == chief() && has_clock && !race.r[0].finish) { const float off = p.clock + trip - race.clock; if (fabsf(off) > .5f) race.clock += off; else race.clock += off * .05f; }
            for (int k = 0; k < p.n; k++) if (p.car[k].id < RACERS && driver(p.car[k].id) == src) car_news(&p.car[k], p.clock);
        } else if (netplay.mode == NM_CITY) for (int k = 0; k < RACERS; k++) if (k < p.n) visit(src, k, &p.car[k], fminf(trip, .3f)); else visitor[src][k].on = false;
    } else if (b[0] == PK_ASK && n >= (int)sizeof(pk_ask_t)) {
        pk_ask_t p; memcpy(&p, b, sizeof p); if (p.event >= NUM_EVENTS || !(p.with >> netplay.seat & 1) || !netplay.free || netplay.asking.on || (netplay.asked.on && netplay.asked.lead != src)) return;
        const bool told = to_lead == src && to_ask == p.id; if (told && !to_yes) return;
        netplay.asked.on = true; netplay.asked.lead = src; netplay.asked.event = p.event; netplay.asked.paid = p.paid; netplay.asked.yes = told; asked_t = 1; if (!told) { to_lead = 255; to_ask = p.id; }
    } else if (b[0] == PK_TRAFFIC && n >= (int)offsetof(pk_flow_t, car)) {
        static pk_flow_t p; memcpy(&p, b, n < (int)sizeof p ? n : (int)sizeof p); if (p.n > MAX_TRAFFIC || n < (int)(offsetof(pk_flow_t, car) + p.n * sizeof(pk_traffic_t)) || !OPEN_ROAD(netplay.where) || at_[src].where != netplay.where) return;
        if (runs) { if (src > netplay.seat) return; runs = false; }              /* two of them: the lower seat stays */
        silence = 0; traffic_runs(false); traffic_unpack(p.car, p.n, fminf(trip, .3f)); if (isfinite(p.signals)) signal_time = p.signals + trip;
    } else if (b[0] == PK_HIT && n >= (int)sizeof(pk_hit_t) && runs && at_[src].where == netplay.where) {
        pk_hit_t p; memcpy(&p, b, sizeof p); for (int k = 0; k < p.n && k < 4; k++) traffic_take_hit(p.which[k], &p.car[k]);
    }
}

/* the shared traffic, in each area its own: whoever hears of none for a while takes it on */
static void share_traffic(float dt)
{
    static netwhere_t was; if (netplay.where != was) { was = netplay.where; runs = false; silence = 0; }       /* over the bridge there is other traffic */
    if (netplay.mode != NM_CITY || !OPEN_ROAD(netplay.where)) { runs = false; silence = 0; traffic_runs(true); return; }
    silence += dt; if (!runs && silence > .8f + .4f * netplay.seat) {
        runs = true; int others = 0; for (int s = 0; s < NET_MAX_NODES; s++) others += s != netplay.seat && netplay.player[s].here;
        if (!traffic_ran()) traffic_init(14 + 2 * others, 60);
    }
    traffic_runs(runs);
}

void netplay_receive(float dt)
{
    if (!net_present()) return;
    if (netplay.say_t > 0) netplay.say_t -= dt;
    if (doing) { const int r = net_command_result(); if (r != NET_RUNNING) { if (r != NET_OK) say(net_error_text(r)); doing = 0; } }
    const int state = net_state(); const bool was = netplay.on; netplay.on = state == NS_GAME;
    if (state == NS_ERROR) { say(net_error_text(net_error())); net_clear_error(); }
    if (!netplay.on) {
        if (was) { memset(visitor, 0, sizeof visitor); traffic_runs(true); runs = false; netplay.asked.on = netplay.asking.on = false; race_field.on = false; race.hold = false; for (int k = 0; k < RACERS; k++) race.r[k].remote = false; in_race = false; starts = 0; }
        return;
    }
    if (!was) { netplay = (netplay_t){ .on = true, .pick = netplay.pick, .mode = net_is_host() ? netplay.mode : NM_NONE }; memset(at_, 0, sizeof at_); memset(begun, 0, sizeof begun); memset(visitor, 0, sizeof visitor); round_ = starts = count = 0; to_lead = 255; runs = false; silence = 0; in_race = false; race_remote = remote; }
    netplay.host = net_is_host(); netplay.seat = net_node();
    const unsigned peers = net_peers(); static float roster; roster -= dt;
    for (int s = 0; s < NET_MAX_NODES; s++) {
        netplayer_t *p = &netplay.player[s]; const bool here = peers >> s & 1;
        if (here && (!p->here || roster <= 0)) {
            net_player_t q; if (net_player(s, &q)) { int n = 0; for (; q.name[n]; n++) { char c = q.name[n]; if (c >= 'a' && c <= 'z') c -= 32; p->name[n] = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' ? c : ' '; } p->name[n] = 0; }
            if (!p->name[0]) sprintf(p->name, "PLAYER %d", s + 1);
        }
        if (!here && p->here) { char b[40]; snprintf(b, sizeof b, "%s LEFT", p->name); say(b); at_[s].racing = 0; at_[s].any = false; p->ready = p->racing = p->free = false; p->where = AT_NOWHERE; for (int k = 0; k < RACERS; k++) visitor[s][k].on = false; }
        p->here = here;
    }
    if (roster <= 0) roster = 2;
    static uint8_t buf[NET_MTU]; int src, n; for (int k = 0; k < 16 && (n = net_recv(buf, sizeof buf, &src)) > 0; k++) if (src >= 0 && src < NET_MAX_NODES && src != netplay.seat) packet(src, buf, n);
    for (int s = 0; s < NET_MAX_NODES; s++) { at_[s].quiet += dt; if (at_[s].quiet > 2) for (int k = 0; k < RACERS; k++) visitor[s][k].on = false; }
    share_traffic(dt);
    if (netplay.asked.on && ((asked_t -= dt) <= 0 || !netplay.free)) netplay.asked.on = false;
    if (netplay.asking.on) netplay.asking.left -= dt;
    if (in_race) {
        share_out();
        for (int k = 0; k < race_field.players; k++) {         /* who drops out, and who is back */
            const int s = list[k];
            const bool gone = s != netplay.seat && !race.hold && !racing(s), was_out = out >> s & 1; if (gone == was_out) continue;
            out ^= 1 << s; bool in = false; for (int q = 1; q < race.nr; q++) if (race.r[q].id == k) in = race.r[q].finish > 0;
            if (in || !netplay.player[s].here) continue;         /* home already; or NetCart's own news says it */
            char b[40]; snprintf(b, sizeof b, !gone ? "%s IS BACK" : at_[s].racing && at_[s].round == round_ ? "NO WORD FROM %s" : "%s LEFT THE RACE", netplay.player[s].name); say(b);
        }
        if (chief() == netplay.seat && race.hold && (lead == netplay.seat || !netplay.player[lead].here || waited > PATIENCE / 2)) {        /* off once everyone has the race set up */
            waited += dt; bool all = true; for (int k = 0; k < race_field.players; k++) all &= racing(list[k]) || !netplay.player[list[k]].here;
            if (all || waited > PATIENCE) { race.hold = false; since = 0; }
        } else if (race.hold) { waited += dt; if (waited > 2 * PATIENCE) race.hold = false; }
    }
}

/* ---------------------------------------------------------------- packets out */
static pk_car_t car_of(const car_t *c, const carinput_t *in, int id, int veh, int style, int seed)
{
    #define B(v, s) (int8_t)CLAMP((v) * (s), -127, 127)
    return (pk_car_t){ .id = id, .flags = (in->brake > 0 || in->handbrake) * CF_BRAKE | c->nitro_on * CF_NITRO | (c->air > 0) * CF_AIR | (c->wreck > 0) * CF_WRECK | style * CF_STYLE, .gear = c->gear, .veh = veh, .seed = seed,
        .steer = c->wreck > 0 ? B(wrap(c->flip), 127 / 3.14159265f) : B(c->steer, 100), .pitch = B(c->pitch, 500), .roll = B(c->roll, 500), .slip = B(c->slip, 100), .rpm = c->rpm, .x = c->x, .y = c->y, .z = c->z, .h = c->h, .vx = c->vx, .vy = c->vy, .vz = c->vz, .r = c->r };
}

void netplay_send(float dt, const car_t *car, const carinput_t *in, float weather)
{
    if (!netplay.on) return;
    netplayer_t *mine = &netplay.player[netplay.seat]; mine->veh = netplay.veh = me.cur; mine->ride = me.ride[me.cur]; mine->ready = netplay.ready; mine->racing = in_race; mine->where = netplay.where; mine->free = netplay.free;
    static float slow; slow -= dt; since -= dt; const bool holding = in_race && race.hold, leads = in_race && chief() == netplay.seat;
    if (slow <= 0 || (holding && since <= 0)) {
        slow = .2f; pk_seat_t p = { PK_SEAT, lead, round_, in_race, netplay.ready, netplay.veh, netplay.where, netplay.free, to_lead, to_ask, to_yes, .ride = mine->ride }; net_send(NET_BROADCAST, &p, sizeof p);
        if (netplay.host) { pk_room_t r = { PK_ROOM, netplay.mode, .chapters = me.story.chapter, .skill = set_skill(&me.set), .pick = netplay.pick, .weather = weather }; net_send(NET_BROADCAST, &r, sizeof r); }
        if ((starts && lead == netplay.seat) || (leads && race.clock < 4 && (lead == netplay.seat || !race.hold))) {
            pk_race_t r = { PK_RACE, round_, in_race && !race.hold, race_field.players, netplay.paid, .stage = netplay.stage | netplay.skill << 4, .event = event, .clock = race.clock };
            for (int k = 0; k < r.n; k++) { r.seat[k] = list[k]; r.veh[k] = race_field.veh[k]; }
            net_send(NET_BROADCAST, &r, sizeof r);
        }
        if (netplay.asking.on) { pk_ask_t a = { PK_ASK, ask_id, netplay.asking.with, netplay.asking.paid, netplay.asking.event }; net_send(NET_BROADCAST, &a, sizeof a); }
    }
    if (since > 0) return;
    since = fmaxf(since + RATE, 0);
    if (netplay.mode == NM_CITY && OPEN_ROAD(netplay.where)) {
        static int turn; pk_hit_t h = { .kind = PK_HIT };
        if (runs) { if (++turn % 3 == 0) { static pk_flow_t f; f.kind = PK_TRAFFIC; f.n = traffic_pack(f.car); f.signals = signal_time; net_send(NET_BROADCAST, &f, offsetof(pk_flow_t, car) + f.n * sizeof(pk_traffic_t)); } }
        else if ((h.n = traffic_hits(h.car, h.which))) net_send(NET_BROADCAST, &h, sizeof h);
    }
    if (netplay.where == AT_NOWHERE && !in_race) return;
    static uint16_t seq; static pk_cars_t p; p = (pk_cars_t){ .kind = PK_CARS, .lead = lead, .round = in_race ? round_ : 0, .where = netplay.where, .seq = ++seq, .clock = race.clock };
    p.car[p.n++] = car_of(car, in, in_race ? race.r[0].id : 0, netplay.veh, 0, 0);
    if (race.state != RACE_OFF) for (int k = 0; k < race.nr; k++) {
        const racer_t *r = &race.r[k]; if (r->remote) continue; const event_t *e = &EVENTS[race.event];
        if (k) p.car[p.n++] = car_of(r->c, &r->in, r->id, r->veh, CLAMP(e->tier + (e->hard > .6f), 1, 3), race.event * 131 + r->id * 977);
        pk_car_t *q = &p.car[p.n - 1]; q->flags |= r->parked * CF_PARKED; q->at = r->at; q->finish = r->finish; q->score = r->score;
    } else { car_t c; int veh; if (OPEN_ROAD(netplay.where) && traffic_rival_car(&c, &veh)) p.car[p.n++] = car_of(&c, &(carinput_t){ 0 }, 1, veh, 2, 7 + veh); }
    net_send(NET_BROADCAST, &p, offsetof(pk_cars_t, car) + p.n * sizeof(pk_car_t));
#ifdef NETCHECK        /* for tests: where this console shows every car, and what its board says */
    if (in_race && !race.hold) {
        struct { uint8_t kind, round, nr, pad; float clock; struct { uint8_t id, place, remote, pad; float x, z, h, finish; } c[RACERS]; } d = { 'D', round_, race.nr, 0, race.clock };
        for (int k = 0; k < race.nr; k++) { const racer_t *r = &race.r[k]; d.c[k].id = r->id; d.c[k].place = r->place; d.c[k].remote = r->remote; d.c[k].x = r->c->x; d.c[k].z = r->c->z; d.c[k].h = r->c->h; d.c[k].finish = r->finish; }
        net_send(NET_BROADCAST, &d, sizeof d);
    } else if (netplay.mode == NM_CITY) {
        static float xz[MAX_TRAFFIC][2]; int n; traffic_positions(xz, &n);
        struct { uint8_t kind, runs, n, where; float cash; float xz[MAX_TRAFFIC][2]; float v[NET_MAX_NODES][3]; } d = { 'E', runs, n, netplay.where, me.cash };
        memcpy(d.xz, xz, sizeof xz); for (int s = 0; s < NET_MAX_NODES; s++) { const car_t *c = s == netplay.seat ? car : netplay_car(s); if (c) { d.v[s][0] = 1; d.v[s][1] = c->x; d.v[s][2] = c->z; } }
        net_send(NET_BROADCAST, &d, sizeof d);
    }
#endif
}

/* ---------------------------------------------------------------- races */
bool netplay_all_ready(void) { for (int s = 0; s < NET_MAX_NODES; s++) if (s != netplay.seat && netplay.player[s].here && (!netplay.player[s].ready || netplay.player[s].racing)) return false; return true; }

/* for money and rep: only when everybody's vehicle is of the race's class and tier */
static bool paid_for(int e, unsigned seats)
{
    for (int s = 0; s < NET_MAX_NODES; s++) if (seats >> s & 1) { const netplayer_t *p = &netplay.player[s]; if (vehicle_class(p->veh) != EVENTS[e].cls || ride_tier(p->veh, &p->ride) != EVENTS[e].tier) return false; }
    return true;
}

void netplay_start(int e, unsigned seats)
{
    uint8_t seat[RACERS], veh[RACERS]; int n = 0; count = count % 250 + 1; round_ = begun[netplay.seat] = count; lead = netplay.seat; event = e; seats |= 1 << netplay.seat;
    for (int s = 0; s < NET_MAX_NODES; s++) if (netplay.player[s].here && (seats >> s & 1)) { seat[n] = s; veh[n++] = s == netplay.seat ? netplay.veh : netplay.player[s].veh; }
    netplay.paid = paid_for(e, seats); netplay.stage = netplay.mode == NM_CITY ? me.story.chapter : 0; netplay.skill = set_skill(&me.set); begin(seat, veh, n);
}

bool netplay_begins(int *e) { if (starts != 1) return false; starts = 2; *e = event; return true; }
void netplay_in_race(bool in) { in_race = in && netplay.on; if (!in) race_field.on = false; starts = 0; since = 0; if (in_race) share_out(); }

/* ---------------------------------------------------------------- the shared city */
static bool seen(int s) { return s != netplay.seat && netplay.player[s].here && netplay.where != AT_NOWHERE && at_[s].where == netplay.where; }
const car_t *netplay_car(int s) { return netplay.on && seen(s) && visitor[s][0].on ? &visitor[s][0].c : NULL; }

unsigned netplay_beside(const car_t *car)
{
    unsigned m = 0; if (netplay.on && netplay.mode == NM_CITY) for (int s = 0; s < NET_MAX_NODES; s++) { const car_t *c = netplay_car(s); if (c && netplay.player[s].free && hypotf(c->x - car->x, c->z - car->z) < 32) m |= 1 << s; }
    return m;
}

void netplay_ask(int e, unsigned seats)
{
    ask_id++; netplay.asking = (typeof(netplay.asking)){ .on = true, .paid = paid_for(e, seats | 1 << netplay.seat), .event = e, .with = seats, .left = 15 }; netplay.asked.on = false;
}

void netplay_answer(bool yes) { to_lead = netplay.asked.lead; to_yes = netplay.asked.yes = yes; if (!yes) netplay.asked.on = false; }

void netplay_move(car_t *car, const carspec_t *spec, float dt)
{
    if (!netplay.on || netplay.mode != NM_CITY) return;
    for (int s = 0; s < NET_MAX_NODES; s++) if (seen(s)) for (int k = 0; k < RACERS; k++) if (visitor[s][k].on) {
        visitor_t *v = &visitor[s][k]; move(&v->c, &v->g, dt); const float d = hypotf(v->c.x - car->x, v->c.z - car->z);
        /* who turns up in the same spot, as when leaving a shop, does not push until they are apart */
        if (d > 5.5f) v->apart = true; if (!v->apart) continue;
        if (d < 7) car_bump(car, spec, &v->c, &v->spec);
        if (race.state == RACE_ON || race.state == RACE_DONE) for (int q = 1; q < race.nr; q++) if (!race.r[q].remote) car_bump(race.r[q].c, race.r[q].spec, &v->c, &v->spec);
    }
}

int netplay_meet(meet_t *o)
{
    int n = 0; if (netplay.on) for (int s = 0; s < NET_MAX_NODES; s++) if (seen(s)) for (int k = 0; k < RACERS; k++) if (visitor[s][k].on) o[n++] = (meet_t){ &visitor[s][k].c, &visitor[s][k].spec, false, visitor[s][k].own };
    return n;
}

int netplay_cars(drawcar_t *o, float x, float z)
{
    int n = 0; if (netplay.on) for (int s = 0; s < NET_MAX_NODES; s++) if (seen(s)) for (int k = 0; k < RACERS; k++) {
        const visitor_t *v = &visitor[s][k]; const car_t *c = &v->c; if (!v->on || hypotf(c->x - x, c->z - z) > 235) continue;
        o[n++] = (drawcar_t){ .veh = v->veh, .look = &v->look, .x = c->x, .y = c->y, .z = c->z, .h = c->h, .pitch = c->pitch, .roll = c->roll, .tpitch = c->tpitch, .troll = c->troll, .steer = c->steer, .spin_f = c->spin_f, .spin_r = c->spin_r, .brake = v->brake, .nitro = c->nitro_on, .beam = .45f };
        car_flipped(c, &o[n - 1].x, &o[n - 1].y, &o[n - 1].z, &o[n - 1].troll);
    }
    return n;
}
