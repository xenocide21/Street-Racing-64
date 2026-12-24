#include <math.h>
#include "hills.h"
#include "hill_names.h"
#include "hill_line.h"

#define PER 0.0625f
int  hill_roads(void) { return HILL_SECTIONS; }
int  hill_nodes(void) { return HILL_NODES; }
int  hill_bridge(void) { return HN_BRIDGE; }
void hill_ends(int r, int *a, int *b) { *a = HILL_ROAD[r].a; *b = HILL_ROAD[r].b; }
float hill_half(int r) { return HILL_ROAD[r].half; }
int  hill_points(int r) { return HILL_FROM[r + 1] - HILL_FROM[r]; }
void hill_point(int r, int k, float *x, float *z) { const short *p = HILL_LINE[HILL_FROM[r] + k]; *x = p[0] * PER; *z = p[1] * PER; }
void hill_pad(int p, float *x, float *z, float *h) { *x = HILL_PAD[p].x; *z = HILL_PAD[p].z; *h = HILL_PAD[p].h; }

/* the points of one road are the same distance apart; how far is worked out once */
static float gap(int r)
{
    static float g[HILL_SECTIONS]; if (g[r] > 0) return g[r];
    float sum = 0, x0, z0, x, z; const int n = hill_points(r); hill_point(r, 0, &x0, &z0);
    for (int k = 1; k < n; k++) { hill_point(r, k, &x, &z); sum += hypotf(x - x0, z - z0); x0 = x; z0 = z; }
    return g[r] = sum / (n - 1);
}
float hill_length(int r) { return gap(r) * (hill_points(r) - 1); }

static void way(int r, int k, float *dx, float *dz)          /* the direction at a point, not of length 1 */
{
    const int n = hill_points(r); float ax, az, bx, bz; hill_point(r, k > 0 ? k - 1 : 0, &ax, &az); hill_point(r, k < n - 1 ? k + 1 : n - 1, &bx, &bz);
    float l = hypotf(bx - ax, bz - az) + 1e-4f; *dx = (bx - ax) / l; *dz = (bz - az) / l;
}

void hill_at(int r, float along, float right, float *x, float *z, float *h)
{
    const int n = hill_points(r); float t = along / gap(r); t = t < 0 ? 0 : t > n - 1.001f ? n - 1.001f : t; const int k = t; t -= k;
    float ax, az, bx, bz, ux, uz, vx, vz; hill_point(r, k, &ax, &az); hill_point(r, k + 1, &bx, &bz); way(r, k, &ux, &uz); way(r, k + 1, &vx, &vz);
    /* a curve through both points in the road's direction there; then to the right, which is (-z, x) of where it goes */
    const float g = gap(r), s = 1 - t, a = s * s * (1 + 2 * t), b = t * t * (3 - 2 * t), c = t * s * s * g, d = -t * t * s * g;
    const float dx = ux * s + vx * t, dz = uz * s + vz * t, l = sqrtf(dx * dx + dz * dz) + 1e-4f;
    *x = ax * a + bx * b + ux * c + vx * d - dz / l * right; *z = az * a + bz * b + uz * c + vz * d + dx / l * right; *h = atan2f(dx, dz);
}

float hill_bend(int r, float along)
{
    const int n = hill_points(r); int k = along / gap(r); k = k < 1 ? 1 : k > n - 2 ? n - 2 : k; float ax, az, bx, bz; way(r, k - 1, &ax, &az); way(r, k + 1, &bx, &bz);
    return fabsf(ax * bz - az * bx) / (2 * gap(r));
}

void hill_snap(float x, float z, int *road, float *along)
{
    float best = 1e12f; const int X = x * 16, Z = z * 16;
    for (int r = 0; r < HILL_SECTIONS; r++) for (int k = HILL_FROM[r]; k < HILL_FROM[r + 1]; k++) {
        const float dx = HILL_LINE[k][0] - X, dz = HILL_LINE[k][1] - Z, d = dx * dx + dz * dz;
        if (d < best) { best = d; *road = r; *along = k - HILL_FROM[r]; }
    }
    /* between the points, by the direction there */
    float px, pz, dx, dz; const int k = *along; hill_point(*road, k, &px, &pz); way(*road, k, &dx, &dz);
    *along = fmaxf(0, fminf(hill_length(*road), k * gap(*road) + (x - px) * dx + (z - pz) * dz));
}

int hill_exits(int node, int from, int *road, int max)
{
    int n = 0; for (int r = 0; r < HILL_SECTIONS && n < max; r++) if (r != from && (HILL_ROAD[r].a == node || HILL_ROAD[r].b == node)) road[n++] = r;
    return n;
}
