#!/usr/bin/env python3
"""Builds the raceway: one track with switchable sections (tools/world.py packs it). Writes assets/data/track.bin,
assets/gfx/trackmap.ia8.png and src/track_line.h, the centre line of every section. Metres; x is east, z is south, y is up.
src/track.c strings the sections together into layouts."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
import world

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(77)
X0, X1, Z0, Z1 = -472.0, 472.0, -336.0, 336.0
HW, WALL = 7.0, 18.0                    # half the road's width; from the centre line to the wall

# ---------------------------------------------------------------- the ground
def smooth(a, b, v): t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
# hills and dips: x, z, height, and how wide each way
BUMPS = [(-40, -225, 21, 120, 85), (335, -150, 15, 75, 80), (225, -95, -5, 45, 60), (-60, 85, 7, 70, 38), (-265, -45, 9, 60, 38), (-175, -60, 5, 60, 70), (395, 60, 5, 60, 60)]
def height(x, z):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); h = np.zeros(x.shape)
    for cx, cz, a, sx, sz in BUMPS: h = h + a * np.exp(-((x - cx) / sx) ** 2 - ((z - cz) / sz) ** 2)
    k = smooth(20, 62, np.hypot(x - 110, z + 20)); h = h * k + 3.5 * (1 - k)          # the roundabout is level
    return h * (1 - smooth(140, 188, z)) * smooth(X0, X0 + 50, x) * (1 - smooth(X1 - 50, X1, x)) * smooth(Z0, Z0 + 50, z)

# ---------------------------------------------------------------- the sections
def unit(a): return np.array([np.sin(np.radians(a)), np.cos(np.radians(a))])       # a compass for headings: 0 is +z, 90 is +x
def curve(pts, h0, h1, step=1.0):
    """a smooth line through the points, leaving with heading h0 and arriving with h1 (degrees)"""
    P = np.array(pts, float); n = len(P); d = np.linalg.norm(np.diff(P, axis=0), axis=1); T = np.zeros_like(P); T[0], T[-1] = unit(h0), unit(h1)
    for k in range(1, n - 1): v = (P[k] - P[k - 1]) / d[k - 1] ** 2 + (P[k + 1] - P[k]) / d[k] ** 2; T[k] = v / np.linalg.norm(v)
    out = []
    for k in range(n - 1):
        t = np.linspace(0, 1, max(2, int(d[k])) + 1)[:-1, None]; m = d[k] * 1.0; a, b = P[k], P[k + 1]
        out.append((2 * t**3 - 3 * t**2 + 1) * a + (t**3 - 2 * t**2 + t) * m * T[k] + (-2 * t**3 + 3 * t**2) * b + (t**3 - t**2) * m * T[k + 1])
    L = np.concatenate(out + [P[-1:]]); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]); u = np.linspace(0, s[-1], int(round(s[-1] / step)) + 1)
    return np.stack([np.interp(u, s, L[:, 0]), np.interp(u, s, L[:, 1])], 1)
RC, RR = np.array([110.0, -20.0]), 30.0
def rim(a): return RC + RR * np.array([np.cos(np.radians(a)), -np.sin(np.radians(a))])     # a: anticlockwise from the east, on a map with north up
def rim_heading(a): return np.degrees(np.arctan2(-np.sin(np.radians(a)), -np.cos(np.radians(a))))       # driving anticlockwise
def around(a, b): return np.array([rim(t) for t in np.linspace(a, b, int(np.radians(b - a) * RR) + 1)])
S = {                                                       # name: line
    "straight": curve([(-250, 230), (-80, 230), (90, 230)], 90, 90),
    "fast":     curve([(90, 230), (170, 230), (250, 230)], 90, 90),
    "chicane":  curve([(90, 230), (122, 224), (146, 206), (180, 206), (206, 224), (250, 230)], 90, 90),
    "sweeper":  curve([(250, 230), (325, 205), (372, 140), (372, 60)], 90, 180),
    "short":    curve([(372, 60), (352, 0), (290, -26), (205, -26)], 180, 270),
    "long":     curve([(372, 60), (374, -20), (368, -110), (352, -190), (322, -226), (290, -214), (280, -170), (278, -110), (258, -52), (205, -26)], 180, 270),
    "into":     curve([(205, -26), (165, -26), tuple(rim(45))], 270, rim_heading(45)),
    "round1":   around(45, 60), "round2": around(60, 160), "round3": around(160, 240),
    "north":    curve([tuple(rim(60)), (110, -74), (90, -165), (30, -222), (-30, -205), (-80, -240), (-135, -215), (-195, -235), (-262, -190), (-285, -100)], rim_heading(60), 0),
    "west":     curve([tuple(rim(160)), (62, 0), (-10, -30), (-70, -100), (-108, -112), (-128, -80), (-112, -30), (-134, 6), (-164, -14), (-176, -60), (-200, -92), (-232, -80), (-250, -30), (-280, 30)], rim_heading(160), 0),
    "back":     curve([(-285, -100), (-285, -35), (-280, 30)], 0, 0),
    "south":    curve([tuple(rim(240)), (108, 40), (60, 72), (0, 60), (-60, 96), (-130, 74), (-200, 104), (-262, 100), (-292, 130)], rim_heading(240), 0),
    "down":     curve([(-280, 30), (-284, 80), (-292, 130)], 0, 0),
    "last":     curve([(-292, 130), (-302, 180), (-290, 218), (-250, 230)], 0, 90),
}
NAMES = list(S); ALL = np.concatenate([L[::2] for L in S.values()])
from collections import defaultdict
_G = defaultdict(list)
for k, p in enumerate(ALL): _G[int(p[0] // 40), int(p[1] // 40)].append(k)
def dist(x, z):
    """to the nearest centre line, up to about 60 m"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); out = np.full(x.shape, 60.0); f, a, b = out.ravel(), x.ravel(), z.ravel(); key = np.stack([a // 40, b // 40], 1).astype(int); order = np.lexsort(key.T); cut = np.flatnonzero(np.any(np.diff(key[order], axis=0), axis=1)) + 1
    for ids in np.split(order, cut):
        if not len(ids): continue
        gx, gz = key[ids[0]]; near = [k for i in (-2, -1, 0, 1, 2) for j in (-2, -1, 0, 1, 2) for k in _G.get((gx + i, gz + j), ())]
        if near: P = ALL[near]; f[ids] = np.minimum(60, np.sqrt(((a[ids, None] - P[None, :, 0]) ** 2 + (b[ids, None] - P[None, :, 1]) ** 2).min(1)))
    return f.reshape(x.shape)

