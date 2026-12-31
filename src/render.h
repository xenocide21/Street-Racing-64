#ifndef SR_RENDER_H
#define SR_RENDER_H
#include <libdragon.h>
#include <t3d/t3d.h>
#include "car.h"

/* what the shops did to a vehicle, ready to draw */
#define DECAL_PICTURE 4             /* the first decal that is a picture */
#define DECAL_KINDS (DECAL_PICTURE + 17)
typedef struct {
    color_t paint, paint2;      /* the second shows at a glancing angle; the same for plain paint */
    color_t decal_col, rims, tint, neon;        /* neon: alpha 0 for none */
    uint8_t decal, kit, wing, scoop, wide;      /* 0 for none */
    uint8_t style, front, rear, skirt;          /* which style of its tier the kit is; 0 for what comes with the kit, 1 for none, else that style of them all + 2 */
    uint8_t hood, trunk, roof, mirror, head, tail, exhaust, visor, rim, stereo;      /* 0 for what it came with */
    uint8_t carbon;                             /* CARBON_... */
    color_t head_col;                           /* of the headlights; alpha 0 for the usual one */
} look_t;
enum { CARBON_HOOD = 1, CARBON_TRUNK = 2, CARBON_WING = 4, CARBON_SCOOP = 8, CARBON_MIRROR = 16, CARBON_KIT = 32 };
bool vehicle_fits(int veh, int fit);         /* there is this kind of part for it: FIT_... of car_parts.h */
int vehicle_back(int veh);                  /* 0: a trunk with a lid, 1: a window that opens, 2: a load bed */
bool vehicle_rear_engine(int veh);
enum { OPEN_DOORS = 1, OPEN_HOOD = 2, OPEN_TRUNK = 4 };

typedef struct {
    int veh; const look_t *look; bool far;      /* far: always the cheap model, for traffic */
    float x, y, z, h, pitch, roll, tpitch, troll, steer, spin_f, spin_r;
    bool brake, nitro, player; float beam;
    float lift, camber;         /* the body raised off its wheels; how far those lean in, rad */
    bool keep;                  /* always the good model, and there even when the camera is right beside it */
    bool dark; float flare;     /* its lights are off; the size of the glare of its headlights */
    bool fowl;                  /* a cockerel in its place */
    float crush_front, crush_rear;      /* the share of each end that is pushed in */
    uint8_t siren;              /* a light bar on the roof: 1 dark, 2 flashing */
    uint8_t open; float opened[3];      /* OPEN_...: what is being opened, and how far each of them is, 0 to 1 */
    bool rig; float drum;       /* it stands on the dyno, whose rollers have turned this far */
} drawcar_t;

typedef struct { float x, y, z, tx, ty, tz, fov, roll; } camera_t;

void render_init(void);
void render_world(int which);       /* moves to the city or the track; between frames only */
/* a frame: the world and the cars, then the caller draws its HUD and calls render_end */
void render_scene(const camera_t *cam, const drawcar_t *cars, int ncars, float time, float blur);
void render_end(void);
void render_alone(bool on);              /* render_end waits until the picture is finished */
void render_forget(void);       /* the decals' pictures, see hud_forget */
void render_aside(bool on);     /* around the recording of a display list while a picture is drawn */
void render_title(bool on);     /* the scene is the one behind the title and its menus */
void render_blank(void);        /* a black frame instead of render_scene */
void render_cut(void);          /* the next frame has nothing to do with this one: no smoke, marks or blur carry over */
float render_gpu_ms(void);      /* graphics time of the newest finished frame */

void render_sight(const float (*xz)[2], int n);     /* for a camera where no car can be: draw what these places on the ground see. n 0: go by the camera */
void render_rain(float amount);     /* 0 to 1 */
void render_bars_draw(void);            /* paints them; call it after render_scene */
void render_bars(int lines);         /* black above and below */
bool render_spot(float x, float y, float z, float *sx, float *sy, float *far);        /* where a point is on the screen of the frame under way; false: behind the camera */
void render_reach(float all, float mirrored, float small);      /* metres; 370, 115, 105 in the game */

void fx_smoke(float x, float y, float z, float vx, float vy, float vz, float size, float life, color_t c);
void fx_skid(int wheel, float x, float y, float z, float dx, float dz, float strength);   /* wheel 0/1; strength 0 lifts the pen */
void fx_step(float dt);

/* holograms: a column of light with an icon (a place to stop), a gate across the road, arrows at a turn, a tag over a car, a fence across a closed road,
   a small thing to pick up (half: how far gone it is, 0 to 1), a dome to hide in (half: its radius; left: it is bright) */
enum { HOLO_PLACE, HOLO_GATE, HOLO_ARROWS, HOLO_TAG, HOLO_FENCE, HOLO_FIND, HOLO_CONE, HOLO_DOME };
enum { ICON_FLAGS, ICON_WRENCH, ICON_CHEVRON, ICON_CHEQUERS, ICON_LOOP, ICON_TREE, ICON_SLIDE, ICON_DUEL, ICON_CAR, ICON_BRUSH, ICON_SPEAKER, ICON_WING, ICON_GAUGE, ICON_CASH, ICON_TIP, ICON_HOME, ICON_CROWN, ICON_DONE, ICON_DEAL, ICON_TROPHY, ICON_CONE, ICON_BAND, ICON_STAR, ICON_CRASH, ICON_WEAVE, ICON_RIM, ICON_LAMP, ICON_HOP };      /* four to a picture: icons, icons2 to icons7 */
typedef struct { int kind, icon; float x, z, h, half; bool left; uint8_t r, g, b; float y; bool low; } holo_t;      /* arrows: pointing left; y: how high it stands when that is not on the ground, as on a bridge; low: it stands under a ceiling */
/* the pit crew: a pose of crew.h (0 kneels with a wheel gun, 1 pours fuel, 2 holds up a sign, 3 carries a wheel), where, facing which way, how far it leans, and whose colours it wears, 0 to 3 */
typedef struct { float x, y, z, h, lean; uint8_t pose, team; } person_t;
void render_crew(const person_t *p, int n);     /* what the next frames show; the array must stay put */
extern const color_t TEAM_COLOR[4];

void render_holos(const holo_t *h, int n);      /* what the next frames show; the array must stay put */

typedef struct { int chunks, meshes, reflected, sprites; float wait_ms, detail; } rstats_t;
extern rstats_t rstats;
#endif
