#!/usr/bin/env python3
"""Looks for see-through walls, floors and gaps in the areas, as tools/check_car.py does for the vehicles. From thousands of points on
the roads it looks round and lists the surfaces that are seen from behind (the game does not draw those) and holes in the ground.
  tools/check_world.py [city track hills highway airport drift rally hall] [-n eyes] [-r rays]
Needs numpy and gcc. Finds are grouped by material and by the 16 m square they are in, the most often seen first."""
import argparse, os, struct, subprocess, sys, tempfile
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from mesh import MATS
BOTH = {"flat", "tree", "pine", "barrier", "stone", "tiles"}; ROADS = {"road4", "road2", "asph", "xwalk", "bays", "hway", "track", "kerb", "apron", "dirt"}


def load(name):
    """triangles in metres, material, chunk; without what only stands in for something from afar"""
    D = open(f"{HERE}/../assets/data/{name}.bin", "rb").read(); H = struct.unpack(">22I", D[:88]); O = struct.unpack(">15I", D[96:156]); T, M, C = [], [], []
    last = H[1] - {"highway": 1, "airport": 2}.get(name, 0)         # downtown in the distance, and the airliner
    for c in range(last):
        q = D[O[0] + c * 60:]; ox, _, oz = struct.unpack(">3f", q[:12]); m0, mn = struct.unpack(">HH", q[52:56])
        for k in range(m0, m0 + mn):
            mat, det, bn, bh, bl = struct.unpack(">BBHHH", D[O[1] + k * 8:O[1] + k * 8 + 8])
            if det == 2: continue
            for b in range(bh << 16 | bl, (bh << 16 | bl) + bn):
                v, i, n, x = struct.unpack(">IIHH", D[O[2] + b * 12:O[2] + b * 12 + 12]); V = np.frombuffer(D, ">i2", n // 2 * 16, O[3] + v * 32).reshape(-1, 16)
                P = np.stack([V[:, :3], V[:, 4:7]], 1).reshape(-1, 3) / 16 + (ox, 0, oz); s = np.frombuffer(D, ">u2", x, O[4] + i * 2); at = 0
                for e in range(x):
                    if s[e] & 0x8000: at = e
                    if e - at >= 2: a, b_, c_ = s[e - 2:e + 1] & 0x7fff; a, b_ = (a, b_) if (e - at) % 2 == 0 else (b_, a); T.append(P[[a, b_, c_]]); M.append(mat); C.append(c)
    R = np.frombuffer(D, ">f4", H[10] * 4, O[7]).reshape(-1, 4).astype(float)                  # where one cannot be: x0, z0, x1, z1
    W = np.frombuffer(D, ">i1", H[20] * H[21], O[14]).reshape(H[21], H[20]) / 4 if H[20] else None; at = struct.unpack(">2f", D[88:96])
    if name == "drift":          # its areas are fenced off by round walls: only where the races come by
        import drift_plan as d; way = np.concatenate([np.column_stack([L, d.walk(L, k)]) for L, k, _ in d.routes().values()])
        return np.array(T), np.array(M), np.array(C), lambda x, z, y: d.room(x, z, y) < .8 or (((way - (x, z, y)) / (1, 1, .3)) ** 2).sum(1).min() > 36
    def outside(x, z, y):
        if ((x > R[:, 0] - .3) & (x < R[:, 2] + .3) & (z > R[:, 1] - .3) & (z < R[:, 3] + .3)).any(): return True
        if W is None: return False
        u, v = np.clip((x - at[0]) / 4, 0, H[20] - 1.01), np.clip((z - at[1]) / 4, 0, H[21] - 1.01); i, j = int(u), int(v); u -= i; v -= j
        return (W[j, i] * (1 - u) + W[j, i + 1] * u) * (1 - v) + (W[j + 1, i] * (1 - u) + W[j + 1, i + 1] * u) * v < .8
    return np.array(T), np.array(M), np.array(C), outside


def check(name, eyes, rays, tool, tmp):
    T, M, C, outside = load(name); n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); area = np.linalg.norm(n, axis=1) / 2; rng = np.random.default_rng(1)
    both = np.isin(M, [MATS.index(m) for m in BOTH]); rec = np.zeros(len(T), [("v", "<f4", 9), ("f", "<i4")]); rec["v"] = T.reshape(-1, 9); rec["f"] = both; rec.tofile(tmp + "/t")
    road = np.isin(M, [MATS.index(m) for m in ROADS]) & (n[:, 1] > area); w = area * road; w = np.minimum(w, 60); many = eyes * 3; k = rng.choice(len(T), many, p=w / w.sum()); u = rng.random((many, 2)); u = np.where(u.sum(1, keepdims=True) > 1, 1 - u, u)
    E = T[k, 0] + (T[k, 1] - T[k, 0]) * u[:, :1] + (T[k, 2] - T[k, 0]) * u[:, 1:]; E = E[[not outside(e[0], e[2], e[1]) for e in E]][:eyes]; eyes = len(E); E[:, 1] += rng.choice([1.1, 2.2, 3.0], eyes); E.astype("<f4").tofile(tmp + "/e")
    subprocess.run([tool, tmp + "/t", tmp + "/e", tmp + "/o", str(rays)], check=True); F = np.fromfile(tmp + "/o", "<f4").reshape(-1, 9); groups = {}
    for f in F:
        t = int(f[6]); p = f[:3] + f[3:6] * (f[7] if t >= 0 else min(60, f[1] / max(1e-3, -f[4]))); key = (MATS[M[t]] if t >= 0 else "HOLE", int(p[0] // 16), int(p[2] // 16)); g = groups.setdefault(key, []); g.append((f, p, t))
    print(f"{name}: {len(T)} triangles, {eyes * rays} rays, {100 * len(F) / eyes / rays:.3f} percent see through something, {len(groups)} places")
    out = []
    for key, g in sorted(groups.items(), key=lambda q: -len(q[1])):
        near = min(g, key=lambda q: q[0][7] if q[2] >= 0 else 0); f, p, t = near; N = n[t] / (2 * area[t]) if t >= 0 else (0, 0, 0)
        out.append((len(g), key[0], p, N, f[:3], f[8])); 
    return out


if __name__ == "__main__":
    a = argparse.ArgumentParser(); a.add_argument("areas", nargs="*", default=["city", "track", "hills", "highway", "airport", "rally", "hall"]); a.add_argument("-n", type=int, default=12000); a.add_argument("-r", type=int, default=300); a.add_argument("-l", type=int, default=25); a = a.parse_args()
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(["gcc", "-O3", "-march=native", "-ffast-math", "-fopenmp", "-o", d + "/rays", HERE + "/see_through.c", "-lm"], check=True)
        for area in a.areas or ["city"]:
            for c, m, p, N, e, more in check(area, a.n, a.r, d + "/rays", d)[:a.l]: print("  %5d %-8s at %7.1f %6.1f %7.1f  faces %5.2f %5.2f %5.2f  seen from %7.1f %6.1f %7.1f, behind it %.0f m" % (c, m, *p, *N, *e, more))
