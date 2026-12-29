#include <math.h>
#include <stdbool.h>
#include "roads.h"
#include "nav.h"
#include "streets.h"

#define MAXN 8
static float step_ = 8;         /* metres between the points: more on the highway, where the ways are long */
#define STEP step_
nav_t nav = { .most = NAV_MAX };

typedef struct { int i, j; bool alongx; float x, z; } spot_t;           /* a place on the street from (i, j) to the next junction */

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/* the nearest place on any street's centre line */
static spot_t snap(float x, float z)
{
    spot_t s = { 0 }; float best = 1e9f;
    for (int j = 0; j < streets.nz; j++) for (int i = 0; i < streets.nx - 1; i++) {
        float px = clampf(x, streets.xs[i], streets.xs[i + 1]), d = hypotf(x - px, z - streets.zs[j]) - city_half_z(j);
        if (d < best) { best = d; s = (spot_t){ i, j, true, px, streets.zs[j] }; }
    }
    for (int i = 0; i < streets.nx; i++) for (int j = 0; j < streets.nz - 1; j++) {
        float pz = clampf(z, streets.zs[j], streets.zs[j + 1]), d = hypotf(x - streets.xs[i], z - pz) - city_half_x(i);
        if (d < best) { best = d; s = (spot_t){ i, j, false, streets.xs[i], pz }; }
    }
    return s;
}

static float dist[MAXN][MAXN];                  /* metres from each junction to the target */
static spot_t goal; static float goal_x = 1e9f, goal_z;

static void solve(float tx, float tz)
{
    if (tx == goal_x && tz == goal_z) return;
    goal_x = tx; goal_z = tz; goal = snap(tx, tz);
    for (int i = 0; i < streets.nx; i++) for (int j = 0; j < streets.nz; j++) dist[i][j] = 1e6f;
    int e = goal.i + goal.alongx, f = goal.j + !goal.alongx;
    dist[goal.i][goal.j] = fabsf(goal.x - streets.xs[goal.i]) + fabsf(goal.z - streets.zs[goal.j]);
    dist[e][f] = fabsf(goal.x - streets.xs[e]) + fabsf(goal.z - streets.zs[f]);
    for (bool again = true; again;) {
        again = false;
        for (int i = 0; i < streets.nx; i++) for (int j = 0; j < streets.nz; j++) {
            float d = dist[i][j];
            if (i > 0) d = fminf(d, dist[i - 1][j] + streets.xs[i] - streets.xs[i - 1]);
            if (j > 0) d = fminf(d, dist[i][j - 1] + streets.zs[j] - streets.zs[j - 1]);
            if (i < streets.nx - 1) d = fminf(d, dist[i + 1][j] + streets.xs[i + 1] - streets.xs[i]);
            if (j < streets.nz - 1) d = fminf(d, dist[i][j + 1] + streets.zs[j + 1] - streets.zs[j]);
            if (d < dist[i][j] - 0.01f) { dist[i][j] = d; again = true; }
        }
    }
}

static float lx, lz, left;
static void dot(float x, float z) { if (nav.n < NAV_MAX) { nav.p[nav.n][0] = x; nav.p[nav.n++][1] = z; } }
static void to(float x, float z)
{
    float dx = x - lx, dz = z - lz, len = sqrtf(dx * dx + dz * dz) + 1e-4f, t = left;
    for (; t < len; t += STEP) dot(lx + dx * t / len, lz + dz * t / len);
    left = t - len; lx = x; lz = z;
}

/* the same for the hillside, the highway and the airport, whose roads are a net and wind about: from this place on a road to that one */
#define MAX_NODES 32
static void way_through_net(float x, float z, float h, float tx, float tz)
{
    static float d[MAX_NODES], gx = 1e9f, gz; static int groad, gnet = -1; static float gat;
    if (tx != gx || tz != gz || gnet != road_net_now()) {
        gx = tx; gz = tz; gnet = road_net_now(); road_snap(tx, tz, &groad, &gat); for (int k = 0; k < road_nodes(); k++) d[k] = 1e6f;
        int a, b; road_ends(groad, &a, &b); d[a] = gat; if (!road_oneway(groad)) d[b] = fminf(d[b], road_length(groad) - gat);
        for (bool again = true; again;) {
            again = false;
            for (int r = 0; r < road_count(); r++) { road_ends(r, &a, &b); const float l = road_length(r); if (!road_oneway(r) && d[a] + l < d[b] - .01f) { d[b] = d[a] + l; again = true; } if (d[b] + l < d[a] - .01f) { d[a] = d[b] + l; again = true; } }
        }
    }
    int road; float at; road_snap(x, z, &road, &at); nav.n = 0; left = 0; lx = x; lz = z;
    if (hypotf(tx - x, tz - z) < 30) { to(tx, tz); nav.left = hypotf(tx - x, tz - z); dot(tx, tz); return; }
    #define ALONG(R, FROM, TO) do { const float from_ = (FROM), to_ = (TO), s_ = to_ > from_ ? 6 : -6; float px, pz, ph; for (float q = from_; (to_ - q) * s_ > 0 && nav.n < nav.most; q += s_) { road_at(R, q, 0, &px, &pz, &ph); to(px, pz); } road_at(R, to_, 0, &px, &pz, &ph); to(px, pz); } while (0)
    float total = 0;
    if (road == groad && (!road_oneway(road) || gat > at - 4)) { ALONG(road, at, gat); total = fabsf(gat - at); }
    else {
        /* turning round costs a bit here too */
        float px, pz, ph; road_at(road, at, 0, &px, &pz, &ph); lx = px; lz = pz; const float fore = cosf(h - ph) < -.35f ? 70 : 0, back = cosf(h - ph) > .35f ? 70 : 0;
        int a, b, node; road_ends(road, &a, &b); const float L = road_length(road), da = road_oneway(road) ? 1e9f : at + d[a] + back, db = L - at + d[b] + fore;
        total = road_oneway(road) ? L - at + d[b] : fminf(at + d[a], L - at + d[b]);
        if (da < db) { ALONG(road, at, 0); node = a; } else { ALONG(road, at, L); node = b; }
        for (int guard = 0; guard < MAX_NODES && nav.n < nav.most; guard++) {          /* no more than is shown: working out all of a long way round the highway cost a whole picture's time */
            road_ends(groad, &a, &b); const float l = road_length(groad);
            if ((node == a && gat <= d[node] + .1f) || (node == b && !road_oneway(groad) && l - gat <= d[node] + .1f)) { ALONG(groad, node == a && gat <= d[node] + .1f ? 0 : l, gat); break; }
            int out[8], pick = -1, next = node; const int n = road_exits(node, -1, out, 8); float best = 1e9f;
            for (int k = 0; k < n; k++) { road_ends(out[k], &a, &b); const int e = a == node ? b : a; const float v = d[e] + road_length(out[k]); if (v < best) { best = v; pick = out[k]; next = e; } }
            if (pick < 0) break;
            road_ends(pick, &a, &b); if (a == node) ALONG(pick, 0, road_length(pick)); else ALONG(pick, road_length(pick), 0);
            node = next;
        }
    }
    to(tx, tz); nav.left = total + 8; dot(tx, tz);
}

