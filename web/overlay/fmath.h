#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#define FM_EPSILON      1e-4f
#define FM_PI           3.14159265358979f
#define FM_DEG2RAD(deg) ((deg) * (FM_PI / 180.0f))
#define FM_RAD2DEG(rad) ((rad) * (180.0f / FM_PI))
#define BITCAST_F2I(f) ({ int32_t i; float _f = (f); memcpy(&i, &_f, 4); i; })
#define BITCAST_I2F(i) ({ float f;   memcpy(&f, &i, 4); f; })
#define fm_truncf truncf
#define fm_ceilf ceilf
#define fm_floorf floorf
#define fm_fmodf fmodf
#define fm_sinf sinf
#define fm_cosf cosf
#define fm_atan2f atan2f
#define fm_expf expf
static inline void fm_sincosf(float x, float *s, float *c) { *s = sinf(x); *c = cosf(x); }
static inline float fm_lerp(float a, float b, float t) { return a + (b - a) * t; }
static inline float fm_wrapf(float x, float y) { x -= floorf(x / y) * y; return x; }
static inline float fm_wrap_angle(float a) { return fm_wrapf(a, 2 * FM_PI); }
static inline float fm_lerp_angle(float a, float b, float t) { float d = fm_wrap_angle(b - a); if (d > FM_PI) d -= 2 * FM_PI; return a + d * t; }
