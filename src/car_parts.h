#ifndef SR_CAR_PARTS_H
#define SR_CAR_PARTS_H
/* made by tools/gen_car.py: the pieces of carbits.bin for each vehicle, its good model and then what the shops bolt on, and the kinds of those */
enum { PIECE_NEAR, PIECE_FRONT = 1, PIECE_REAR = 11, PIECE_SKIRT = 21, PIECE_FLARE = 31, PIECE_WING = 36, PIECE_HOOD = 45, PIECE_SCOOP = 52, PIECE_TRUNK = 53, PIECE_ROOF = 54, PIECE_MIRROR = 60, PIECE_HEAD = 63, PIECE_TAIL = 67, PIECE_EXHAUST = 71, PIECE_VISOR = 77, PIECE_DECAL = 79, PIECE_SHOW = 92, PIECE_GRAPHIC = 101, PIECE_FLAREFAR = 113, PIECE_GRAPHICFAR = 118, PIECES = 124 };
enum { FIT_FRONT, FIT_REAR, FIT_SKIRT, FIT_FLARE, FIT_WING, FIT_HOOD, FIT_SCOOP, FIT_TRUNK, FIT_ROOF, FIT_MIRROR, FIT_HEAD, FIT_TAIL, FIT_EXHAUST, FIT_VISOR, FIT_DECAL, FIT_SHOW, FIT_GRAPHIC, FIT_FLAREFAR, FIT_GRAPHICFAR };
enum { TAG_MIRROR = 1, TAG_EXHAUST, TAG_WING, TAG_HOOD, TAG_TRUNK, TAG_SIDE, TAG_LEFT, TAG_RIGHT, TAG_HEAD, TAG_TAIL, TAG_UNDER };        /* pieces of the good model that make way for others */
enum { SHOW_CABIN, SHOW_DOORS, SHOW_FRONT, SHOW_REAR, SHOW_LINER, SHOW_ENGINE, SHOW_STEREO };      /* what is seen when something is open: PIECE_SHOW and on; three stereos */
#define MAT_STRIPE 250                /* in a piece: paint in the decal's colour */
#define MAT_GRAPHIC 251               /* and the picture that is its decal (tools/gen_decals.py) */
#define TAG_HIDDEN 128                /* added to the tag of faces that nobody sees from behind: from where |x| < BEHIND_X + BEHIND_MORE * (BEHIND_Z - z), z < BEHIND_Z and BEHIND_LOW < y < BEHIND_HIGH + .3 * (BEHIND_Z - z) */
#define BEHIND_X 1.50f
#define BEHIND_MORE 0.28f
#define BEHIND_Z -4.00f
#define BEHIND_LOW 0.60f
#define BEHIND_HIGH 3.30f
#endif
