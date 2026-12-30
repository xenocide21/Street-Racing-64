#!/usr/bin/env python3
"""Compares the ground that is drawn with the one the vehicles stand on: where the first is higher, wheels sink into it; where it is lower, they float.
  tools/check_floor.py [city track hills highway airport derby rally drift] [-s metres between the points]
Needs numpy and gcc. Lists by material the 16 m squares where they differ by more than 5 cm, the worst first."""
import argparse, os, subprocess, sys, tempfile
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from check_world import load
from mesh import MATS
C = r'''
#define main other_main
#include "%s/check_stuck.c"
#undef main
int main(int n, char **v) { load(v[1], v[2]); float q[3]; while (fread(q, 4, 3, stdin) == 3) { float nx, nz, d; ground_t g = city_surface(q[0], q[1], q[2]); float o[2] = { g.y - grass_below(q[0], q[2]), city_collide(q[0], g.y, q[2], .3f, &nx, &nz, &d) }; fwrite(o, 4, 2, stdout); } return 0; }
'''
def surface(name, P):
    with tempfile.TemporaryDirectory() as d:
        open(d + "/a.c", "w").write(C % HERE); s = HERE + "/../src"
        subprocess.run(["gcc", "-O2", "-w", f"-I{HERE}/pc", f"-I{s}", f"-I{HERE}", d + "/a.c", s + "/streets.c", s + "/roads.c", s + "/car.c", "-lm", "-o", d + "/a"], check=True)
        out = subprocess.run([d + "/a", HERE + "/../assets/data", name], input=P.astype("<f4").tobytes(), stdout=subprocess.PIPE, check=True).stdout
    return np.frombuffer(out, "<f4").reshape(-1, 2)

def main():
    ap = argparse.ArgumentParser(); ap.add_argument("areas", nargs="*"); ap.add_argument("-s", type=float, default=1.0); a = ap.parse_args()
    for name in a.areas or ["city", "track", "hills", "highway", "airport", "derby", "rally", "drift"]:
        T, M = load(name)[:2]; T, M = np.array(T), np.array(M); N = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); L = np.linalg.norm(N, axis=1); ok = N[:, 1] > .8 * np.maximum(L, 1e-9); T, M = T[ok], M[ok]; xs, ys, zs, ms = [], [], [], []
        for t, m in zip(T, M):          # the points of a grid over the map that lie in each piece of ground
            lo, hi = np.ceil(t[:, [0, 2]].min(0) / a.s), np.floor(t[:, [0, 2]].max(0) / a.s)
            if (hi < lo).any(): continue
            X, Z = np.meshgrid(np.arange(lo[0], hi[0] + 1) * a.s, np.arange(lo[1], hi[1] + 1) * a.s); X, Z = X.ravel(), Z.ravel(); (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = t
            d = (z1 - z2) * (x0 - x2) + (x2 - x1) * (z0 - z2)
            if abs(d) < 1e-6: continue
            u = ((z1 - z2) * (X - x2) + (x2 - x1) * (Z - z2)) / d; v = ((z2 - z0) * (X - x2) + (x0 - x2) * (Z - z2)) / d; k = (u >= 0) & (v >= 0) & (u + v <= 1); xs.append(X[k]); zs.append(Z[k]); ys.append((u * y0 + v * y1 + (1 - u - v) * y2)[k]); ms.append(np.full(k.sum(), m))
        x, y, z, m = map(np.concatenate, (xs, ys, zs, ms)); S = surface(name, np.stack([x, y + .4, z], 1)); off = y - S[:, 0]; free = (S[:, 1] == 0) & (np.abs(off) < .6)
        o = np.lexsort((-y, z, x)); hid = np.zeros(len(x), bool); same = (x[o][1:] == x[o][:-1]) & (z[o][1:] == z[o][:-1]) & (y[o][:-1] - y[o][1:] < .6); hid[o[1:][same]] = True        # under another floor
        free &= ~hid; print(f"{name}: {free.sum()} points; {100 * (off[free] > .05).mean():.2f} % sink more than 5 cm, {100 * (off[free] < -.05).mean():.2f} % float")
        for mat in np.unique(m):
            k = free & (m == mat)
            if not k.any() or (np.abs(off[k]) > .05).mean() < .002: continue
            q = k & (np.abs(off) > .05); sq = {}
            for X, Z, d in zip(x[q], z[q], off[q]): sq.setdefault((int(X // 16) * 16, int(Z // 16) * 16), []).append(d)
            w = sorted(sq.items(), key=lambda e: -len(e[1]) * np.mean(np.abs(e[1])))[:6]; print(f"  {MATS[mat]:9} {100 * (off[k] > .05).mean():6.2f} % sink, {100 * (off[k] < -.05).mean():6.2f} % float, {off[k].min():.2f} to {off[k].max():.2f} m; " + ", ".join(f"({p[0]},{p[1]}) {np.mean(v):+.2f} x{len(v)}" for p, v in w))
if __name__ == "__main__": main()
