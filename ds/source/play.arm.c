/* Traffic and a race. Who drives here follows a curve and has no tyres to work out: on the DS there is time for one car with the full
   driving model at 60 pictures a second, and that is the player's. The traffic's ways are those of the N64 game's traffic.c, the race is its DOWNTOWN DASH. */
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "streets.h"
#include "play.h"

npc_t npc[NPCS]; float knock; race_t race;
#include "races.h"
typedef struct { uint8_t a, b, kind; float half; } net_road_t;
#include "highway_line.h"
static const carspec_t OTHER = { "", 1250 };
static uint32_t seed = 12345; static int turn_now;
static float rnd(void) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) * (1.0f / 16777216.0f); }
float race_pace = 1, race_dash[256], race_pull[40];
static float stretch[RIVALS];
static const float LADDER[5] = { 1, 1, 1.30f, 1.52f, 1.62f };     /* the least a rival of each tier can do */
#define CLAMP_(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/* ---------------------------------------------------------------- traffic */
static float stop_at(int i, int j, bool alongx) { return city_corner(i, j) ? CITY_R : (alongx ? city_half_x(i) : city_half_z(j)) + 3.5f; }
static float lane_off(int i, int j, bool alongx, int lane) { const float h = alongx ? city_half_z(j) : city_half_x(i); return h > 9 ? (lane ? 7.6f : 2.9f) : 2.7f; }
static void point(float *o, int i, int j, int di, int dj, float along, int lane)
{
    const float off = lane_off(i, j, di != 0, lane); o[0] = plan_city.xs[i] + di * along - dj * off; o[1] = plan_city.zs[j] + dj * along + di * off;
}
static void curve(npc_t *c, const float *a, int di, int dj, const float *b, int ei, int ej)
{
    const float d = fabsf(b[0] - a[0]) + fabsf(b[1] - a[1]); const bool turn = di != ei || dj != ej; const float k = turn ? d * .5f * .5523f : d / 3;
    c->p[0][0] = a[0]; c->p[0][1] = a[1]; c->p[1][0] = a[0] + di * k; c->p[1][1] = a[1] + dj * k; c->p[2][0] = b[0] - ei * k; c->p[2][1] = b[1] - ej * k; c->p[3][0] = b[0]; c->p[3][1] = b[1];
    c->len = fmaxf(1, turn ? d * .785f : d); c->t = 0;
}
static float chase_to[2];           /* where those who are called to a chase drive to */
static void choose(npc_t *c)
{
    const int way[3][2] = { { c->di, c->dj }, { -c->dj, c->di }, { c->dj, -c->di } }; float best = -1;
    for (int k = 0; k < 3; k++) { const int e = c->ni + way[k][0], f = c->nj + way[k][1]; if (e < 0 || f < 0 || e >= plan_city.nx || f >= plan_city.nz) continue; float w = rnd() * (k ? 1 : 2); if (c->chase) w = (plan_city.xs[e] - plan_city.xs[c->ni]) * (chase_to[0] - plan_city.xs[c->ni]) + (plan_city.zs[f] - plan_city.zs[c->nj]) * (chase_to[1] - plan_city.zs[c->nj]) + 1e6f + rnd() * 2000; if (w > best) { best = w; c->next = k; } }
}
static void street(npc_t *c, int i, int j, int di, int dj)
{
    float a[2], b[2]; const int e = i + di, f = j + dj; point(a, i, j, di, dj, stop_at(i, j, di != 0), c->lane); point(b, e, f, di, dj, -stop_at(e, f, di != 0), c->lane);
    curve(c, a, di, dj, b, di, dj); c->ni = e; c->nj = f; c->di = di; c->dj = dj; c->turning = false; choose(c);
}
static void junction(npc_t *c)
{
    const int di = c->di, dj = c->dj, way[3][2] = { { di, dj }, { -dj, di }, { dj, -di } }, ei = way[c->next][0], ej = way[c->next][1]; const float a[2] = { c->p[3][0], c->p[3][1] }; float b[2];
    point(b, c->ni, c->nj, ei, ej, stop_at(c->ni, c->nj, ei != 0), c->lane); curve(c, a, di, dj, b, ei, ej); c->turning = c->next != 0; c->di = ei; c->dj = ej; c->ni = -1 - c->ni;
}
static void along(npc_t *c)
{
    if (c->ni >= 0) { c->x = c->p[0][0] + (c->p[3][0] - c->p[0][0]) * c->t; c->z = c->p[0][1] + (c->p[3][1] - c->p[0][1]) * c->t; c->sh = c->di; c->ch = c->dj; return; }      /* a street is straight */
    const float t = c->t, s = 1 - t, b0 = s * s * s, b1 = 3 * s * s * t, b2 = 3 * s * t * t, b3 = t * t * t, (*p)[2] = c->p;
    c->x = b0 * p[0][0] + b1 * p[1][0] + b2 * p[2][0] + b3 * p[3][0]; c->z = b0 * p[0][1] + b1 * p[1][1] + b2 * p[2][1] + b3 * p[3][1];
    const float dx = s * s * (p[1][0] - p[0][0]) + 2 * s * t * (p[2][0] - p[1][0]) + t * t * (p[3][0] - p[2][0]), dz = s * s * (p[1][1] - p[0][1]) + 2 * s * t * (p[2][1] - p[1][1]) + t * t * (p[3][1] - p[2][1]), l = 1 / (sqrtf(dx * dx + dz * dz) + 1e-4f);
    c->sh = dx * l; c->ch = dz * l;
}
/* ---- on the highway: along its one-way roads, three lanes each. ni is the road, nj the point of its line, t how far to the next one */
static bool main_road(int r) { return HIGHWAY_ROAD[r].half > 7; }
static void hw_along(npc_t *c, float dt)
{
    const short *p = HIGHWAY_LINE[HIGHWAY_FROM[c->ni] + c->nj], *q = p + 2; float dx = (q[0] - p[0]) * .0625f, dz = (q[1] - p[1]) * .0625f, l = sqrtf(dx * dx + dz * dz); c->t += c->v * dt / l;
    if (c->t >= 1) {
        c->t -= 1; c->nj++;
        if (HIGHWAY_FROM[c->ni] + c->nj + 1 >= HIGHWAY_FROM[c->ni + 1]) { const int b = HIGHWAY_ROAD[c->ni].b; c->nj = 0; for (int r = 0; r < 30; r++) if (main_road(r) && HIGHWAY_ROAD[r].a == b) { c->ni = r; break; } }
        p = HIGHWAY_LINE[HIGHWAY_FROM[c->ni] + c->nj]; q = p + 2; dx = (q[0] - p[0]) * .0625f; dz = (q[1] - p[1]) * .0625f; l = sqrtf(dx * dx + dz * dz);
    }
    if (l < .1f) { dx = c->sh; dz = c->ch; l = 1; } const float k = dt > 0 ? fminf(1, 4 * dt) : 1; c->sh += (dx / l - c->sh) * k; c->ch += (dz / l - c->ch) * k;
    const float off = c->lane * 5 - 5, x = p[0] * .0625f + dx * c->t, z = p[1] * .0625f + dz * c->t; c->x = x + c->ch * off; c->z = z - c->sh * off;
}
int highway_points(const short (**p)[2]) { *p = HIGHWAY_LINE; return sizeof HIGHWAY_LINE / sizeof *HIGHWAY_LINE; }
static void hw_arrive(npc_t *c, const car_t *me)
{
    for (int tries = 0; tries < 24; tries++) {
        const int r = 18 + (int)(rnd() * 12), n = HIGHWAY_FROM[r + 1] - HIGHWAY_FROM[r], j = rnd() * (n - 1); const short *p = HIGHWAY_LINE[HIGHWAY_FROM[r] + j]; const float dx = p[0] * .0625f - me->x, dz = p[1] * .0625f - me->z, d = dx * dx + dz * dz; if (d < 110 * 110 || d > 240 * 240) continue;
        *c = (npc_t){ .look = RIVALS + (int)(rnd() * 6), .lane = rnd() * 3, .way = 1, .ni = r, .nj = j, .cruise = 25 + rnd() * 6 }; hw_along(c, 0);
        bool room = true; for (int k = 0; k < NPCS; k++) if (npc[k].on && fabsf(npc[k].x - c->x) + fabsf(npc[k].z - c->z) < 26) room = false;
        if (!room) continue;
        c->on = true; c->v = c->cruise; c->gap = 99; c->y = city_height(c->x, c->z); return;
    }
}
static void arrive(npc_t *c, const car_t *me, float nearest)
{
    if (!in_city(me->x, me->z)) { hw_arrive(c, me); return; }
    for (int tries = 0; tries < 6; tries++) {
        const int i = rnd() * plan_city.nx, j = rnd() * plan_city.nz, w = rnd() * 4, di = w == 0 ? 1 : w == 1 ? -1 : 0, dj = w == 2 ? 1 : w == 3 ? -1 : 0; if (i + di < 0 || j + dj < 0 || i + di >= plan_city.nx || j + dj >= plan_city.nz) continue;
        *c = (npc_t){ .look = RIVALS + (int)(rnd() * 6), .lane = rnd() * 2, .cruise = 9 + rnd() * 5 }; street(c, i, j, di, dj); c->t = rnd() * .8f; along(c);
        const float dx = c->x - me->x, dz = c->z - me->z, d = dx * dx + dz * dz; if (d < nearest * nearest || d > 230 * 230) continue;
        bool room = true; for (int k = 0; k < NPCS; k++) if (npc[k].on && fabsf(npc[k].x - c->x) + fabsf(npc[k].z - c->z) < 14) room = false;
        if (!room) continue;
        c->on = true; c->v = c->cruise; c->gap = 99; c->y = city_height(c->x, c->z); return;
    }
}
/* how much room there is ahead of it, to the nearest of all the others */
static float room_ahead(const npc_t *c, const car_t *me, float reach)
{
    float best = 99;
    for (int k = -1; k < NPCS; k++) {
        if (k >= 0 && (!npc[k].on || &npc[k] == c)) continue;
        const float dx = (k < 0 ? me->x : npc[k].x) - c->x, dz = (k < 0 ? me->z : npc[k].z) - c->z; if (fabsf(dx) > reach || fabsf(dz) > reach) continue;
        const float a = dx * c->sh + dz * c->ch; if (a < 1 || a > reach || fabsf(dx * c->ch - dz * c->sh) > 2.0f) continue;
        if (a - 5.2f < best) best = a - 5.2f;
    }
    return best;
}
static void traffic_step(npc_t *c, int k, const car_t *me, float dt)
{
    if (!c->on) { arrive(c, me, 80); return; }
    const float dx = c->x - me->x, dz = c->z - me->z; if (dx * dx + dz * dz > (c->way ? 270 * 270 : 250 * 250)) { c->on = false; return; }
    if (c->loose) {
        const float slow = clampf(1 - 1.3f * dt, 0, 1); c->vx *= slow; c->vz *= slow; c->r *= slow; c->x += c->vx * dt; c->z += c->vz * dt; c->h += c->r * dt; c->sh = sinf(c->h); c->ch = cosf(c->h); c->v = 0;
        float nx, nz, d; if (city_collide(c->x, c->y, c->z, 1.1f, &nx, &nz, &d)) { c->x += nx * d; c->z += nz * d; const float in = c->vx * nx + c->vz * nz; if (in < 0) { c->vx -= 1.3f * in * nx; c->vz -= 1.3f * in * nz; } }
        c->still += dt; if (c->still > 5 && dx * dx + dz * dz > 45 * 45) c->on = false;
        return;
    }
    if (c->way) {
        if (((k + turn_now) & 3) == 0) c->gap = room_ahead(c, me, 60);
        float most = c->cruise; if (c->gap < 50) most = fminf(most, c->gap > 0 ? sqrtf(10 * c->gap) : 0);
        c->brake = most < c->v - .3f; c->v = c->v < most ? fminf(most, c->v + 3 * dt) : fmaxf(most, c->v - 9 * dt); hw_along(c, dt); return;
    }
    if (((k + turn_now) & 3) == 0) { c->gap = room_ahead(c, me, 24); c->stuck = c->gap < 1 && c->v < .5f ? c->stuck + 4 * dt : c->stuck > 7 && c->stuck < 9 ? c->stuck + 4 * dt : 0; }
    float most = c->turning ? 5.5f : c->cruise, rem = c->len * (1 - c->t);
    if (c->ni >= 0) {
        if (c->next) { const float q = sqrtf(30 + 6 * rem); if (q < most) most = q; }
        if (rem < 26 && rem > .6f && !c->chase && signal_at(c->ni, c->nj, c->di != 0) != SIGNAL_GO) { const float q = sqrtf(8 * fmaxf(0, rem - 1)); if (q < most && c->v * c->v < 14 * rem + 4) most = q; }
    }
    if (c->gap < 20 && c->stuck < 7) { const float q = c->gap > 0 ? sqrtf(8 * c->gap) : 0; if (q < most) most = q; }      /* whoever has waited for long squeezes past */
    c->brake = most < c->v - .3f || most < 1; c->v = c->v < most ? fminf(most, c->v + 3 * dt) : fmaxf(most, c->v - 9 * dt);
    c->t += c->v * dt / c->len; if (c->t >= 1) { if (c->ni >= 0) junction(c); else street(c, -1 - c->ni, c->nj, c->di, c->dj); }
    along(c);
}

