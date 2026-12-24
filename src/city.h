#ifndef SR_CITY_H
#define SR_CITY_H
#include <libdragon.h>
#include <t3d/t3d.h>

/* materials, in the order tools/mesh.py numbers them */
enum { M_ROAD4, M_ROAD2, M_ASPH, M_XWALK, M_BAYS, M_WALK, M_GRASS, M_WATER, M_OFFICE, M_GLASS, M_APT, M_BRICK, M_CONC,
       M_SHOPA, M_SHOPB, M_SHOPC, M_NEONA, M_NEONB, M_BOARDA, M_BOARDB, M_BARRIER, M_FLAT, M_TREE,
       M_PAINT, M_WINDOW, M_PARTS, NUM_MATS };

typedef struct { float org[3], lo[3], hi[3]; uint16_t mesh, nmesh, glow, nglow; } chunk_t;
typedef struct { uint8_t mat, detail; uint16_t nbatch, batch_hi, batch_lo; } cmesh_t;
typedef struct { uint32_t vert, idx; uint16_t nv, ni; } batch_t;
typedef struct { float x, y, z, size; uint8_t r, g, b, kind; } glow_t;      /* kind: 0 neon, 1 lamp, 2 aviation light, 3 signal */
typedef struct { chunk_t *chunk; cmesh_t *mesh; rspq_block_t **block; int nchunk, nmesh; } pack_t;

typedef struct {
    pack_t p; glow_t *glow;
    int cw, ch, nw, nrect, ncirc, qw, qh, gw, gh, nx, nz;
    float x0, z0;
    uint32_t *see; float *rect, *circ; uint16_t *qstart, *qlist; uint8_t *raised;
    float *xs, *zs;             /* street centre lines */
} city_t;
extern city_t city;

#ifndef CLAMP
#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#endif
#define UNITS 16.0f             /* world units per metre */
#define CITY_R 62.0f            /* ring road corner radius */

void city_load(void);
void pack_load(pack_t *p, const uint32_t *file, const uint32_t *off);
bool city_collide(float x, float z, float rad, float *nx, float *nz, float *depth);
int  city_ground(float x, float z);                 /* 0 road, 1 pavement, 2 grass */
float city_half_x(int i);                           /* half width of a north-south street */
float city_half_z(int j);
bool city_corner(int i, int j);
#endif
