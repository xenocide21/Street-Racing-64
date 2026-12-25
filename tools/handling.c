/* Drives the handling model on a PC and prints what each tune can do.
 *   cc -O2 -Isrc tools/handling.c src/car.c -lm -o /tmp/handling && /tmp/handling */
#include <stdio.h>
#include <math.h>
#include "car.h"
#define DT (1.0f / 120)
#define DEG 57.29578f
static bool wall(float x, float y, float z, float r, float *nx, float *nz, float *d) { if (x + r > 8) { *nx = -1; *nz = 0; *d = x + r - 8; return true; } return false; }
int main(void)
{
    for (int k = 0; k < NUM_TUNES; k++) {
        const carspec_t *s = &CAR_TUNES[k]; car_t c; carinput_t in = { .throttle = 1 }; float t = 0, t60 = 0, t100 = 0, q = 0;
        car_reset(&c, 0, 0, 0);
        for (; t < 60; t += DT) { car_step(&c, s, &in, 1, NULL, NULL, DT); if (!t60 && c.speed > 16.67f) t60 = t; if (!t100 && c.speed > 27.8f) t100 = t; if (!q && c.z > 402) q = t; }
        printf("%-7s 0-60 %.1fs  0-100 %.1fs  400m %.1fs  top %.0f km/h", s->name, t60, t100, q, c.speed * 3.6f);
        car_reset(&c, 0, 0, 0); c.vz = c.speed = 27.8f; c.gear = 3; in = (carinput_t){ .brake = 1 }; for (t = 0; c.speed > 1 && t < 20; t += DT) car_step(&c, s, &in, 1, NULL, NULL, DT);
        printf("  100-0 in %.0fm", c.z);
        for (int v = 10; v <= 40; v += 15) {       /* steady full-lock corner */
            car_reset(&c, 0, 0, 0); c.vz = v; c.gear = 3; float mr = 0, mb = 0;
            for (t = 0; t < 4; t += DT) { in = (carinput_t){ .steer = 1, .throttle = c.speed < v ? .6f : 0 }; car_step(&c, s, &in, 1, NULL, NULL, DT); if (t > 2) { mr += c.r * DT / 2; mb = fmaxf(mb, fabsf(c.beta)); } }
            printf("  %dm/s: r=%.0fm b=%.0f", v, c.speed / mr, mb * DEG);
        }
        printf("\n        drift: handbrake flick at 80 km/h, then hold full throttle:");
        car_reset(&c, 0, 0, 0); c.vz = 22; c.gear = 3;
        for (t = 0; t < 5; t += DT) {
            in = (carinput_t){ .steer = t < 3 ? 1 : 0, .throttle = t > .45f, .handbrake = t < .45f }; car_step(&c, s, &in, 1, NULL, NULL, DT);
            if (fmodf(t, .5f) < DT) printf(" %.0f/%.0f", c.beta * DEG, c.speed * 3.6f);
        }
        printf("  (angle/km/h; stick released at 3 s)\n        lane change at 110:");
        car_reset(&c, 0, 0, 0); c.vz = 30; c.gear = 4; float mb = 0;
        for (t = 0; t < 4; t += DT) { in = (carinput_t){ .steer = t < .4f ? 1 : t < .8f ? -1 : 0, .throttle = .7f }; car_step(&c, s, &in, 1, NULL, NULL, DT); mb = fmaxf(mb, fabsf(c.beta)); }
        printf(" moved %.1fm, worst slide %.0f, end slide %.1f yaw %.2f", c.x, mb * DEG, c.beta * DEG, c.r);
        car_reset(&c, 0, 0, .35f); c.vx = 27 * sinf(.35f); c.vz = 27 * cosf(.35f); c.gear = 4; in = (carinput_t){ .throttle = 1 };
        for (t = 0; t < 2.5f; t += DT) car_step(&c, s, &in, 1, NULL, wall, DT);
        printf(" | wall at 20 deg, 97 km/h: leaves at %.0f km/h, nose %.0f deg\n", c.speed * 3.6f, c.h * DEG);
    }
}
