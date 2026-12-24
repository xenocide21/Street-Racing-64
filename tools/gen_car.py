#!/usr/bin/env python3
"""Models the vehicles by lofting body sections. Writes assets/data/cars.bin.
Metres here, 1/64 m in the file; +z is forward, y up, wheels stand on y = 0."""
import os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh, Packer, MAT

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."); SC = 64
UV = dict(head=(0, 0, 32, 16), tail=(32, 0, 64, 16), grille=(0, 16, 32, 32), plate=(32, 16, 64, 32), wheel=(0, 32, 32, 64),
          dark=(34, 34, 46, 46), grey=(50, 34, 62, 46), amber=(34, 50, 46, 62), white=(50, 50, 62, 62))


class Body:
    """faces per material; paint and glass get smooth normals over shared corners"""
    def __init__(self): self.f = {"paint": [], "window": [], "parts": []}

    def quad(self, mat, a, b, c, d, uv=None, g=0, sym=True):
        self.f[mat].append(([a, b, c, d], uv, g))
        if sym:
            m = lambda p: (-p[0], p[1], p[2]); u = uv and (uv[2], uv[1], uv[0], uv[3])
            self.f[mat].append(([m(b), m(a), m(d), m(c)], u, g))

    def meshes(self):
        out = {}
        for mat, faces in self.f.items():
            if not faces: continue
            acc = {}; key = lambda p, g: (round(p[0], 3), round(p[1], 3), round(p[2], 3), g)
            for q, uv, g in faces:
                P = np.array(q, float); n = np.cross(P[2] - P[0], P[3] - P[1])
                for p in q: acc[key(p, g)] = acc.get(key(p, g), 0) + n
            m = Mesh(); shared, strips = {}, []; vs = []
            def flush():
                nonlocal shared, strips, vs
                if vs: m.add(vs, strips)
                shared, strips, vs = {}, [], []
            for q, uv, g in faces:
                if len(vs) + 4 > 44: flush()
                idx = []
                for k, p in enumerate(q):
                    kk = (key(p, g), uv, k if uv else 0)
                    if kk not in shared:
                        n = acc[key(p, g)]; ao = np.interp(p[1], [.1, .45, .8], [.42, .8, 1]) if mat == "paint" else 1
                        u = (uv[0] if k in (0, 3) else uv[2]) if uv else 0; v = (uv[3] if k in (0, 1) else uv[1]) if uv else 0
                        shared[kk] = len(vs); vs.append([*p, u, v, (int(255 * ao),) * 3 + (255,), n])
                    idx.append(shared[kk])
                strips.append([idx[0], idx[1], idx[3], idx[2]])
            flush(); out[mat] = m
        return out


