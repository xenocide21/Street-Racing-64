#ifndef SR_HUD_H
#define SR_HUD_H
#include "car.h"
void hud_init(void);
typedef struct { bool paused, perf; float fps, cpu_ms, gpu_ms, frame_ms; const char *note; float note_t; } hudinfo_t;
void hud_draw(const car_t *c, const carspec_t *s, const hudinfo_t *i);
#endif
