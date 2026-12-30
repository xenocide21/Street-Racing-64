#include <math.h>
#include "city.h"
#include "roads.h"
#include "traffic.h"
#include "garage.h"
#include "shop.h"

/*
 * Everyday traffic. A car follows one curve at a time: along a street in its lane, then
 * through the junction into the next street. It slows for whatever is in front of it.
 * Hit one and it becomes loose: it slides, spins and stops, and is replaced once you
 * have driven away.
 */
typedef struct {
    bool on, loose, turning, brake;
    float p[4][2], len, t;                  /* the curve, its length, how far along (0..1) */
    int ni, nj, di, dj, lane;               /* the junction ahead and the way we are heading */
    float x, z, h, v, cruise, vx, vz, r, still, spin, sh, ch, gap;
    int veh, look; bool rival;
    int next, fi, fj;                       /* the way it will take at the junction ahead: on, right or left; where it came from */
    int road, was; float from, to;          /* the hillside: its road, which it follows from here to there, and the road before */
    float yield, over; int8_t wait;                      /* seconds for which it makes way for a siren; how far over it has pulled, 0 to 1 */
    float ex, ez, hold;                     /* NetCart: shown this far off, less and less; hit here, and the news from the others waits */
} tcar_t;
static tcar_t cars[MAX_TRAFFIC];
#define LOOKS 12
static look_t looks[LOOKS], rival_look; static int rival_veh = -1;
static int num; static float room = 22; static bool runs = true, hidden;
static uint32_t seed = 12345;
static float rnd(void) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) * (1.0f / 16777216.0f); }

static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
static float stop_at(int i, int j, bool alongx) { return city_corner(i, j) ? CITY_R : (alongx ? city_half_x(i) : city_half_z(j)) + 3.5f; }
/* keep right: heading (di, dj), right is (-dj, di) */
static float lane_off(int i, int j, bool alongx, int lane) { float h = alongx ? city_half_z(j) : city_half_x(i); return h > 9 ? (lane ? 7.6f : 2.9f) : 2.7f; }

static void point(float *o, int i, int j, int di, int dj, float along, int lane)
{
    float off = lane_off(i, j, di != 0, lane);
    o[0] = streets.xs[i] + di * along - dj * off; o[1] = streets.zs[j] + dj * along + di * off;
}

static void curve(tcar_t *c, float ax, float az, int di, int dj, float bx, float bz, int ei, int ej)
{
    float d = fabsf(bx - ax) + fabsf(bz - az); bool turn = di != ei || dj != ej; float k = turn ? d * 0.5f * 0.5523f : d / 3;
    c->p[0][0] = ax; c->p[0][1] = az; c->p[1][0] = ax + di * k; c->p[1][1] = az + dj * k;
    c->p[2][0] = bx - ei * k; c->p[2][1] = bz - ej * k; c->p[3][0] = bx; c->p[3][1] = bz;
    c->len = turn ? d * 0.785f : d; if (c->len < 1) c->len = 1; c->t = 0;
}

/* decided at the junction, unless others have to know before. Which way at the junction ahead: they like to go straight on */
static void choose(tcar_t *c)
{
    const int i = c->ni, j = c->nj, di = c->di, dj = c->dj, way[3][2] = { { di, dj }, { -dj, di }, { dj, -di } }; float best = -1;
    for (int k = 0; k < 3; k++) {
        int e = i + way[k][0], f = j + way[k][1];
        if (e < 0 || f < 0 || e >= streets.nx || f >= streets.nz) continue;
        float w = rnd() * (k == 0 ? 2.0f : 1.0f); if (w > best) { best = w; c->next = k; }
    }
}

/* The hillside has a net of winding roads (roads.h) in place of the grid, and so have the highway and the airport. There ni is the junction ahead, di is 1 or -1 for the way along
   the road, and next is which of the junction's other roads. */
