#ifndef SR_CITY_H
#define SR_CITY_H
#include <libdragon.h>
#include <t3d/t3d.h>
#include "streets.h"

/* materials, in the order tools/mesh.py numbers them */
enum { M_ROAD4, M_ROAD2, M_ASPH, M_XWALK, M_BAYS, M_WALK, M_GRASS, M_WATER, M_OFFICE, M_GLASS, M_APT, M_BRICK, M_CONC,
       M_SHOPA, M_SHOPB, M_SHOPC, M_NEONA, M_NEONB, M_BOARDA, M_BOARDB, M_BARRIER, M_FLAT, M_TREE, M_GARAGE,
       M_DEALER, M_BODY, M_CHROMA, M_BASSLINE, M_TRACK, M_KERB, M_STAND, M_SPONA, M_SPONB, M_SPONC, M_TUNER,
       M_PAINT, M_WINDOW, M_PARTS, M_HOME, M_BANNER,
       M_COTTAGE, M_TILES, M_STONE, M_PINE, M_PEAK, M_VISTA, M_VINE, M_LACQUER, M_OWL, M_BARN, M_HWAY, M_SIGNS, M_WAYS,
       M_APRON, M_TERMINAL, M_HANGAR, M_AIRSIGNS, M_PLANE, M_PARK, M_CRATE, M_DIRT, M_RUSTBOWL, M_RALLY, M_CUPHALL, M_PARKING, M_LAMPS, M_CARBON, M_RIMSA, M_RIMSB, M_YARDSIGN, M_WARES, NUM_MATS };

enum { ALWAYS, ONLY_NEAR, ONLY_FAR, ONLY_MID };          /* from how far a mesh is drawn; the last two take turns */
/* org[1] and flip[0], flip[1] are a plane close to the ground, height at org and slopes: reflections turn over about it. flip[2..3]: the height of the turned-over chunk */
typedef struct { float org[3], lo[3], hi[3], flip[4]; uint16_t mesh, nmesh, glow, nglow; } chunk_t;
typedef struct { uint8_t mat, detail; /* ALWAYS... */ uint16_t nbatch, batch_hi, batch_lo; } cmesh_t;
typedef struct { uint32_t vert, idx; uint16_t nv, ni; } batch_t;
typedef struct { float x, y, z, size; uint8_t r, g, b, kind; } glow_t;      /* kind: 0 neon, 1 lamp, 2 aviation light, 3 signal for north-south streets, 4 for the others: r, g is then their junction */
/* what a mesh takes up, and where all of its triangles turn their backs: where x <= out[0], x >= out[1], y <= out[2], y >= out[3], z <= out[4] and z >= out[5].
   any: some are slanted, so this is not known. In the numbers of its vertices */
typedef struct { int16_t lo[3], hi[3], out[6]; bool any; } side_t;
typedef struct { chunk_t *chunk; cmesh_t *mesh; rspq_block_t **block; uint8_t *cut; side_t *side; int nchunk, nmesh; } pack_t;

typedef struct {
    pack_t p; glow_t *glow; float *foot;        /* the ground under each glow */
    int cw, ch, nw;             /* squares of 24 m, and words per square: */
    uint32_t *see;              /* the chunks visible from each */
    uint32_t *above;            /* the city has this too: the same from its roofs, a row of words for each 48 m */
    T3DMat4FP *mat[2][3];       /* a matrix per chunk, as it is and mirrored, for each picture under way */
} city_t;
extern city_t city;             /* the world in use */

#ifndef CLAMP
#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#endif
#define UNITS 16.0f             /* world units per metre */

void city_load(void);           /* the first area; the city is in use after it */
enum { WORLD_CITY, WORLD_TRACK, WORLD_HALL, WORLD_HILLS, WORLD_HIGHWAY, WORLD_AIRPORT, WORLD_DRIFT, WORLD_DERBY, WORLD_RALLY, WORLDS };       /* the hall: the inside of the player's garage */
enum { AREA_CITY, AREA_HILLS, AREA_HIGHWAY, AREA_AIRPORT, AREA_DRIFT, AREA_DERBY, AREA_RALLY, AREAS };      /* what is in memory together: the city and the raceway, or one of the others */
extern int world_now; extern sprite_t *world_map;
bool city_here(int which);      /* is it in memory? */
void city_fetch(int which);     /* brings it in, in place of the other area */
bool city_roofed(float x, float y, float z);    /* in the tunnel or under the freeway: no rain falls there */
void world_use(int which);      /* swaps `city` and `streets`; the renderer has render_world for its part */
void pack_load(pack_t *p, const uint32_t *file, const uint32_t *off);
#endif
