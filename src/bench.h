#ifndef SR_BENCH_H
#define SR_BENCH_H
#include "car.h"

/*
 * The built-in benchmark: drives the same seven stretches of the city every time, then the start of a race, the raceway's hairpins and the highway in traffic, and
 * reports the frame rate and how long the processor and the graphics chips needed.
 */
typedef struct { const char *name; float fps, cpu, cpu_max, gpu, gpu_max; } bench_row_t;
#define BENCH_ROWS 10
extern bench_row_t bench_row[BENCH_ROWS];

void bench_start(void);
void bench_stop(void);
int  bench_scene(void);                 /* the scene under way; -1 when not running */
bool bench_race(void);                  /* that scene drives itself: a real race */
bool bench_done(void);                  /* finished, results waiting to be shown */
/* places the car for this frame; true when it has just jumped to a new place */
bool bench_step(car_t *c, carinput_t *in, float dt);
void bench_sample(float fps, float cpu_ms, float gpu_ms);
#endif
