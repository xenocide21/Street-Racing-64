#include <math.h>
#include "streets.h"

streets_t streets;

float city_half_x(int i) { return i == 0 || i == streets.nx - 1 || i == 3 ? 11.0f : 7.5f; }
float city_half_z(int j) { return j == 0 || j == streets.nz - 1 || j == 3 ? 11.0f : 7.5f; }
bool city_corner(int i, int j) { return (i == 0 || i == streets.nx - 1) && (j == 0 || j == streets.nz - 1); }

int city_ground(float x, float z)
{
    int a = (int)((x - streets.x0) * 0.5f), b = (int)((z - streets.z0) * 0.5f);
    if (a < 0 || b < 0 || a >= streets.gw || b >= streets.gh) return 0;
    return streets.raised[b * streets.gw + a];
}

bool city_collide(float x, float z, float rad, float *nx, float *nz, float *depth)
{
    float best = 0;
    /* the barrier round the ring road's corners */
    float cx0 = streets.xs[0] + CITY_R, cx1 = streets.xs[streets.nx - 1] - CITY_R, cz0 = streets.zs[0] + CITY_R, cz1 = streets.zs[streets.nz - 1] - CITY_R;
    if ((x < cx0 || x > cx1) && (z < cz0 || z > cz1)) {
        float dx = x - (x < cx0 ? cx0 : cx1), dz = z - (z < cz0 ? cz0 : cz1), r = sqrtf(dx * dx + dz * dz), lim = CITY_R + 14.0f - rad;
        if (r > lim) { best = r - lim; *nx = -dx / r; *nz = -dz / r; }
    }
    int a = (int)((x - streets.x0) / 32.0f), b = (int)((z - streets.z0) / 32.0f);
    if (a >= 0 && b >= 0 && a < streets.qw && b < streets.qh) {
        int q = b * streets.qw + a;
        for (int k = streets.qstart[q]; k < streets.qstart[q + 1]; k++) {
            int id = streets.qlist[k];
            float dx, dz, r = rad;
            if (id < streets.nrect) {
                const float *t = streets.rect + id * 4;
                float px = x < t[0] ? t[0] : x > t[2] ? t[2] : x, pz = z < t[1] ? t[1] : z > t[3] ? t[3] : z;
                dx = x - px; dz = z - pz;
                if (dx == 0 && dz == 0) {           /* centre inside: leave by the nearest side */
                    float l = x - t[0], rr = t[2] - x, u = z - t[1], d = t[3] - z, m = fminf(fminf(l, rr), fminf(u, d));
                    if (m + rad > best) { best = m + rad; *nx = m == l ? -1 : m == rr ? 1 : 0; *nz = *nx != 0 ? 0 : m == u ? -1 : 1; }
                    continue;
                }
            } else {
                const float *t = streets.circ + (id - streets.nrect) * 3;
                dx = x - t[0]; dz = z - t[1]; r += t[2];
            }
            float d2 = dx * dx + dz * dz;
            if (d2 >= r * r) continue;
            float d = sqrtf(d2) + 1e-5f;
            if (r - d > best) { best = r - d; *nx = dx / d; *nz = dz / d; }
        }
    }
    *depth = best;
    return best > 0;
}

float signal_time;
int signal_at(int i, int j, bool alongx)
{
    if (i <= 0 || j <= 0 || i >= streets.nx - 1 || j >= streets.nz - 1) return SIGNAL_GO;
    float t = signal_time + i * 3.7f + j * 5.3f + (alongx ? 9 : 0); t -= 18 * (int)(t / 18);
    return t < 6.2f ? SIGNAL_GO : t < 7.8f ? SIGNAL_AMBER : SIGNAL_STOP;
}
