#ifndef SR_RENDER_H
#define SR_RENDER_H
#include <libdragon.h>
#include <t3d/t3d.h>
#include "car.h"

enum { MODEL_COUPE, MODEL_COUPE_LO, MODEL_SEDAN, MODEL_VAN, MODEL_WHEEL };

typedef struct {
    int model; float x, y, z, h, pitch, roll, steer, spin_f, spin_r;
    color_t paint; bool brake, nitro, player; float beam;
} drawcar_t;

typedef struct { float x, y, z, tx, ty, tz, fov, roll; } camera_t;

void render_init(void);
/* a frame: the world and the cars, then the caller draws its HUD and calls render_end */
void render_scene(const camera_t *cam, const drawcar_t *cars, int ncars, float time, float blur);
void render_end(void);
float render_gpu_ms(void);      /* graphics time of the newest finished frame */

void fx_smoke(float x, float y, float z, float vx, float vy, float vz, float size, float life, color_t c);
void fx_skid(int wheel, float x, float z, float dx, float dz, float strength, float y);   /* wheel 0/1; strength 0 lifts the pen */
void fx_step(float dt);

typedef struct { int chunks, meshes, reflected, sprites; float wait_ms, detail; } rstats_t;
extern rstats_t rstats;
#endif