#define HILLY (!streets.nx)
/* the highway is a net too, of one-way roads three lanes wide: they stay on those, and off the ramps */
#define HIGHWAY (streets.highway)
#define MAIN(road) (road_half(road) > 7)
static float hill_lane(const tcar_t *c, int road) { return HIGHWAY ? (MAIN(road) ? (c->lane - 1) * 3.9f : 0) : road_half(road) * .47f; }
static void hill_street(tcar_t *c, int road, int di)
{
    int a, b; road_ends(road, &a, &b); const float l = road_length(road), cut = fminf(l * .4f, 13);
    c->road = road; c->di = di; c->dj = 0; c->ni = di > 0 ? b : a; c->nj = 0; c->turning = false; c->next = -1; if (!HIGHWAY) c->lane = 0;
    c->from = di > 0 ? cut : l - cut; c->to = di > 0 ? (b == road_way_out() ? l : l - cut) : (a == road_way_out() ? 0 : cut); c->len = fabsf(c->to - c->from); c->t = 0;
}
/* the roads out of a junction that are open to traffic, but for the one that was come by */
static int ways_on(int node, int from, int *out)
{
    int all[8], m = 0; const int n = road_exits(node, from, all, 8); for (int k = 0; k < n && m < 4; k++) if (!road_closed(all[k])) out[m++] = all[k];
    if (!m) out[m++] = from;
    return m;
}
static void hill_choose(tcar_t *c)
{
    int out[4], a, b; const int n = ways_on(c->ni, c->road, out); float best = -1; c->next = 0;
    for (int k = 0; k < n; k++) { road_ends(out[k], &a, &b); const float w = rnd() * (a == road_way_out() || b == road_way_out() ? .3f : 1) + (HIGHWAY && MAIN(out[k])); if (w > best) { best = w; c->next = k; } }
}
static void hill_junction(tcar_t *c)
{
    if (c->ni == road_way_out()) { c->on = false; return; }         /* over the bridge and away */
    if (c->next < 0) hill_choose(c);
    int out[4], a, b; const int n = ways_on(c->ni, c->road, out), road = out[c->next < n ? c->next : 0]; road_ends(road, &a, &b);
    float ax, az, ah, bx, bz, bh; const int di = a == c->ni ? 1 : -1; const float l = road_length(road), cut = fminf(l * .4f, 13);
    road_at(c->road, c->to, hill_lane(c, c->road) * c->di, &ax, &az, &ah); road_at(road, di > 0 ? cut : l - cut, hill_lane(c, road) * di, &bx, &bz, &bh);
    if (c->di < 0) ah += 3.14159f;
    if (di < 0) bh += 3.14159f;
    const float d = hypotf(bx - ax, bz - az), k = d * .38f;
    c->p[0][0] = ax; c->p[0][1] = az; c->p[1][0] = ax + sinf(ah) * k; c->p[1][1] = az + cosf(ah) * k; c->p[2][0] = bx - sinf(bh) * k; c->p[2][1] = bz - cosf(bh) * k; c->p[3][0] = bx; c->p[3][1] = bz;
    c->len = fmaxf(1, d * 1.08f); c->t = 0; c->turning = cosf(bh - ah) < .8f; c->fi = c->di; c->was = c->road; c->road = road; c->di = di; c->ni = -1 - c->ni;
}

/* start down the street that leaves junction (i, j) heading (di, dj) */
static void street(tcar_t *c, int i, int j, int di, int dj)
{
    float a[2], b[2]; int e = i + di, f = j + dj;
    point(a, i, j, di, dj, stop_at(i, j, di != 0), c->lane); point(b, e, f, di, dj, -stop_at(e, f, di != 0), c->lane);
    curve(c, a[0], a[1], di, dj, b[0], b[1], di, dj); c->ni = e; c->nj = f; c->di = di; c->dj = dj; c->turning = false; c->next = -1;
}