/* ---------------------------------------------------------------- the race */
static float carry; static void add(float x, float z) { if (race.n < PATH_MOST) { race.x[race.n] = x; race.z[race.n++] = z; } }
static void heading(const event_t *e, int a, int b, int *dx, int *dz) { const int8_t *p = e->at[a % e->n], *q = e->at[b % e->n]; *dx = (q[0] > p[0]) - (q[0] < p[0]); *dz = (q[1] > p[1]) - (q[1] < p[1]); }
int race_rivals(int event) { return EVENT[event].kind == SPEED ? 0 : event == DUEL || event == BOSS ? 1 : RIVALS; }
float race_gate(int k) { return LINE_AT + (race.line - LINE_AT) * (k + 1) * .25f; }
/* a route over the highway, a point every 8 m */
static void hw_lay(const event_t *e)
{
    const typeof(WAY[0]) *w = &WAY[e->layout]; float left = 0, gone = 0, px = 0, pz = 0; bool any = false; const int rounds = w->open ? 1 : e->laps + 1; const float want = w->open ? 1e9f : w->line + 330;
    for (int k = 0; k < w->n * rounds; k++) {
        if (k && k % w->n == 0 && race.round == 0) race.round = gone;
        if (k >= w->n * (rounds - 1) && race.round > 0 && gone > race.round * (rounds - 1) + want) break;
        const int r = w->road[k % w->n]; for (int i = HIGHWAY_FROM[r]; i < HIGHWAY_FROM[r + 1]; i++) {
            const float x = HIGHWAY_LINE[i][0] * .0625f, z = HIGHWAY_LINE[i][1] * .0625f; if (!any) { any = true; px = x; pz = z; continue; }
            const float dx = x - px, dz = z - pz, l = sqrtf(dx * dx + dz * dz); if (l < .01f) continue;
            for (; left < l; left += 8) add(px + dx * left / l, pz + dz * left / l);
            left -= l; gone += l; px = x; pz = z;
        }
    }
    race.line = w->open ? race.n * 8 - 300 : w->line + race.round * e->laps; if (!w->open) { const int n = race.line / 8 + 38; if (race.n > n) race.n = n; }
}
int race_vehicle(int cls, int tier, int k)
{
    static const uint8_t D[2][4][5] = { { { 0, 1, 10, 16, 9 }, { 4, 11, 12, 17, 26 }, { 5, 13, 14, 18, 27 }, { 15, 19, 29, 15, 29 } }, { { 8, 6, 8, 6, 8 }, { 7, 22, 23, 22, 7 }, { 20, 24, 20, 24, 20 }, { 21, 25, 21, 25, 21 } } }; return D[cls == 2][tier - 1][k % 5];
}
/* down the street the player is on, turning corners as it goes: the N64 game's wander() */
void race_duel(const car_t *c, int cls, int tier, float hard, int who)
{
    static const char *const NAME[] = { "JINX", "RAZOR", "ECHO", "FANG", "COBALT", "MARLOW", "SPARK", "DUSK" }; static const int PAYS[] = { 0, 500, 1200, 3000, 7000 };
    event_t *e = &EVENT[DUEL]; *e = (event_t){ .name = "STREET DUEL", .who = { NAME[who & 7], "", "" }, .kind = SPRINT, .cls = cls, .tier = tier, .hard = hard, .prize = (int)(PAYS[tier] * (1 + hard) / 100) * 100, .rep = 4 + 5 * tier + hard * 8, .veh = { race_vehicle(cls, tier, rnd() * 5) } };
    int i = 0, j = 0, di = 0, dj = 0; const float s = sinf(c->h), k = cosf(c->h); float near = 1e9f; const streets_t *q = &plan_city;
    for (int a = 0; a < q->nx; a++) { const float d = fabsf(q->xs[a] - c->x) + (fabsf(s) > fabsf(k) ? 40 : 0); if (d < near) { near = d; i = a; di = 0; dj = k > 0 ? 1 : -1; } }
    for (int a = 0; a < q->nz; a++) { const float d = fabsf(q->zs[a] - c->z) + (fabsf(k) > fabsf(s) ? 40 : 0); if (d < near) { near = d; j = a; dj = 0; di = s > 0 ? 1 : -1; } }
    if (dj) { j = 0; for (int a = 1; a < q->nz; a++) if (fabsf(q->zs[a] - c->z) < fabsf(q->zs[j] - c->z)) j = a; } else { i = 0; for (int a = 1; a < q->nx; a++) if (fabsf(q->xs[a] - c->x) < fabsf(q->xs[i] - c->x)) i = a; }
    #define IN(a, b) ((a) >= 0 && (b) >= 0 && (a) < q->nx && (b) < q->nz)
    if (!IN(i + di, j + dj)) { di = -di; dj = -dj; }
    e->at[0][0] = i; e->at[0][1] = j; e->n = 1;
    for (int leg = 0; leg < 5; leg++) {
        int far = rnd() < .55f ? 2 : 1; if (!IN(i + di * far, j + dj * far)) far = 1; i += di * far; j += dj * far; e->at[e->n][0] = i; e->at[e->n++][1] = j;
        const int t = di, flip = rnd() < .5f ? 1 : -1; di = -dj * flip; dj = t * flip; if (!IN(i + di, j + dj)) { di = -di; dj = -dj; }
    }
    #undef IN
}
void race_spot(int event, float *x, float *z, float *sh, float *ch)
{
    const event_t *e = &EVENT[event];
    if (e->layout) {
        float go = WAY[e->layout].line - 8 + (e->kind == SPEED ? 60 : 0); int i = HIGHWAY_FROM[WAY[e->layout].road[0]];
        for (;; i++) { const short *p = HIGHWAY_LINE[i]; const float dx = (p[2] - p[0]) * .0625f, dz = (p[3] - p[1]) * .0625f, l = sqrtf(dx * dx + dz * dz); if (go > l) { go -= l; continue; } *x = p[0] * .0625f + dx * go / l; *z = p[1] * .0625f + dz * go / l; *sh = dx / l; *ch = dz / l; return; }
    }
    int dx, dz; heading(e, 0, 1, &dx, &dz); *x = plan_city.xs[e->at[0][0]] + dx * 44; *z = plan_city.zs[e->at[0][1]] + dz * 44; *sh = dx; *ch = dz;
}
void race_lay(int event)
{
    const event_t *e = &EVENT[event]; const int legs = e->laps ? e->n * e->laps + 1 : e->n - 1; float x = 0, z = 0, gone = 0; race.event = event; race.n = race.corners = 0; race.round = race.line = 0; carry = 0; STEP = e->layout ? 8 : 4; LINE_AT = e->layout ? WAY[e->layout].line : 28;
    if (e->layout) hw_lay(e); else {
    for (int k = 0; k < legs; k++) {
        const int p = e->at[(k + 1) % e->n][0], q = e->at[(k + 1) % e->n][1], i = e->at[k % e->n][0], j = e->at[k % e->n][1]; int dx, dz, fx = 0, fz = 0; heading(e, k, k + 1, &dx, &dz);
        if (!k) { x = plan_city.xs[i] + dx * 24; z = plan_city.zs[j] + dz * 24; }
        else if (e->laps && k % e->n == 0) { const float d = gone + (plan_city.xs[i] + dx * (24 + LINE_AT) - x) * dx + (plan_city.zs[j] + dz * (24 + LINE_AT) - z) * dz; if (race.round == 0) race.round = d - LINE_AT; race.line = d; }      /* once more over the line */
        const bool last = k == legs - 1; if (!last) heading(e, k + 1, k + 2, &fx, &fz);
        const float half = (city_half_x(p) + city_half_z(q)) * .5f, R = last || (fx == dx && fz == dz) ? 0 : city_corner(p, q) ? CITY_R : (1.414f * half - 2.6f) / .414f;
        const float ex = plan_city.xs[p] - dx * R, ez = plan_city.zs[q] - dz * R, len = fabsf(ex - x) + fabsf(ez - z); float t = carry; for (; t < len; t += STEP) add(x + dx * t, z + dz * t); carry = t - len; x = ex; z = ez; gone += len;
        if (last) break;
        if (R == 0) continue;
        const float arc = R * 1.5708f;      /* a quarter of a circle that clips the inside corner */
        if (!city_corner(p, q) && race.corners < 32) { race.turn[race.corners].x = plan_city.xs[p]; race.turn[race.corners].z = plan_city.zs[q]; race.turn[race.corners].dx = dx; race.turn[race.corners].dz = dz; race.turn[race.corners].ex = fx; race.turn[race.corners].ez = fz; race.turn[race.corners++].k = race.n + (int)(arc * .5f / STEP); }
        for (t = carry; t < arc; t += STEP) { const float a = t / R, c = cosf(a), g = sinf(a); add(x + dx * R * g + fx * R * (1 - c), z + dz * R * g + fz * R * (1 - c)); } carry = t - arc; x += dx * R + fx * R; z += dz * R + fz * R; gone += arc;
    }
    if (e->laps && race.n > race.line / STEP + 40) race.n = race.line / STEP + 40;       /* not round the next corner when all is over */
    if (!e->laps) race.line = e->dist ? LINE_AT + e->dist : (race.n - 1) * STEP - 48;
    }
    const float top = e->layout ? 100 : 70;
    for (int k = 0; k < race.n; k++) {
        const int a = k ? k - 1 : 0, b = k < race.n - 1 ? k + 1 : k; const float dx = race.x[b] - race.x[a], dz = race.z[b] - race.z[a], l = 1 / sqrtf(dx * dx + dz * dz); race.sx[k] = dx * l; race.sz[k] = dz * l;
    }
    for (int k = 0; k < race.n; k++) {      /* how fast through the bends, then backwards: room to brake */
        const int a = k ? k - 1 : 0, b = k < race.n - 1 ? k + 1 : k; const float bend = fabsf(race.sx[a] * race.sz[b] - race.sz[a] * race.sx[b]) / ((b - a) * STEP); race.bend[k] = race.lim[k] = bend > .001f ? fminf(top, sqrtf(14.5f / bend)) : top;
    }
    for (int k = race.n - 2; k >= 0; k--) race.lim[k] = fminf(race.lim[k], sqrtf(race.lim[k + 1] * race.lim[k + 1] + 2 * 7.5f * STEP));
}
static void rival_place(npc_t *c)
{
    const float a = clampf(c->at / STEP, 0, race.n - 1.01f); const int k = a; const float f = a - k, sh = race.sx[k] + (race.sx[k + 1] - race.sx[k]) * f, ch = race.sz[k] + (race.sz[k + 1] - race.sz[k]) * f;
    c->x = race.x[k] + (race.x[k + 1] - race.x[k]) * f + ch * c->side; c->z = race.z[k] + (race.z[k + 1] - race.z[k]) * f - sh * c->side; c->sh = sh; c->ch = ch;
}
void race_start(car_t *me, int event)
{
    race_lay(event); race.lap = 1;
    const event_t *e = &EVENT[event]; const bool drag = e->kind == DRAG; const float good = (.97f + .03f * e->hard) * fmaxf(LADDER[e->tier] * (e->cls == 2 ? .94f : 1), 1 + .85f * (race_pace - 1));
    police_gone(); race.gate = race.flash = 0; race.sum = 0; const int rivals = race_rivals(event);
    for (int k = 0; k < RIVALS; k++) npc[k].on = false;
    for (int k = 0; k < rivals; k++) {
        npc[k] = (npc_t){ .on = true, .look = k, .at = drag ? LINE_AT - 4 : LINE_AT - 6 - 6 * k, .skill = good - .035f * k }; stretch[k] = 1.035f - .05f * e->hard + .022f * k;
        npc[k].side = npc[k].goal = drag ? 4.8f - 3.2f * k : k & 1 ? -2.6f : 2.6f; rival_place(&npc[k]); npc[k].y = city_height(npc[k].x, npc[k].z);
    }
    const int s = (drag ? LINE_AT - 4 : LINE_AT - 6 - 6 * rivals) / STEP; const float side = drag ? -4.8f : -2.6f; place_car(me, race.x[s] + race.sz[s] * side, race.z[s] - race.sx[s] * side, atan2f(race.sx[s], race.sz[s]));
    if (drag) for (int k = RIVALS; k < NPCS; k++) npc[k].on = false;
    for (int k = RIVALS; k < NPCS; k++) { const float dx = npc[k].x - me->x, dz = npc[k].z - me->z; if (dx * dx + dz * dz < 80 * 80) npc[k].on = false; }
    race.state = COUNT; race.t = 3.6f; race.at = s * STEP; race.time = race.off = 0; race.place = rivals + 1;
}
void race_quit(void) { race.state = FREE; for (int k = 0; k < RIVALS; k++) npc[k].on = false; }
void race_back(car_t *me) { const int k = clampf(race.at / STEP, 0, race.n - 1); place_car(me, race.x[k], race.z[k], atan2f(race.sx[k], race.sz[k])); race.off = 0; }
void race_step(car_t *me, float dt)
{
    if (race.state == FREE) return;
    if (race.state == COUNT) { race.t -= dt; if (race.t <= 0) race.state = RACE; return; }
    race.t += dt; if (race.state == DONE) return;
    /* where the player is: only the stretch round the last place is looked at, so no corner can be left out */
    race.time += dt; const int was = race.at / STEP; int best = was; float least = 1e9f;
    for (int k = was - 3; k < was + 8; k++) { if (k < 0 || k >= race.n) continue; const float dx = me->x - race.x[k], dz = me->z - race.z[k], d = dx * dx + dz * dz; if (d < least) { least = d; best = k; } }
    race.off = least > 42 * 42 ? race.off + dt : 0; if (least < 42 * 42) race.at = clampf(best * STEP + (me->x - race.x[best]) * race.sx[best] + (me->z - race.z[best]) * race.sz[best], 0, race.n * STEP);
    if (race.round > 0) race.lap = CLAMP_(1 + (int)((race.at - LINE_AT) / race.round), 1, EVENT[race.event].laps);
    if (EVENT[race.event].kind == SPEED) {
        if (race.gate < 4 && race.at >= race_gate(race.gate)) { race.flash = me->speed * 3.6f; race.sum += race.flash; race.gate++; }
        if (race.at >= race.line) { const short *t = EVENT[race.event].target; race.place = race.sum >= t[0] ? 1 : race.sum >= t[1] ? 2 : race.sum >= t[2] ? 3 : 4; race.state = DONE; race.t = 0; }
        return;
    }
    race.place = 1; for (int k = 0; k < race_rivals(race.event); k++) if (npc[k].time > 0 || npc[k].at > race.at) race.place++;
    if (race.at >= race.line) { race.state = DONE; race.t = 0; }
}
static void rival_step(npc_t *c, int id, const car_t *me, float dt)
{
    if (race.state == COUNT) return;
    if (EVENT[race.event].kind == DRAG && c->time == 0) {       /* a straight line: as the player's own vehicle would do it, a little slower or faster */
        const float t = (race.time + (race.state == DONE ? race.t : 0)) / stretch[id] * 10; const int q = clampf(t, 0, 253); const float was = c->at; c->at = fmaxf(was, LINE_AT - 4 + race_dash[q] + (race_dash[q + 1] - race_dash[q]) * (t - q)); c->v = (c->at - was) / dt; c->brake = false; rival_place(c);
        if (c->at >= race.line) c->time = race.state == RACE ? race.time : race.time + race.t; return;
    }
    const int k = clampf(c->at / STEP, 0, race.n - 1); const float help = race.state == RACE ? clampf((race.at - c->at) * .0012f, -.09f, .06f) : 0, good = c->skill + help;
    float most = race.lim[k] * (.5f + .5f * good) * .98f; if (c->time > 0) most = fminf(most, sqrtf(fmaxf(0, 8 * ((race.n - 2 - id * 2) * STEP - c->at))));
    /* past whoever is in the way */
    if (((id + turn_now) & 3) == 0) {
        float near = 99, over = 0, his = 0;
        for (int q = -1; q < NPCS; q++) {
            if (q == id || (q >= 0 && !npc[q].on)) continue;
            const float dx = (q < 0 ? me->x : npc[q].x) - c->x, dz = (q < 0 ? me->z : npc[q].z) - c->z; if (fabsf(dx) > 34 || fabsf(dz) > 34) continue;
            const float a = dx * c->sh + dz * c->ch, l = dx * c->ch - dz * c->sh; if (a < 2 || a > 10 + c->v * .8f || fabsf(l) > 2.3f || a > near) continue;
            near = a; over = l; his = q < 0 ? me->speed : npc[q].v * (npc[q].sh * c->sh + npc[q].ch * c->ch);
        }
        if (near < 99 && his < c->v + 2) { c->goal = c->side + over + (over > 0 || c->side < -3 ? -2.9f : 2.9f); if (fabsf(c->goal) > 5.5f) c->goal = c->side + over - (c->goal > 0 ? 2.9f : -2.9f); c->gap = near < 9 && fabsf(over) < 1.6f ? his : 99; }
        else { c->gap = 99; if (rnd() < .02f) c->goal = (rnd() - .5f) * 5; }
    }
    if (most > c->gap) most = fmaxf(c->gap, 2);
    const bool hw = EVENT[race.event].layout; float pull; if (hw) { const float s = .965f + .05f * EVENT[race.event].hard - .012f * id + help * .5f, q = clampf(c->v / s * (1 / 3.f), 0, 38); const int i = q; pull = (race_pull[i] + (race_pull[i + 1] - race_pull[i]) * (q - i)) * s; if (pull < 0) pull = 0; } else pull = (fminf(5.4f, 104 / fmaxf(c->v, 1)) - .00038f * c->v * c->v) * good;
    c->brake = most < c->v - 1; c->v = c->v < most ? fminf(most, c->v + pull * dt) : fmaxf(most, c->v - 9.5f * dt); c->at += c->v * dt;
    const float to = race.lim[k] < 24 ? c->goal * .3f : c->goal, rate = fminf(3.2f, c->v * .2f) * dt; c->side += clampf(to - c->side, -rate, rate); rival_place(c);
    if (c->time == 0 && c->at >= race.line) c->time = race.state == RACE ? race.time : race.time + race.t;
}

