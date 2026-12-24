#include <math.h>
#include <stdbool.h>
#include "nav.h"
#include "streets.h"

#define MAXN 8
#define STEP 8.0f
nav_t nav;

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

void nav_route(float x, float z, float h, float tx, float tz)
{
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
