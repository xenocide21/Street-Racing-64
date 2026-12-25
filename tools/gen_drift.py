#!/usr/bin/env python3
"""Builds the drift grounds from the plan in drift_plan.py: a parking garage with four levels, a stadium and a container yard, side by side (tools/world.py packs
it). Writes assets/data/drift.bin, assets/gfx/driftmap.ia8.png and src/drift_line.h and src/drift_deck.h. Metres; x is east, z is south, y is up."""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
from drift_plan import *
from rooster import rooster
import world

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(1964)
W3 = (255, 255, 255); SODIUM, WHITE, TUBE, RED, AMBER, CYAN, PINK = (255, 184, 104), (214, 226, 255), (232, 240, 255), (255, 50, 40), (255, 190, 60), (70, 220, 255), (255, 60, 170)
ALWAYS, NEAR = 0, 1
TOP = 3.55                                                      # how high the rooms of the garage are
TONE = [(70, 130, 255), (60, 230, 150), (255, 150, 50), (255, 70, 180)]            # every level has a colour

# ---------------------------------------------------------------- building
class Chunk:
    def __init__(self, name, floor=0.0): self.name = name; self.floor = floor; self.m = {}; self.glows = []
    def mesh(self, mat, detail=ALWAYS): return self.m.setdefault((mat, detail), Mesh())
CS = 32.0; squares = {}; lights = []; EAST = GX + HX            # the garage's east wall
def at(x, z, k=0):
    """the chunk of a place on a level; the spiral has its own"""
    i, j = int((np.clip(x, X0, X1 - 1) - X0) // CS), int((np.clip(z, Z0, Z1 - 1) - Z0) // CS)
    if k and i > 5: k = 0
    return squares.setdefault((k, i, j), Chunk("d%d_%d_%d" % (k, i, j), STOREY * k))
def V(x, y, z, u=0, v=0, c=(200, 200, 200), lit=1.0): return [float(x), float(y), float(z), u, v, (*c, 255), (0, 1, 0), lit]
def dim(c, k): return tuple(int(min(255, v * k)) for v in c)
def face_up(rows):
    a, b, c = rows[0][0], rows[0][1], rows[1][0]; n = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]); return rows if n > 0 else rows[::-1]
def light(x, y, z, c, p, r): lights.append((x, y, z, *c, p, r))
def glow(x, y, z, c, s, kind=1, k=0): at(x, z, k).glows.append((x, y, z, c, s, kind))
def wall(mat, p, q, y0, y1, uv, c=W3, lit=0.0, detail=ALWAYS, n=1, k=0, ch=None):
    """upright; p is its left end as seen from the front"""
    u0, u1, vt, vb = uv; p, q = np.asarray(p, float), np.asarray(q, float); g = lambda t, y, v: V(p[0] + (q[0] - p[0]) * t, y, p[1] + (q[1] - p[1]) * t, u0 + (u1 - u0) * t, v, c=c, lit=lit); ts = np.linspace(0, 1, n + 1)
    (ch or at(*((p + q) / 2), k)).mesh(mat, detail).grid([[g(t, y0, vb) for t in ts], [g(t, y1, vt) for t in ts]])
def run_wall(mat, p, q, y0, y1, per, vt, vb, c=W3, lit=0.0, piece=16.0, k=0, detail=ALWAYS, tile=32, n=1):
    """the same in pieces of one chunk each, with so many texels a metre along it"""
    p, q = np.asarray(p, float), np.asarray(q, float); L = np.hypot(*(q - p)); m = max(1, int(np.ceil(L / piece - .01)))
    for i in range(m): a, b = p + (q - p) * i / m, p + (q - p) * (i + 1) / m; wall(mat, a, b, y0, y1, (0, round(L / m * per / tile * 2) * tile / 2, vt, vb), c, lit, detail, n, k)
def flat(x0, z0, x1, z1, y, c, lit=0.0, mat="flat", under=False, k=0, per=0, detail=ALWAYS, step=99.0):
    xs, zs = np.linspace(x0, x1, max(1, int(np.ceil((x1 - x0) / step))) + 1), np.linspace(z0, z1, max(1, int(np.ceil((z1 - z0) / step))) + 1)
    rows = face_up([[V(x, y, z, (x - x0) * per, (z - z0) * per, c, lit) for x in xs] for z in zs]); at((x0 + x1) / 2, (z0 + z1) / 2, k).mesh(mat, detail).grid(rows[::-1] if under else rows)
def corners(x, z, w, d): return [np.array(p, float) for p in ((x - w / 2, z + d / 2), (x + w / 2, z + d / 2), (x + w / 2, z - d / 2), (x - w / 2, z - d / 2))]
def box(x, z, w, d, y0, y1, mat, c, lit=.5, per=4, vt=0, vb=None, roof=None, k=0, detail=ALWAYS, piece=99.0):
    q = corners(x, z, w, d); vb = (y1 - y0) * per if vb is None else vb
    for i in range(4): run_wall(mat, q[i], q[(i + 1) % 4], y0, y1, per, vt, vb, dim(c, 1 if i % 2 == 0 else .8), lit, piece, k, detail)
    if roof: flat(x - w / 2, z - d / 2, x + w / 2, z + d / 2, y1, roof, lit, k=k, detail=detail)
def ring(mat, x, z, r, y0, y1, c, lit, sides, per=4, vt=0, vb=16, k=0, inward=False, detail=ALWAYS):
    a = np.linspace(0, 2 * np.pi, sides + 1); s = -1 if inward else 1; u = round(2 * np.pi * r / sides * per)
    at(x, z, k).mesh(mat, detail).grid([[V(x + r * math.sin(s * t), y, z + r * math.cos(s * t), u * i, v, c, lit) for i, t in enumerate(a)] for y, v in ((y0, vb), (y1, vt))])
def disc(mat, x, z, r, y, c, lit, sides, k=0): 
    a = np.linspace(0, 2 * np.pi, sides + 1); at(x, z, k).mesh(mat).grid(face_up([[V(x, y, z, c=c, lit=lit)] * len(a), [V(x + r * math.sin(t), y, z + r * math.cos(t), c=c, lit=lit) for t in a]]))