def car(p, hi):
    """p: the shape; hi: the player's car (round arches, window frames) or a cheaper one"""
    b = Body(); F, Rr, ax = p["front"], p["rear"], p["axles"]; r = .37
    arch = [-.41, -.33, -.17, .17, .33, .41] if hi else [-.40, -.27, .27, .40]
    zs = sorted({F, F - .16, *[ax[0] + a for a in arch], *[ax[1] + a for a in arch], 0.0, Rr + .14, Rr, *([.45, -.45] if hi else [])}, reverse=True)
    I = lambda t, z: float(np.interp(-z, [-q[0] for q in t], [q[1] for q in t]))
    def section(z):
        yb = p["sill"]
        for a in ax:
            if abs(z - a) < .36: yb = .31 + np.sqrt(max(0, r * r - (z - a) ** 2)) * (1 if hi else .95)
        w = I(p["width"], z) / 2; yd = I(p["deck"], z); ym = max(p["sill"] + (yd - p["sill"]) * .52, yb + .04); fl = .025 if any(abs(z - a) < .45 for a in ax) else 0
        return [(w * .965 + fl, yb, z), (w + fl, ym, z), (w * .95, yd - .035, z), (w * .80, yd + .012, z), (0, yd + I(p["crown"], z), z)]
    S = [section(z) for z in zs]
    for s, t in zip(S, S[1:]):              # s is further forward; outside seen from +x: forward is on the right... left = rear
        for k in range(4): b.quad("paint", s[k], t[k], t[k + 1], s[k + 1], g=0 if k < 2 else 1 if k > 2 else 0) if k < 3 else b.quad("paint", s[k], t[k], t[k + 1], s[k + 1], g=0)
    f, e = S[0], S[-1]                      # nose and tail caps
    for k in range(3):
        b.quad("paint", (0, f[k][1], f[k][2]), f[k], f[k + 1], (0, f[k + 1][1], f[k + 1][2]), g=2); b.quad("paint", e[k], (0, e[k][1], e[k][2]), (0, e[k + 1][1], e[k + 1][2]), e[k + 1], g=3)
    # cabin: base front, top front, top rear, base rear
    (z0, y0, w0), (z1, y1, w1), (z2, y2, w2), (z3, y3, w3) = p["cabin"]
    A, B, C, D = (w0, y0, z0), (w1, y1, z1), (w2, y2, z2), (w3, y3, z3); m = lambda q: (-q[0], q[1], q[2])
    lerp = lambda a, c, t: tuple(a[k] + (c[k] - a[k]) * t for k in range(3))
    def pane(q, inset, sym):               # q counter-clockwise; a window inside a painted frame
        cen = tuple(sum(v[k] for v in q) / 4 for k in range(3))
        if not hi: b.quad("window", *q, sym=sym, g=4); return
        i = [lerp(v, cen, inset) for v in q]; b.quad("window", *i, sym=sym, g=4)
        for k in range(4): b.quad("paint", q[k], q[(k + 1) % 4], i[(k + 1) % 4], i[k], sym=sym, g=5 + k)
    pane((m(A), A, B, m(B)), .09, False); pane((D, m(D), m(C), C), .13, False)
    pane((A, D, C, B), .13, True)
    if hi:                                  # B pillar
        t0, t1 = lerp(A, D, .52), lerp(B, C, .62); o = lambda q, dz: (q[0] + .012, q[1], q[2] + dz); b.quad("parts", o(t0, .04), o(t0, -.04), o(t1, -.04), o(t1, .04), UV["dark"])
    rc = lambda q: (0, q[1] + .025, q[2])
    b.quad("paint", B, C, rc(C), rc(B), g=6)
    # lamps, grille, plates
    e_ = .014; fw, fy, fz = S[0][2][0], S[0][3][1], F + e_; L = p["lamp"]
    b.quad("parts", (fw * .40, fy - L[0] - L[1], fz), (fw * 1.0, fy - L[0] - L[1] + .02, fz - .03), (fw * .98, fy - L[0] + .01, fz - .03), (fw * .42, fy - L[0], fz), UV["head"])
    b.quad("parts", (-fw * .5, p["sill"] + .03, fz), (fw * .5, p["sill"] + .03, fz), (fw * .46, p["sill"] + .20, fz), (-fw * .46, p["sill"] + .20, fz), UV["grille"], sym=False)
    rw, ry, rz = S[-1][2][0], S[-1][3][1], Rr - e_
    b.quad("parts", (rw * .99, ry - .24, rz + .02), (rw * .42, ry - .24, rz), (rw * .42, ry - .08, rz), (rw * .99, ry - .08, rz + .02), UV["tail"])
    b.quad("parts", (.24, ry - .27, rz), (-.24, ry - .27, rz), (-.24, ry - .15, rz), (.24, ry - .15, rz), UV["plate"], sym=False)
    b.quad("parts", (rw * .9, p["sill"], rz), (-rw * .9, p["sill"], rz), (-rw * .9, p["sill"] + .13, rz), (rw * .9, p["sill"] + .13, rz), UV["dark"], sym=False)
    for a in ax: b.quad("parts", (.50, .12, a + .42), (.50, .12, a - .42), (.50, .72, a - .42), (.50, .72, a + .42), UV["dark"])         # wheel wells
    b.quad("parts", (-.8, p["sill"] + .01, F - .1), (-.8, p["sill"] + .01, Rr + .1), (.8, p["sill"] + .01, Rr + .1), (.8, p["sill"] + .01, F - .1), UV["dark"], sym=False)
    if hi:
        for sx in (.30, .40): b.quad("parts", (sx + .06, .19, rz - .03), (sx - .03, .19, rz - .03), (sx - .03, .27, rz - .03), (sx + .06, .27, rz - .03), UV["grey"], sym=False)    # exhausts
        def box(x0, x1, y0, y1, z0, z1, mat="paint", sym=True, uv=None):
            P = lambda x, y, z: (x, y, z)
            for q in ((P(x0, y0, z1), P(x1, y0, z1), P(x1, y1, z1), P(x0, y1, z1)), (P(x1, y0, z0), P(x0, y0, z0), P(x0, y1, z0), P(x1, y1, z0)), (P(x1, y0, z1), P(x1, y0, z0), P(x1, y1, z0), P(x1, y1, z1)), (P(x0, y0, z0), P(x0, y0, z1), P(x0, y1, z1), P(x0, y1, z0)), (P(x0, y1, z1), P(x1, y1, z1), P(x1, y1, z0), P(x0, y1, z0))): b.quad(mat, *q, uv, g=20, sym=sym)
        box(w0 + .02, w0 + .20, y0 + .03, y0 + .15, z0 - .42, z0 - .30)                                    # mirrors
        ys = S[-2][4][1]; box(-.66, .66, ys + .17, ys + .20, Rr + .02, Rr + .24, sym=False); box(.46, .49, ys - .03, ys + .17, Rr + .08, Rr + .20)     # wing
    return b.meshes()