static void junction(tcar_t *c)
{
    int i = c->ni, j = c->nj, di = c->di, dj = c->dj; if (c->next < 0) choose(c);
    const int pick = c->next;
    const int way[3][2] = { { di, dj }, { -dj, di }, { dj, -di } };         /* on, right, left */
    float a[2], b[2]; int ei = way[pick][0], ej = way[pick][1];
    a[0] = c->p[3][0]; a[1] = c->p[3][1];
    point(b, i, j, ei, ej, stop_at(i, j, ei != 0), c->lane);
    curve(c, a[0], a[1], di, dj, b[0], b[1], ei, ej);
    c->turning = pick != 0; c->fi = di; c->fj = dj; c->di = ei; c->dj = ej; c->ni = -1 - i; c->nj = j;      /* negative: inside the junction */
}

static void place_on(tcar_t *c)
{
    if (HILLY && c->ni >= 0) { road_at(c->road, c->from + (c->to - c->from) * c->t, hill_lane(c, c->road) * c->di, &c->x, &c->z, &c->h); if (c->di < 0) c->h += 3.14159f; return; }
    float t = c->t, s = 1 - t, b0 = s * s * s, b1 = 3 * s * s * t, b2 = 3 * s * t * t, b3 = t * t * t;
    c->x = b0 * c->p[0][0] + b1 * c->p[1][0] + b2 * c->p[2][0] + b3 * c->p[3][0];
    c->z = b0 * c->p[0][1] + b1 * c->p[1][1] + b2 * c->p[2][1] + b3 * c->p[3][1];
    float dx = s * s * (c->p[1][0] - c->p[0][0]) + 2 * s * t * (c->p[2][0] - c->p[1][0]) + t * t * (c->p[3][0] - c->p[2][0]);
    float dz = s * s * (c->p[1][1] - c->p[0][1]) + 2 * s * t * (c->p[2][1] - c->p[1][1]) + t * t * (c->p[3][1] - c->p[2][1]);
    c->h = atan2f(dx, dz);
}

/* where the police want to get through: on the highway the left lane keeps left and the others right, with a free path in between; elsewhere everybody moves to the right */
static void place(tcar_t *c)
{
    place_on(c); if (c->over < .01f) return;
    float by; if (HIGHWAY) by = c->lane ? 2.4f : -2.3f; else if (HILLY) by = road_half(c->road) * .3f; else by = lane_off(c->ni < 0 ? -1 - c->ni : c->ni, c->nj, c->di != 0, 0) > 2.8f ? 1.5f : 1.9f;
    by *= c->over * c->over * (3 - 2 * c->over); c->x -= cosf(c->h) * by; c->z += sinf(c->h) * by;
}

/* at the end of its curve: into the junction, or out of it */
static void onward(tcar_t *c)
{
    if (HILLY) { if (c->ni >= 0) hill_junction(c); else hill_street(c, c->road, c->di); }
    else if (c->ni >= 0) junction(c); else street(c, -1 - c->ni, c->nj, c->di, c->dj);
}

