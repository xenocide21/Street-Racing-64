#ifndef SR_CITY_H
#define SR_CITY_H
#include <libdragon.h>
#include <t3d/t3d.h>
#include "streets.h"

/* materials, in the order tools/mesh.py numbers them */
enum { M_ROAD4, M_ROAD2, M_ASPH, M_XWALK, M_BAYS, M_WALK, M_GRASS, M_WATER, M_OFFICE, M_GLASS, M_APT, M_BRICK, M_CONC,
       M_SHOPA, M_SHOPB, M_SHOPC, M_NEONA, M_NEONB, M_BOARDA, M_BOARDB, M_BARRIER, M_FLAT, M_TREE, M_GARAGE,
       M_DEALER, M_BODY, M_CHROMA, M_BASSLINE, M_TRACK, M_KERB, M_STAND, M_SPONA, M_SPONB, M_SPONC, M_TUNER,
       M_PAINT, M_WINDOW, M_PARTS, M_HOME, M_BANNER, NUM_MATS };

/* org[1] and flip[0], flip[1] are a plane close to the ground, height at org and slopes: reflections turn over about it. flip[2..3]: the height of the turned-over chunk */
typedef struct { float org[3], lo[3], hi[3], flip[4]; uint16_t mesh, nmesh, glow, nglow; } chunk_t;
typedef struct { uint8_t mat, detail; uint16_t nbatch, batch_hi, batch_lo; } cmesh_t;
typedef struct { uint32_t vert, idx; uint16_t nv, ni; } batch_t;
typedef struct { float x, y, z, size; uint8_t r, g, b, kind; } glow_t;      /* kind: 0 neon, 1 lamp, 2 aviation light, 3 signal for north-south streets, 4 for the others: r, g is then their junction */
typedef struct { chunk_t *chunk; cmesh_t *mesh; rspq_block_t **block; int nchunk, nmesh; } pack_t;

typedef struct {
    pack_t p; glow_t *glow; float *foot;        /* the ground under each glow */
    int cw, ch, nw;             /* squares of 24 m, and words per square: */
    uint32_t *see;              /* the chunks visible from each */
} city_t;
extern city_t city;             /* the world in use */

#ifndef CLAMP
#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#endif
#define UNITS 16.0f             /* world units per metre */

void city_load(void);           /* all the worlds; the city is in use after it */
enum { WORLD_CITY, WORLD_TRACK, WORLD_HALL, WORLDS };       /* the hall: the inside of the player's garage */
extern int world_now;
bool city_roofed(float x, float z);    /* in the tunnel or under the freeway: no rain falls there */
void world_use(int which);      /* swaps `city` and `streets`; the renderer has render_world for its part */
void pack_load(pack_t *p, const uint32_t *file, const uint32_t *off);
#endif