COUPE = dict(front=2.18, rear=-2.14, axles=(1.30, -1.24), sill=.17,
    width=[(2.18, 1.42), (2.02, 1.62), (1.7, 1.72), (.6, 1.70), (-.6, 1.71), (-1.2, 1.76), (-1.9, 1.68), (-2.14, 1.54)],
    deck=[(2.18, .58), (2.02, .66), (1.3, .775), (.8, .86), (0, .885), (-1.2, .93), (-2.0, .945), (-2.14, .90)], crown=[(2.18, .01), (1.3, .05), (-2.0, .03)],
    cabin=[(.98, .87, .69), (.16, 1.245, .53), (-.62, 1.23, .52), (-1.52, .955, .64)], lamp=(.05, .15))
SEDAN = dict(front=2.22, rear=-2.28, axles=(1.34, -1.32), sill=.19,
    width=[(2.22, 1.5), (2.06, 1.68), (0, 1.74), (-2.1, 1.70), (-2.28, 1.58)],
    deck=[(2.22, .66), (2.0, .75), (.9, .90), (0, .93), (-1.4, .98), (-2.28, .96)], crown=[(2.2, .02), (-2.2, .03)],
    cabin=[(1.02, .91, .72), (.30, 1.42, .57), (-.92, 1.41, .56), (-1.55, .99, .68)], lamp=(.06, .15))
VAN = dict(front=1.75, rear=-1.75, axles=(1.12, -1.10), sill=.2,
    width=[(1.75, 1.46), (1.6, 1.56), (-1.6, 1.56), (-1.75, 1.5)],
    deck=[(1.75, .92), (1.5, 1.02), (0, 1.05), (-1.75, 1.05)], crown=[(1.75, .02), (-1.75, .02)],
    cabin=[(1.62, 1.0, .72), (1.12, 1.80, .66), (-1.62, 1.82, .67), (-1.74, 1.05, .74)], lamp=(.16, .18))

def wheel():
    m = Mesh(); n = 12; r, w = .31, .20; an = np.linspace(0, 2 * np.pi, n + 1); W = (255, 255, 255, 255); D = (150, 150, 150, 255)
    rows = [[[x, r * np.cos(a), r * np.sin(a), 40, 40, D, (0, np.cos(a), np.sin(a))] for a in an] for x in (0, w)]
    for part in (slice(0, 7), slice(6, 13)): m.grid([rows[1][part], rows[0][part]])
    ring = [[w, r * np.cos(a), r * np.sin(a), 16 + 15.4 * np.sin(a), 48 - 15.4 * np.cos(a), W, (1, 0, 0)] for a in an[:-1]]
    order = [0]; lo, hi = 1, n - 1
    while lo <= hi:
        order.append(lo); lo += 1
        if lo <= hi: order.append(hi); hi -= 1
    m.add(ring, [order]); return {"parts": m}

models = [car(COUPE, True), car(COUPE, False), car(SEDAN, False), car(VAN, False), wheel()]
pk = Packer(); mr, ch = [], []
for M in models:
    P = np.array([v[:3] for m in M.values() for p in m.patches for v in p[0]]); m0, t0 = len(mr), pk.nt
    for mat in ("paint", "window", "parts"):
        if mat in M: b0, bn = pk.mesh(M[mat], (0, 0, 0), SC); mr.append((MAT[mat], 0, b0, bn))
    ch.append((P.min(0), P.max(0), m0, len(mr) - m0)); print("model", len(ch) - 1, pk.nt - t0, "triangles")
sec = [b"".join(struct.pack(">3f3f3fHHHH", 0, 0, 0, *a, *b, m0, mn, 0, 0) for a, b, m0, mn in ch), b"".join(struct.pack(">BBHHH", m, d, bn, b0 >> 16, b0 & 65535) for m, d, b0, bn in mr), pk.batch_bytes(), bytes(pk.verts), pk.idx_bytes()]
head = [0x53523143, len(ch), len(mr), len(pk.batches), len(pk.verts) // 32, len(pk.idx)]; off = (4 * (len(head) + 5) + 15) & ~15; offs = []; body = b""
for s in sec: offs.append(off + len(body)); body += s + bytes(-len(s) % 16)
h = struct.pack(">%dI" % (len(head) + 5), *head, *offs); open(ROOT + "/assets/data/cars.bin", "wb").write(h + bytes(-len(h) % 16) + body); print(len(h + body) // 1024, "KB")
