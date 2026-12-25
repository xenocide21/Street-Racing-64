#include <math.h>
#include "roads.h"
#include "hill_names.h"
#include "hill_line.h"
#include "highway_names.h"
#include "highway_line.h"
#include "airport_names.h"
#include "airport_line.h"
#include "drift_names.h"
#include "drift_line.h"

#define PER 0.0625f
typedef struct { int roads, nodes, way_out; const net_road_t *road; const short *from, (*line)[2]; } net_t;
static const net_t NETS[] = { [NET_HILLS] = { HILL_SECTIONS, HILL_NODES, HN_BRIDGE, HILL_ROAD, HILL_FROM, HILL_LINE }, [NET_HIGHWAY] = { HIGHWAY_SECTIONS, HIGHWAY_NODES, -1, HIGHWAY_ROAD, HIGHWAY_FROM, HIGHWAY_LINE },
    [NET_AIRPORT] = { AIRPORT_SECTIONS, AIRPORT_NODES, AIRPORT_GATE_NODE, AIRPORT_ROAD, AIRPORT_FROM, AIRPORT_LINE },
    [NET_DRIFT] = { DRIFT_SECTIONS, 2 * DRIFT_SECTIONS, -1, DRIFT_ROAD, DRIFT_FROM, DRIFT_LINE } };
#define MOST 44
_Static_assert(HILL_SECTIONS <= MOST && HIGHWAY_SECTIONS <= MOST && AIRPORT_SECTIONS <= MOST && DRIFT_SECTIONS <= MOST, "more roads than there is room for");
static int now; static const net_t *net = NETS;
int  road_net(int which) { const int was = now; now = which; net = &NETS[which]; return was; }
int  road_net_now(void) { return now; }
int  road_count(void) { return net->roads; }
int  road_nodes(void) { return net->nodes; }
int  road_way_out(void) { return net->way_out; }
void road_ends(int r, int *a, int *b) { *a = net->road[r].a; *b = net->road[r].b; }
float road_begins(int r) { return now == NET_DRIFT ? DRIFT_BEGINS[r] : 0; }
bool road_oneway(int r) { return net->road[r].kind & ROAD_ONEWAY; }
bool road_closed(int r) { return net->road[r].kind & ROAD_CLOSED; }
float road_half(int r) { return net->road[r].half; }
int  road_points(int r) { return net->from[r + 1] - net->from[r]; }
void road_point(int r, int k, float *x, float *z) { const short *p = net->line[net->from[r] + k]; *x = p[0] * PER; *z = p[1] * PER; }
void road_pad(int p, float *x, float *z, float *h) { *x = HILL_PAD[p].x; *z = HILL_PAD[p].z; *h = HILL_PAD[p].h; }

/* the points of one road are the same distance apart; how far is worked out once */
static float gap(int r)
{
    static float all[NETS_][MOST]; float *g = all[now]; if (g[r] > 0) return g[r];
    float sum = 0, x0, z0, x, z; const int n = road_points(r); road_point(r, 0, &x0, &z0);
    for (int k = 1; k < n; k++) { road_point(r, k, &x, &z); sum += hypotf(x - x0, z - z0); x0 = x; z0 = z; }
    return g[r] = sum / (n - 1);
}
float road_length(int r) { return gap(r) * (road_points(r) - 1); }

static void way(int r, int k, float *dx, float *dz)          /* the direction at a point, not of length 1 */
{
    const int n = road_points(r); float ax, az, bx, bz; road_point(r, k > 0 ? k - 1 : 0, &ax, &az); road_point(r, k < n - 1 ? k + 1 : n - 1, &bx, &bz);
    float l = hypotf(bx - ax, bz - az) + 1e-4f; *dx = (bx - ax) / l; *dz = (bz - az) / l;
}

void road_at(int r, float along, float right, float *x, float *z, float *h)
{
    const int n = road_points(r); float t = along / gap(r); t = t < 0 ? 0 : t > n - 1.001f ? n - 1.001f : t; const int k = t; t -= k;
    float ax, az, bx, bz, ux, uz, vx, vz; road_point(r, k, &ax, &az); road_point(r, k + 1, &bx, &bz); way(r, k, &ux, &uz); way(r, k + 1, &vx, &vz);
    /* a curve through both points in the road's direction there; then to the right, which is (-z, x) of where it goes */
    const float g = gap(r), s = 1 - t, a = s * s * (1 + 2 * t), b = t * t * (3 - 2 * t), c = t * s * s * g, d = -t * t * s * g;
    const float dx = ux * s + vx * t, dz = uz * s + vz * t, l = sqrtf(dx * dx + dz * dz) + 1e-4f;
    *x = ax * a + bx * b + ux * c + vx * d - dz / l * right; *z = az * a + bz * b + uz * c + vz * d + dx / l * right; *h = atan2f(dx, dz);
}

float road_bend(int r, float along)
{
    const int n = road_points(r); int k = along / gap(r); k = k < 1 ? 1 : k > n - 2 ? n - 2 : k; float ax, az, bx, bz; way(r, k - 1, &ax, &az); way(r, k + 1, &bx, &bz);
    return fabsf(ax * bz - az * bx) / (2 * gap(r));
}

void road_snap(float x, float z, int *road, float *along)
{
    float best = 1e12f; const int X = x * 16, Z = z * 16;
    for (int r = 0; r < net->roads; r++) for (int k = net->from[r]; k < net->from[r + 1]; k++) {
        const float dx = net->line[k][0] - X, dz = net->line[k][1] - Z, d = dx * dx + dz * dz;
        if (d < best) { best = d; *road = r; *along = k - net->from[r]; }
    }
    /* between the points, by the direction there */
    float px, pz, dx, dz; const int k = *along; road_point(*road, k, &px, &pz); way(*road, k, &dx, &dz);
    *along = fmaxf(0, fminf(road_length(*road), k * gap(*road) + (x - px) * dx + (z - pz) * dz));
}

int road_exits(int node, int from, int *road, int max)
{
    int n = 0; for (int r = 0; r < net->roads && n < max; r++) if (r != from && (net->road[r].a == node || (net->road[r].b == node && !(net->road[r].kind & ROAD_ONEWAY)))) road[n++] = r;
    return n;
}
