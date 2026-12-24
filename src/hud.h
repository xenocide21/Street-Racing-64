#ifndef SR_HUD_H
#define SR_HUD_H
#include <libdragon.h>
#include "car.h"
void hud_init(void);
typedef struct { bool paused, perf; float fps, cpu_ms, gpu_ms, frame_ms; const char *note; float note_t; } hudinfo_t;
void hud_draw(const car_t *c, const carspec_t *s, const hudinfo_t *i);

/* shared with src/ui.c */
enum { F_SMALL = 1, F_BIG, F_HEAD };
enum { S_WHITE, S_BLUE, S_DIM, S_GOLD, S_RED, S_GREEN };
void hud_text(int font, int style, int align, float x, float y, const char *s);
void hud_box(float x0, float y0, float x1, float y1, color_t c);       /* needs hud_flat */
void hud_flat(void);
extern sprite_t *hud_map;
#endif
