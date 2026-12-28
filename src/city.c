#include <malloc.h>
#include <math.h>
#include "city.h"
#include "roads.h"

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

static city_t cities[WORLDS]; static streets_t plans[WORLDS]; static sprite_t *maps[WORLDS]; sprite_t *world_map;
int world_now;

/* Memory holds one area at a time: downtown with the raceway, the hillside, the highway, the airport, the drift grounds, the dirt arena or the rally park. They take turns in one piece of memory, reserved at the
   start and as large as the largest of them, so that coming and going can never leave holes. The files are not compressed: they go
   straight from the cartridge to where they stay. The hall is always there. */
static const struct { const char *file, *map; int area; } FILES[WORLDS] = { [WORLD_CITY] = { "/city.bin", "/gfx/map.sprite", AREA_CITY }, [WORLD_TRACK] = { "/track.bin", "/gfx/trackmap.sprite", AREA_CITY }, [WORLD_HILLS] = { "/hills.bin", "/gfx/hillmap.sprite", AREA_HILLS }, [WORLD_HIGHWAY] = { "/highway.bin", "/gfx/hwaymap.sprite", AREA_HIGHWAY }, [WORLD_AIRPORT] = { "/airport.bin", "/gfx/airmap.sprite", AREA_AIRPORT }, [WORLD_DRIFT] = { "/drift.bin", "/gfx/driftmap.sprite", AREA_DRIFT }, [WORLD_DERBY] = { "/derby.bin", "/gfx/derbymap.sprite", AREA_DERBY }, [WORLD_RALLY] = { "/rally.bin", "/gfx/rallymap.sprite", AREA_RALLY }, [WORLD_HALL] = { "/hall.bin", NULL, -1 } };
static char *room; static int room_size, room_used; static int area_now = -1;

static int round_up(int n) { return (n + 63) & ~63; }
static void *take(int n)
{
    void *p = room + room_used; room_used += round_up(n); assertf(room_used <= room_size, "an area is larger than the room for it"); return p;
}
static void *read_file(const char *name, bool stays)
{
    int f = dfs_open(name); assertf(f >= 0, "no %s", name); const int n = dfs_size(f); void *to = stays ? memalign(16, round_up(n)) : take(n);
    dfs_read(to, 1, n, f); dfs_close(f); return to;
}

static void world_load(int which)
{
    const bool stays = FILES[which].area < 0; uint32_t *f = read_file(FILES[which].file, stays);
    const char *base = (const char *)f; const float *corner = (const float *)f + 22;
    assertf(f[0] == 0x53523144, "bad world file");
    const uint32_t *off = f + 24;
    streets = (streets_t){ .x0 = corner[0], .z0 = corner[1], .nrect = f[10], .ncirc = f[11], .qw = f[12], .qh = f[13], .gw = f[14], .gh = f[15], .nx = f[16], .nz = f[17], .hw = f[18], .hh = f[19], .ww = f[20], .wh = f[21], .fine = STREETS_FINE(f), .highway = which == WORLD_HIGHWAY, .airport = which == WORLD_AIRPORT, .floors = which == WORLD_DRIFT, .dirt = which == WORLD_DERBY, .rally = which == WORLD_RALLY,
        .rect = (float *)(base + off[7]), .circ = (float *)(base + off[8]), .qstart = (uint16_t *)(base + off[9]), .qlist = (uint16_t *)(base + off[10]), .raised = (uint8_t *)(base + off[11]),
        .xs = (float *)(base + off[12]), .zs = (float *)(base + off[12]) + f[16], .ht = (int16_t *)(base + off[13]), .top = off[15] ? (int16_t *)(base + off[15]) : NULL, .wall = f[20] ? (int8_t *)(base + off[14]) : NULL };
    const int feet = f[6] * sizeof(float);
    city = (city_t){ .cw = f[7], .ch = f[8], .nw = f[9], .see = (uint32_t *)(base + off[6]), .above = off[15] ? (uint32_t *)(base + off[16]) : NULL, .glow = (glow_t *)(base + off[5]), .foot = stays ? malloc(feet) : take(feet) };
    for (unsigned k = 0; k < f[6]; k++) city.foot[k] = streets.floors ? city_floor(city.glow[k].y) : city_height(city.glow[k].x, city.glow[k].z);
    pack_load(&city.p, f, off);
    for (int b = 0, n = city.p.nchunk * 64; b < 6; b++) { void *m = stays ? memalign(16, round_up(n)) : take(n); data_cache_hit_writeback_invalidate(m, round_up(n)); city.mat[b / 3][b % 3] = UncachedAddr(m); }
    if (FILES[which].map) { int f = dfs_open(FILES[which].map), n = dfs_size(f); dfs_close(f); maps[which] = sprite_load_buf(read_file(FILES[which].map, false), n); }
    cities[which] = city; plans[which] = streets;
}
static void world_drop(int which) { pack_t *p = &cities[which].p; for (int m = 0; m < p->nmesh; m++) rspq_block_free(p->block[m]); free(p->block); }

bool city_here(int which) { return FILES[which].area < 0 || FILES[which].area == area_now; }
/* brings in the area that this world belongs to. Nothing on the way to the screen may still use the old one */
void city_fetch(int which)
{
    const int area = FILES[which].area; if (area < 0 || area == area_now) return;
    for (int w = 0; w < WORLDS; w++) if (FILES[w].area == area_now) world_drop(w);
    area_now = area; room_used = 0; for (int w = 0; w < WORLDS; w++) if (FILES[w].area == area) world_load(w);
}

void world_use(int which) { world_now = which; road_net(which == WORLD_HIGHWAY ? NET_HIGHWAY : which == WORLD_AIRPORT ? NET_AIRPORT : which == WORLD_DRIFT ? NET_DRIFT : NET_HILLS); city = cities[which]; streets = plans[which]; world_map = maps[which]; }
void city_load(void)
{
    int need[AREAS] = { 0 };
    for (int w = 0; w < WORLDS; w++) if (FILES[w].area >= 0) {
        uint32_t head[16] __attribute__((aligned(16))); int f = dfs_open(FILES[w].file), m = dfs_open(FILES[w].map); assertf(f >= 0 && m >= 0, "no %s", FILES[w].file); dfs_read(head, 1, sizeof head, f);
        need[FILES[w].area] += round_up(dfs_size(f)) + round_up(dfs_size(m)) + round_up(head[6] * sizeof(float)) + 6 * round_up(head[1] * 64); dfs_close(f); dfs_close(m);
    }
    for (int a = 0; a < AREAS; a++) if (need[a] > room_size) room_size = need[a];
    room = memalign(64, room_size); assertf(room, "no room for the world"); area_now = AREAS; world_load(WORLD_HALL); city_fetch(WORLD_CITY); world_use(WORLD_CITY);
}

/* the places of TUNNEL and FREEWAY in tools/gen_city.py */
bool city_roofed(float x, float y, float z) { return world_now == WORLD_HALL || (world_now == WORLD_CITY && y < city_height(x, z) + 8.5f && ((x > -118 && x < -24 && fabsf(z + 225) < 10) || fabsf(z - 145) < 7)); }