def paint(P, w, c=(236, 236, 240), detail=NEAR, k=0, y=.02, v=(20, 28)):
    """a painted stripe along points"""
    P = np.asarray(P, float); t = np.gradient(P, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; n = np.stack([-t[:, 1], t[:, 0]], 1) * w / 2; m = P[len(P) // 2]
    at(*m, k).mesh("kerb", detail).grid(face_up([[V(*np.insert(p + s * q, 1, STOREY * k + y), 0, e, c, .8) for p, q in zip(P, n)] for s, e in ((-1, v[0]), (1, v[1]))]))
def post(x, z, h, y0=0.0, c=(96, 98, 108), w=.12, k=0):
    for a, b in ((w, 0), (0, w)): at(x, z, k).mesh("flat", NEAR).quad(*[V(x + s * a, y, z + s * b, c=c, lit=.3) for s, y in ((-1, y0), (1, y0), (1, h), (-1, h))])
CARS = [(200, 40, 44), (40, 80, 180), (214, 216, 224), (44, 46, 56), (80, 140, 96), (220, 160, 50), (124, 128, 142), (120, 60, 150), (230, 110, 40)]
def car(x, z, h, tint, y, k):
    """somebody's parked car; h is 0 when its nose points south"""
    m = at(x, z, k).mesh("flat", NEAR); s = 1 if h == 0 else -1; c = CARS[tint % len(CARS)]; tall = 1.62 if tint % 7 == 3 else 1.38; G = (24, 30, 46)
    P = lambda a, b, d, col, f=1.0, lit=.8: V(x + a * s, y + b, z + d * s, c=dim(col, f), lit=lit)
    def row(*rows): m.grid([[P(a, b, d, col, f) for a in ((-w, w) if True else ())] for w, b, d, col, f in rows])
    m.grid([[P(a * w, b, d, col, f) for a in (-1, 1)] for w, b, d, col, f in ((.86, .24, 2.12, c, .5), (.86, .70, 2.16, c, .9), (.82, .92, 1.05, c, 1.1))])                    # nose and bonnet, screen, roof, rear
    m.grid([[P(a * w, b, d, G, f, .4) for a in (-1, 1)] for w, b, d, f in ((.80, .92, 1.05, 1), (.64, tall, .25, 1.7))]); m.grid([[P(a * .64, tall, d, c, 1.0) for a in (-1, 1)] for d in (.25, -1.05)])
    m.grid([[P(a * w, b, d, G, f, .4) for a in (-1, 1)] for w, b, d, f in ((.64, tall, -1.05, 1.5), (.80, .96, -1.75, 1))]); m.grid([[P(a * w, b, d, c, f) for a in (-1, 1)] for w, b, d, f in ((.80, .96, -1.75, 1), (.85, .92, -2.12, .9), (.86, .26, -2.08, .5))])
    for a in (1, -1):
        g = lambda *r: m.grid(r if a > 0 else [q[::-1] for q in r])
        g([P(a * .88, .22, -2.05, c, .45), P(a * .88, .22, 2.1, c, .45)][::-1], [P(a * .84, .93, -2.05, c, .85), P(a * .84, .86, 2.1, c, .85)][::-1]); g([P(a * .80, .92, -1.7, G, 1, .4), P(a * .80, .90, 1.0, G, 1, .4)][::-1], [P(a * .64, tall, -1.05, G, 1.4, .4), P(a * .64, tall, .25, G, 1.4, .4)][::-1])
        for d in (-1.32, 1.36): g([P(a * .9, .0, d - .3, (14, 14, 18)), P(a * .9, .0, d + .3, (14, 14, 18))][::-1], [P(a * .9, .6, d - .3, (30, 30, 38)), P(a * .9, .6, d + .3, (30, 30, 38))][::-1])
        m.quad(P(a * .82 - .16, .62, -2.14, (170, 20, 20), 1, 0), P(a * .82 - .34 * a, .62, -2.14, (170, 20, 20), 1, 0), P(a * .82 - .34 * a, .78, -2.14, (170, 20, 20), 1, 0), P(a * .82 - .16, .78, -2.14, (170, 20, 20), 1, 0))

# ---------------------------------------------------------------- the garage
SHEET = dict(asph=(5, 5), bays=(32 / BAY, 6.4))
def sign(n, x, z, y, h, k, w=2.6, both=True):
    """one of the texture's eight, hanging; h: the way somebody who reads it looks, 0 is north"""
    u, v = n % 2 * 32, n // 2 * 16; r = np.array([math.cos(h), math.sin(h)]) * w / 2; p = np.array([x, z]); uv = (u + .5, u + 31.5, v + .5, v + 15.5)
    wall("park", p - r, p + r, y, y + w / 2.6 * 1.0, uv, W3, 0, k=k)
    if both: wall("park", p + r, p - r, y, y + w / 2.6 * 1.0, uv, W3, 0, k=k)
def tube(x, z, k, along="x", c=TUBE, p=1.3, r=7.0, L=2.4):
    y = STOREY * k + TOP - .06; a, b = (L / 2, .14) if along == "x" else (.14, L / 2); flat(x - a, z - b, x + a, z + b, y, (255, 255, 255), 0, under=True, k=k); glow(x, y - .1, z, c, 1.5, 1, k); light(x, y - .1, z, c, p, r)
XB = [-64, -55, -46, -38, -30, -22, -14, -6, 0, 6, 14, 22, 30, 38, 46, 55, 64]; ZB = [-36, -30.6, -25, -20, -15, -9.6, -4.5, 0, 4.5, 9.6, 15, 20, 25, 30.6, 36]
def over_ramp(k, x, z): f, h = ramp(k); return f < x < h and abs(z) < RAMP_W
def bay_start(k, x, z):
    """where the first bay of the row at this place begins, or None"""
    if abs(z) > 30.6: return GX - 46.75 if abs(x - GX) < 46 else None
    for name, (a, b) in ISLES.items():
        if not GX + a < x < GX + b: continue
        up, down = RAMPS.get(k) == name, RAMPS.get(k - 1) == name
        if up or down: f, h = ramp(k if up else k - 1); return f + 2.25 if f < x < h and 4.5 < abs(z) < 9.6 else None
        return GX + a + .125 if abs(z) < 4.5 else None
    return None
def tiles(k):
    y = STOREY * k; tint = [(214, 216, 226), (206, 214, 222), (220, 212, 212), (176, 182, 200)][k]
    for j in range(len(ZB) - 1):
        i = 0
        while i < len(XB) - 1:
            key = lambda i: (bay_start(k, GX + (XB[i] + XB[i + 1]) / 2, (ZB[j] + ZB[j + 1]) / 2), k > 0 and over_ramp(k - 1, GX + (XB[i] + XB[i + 1]) / 2, (ZB[j] + ZB[j + 1]) / 2), k < 3 and over_ramp(k, GX + (XB[i] + XB[i + 1]) / 2, (ZB[j] + ZB[j + 1]) / 2), int((XB[i] + XB[i + 1]) / 2 + 64) // 32)
            e = i + 1; q = key(i)
            while e < len(XB) - 1 and key(e) == q: e += 1
            xs, zs = [GX + x for x in XB[i:e + 1]], ZB[j:j + 2]; mid = ((xs[0] + xs[-1]) / 2, (zs[0] + zs[1]) / 2)
            if not q[1] and not q[2]:
                mat = "asph" if q[0] is None else "bays"; a, b = SHEET[mat]; ox = q[0] if q[0] is not None else xs[0]; oz = 0 if mat == "asph" else ZB[j]; ox += np.floor((xs[0] - ox) / BAY) * BAY if q[0] is not None else 0
                at(*mid, k).mesh(mat).grid(face_up([[V(x, y, z, (x - ox) * a, (z - oz) * b, tint) for x in xs] for z in zs]))
            if k < 3 and not q[2]: at(*mid, k).mesh("walk").grid(face_up([[V(x, y + TOP, z, (x - xs[0]) * 4, (z - zs[0]) * 4, (150, 152, 166), 1.0) for x in xs[::max(1, len(xs) - 1)]] for z in zs])[::-1])
            i = e
def garage(k):
    y, c = STOREY * k, TONE[k]; tiles(k)
    P = [(GX - HX, HZ), (GX + HX, HZ), (GX + HX, -HZ), (GX - HX, -HZ)]
    edge = [(P[0], P[1]), (P[1], (EAST, GAP)), ((EAST, -GAP), P[2]), (P[2], P[3]), (P[3], P[0])]
    for a, b in edge:                                       # the outer walls, seen from inside and from outside
        if k == 0:
            run_wall("walk", b, a, 0, TOP, 4, 0, 14, (196, 196, 210), 1, k=0); run_wall("flat", b, a, .9, 1.5, 0, 0, 0, dim(c, .8), .6, k=0); run_wall("conc", a, b, -.2, STOREY, 4, 0, 16, (190, 190, 200), .4, 32)
        else:
            run_wall("walk", b, a, y, y + 1.1, 4, 0, 4.4, (206, 206, 218), 1, k=k); run_wall("flat", a, b, y - .45, y + 1.1, 0, 0, 0, (74, 76, 92), .4, 32, k=k); run_wall("flat", a, b, y + .2, y + .42, 0, 0, 0, c, 0, 32, k=k)
            n = np.array([b[1] - a[1], a[0] - b[0]], float); n /= np.hypot(*n); a_, b_ = np.array(a, float), np.array(b, float); m = max(1, int(np.hypot(*(b_ - a_)) // 14))
            at_ = [(a_ + (b_ - a_) * (i + .5) / m) for i in range(m)]
            for i in range(m): p, q = a_ + (b_ - a_) * i / m, a_ + (b_ - a_) * (i + 1) / m; mid = (p + q) / 2; at(*mid, k).mesh("flat").grid(face_up([[V(*np.insert(e + n * o, 1, y + 1.1), c=(130, 132, 148), lit=.8) for e in (p, q)] for o in (0, .3)]))
            if k < 3:
                for p in at_:
                    t = (b_ - a_) / np.hypot(*(b_ - a_)) * .45
                    for s in (1, -1): wall("walk", p - t * s, p + t * s, y + 1.1, y + TOP, (0, 8, 0, 10), (180, 180, 196), .8, k=k)
    if k:                                                   # round the hole that the ramp comes up through, and the edge of the floor in it
        f, h = ramp(k - 1)
        for z in (-RAMP_W, RAMP_W): run_wall("barrier", (f, z), (h, z), y, y + 1.0, 8, 1, 31, (232, 232, 238), .9, k=k); run_wall("flat", (f, z), (h, z), y - .45, y, 0, 0, 0, (120, 122, 138), .8, k=k)
        run_wall("barrier", (f, -RAMP_W), (f, RAMP_W), y, y + 1.0, 8, 1, 31, (232, 232, 238), .9, k=k); wall("flat", (f, RAMP_W), (f, -RAMP_W), y - .45, y, (0, 0, 0, 0), AMBER, 0, k=k)
        sign(5, h + .2, -RAMP_W - 1.6, y + 1.3, math.pi / 2, k, 2.0)
    if k < 3:                                               # and the ramp up
        f, h = ramp(k); xs = np.linspace(f, h, 9); ys = y + (xs - f) / (h - f) * STOREY; zs = (-RAMP_W, 0, RAMP_W)
        for a in (slice(0, 5), slice(4, 9)): at(xs[a].mean(), 0, k).mesh("track").grid(face_up([[V(x, h_, z, (x - f) * 5, z * 5, (224, 224, 236)) for x, h_ in zip(xs[a], ys[a])] for z in zs]))
        for z, s in ((-RAMP_W, -1), (RAMP_W, 1)):
            for a in (slice(0, 5), slice(4, 9)):
                g = lambda lo, up, v0, v1: [[V(x, p, z, (x - xs[a][0]) * 8, v, (232, 232, 238), .9) for x, p in zip(xs[a], q)] for q, v in ((lo, v0), (up, v1))]
                at(xs[a].mean(), z, k).mesh("barrier").grid(g(ys[a], ys[a] + 1.0, 31, 1)); m = [[V(x, p, z + s * .02, (x - xs[a][0]) * 4, (y + 4 - p) * 4, (176, 178, 194), 1) for x, p in zip(xs[a], q)] for q in (np.full(len(ys[a]), y), np.minimum(ys[a], y + TOP + .1))]; at(xs[a].mean(), z, k).mesh("walk").grid(m if s > 0 else [r[::-1] for r in m])
            for x, h_ in zip(xs[1:8:2], ys[1:8:2]): glow(x, h_ + .5, z * .97, AMBER, .5, 0, k)
        wall("walk", (h, RAMP_W), (h, -RAMP_W), y, y + TOP, (0, 36, 0, 14), (170, 172, 188), 1, k=k)
        sign(4, f - .2, 0, y + TOP - 1.05, math.pi / 2, k, 2.4); tube(f + 8, 0, k, "x", AMBER, .9, 6)
        for q in (0, 1, 2): x = f + 3 + 5 * q; h_ = y + (x - f) / 8 + .04; at(x, 0, k).mesh("flat", NEAR).add([V(x - 1, h_ - .125, 1.2, c=AMBER, lit=.5), V(x - 1, h_ - .125, -1.2, c=AMBER, lit=.5), V(x + 1, h_ + .125, 0, c=AMBER, lit=.5)], [[0, 1, 2]])
    done = len(parked[k])
    for x, z, h, t in parked[k]: car(x, z, h, t, y, k)
    if k < 3:
        for x, z, r in circles[k]:                          # pillars
            if r != .55: continue
            box(x, z, .8, .8, y + 1.2, y + TOP, "walk", (190, 192, 206), 1, 4, k=k); box(x, z, .82, .82, y, y + 1.2, "flat", c, .55, k=k)
        for z in (-20, 20):
            for x in (-48, -32, -16, 0, 16, 32, 48): tube(GX + x, z, k)
        for x in (-58, 0, 58):
            for z in (-8, 8): tube(GX + x, z, k, "z")
        for x in (-30, 30): tube(GX + x, -33.5, k, "x", c, .6, 6); tube(GX + x, 33.5, k, "x", c, .6, 6)
        for x, h in ((-18, 0), (18, 0)): sign(k, GX + x, -12.4, y + TOP - 1.1, 0, k); sign(k, GX + x, 12.4, y + TOP - 1.1, 0, k)
        for z in (-20, 20): sign(k, GX + 50.5, z, y + TOP - 1.1, math.pi / 2, k)
        for x in (-40, 0, 40):                              # large numbers on the walls
            for z, a in ((-HZ + .06, 0), (HZ - .06, math.pi)):
                if k == 0: sign(k, GX + x, z, y + 1.7, a, k, 3.4, False)
    else:
        for x in (-56, -19, 19, 56):
            for z in (-34.5, 34.5): post(GX + x, z, y + 7.5, y, k=k); glow(GX + x, y + 7.6, z * .95, SODIUM, 3.0, 1, k); light(GX + x, y + 6, z * .75, SODIUM, 1.9, 15)
        for x in (-2, 2): post(GX + x, 0, y + 9, y, k=k)
        glow(GX, y + 9.2, 0, WHITE, 4, 1, k); light(GX, y + 7, 0, WHITE, 2.0, 18)
        q = STOREY * 4 + 5; wall("banner", (GX + 40, -HZ - .5), (GX + 56, -HZ - .5), y + 1.5, y + 9.5, (.5, 63.5, .5, 31.5), W3, 0, k=k); wall("flat", (GX + 56, -HZ - .6), (GX + 40, -HZ - .6), y + 1.5, y + 9.5, (0, 0, 0, 0), (40, 40, 52), .3, k=k)
        wall("neonb", (GX - 56, -HZ - .5), (GX - 40, -HZ - .5), y + 2, y + 6, (0, 64, 0, 16), W3, 0, k=k)
    if k == 0:                                              # shutters where the street used to come in
        for x in (-22, 22): wall("garage", (GX + x - 5, -HZ + .08), (GX + x + 5, -HZ + .08), 0, 3.3, (.5, 63.5, 10, 31), (150, 150, 160), .2); sign(6, GX + x + 7, -HZ + .1, 1.7, 0, 0, 2.6, False)
for k in range(LEVELS): garage(k)
def coil():
    A = np.linspace(0, 2 * np.pi, 41)
    def pt(a, r): return CX - r * math.cos(a), -r * math.sin(a)
    ch = [Chunk("s%d" % k, STOREY * k) for k in range(LEVELS)]
    for k in range(LEVELS):                                  # level towards the garage
        y = STOREY * k; a = np.linspace(-OPEN, OPEN, 9); R = lambda t: min(CR + CW, (CX - EAST) / math.cos(t)); c = ch[k]
        rows = [[V(*np.insert(np.array(pt(t, r(t))), 1, y), *(np.array(pt(t, r(t))) * 5 - (EAST * 5 // 32 * 32, 0)), (214, 216, 226)) for t in a] for r in (lambda t: CORE, lambda t: R(t) * .5 + CORE * .5, R)]; c.mesh("asph").grid(face_up(rows))
        if k: q = [[V(*np.insert(np.array(pt(t, r(t))), 1, y - .45), t * 40, r(t) * 4, (150, 152, 166)) for t in a] for r in (lambda t: CORE, R)]; ch[k - 1].mesh("walk").grid(face_up(q)[::-1])
        for s in (1, -1):                                    # what shows of the ring's end beside the opening
            p, q = pt(s * OPEN, CR + CW), (EAST, -s * GAP); wall("walk", *((p, q) if s < 0 else (q, p)), y, y + (TOP if k < 3 else 1.1), (0, 2, 0, 14), (180, 180, 196), .8, ch=c)
        for s in ([1] if k == 3 else []) + ([-1] if k == 0 else []):
            p, q = pt(s * (OPEN + .02), CORE), pt(s * (OPEN + .02), CR + CW); wall("barrier", p, q, y, y + 1.0, (0, 78, 1, 31), (232, 232, 238), .9, n=2, ch=c)
            for t in (.2, .5, .8): m = np.array(p) * (1 - t) + np.array(q) * t; c.glows.append((m[0], y + 1.3, m[1], RED if t != .5 else AMBER, 1.1, 0))
        n = 14; a = np.linspace(0, 2 * np.pi, n + 1); top = y + (4 if k < 3 else 2.6)
        c.mesh("walk").grid([[V(*np.insert(np.array(pt(-t, CORE)), 1, h_), i * 16, v, (196, 198, 212), 1) for i, t in enumerate(a)] for h_, v in ((y, 16), (top, 0))]); c.mesh("flat").grid([[V(*np.insert(np.array(pt(-t, CORE + .07)), 1, h_), c=TONE[k], lit=.3) for t in a] for h_ in (y + 1.0, y + 1.5)])
        for t in (0, math.radians(20), math.radians(-20)) if k < 3 else (0,): p = pt(t, CR); c.glows.append((p[0], y + TOP - .1 if k < 3 else y + 5, p[1], TUBE, 1.6, 1)); light(p[0], y + TOP - .1 if k < 3 else y + 5, p[1], TUBE, 1.2, 8)
        sign(4 if k < 3 else 5, EAST - 1.2, -8 if k < 3 else 8, y + (TOP - 1.05 if k < 3 else 1.2), math.pi / 2, k, 2.4)
        if k < 3: sign(5 if k else 6, EAST - 1.2, 8, y + TOP - 1.05, math.pi / 2, k, 2.4)
        if k == 3: disc("flat", CX, 0, CORE, top, (60, 62, 76), .5, 14); squares[(0, 5, 3)].m[("flat", 0)].patches[-1:], c.mesh("flat").patches.append(squares[(0, 5, 3)].m[("flat", 0)].patches.pop()); c.glows.append((CX, top + 1, 0, RED, 4, 2))
    for k in range(3):
        n = 24; T = np.linspace(0, 1, n + 1); a = OPEN + (2 * np.pi - 2 * OPEN) * T; y = STOREY * (k + T); c = ch[k]
        def strip(mat, r0, r1, y0, y1, per, v, col, lit, back=False):
            for s in range(0, n, 8):
                i = range(s, s + 9); w = (a[1] - a[0]) * (CR + CW); g = [[V(*np.insert(np.array(pt(a[q], r)), 1, y[q] + h_), (q - s) * round(w * per), e, col, lit) for q in i] for r, h_, e in ((r0, y0, v[0]), (r1, y1, v[1]))]; c.mesh(mat).grid(g[::-1] if back else g)
        strip("track", CORE, CR, 0, 0, 5, (0, 25), (224, 224, 236), 1); strip("track", CR, CR + CW, 0, 0, 5, (25, 48), (224, 224, 236), 1); strip("walk", CORE, CR + CW, -.45, -.45, 4, (0, 39), (140, 142, 158), 1, True)
        strip("barrier", CR + CW, CR + CW, 0, 1.05, 8, (31, 1), (232, 232, 238), .9); strip("flat", CR + CW, CR + CW, -.45, 0, 0, (0, 0), (74, 76, 92), .5); strip("flat", CR + CW + .07, CR + CW + .07, .05, .22, 0, (0, 0), TONE[k], 0)
        strip("flat", CORE + .05, CORE + .05, 2.3, 2.5, 0, (0, 0), CYAN if k % 2 else PINK, 0)            # a line of neon along the core, all the way up
        for q in range(2, n, 4): p = pt(a[q], CORE + .4); c.glows.append((p[0], y[q] + 2.4, p[1], CYAN if k % 2 else PINK, 1.3, 0)); p = pt(a[q], CR); light(p[0], y[q] + 3.2, p[1], (240, 230, 255), 1.2, 7)
    for t in np.radians((70, 110, 150, 180, 210, 250, 290)): p = pt(t, CR + CW + .3); post(p[0], p[1], 16, w=.3)
    return ch
coils = coil()

# ---------------------------------------------------------------- the ground between and round the three
G = (120, 124, 140)
def ground(x0, z0, x1, z1, step=16.0, c=G, mat="asph", y=0.0, keep=lambda x, z: True):
    nx, nz = max(1, int(math.ceil((x1 - x0) / step))), max(1, int(math.ceil((z1 - z0) / step))); xs, zs = np.linspace(x0, x1, nx + 1), np.linspace(z0, z1, nz + 1)
    for j in range(nz):
        i = 0
        while i < nx:
            cell = lambda i: any(keep(xs[i + a], zs[j + b]) for a in (0, 1) for b in (0, 1))
            if not cell(i): i += 1; continue
            e = i + 1; q = at((xs[i] + xs[i + 1]) / 2, (zs[j] + zs[j + 1]) / 2).name
            while e < nx and cell(e) and at((xs[e] + xs[e + 1]) / 2, (zs[j] + zs[j + 1]) / 2).name == q: e += 1
            ox, oz = np.floor(xs[i] / 32) * 32, np.floor(zs[j] / 32) * 32; at((xs[i] + xs[i + 1]) / 2, (zs[j] + zs[j + 1]) / 2).mesh(mat).grid(face_up([[V(x, y, z, (x - ox) * 5, (z - oz) * 5, c) for x in xs[i:e + 1]] for z in zs[j:j + 2]])); i = e
ground(X0, Z0, EAST + .5, -HZ - .5, 19); ground(X0, HZ + .5, EAST + .5, Z1, 19); ground(X0, -HZ - .5, GX - HX - .5, HZ + .5, 18)
ground(EAST, -HZ - .5, 0, HZ + .5, 16, keep=lambda x, z: math.hypot(x - CX, z) > CORE); ground(EAST + .5, Z0, 0, -HZ - .5, 19); ground(EAST + .5, HZ + .5, 0, Z1, 19)
TOWN = [(-196, -78, 28, 20, 22, "office"), (-150, -84, 34, 18, 34, "glass"), (-104, -76, 24, 20, 17, "apt"), (-60, -86, 26, 22, 28, "office"), (-190, 82, 30, 20, 18, "apt"), (-144, 86, 24, 20, 30, "office"), (-100, 78, 30, 18, 15, "brick"), (-52, 84, 24, 22, 36, "glass"), (-246, -30, 14, 34, 24, "apt"), (-246, 34, 14, 40, 17, "brick"), (-30, 0, 16, 26, 12, "brick"),
        (-226, -150, 40, 24, 46, "glass"), (-120, -150, 44, 24, 58, "office"), (0, -150, 40, 24, 50, "glass"), (90, -146, 50, 22, 40, "office"), (180, -140, 40, 22, 30, "apt"), (240, -104, 34, 18, 16, "brick"), (292, -110, 30, 20, 24, "office"), (344, -100, 36, 18, 14, "brick"), (370, -40, 14, 50, 12, "conc"), (-226, 150, 40, 24, 40, "office"), (-110, 150, 40, 24, 52, "glass"), (10, 146, 46, 22, 34, "apt"), (100, 140, 44, 22, 26, "office")]
for x, z, w, d, h, m in TOWN:
    c = [(255, 240, 230), (215, 225, 255), (235, 225, 240)][int(x + z) % 3]; q = corners(x, z, w, d)
    for i in range(4): wall(m, q[i], q[(i + 1) % 4], 0, h, (0, round((w if i % 2 == 0 else d) / 4) * 16, 64 - h * 4, 64), dim(c, 1 if i % 2 == 0 else .8), .25)
    flat(x - w / 2, z - d / 2, x + w / 2, z + d / 2, h, (26, 26, 38), 0)
    if h > 28: glow(x, h + 1.5, z, RED, 5, 2)
for x in range(-240, 0, 24):
    for z in (-50, 50): glow(x, 7, z, SODIUM, 2.6, 1); light(x, 6, z, SODIUM, 1.5, 13); post(x, z, 7)

# ---------------------------------------------------------------- the stadium
def stadium():
    inside = lambda x, z: math.hypot(max(abs(x - SX) - (AX - AR), 0), max(abs(z) - (AZ - AR), 0)) < AR + 3
    ground(SX - AX - 2, -AZ - 2, SX + AX + 2, AZ + 2, 8.0, (206, 208, 222), keep=inside)
    E = arena(0, 6.0)[:-1]; N = len(E); E = np.array(E); t = np.roll(E, -1, 0) - np.roll(E, 1, 0); t /= np.linalg.norm(t, axis=1)[:, None]; out = np.stack([t[:, 1], -t[:, 0]], 1); D = lambda i, d: E[i % N] + out[i % N] * d
    S = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(np.concatenate([E, E[:1]]), axis=0), axis=1))]); run = lambda i: S[i % N] + (S[-1] if i >= N else 0)
    def sheet(mat, i0, i1, a, b, per, v, c, lit=0.0, detail=ALWAYS, flip=False):
        """from (d, y) to (d, y), along the edge from one point to another"""
        u0 = round(run(i0) * per / 64) * 64; g = [[V(*np.insert(D(i, d), 1, y), run(i) * per - u0, e, c, lit) for i in range(i0, i1 + 1)] for (d, y), e in ((a, v[0]), (b, v[1]))]; at(*D((i0 + i1) // 2, 6)).mesh(mat, detail).grid(g)
    gates = [i for i in range(N) if abs(E[i][1]) < 8.5]                   # both ends are lower: that is where the screens hang
    k = 0
    for i in range(0, N, 3):
        j = min(N, i + 3); mid = D((i + j) // 2, 0); low = abs(mid[1]) < 10 and abs(mid[0] - SX) > 40
        sheet("barrier", i, j, (0, 0), (0, 1.1), 8, (31, 1), (232, 232, 238), .85); sheet(("spona", "sponb", "sponc")[k // 1 % 3], i, j, (.25, 1.1), (.25, 2.3), 13.4, ((15.5, .5) if k % 2 else (31.5, 16.5)), W3, 0)
        sheet("flat", i, j, (0, 1.1), (.25, 1.1), 0, (0, 0), (150, 152, 164), .7)
        sheet("flat", i, j, (.25, 2.3), (.6, 2.3), 0, (0, 0), (96, 98, 112), .7)
        sheet("stand", i, j, (.6, 2.3), (9.5, 6.6), 9, (96, 0), (236, 226, 230), .3); sheet("flat", i, j, (9.5, 6.6), (9.5, 7.6), 0, (0, 0), (60, 64, 88), .4); sheet("flat", i, j, (9.45, 7.3), (9.45, 7.6), 0, (0, 0), CYAN if k % 2 else PINK, 0)
        if not low:
            sheet("stand", i, j, (10.5, 7.6), (20, 14.4), 9, (128, 0), (214, 206, 214), .3); sheet("flat", i, j, (20, 14.4), (20, 19), 0, (0, 0), (34, 36, 54), .3)
            sheet("flat", i, j, (8, 18.4), (21, 19.4), 0, (0, 0), (52, 56, 76), .35); sheet("flat", i, j, (8, 18.1), (8, 18.7), 0, (0, 0), (255, 226, 150) if k % 2 else (130, 230, 255), 0)
            m = D((i + j) // 2, 8); glow(m[0], 18.2, m[1], TUBE, 2.0, 1); wall("conc", D(j, 21), D(i, 21), 0, 19.4, (0, 96, 0, 78), (190, 190, 214), .3)
        else: wall("conc", D(j, 10.6), D(i, 10.6), 0, 7.6, (0, 96, 0, 30), (190, 190, 214), .3)
        k += 1
    for s in (1, -1):                                       # the screens
        x = SX + s * (AX + 13); l, r = ((x, -11), (x, 11)) if s > 0 else ((x, 11), (x, -11)); wall("banner" if s > 0 else "boarda", l, r, 8.5, 19.5, (.5, 63.5, .5, 31.5), W3, 0); wall("flat", (x + s * .9, r[1] * 1.05), (x + s * .9, l[1] * 1.05), 8.0, 20, (0, 0, 0, 0), (36, 38, 52), .3)          # the picture, and well behind it what holds it
    for sx in (1, -1):                                       # floodlights on four masts
        for sz in (1, -1):
            x, z = SX + sx * 56, sz * 50; post(x, z, 27, w=.5, c=(110, 112, 126)); d = np.array([-sx * .75, -sz * .66]); r = np.array([-d[1], d[0]]) * 4.2
            wall("flat", (x - r[0], z - r[1]), (x + r[0], z + r[1]), 25, 30, (0, 0, 0, 0), (255, 255, 250), 0); wall("flat", (x + r[0] - d[0] * .1, z + r[1] - d[1] * .1), (x - r[0] - d[0] * .1, z - r[1] - d[1] * .1), 24.6, 30.4, (0, 0, 0, 0), (60, 62, 76), .3)
            for q in (-.6, 0, .6): glow(x + r[0] * q + d[0] * .4, 27.5, z + r[1] * q + d[1] * .4, (240, 244, 255), 7, 1)
            light(SX + sx * 34, 14, sz * 22, (226, 232, 255), 1.75, 26)
    light(SX, 15, 0, (226, 232, 255), 1.4, 24)
    # paint on the floor: rings round what there is to go round, and the line
    for x, r in ((SX, 9.5), (SX - 33, 6.6), (SX + 33, 6.6)):
        for a in range(4): A = np.linspace(a * np.pi / 2, (a + 1) * np.pi / 2, 7); paint([(x + r * math.cos(t), r * math.sin(t)) for t in A], .3, (255, 220, 90) if x == SX else (236, 236, 240))
    for x, z, r in KERBS:                                    # tires, tied together
        ring("kerb", x, z, r, 0, .55, W3, .8, 14, 6, 1, 14); ring("flat", x, z, r - .15, .55, 1.0, (28, 28, 36), .8, 14); disc("flat", x, z, r - .15, 1.0, (44, 44, 54), .8, 14); post(x, z, 5.5, 1, w=.1); glow(x, 5.7, z, AMBER, 2.2, 1); light(x, 5, z, AMBER, .6, 9)
    x, z, r = STATUE
    ring("kerb", x, z, r, 0, .6, W3, .8, 18, 5, 1, 14); disc("flat", x, z, r, .6, (70, 74, 96), .8, 18); ring("walk", x, z, 3.0, .6, 2.4, (190, 192, 206), .8, 10); disc("flat", x, z, 3.0, 2.4, (90, 94, 112), .8, 10)
    for a in range(4): b = a * math.pi / 2; p = np.array([x + math.sin(b) * 2.95, z + math.cos(b) * 2.95]); q = np.array([math.cos(b), -math.sin(b)]) * 1.5; wall("banner", p - q, p + q, .8, 2.3, (.5, 63.5, .5, 31.5), W3, 0, NEAR)
    ch = at(x, z); H = 8.2; sun = np.array([.45, .75, .48])
    for corner, col, one in rooster(9):
        P = np.array(corner); n = np.cross(P[1] - P[0], P[3] - P[0]); n = n / (np.linalg.norm(n) + 1e-9); s = float(n @ sun); s = s if one else abs(s); gold = np.array([196, 140, 38]) * (.55 + .45 * max(0, s)) + np.array([255, 236, 160]) * max(0, s) ** 3 * .6 + np.array([40, 40, 90]) * max(0, -s)
        if col == (214, 30, 40): gold = np.array([230, 60, 46]) * (.7 + .3 * abs(s))
        ch.mesh("flat").quad(*[V(x + p[0] * H, 2.4 + p[1] * H, z + p[2] * H, c=tuple(np.clip(gold, 0, 255).astype(int)), lit=0) for p in P])
    for a in range(3): b = a * 2.09 + .5; glow(x + 4.4 * math.sin(b), .9, z + 4.4 * math.cos(b), (255, 206, 110), 1.6, 0)
    ground(0, -112, 146 + 14, -48, 20); ground(0, 48, 160, 112, 20); ground(-1, -48, 8, 48, 16); ground(132, -48, 160, 48, 16)
stadium()

# ---------------------------------------------------------------- the container yard
STEEL = [(210, 60, 50), (50, 100, 200), (240, 150, 40), (60, 160, 110), (210, 210, 216), (150, 70, 160), (230, 200, 60), (70, 170, 200), (150, 80, 50)]
def stack(x, z, h, k=0, near=False):
    L, W, H = 12.3, 2.475, 2.6; up = {}
    for i in range(2):
        for j in range(4): up[i, j] = max(1, h - int(rng.random() < .45) - int(rng.random() < .15))
    if near: 
        for j in range(4): up[0, j] = up[1, j] = h
    top = lambda i, j: up.get((i, j), 0)
    for (i, j), n in up.items():
        x0, x1, z0, z1 = x + (i - 1) * L + .04, x + i * L - .04, z + (j - 2) * W + .03, z + (j - 1) * W - .03; m = at(x + (i - .5) * L, z); m = m.mesh("crate")
        for q in range(n):
            c = STEEL[rng.integers(len(STEEL))]; y0, y1 = q * H, (q + 1) * H; f = lambda a, b, uv, s: m.grid([[V(a[0], y0, a[1], uv[0], uv[3], dim(c, s)), V(b[0], y0, b[1], uv[1], uv[3], dim(c, s))], [V(a[0], y1, a[1], uv[0], uv[2], dim(c, s)), V(b[0], y1, b[1], uv[1], uv[2], dim(c, s))]])
            if top(i, j + 1) <= q: f((x0, z1), (x1, z1), (.5, 63.5, .5, 31.5), 1)
            if top(i, j - 1) <= q: f((x1, z0), (x0, z0), (.5, 63.5, .5, 31.5), 1)
            if top(i + 1, j) <= q: f((x1, z1), (x1, z0), (.5, 31.5, 32.5, 63.5), .85)
            if top(i - 1, j) <= q: f((x0, z0), (x0, z1), (.5, 31.5, 32.5, 63.5), .85)
        m.grid(face_up([[V(a, n * H, b, (a - x0) * 5 % 62 + 0, 34 + (b - z0) * 11, dim(c, .8), .7) for a in (x0, x1)] for b in (z0, z1)]))
def yard():
    x0, x1 = DX - YX, DX + YX; ground(x0, YN, x1, YS, 9.0, (196, 200, 214)); ground(160, -112, 384, YN, 20); ground(160, YN, x0, YS, 15); ground(x1, YN, 384, YS, 17)
    for x, z, h in BLOCKS: stack(x, z, h)
    for x, z, h in ((DX - 57, -70, 4), (DX - 20, -72, 5), (DX + 22, -70, 3), (DX + 58, -71, 5), (DX - 97, -30, 3), (DX - 97, 10, 4), (DX + 97, -28, 4), (DX + 97, 20, 3)): stack(x, z, h)
    P = [(x0, YS), (x1, YS), (x1, YN), (x0, YN)]
    for i in range(4):
        a, b = P[i], P[(i + 1) % 4]; run_wall("barrier", a, b, 0, 1.1, 8, 1, 31, (232, 232, 238), .85)
        if i:                                                # a fence with boards on it
            L = math.hypot(b[0] - a[0], b[1] - a[1]); n = int(L // 16); A, B = np.array(a, float), np.array(b, float)
            for q in range(n): p, r = B + (A - B) * (q + .2) / n, B + (A - B) * (q + .8) / n; m = ("sponb", "spona", "sponc")[q % 3]; wall(m, p, r, 1.2, 3.0, (.5, 63.5, .5, 15.5) if q % 2 else (.5, 63.5, 16.5, 31.5), W3, 0)
    # lines: lanes and the numbers' boxes round the blocks
    for x, z, _ in BLOCKS: q = [(x - 13.6, z - 6.2), (x + 13.6, z - 6.2), (x + 13.6, z + 6.2), (x - 13.6, z + 6.2)]; [paint([q[i], q[(i + 1) % 4]], .18, (255, 206, 60)) for i in range(4)]
    for x in np.arange(x0 + 8, x1 - 8, 12): paint([(x, 31.5), (x + 6, 31.5)], .2)
    for x in CRANES:                                         # gantry cranes, over the quay and the water
        c, c2 = ((214, 52, 44), (240, 240, 244)) if x < DX else ((40, 110, 200), (240, 200, 60))
        for a in (-9, 9):
            for z in (39, 59): box(x + a, z, 1.3, 1.3, 0, 22, "flat", c, .55); box(x + a, z, 1.62, 1.62, 0, 1.3, "flat", c2, .7)
            box(x + a, 49, 1.0, 20, 9.0, 10.2, "flat", c, .45); box(x + a, 49, 1.0, 20, 20.6, 22, "flat", c, .35)
        for z in (39, 59): box(x, z, 18, 1.0, 20.6, 22, "flat", c, .35); box(x, z, 18, .8, 8.8, 9.8, "flat", c, .45)
        for a in (-3, 3): box(x + a, 66, .8, 76, 22, 23.4, "flat", c, .3)
        box(x, 34, 8, 6, 22.6, 26, "flat", c2, .35); box(x, 52, 5, 4, 19.4, 22, "flat", (60, 66, 84), .4)
        for a in (-2, 2): post(x + a, 52, 19.4, 12.6, w=.05)
        box(x, 52, 12.2, 2.5, 10, 12.6, "crate", STEEL[2 if x < DX else 3], .6, 64 / 12.2, .5, 31.5, (150, 100, 40)); flat(x - 6.1, 50.75, x + 6.1, 53.25, 10, (60, 58, 66), .4, under=True); glow(x, 23.8, 103, RED, 3, 2); glow(x, 26.6, 34, RED, 3, 2)
        for a, z in ((-9, 40.5), (9, 40.5), (-9, 57.5), (9, 57.5)): glow(x + a, 19.6, z, WHITE, 3.4, 1)
        light(x, 9, 48, (222, 232, 255), 1.9, 20)
    x, z, r = MAST; ring("kerb", x, z, r, 0, .6, W3, .8, 12, 6, 1, 14); ring("walk", x, z, r - .3, .6, 1.7, (190, 192, 206), .9, 10); disc("flat", x, z, r - .3, 1.7, (90, 94, 112), .8, 10); post(x, z, 17, 1.7, w=.3); light(x, 11, z, SODIUM, 2.0, 22); ring("flat", x, z, 1.8, 16.4, 17.0, (255, 236, 200), 0, 8)
    for a in range(4): glow(x + 1.9 * math.sin(a * 1.57), 16.6, z + 1.9 * math.cos(a * 1.57), SODIUM, 3.6, 1)
    for x, z in ((-38, -23.5), (38, -23.5), (-74, 3.5), (-38, 3.5), (0, -48), (74, 3.5), (0, 27), (-74, 32), (74, 34), (-70, -48), (70, -48)): glow(DX + x + 4, 11, z + 8, SODIUM, 3.2, 1); light(DX + x, 8, z, SODIUM, 1.5, 15)
    # the ship at the quay, and the bay
    hull, z0, z1 = (34, 44, 84), YS + 6, YS + 30; X = [DX - 74, DX - 62, DX + 66, DX + 84]
    at(DX, 90); m = lambda x: at(x, 90)
    for a, b, za, zb in ((X[0], X[1], z0 + 3, z0), (X[1], DX - 20, z0, z0), (DX - 20, DX + 22, z0, z0), (DX + 22, X[2], z0, z0), (X[2], X[3], z0, z0 + 11)):
        for lo, up, c in ((-1.4, 1.2, (120, 34, 36)), (1.2, 7.5, hull)): m((a + b) / 2).mesh("flat").quad(V(b, lo, zb, c=c, lit=.4), V(a, lo, za, c=c, lit=.4), V(a, up, za - .6, c=c, lit=.4), V(b, up, zb - .6, c=c, lit=.4))
    flat(X[1], z0, X[2], z1, 7.4, (70, 74, 92), .4); wall("flat", (X[2], z0), (X[1], z0), 7.4, 7.9, (0, 0, 0, 0), (240, 240, 244), .2)
    for i, x in enumerate(np.arange(X[1] + 26, X[2] - 6, 25.6)): squares_before = None; k = 0; lift(lambda: stack(x + 0, z0 + 7, 2 + i % 3), 7.4)
    box(X[1] + 5, z0 + 11, 9, 20, 7.4, 24, "apt", (250, 246, 240), .1, 4, 0, 64, (60, 64, 84)); glow(X[1] + 5, 26, z0 + 11, RED, 4, 2)
    for i in range(4): wall("water", (0, 0), (1, 0), 0, 0, (0, 0, 0, 0)) if False else None
    for a in np.arange(X0 + 384 + 32, 384, 32):
        for z in (YS + 1, 96, 140, 200): e = {YS + 1: 96, 96: 140, 140: 200, 200: 320}[z]; at(a + 16, z + 1).mesh("water").grid(face_up([[V(p, -1.4, q, c=(20, 34, 60), lit=0) for p in (a, a + 32)] for q in (z, e)]))
    run_wall("walk", (160, YS + 1), (384, YS + 1), -1.6, 0, 4, 0, 6, (150, 152, 166), .5, 32)
def lift(f, y):
    """what f builds, that much higher"""
    was = {(k, m): len(M.patches) for k, c in squares.items() for m, M in c.m.items()}; f()
    for k, c in squares.items():
        for m, M in c.m.items():
            for vl, _ in M.patches[was.get((k, m), 0):]:
                for v in vl: v[1] += y
yard()

# ---------------------------------------------------------------- the barriers of every course in the stadium: chunks of their own, of which the game shows one course at a time
courses, COURSE_AT, COURSE_RUNS = [], [0], []
def barriers(run, mine):
    n = len(run) - 1; t = np.gradient(run, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; side = np.stack([-t[:, 1], t[:, 0]], 1); loop = np.linalg.norm(run[0] - run[-1]) < .1
    if loop: side[0] = side[-1] = (side[0] + side[-1]) / np.linalg.norm(side[0] + side[-1])
    for i in range(0, n, 6):
        j = min(n, i + 6); mid = run[(i + j) // 2]; host = at(*mid); c = mine.setdefault(host.name, Chunk(host.name + "c")); c.host = host; K = range(i, j + 1); m = c.mesh("barrier")
        for s, order in ((1, K), (-1, K[::-1])): m.grid([[V(*np.insert(run[k] + side[k] * s * w, 1, y), abs(k - i) * 32, v, (232, 232, 238), .85) for k in order] for w, y, v in ((.32, 0, 31), (.13, .95, 2))])
        c.mesh("flat").grid(face_up([[V(*np.insert(run[k] + side[k] * w, 1, .95), 0, 0, (190, 190, 200), .85) for k in K] for w in (-.13, .13)]))
        for k in range(i, j, 4): p = (run[k] + run[k + 1]) / 2; c.glows.append((p[0], 1.12, p[1], AMBER, .8, 1))
    if not loop:
        for k, d in ((0, -1), (n, 1)): p, q = run[k] + side[k] * .3 * d, run[k] - side[k] * .3 * d; c = mine[at(*run[max(0, min(n, (k // 6 * 6 + min(n, k // 6 * 6 + 6)) // 2)) if k < n else ((n - 1) // 6 * 6 + n) // 2]).name]; c.mesh("flat").grid([[V(*np.insert(e, 1, y), 0, 0, (200, 60, 50), .85) for e in (p, q)] for y in (0, .95)])
ROUTES = routes() if __name__ == "__main__" else {}
for name in B if ROUTES else ():
    mine = {}; runs = course(ROUTES[name][0]); COURSE_RUNS.append(runs)
    for run in runs: barriers(run, mine)
    courses += mine.values(); COURSE_AT.append(len(courses))

# ================================================================ pack it
def EYES(k):
    y = STOREY * k; out = []
    if k: X, Z = np.arange(GX - HX - 3, CX + CR + CW + 2, 4.0), np.arange(-HZ - 3, HZ + 3.1, 4.0)
    else: X, Z = np.arange(GX - HX - 3, DX + YX + 3, 4.0), np.arange(-62, 72, 4.0)
    for x in X:
        for z in Z:
            if k and x > EAST + 1 and abs(z) > CR + CW + 1: continue
            for h in (.5, 1.6, 2.9, 3.8) + ((5.5, 8.0) if k == 3 or x > -10 else ()): out.append((x, y + h, z))
    return out
if __name__ == "__main__":
    chunks = [c for c in [squares[k] for k in sorted(squares)] + coils if c.m]; before = len(chunks); chunks += courses
    lit = lambda v, l: v[0] > -62 or l[1] > STOREY * 3 + 4.5 and v[1] > 11.9 or l[1] > STOREY * 3 + 4.5 and v[0] < X0 or (l[1] - 3.75 < v[1] < l[1] + .25) or (l[1] == 6 and (abs(v[2]) > HZ or v[0] < GX - HX))
    W = world.World(chunks=chunks, lights=lights, lit=lit, x0=X0, z0=Z0, x1=X1, z1=Z1, LEVELS=[STOREY * k for k in range(LEVELS)], EYES=EYES, height=lambda x, z: np.zeros_like(np.asarray(x, float)), rects=[(a + k * STRIDE, b, c + k * STRIDE, d) for k in range(LEVELS) for a, b, c, d in rects[k]], circles=[(x + k * STRIDE, z, r) for k in range(LEVELS) for x, z, r in circles[k]], ambient=(52, 54, 88.0))
    world.write_levels(W, ROOT + "/assets/data/drift.bin")

    M = 3; Wm, Hm = int((X1 - X0) / M) // 8 * 8, int((Z1 - Z0) / M) + 1; K = 4; im = Image.new("L", (Wm * K, Hm * K)); d = ImageDraw.Draw(im); T = lambda L: [((x - X0) / M * K, (z - Z0) / M * K) for x, z in L]
    d.rectangle(T([(GX - HX, -HZ), (GX + HX, HZ)]), fill=130, outline=255, width=K); d.ellipse(T([(CX - CR - CW, -CR - CW), (CX + CR + CW, CR + CW)]), fill=130, outline=255, width=K); d.ellipse(T([(CX - CORE, -CORE), (CX + CORE, CORE)]), fill=0)
    for a, b in ISLES.values(): d.rectangle(T([(GX + a, -5), (GX + b, 5)]), fill=60)
    d.polygon(T(arena()), fill=130); d.line(T(arena()), fill=255, width=K)
    for x, z, r in (STATUE, *KERBS): d.ellipse(T([(x - r, z - r), (x + r, z + r)]), fill=255 if r > 4 else 60)
    d.rectangle(T([(DX - YX, YN), (DX + YX, YS)]), fill=130, outline=255, width=K)
    for x, z, _ in BLOCKS: d.rectangle(T([(x - BW / 2, z - BD / 2), (x + BW / 2, z + BD / 2)]), fill=40)
    a = np.array(im.resize((Wm, Hm), Image.BOX)); Image.fromarray(np.dstack([np.full_like(a, 235), a]), "LA").save(ROOT + "/assets/gfx/driftmap.ia8.png"); print("map", Wm, Hm)

    with open(ROOT + "/src/drift_deck.h", "w") as f:
        f.write("/* made by tools/gen_drift.py: the parking garage in numbers, see tools/drift_plan.py. A ramp a level, by its foot and head; and the coil that goes all the way up */\n")
        f.write("enum { DRIFT_LEVELS = %d };\n" % LEVELS + "".join("#define DRIFT_%s %.4ff\n" % q for q in (("STOREY", STOREY), ("STRIDE", STRIDE), ("EAST", CX + 20), ("RAMP_W", RAMP_W), ("COIL_X", CX), ("COIL_R", CR), ("COIL_W", CW), ("COIL_OPEN", OPEN), ("ROOM", TOP))))
        f.write("static const float DRIFT_RAMP[][2] = { " + ", ".join("{ %.1ff, %.1ff }" % ramp(k) for k in range(3)) + " };\n")
    with open(ROOT + "/src/drift_course.h", "w") as f:
        E = [(a, b) for runs in COURSE_RUNS for run in runs for a, b in zip(run, run[1:])]; first = np.cumsum([0] + [sum(len(r) - 1 for r in runs) for runs in COURSE_RUNS])
        f.write("/* made by tools/gen_drift.py: the barriers in the stadium, a course for every race there. In which chunks of drift.bin they are, and each piece from end to end, in 1/16 m */\n")
        f.write("static const short COURSE_CHUNK[] = { " + ", ".join(str(before + k) for k in COURSE_AT) + " };\nstatic const short COURSE_FROM[] = { " + ", ".join(map(str, first)) + " };\nstatic const short COURSE_PIECE[][4] = {\n")
        for k in range(0, len(E), 8): f.write("    " + " ".join("{ %d, %d, %d, %d }," % tuple(int(round(v * 16)) for v in (*a, *b)) for a, b in E[k:k + 8]) + "\n")
        f.write("};\n"); print("courses", first)
    with open(ROOT + "/src/drift_line.h", "w") as f:
        w = lambda s: f.write(s + "\n"); w("/* made by tools/gen_drift.py: the routes of the races on the drift grounds, a point every 4 m or so, in 1/16 m */")
        start, pts = [0], []
        for L, k, half in ROUTES.values(): n = max(2, int(round(len(L) / 4))); pts += [L[int(round(i))] for i in np.linspace(0, len(L) - 1, n + 1)]; start.append(len(pts))
        open(ROOT + "/src/drift_names.h", "w").write("/* made by tools/gen_drift.py: the routes of the drift grounds; the garage's first, then the stadium's, then the yard's */\nenum { " + ", ".join("DL_" + n for n in ROUTES) + ", DRIFT_SECTIONS };\n")
        w("static const net_road_t DRIFT_ROAD[] = { " + ", ".join("{ %d, %d, %d, %.1ff }" % (2 * i, 2 * i + 1, 3, h) for i, (_, _, h) in enumerate(ROUTES.values())) + " };")
        w("static const float DRIFT_BEGINS[] = { " + ", ".join("%.1ff" % (STOREY * k) for _, k, _ in ROUTES.values()) + " };       /* how high each begins */")
        w("static const short DRIFT_FROM[] = { " + ", ".join(map(str, start)) + " };\nstatic const short DRIFT_LINE[][2] = {")
        for k in range(0, len(pts), 12): w("    " + " ".join("{ %d, %d }," % (round(p[0] * 16), round(p[1] * 16)) for p in pts[k:k + 12]))
        w("};")