/* somewhere round the player at `at`, and not in sight of another */
static float reach = 290;        /* how far away from the player they come up; a little farther, and they go */
static void spawn(tcar_t *c, const meet_t *who, int nwho, int at, float lo)
{
    const float px = who[at].c->x, pz = who[at].c->z;
    for (int tries = 0; tries < (HIGHWAY ? 40 : 24); tries++) {
        int i = rnd() * streets.nx, j = rnd() * streets.nz, d = rnd() * 4;
        int e = i + D[d][0], f = j + D[d][1];
        if (!HILLY && (e < 0 || f < 0 || e >= streets.nx || f >= streets.nz)) continue;
        *c = (tcar_t){ .lane = rnd() < .4f, .rival = c == cars && rival_veh >= 0 };
        if (HIGHWAY) { int r = rnd() * road_count(); while (!MAIN(r)) r = (r + 1) % road_count(); c->lane = rnd() * 3; hill_street(c, r, 1); } else if (HILLY) { int r = rnd() * road_count(); while (road_closed(r)) r = (r + 1) % road_count(); hill_street(c, r, d & 1 ? 1 : -1); } else street(c, i, j, D[d][0], D[d][1]);
        c->t = rnd(); place(c);
        float dx = c->x - px, dz = c->z - pz, r = sqrtf(dx * dx + dz * dz); bool clear = r > lo && r < (c->rival ? 180 : reach);
        for (int k = 0; k < num && clear; k++) if (cars[k].on && &cars[k] != c && fabsf(cars[k].x - c->x) + fabsf(cars[k].z - c->z) < 14) clear = false;
        for (int k = 0; k < nwho && clear; k++) if (k != at && fabsf(who[k].c->x - c->x) + fabsf(who[k].c->z - c->z) < fminf(lo, who[k].player ? 110 : 90)) clear = false;      /* nor right in front of a rival */
        if (!clear) continue;
        c->on = true; c->cruise = 10.5f + rnd() * 4.5f; c->v = c->cruise; static const uint8_t KIND[] = { V_NORDEN, V_NORDEN, V_NORDEN, V_ESTATE, V_ESTATE, V_TENSHI, V_TENSHI, V_RANCHER, V_RANCHER, V_TERRANE, V_TERRANE, V_PARCEL, V_PARCEL, V_HAULMASTER, V_OUTLAW, V_GRILLO, V_GRILLO, V_TANUKI, V_TANUKI, V_YAMA, V_YAMA, V_N60, V_RIDGEBACK, V_SIDEWINDER, V_KURIER, V_GIPFEL };
        c->veh = KIND[(int)(rnd() * sizeof KIND)]; c->look = rnd() * LOOKS; if (c->veh == V_HAULMASTER) c->cruise = 10;
        if (HIGHWAY) { c->cruise = c->veh == V_HAULMASTER ? 21 : 29 - 2.5f * c->lane + rnd() * 2; c->v = c->cruise; }       /* the left lane is the fast one */
        if (c->rival) { c->veh = rival_veh; c->cruise = HIGHWAY ? 26 : streets.airport ? 21 : 15.5f; c->lane = HIGHWAY; }
        return;
    }
    c->on = false; c->wait = 8;         /* no road in reach, as out on the airfield: looking for one is slow, so not in every frame */
}

void traffic_rival(int veh, const look_t *look) { rival_veh = veh; if (look) rival_look = *look; cars[0].on = false; }
bool traffic_find_rival(float *x, float *z) { *x = cars[0].x; *z = cars[0].z; return num && cars[0].on && cars[0].rival && !cars[0].loose; }

/* more than the streets usually have are packed closer together: that is what heavy traffic is */
void traffic_init(int n, float clear) { reach = n > 14 ? 215 : 290; for (int k = 0; k < LOOKS; k++) look_random(&looks[k], k * 77 + 5, 0); room = clear; seed = 12345; num = n > MAX_TRAFFIC ? MAX_TRAFFIC : n; memset(cars, 0, sizeof cars); hidden = false; }

void traffic_more(int n)
{
    if (n > MAX_TRAFFIC) n = MAX_TRAFFIC; reach = 290; if (n <= num) return;
    memset(cars + num, 0, (n - num) * sizeof *cars); if (num) { cars[num] = cars[0]; cars[0] = (tcar_t){ 0 }; } num = n;          /* the first place is the rival's */
}

/* is something in the car's way? returns how far ahead */
static float ahead(const tcar_t *c, float x, float z)
{
    float dx = x - c->x, dz = z - c->z, f = dx * c->sh + dz * c->ch, l;
    if (f <= 0 || f >= (HIGHWAY ? 46 : 26)) return 99;
    l = dx * c->ch - dz * c->sh;
    return fabsf(l) < 1.9f + f * 0.02f ? f : 99;
}

