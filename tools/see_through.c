/* The rays of tools/check_world.py. Reads triangles (9 floats, then flags as an int: 1 is drawn from both sides) and eyes (3 floats), sends rays
   from every eye and writes what one can see through: per find eye, direction, triangle (-1: nothing below the horizon), how far, and how much
   further the next thing is. With two more arguments it says for tools/world.py which chunks (flags >> 1) can be seen
   from which square: the eyes have a fourth number, the square, and the arguments are how many squares and how many chunks. Plain C: gcc -O3 -march=native -fopenmp */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { float v[9]; int flags; } tri_t;
typedef struct { float lo[3], hi[3]; int from, n, right; } node_t;
static tri_t *T; static int nt, *ord, nn; static node_t *N; static float (*mid)[3]; static int axis;
static int by(const void *a, const void *b) { float d = mid[*(int *)a][axis] - mid[*(int *)b][axis]; return d < 0 ? -1 : d > 0; }
static int build(int from, int n)
{
    int me = nn++; node_t b = { { 1e9, 1e9, 1e9 }, { -1e9, -1e9, -1e9 }, from, n, 0 }; float lo[3] = { 1e9, 1e9, 1e9 }, hi[3] = { -1e9, -1e9, -1e9 };
    for (int i = from; i < from + n; i++) for (int a = 0; a < 3; a++) { for (int k = 0; k < 3; k++) { float x = T[ord[i]].v[k * 3 + a]; b.lo[a] = fminf(b.lo[a], x); b.hi[a] = fmaxf(b.hi[a], x); } lo[a] = fminf(lo[a], mid[ord[i]][a]); hi[a] = fmaxf(hi[a], mid[ord[i]][a]); }
    if (n > 4) { axis = 0; for (int a = 1; a < 3; a++) if (hi[a] - lo[a] > hi[axis] - lo[axis]) axis = a; qsort(ord + from, n, sizeof *ord, by); b.n = 0; build(from, n / 2); b.right = build(from + n / 2, n - n / 2); }
    N[me] = b; return me;
}
/* the nearest that is further than from; front: only what is drawn when seen from here */
static int cast(const float *o, const float *d, float from, float to, int front, float *at)
{
    int st[64], sp = 0, hit = -1; st[sp++] = 0; const float inv[3] = { 1 / d[0], 1 / d[1], 1 / d[2] };
    while (sp) {
        const node_t *b = &N[st[--sp]]; float a = from, z = to;
        for (int k = 0; k < 3; k++) { float p = (b->lo[k] - .001f - o[k]) * inv[k], q = (b->hi[k] + .001f - o[k]) * inv[k]; a = fmaxf(a, fminf(p, q)); z = fminf(z, fmaxf(p, q)); }
        if (a > z) continue;
        if (!b->n) { st[sp++] = b - N + 1; st[sp++] = b->right; continue; }
        for (int i = b->from; i < b->from + b->n; i++) {
            const tri_t *t = &T[ord[i]]; const float *A = t->v, e[3] = { A[3] - A[0], A[4] - A[1], A[5] - A[2] }, f[3] = { A[6] - A[0], A[7] - A[1], A[8] - A[2] };
            const float p[3] = { d[1] * f[2] - d[2] * f[1], d[2] * f[0] - d[0] * f[2], d[0] * f[1] - d[1] * f[0] }, det = e[0] * p[0] + e[1] * p[1] + e[2] * p[2];
            if (fabsf(det) < 1e-9f || (front && det < 0 && !(t->flags & 1))) continue;
            const float r = 1 / det, s[3] = { o[0] - A[0], o[1] - A[1], o[2] - A[2] }, u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * r; if (u < -1e-5f || u > 1.00001f) continue;
            const float q[3] = { s[1] * e[2] - s[2] * e[1], s[2] * e[0] - s[0] * e[2], s[0] * e[1] - s[1] * e[0] }, v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) * r; if (v < -1e-5f || u + v > 1.00001f) continue;
            const float w = (f[0] * q[0] + f[1] * q[1] + f[2] * q[2]) * r; if (w > from && w < to) { to = w; hit = ord[i] * 2 + (det < 0); }
        }
    }
    *at = to; return hit;
}
/* somewhere the camera can be: neither inside of anything nor under the ground */
static int outside(const float *e)
{
    float t; const float down[3] = { 1e-4f, -1, 2e-4f }, up[3] = { 1e-4f, 1, 2e-4f }; const int a = cast(e, down, 0, 420, 0, &t), b = cast(e, up, 0, 420, 0, &t);
    return a >= 0 && (!(a & 1) || T[a >> 1].flags & 1) && (b < 0 || !(b & 1) || T[b >> 1].flags & 1);
}
static int squares(char **v)
{
    FILE *f = fopen(v[2], "rb"); struct { float at[3]; int to; } *E; fseek(f, 0, SEEK_END); const int ne = ftell(f) / 16, rays = atoi(v[4]), nc = atoi(v[6]); rewind(f); E = malloc((size_t)ne * 16); if (fread(E, 16, ne, f) != (size_t)ne) return 1; fclose(f);
    const size_t size = (size_t)atoi(v[5]) * nc; unsigned char *seen = calloc(size, 1);
    #pragma omp parallel for schedule(dynamic, 8)
    for (int e = 0; e < ne; e++) if (outside(E[e].at)) for (int r = 0; r < rays; r++) {
        unsigned h = (e * 7919u + r) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        const float a = 6.2831853f * (r + (h & 1023) / 1024.f) / rays, j = ((h >> 10) & 4095) / 4096.f * 2 - 1, p = j * fabsf(j) * (j < 0 ? .95f : .8f), d[3] = { sinf(a) * cosf(p), sinf(p) + 1e-6f, cosf(a) * cosf(p) };
        float t; const int k = cast(E[e].at, d, .02f, 460, 1, &t); if (k >= 0) seen[(size_t)E[e].to * nc + (T[k >> 1].flags >> 1)] = 1;
    }
    f = fopen(v[3], "wb"); fwrite(seen, 1, size, f); fclose(f); return 0;
}
int main(int c, char **v)
{
    FILE *f = fopen(v[1], "rb"); fseek(f, 0, SEEK_END); nt = ftell(f) / sizeof *T; rewind(f); T = malloc(nt * sizeof *T); if (fread(T, sizeof *T, nt, f) != (size_t)nt) return 1; fclose(f);
    mid = malloc((size_t)nt * 12); ord = malloc((size_t)nt * 4); N = malloc(((size_t)nt * 2 + 1) * sizeof *N);
    for (int i = 0; i < nt; i++) { ord[i] = i; for (int a = 0; a < 3; a++) mid[i][a] = (T[i].v[a] + T[i].v[a + 3] + T[i].v[a + 6]) / 3; } build(0, nt);
    if (c > 6) return squares(v);
    f = fopen(v[2], "rb"); fseek(f, 0, SEEK_END); int ne = ftell(f) / 12; rewind(f); float (*E)[3] = malloc(ne * 12); if (fread(E, 12, ne, f) != (size_t)ne) return 1; fclose(f);
    const int rays = atoi(v[4]); float low = 1e9; for (int i = 0; i < nt; i++) for (int k = 1; k < 9; k += 3) low = fminf(low, T[i].v[k]);
    FILE *o = fopen(v[3], "wb");
    #pragma omp parallel for schedule(dynamic, 16)
    for (int e = 0; e < ne; e++) for (int r = 0; r < rays; r++) {
        unsigned h = (e * 7919u + r) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;       /* evenly round, from 30 degrees down to 45 up, most near level */
        const float a = 6.2831853f * (r + (h & 1023) / 1024.f) / rays, j = ((h >> 10) & 4095) / 4096.f * 2 - 1, p = j * fabsf(j) * (j < 0 ? .52f : .78f), d[3] = { sinf(a) * cosf(p), sinf(p), cosf(a) * cosf(p) };
        float t, n; int k = cast(E[e], d, .05f, 420, 0, &t); int tri = k >> 1;
        if (k >= 0) { if (!(k & 1) || (T[tri].flags & 1)) continue; if (cast(E[e], d, t - .02f, 420, 1, &n) >= 0 && n < t + .3f) continue; if (n >= 420) n = 999; }
        else { if (E[e][1] + 380 * d[1] > low - 1) continue; tri = -1; t = 0; n = 999; }
        const float out[9] = { E[e][0], E[e][1], E[e][2], d[0], d[1], d[2], tri, t, n - t };
        #pragma omp critical
        fwrite(out, 4, 9, o);
    }
    fclose(o); return 0;
}