# ---------------------------------------------------------------- building
class Chunk:
    def __init__(self, name): self.name = name; self.m = {}; self.glows = []
    def mesh(self, mat, detail=False): return self.m.setdefault((mat, detail), Mesh())
CS = 64.0; squares = {}; lights = []; blocks = []
def at(x, z): k = (int((x - X0) // CS), int((z - Z0) // CS)); return squares.setdefault(k, Chunk("t%d_%d" % k))
W3 = (255, 255, 255)
def V(x, y, z, u=0, v=0, c=(200, 200, 200), lit=1.0): return [float(x), float(y), float(z), u, v, (*c, 255), (0, 1, 0), lit]
def face_up(rows):
    a, b, c = rows[0][0], rows[0][1], rows[1][0]; n = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]); return rows if n > 0 else rows[::-1]
def light(x, y, z, c, p, r): lights.append((x, y, z, *c, p, r))

def normals(L): t = np.gradient(L, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; return np.stack([t[:, 1], -t[:, 0]], 1), t       # to the left of the way it runs
def bend(L): n, t = normals(L); h = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); return np.convolve(np.gradient(h), np.ones(9) / 9, "same")

def road(L):
    n, _ = normals(L); k = np.abs(bend(L)); stops = [0]; e = len(L) - 1
    while stops[-1] < e: s = stops[-1]; stops.append(min(e, s + (3 if k[min(e, s + 3)] > .03 else 5 if k[min(e, s + 4)] > .012 else 8)))
    if len(stops) > 2 and stops[-1] - stops[-2] < 3: del stops[-2]
    s = 0
    while s < len(stops) - 1:                              # in pieces of a few rows, each in the square it is mostly in
        e = min(s + 7, len(stops) - 1); idx = stops[s:e + 1]; m = L[idx[len(idx) // 2]]; ch = at(*m)
        rows = [[V(L[i, 0] + n[i, 0] * o, 0, L[i, 1] + n[i, 1] * o, 0, 0, (196, 198, 206)) for o in np.linspace(HW, -HW, 5)] for i in idx]
        ox, oz = np.floor(m / 6.4) * 6.4                    # 32 texels are 6.4 m, laid out from the map's corner so overlapping roads match
        for r in rows:
            for v in r: v[3], v[4] = (v[0] - ox) * 5, (v[2] - oz) * 5
        ch.mesh("track").grid(face_up(rows))
        for side in (1, -1):                               # kerbs in the bends, a white line elsewhere
            run = []
            for i in idx + [None]:
                ok = i is not None and dist(L[i, 0] + n[i, 0] * side * 7.5, L[i, 1] + n[i, 1] * side * 7.5) > 6.9
                if ok: run.append(i)
                if (not ok or i is None or i == idx[-1]) and run:
                    if len(run) > 1:
                        v0, v1 = (.5, 15) if max(k[run]) > .011 else (17, 31)
                        ch.mesh("kerb").grid(face_up([[V(L[i, 0] + n[i, 0] * side * o, y, L[i, 1] + n[i, 1] * side * o, (i - run[0]) * 8, v, W3, .9) for i in run] for o, y, v in ((7.0, .015, v0), (8.0 if v0 < 1 else 7.5, .05, v1))]))
                    run = []
        s = e
for L in S.values(): road(L)

def clipped(poly, f):
    """the part of a polygon where f > 0"""
    out = []
    for (p, a), (q, b) in zip(zip(poly, f), zip(poly[1:] + poly[:1], f[1:] + f[:1])):
        if a > 0: out.append(p)
        if (a > 0) != (b > 0): t = a / (a - b); out.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
    return out
C = 8.0; EDGE = 6.3
def grass():
    nx, nz = int((X1 - X0) / C), int((Z1 - Z0) / C); gx, gz = X0 + np.arange(nx + 1) * C, Z0 + np.arange(nz + 1) * C; D = dist(*np.meshgrid(gx, gz)) - EDGE; full = np.ones((nz, nx), bool)
    def g(x, z, ox, oz):
        d = float(dist(x, z)); mown = 1 if (np.floor(x / 16) + np.floor(z / 16)) % 2 else .9; c = tuple(int(v * mown) for v in ((74, 128, 78) if d < 30 else (50, 86, 60))); return V(x, -.10, z, (x - ox) * 4, (z - oz) * 4, c)
    for j in range(nz):
        for i in range(nx):
            f = [D[j, i], D[j, i + 1], D[j + 1, i + 1], D[j + 1, i]]
            if min(f) > 0: continue
            full[j, i] = False
            if max(f) <= 0: continue
            sub = 2; p = np.linspace(0, 1, sub + 1)          # a finer look where the edge runs
            for a in range(sub):
                for b in range(sub):
                    q = [(gx[i] + C * p[a], gz[j] + C * p[b]), (gx[i] + C * p[a + 1], gz[j] + C * p[b]), (gx[i] + C * p[a + 1], gz[j] + C * p[b + 1]), (gx[i] + C * p[a], gz[j] + C * p[b + 1])]
                    poly = clipped(q, [float(dist(*c)) - EDGE for c in q])
                    if len(poly) < 3: continue
                    ch = at(gx[i] + 4, gz[j] + 4); ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32; vs = [g(*c, ox, oz) for c in poly]; m = len(vs); order = [0]; lo, hi = 1, m - 1
                    while lo <= hi:
                        order.append(lo); lo += 1
                        if lo <= hi: order.append(hi); hi -= 1
                    A, B, E = (vs[order[k]] for k in range(3)); up = (B[2] - A[2]) * (E[0] - A[0]) - (B[0] - A[0]) * (E[2] - A[2])
                    if up < 0: vs = vs[::-1]
                    ch.mesh("grass").add(vs, [order])
    n = int(CS / C)
    for cj in range(0, nz, n):
        for ci in range(0, nx, n):
            todo = np.zeros((nz, nx), bool); todo[cj:cj + n, ci:ci + n] = full[cj:cj + n, ci:ci + n]; ch = at(X0 + ci * C + 1, Z0 + cj * C + 1)
            for j in range(cj, min(cj + n, nz)):
                i = ci
                while i < min(ci + n, nx):
                    if not todo[j, i]: i += 1; continue
                    e = i
                    while e < min(ci + n, nx) and todo[j, e]: e += 1
                    k = j
                    while k < min(cj + n, nz) and todo[k, i:e].all(): todo[k, i:e] = False; k += 1
                    far = min(D[j:k + 1, i:e + 1].min(), 99) > 45 and (e - i) % 2 == 0 and (k - j) % 2 == 0; st = 2 if far else 1       # coarser where nobody goes
                    ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32
                    ch.mesh("grass").grid([[g(gx[a], gz[b], ox, oz) for a in range(i, e + 1, st)] for b in range(k, j - 1, -st)]); i = e
grass()

def contour(level, step=4.0):
    """the lines where the distance to the road is `level`, with the road on their left"""
    gx, gz = np.arange(X0, X1 + 1, step), np.arange(Z0, Z1 + 1, step); D = dist(*np.meshgrid(gx, gz)) - level; nxt = {}
    def cross(p, q): a, b = D[p], D[q]; t = a / (a - b); return (round(float(gx[p[1]] + (gx[q[1]] - gx[p[1]]) * t), 3), round(float(gz[p[0]] + (gz[q[0]] - gz[p[0]]) * t), 3))
    for j in range(len(gz) - 1):
        for i in range(len(gx) - 1):
            c = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]; s = [D[p] > 0 for p in c]
            if all(s) or not any(s): continue
            ins = [cross(c[k], c[(k + 1) % 4]) for k in range(4) if s[k] and not s[(k + 1) % 4]]; outs = [cross(c[k], c[(k + 1) % 4]) for k in range(4) if not s[k] and s[(k + 1) % 4]]
            if len(ins) == 2: outs = outs if np.hypot(ins[0][0] - outs[0][0], ins[0][1] - outs[0][1]) < np.hypot(ins[0][0] - outs[1][0], ins[0][1] - outs[1][1]) else outs[::-1]
            for a, b in zip(ins, outs): nxt[a] = b
    loops = []
    while nxt:
        a, b = nxt.popitem(); L = [a, b]
        while L[-1] in nxt: L.append(nxt.pop(L[-1]))
        loops.append(np.array(L))
    return loops
def wall(ch, mat, p, q, y0, y1, uv, c=W3, lit=0.0, detail=False, n=1):
    u0, u1, vt, vb = uv; f = lambda t, y, v: V(p[0] + (q[0] - p[0]) * t, y, p[1] + (q[1] - p[1]) * t, u0 + (u1 - u0) * t, v, c, lit); ts = np.linspace(0, 1, n + 1); ch.mesh(mat, detail).grid([[f(t, y0, vb) for t in ts], [f(t, y1, vt) for t in ts]])
SPON = [("spona", 0), ("spona", 16), ("sponb", 0), ("sponb", 16), ("sponc", 0), ("sponc", 16)]
def board(x, z, tx, tz, w, y0, h, k=None):
    """an advert, w wide, facing the road on its left; (tx, tz) is the way along it"""
    mat, v = SPON[rng.integers(6) if k is None else k]; wall(at(x, z), mat, (x - tx * w / 2, z - tz * w / 2), (x + tx * w / 2, z + tz * w / 2), y0, y0 + h, (.5, 63.5, v + .5, v + 15.5))
    n = np.array([-tz, tx]) * .12; back = [np.array(q) - n for q in ((x + tx * w / 2, z + tz * w / 2), (x - tx * w / 2, z - tz * w / 2))]; wall(at(x, z), "flat", *back, y0, y0 + h, (0, 0, 0, 0), (36, 36, 44), 0)
islands = 0
for L in contour(WALL):
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]); 
    if s[-1] < 14: continue
    n = max(4, int(round(s[-1] / 6.4))); u = np.linspace(0, s[-1], n + 1); P = np.stack([np.interp(u, s, L[:, 0]), np.interp(u, s, L[:, 1])], 1); mid = P[1] - P[0]; m = (P[0] + P[1]) / 2; islands += 1
    if dist(m[0] + mid[1] * .4, m[1] - mid[0] * .4) < dist(m[0] - mid[1] * .4, m[1] + mid[0] * .4): P = P[::-1]          # seen from the road, it runs from left to right
    for k in range(0, n, 6):
        e = min(n, k + 6); q = P[k:e + 1]; ch = at(*q[len(q) // 2]); ch.mesh("barrier").grid([[V(x, y, z, (k + i) % 6 * 48 + (288 if i and not (k + i) % 6 else 0), v, (235, 235, 240), .8) for i, (x, z) in enumerate(q)] for y, v in ((-.2, 31), (1.1, 1))])
    for k in range(3, n - 2, 7):
        t = P[k + 1] - P[k]; t /= np.linalg.norm(t); o = np.array([-t[1], t[0]]); o = o if dist(*(P[k] + o * 3)) > dist(*(P[k] - o * 3)) else -o; q = P[k] + o * .5
        if rng.random() < .55 and dist(*q) > 17.6: board(*q, *t, 8, 1.2, 2.0)
print(islands, "walls")

# floodlights behind the walls
def pole(x, z, h, k):
    ch = at(x, z); m = ch.mesh("flat"); c0, c1 = (64, 64, 72), (110, 112, 122)
    for ax, az in ((.16, 0), (0, .16)): m.quad(V(x - ax, -.3, z - az, c=c0, lit=.3), V(x + ax, -.3, z + az, c=c0, lit=.3), V(x + ax, h, z + az, c=c1, lit=.3), V(x - ax, h, z - az, c=c1, lit=.3))
    tx, tz = -k[1] * 1.3, k[0] * 1.3; m.quad(*[V(*p, c=(235, 242, 255), lit=0) for p in ((x - tx, h - .4, z - tz), (x + tx, h - .4, z + tz), (x + tx, h + .7, z + tz), (x - tx, h + .7, z - tz))])
    ch.glows.append((x + k[0] * .3, h + .2, z + k[1] * .3, (214, 228, 255), 5.0, 1)); light(x + k[0] * 9, 9, z + k[1] * 9, (226, 236, 255), 1.75, 19)
poles = []
for L in S.values():
    n, _ = normals(L)
    for i in range(12, len(L) - 6, 10):
        for side in (1, -1):
            p = L[i] + n[i] * side * 19.3
            if dist(*p) < 18.8 or any(np.hypot(*(p - q)) < 40 for q in poles): continue
            poles.append(p); pole(*p, 12.5, -n[i] * side)
print(len(poles), "floodlights")

# the main straight: a stand, the pits, a gantry over the line
def box(x0, z0, x1, z1, h, mat, c, uv, top=(40, 42, 54), y0=0):
    ch = at((x0 + x1) / 2, (z0 + z1) / 2)
    for p, q in (((x0, z1), (x1, z1)), ((x1, z1), (x1, z0)), ((x1, z0), (x0, z0)), ((x0, z0), (x0, z1))): wall(ch, mat, p, q, y0, h, (0, uv(np.hypot(q[0] - p[0], q[1] - p[1])), 0, (h - y0) * 4), c, .5, n=max(1, int(np.hypot(q[0] - p[0], q[1] - p[1]) / 16)))
    ch.mesh("flat").quad(*[V(x, h, z, c=top, lit=.2) for x, z in ((x0, z1), (x1, z1), (x1, z0), (x0, z0))]); blocks.append((x0, z0, x1, z1, h))
for k in range(5):
    x0, x1 = -215 + k * 50, -169 + k * 50; ch = at((x0 + x1) / 2, 262); y, z = 1.6, 251.5
    wall(ch, "conc", (x1, z), (x0, z), -.2, y, (0, 184, 40, 47), (170, 174, 190), .6, n=3)
    for t in range(4):                      # four tiers of people
        ch.mesh("stand").grid([[V(x, y, z, (x1 - x) * 4, 31, W3, .45) for x in np.linspace(x1, x0, 4)], [V(x, y + 2.3, z + 4.4, (x1 - x) * 4, 1, W3, .45) for x in np.linspace(x1, x0, 4)]]); y += 2.3; z += 4.4
    for s, a, b in ((x0, 251.5, z), (x1, z, 251.5)): ch.mesh("flat").quad(V(s, -.2, a, c=(60, 62, 76), lit=.4), V(s, -.2, b, c=(60, 62, 76), lit=.4), V(s, y if b > a else 1.6, b, c=(80, 82, 96), lit=.4), V(s, 1.6 if b > a else y, a, c=(80, 82, 96), lit=.4))
    ch.mesh("flat").quad(V(x1, 14.2, 253, c=(70, 74, 96), lit=.3), V(x0, 14.2, 253, c=(70, 74, 96), lit=.3), V(x0, 15.4, z + 1, c=(120, 126, 150), lit=.2), V(x1, 15.4, z + 1, c=(120, 126, 150), lit=.2))
    mat, v = SPON[k]; wall(ch, mat, (x1 - 8, 252.9), (x0 + 8, 252.9), 13.9, 17.6, (.5, 63.5, v + .5, v + 15.5)); wall(ch, "conc", (x0, z), (x1, z), 0, 15.4, (0, 184, 0, 62), (120, 124, 140), .3, n=3); wall(ch, "conc", (x1, z - .1), (x0, z - .1), y - .1, 15.4, (0, 184, 0, 20), (120, 124, 140), .3, n=3); blocks.append((x0, 252, x1, z, 14))
    for x in (x0 + 11, x1 - 11): ch.glows.append((x, 13.6, 254, (255, 236, 200), 3, 0)); light(x, 7, 256, (255, 232, 190), 1.6, 12)
box(-190, 190, 10, 206, 7, "garage", (235, 235, 245), lambda L: L * 4)
for x in np.arange(-180, 10, 24): light(x, 3, 209, (235, 240, 255), 1.2, 9)
box(20, 186, 32, 202, 19, "office", (210, 225, 255), lambda L: L * 4)
GX = -196.0; ch = at(GX, 230)
for z in (216.5, 243.5):
    for ax, az in ((.35, 0), (0, .35)): ch.mesh("flat").quad(V(GX - ax, -.2, z - az, c=(90, 94, 110), lit=.4), V(GX + ax, -.2, z + az, c=(90, 94, 110), lit=.4), V(GX + ax, 9.4, z + az, c=(130, 136, 156), lit=.4), V(GX - ax, 9.4, z - az, c=(130, 136, 156), lit=.4))
for k, (z0, z1) in enumerate(((216.5, 230), (230, 243.5))):
    for x, a, b, v in ((GX - .4, z0, z1, 0), (GX + .4, z1, z0, 0)): wall(ch, "sponc", (x, a), (x, b), 6.6, 9.6, (.5, 63.5, (16 if k else 0) + .5, (16 if k else 0) + 15.5))
for z in (219, 226, 234, 241): ch.glows.append((GX - .8, 6.3, z, (255, 60, 50), 1.6, 0))
# grid boxes, and the line itself in black and white
for k in range(8):
    x, z = GX - 6 - 6.5 * (k // 2) - 1.5 * (k % 2), 230 + (2.4 if k % 2 else -2.4); at(x, z).mesh("kerb").quad(V(x, .04, z + 1.4, 1, 24), V(x + .25, .04, z + 1.4, 1, 24), V(x + .25, .04, z - 1.4, 1, 24), V(x, .04, z - 1.4, 1, 24))
at(GX, 230).mesh("kerb").grid(face_up([[V(GX + o, .04, z, (z - 223) * 16, v, (255, 255, 255), .9) for z in np.linspace(223, 237, 4)] for o, v in ((-.6, 33), (.6, 47))]))

# trees, thick where nobody drives, and in the middle of the roundabout
def tree(x, z, s, detail=False):
    m = at(x, z).mesh("tree", detail); h, w = 7.6 * s, 2.3 * s; c = (150, 160, 160)
    for ax, az in ((w, 0), (0, w)): m.quad(V(x - ax, -.2, z - az, 0, 63, c, .8), V(x + ax, -.2, z + az, 32, 63, c, .8), V(x + ax, h, z + az, 32, 0, c, .5), V(x - ax, h, z - az, 0, 0, c, .5))
n = 0
while n < 330:
    x, z = rng.uniform(X0 + 6, X1 - 6), rng.uniform(Z0 + 6, Z1 - 6); d = dist(x, z)
    if d < 23 or (-240 < x < 60 and z > 150) or rng.random() > .25 + .75 * (d > 34): continue
    tree(x, z, rng.uniform(.9, 1.8)); n += 1
for x, z in ((110, -20), (104, -26), (117, -15)): tree(x, z, 1.1)
sky = Chunk("skirt"); c = (18, 26, 30)
for a, b, e, f in ((-1400, -1400, 1400, Z0), (-1400, Z1, 1400, 1400), (-1400, Z0, X0, Z1), (X1, Z0, 1400, Z1)): sky.mesh("flat").quad(*[V(x, -.15, z, c=c, lit=0) for x, z in ((a, f), (e, f), (e, b), (a, b))])

# ================================================================ pack it
if __name__ == "__main__":
    chunks = [squares[k] for k in sorted(squares)] + [sky]
    for a, b, c, d in world.holes(chunks, lambda x, z: dist(x, z) < WALL + 3, X0, Z0, X1, Z1, ("skirt",)): at((a + c) / 2, (b + d) / 2).mesh("asph").grid([[V(x, -.14, z, (x - a) * 5, (z - b) * 5, (150, 152, 164)) for x in (a, c)] for z in (d, b)])
    chunks = [c for c in chunks if c.m]; GS = 2.0; GW, GH = int((X1 - X0) / GS), int((Z1 - Z0) / GS); gx, gz = np.meshgrid(X0 + (np.arange(GW) + .5) * GS, Z0 + (np.arange(GH) + .5) * GS); D = dist(gx, gz)
    HM = np.zeros((GH, GW), np.float32); CM = np.full((GH, GW), -1, np.int32); ids = {c.name: k for k, c in enumerate(chunks)}
    for a, b, c, d, h in blocks: HM[int((b - Z0) / GS):int((d - Z0) / GS), int((a - X0) / GS):int((c - X0) / GS)] = h
    for j in range(GH):
        for i in range(GW): CM[j, i] = ids.get("t%d_%d" % (int((gx[j, i] - X0) // CS), int((gz[j, i] - Z0) // CS)), -1)
    world.write(world.World(chunks=chunks, lights=lights, HM=HM, OPEN=D < WALL, CM=CM, raised=np.where(D > 8.2, 2, 0).astype(np.uint8), x0=X0, z0=Z0, height=height, always=("skirt",), ambient=(40, 46, 78.0), wall=lambda x, z: WALL - dist(x, z)), ROOT + "/assets/data/track.bin")

    W, H = int((X1 - X0) / 3) + 1, int((Z1 - Z0) / 3) + 1; W += -W % 8; K = 4; im = Image.new("L", (W * K, H * K)); d = ImageDraw.Draw(im); T = lambda L: [((x - X0) / 3 * K, (z - Z0) / 3 * K) for x, z in L]
    for w in (5, ):
        for L in S.values(): d.line(T(L), fill=255, width=w * K, joint="curve"); [d.ellipse([a - w * K / 2, b - w * K / 2, a + w * K / 2, b + w * K / 2], fill=255) for a, b in (T(L)[0], T(L)[-1])]
    a = np.array(im.resize((W, H), Image.BOX)); Image.fromarray(np.dstack([np.full_like(a, 235), a]), "LA").save(ROOT + "/assets/gfx/trackmap.ia8.png")
    with open(ROOT + "/src/track_line.h", "w") as f:
        f.write("/* made by tools/gen_track.py: the centre line of each section of the raceway, a point every 4 m or so, in 1/16 m */\nenum { " + ", ".join("TS_" + n.upper() for n in NAMES) + ", TRACK_SECTIONS };\n"); start = [0]; pts = []
        for L in S.values(): n = int(round(len(L) / 4)); pts += [L[int(round(i))] for i in np.linspace(0, len(L) - 1, n + 1)]; start.append(len(pts))
        f.write("static const short TRACK_FROM[] = { " + ", ".join(map(str, start)) + " };\nstatic const short TRACK_LINE[][2] = {\n"); 
        for k in range(0, len(pts), 12): f.write("    " + " ".join("{ %d, %d }," % (round(p[0] * 16), round(p[1] * 16)) for p in pts[k:k + 12]) + "\n")
        f.write("};\n")
    print({n: len(L) for n, L in S.items()})