void traffic_step(const meet_t *who, int nwho, bool racing, float dt)
{
    float who_s[nwho + 1], who_c[nwho + 1]; for (int o = 0; o < nwho; o++) if (who[o].siren) who_s[o] = sinf(who[o].c->h), who_c[o] = cosf(who[o].c->h);
    const car_t *me = who[0].c;
    static int tick; tick++; signal_time += dt; if (signal_time > 18000) signal_time = 0;
    for (int k = 0; k < num; k++) {
        tcar_t *c = &cars[k];
        const bool run = runs || !k; float dx, dz, d2 = 1e9f; int players = 0;
        for (int o = 0; o < nwho; o++) if (who[o].player && (k || !o)) { players++; dx = c->x - who[o].c->x; dz = c->z - who[o].c->z; d2 = fminf(d2, dx * dx + dz * dz); }
        if (run && !c->on && c->wait > 0) { c->wait--; continue; }
        if (run && (!c->on || d2 > (reach + 30) * (reach + 30) || (c->loose && c->still > 3 && d2 > 70 * 70))) {
            int nth = players > 1 ? k % players : 0, at = 0; while (!who[at].player || nth--) at++;
            spawn(c, who, nwho, at, c->on || me->speed > 0.1f || players > 1 ? 150 : room); continue;
        }
        if (!c->on) continue;
        c->hold = fmaxf(0, c->hold - dt);
        if (c->loose) {
            float v = sqrtf(c->vx * c->vx + c->vz * c->vz), drop = fminf(1, 7.0f * dt / (v + .01f));
            c->vx -= c->vx * drop; c->vz -= c->vz * drop; c->r *= 1 - 1.8f * dt; c->x += c->vx * dt; c->z += c->vz * dt; c->h += c->r * dt;
            for (int e = -1; e <= 1; e += 2) {
                float nx, nz, dep, o = CAR_LONG - CAR_HALF, ox = sinf(c->h) * o * e, oz = cosf(c->h) * o * e;
                if (city_collide(c->x + ox, ON_GROUND, c->z + oz, CAR_HALF, &nx, &nz, &dep)) { c->x += nx * dep; c->z += nz * dep; float vn = c->vx * nx + c->vz * nz; if (vn < 0) { c->vx -= 1.4f * vn * nx; c->vz -= 1.4f * vn * nz; c->r += (oz * nx - ox * nz) * -vn * 0.25f; } }
            }
            c->still = v < 0.5f ? c->still + dt : 0; c->brake = true;
        } else if (!run) {
            c->t = fminf(1, c->t + c->v * dt / c->len);
            if (c->t >= 1) { onward(c); if (!c->on) continue; }
            place(c); c->sh = sinf(c->h); c->ch = cosf(c->h); c->vx = c->sh * c->v; c->vz = c->ch * c->v; c->r = 0;
            const float keep = expf(-5 * dt); c->ex *= keep; c->ez *= keep; c->x += c->ex; c->z += c->ez;
        } else {
            c->sh = sinf(c->h); c->ch = cosf(c->h);
            /* they look out for each other in turns, a third of them each frame, and for you all the time */
            if ((tick + k) % 3 == 0) { c->gap = 99; for (int o = 0; o < num; o++) if (o != k && cars[o].on) c->gap = fminf(c->gap, ahead(c, cars[o].x, cars[o].z)); }
            float gap = c->gap; for (int o = 0; o < nwho; o++) gap = fminf(gap, ahead(c, who[o].c->x, who[o].c->z));
            float want = c->turning ? (c->len > 40 ? 11.0f : 6.0f) : c->cruise;
            if (!c->turning && c->ni >= 0 && !HIGHWAY && (1 - c->t) * c->len < 16) want = fminf(want, 8.5f);
            if (HILLY && c->ni >= 0) for (int q = 0; q < 3; q++) { const float b = road_bend(c->road, c->from + (c->to - c->from) * c->t + c->di * q * 7); if (b > .012f) want = fminf(want, sqrtf((HIGHWAY ? 8 : 3.2f) / b)); }      /* slow for the bends */
            /* stop at a red light, and at amber if there is room to; in a race they keep out of the way instead */
            if (!c->turning && c->ni >= 0 && !racing) {
                float rem = (1 - c->t) * c->len; int s = rem < 30 && !HILLY ? signal_at(c->ni, c->nj, c->di != 0) : SIGNAL_GO;
                if (s != SIGNAL_GO && (s == SIGNAL_STOP || rem > 11) && rem < 30) want = fminf(want, rem < 1.2f ? 0 : rem * .55f);
            }
            /* a siren that comes near, from behind or towards it */
            for (int o = 0; o < nwho; o++) if (who[o].siren) {
                const car_t *q = who[o].c; const float x = c->x - q->x, z = c->z - q->z; if (x * x + z * z > 85 * 85) continue; const float s = who_s[o], k2 = who_c[o], f = x * s + z * k2;
                if (f > -8 && fabsf(x * k2 - z * s) < 9 + f * .2f) c->yield = 1.6f;
            }
            c->yield -= dt; c->over = CLAMP(c->over + (c->yield > 0 ? 1.5f : -.6f) * dt, 0, 1); if (c->yield > 0) want = fminf(want, HIGHWAY ? 17 : c->turning || c->ni < 0 ? want : 2.5f);
            if (gap < (HIGHWAY ? 46 : 26)) want = fminf(want, fmaxf(0, (gap - 6.5f) * 0.8f));
            c->brake = want < c->v - 0.6f || c->v < 0.5f;
            c->v += CLAMP(want - c->v, -9 * dt, 2.6f * dt); c->t += c->v * dt / c->len;
            if (c->t >= 1) { onward(c); if (!c->on) continue; }
            place(c); if (c->ex || c->ez) { const float keep = expf(-5 * dt); c->ex *= keep; c->ez *= keep; c->x += c->ex; c->z += c->ez; }
            c->vx = c->sh * c->v; c->vz = c->ch * c->v; c->r = 0;
        }
        c->spin += sqrtf(c->vx * c->vx + c->vz * c->vz) * dt / 0.31f; if (c->spin > 6.2831853f) c->spin -= 6.2831853f;
        /* against the player and the racers */
        if (!hidden || !k) for (int o = 0; o < nwho; o++) if (who[o].mine) {
        car_t *pl = who[o].c; const carspec_t *spec = who[o].spec; dx = c->x - pl->x; dz = c->z - pl->z; if (dx * dx + dz * dz > 7 * 7 || pl->y - city_height(c->x, c->z) > 1.4f) continue;     /* or flying over it */
        carspec_t own = { 0 }; spec_size(&own, c->veh, c->rival ? rival_look.kit : 0, c->rival ? rival_look.wide : 0); const body_t me = car_body(pl, spec), it = { c->x, c->z, c->h, own.half, own.nose, own.tail };
        float nx, nz, pen, hx, hz; if (!car_touch(&me, &it, &nx, &nz, &pen, &hx, &hz)) continue;
        pl->x += nx * pen * .5f; pl->z += nz * pen * .5f; c->x -= nx * pen * .5f; c->z -= nz * pen * .5f;
        const float px = hx - pl->x, pz = hz - pl->z, vn = (pl->vx + pl->r * pz - c->vx) * nx + (pl->vz - pl->r * px - c->vz) * nz;
        if (vn >= 0) continue;
        const float fast = hypotf(pl->vx - c->vx, pl->vz - c->vz);
        const float j = -1.25f * vn / (1 / spec->mass + 1 / 1300.0f), rx = hx - c->x, rz = hz - c->z;
        car_impulse(pl, spec, hx, hz, nx * j, nz * j);
        c->vx -= nx * j / 1300; c->vz -= nz * j / 1300; c->r -= (rz * nx - rx * nz) * j / (1300 * 1.9f); c->r = CLAMP(c->r, -5, 5);
        if (-vn > 1.5f) { c->loose = true; if (!run) c->hold = .6f; }
        if (-vn > 0.6f) car_knock(pl);
        if (-vn > pl->hit) { pl->hit = -vn; pl->hx = hx; pl->hz = hz; }
        if (j / spec->mass > WRECK_CAR && -vn > WRECK_ANGLE * fast) car_wreck_by_car(pl, j / spec->mass);
        }
    }
}

