#!/usr/bin/env python3
"""Builds the dirt arena: an oval of 180 by 120 m with stands all round, and for the demolition derby a smaller ring of barriers in its north half with
a scrapyard beside it (tools/world.py packs it). The ring and the scrap are the last chunks of the world and are only there during a derby. Writes
assets/data/derby.bin, assets/gfx/derbymap.ia8.png, assets/gfx/dirt.i8.png and src/derby_ring.h. Metres; x is east, z is south, y is up."""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
import world

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(1974)
X0, X1, Z0, Z1 = -144.0, 144.0, -112.0, 112.0
AX, AZ, AR = 90.0, 60.0, 44.0                                   # half the arena, and how round its corners are
RZ0, RX, RZ, RR = -27.0, 46.0, 29.0, 22.0                       # the ring: its middle is at x 0, z RZ0; half its size, its corners
W3 = (255, 255, 255); SODIUM, WHITE, RED, AMBER, CYAN, FIRE = (255, 184, 104), (226, 232, 255), (255, 50, 40), (255, 190, 60), (70, 220, 255), (255, 130, 40)
ALWAYS, NEAR = 0, 1
DIRT = (206, 158, 112)

def HEIGHT(x, z):
    """the floor is raked, not flat: a few hands deep, and level where the walls stand"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); q = np.clip(-edge(x, z, 0, 0, AX, AZ, AR) / 16, 0, 1)
    return .16 * q * (np.sin(x * .17 + 1) * np.cos(z * .21) + .7 * np.sin(x * .09 - z * .13))
def edge(x, z, cx, cz, hx, hz, r):
    """how far outside a rectangle with round corners; negative inside"""
    a, b = np.abs(x - cx) - (hx - r), np.abs(z - cz) - (hz - r); return np.minimum(np.maximum(a, b), 0) + np.hypot(np.maximum(a, 0), np.maximum(b, 0)) - r
def oval(cx, cz, hx, hz, r, step):
    """its edge, clockwise on a map from the middle of the north side, about so many metres a piece"""
    P = []; q = 2 * math.pi * r / 4; n = max(3, int(round(q / step)))
    for sx, sz, a0 in ((1, -1, -90), (1, 1, 0), (-1, 1, 90), (-1, -1, 180)):
        P += [(cx + sx * (hx - r) + r * math.cos(math.radians(a0 + 90 * i / n)), cz + sz * (hz - r) + r * math.sin(math.radians(a0 + 90 * i / n))) for i in range(n + 1)]
    out = []
    for a, b in zip(P, P[1:] + P[:1]):
        m = max(1, int(round(math.dist(a, b) / step))); out += [(a[0] + (b[0] - a[0]) * i / m, a[1] + (b[1] - a[1]) * i / m) for i in range(m)]
    return np.array(out)

# ---------------------------------------------------------------- building
class Chunk:
    def __init__(self, name): self.name = name; self.m = {}; self.glows = []
    def mesh(self, mat, detail=ALWAYS): return self.m.setdefault((mat, detail), Mesh())
CS = 36.0; squares = {}; lights = []; layer = ""                 # layer "z": only there for the derby
def at(x, z):
    i, j = int((np.clip(x, X0, X1 - 1) - X0) // CS), int((np.clip(z, Z0, Z1 - 1) - Z0) // CS); return squares.setdefault((layer, i, j), Chunk("%st%d_%d" % (layer, i, j)))
def V(x, y, z, u=0, v=0, c=(200, 200, 200), lit=1.0): return [float(x), float(y), float(z), u, v, (*c, 255), (0, 1, 0), lit]
def dim(c, k): return tuple(int(min(255, v * k)) for v in c)
def face_up(rows):
    a, b, c = rows[0][0], rows[0][1], rows[1][0]; n = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]); return rows if n > 0 else rows[::-1]
def light(x, y, z, c, p, r): lights.append((x, y, z, *c, p, r))
def glow(x, y, z, c, s, kind=1): at(x, z).glows.append((x, y, z, c, s, kind))
def wall(mat, p, q, y0, y1, uv, c=W3, lit=0.0, detail=ALWAYS, ch=None):
    """upright; p is its left end as seen from the front"""
    u0, u1, vt, vb = uv; p, q = np.asarray(p, float), np.asarray(q, float); g = lambda e, y, u, v: V(e[0], y, e[1], u, v, c, lit)
    (ch or at(*((p + q) / 2))).mesh(mat, detail).grid([[g(p, y0, u0, vb), g(q, y0, u1, vb)], [g(p, y1, u0, vt), g(q, y1, u1, vt)]])
def flat(x0, z0, x1, z1, y, c, lit=0.0, under=False, detail=ALWAYS):
    rows = face_up([[V(x, y, z, c=c, lit=lit) for x in (x0, x1)] for z in (z0, z1)]); at((x0 + x1) / 2, (z0 + z1) / 2).mesh("flat", detail).grid(rows[::-1] if under else rows)
def box(x, z, w, d, y0, y1, mat, c, lit=.5, per=4, roof=None, detail=ALWAYS, turn=0.0):
    s, k = math.sin(turn), math.cos(turn); q = [np.array([x + a * k + b * s, z - a * s + b * k]) for a, b in ((-w / 2, d / 2), (w / 2, d / 2), (w / 2, -d / 2), (-w / 2, -d / 2))]; ch = at(x, z)
    for i in range(4): l = w if i % 2 == 0 else d; wall(mat, q[i], q[(i + 1) % 4], y0, y1, (0, round(l * per), 0, (y1 - y0) * per), dim(c, 1 if i % 2 == 0 else .8), lit, detail, ch)
    if roof: ch.mesh("flat", detail).grid(face_up([[V(p[0], y1, p[1], c=roof, lit=lit) for p in r] for r in ((q[0], q[1]), (q[3], q[2]))]))
def ring(mat, x, z, r0, r1, y0, y1, c, lit, sides, per=4, v=(16, 0), detail=ALWAYS):
    a = np.linspace(0, 2 * np.pi, sides + 1); u = round(2 * np.pi * r0 / sides * per)
    at(x, z).mesh(mat, detail).grid([[V(x + r * math.sin(t), y, z + r * math.cos(t), u * i, e, c, lit) for i, t in enumerate(a)] for y, r, e in ((y0, r0, v[0]), (y1, r1, v[1]))])
def disc(x, z, r, y, c, lit, sides, detail=ALWAYS):
    a = np.linspace(0, 2 * np.pi, sides + 1); at(x, z).mesh("flat", detail).grid(face_up([[V(x, y, z, c=c, lit=lit)] * len(a), [V(x + r * math.sin(t), y, z + r * math.cos(t), c=c, lit=lit) for t in a]]))
def post(x, z, h, y0=0.0, c=(96, 98, 108), w=.12, detail=NEAR):
    for a, b in ((w, 0), (0, w)): at(x, z).mesh("flat", detail).quad(*[V(x + s * a, y, z + s * b, c=c, lit=.3) for s, y in ((-1, y0), (1, y0), (1, h), (-1, h))])

# ---------------------------------------------------------------- the floor
ruts = np.random.default_rng(5).normal(0, 1, (40, 40))
def dirt():
    xs, zs = np.linspace(-AX - 4, AX + 4, 23), np.linspace(-AZ - 4, AZ + 4, 17); inside = lambda x, z: edge(x, z, 0, 0, AX, AZ, AR) < 1.5
    for j in range(len(zs) - 1):
        i = 0
        while i < len(xs) - 1:
            cell = lambda i: any(inside(xs[i + a], zs[j + b]) for a in (0, 1) for b in (0, 1))
            if not cell(i): i += 1; continue
            e = i + 1; q = at((xs[i] + xs[i + 1]) / 2, (zs[j] + zs[j + 1]) / 2).name
            while e < len(xs) - 1 and cell(e) and at((xs[e] + xs[e + 1]) / 2, (zs[j] + zs[j + 1]) / 2).name == q: e += 1
            ox, oz = np.floor(xs[i] / 8) * 8, np.floor(zs[j] / 8) * 8; m = lambda a, b: dim(DIRT, 1 + .09 * ruts[b % 40, a % 40])
            at((xs[i] + xs[i + 1]) / 2, (zs[j] + zs[j + 1]) / 2).mesh("dirt").grid(face_up([[V(xs[a], 0, zs[b], (xs[a] - ox) * 4, (zs[b] - oz) * 4, m(a, b)) for a in range(i, e + 1)] for b in (j, j + 1)])); i = e
dirt()

# ---------------------------------------------------------------- the stands
def stands():
    E = oval(0, 0, AX, AZ, AR, 6.6); N = len(E); t = np.roll(E, -1, 0) - np.roll(E, 1, 0); t /= np.linalg.norm(t, axis=1)[:, None]; out = np.stack([t[:, 1], -t[:, 0]], 1); D = lambda i, d: E[i % N] + out[i % N] * d
    S = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(np.concatenate([E, E[:1]]), axis=0), axis=1))]); run = lambda i: S[i % N] + (S[-1] if i >= N else 0)
    def sheet(mat, i0, i1, a, b, per, v, c, lit=0.0):
        """from (d, y) to (d, y), along the edge from one point to another"""
        u0 = round(run(i0) * per / 64) * 64; at(*D((i0 + i1) // 2, 6)).mesh(mat).grid([[V(*np.insert(D(i, d), 1, y), run(i) * per - u0, e, c, lit) for i in range(i0, i1 + 1)] for (d, y), e in ((a, v[0]), (b, v[1]))])
    for k, i in enumerate(range(0, N, 3)):
        j = min(N, i + 3); m = D((i + j) // 2, 0); end = abs(m[1]) < 15 and abs(m[0]) > 60; tall = abs(m[0]) < 50
        sheet("barrier", i, j, (0, -.2), (0, 1.1), 8, (31, 1), (232, 226, 216), .85); sheet(("spona", "sponb", "sponc")[k % 3], i, j, (.25, 1.1), (.25, 2.3), 13.4, ((15.5, .5) if k % 2 else (31.5, 16.5)), W3)
        sheet("flat", i, j, (0, 1.1), (.25, 1.1), 0, (0, 0), (150, 152, 164), .7); sheet("flat", i, j, (.25, 2.3), (.6, 2.3), 0, (0, 0), (96, 98, 112), .7)
        if end:                                             # both ends are open: trucks come in there, under a sign
            sheet("conc", i, j, (.6, 2.3), (.6, 4.4), 5, (24, 0), (180, 176, 184), .4); continue
        sheet("stand", i, j, (.6, 2.3), (9.5, 7.0), 9, (96, 0), (240, 226, 222), .3); sheet("flat", i, j, (9.5, 7.0), (9.5, 8.2), 0, (0, 0), (64, 58, 66), .4); sheet("flat", i, j, (9.45, 7.8), (9.45, 8.2), 0, (0, 0), AMBER if k % 2 else RED)
        if tall:
            sheet("stand", i, j, (10.5, 8.2), (20, 15.0), 9, (128, 0), (218, 206, 210), .3); sheet("flat", i, j, (20, 15.0), (20, 20), 0, (0, 0), (40, 34, 44), .3)
            sheet("flat", i, j, (8, 19.2), (21, 20.2), 0, (0, 0), (62, 54, 60), .35); sheet("flat", i, j, (8, 18.8), (8, 19.5), 0, (0, 0), (255, 226, 150))
            p = D((i + j) // 2, 8); glow(p[0], 18.9, p[1], WHITE, 2.2)
        else: wall("conc", D(j, 10.6), D(i, 10.6), 0, 8.2, (0, 96, 0, 34), (190, 184, 194), .3)
        if not tall: wall("conc", D(i, 10.5), D(j, 10.5), 5, 8.2, (0, 96, 0, 13), (120, 114, 124), .3)          # and from inside, over the last row
    for s in (1, -1):                                        # the signs over the ways in
        x = s * (AX + 6); l, r = ((x, -13), (x, 13)) if s > 0 else ((x, 13), (x, -13)); wall("banner" if s > 0 else "boardb", l, r, 6.5, 17.5, (.5, 63.5, .5, 31.5)); wall("flat", (x + s * .9, r[1] * 1.05), (x + s * .9, l[1] * 1.05), 6.0, 18, (0, 0, 0, 0), (36, 34, 44), .3)
        for z in (-13.4, 13.4): post(x + s * .4, z, 18, w=.5, detail=ALWAYS)
        for z in (-9, 0, 9): glow(x - s * .5, 18.3, z, SODIUM, 2.6)
    for sx in (1, -1):                                       # floodlights
        for sz in (1, -1):
            x, z = sx * 78, sz * 62; post(x, z, 28, w=.5, c=(110, 112, 126), detail=ALWAYS); d = np.array([-sx * .72, -sz * .69]); r = np.array([-d[1], d[0]]) * 4.6
            wall("flat", (x - r[0], z - r[1]), (x + r[0], z + r[1]), 25.4, 31, (0, 0, 0, 0), (255, 255, 250)); wall("flat", (x + r[0] - d[0] * .1, z + r[1] - d[1] * .1), (x - r[0] - d[0] * .1, z - r[1] - d[1] * .1), 25, 31.4, (0, 0, 0, 0), (60, 58, 70), .3)
            for q in (-.6, 0, .6): glow(x + r[0] * q + d[0] * .4, 28.2, z + r[1] * q + d[1] * .4, (244, 244, 255), 7)
    for x in (-58, -20, 20, 58):
        for z in (-32, 32): light(x, 14, z, (255, 232, 204), 1.65, 27)
    light(0, 15, 0, (255, 232, 204), 1.0, 24); light(78, 9, 0, SODIUM, 1.3, 18); light(-78, 9, 0, SODIUM, 1.3, 18)
stands()

# ---------------------------------------------------------------- only for the derby: the ring, and the scrap beside it
layer = "z"
def barriers(P):
    """a closed line of concrete barriers"""
    n = len(P); Q = np.vstack([P, P[:1]]); t = np.roll(P, -1, 0) - np.roll(P, 1, 0); t /= np.linalg.norm(t, axis=1)[:, None]; side = np.stack([-t[:, 1], t[:, 0]], 1); side = np.vstack([side, side[:1]])
    for i in range(0, n, 6):
        K = range(i, min(n, i + 6) + 1); c = at(*Q[(K[0] + K[-1]) // 2])
        for s, order in ((1, K), (-1, K[::-1])): c.mesh("barrier").grid([[V(*np.insert(Q[k] + side[k] * s * w, 1, y), abs(k - i) * 32, v, (232, 224, 212), .85) for k in order] for w, y, v in ((.36, -.2, 31), (.15, 1.05, 2))])
        c.mesh("flat").grid(face_up([[V(*np.insert(Q[k] + side[k] * w, 1, 1.05), c=(196, 190, 184), lit=.85) for k in K] for w in (-.15, .15)]))
        for k in list(K)[1:-1:3]: c.glows.append((Q[k][0], 1.25, Q[k][1], AMBER if (k // 3) % 2 else RED, .8, 1))
barriers(oval(0, RZ0, RX + .36, RZ + .36, RR + .36, 3.6))

RUST = [(150, 74, 44), (120, 82, 64), (96, 92, 98), (134, 44, 40), (58, 82, 110), (160, 128, 60), (84, 104, 78), (52, 50, 56)]
def wreck(x, z, h, tint, y=0.0, squash=1.0, tilt=0.0):
    """a car that has had its day: no wheels, no glass, bent in the middle"""
    ch = at(x, z); m = ch.mesh("flat"); s, k = math.sin(h), math.cos(h); c = RUST[tint % len(RUST)]; D = (18, 16, 20); bend = rng.uniform(-.12, .12, 6)
    P = lambda a, b, d, col, f=1.0, lit=.8: V(x + a * k + d * s, y + max(.02, b * squash + tilt * a), z - a * s + d * k, c=dim(col, f), lit=lit)
    def across(*rows): m.grid([[P(a * w, b, d, col, f) for a in (-1, 1)] for w, b, d, col, f in rows])
    across((.84, .06, 2.04, c, .5), (.84, .56 + bend[0], 2.1, c, .8), (.80, .80 + bend[1], 1.0, c, 1.1)); across((.78, .80 + bend[1], 1.0, D, 1), (.62, 1.2 + bend[2], .3, D, 1.8)); across((.64, 1.2 + bend[2], .3, c, .9), (.64, 1.18 + bend[3], -1.0, c, 1.1))
    across((.62, 1.18 + bend[3], -1.0, D, 1.8), (.78, .84 + bend[4], -1.7, D, 1)); across((.80, .84 + bend[4], -1.7, c, 1), (.84, .78 + bend[5], -2.1, c, .8), (.84, .08, -2.04, c, .5))
    for a in (1, -1):
        g = lambda *r: m.grid([q[::-1] for q in r] if a > 0 else r)
        g([P(a * .86, .05, -2.02, c, .4), P(a * .86, .05, 2.05, c, .4)], [P(a * .82, .80 + bend[5], -2.02, c, .8), P(a * .82, .68 + bend[0], 2.05, c, .8)]); g([P(a * .78, .8, -1.7, D, 1), P(a * .78, .8, 1.0, D, 1)], [P(a * .62, 1.18 + bend[3], -1.0, D, 1.7), P(a * .62, 1.2 + bend[2], .3, D, 1.7)])
def drum(x, z, burning=False):
    c = (150, 60, 40) if rng.random() < .5 else (60, 84, 120); ring("flat", x, z, .34, .34, 0, .95, c, .7, 7, detail=NEAR); disc(x, z, .34, .95, (20, 18, 20) if burning else dim(c, 1.2), .7, 7, NEAR)
    if burning: glow(x, 1.35, z, FIRE, 1.9); glow(x, 1.9, z, (255, 200, 90), 1.0, 0); light(x, 2, z, FIRE, 1.1, 7)
def tires(x, z, n=5):
    for q in range(n): r = .62 - .03 * (q % 2); ring("flat", x + .04 * math.sin(q * 2), z, r, r, q * .24, q * .24 + .22, (30, 28, 34) if q % 2 else (40, 38, 44), .8, 8, detail=NEAR)
    disc(x, z, .6, n * .24 - .02, (22, 20, 26), .8, 8, NEAR)
def scrapyard():
    for x in np.arange(-56, 57, 5.6):                        # a wall of stacked cars along the south, like books on a shelf
        for q in range(int(rng.integers(2, 5))): wreck(x + rng.uniform(-.3, .3), 44 + rng.uniform(-.5, .5), math.pi / 2 + rng.uniform(-.12, .12) + (math.pi if rng.random() < .5 else 0), int(rng.integers(99)), q * 1.05, .84)
    for x, z in ((-44, 28), (-33, 32), (-24, 23), (-12, 30), (9, 31), (22, 25), (34, 31), (45, 24), (-60, 18), (61, 17), (-66, -20), (67, -24), (-64, -4), (63, -2)): wreck(x, z, rng.uniform(0, 6.3), int(rng.integers(99)), tilt=rng.uniform(-.08, .08))
    for x, z in ((-38, 14), (-6, 12), (26, 14), (54, 6), (-54, 6)): drum(x, z, True); drum(x + 1, z + .5); drum(x + .2, z + 1.1)
    for x, z in ((-50, 12), (-20, 13), (12, 13), (40, 12), (-57, -14), (57, -14)): tires(x, z); tires(x + 1.4, z + .3, 4); tires(x + .6, z + 1.4, 3)
    for x, z, h, c in ((-2, 21, .25, (214, 160, 40)), (50, 34, -.7, (190, 52, 44))):          # tow trucks waiting for work
        s, k = math.sin(h), math.cos(h); q = lambda a, d: (x + a * k + d * s, z - a * s + d * k)
        box(*q(0, 2.4), 2.2, 2.0, .5, 2.5, "flat", c, .7, roof=dim(c, 1.1), turn=h); box(*q(0, 4.1), 2.1, 1.5, .5, 1.5, "flat", dim(c, .9), .7, roof=c, turn=h); box(*q(0, -1.0), 2.2, 4.8, .55, 1.0, "flat", (70, 72, 84), .7, roof=(90, 92, 104), turn=h); box(*q(0, -1.6), .3, .3, 1.0, 3.2, "flat", (60, 60, 70), .7, turn=h)
        for d in (3.6, -.4, -2.2): box(*q(0, d), 2.3, .9, 0, .9, "flat", (22, 20, 26), .8, turn=h)
        g = q(0, 2.4); glow(g[0], 2.8, g[1], AMBER, 2.2)
scrapyard()
def score_box():
    """four screens that hang over the ring from a gantry"""
    y = 13.0; T = (86, 84, 96)
    for s in (1, -1):
        for z in (RZ0 - 24, RZ0 + 31.5): post(s * 40, z, y + 5.4, w=.45, c=T, detail=ALWAYS)
        box(0, RZ0 + (31.5 if s > 0 else -24), 81, .8, y + 4.6, y + 5.4, "flat", T, .4)
    box(0, RZ0 + 3.75, .9, 55.5, y + 4.7, y + 5.3, "flat", T, .4)
    for a, (dx, dz) in enumerate(((0, 1), (1, 0), (0, -1), (-1, 0))):
        n, r = np.array([dx, dz], float), np.array([dz, -dx], float); m = np.array([0, RZ0]) + n * 4.6; p, q = m - r * 4.6, m + r * 4.6
        wall("banner" if a % 2 == 0 else "boarda", p, q, y, y + 4.6, (.5, 63.5, .5, 31.5)); wall("flat", p + n * .05, q + n * .05, y - .5, y, (0, 0, 0, 0), RED if a % 2 else AMBER)
    flat(-4.6, RZ0 - 4.6, 4.6, RZ0 + 4.6, y - .5, (30, 28, 36), .3, under=True); light(0, 11, RZ0, (255, 236, 214), .9, 22)
    for a in (-3.4, 3.4):
        for b in (-3.4, 3.4): glow(a, y - .7, RZ0 + b, WHITE, 3.0)
score_box()
layer = ""
sky = Chunk("skirt"); c = (24, 22, 26)
for a, b, e, f in ((-1400, -1400, 1400, -66), (-1400, 66, 1400, 1400), (-1400, -66, -96, 66), (96, -66, 1400, 66)): sky.mesh("flat").quad(*[V(x, -.25, z, c=c, lit=0) for x, z in ((a, f), (e, f), (e, b), (a, b))])

# ================================================================ pack it
if __name__ == "__main__":
    q = np.random.default_rng(6); n = q.normal(0, 1, (32, 32)); soft = sum(np.roll(np.roll(n, a, 0), b, 1) for a in range(-2, 3) for b in range(-2, 3)) / 5; rows = np.repeat(q.normal(0, 1, (32, 1)), 32, 1)      # clods, and what tires have dragged through them
    Image.fromarray(np.clip(168 + 26 * soft + 9 * rows + 12 * n, 60, 250).astype(np.uint8), "L").save(ROOT + "/assets/gfx/dirt.i8.png")
    always = [squares[k] for k in sorted(squares) if not k[0]] + [sky]; derby = [squares[k] for k in sorted(squares) if k[0]]; chunks = [c for c in always if c.m]; first = len(chunks); chunks += [c for c in derby if c.m]
    GS = 2.0; GW, GH = int((X1 - X0) / GS), int((Z1 - Z0) / GS); gx, gz = np.meshgrid(X0 + (np.arange(GW) + .5) * GS, Z0 + (np.arange(GH) + .5) * GS); D = edge(gx, gz, 0, 0, AX, AZ, AR)
    world.write(world.World(chunks=chunks, lights=lights, HM=np.zeros((GH, GW), np.float32), OPEN=D < 4, raised=np.zeros((GH, GW), np.uint8), x0=X0, z0=Z0, height=HEIGHT, always=("skirt",), shown=[c.name for c in chunks], ambient=(64, 54, 66.0), wall=lambda x, z: -edge(x, z, 0, 0, AX, AZ, AR)), ROOT + "/assets/data/derby.bin")
    M, K = 2, 4; W, H = int((X1 - X0) / M), int((Z1 - Z0) / M); im = Image.new("L", (W * K, H * K)); d = ImageDraw.Draw(im); T = lambda P: [((x - X0) / M * K, (z - Z0) / M * K) for x, z in P]; d.polygon(T(oval(0, 0, AX, AZ, AR, 3)), fill=110, outline=255, width=K)
    a = np.array(im.resize((W, H), Image.BOX)); Image.fromarray(np.dstack([np.full_like(a, 235), a]), "LA").save(ROOT + "/assets/gfx/derbymap.ia8.png")
    open(ROOT + "/src/derby_ring.h", "w").write("/* made by tools/gen_derby.py: the ring of the demolition derby, a rectangle with round corners. Chunks of derby.bin from DERBY_CHUNK on are only there for the derby */\n#define DERBY_CHUNK %d\n" % first + "".join("#define RING_%s %.1ff\n" % q for q in (("Z", RZ0), ("HALF_X", RX), ("HALF_Z", RZ), ("ROUND", RR))))
