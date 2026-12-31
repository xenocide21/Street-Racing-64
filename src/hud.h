#ifndef SR_HUD_H
#define SR_HUD_H
#include <libdragon.h>
#include "car.h"
#define VERSION "0.26.1"        /* the newest entry in CHANGELOG.md */
void hud_init(void);
void hud_frame(void);          /* once a frame, before any text */
void hud_photo(float t, bool hydro, bool dpad);        /* photo mode: nothing but how to use it, for the first seconds */
typedef struct { bool paused, perf; float fps, cpu_ms, gpu_ms, frame_ms; const char *note; float note_t; } hudinfo_t;
void hud_draw(const car_t *c, const carspec_t *s, const hudinfo_t *i);

/* shared with src/ui.c */
enum { F_SMALL = 1, F_BIG, F_HEAD };
enum { S_WHITE, S_BLUE, S_DIM, S_GOLD, S_RED, S_GREEN };
void hud_forget(void);         /* at a change of scene: gives back texts and pictures that can be made again */
void hud_make_room(void);      /* before a picture is begun: if one of the last found none */
bool hud_room(int bytes);      /* is there so much memory in one piece? if not, room is made before the next picture */
void hud_text(int font, int style, int align, float x, float y, const char *s);
void hud_box(float x0, float y0, float x1, float y1, color_t c);       /* needs hud_flat */
void hud_flat(void);
extern sprite_t *hud_map;

/* for the opening film */
void hud_gauge(bool boost, float x, float y, float value, float red);
void hud_headlights(float p);
#endif