int traffic_draw(drawcar_t *o)
{
    int n = 0;
    for (int k = 0; k < num; k++) if (cars[k].on && (!hidden || !k)) {
        tcar_t *c = &cars[k]; ground_t g = city_surface(c->x, ON_GROUND, c->z); float tp, tr; car_tilt(&g, c->h, &tp, &tr);
        o[n++] = (drawcar_t){ .veh = c->veh, .look = c->rival ? &rival_look : &looks[c->look], .far = !c->rival, .x = c->x, .z = c->z, .y = g.y, .tpitch = tp, .troll = tr, .h = c->h, .brake = c->brake, .spin_f = c->spin, .spin_r = c->spin, .beam = c->loose ? 0 : .30f };
    }
    return n;
}

void traffic_positions(float (*xz)[2], int *n) { *n = 0; for (int k = 0; k < num; k++) if (cars[k].on && (!hidden || !k)) { xz[*n][0] = cars[k].x; xz[(*n)++][1] = cars[k].z; } }

void traffic_obstacles(obstacle_t *o, int *n)
{
    *n = 0; for (int k = 0; k < num; k++) if (cars[k].on && (!hidden || !k)) {
        const tcar_t *c = &cars[k]; carspec_t s; spec_size(&s, c->veh, 0, 0);
        o[(*n)++] = (obstacle_t){ c->x, c->z, c->vx, c->vz, c->h, s.half, (s.nose + s.tail) * .5f };
    }
}

