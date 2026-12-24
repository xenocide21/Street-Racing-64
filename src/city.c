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

static city_t cities[WORLDS]; static streets_t plans[WORLDS];
int world_now;

static void world_load(int which, const char *file)
{
    uint32_t *f = asset_load(file, NULL);
    const char *base = (const char *)f; const float *corner = (const float *)f + 22;
    assertf(f[0] == 0x53523144, "bad world file");
    const uint32_t *off = f + 24;
    streets = (streets_t){ .x0 = corner[0], .z0 = corner[1], .nrect = f[10], .ncirc = f[11], .qw = f[12], .qh = f[13], .gw = f[14], .gh = f[15], .nx = f[16], .nz = f[17], .hw = f[18], .hh = f[19], .ww = f[20], .wh = f[21],
        .rect = (float *)(base + off[7]), .circ = (float *)(base + off[8]), .qstart = (uint16_t *)(base + off[9]), .qlist = (uint16_t *)(base + off[10]), .raised = (uint8_t *)(base + off[11]),
        .xs = (float *)(base + off[12]), .zs = (float *)(base + off[12]) + f[16], .ht = (int16_t *)(base + off[13]), .wall = f[20] ? (int8_t *)(base + off[14]) : NULL };
    city = (city_t){ .cw = f[7], .ch = f[8], .nw = f[9], .see = (uint32_t *)(base + off[6]), .glow = (glow_t *)(base + off[5]), .foot = malloc(f[6] * sizeof(float)) };
    for (unsigned k = 0; k < f[6]; k++) city.foot[k] = city_height(city.glow[k].x, city.glow[k].z);
    pack_load(&city.p, f, off); cities[which] = city; plans[which] = streets;
}

void world_use(int which) { world_now = which; city = cities[which]; streets = plans[which]; }
void city_load(void) { world_load(WORLD_TRACK, "rom:/track.bin"); world_load(WORLD_HALL, "rom:/hall.bin"); world_load(WORLD_CITY, "rom:/city.bin"); world_use(WORLD_CITY); }

/* the places of TUNNEL and FREEWAY in tools/gen_city.py */
bool city_roofed(float x, float z) { return world_now == WORLD_HALL || (world_now == WORLD_CITY && ((x > -118 && x < -24 && fabsf(z + 225) < 10) || fabsf(z - 145) < 7)); }
