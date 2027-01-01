#include <nds.h>
#include <math.h>
#undef sinf
#undef sqrtf
static float wave[1026];
__attribute__((constructor)) static void fill(void) { for (int k = 0; k < 1026; k++) wave[k] = sinf(k * (6.2831853f / 1024)); }
static inline float look(float t)
{
    const int i = (int)t, whole = i >> 8, part = i & 255; const float *w = &wave[whole & 1023]; return part ? w[0] + (w[1] - w[0]) * (part * (1 / 256.0f)) : w[0];
}
float fast_sin(float a) { return look(a * (1024 * 256 / 6.2831853f)); }
float fast_cos(float a) { return look(a * (1024 * 256 / 6.2831853f) + 256 * 256); }
float fast_root(float v)
{
    union { float f; uint32_t u; } q = { v }; if ((int32_t)q.u <= 0x00800000) return 0;
    int e = (int)(q.u >> 23) - 127; uint64_t m = (uint64_t)((q.u & 0x7fffff) | 0x800000) << 23; if (e & 1) { m <<= 1; e--; }       /* m is the number times 2^46, so its root has 23 places */
    REG_SQRTCNT = SQRT_64; REG_SQRT_PARAM = m; while (REG_SQRTCNT & SQRT_BUSY); const uint32_t r = REG_SQRT_RESULT;
    q.u = (uint32_t)((e >> 1) + 127) << 23 | (r & 0x7fffff); return q.f;
}