/* ---------------------------------------------------------------- shared over NetCart */
enum { B_ON = 1, B_LOOSE = 2, B_BRAKE = 4, B_INSIDE = 8, B_LANE = 16 /* two bits */, B_NEXT = 64 };
void traffic_hide(bool on) { hidden = on; }
void traffic_runs(bool here) { runs = here; }
bool traffic_ran(void) { return num > 1; }
static int dir(int di, int dj) { return di ? di < 0 : 2 + (dj < 0); }

static void pack(tcar_t *c, pk_traffic_t *p)
{
    if (c->on && !c->loose && c->next < 0) { if (HILLY) { if (c->ni >= 0) hill_choose(c); } else choose(c); }         /* a little early, so that everyone knows */
    *p = (pk_traffic_t){ .bits = c->on * B_ON | c->loose * B_LOOSE | c->brake * B_BRAKE | (c->ni < 0) * B_INSIDE | c->lane * B_LANE | (c->next < 0 ? 0 : c->next) * B_NEXT, .veh = c->veh, .look = c->look, .v = CLAMP(c->v * 8, 0, 255) };
    if (c->loose) { p->loose.x = CLAMP(c->x * 32, -32767, 32767); p->loose.z = CLAMP(c->z * 32, -32767, 32767); p->loose.h = remainderf(c->h, 6.2831853f) * 10000; p->loose.vx = CLAMP(c->vx * 256, -32767, 32767); p->loose.vz = CLAMP(c->vz * 256, -32767, 32767); p->loose.r = c->r * 1000; }
    else if (HILLY) { const bool in = c->ni < 0; p->rail.cell = in ? c->was : c->road; p->rail.dir = (in ? c->fi : c->di) > 0; p->rail.t = CLAMP(c->t, 0, 1) * 65535; }
    else if (c->ni < 0) { p->rail.cell = (-1 - c->ni) << 4 | c->nj; p->rail.dir = dir(c->fi, c->fj); p->rail.t = c->t * 65535; }
    else { p->rail.cell = c->ni << 4 | c->nj; p->rail.dir = dir(c->di, c->dj); p->rail.t = CLAMP(c->t, 0, 1) * 65535; }
}

