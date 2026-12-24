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
    city.cw = f[7]; city.ch = f[8]; city.nw = f[9]; streets.nrect = f[10]; streets.ncirc = f[11];
    streets.qw = f[12]; streets.qh = f[13]; streets.gw = f[14]; streets.gh = f[15]; streets.nx = f[16]; streets.nz = f[17];
    streets.x0 = ((float *)f)[18]; streets.z0 = ((float *)f)[19];
    city.see = (uint32_t *)(base + off[6]); streets.rect = (float *)(base + off[7]); streets.circ = (float *)(base + off[8]);
    streets.qstart = (uint16_t *)(base + off[9]); streets.qlist = (uint16_t *)(base + off[10]); streets.raised = (uint8_t *)(base + off[11]);
    streets.xs = (float *)(base + off[12]); streets.zs = streets.xs + streets.nx;
    pack_load(&city.p, f, off);
}