void nav_route(float x, float z, float h, float tx, float tz)
{
    if (!streets.nx) { step_ = road_net_now() == NET_HILLS ? 8 : 16; way_through_net(x, z, h, tx, tz); return; }         /* no grid */
    step_ = 8;
    solve(tx, tz); spot_t me = snap(x, z);
    float cx[MAXN * MAXN + 4], cz[MAXN * MAXN + 4]; bool ring[MAXN * MAXN + 4]; int n = 0;
    #define CORNER(X, Z, R) (cx[n] = (X), cz[n] = (Z), ring[n++] = (R))
    if (me.i == goal.i && me.j == goal.j && me.alongx == goal.alongx && hypotf(tx - x, tz - z) < 50) {      /* there it is: straight at it */
        nav.n = 0; left = 0; lx = x; lz = z; to(tx, tz); nav.left = hypotf(tx - x, tz - z); dot(tx, tz); return;
    }
    CORNER(me.x, me.z, false);
    if (me.i != goal.i || me.j != goal.j || me.alongx != goal.alongx) {
        /* which end of this street to leave by: the shorter way, but turning round costs a bit */
        float sh = sinf(h), ch = cosf(h), best = 1e9f; int i = 0, j = 0;
        for (int k = 0; k < 2; k++) {
            int e = me.i + (k && me.alongx), f = me.j + (k && !me.alongx); float dx = streets.xs[e] - me.x, dz = streets.zs[f] - me.z;
            float d = fabsf(dx) + fabsf(dz) + dist[e][f] + (dx * sh + dz * ch < -4 ? 70 : 0);
            if (d < best) { best = d; i = e; j = f; }
        }
        for (int guard = 0; guard < MAXN * MAXN; guard++) {
            CORNER(streets.xs[i], streets.zs[j], city_corner(i, j));
            bool end = (i == goal.i && j == goal.j) || (i == goal.i + goal.alongx && j == goal.j + !goal.alongx);
            if (end && fabsf(goal.x - streets.xs[i]) + fabsf(goal.z - streets.zs[j]) <= dist[i][j] + 0.1f) break;
            static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }; int pick = 0; float b = 1e9f;
            for (int k = 0; k < 4; k++) {
                int e = i + D[k][0], f = j + D[k][1]; if (e < 0 || f < 0 || e >= streets.nx || f >= streets.nz) continue;
                float d = dist[e][f] + fabsf(streets.xs[e] - streets.xs[i]) + fabsf(streets.zs[f] - streets.zs[j]); if (d < b) { b = d; pick = k; }
            }
            i += D[pick][0]; j += D[pick][1];
        }
    }
    CORNER(goal.x, goal.z, false);
    nav.n = 0; left = 0; lx = me.x; lz = me.z;
    for (int k = 1; k < n; k++) {
        if (ring[k] && k < n - 1) {             /* the ring road rounds its corners */
            float ax = cx[k] - lx, az = cz[k] - lz, bx = cx[k + 1] - cx[k], bz = cz[k + 1] - cz[k], al = sqrtf(ax * ax + az * az) + 1e-3f, bl = sqrtf(bx * bx + bz * bz) + 1e-3f;
            float p = fminf(CITY_R, al) / al, q = fminf(CITY_R, bl) / bl, sx = cx[k] - ax * p, sz = cz[k] - az * p, ex = cx[k] + bx * q, ez = cz[k] + bz * q;
            to(sx, sz);
            for (int s = 1; s <= 6; s++) { float t = s / 6.0f, u = 1 - t; to(u * u * sx + 2 * u * t * cx[k] + t * t * ex, u * u * sz + 2 * u * t * cz[k] + t * t * ez); }
        } else to(cx[k], cz[k]);
    }
    to(tx, tz); nav.left = nav.n * STEP; dot(tx, tz);
}

void nav_ahead(float m, float *x, float *z)
{
    int k = m / STEP; if (k > nav.n - 1) k = nav.n - 1; if (k < 0) k = 0;
    *x = nav.n ? nav.p[k][0] : 0; *z = nav.n ? nav.p[k][1] : 0;
}
