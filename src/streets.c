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
    const int k = b * streets.gw + a; if (streets.wall) return streets.raised[k >> 3] >> (7 - (k & 7)) & 1 ? 2 : 0;
    return streets.raised[k];
}

/* the square of the height grid under a point, and where in it the point is */
static const int16_t *square(float x, float z, float *u, float *v)
{
    float a = (x - streets.x0) * streets.fine, b = (z - streets.z0) * streets.fine;
    a = a < 1 ? 1 : a > streets.hw - 3 ? streets.hw - 3 : a; b = b < 1 ? 1 : b > streets.hh - 3 ? streets.hh - 3 : b;
    int i = a, j = b; *u = a - i; *v = b - j; return streets.ht + j * streets.hw + i;
}

float city_height(float x, float z)
{
    float u, v; const int16_t *h = square(x, z, &u, &v); int w = streets.hw;
    return ((h[0] * (1 - u) + h[1] * u) * (1 - v) + (h[w] * (1 - u) + h[w + 1] * u) * v) * (1 / 128.0f);
}

ground_t city_surface(float x, float z)
{
    float u, v; const int16_t *h = square(x, z, &u, &v); const int w = streets.hw;
    float a = (1 - u) * (1 - v), b = u * (1 - v), c = (1 - u) * v, d = u * v;
    #define GX(p) ((p)[1] - (p)[-1])
    #define GZ(p) ((p)[w] - (p)[-w])
    return (ground_t){ (h[0] * a + h[1] * b + h[w] * c + h[w + 1] * d) * (1 / 128.0f) + (!streets.wall && city_ground(x, z) ? 0.125f : 0),
                       (GX(h) * a + GX(h + 1) * b + GX(h + w) * c + GX(h + w + 1) * d) * (streets.fine * (1 / 256.0f)),
                       (GZ(h) * a + GZ(h + 1) * b + GZ(h + w) * c + GZ(h + w + 1) * d) * (streets.fine * (1 / 256.0f)) };
}

void place_car(car_t *c, float x, float z, float h)
{
    ground_t g = city_surface(x, z); car_reset(c, x, z, h); c->y = g.y; car_tilt(&g, h, &c->tpitch, &c->troll);
}

bool city_collide(float x, float z, float rad, float *nx, float *nz, float *depth)
{
    if (streets.wall) {
        float a = (x - streets.x0) * 0.25f, b = (z - streets.z0) * 0.25f;
        a = a < 0 ? 0 : a > streets.ww - 1.01f ? streets.ww - 1.01f : a; b = b < 0 ? 0 : b > streets.wh - 1.01f ? streets.wh - 1.01f : b;
        int i = a, j = b; a -= i; b -= j; const int8_t *t = streets.wall + j * streets.ww + i, *n = t + streets.ww;
        float d = ((t[0] * (1 - a) + t[1] * a) * (1 - b) + (n[0] * (1 - a) + n[1] * a) * b) * 0.25f;
        if (d >= rad) { *depth = 0; return false; }
        float gx = (t[1] - t[0]) * (1 - b) + (n[1] - n[0]) * b, gz = (n[0] - t[0]) * (1 - a) + (n[1] - t[1]) * a, l = sqrtf(gx * gx + gz * gz) + 1e-4f;
        *nx = gx / l; *nz = gz / l; *depth = rad - d; return true;
    }
    float best = 0;
    /* the barrier round the ring road's corners */
    float cx0 = streets.xs[0] + CITY_R, cx1 = streets.xs[streets.nx - 1] - CITY_R, cz0 = streets.zs[0] + CITY_R, cz1 = streets.zs[streets.nz - 1] - CITY_R;
    if ((x < cx0 || x > cx1) && (z < cz0 || z > cz1)) {
        float dx = x - (x < cx0 ? cx0 : cx1), dz = z - (z < cz0 ? cz0 : cz1), r = sqrtf(dx * dx + dz * dz), lim = CITY_R + 14.0f - rad;
        if (r > lim && x > cx1 && z > cz1) {        /* the bridge leads on from here: out over it, or back round the corner, whichever is nearer */
            const float off = z - streets.zs[streets.nz - 1], over = fabsf(off) - (SPUR - rad);
            if (over <= 0) { } else if (over < r - lim) { best = over; *nx = 0; *nz = off > 0 ? -1 : 1; } else { best = r - lim; *nx = -dx / r; *nz = -dz / r; }
        } else if (r > lim) { best = r - lim; *nx = -dx / r; *nz = -dz / r; }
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