/* ---------------------------------------------------------------- the police. A patrol is one of the traffic until it sees somebody drive too fast. In a chase each has a car of its
   own: simpler than the player's, but one that has to slow down for bends, runs into walls, into the traffic and the others, and breaks. They follow the way the player took,
   and drive straight at the player when they see it nearby. The rules are those of the N64 game's police.c at its normal level */
police_t police; enum { TRAIL = 128 }; static struct { float x, z, v; } trail[TRAIL]; static int ntrail; static float known;       /* the last place on the trail anybody has seen the player at */
#define T(k) trail[(k) & (TRAIL - 1)]
#define CRUMB 5.0f
enum { PATROL, HUNTS, COMES };          /* npc_t.chase: on patrol; after the player; called, and on its way through the streets */
const float SPOT[SPOTS][3] = { { 51.0f, -62.5f, 0 }, { -355.0f, 208.5f, 0 }, { 296.5f, -151.5f, 0 }, { -243.5f, -266.5f, 0 }, { 70.1f, -266.5f, 0 }, { 167.5f, -31.0f, 0 }, { 51.0f, -157.5f, 0 }, { -181.5f, -68.5f, 0 }, { -98.5f, 65.0f, 0 }, { 296.5f, 208.5f, 0 }, { -243.5f, 305.0f, 0 }, { -355.0f, -151.5f, 0 } };
float spot_rest[SPOTS]; static float away[COPS]; static int fallen, hurt_now;      /* seconds until the next one may come; knocked out since police_step() looked last */
static float limit(const car_t *me) { return in_city(me->x, me->z) ? 28 : 54; }
void police_gone(void) { police = (police_t){ .rest = 8, .spot = -1 }; for (int k = COP; k < NPCS; k++) { npc[k].on = false; away[k - COP] = 0; } }
int police_rep(void) { return 8 + 2 * police.most + clampf(police.time / 12, 0, 15) + 8 * (police.down < 12 ? police.down : 12); }
int police_fine(int cash, int tier) { const int most = 1000 << (tier - 1), f = clampf(cash * .08f, 50, most) + 25 * police.down * tier; return f < cash ? f / 10 * 10 : cash; }
static bool sight(const npc_t *c, const car_t *me)
{
    const float dx = me->x - c->x, dz = me->z - c->z, d = sqrtf(dx * dx + dz * dz); if (fabsf(me->y - c->y) > 7) return false; if (!in_city(me->x, me->z)) return true;
    const int n = d / 7; float nx, nz, q; for (int k = 1; k < n; k++) { const float f = (float)k / n; if (city_collide(c->x + dx * f, c->y + 1.2f, c->z + dz * f, .1f, &nx, &nz, &q)) return false; } return true;
}
/* a knock, in shares of its health. At none it rolls to a stop and its lights go out */
static void cop_hurt(npc_t *c, float share)
{
    if (c->loose) return; c->hp -= fminf(share, .34f); police.hurt = c->hp > 0 ? c->hp : 0; police.shown = 2.5f; if (c->hp > 0) return;
    c->loose = true; c->h = atan2f(c->sh, c->ch); c->vx = c->sh * c->v + c->vx; c->vz = c->ch * c->v + c->vz; c->r = rnd() < .5f ? 2.4f : -2.4f; c->still = 0; c->brake = false; away[c - npc - COP] = 12; if (police.chase) fallen++;
}
static void hunt(npc_t *c)          /* out of the streets and after the player */
{
    int best = -1; float least = 1e9f; for (int k = ntrail - 1; k >= 0 && k > ntrail - 60; k--) { const float a = T(k).x - c->x, b = T(k).z - c->z, d = a * a + b * b; if (d < least) { least = d; best = k; } }
    c->chase = HUNTS; c->at = best < 0 ? 0 : best; c->vx = c->vz = c->r = c->stuck = c->back = 0; c->way = 0; c->loose = false; c->goal = c->v; c->ox = c->x + c->sh * 20; c->oz = c->z + c->ch * 20;
}
/* what its driver decides, every few pictures: where to (ox, oz) and how fast (goal) */
static void cop_think(npc_t *c, int id, const car_t *me, float d, bool sees)
{
    while (c->at < ntrail - 1) { const int i = c->at; const float ax = T(i).x - c->x, az = T(i).z - c->z, bx = T(i + 1).x - c->x, bz = T(i + 1).z - c->z; if (bx * bx + bz * bz > ax * ax + az * az) break; c->at++; }
    if (c->at < ntrail - TRAIL + 4) c->at = ntrail - TRAIL + 4;
    const int i = c->at, behind = ntrail - 1 - i; const float far = clampf((d - 20) / 70, 0, 1); float fast;
    if (sees && (d < (c->v < 10 ? 18 : 34) || behind < 3)) {
        /* the first goes for the tail, the second comes up beside the player and turns in, the third gets in front */
        const float lead = clampf(d / fmaxf(10, c->v), 0, .7f), sp = sinf(me->h), cp = cosf(me->h), along = me->speed < 6 ? 0 : id == 0 ? -1.2f : id == 1 ? 1.2f : 5, side = me->speed < 6 ? 0 : id == 0 ? .7f : id == 1 ? (d > 7 ? 2.5f : .6f) : (d > 7 ? -2.5f : -.6f);
        c->ox = me->x + me->vx * lead + sp * along + cp * side; c->oz = me->z + me->vz * lead + cp * along - sp * side; fast = me->speed + clampf(d * .6f, 2, 14 + 5 * far);
        if (me->speed < 5) fast = d < 7.5f ? 0 : clampf((d - 6) * 1.1f, 3, 24);        /* it has stopped: box it in */
    } else {
        const int end = sees || police.seen ? ntrail - 1 : clampf(known, 0, ntrail - 1); int to = i + 1 + (int)((6 + c->v * .42f) / CRUMB); if (to > end) to = end; if (to < 0) to = 0; c->ox = T(to).x; c->oz = T(to).z; fast = 90;
        if (id == 1 && to > 0 && behind > 8) { const float ux = T(to).x - T(to - 1).x, uz = T(to).z - T(to - 1).z; c->ox += uz * .26f; c->oz -= ux * .26f; }
        /* about as fast as the player was there, and no faster than it can stop where the trail goes cold */
        for (int s = 1; s < 22 && i + s <= end; s += 3) { const float v = fmaxf(T(i + s).v * 1.17f + 5 * far, 13), q = v * v + 11 * (s * CRUMB - 5); if (q < fast * fast) fast = sqrtf(q); }
        if (end < ntrail - 1 || !police.seen) fast = fminf(fast, sqrtf(fmaxf(0, 10 * ((end - i) * CRUMB - 4))));
        fast = fminf(fast, sqrtf((me->speed + 14 + 9 * far) * (me->speed + 14 + 9 * far) + 11 * behind * CRUMB));
    }
    /* round whoever is in the way, seen as late as by somebody with eyes for the player only */
    float tx = c->ox - c->x, tz = c->oz - c->z, near = 6 + c->v * .55f; const float l = 1 / (sqrtf(tx * tx + tz * tz) + .1f), ux = tx * l, uz = tz * l;
    if (c->v > 6) for (int k = RIVALS; k < NPCS; k++) {
        const npc_t *o = &npc[k]; if (!o->on || o == c) continue; const float a = o->x - c->x, b = o->z - c->z; if (fabsf(a) > near || fabsf(b) > near) continue; const float f = a * ux + b * uz, s = a * uz - b * ux; if (f < 1 || f > near || fabsf(s) > 2.6f) continue;
        near = f; const float by = s > 0 ? s - 3.1f : s + 3.1f; c->ox = c->x + ux * f + uz * by; c->oz = c->z + uz * f - ux * by;
    }
    if (c->v < 9 && fast > 3) {         /* slow and close to something: round it */
        static const float TURN[] = { 0, .5f, -.5f, 1, -1, 1.5f, -1.5f }; const float a = atan2f(c->ox - c->x, c->oz - c->z); float nx, nz, q;
        for (int k = 0; k < 7; k++) { const float s = sinf(a + TURN[k]), e = cosf(a + TURN[k]); if (city_collide(c->x + s * 3.5f, c->y, c->z + e * 3.5f, 1.1f, &nx, &nz, &q) || city_collide(c->x + s * 7, c->y, c->z + e * 7, 1.1f, &nx, &nz, &q)) continue; if (k) { c->ox = c->x + s * 12; c->oz = c->z + e * 12; } break; }
    }
    c->goal = fast;
}
static void cop_drive(npc_t *c, const car_t *me, float d, float dt)
{
    /* turn: only as tight as the wheels go and the tyres hold */
    const float tx = c->ox - c->x, tz = c->oz - c->z, turn = atan2f(tx * c->ch - tz * c->sh, tx * c->sh + tz * c->ch), v = fabsf(c->v), most = v < 7.5f ? v / 5.5f : 10.2f / v; float want = c->goal;
    if (fabsf(turn) > .35f) want = fminf(want, 12 + 5 / fabsf(turn) - (fabsf(turn) > 1.6f ? 6 : 0));
    float rate = clampf(turn * 3.5f, -most, most); if (c->back > 0) { c->back -= dt; rate = -rate; want = -6; }
    c->r += (rate - c->r) * fminf(1, 9 * dt); { const float a = c->r * dt, s = c->sh + c->ch * a, e = c->ch - c->sh * a, n = 1.5f - .5f * (s * s + e * e); c->sh = s * n; c->ch = e * n; }
    /* the same kind of engine as the player's car, and some more when it has fallen behind */
    const float top = 50 + 12 * race_pace, x = c->v / top, pull = fminf(6.2f, 125 / fmaxf(v, 1)) * (1 - x * x) * (.55f + .45f * race_pace) * (1 + .5f * clampf((d - 20) / 70, 0, 1));
    c->brake = want < c->v - 1.5f; c->v = c->v < want ? fminf(want, c->v + fmaxf(pull, 0) * dt) : fmaxf(want, c->v - 9 * dt);
    const float fade = clampf(1 - 3 * dt, 0, 1); c->vx *= fade; c->vz *= fade; c->x += (c->sh * c->v + c->vx) * dt; c->z += (c->ch * c->v + c->vz) * dt;
    /* walls: at the nose and at the tail in turn */
    const float end = turn_now & 1 ? 1.2f : -1.2f; float nx, nz, q;
    if (city_collide(c->x + c->sh * end, c->y, c->z + c->ch * end, 1.05f, &nx, &nz, &q)) {
        c->x += nx * q; c->z += nz * q; float a = c->sh * c->v + c->vx, b = c->ch * c->v + c->vz; const float in = -(a * nx + b * nz);
        if (in > 0) { if (in > 5 && d < 90) { cop_hurt(c, .017f * (in - 4)); if (d < 40 && in * .5f > knock) knock = in * .5f; if (c->loose) return; } a += 1.2f * in * nx; b += 1.2f * in * nz; const float on = a * c->sh + b * c->ch; c->v = c->v < 0 ? fminf(on, 0) : fmaxf(on, 0) * (1 - fminf(.5f, in * .02f)); c->vx = clampf(a - on * c->sh, -8, 8); c->vz = clampf(b - on * c->ch, -8, 8); }
    }
    if (c->back <= 0) { c->stuck = v < 1.6f && c->goal > 3 ? c->stuck + dt : fmaxf(0, c->stuck - dt); if (c->stuck > .9f) { c->stuck = 0; c->back = 1.1f; } }
    /* the traffic and the other police cars */
    for (int k = RIVALS; k < NPCS; k++) {
        npc_t *o = &npc[k]; if (!o->on || o == c) continue; const float a = o->x - c->x, b = o->z - c->z; if (fabsf(a) > 4.6f || fabsf(b) > 4.6f) continue;
        const float f = a * c->sh + b * c->ch, s = a * c->ch - b * c->sh, side = fabsf(a * o->ch - b * o->sh) > 1.9f && fabsf(s) > 1.9f; if (side || fabsf(s) > 2.9f || fabsf(f) > 4.4f || (fabsf(s) > 1.9f && fabsf(f) > 3)) continue;
        const float n = 1 / (sqrtf(a * a + b * b) + .01f), ux = a * n, uz = b * n, ovx = o->loose ? o->vx : o->sh * o->v, ovz = o->loose ? o->vz : o->ch * o->v, in = (c->sh * c->v + c->vx - ovx) * ux + (c->ch * c->v + c->vz - ovz) * uz;
        if (k >= COP && o->chase == HUNTS && !o->loose) { c->vx -= ux * 2.5f * dt * 20; c->vz -= uz * 2.5f * dt * 20; if (f > 0 && in > 0) c->v = fmaxf(0, c->v - in * .5f); continue; }       /* among themselves they only shove */
        if (in <= 0) { c->x -= ux * 1.5f * dt; c->z -= uz * 1.5f * dt; continue; }
        if (!o->loose) { o->loose = true; o->h = atan2f(o->sh, o->ch); o->brake = false; o->r = 0; if (k >= COP) away[k - COP] = 12; } o->still = 0; o->vx = ovx + ux * in * .8f; o->vz = ovz + uz * in * .8f; o->r += clampf(s * in * .12f, -3, 3); c->vx -= ux * in * .25f; c->vz -= uz * in * .25f; c->v = fmaxf(0, c->v - in * .5f);
        if (in > 4 && d < 90) { cop_hurt(c, .017f * (in - 3)); if (d < 40 && in * .5f > knock) knock = in * .5f; if (c->loose) return; }
    }
}
/* one that is called, or a patrol: somewhere in the streets where the player does not see it turn up */
static void come_up(npc_t *c, const car_t *me, bool called)
{
    const bool city = in_city(me->x, me->z); arrive(c, me, 110); if (!c->on) return; const float dx = c->x - me->x, dz = c->z - me->z, ahead = (dx * me->vx + dz * me->vz) / (sqrtf(dx * dx + dz * dz) * fmaxf(me->speed, 1));
    if ((called && (city ? ahead < -.3f && rnd() < .6f : c->sh * sinf(me->h) + c->ch * cosf(me->h) < .3f)) || (city && sight(c, me))) { c->on = false; return; }
    c->look = RIVALS + 6; c->hp = 1; c->late = 9; c->chase = called ? COMES : PATROL; if (called) { c->cruise = city ? 19 : ahead < 0 ? fmaxf(45, me->speed + 12) : fmaxf(18, me->speed * .7f); c->v = c->cruise * .8f; }
}
static void cop_step(npc_t *c, int k, const car_t *me, float dt)
{
    const int id = k - COP; const float dx = me->x - c->x, dz = me->z - c->z, d = sqrtf(dx * dx + dz * dz) + .01f; away[id] = fmaxf(0, away[id] - dt);
    if (c->on && c->loose) { traffic_step(c, k, me, dt); if (d > 120 || (away[id] <= 0 && d > 45)) c->on = false; return; }        /* out */
    if (!c->on) {
        if (((turn_now + k) & 15) || away[id] > 0 || (police.chase ? id >= police.most : id || police.rest > 0)) return;
        come_up(c, me, police.chase); return;
    }
    if (!police.chase) { if (c->chase || id) { if (d > 60 || c->chase == COMES) { c->on = false; c->chase = PATROL; away[id] = 5; } else { c->chase = HUNTS; c->goal = 0; c->v = fmaxf(0, c->v - 9 * dt); c->x += c->sh * c->v * dt; c->z += c->ch * c->v * dt; } return; } c->look = RIVALS + 6; traffic_step(c, k, me, dt); return; }
    const bool sees = c->late < .5f;
    if (c->chase != HUNTS) {
        c->chase = COMES; const float front = (c->x - me->x) * sinf(me->h) + (c->z - me->z) * cosf(me->h);
        if (sees && (in_city(c->x, c->z) || front < 9 || d < 20)) { hunt(c); return; }
        if (d > (in_city(c->x, c->z) ? 230 : 265)) { c->on = false; away[id] = 4; return; }
        if (!in_city(c->x, c->z)) c->cruise = front < 0 ? fmaxf(45, me->speed + 12) : fmaxf(18, me->speed * .7f);
        traffic_step(c, k, me, dt); return;
    }
    /* one that has lost touch turns up again somewhere else, after a while */
    c->still = sees ? 0 : c->still + dt; if (!sees && (d > (in_city(c->x, c->z) ? 200 : 300) || (c->still > 7 && d > 50))) { c->on = false; c->chase = PATROL; away[id] = 6; return; }
    if (((turn_now + k) & 3) == 0) cop_think(c, id, me, d, sees);
    cop_drive(c, me, d, dt);
}
void police_step(const car_t *me, float dt)
{
    police.scan = SCAN_NONE; if (race.state != FREE) return; police.shown = fmaxf(0, police.shown - dt);
    { const float a = me->x - T(ntrail - 1).x, b = me->z - T(ntrail - 1).z, d = a * a + b * b; if (!ntrail || d > 40 * 40) { ntrail = 1; T(0).x = me->x; T(0).z = me->z; T(0).v = me->speed; known = 0; for (int k = COP; k < NPCS; k++) if (npc[k].chase) npc[k].on = npc[k].chase = 0; } else if (d > CRUMB * CRUMB) { T(ntrail).x = me->x; T(ntrail).z = me->z; T(ntrail).v = me->speed; ntrail++; } }
    police.rest = fmaxf(0, police.rest - dt); police.spot = -1; if (in_city(me->x, me->z)) for (int k = 0; k < SPOTS; k++) { spot_rest[k] = fmaxf(0, spot_rest[k] - dt); const float a = me->x - SPOT[k][0], b = me->z - SPOT[k][1]; if (a * a + b * b < 30 && spot_rest[k] <= 0) police.spot = k; }
    bool seen = false, held = false; const bool hides = police.spot >= 0; int about = 0;
    for (int k = COP; k < NPCS; k++) {
        npc_t *c = &npc[k]; if (!c->on || c->loose) { c->late = 9; continue; } const float dx = me->x - c->x, dz = me->z - c->z, d = sqrtf(dx * dx + dz * dz) + .01f, ahead = (dx * c->sh + dz * c->ch) / d; about++;
        if (((turn_now >> 2) + k) % 3 == 0 && !(turn_now & 3)) { float reach = (in_city(me->x, me->z) ? 115 : 165) * (ahead > .2f ? 1 : ahead > -.4f ? .6f : .4f); if (!police.chase) reach = fminf(reach, 85); else if (!police.seen && me->speed < 2) reach *= .6f; if (hides && !police.seen) reach = 9; if (d < reach && sight(c, me)) c->late = 0; }
        c->late += dt; if (c->late < .5f) seen = true; if (c->chase == HUNTS && d < 9.5f && c->late < 1) held = true;
    }
    if (!police.chase) {
        const float over = me->speed - limit(me), was = police.heat; if (police.rest > 0) seen = false;
        police.heat += (seen && over > 0 ? .35f + over * .04f : seen ? -.10f : -.16f) * dt; if (seen && me->hit > 6) police.heat += 1.1f * dt; if (hurt_now) police.heat = 1;      /* to ram one is no way to treat the police */
        if (was < .3f && police.heat >= .3f) police.scan = SCAN_WARN;
        if (police.heat >= 1) { police.chase = true; police.time = police.hidden = police.caught = 0; police.most = 1; police.down = fallen = 0; police.scan = SCAN_CHASE; seen = true; known = ntrail - 1; }
    } else {
        police.time += dt; const int due = 1 + police.time / 22; if (due > police.most && police.most < COPS) { police.most++; police.scan = SCAN_BACKUP; }
        if (fallen) { police.down += fallen; fallen = 0; police.scan = SCAN_DOWN; }
        if (seen) { if (police.hidden > 2.5f) police.scan = SCAN_FOUND; police.hidden = 0; police.heat = fminf(1, police.heat + 1.5f * dt); known = ntrail - 1; }
        else {
            if (police.hidden < 1.5f) known = ntrail - 1;
            if (police.hidden <= 1.2f && police.hidden + dt > 1.2f) police.scan = SCAN_LOST;
            police.hidden += dt; if (police.hidden > .8f) police.heat -= .05f * (hides ? 6 : !about ? 1.6f : 1) * dt;
        }
        if (police.heat <= 0) { police.chase = false; police.scan = SCAN_AWAY; police.rest = 30; if (hides) spot_rest[police.spot] = 90; }
        police.caught = held && me->speed < 3.2f ? police.caught + dt / 3.4f : fmaxf(0, police.caught - .6f * dt);
        if (police.caught >= 1) { police.chase = false; police.scan = SCAN_CAUGHT; police.heat = police.caught = 0; police.rest = 45; }
    }
    if (known >= 0 && ntrail) { const int k = clampf(known, 0, ntrail - 1); chase_to[0] = T(k).x; chase_to[1] = T(k).z; } hurt_now = 0; police.heat = clampf(police.heat, 0, 1); police.seen = seen;
}

