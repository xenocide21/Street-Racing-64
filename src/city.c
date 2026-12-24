#include <math.h>
#include "city.h"

city_t city;

/* turns a pack's meshes into display lists: load up to 70 vertices, draw their strips, repeat */
void pack_load(pack_t *p, const uint32_t *f, const uint32_t *off)
{
    const char *base = (const char *)f;
    p->nchunk = f[1]; p->nmesh = f[2];
    p->chunk = (chunk_t *)(base + off[0]); p->mesh = (cmesh_t *)(base + off[1]);
    batch_t *batch = (batch_t *)(base + off[2]);
    T3DVertPacked *vert = (T3DVertPacked *)(base + off[3]);
    int16_t *idx = (int16_t *)(base + off[4]);
    for (unsigned k = 0; k < f[3]; k++) t3d_indexbuffer_convert(idx + batch[k].idx, batch[k].ni);
    data_cache_hit_writeback(vert, f[4] * sizeof(T3DVertPacked));
    data_cache_hit_writeback(idx, f[5] * 2);
    p->block = malloc(p->nmesh * sizeof(rspq_block_t *));
    for (int m = 0; m < p->nmesh; m++) {
        batch_t *b = &batch[p->mesh[m].batch_hi << 16 | p->mesh[m].batch_lo];
        rspq_block_begin();
        for (int k = 0; k < p->mesh[m].nbatch; k++, b++) {
            t3d_vert_load(vert + b->vert, 0, b->nv);
            /* sync after every batch: clipping swaps its code in over the vertex loader until then */
            t3d_tri_draw_strip_and_sync(idx + b->idx, b->ni);
        }
        p->block[m] = rspq_block_end();
    }
}

void city_load(void)
{
    uint32_t *f = asset_load("rom:/city.bin", NULL);
    const char *base = (const char *)f;
    assertf(f[0] == 0x53523143, "bad city file");
    const uint32_t *off = f + 20;
    city.glow = (glow_t *)(base + off[5]);
    city.cw = f[7]; city.ch = f[8]; city.nw = f[9]; city.nrect = f[10]; city.ncirc = f[11];
    city.qw = f[12]; city.qh = f[13]; city.gw = f[14]; city.gh = f[15]; city.nx = f[16]; city.nz = f[17];
    city.x0 = ((float *)f)[18]; city.z0 = ((float *)f)[19];
    city.see = (uint32_t *)(base + off[6]); city.rect = (float *)(base + off[7]); city.circ = (float *)(base + off[8]);
    city.qstart = (uint16_t *)(base + off[9]); city.qlist = (uint16_t *)(base + off[10]); city.raised = (uint8_t *)(base + off[11]);
    city.xs = (float *)(base + off[12]); city.zs = city.xs + city.nx;
    pack_load(&city.p, f, off);
}

float city_half_x(int i) { return i == 0 || i == city.nx - 1 || i == 3 ? 11.0f : 7.5f; }
float city_half_z(int j) { return j == 0 || j == city.nz - 1 || j == 3 ? 11.0f : 7.5f; }
bool city_corner(int i, int j) { return (i == 0 || i == city.nx - 1) && (j == 0 || j == city.nz - 1); }

int city_ground(float x, float z)
{
    int a = (int)((x - city.x0) * 0.5f), b = (int)((z - city.z0) * 0.5f);
    if (a < 0 || b < 0 || a >= city.gw || b >= city.gh) return 0;
    return city.raised[b * city.gw + a];
}

bool city_collide(float x, float z, float rad, float *nx, float *nz, float *depth)
{
    float best = 0;
    /* the barrier round the ring road's corners */
    float cx0 = city.xs[0] + CITY_R, cx1 = city.xs[city.nx - 1] - CITY_R, cz0 = city.zs[0] + CITY_R, cz1 = city.zs[city.nz - 1] - CITY_R;
    if ((x < cx0 || x > cx1) && (z < cz0 || z > cz1)) {
        float dx = x - (x < cx0 ? cx0 : cx1), dz = z - (z < cz0 ? cz0 : cz1), r = sqrtf(dx * dx + dz * dz), lim = CITY_R + 14.0f - rad;
        if (r > lim) { best = r - lim; *nx = -dx / r; *nz = -dz / r; }
    }
    int a = (int)((x - city.x0) / 32.0f), b = (int)((z - city.z0) / 32.0f);
    if (a >= 0 && b >= 0 && a < city.qw && b < city.qh) {
        int q = b * city.qw + a;
        for (int k = city.qstart[q]; k < city.qstart[q + 1]; k++) {
            int id = city.qlist[k];
            float dx, dz, r = rad;
            if (id < city.nrect) {
                const float *t = city.rect + id * 4;
                float px = x < t[0] ? t[0] : x > t[2] ? t[2] : x, pz = z < t[1] ? t[1] : z > t[3] ? t[3] : z;
                dx = x - px; dz = z - pz;
                if (dx == 0 && dz == 0) {           /* centre inside: leave by the nearest side */
                    float l = x - t[0], rr = t[2] - x, u = z - t[1], d = t[3] - z, m = fminf(fminf(l, rr), fminf(u, d));
                    if (m + rad > best) { best = m + rad; *nx = m == l ? -1 : m == rr ? 1 : 0; *nz = *nx != 0 ? 0 : m == u ? -1 : 1; }
                    continue;
                }
            } else {
                const float *t = city.circ + (id - city.nrect) * 3;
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
