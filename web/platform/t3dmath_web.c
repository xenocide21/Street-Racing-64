/* Tiny3D's own maths, except the three functions that write fixed-point matrices as pairs of big-endian 64-bit words */
#define t3d_mat4_to_fixed     unused_to_fixed
#define t3d_mat4_to_fixed_3x4 unused_to_fixed_3x4
#define t3d_mat4fp_from_srt   unused_from_srt
#include T3DMATH_C
#undef t3d_mat4_to_fixed
#undef t3d_mat4_to_fixed_3x4
#undef t3d_mat4fp_from_srt

void t3d_mat4_to_fixed(T3DMat4FP *o, const T3DMat4 *m)
{
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { const int32_t f = T3D_F32_TO_FIXED(m->m[y][x]); o->m[y].i[x] = f >> 16; o->m[y].f[x] = f; }
}
void t3d_mat4_to_fixed_3x4(T3DMat4FP *o, const T3DMat4 *m)
{
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 3; x++) { const int32_t f = T3D_F32_TO_FIXED(m->m[y][x]); o->m[y].i[x] = f >> 16; o->m[y].f[x] = f; }
        o->m[y].i[3] = y == 3; o->m[y].f[3] = 0;
    }
}
void t3d_mat4fp_from_srt(T3DMat4FP *o, const float s[3], const float q[4], const float t[3]) { T3DMat4 m; t3d_mat4_from_srt(&m, s, q, t); t3d_mat4_to_fixed_3x4(o, &m); }