/* ---------------------------------------------------------------- everybody */
void npc_init(void) { const car_t at = { .x = 61.75f, .z = 197 }; police_gone(); for (int k = RIVALS; k < COP; k++) arrive(&npc[k], &at, 30); }
static void touch(npc_t *c, int id, car_t *me, const carspec_t *spec)
{
    if (c->loose) me->calm = fmaxf(me->calm, .1f); const float was[4] = { me->x, me->z, me->vx, me->vz };
    car_t o = { .x = c->x, .y = c->y, .z = c->z, .h = c->loose ? c->h : atan2f(c->sh, c->ch), .vx = c->loose ? c->vx : c->sh * c->v + (id >= COP && c->chase == 1 ? c->vx : 0), .vz = c->loose ? c->vz : c->ch * c->v + (id >= COP && c->chase == 1 ? c->vz : 0), .r = c->loose ? c->r : 0, .calm = 9 }; const float vx = o.vx, vz = o.vz;
    const float hit = car_bump(me, spec, &o, &OTHER); if (o.x == c->x && o.z == c->z) return;
    if (hit > knock) knock = hit;
    if (id < RIVALS) {          /* it stays on its line, pushed along and aside */
        const float px = o.x - c->x, pz = o.z - c->z; c->at += px * c->sh + pz * c->ch; c->side = clampf(c->side + px * c->ch - pz * c->sh + ((o.vx - vx) * c->ch - (o.vz - vz) * c->sh) * .06f, -7, 7); c->v = fmaxf(0, o.vx * c->sh + o.vz * c->ch); return;
    }
    if (id >= COP && !c->loose) {       /* whoever brought the speed gives more than it takes */
        float nx = c->x - was[0], nz = c->z - was[1]; const float l = 1 / (sqrtf(nx * nx + nz * nz) + 1e-4f); nx *= l; nz *= l; const float in = fmaxf(0, was[2] * nx + was[3] * nz), on = fmaxf(0, -vx * nx - vz * nz), share = in / (in + on + .01f);
        if (!police.chase && hit > 2.5f) { hurt_now = 1; hunt(c); }
        if (c->chase != HUNTS) { if (hit > 1.5f) hunt(c); else { c->v = 0; return; } }
        c->x = o.x; c->z = o.z; { const float on_ = o.vx * c->sh + o.vz * c->ch; c->v = c->v < 0 ? fminf(on_, 0) : fmaxf(on_, 0); c->vx = clampf(o.vx - on_ * c->sh, -12, 12); c->vz = clampf(o.vz - on_ * c->ch, -12, 12); c->r = clampf(o.r, -3, 3); }
        if (hit > 2.6f && c->seen <= 0) { const float e = hit - 1.7f; c->seen = .35f; cop_hurt(c, .021f * e * sqrtf(sqrtf(e)) * (.4f + .9f * share) * (2 * spec->mass / (spec->mass + OTHER.mass))); }
        return;
    }
    if (hit > 1.5f || c->loose) { if (!c->loose) { c->loose = true; c->h = o.h; c->brake = false; } c->still = 0; c->vx = o.vx; c->vz = o.vz; c->r = o.r; c->x = o.x; c->z = o.z; }
    else c->v = 0;
}
void npc_step(car_t *me, const carspec_t *spec, float dt)
{
    turn_now++; for (int k = COP; k < NPCS; k++) npc[k].seen = fmaxf(0, npc[k].seen - dt);
    for (int k = 0; k < NPCS; k++) {
        npc_t *c = &npc[k]; if (k < RIVALS) { if (!c->on) continue; rival_step(c, k, me, dt); } else if (k >= COP) { if (race.state == FREE) cop_step(c, k, me, dt); else c->on = false; } else if (race.state != FREE && EVENT[race.event].kind == DRAG) { c->on = false; continue; } else traffic_step(c, k, me, dt);
        if (!c->on) continue;
        const float dx = fabsf(c->x - me->x), dz = fabsf(c->z - me->z); if (dx > 170 || dz > 170) { c->y = city_height(c->x, c->z); continue; }
        const ground_t g = city_surface(c->x, ON_GROUND, c->z); c->y = g.y; c->gx = g.gx; c->gz = g.gz;
        if (dx < 7 && dz < 7) touch(c, k, me, spec);
    }
}
