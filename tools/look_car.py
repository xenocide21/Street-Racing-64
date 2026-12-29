#!/usr/bin/env python3
"""Pictures of the vehicles as the shops dress them, without the game: a quick look at every part on every vehicle.
  tools/look_car.py out.png columns width "vehicle yaw pitch part=style ..." ...
as in  look_car.py /tmp/a.png 2 400 "0 .7 .3 front=2 skirt=2 wing=4" . Needs a C compiler."""
import ctypes, os, subprocess, sys, tempfile
import numpy as np
from PIL import Image
import carfile as F
SRC = r"""
#include <math.h>
/* t: 3 corners of x, y, depth, u, v, r, g, b; tex 64x64 or none; mode 0 plain, 1 painted */
void draw(int n, const float *t, const int *what, const unsigned char *tex, const int *side, int W, int H, float *z, unsigned char *out) {
    for (int k = 0; k < n; k++, t += 24) { const float *a = t, *b = t + 8, *c = t + 16; float A = (b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1]); if (A >= 0) continue;
        int x0 = fmaxf(0, floorf(fminf(a[0], fminf(b[0], c[0])))), x1 = fminf(W-1, ceilf(fmaxf(a[0], fmaxf(b[0], c[0])))), y0 = fmaxf(0, floorf(fminf(a[1], fminf(b[1], c[1])))), y1 = fminf(H-1, ceilf(fmaxf(a[1], fmaxf(b[1], c[1])))), m = what[k] & 15; float lift = (what[k] >> 4) * .008f;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { float p = x + .5f, q = y + .5f, w1 = ((p-a[0])*(c[1]-a[1])-(c[0]-a[0])*(q-a[1]))/A, w2 = ((b[0]-a[0])*(q-a[1])-(p-a[0])*(b[1]-a[1]))/A, w0 = 1-w1-w2; if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            #define I(i) (w0*a[i]+w1*b[i]+w2*c[i])
            float d = 1 / (w0/a[2]+w1/b[2]+w2/c[2]) - lift; if (d >= z[y*W+x]) continue; z[y*W+x] = d; float s[3] = { 255, 255, 255 };
            if (m) { int S = side[m], u = ((int)floorf(I(3)) % S + S) % S, v = ((int)floorf(I(4)) % S + S) % S; for (int i = 0; i < 3; i++) s[i] = tex[(m * 4096 + v * 64 + u) * 3 + i]; }
            for (int i = 0; i < 3; i++) { float v = s[i] * I(5 + i); out[(y*W+x)*3+i] = v > 255 ? 255 : v; } } } }
"""
so = tempfile.mktemp(".so"); open(so + ".c", "w").write(SRC); subprocess.run(["cc", "-O2", "-shared", "-fPIC", "-o", so, so + ".c", "-lm"], check=True); LIB = ctypes.CDLL(so)
TEX = np.zeros((16, 64, 64, 3), np.uint8); SIDE = np.full(16, 64, np.int32); SLOT = {}
for k, n in enumerate(("parts", "lamps", "carbon", "rimsa", "rimsb"), 1): im = np.array(Image.open(F.ROOT + "/assets/gfx/%s.ci4.png" % n).convert("RGB")); TEX[k, :im.shape[0], :im.shape[1]] = im; SIDE[k] = im.shape[0]; SLOT[n] = k

def picture(T, W, yaw, pitch, paint=(.86, .30, .10), carbon=False, S=2, near=5.0, up=.5, fov=2.7):
    H = W * 5 // 8; W, H = W * S, H * S; cy, sy, cp, sp = np.cos(yaw), np.sin(yaw), np.cos(pitch), np.sin(pitch); R = np.array([[cy, 0, -sy], [-sy * sp, cp, -cy * sp], [sy * cp, sp, cy * cp]])
    L = np.array([.35, .8, .5]) / np.linalg.norm([.35, .8, .5]); out = []; what = []
    for (mat, tag), c in T:
        q = []
        for p, n, g, uv in c:
            v = R @ (np.array(p) / 64 - [0, up, 0]); d = near - v[2]; N = F.normal(n); e = R @ N; l = (.38 + .75 * max(0, N @ L)) * g / 255
            if mat == "stripe" or (mat == "paint" and not (carbon and tag & 16)): col = np.array(paint if mat == "paint" and not tag & 32 else (.92, .92, .95)) * l + .30 * max(0, 1 - abs(e[1] - .35) * 3.2) ; uv = (0, 0); tex = 0
            elif mat == "paint": col = np.full(3, l * 1.5); tex = SLOT["carbon"]; uv = [a / 32 for a in uv]
            elif mat == "window": col = np.full(3, .10) + .35 * max(0, 1 - abs(e[1] - .3) * 2.5); tex = 0; uv = (0, 0)
            else: col = np.full(3, max(.65, l) * g / 255); tex = SLOT[mat]; uv = [a / 32 for a in uv]
            q += [W / 2 + v[0] / d * W * fov / 2.6, H * .5 - v[1] / d * W * fov / 2.6, d, *uv, *col]
        out.append(q); what.append(tex | (7 if tag & 32 else 5 if mat in ("parts",) else 0) << 4)
    t = np.array(out, np.float32); w = np.array(what, np.int32); z = np.full((H, W), 1e9, np.float32); im = np.zeros((H, W, 3), np.uint8); im[:] = (70, 74, 92); P = lambda a: a.ctypes.data_as(ctypes.c_void_p)
    LIB.draw(len(t), P(t), P(w), P(TEX), P(SIDE), W, H, P(z), P(im)); return Image.fromarray(im).resize((W // S, H // S), Image.BOX)

if __name__ == "__main__":
    out, cols, W = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); shots = []
    for s in sys.argv[4:]:
        v, yaw, pitch, *more = s.split(); kw = {a: int(b) for a, b in (m.split("=") for m in more)}; carbon = kw.pop("carbon", 0); far = bool(kw.pop("far", 0)); shots.append(picture(F.dressed(int(v), far=far, **kw), W, float(yaw), float(pitch), carbon=carbon))
    w, h = shots[0].size; S = Image.new("RGB", (w * cols, h * ((len(shots) + cols - 1) // cols)))
    for k, i in enumerate(shots): S.paste(i, (k % cols * w, k // cols * h))
    S.save(out)