static void unpack(tcar_t *c, const pk_traffic_t *p, float late)
{
    if (!(p->bits & B_ON)) { c->on = false; return; }
    const tcar_t was = *c; const int i = p->rail.cell >> 4, j = p->rail.cell & 15;
    if (HILLY && !(p->bits & B_LOOSE)) {
        if (p->rail.cell >= road_count()) return;
        hill_street(c, p->rail.cell, p->rail.dir || road_oneway(p->rail.cell) ? 1 : -1); c->next = p->bits / B_NEXT; if (HIGHWAY) c->lane = (p->bits / B_LANE & 3) % 3;
        if (p->bits & B_INSIDE) { c->on = true; hill_junction(c); if (!c->on) return; c->next = p->bits / B_NEXT; }
    } else if (!(p->bits & B_LOOSE)) {
        const int di = D[p->rail.dir & 3][0], dj = D[p->rail.dir & 3][1], next = p->bits / B_NEXT;
        if (i >= streets.nx || j >= streets.nz || i - di < 0 || j - dj < 0 || i - di >= streets.nx || j - dj >= streets.nz || next > 2) return;
        c->lane = p->bits / B_LANE & 1; street(c, i - di, j - dj, di, dj); c->next = next;
        if (p->bits & B_INSIDE) {
            const int way[3][2] = { { di, dj }, { -dj, di }, { dj, -di } }, e = i + way[next][0], f = j + way[next][1];
            if (e < 0 || f < 0 || e >= streets.nx || f >= streets.nz) { *c = was; return; }
            junction(c);
        }
    }
    c->on = true; c->loose = p->bits & B_LOOSE; c->brake = p->bits & B_BRAKE; c->veh = p->veh % NUM_VEHICLES; c->look = p->look % LOOKS; c->v = p->v / 8.0f; c->rival = false;
    if (c->loose) { c->vx = p->loose.vx / 256.0f; c->vz = p->loose.vz / 256.0f; c->r = p->loose.r / 1000.0f; c->h = p->loose.h / 10000.0f + c->r * late; c->x = p->loose.x / 32.0f + c->vx * late; c->z = p->loose.z / 32.0f + c->vz * late; if (!was.loose) c->still = 0; }
    else { c->t = fminf(1, p->rail.t / 65535.0f + c->v * late / c->len); place(c); }
    c->ex = was.x - c->x; c->ez = was.z - c->z; if (!was.on || c->ex * c->ex + c->ez * c->ez > 12 * 12) c->ex = c->ez = 0;
    if (c->loose) { c->x += c->ex * .6f; c->z += c->ez * .6f; c->ex = c->ez = 0; }
}

int traffic_pack(pk_traffic_t *o) { for (int k = 1; k < num; k++) pack(&cars[k], &o[k - 1]); return num ? num - 1 : 0; }
void traffic_unpack(const pk_traffic_t *in, int n, float late)
{
    if (n > MAX_TRAFFIC - 1) n = MAX_TRAFFIC - 1;
    for (int k = n + 1; k < num; k++) cars[k].on = false;
    num = n + 1; for (int k = 1; k <= n; k++) if (cars[k].hold <= 0) unpack(&cars[k], &in[k - 1], late);
}
int traffic_hits(pk_traffic_t *o, uint8_t *which) { int n = 0; for (int k = 1; k < num && n < 4; k++) if (cars[k].hold > .3f) { which[n] = k; pack(&cars[k], &o[n++]); } return n; }
void traffic_take_hit(int k, const pk_traffic_t *p) { if (k > 0 && k < num && (p->bits & B_LOOSE)) unpack(&cars[k], p, 0); }
bool traffic_rival_car(car_t *o, int *veh)
{
    const tcar_t *c = cars; if (!num || !c->on || !c->rival) return false;
    *o = (car_t){ .x = c->x, .z = c->z, .y = city_height(c->x, c->z), .h = c->h, .vx = c->vx, .vz = c->vz, .r = c->r }; *veh = c->veh; return true;
}
