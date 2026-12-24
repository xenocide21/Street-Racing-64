#!/usr/bin/env python3
"""Builds the city: streets, buildings, signs, lamps, baked street lighting,
colliders, the road network and the table of what can be seen from where.
Writes assets/data/city.bin and assets/gfx/map.ia8.png. Units: metres here,
1/16 m in the file. x is east, z is south, y is up."""
import os, struct, sys
import multiprocessing as mp
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh, Packer, MAT, MATS

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(1964)
SC = 16
XS = [-400, -285, -140, 0, 120, 255, 380]                 # street centre lines
ZS = [-340, -225, -110, 20, 145, 250, 350]
AVE_X, AVE_Z = 3, 3
NX, NZ = len(XS), len(ZS)
R = 62.0                                                  # ring road corner radius
WALK, CURB = 5.0, 0.125
# a shop stands in the middle of its lot, facing north: texture, colour of its light. src/game.c has the markers
SHOPS = {(1, 4): ("garage", (255, 60, 45)), (4, 1): ("dealer", (90, 170, 255)), (5, 3): ("body", (255, 90, 200)), (0, 2): ("chroma", (80, 255, 170)), (3, 5): ("bassline", (150, 90, 255))}
PARKING, PARK = set(SHOPS), {(2, 4)}
def hwx(i): return 11.0 if i in (0, NX - 1, AVE_X) else 7.5
def hwz(j): return 11.0 if j in (0, NZ - 1, AVE_Z) else 7.5
def is_corner(i, j): return i in (0, NX - 1) and j in (0, NZ - 1)

GREY = (200, 200, 200)
chunks, lights, rects, circles = [], [], [], []

class Chunk:
    def __init__(self, name): self.name = name; self.m = {}; self.glows = []; self.detail = set(); chunks.append(self)
    def mesh(self, mat, detail=False):
        return self.m.setdefault((mat, detail), Mesh())

def V(x, y, z, u=0, v=0, c=GREY, lit=1.0):
    """a vertex; its colour is multiplied by the baked light (lit = how much of it)"""
    return [x, y, z, u, v, (*c, 255), (0, 1, 0), lit]

def ground(ch, mat, x0, z0, x1, z1, y=0.0, step=9.0, uv=None, c=GREY, cols=None):
    """flat rectangle seen from above"""
    nx = cols or max(1, int(round((x1 - x0) / step))); nz = max(1, int(round((z1 - z0) / step)))
    uv = uv or (lambda x, z: ((x - x0) * 4, (z - z0) * 4))
    xs, zs = np.linspace(x0, x1, nx + 1), np.linspace(z1, z0, nz + 1)
    if nx > 12:
        mid = xs[nx // 2]; ground(ch, mat, x0, z0, mid, z1, y, step, uv, c); ground(ch, mat, mid, z0, x1, z1, y, step, uv, c); return
    ch.mesh(mat).grid([[V(x, y, z, *uv(x, z), c) for x in xs] for z in zs])

def wall(ch, mat, p0, p1, y0, y1, uv, c0, c1, lit=(1, 1), detail=False, n=1):
    """upright rectangle; p0 is its left end as seen from the front; uv = (u0, u1, v at y1, v at y0)"""
    u0, u1, vt, vb = uv; ts = np.linspace(0, 1, n + 1)
    f = lambda t, y, v, c, l: V(p0[0] + (p1[0] - p0[0]) * t, y, p0[1] + (p1[1] - p0[1]) * t, u0 + (u1 - u0) * t, v, c, l)
    ch.mesh(mat, detail).grid([[f(t, y0, vb, c0, lit[0]) for t in ts], [f(t, y1, vt, c1, lit[1]) for t in ts]])

def light(x, y, z, col, power, rad): lights.append((x, y, z, *col, power, rad))
SODIUM = (255, 176, 92)

# ---------------------------------------------------------------- streets
def road_len(ch, axis, c, hw, a, b):
    """a road along `axis` from a to b with its centre line at c, zebra crossings at the ends"""
    mat = "road4" if hw > 9 else "road2"; zc = 3.0
    ends = [(a, a + zc), (b - zc, b)]
    n = max(2, int(round((b - a - 2 * zc) / 9.5))); al = np.linspace(a + zc, b - zc, n + 1)
    lat = np.linspace(-hw, hw, 5)
    if axis == "z":
        ch.mesh(mat).grid([[V(c + s, 0, t, s / hw * 64, (t - a) * 4) for s in lat] for t in al[::-1]])
        for e0, e1 in ends: ch.mesh("xwalk").grid([[V(c + s, 0, t, (t - e0) / zc * 26, s * 16) for s in lat] for t in (e1, e0)])
    else:
        ch.mesh(mat).grid([[V(t, 0, c - s, -s / hw * 64, (t - a) * 4) for s in lat] for t in al[::-1]])
        for e0, e1 in ends: ch.mesh("xwalk").grid([[V(t, 0, c - s, (t - e0) / zc * 26, s * 16) for s in lat] for t in (e1, e0)])

def lamp(ch, x, z, dx, dz, arm=2.2, h=7.6):
    """street lamp leaning over the road in direction (dx, dz)"""
    m = ch.mesh("flat", True); c0, c1 = (70, 66, 74), (120, 104, 90)
    for ax, az in ((.09, 0), (0, .09)):
        m.quad(V(x - ax, 0, z - az, 0, 0, c0, .3), V(x + ax, 0, z + az, 0, 0, c0, .3), V(x + ax, h, z + az, 0, 0, c1, .3), V(x - ax, h, z - az, 0, 0, c1, .3))
    ex, ez = x + dx * arm, z + dz * arm; px, pz = -dz * .18, dx * .18
    m.quad(V(x - px, h, z - pz, 0, 0, c1, .3), V(x + px, h, z + pz, 0, 0, c1, .3), V(ex + px, h + .3, ez + pz, 0, 0, c1, .3), V(ex - px, h + .3, ez - pz, 0, 0, c1, .3))
    e2x, e2z = ex + dx * .9, ez + dz * .9
    m.quad(V(ex - px, h + .24, ez - pz, 0, 0, (255, 232, 190), 0), V(ex + px, h + .24, ez + pz, 0, 0, (255, 232, 190), 0), V(e2x + px, h + .28, e2z + pz, 0, 0, (255, 232, 190), 0), V(e2x - px, h + .28, e2z - pz, 0, 0, (255, 232, 190), 0))
    ch.glows.append((ex + dx * .5, h + .1, ez + dz * .5, SODIUM, 2.6, 1)); light(ex + dx * 1.5, h, ez + dz * 1.5, SODIUM, 1.5, 9.5)
    circles.append((x, z, .22))

def tree(ch, x, z):
    m = ch.mesh("tree", True); s = rng.uniform(.85, 1.2); h, w = 7.2 * s, 1.8 * s; c = (210, 210, 210)
    for ax, az in ((w, 0), (0, w)):
        m.quad(V(x - ax, 0, z - az, 0, 63, c), V(x + ax, 0, z + az, 32, 63, c), V(x + ax, h, z + az, 32, 0, c, .7), V(x - ax, h, z - az, 0, 0, c, .7))
    circles.append((x, z, .3))

# ---------------------------------------------------------------- buildings
KINDS = {  # facade, tints
    "tower": (["glass", "office", "glass"], [(200, 215, 255), (170, 230, 240), (225, 225, 255)]),
    "mid": (["office", "conc", "brick", "apt"], [(255, 240, 230), (215, 220, 255), (240, 215, 215)]),
    "home": (["apt", "brick", "apt"], [(255, 235, 215), (235, 220, 235), (220, 240, 230)]),
    "ware": (["conc", "brick"], [(225, 215, 205), (200, 205, 220)]),
}
NEON = {"neona": [(255, 60, 100), (60, 210, 255), (255, 130, 40), (200, 80, 255)], "neonb": [(70, 255, 130), (255, 220, 60), (255, 90, 200), (90, 130, 255)]}
SHOPGLOW = {"shopa": (255, 190, 130), "shopb": (240, 130, 210), "shopc": (190, 170, 255)}
SIDES = {"s": (0, 1), "e": (1, 0), "n": (0, -1), "w": (-1, 0)}
buildings = []

def district(x, z):
    if x > -30 and z < 60 and x < 300 and z > -260: return "down"
    if z > 60 and x > 60: return "ware" if x > 255 else "neon"
    if x < -260: return "ware" if z < 0 else "home"
    return "neon" if abs(z - 20) < 90 else "home"

def building(ch, x0, z0, x1, z1, front, dist):
    r = rng.random
    if dist == "down": kind = "tower" if r() < .6 else "mid"; h = rng.uniform(44, 118) if kind == "tower" else rng.uniform(20, 44)
    elif dist == "neon": kind = "mid"; h = rng.uniform(14, 36)
    elif dist == "home": kind = "home"; h = rng.uniform(12, 28)
    else: kind = "ware"; h = rng.uniform(8, 15)
    h = 4.5 + round((h - 4.5) / 4) * 4
    f, t = KINDS[kind]
    buildings.append(dict(ch=ch, r=(x0, z0, x1, z1), h=h, front=front, dist=dist, fac=f[rng.integers(len(f))], tint=t[rng.integers(len(t))]))
    rects.append((x0, z0, x1, z1))

def height_at(x, z, skip=None):
    h = 0
    for b in BGRID.get((int(x // 20), int(z // 20)), ()):
        q = b["r"]
        if b is not skip and q[0] <= x <= q[2] and q[1] <= z <= q[3]: h = max(h, b["h"])
    return h

def finish_building(b):
    if b.get("done"): return
    x0, z0, x1, z1 = b["r"]; h, ch, tint = b["h"], b["ch"], b["tint"]
    ends = {"s": ((x0, z1), (x1, z1)), "e": ((x1, z1), (x1, z0)), "n": ((x1, z0), (x0, z0)), "w": ((x0, z0), (x0, z1))}
    shop = b["dist"] in ("neon", "down") or rng.random() < .25
    uoff = int(rng.integers(0, 4)) * 16
    for s, (p, q) in ends.items():
        dx, dz = SIDES[s]; L = abs(p[0] - q[0]) + abs(p[1] - q[1])
        pts = [(p[0] + (q[0] - p[0]) * t + dx * 1.0, p[1] + (q[1] - p[1]) * t + dz * 1.0) for t in (.04, .25, .5, .75, .96)]
        low = min(height_at(x, z, b) for x, z in pts); onroad = any(street_side(x, z) for x, z in pts)
        if low >= h: continue
        y0 = max(low, 0 if onroad else 7.0)
        if y0 >= h: continue
        front = s in b["front"]; dim = 1.0 if front else .72
        top = tuple(int(c * (.62 if h > 40 else .74) * dim) for c in tint); bot = tuple(int(c * dim) for c in tint)
        if y0 < 4.5:
            if front and shop:
                mat = ["shopa", "shopb", "shopc"][rng.integers(3)]; o = int(rng.integers(2)) * 32
                wall(ch, mat, p, q, 0, 4.5, (o, o + round(L / 8) * 32, 0, 31.5), (255, 255, 255), (255, 255, 255), (0, 0))
                gl = SHOPGLOW[mat]; n = max(1, round(L / 12))
                for k in range(n):
                    t = (k + .5) / n; light(p[0] + (q[0] - p[0]) * t + dx * 1.2, 2.4, p[1] + (q[1] - p[1]) * t + dz * 1.2, gl, .85, 5.5)
            else: wall(ch, "conc", p, q, 0, 4.5, (0, round(L / 4) * 16, 46, 62), tint, tint, (1, 1), n=max(1, round(L / 14)))
            y0 = 4.5
        wall(ch, b["fac"], p, q, y0, h, (uoff, uoff + round(L / 4) * 16, 0, (h - y0) * 4), bot, top, (.55 if front else .35, 0))
        if front and b["dist"] in ("neon", "down") and h > 13:
            for k in range(1 + (L > 22 and b["dist"] == "neon")):      # blade signs over the pavement
                if rng.random() > (.8 if b["dist"] == "neon" else .4): continue
                atlas = ["neona", "neonb"][rng.integers(2)]; row = int(rng.integers(4)); col = NEON[atlas][row]
                t = rng.uniform(.1, .42) + .45 * k; bx, bz = p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t; w, y, hh = 1.9, 5.2, min(7.4, h - 5.5)
                a, c = (bx + dx * .15, bz + dz * .15), (bx + dx * (w + .15), bz + dz * (w + .15)); m = ch.mesh(atlas); v0, v1 = row * 16 + .5, row * 16 + 15.5; W3 = (255, 255, 255)
                for l, e in ((a, c), (c, a)):        # letters read downwards, on both faces
                    m.quad(V(l[0], y, l[1], 63.5, v1, W3, 0), V(e[0], y, e[1], 63.5, v0, W3, 0), V(e[0], y + hh, e[1], .5, v0, W3, 0), V(l[0], y + hh, l[1], .5, v1, W3, 0))
                ch.glows.append((bx + dx * 1.2, y + hh / 2, bz + dz * 1.2, col, 5.2, 0)); light(bx + dx * 2.4, 5, bz + dz * 2.4, col, 1.25, 7.5)
        if front and b["dist"] == "neon" and h > 9 and rng.random() < .5:  # a flat sign over the shop
            atlas = ["neona", "neonb"][rng.integers(2)]; row = int(rng.integers(4)); col = NEON[atlas][row]; mx, mz = (p[0] + q[0]) / 2 + dx * .2, (p[1] + q[1]) / 2 + dz * .2
            ux, uz = (q[0] - p[0]) / L * 4.6, (q[1] - p[1]) / L * 4.6; W3 = (255, 255, 255)
            wall(ch, atlas, (mx - ux, mz - uz), (mx + ux, mz + uz), 5.0, 7.3, (.5, 63.5, row * 16 + .5, row * 16 + 15.5), W3, W3, (0, 0)); light(mx + dx * 2, 4.5, mz + dz * 2, col, 1.1, 7)
        if front and 12 < h < 34 and L >= 16 and rng.random() < .3:       # rooftop billboard
            mx, mz = (p[0] + q[0]) / 2, (p[1] + q[1]) / 2; ux, uz = (q[0] - p[0]) / L * 7, (q[1] - p[1]) / L * 7; W3 = (255, 255, 255)
            wall(ch, ["boarda", "boardb"][rng.integers(2)], (mx - ux, mz - uz), (mx + ux, mz + uz), h + .6, h + 7.6, (.5, 63.5, .5, 31.5), W3, W3, (0, 0))
    if h > 70: ch.glows.append(((x0 + x1) / 2, h + 1, (z0 + z1) / 2, (255, 40, 40), 6, 2))

def row(ch, a, b, make, dist, lens=(16, 24, 24, 32)):
    """fills [a, b] with buildings side by side"""
    x = a
    while b - x >= 12:
        w = float(lens[rng.integers(len(lens))])
        if b - x - w < 12: w = b - x
        make(x, x + w); x += w

def pavement(ch, x0, z0, x1, z1, sides, y=CURB):
    ground(ch, "walk", x0, z0, x1, z1, y, 9, uv=lambda x, z: ((x - x0) * 8, (z - z0) * 8), cols=max(1, int(round((x1 - x0) / 9))), c=(215, 215, 220))
    for s in sides:                          # kerb faces
        p, q = {"s": ((x0, z1), (x1, z1)), "e": ((x1, z1), (x1, z0)), "n": ((x1, z0), (x0, z0)), "w": ((x0, z0), (x0, z1))}[s]
        L = abs(p[0] - q[0]) + abs(p[1] - q[1]); wall(ch, "flat", p, q, 0, y, (0, 0, 0, 0), (110, 110, 116), (180, 180, 186), n=max(1, int(L / 18)))

def garage(ch, xm, zm, tex, col):
    """a shop: three lit bays under a long sign, facing north over its forecourt"""
    x0, x1, z0, z1, h, W3 = xm - 24, xm + 24, zm + 10.5, zm + 32.5, 8.0, (255, 255, 255); T = (190, 196, 214); D = (120, 124, 140); hot = tuple(min(255, int(c * .7 + 80)) for c in col)
    wall(ch, tex, (x1, z0), (x0, z0), 0, h, (0, 192, 0, 31.5), W3, W3, (0, 0), n=3)
    for p, q in (((x0, z0), (x0, z1)), ((x0, z1), (x1, z1)), ((x1, z1), (x1, z0))): wall(ch, "conc", p, q, 0, h, (0, round((abs(p[0] - q[0]) + abs(p[1] - q[1])) / 4) * 16, 30, 62), T, D, (1, .3), n=2)
    a, b, y = (x1 + .4, z0 - 2.6), (x0 - .4, z0 - 2.6), h - 2.6      # a canopy with a red edge
    ch.mesh("flat").quad(V(a[0], y, a[1], c=(60, 60, 70), lit=.5), V(b[0], y, b[1], c=(60, 60, 70), lit=.5), V(b[0], y, z0, c=(150, 150, 165), lit=.5), V(a[0], y, z0, c=(150, 150, 165), lit=.5))
    wall(ch, "flat", a, b, y - .1, y + .35, (0, 0, 0, 0), col, hot, (0, 0))
    for k in range(3):
        x = x0 + 8 + 16 * k; light(x, 2.6, z0 - 2.5, (225, 238, 255), 1.5, 9); light(x, 4, z0 - 7, hot, .7, 9); ch.glows.append((x, y - .2, z0 - 2.4, (235, 242, 255), 3.0, 0))
    for x in (x0 - 3, x1 + 3):              # tyre stacks
        for dx, dz in ((0, 0), (1.0, .3)):
            for ax, az in ((.42, 0), (0, .42)): ch.mesh("flat", True).quad(V(x - ax + dx, 0, z0 - az + dz, c=(26, 26, 30)), V(x + ax + dx, 0, z0 + az + dz, c=(26, 26, 30)), V(x + ax + dx, 1.3, z0 + az + dz, c=(54, 54, 60)), V(x - ax + dx, 1.3, z0 - az + dz, c=(54, 54, 60)))
        circles.append((x + .5, z0 + .15, .9))
    rects.append((x0, z0, x1, z1)); buildings.append(dict(ch=ch, r=(x0, z0, x1, z1), h=h, done=True))

def block(i, j):
    x0, x1 = XS[i] + hwx(i), XS[i + 1] - hwx(i + 1); z0, z1 = ZS[j] + hwz(j), ZS[j + 1] - hwz(j + 1)
    cxm, czm = (x0 + x1) / 2, (z0 + z1) / 2; dist = district(cxm, czm)
    if (i, j) in PARKING:
        ch = Chunk(f"lot{i}{j}"); ground(ch, "asph", x0, z0 + 6, x1, z1 - 6, 0, 11)
        for a, b in ((z0, z0 + 6), (z1 - 6, z1)): ground(ch, "bays", x0, a, x1, b, 0, 11, uv=lambda x, z: ((x - x0) * 11.85, (z - z0) * 4) )
        for fx in (.25, .75):
            for fz in (.3, .7): lamp(ch, x0 + (x1 - x0) * fx, z0 + (z1 - z0) * fz, 1 if fx < .5 else -1, 0, 1.5, 9)
        garage(Chunk(f"shop{i}{j}"), cxm, czm, *SHOPS[i, j]); print("shop", SHOPS[i, j][0], "marker", cxm, czm - .5)
        return
    if (i, j) in PARK:
        ch = Chunk(f"park{i}{j}"); pavement(ch, x0, z0, x1, z0 + WALK, "n"); pavement(ch, x0, z1 - WALK, x1, z1, "s")
        pavement(ch, x0, z0 + WALK, x0 + WALK, z1 - WALK, "w"); pavement(ch, x1 - WALK, z0 + WALK, x1, z1 - WALK, "e")
        ground(ch, "grass", x0 + WALK, z0 + WALK, x1 - WALK, z1 - WALK, CURB, 11, c=(70, 130, 80))
        for k in range(26):
            x, z = rng.uniform(x0 + 3, x1 - 3), rng.uniform(z0 + 3, z1 - 3)
            if abs(x - cxm) > 9 and abs(z - czm) > 7: tree(ch, x, z)
        for t in np.linspace(.12, .88, 5): lamp(ch, x0 + (x1 - x0) * t, czm + 7, 0, -1, 1.2, 5)
        return
    cs = {s: Chunk(f"b{i}{j}{s}") for s in "nesw"}
    corner = [(a, b) for a in (0, 1) for b in (0, 1) if is_corner(i + a, j + b)]
    D = 22.0 if dist != "down" else 28.0
    bx0, bx1, bz0, bz1 = x0 + WALK, x1 - WALK, z0 + WALK, z1 - WALK
    trim = lambda a, b: R - 11 if (a, b) in corner else 0
    nx0, nx1 = x0 + max(WALK, trim(0, 0)), x1 - max(WALK, trim(1, 0)); sx0, sx1 = x0 + max(WALK, trim(0, 1)), x1 - max(WALK, trim(1, 1))
    wz0, wz1 = z0 + max(WALK + D, trim(0, 0)), z1 - max(WALK + D, trim(0, 1)); ez0, ez1 = z0 + max(WALK + D, trim(1, 0)), z1 - max(WALK + D, trim(1, 1))
    first = lambda lo, hi, a, b: ("w" if a <= lo + .1 else "") + ("e" if b >= hi - .1 else "")
    row(cs["n"], nx0, nx1, lambda a, b: building(cs["n"], a, bz0, b, bz0 + D, "n" + first(nx0, nx1, a, b), dist), dist)
    row(cs["s"], sx0, sx1, lambda a, b: building(cs["s"], a, bz1 - D, b, bz1, "s" + first(sx0, sx1, a, b), dist), dist)
    row(cs["w"], wz0, wz1, lambda a, b: building(cs["w"], bx0, a, bx0 + D, b, "w" + ("n" if (0, 0) in corner and a <= wz0 else "") + ("s" if (0, 1) in corner and b >= wz1 else ""), dist), dist)
    row(cs["e"], ez0, ez1, lambda a, b: building(cs["e"], bx1 - D, a, bx1, b, "e" + ("n" if (1, 0) in corner and a <= ez0 else "") + ("s" if (1, 1) in corner and b >= ez1 else ""), dist), dist)
    # pavement: north and south run the full width
    pavement(cs["n"], x0 + trim(0, 0), z0, x1 - trim(1, 0), z0 + WALK, "n"); pavement(cs["s"], x0 + trim(0, 1), z1 - WALK, x1 - trim(1, 1), z1, "s")
    pavement(cs["w"], x0, z0 + max(WALK, trim(0, 0)), x0 + WALK, z1 - max(WALK, trim(0, 1)), "w"); pavement(cs["e"], x1 - WALK, z0 + max(WALK, trim(1, 0)), x1, z1 - max(WALK, trim(1, 1)), "e")
    for a, b in corner:                       # the green inside a ring road corner
        sx, sz = (1 if a == 0 else -1), (1 if b == 0 else -1); X, Z = (x0 if a == 0 else x1), (z0 if b == 0 else z1); ri = R - 11
        cx, cz = X + sx * ri, Z + sz * ri; ch = cs["n" if b == 0 else "s"]
        an = np.linspace(0, np.pi / 2, 9); P = lambda t, r: (cx - sx * r * np.cos(t), cz - sz * r * np.sin(t))
        if sx * sz < 0: an = an[::-1]
        for ro, rin, mat, col in ((ri, ri - WALK, "walk", (215, 215, 220)), (ri - WALK, 12, "grass", (70, 130, 80))):
            rows = [[V(*np.insert(P(t, ro), 1, CURB), *(np.array(P(t, ro)) - (X, Z)) * (8 if mat == "walk" else 4), col) for t in an], [V(*np.insert(P(t, rin), 1, CURB), *(np.array(P(t, rin)) - (X, Z)) * (8 if mat == "walk" else 4), col) for t in an]]
            ch.mesh(mat).grid(face_up(rows))
        rows = [[V(*np.insert(P(t, ri), 1, y), c=(150, 150, 156)) for t in an] for y in (0, CURB)]
        ch.mesh("flat").grid(rows)
        q = sorted((X + sx * 26, X + sx * ri)); r_ = sorted((Z + sz * 26, Z + sz * ri))
        building(ch, q[0], r_[0], q[1], r_[1], ("w" if a == 0 else "e") + ("n" if b == 0 else "s"), dist)
        for t in (.25, .5, .75): lx, lz = P(t * np.pi / 2, ri - 1); lamp(ch, lx, lz, -sx * np.cos(t * np.pi / 2), -sz * np.sin(t * np.pi / 2))
        for t in (.15, .38, .62, .85): tree(ch, *P(t * np.pi / 2, ri - 9))
    # lamps and trees along the kerbs
    for s, (a, b, f) in dict(n=(x0 + trim(0, 0), x1 - trim(1, 0), lambda t: (t, z0 + .7, 0, -1)), s=(x0 + trim(0, 1), x1 - trim(1, 1), lambda t: (t, z1 - .7, 0, 1)),
                             w=(z0 + trim(0, 0), z1 - trim(0, 1), lambda t: (x0 + .7, t, -1, 0)), e=(z0 + trim(1, 0), z1 - trim(1, 1), lambda t: (x1 - .7, t, 1, 0))).items():
        n = max(1, int(round((b - a) / 30))); 
        for k in range(n):
            t = a + (b - a) * (k + (.35 if s in "ns" else .65)) / n; lamp(cs[s], *f(t))
            if dist in ("home", "neon") and rng.random() < .6: x, z, dx, dz = f(t + 11); tree(cs[s], x - dx * .4, z - dz * .4) if a + 4 < t + 11 < b - 4 else None

def face_up(rows):
    """a grid's rows ordered so that it faces up"""
    a, b, c = rows[0][0], rows[0][1], rows[1][0]
    n = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2])
    return rows if n > 0 else rows[::-1]

# ---------------------------------------------------------------- the outer rim
def rim():
    X0, X1, Z0, Z1 = XS[0], XS[-1], ZS[0], ZS[-1]; O = 11.0; B = 3.0; D = 20.0
    for side in "news":
        horiz = side in "ns"; a, b = (X0, X1) if horiz else (Z0, Z1); n = 6
        cuts = np.linspace(a + R, b - R, n + 1)
        out = {"n": Z0 - O, "s": Z1 + O, "w": X0 - O, "e": X1 + O}[side]; sg = -1 if side in "nw" else 1
        for k in range(n):
            ch = Chunk(f"rim{side}{k}"); t0, t1 = cuts[k], cuts[k + 1]
            q0, q1 = sorted((out, out + sg * B))
            box = lambda u0, u1, w0, w1: (u0, w0, u1, w1) if horiz else (w0, u0, w1, u1)
            ground(ch, "walk", *box(t0, t1, q0, q1), CURB, 9, c=(190, 190, 196), uv=(lambda x, z: ((x - t0) * 8, (z - q0) * 8)) if horiz else (lambda x, z: ((x - q0) * 8, (z - t0) * 8)))
            bl = out + sg * B; p, q = ((t0, bl), (t1, bl)) if horiz else ((bl, t0), (bl, t1))
            inward = {"n": True, "s": False, "w": False, "e": True}[side]
            if not inward: p, q = q, p
            wall(ch, "barrier", p, q, 0, 1.15, (0, round((t1 - t0) / 4) * 32, 1, 31), (235, 235, 235), (235, 235, 235), n=max(2, int((t1 - t0) / 12)))
            for f in (.25, .75):
                t = t0 + (t1 - t0) * f; lx, lz = (t, bl - sg * .5) if horiz else (bl - sg * .5, t); lamp(ch, lx, lz, 0 if horiz else -sg, -sg if horiz else 0)
            if side == "s": continue
            e0, e1 = (a - 60 if k == 0 else t0), (b + 60 if k == n - 1 else t1)
            gz = sorted((bl, bl + sg * 8)); ground(ch, "grass", *box(t0, t1, *gz), CURB, 14, c=(50, 70, 60))
            bz = sorted((bl + sg * 8, bl + sg * (8 + D))); dist = "ware" if side == "w" else ("home" if side == "n" else "down" if k in (1, 2, 3) else "neon")
            opp = {"n": "s", "w": "e", "e": "w"}[side]
            row(ch, t0, t1, lambda u0, u1: building(ch, *box(u0, u1, *bz), opp, dist), dist)
    ch = Chunk("sea")                       # the bay to the south: nearly a mirror
    for k in range(6):
        xa, xb = X0 - 420 + k * 270, X0 - 420 + (k + 1) * 270
        ch.mesh("water").quad(V(xa, 0, Z1 + 430, c=(24, 40, 84), lit=0), V(xb, 0, Z1 + 430, c=(24, 40, 84), lit=0), V(xb, 0, Z1 + O + B, c=(16, 26, 56), lit=0), V(xa, 0, Z1 + O + B, c=(16, 26, 56), lit=0))
    for a in (0, 1):
        for b in (0, 1):
            sx, sz = (1 if a == 0 else -1), (1 if b == 0 else -1); X, Z = (X0 if a == 0 else X1), (Z0 if b == 0 else Z1)
            cx, cz = X + sx * R, Z + sz * R; ch = Chunk(f"arc{a}{b}"); an = np.linspace(0, np.pi / 2, 13)
            if sx * sz < 0: an = an[::-1]
            P = lambda t, r: (cx - sx * r * np.cos(t), cz - sz * r * np.sin(t))
            for lo, hi in ((0, 7), (6, 13)):
                rows = [[V(*np.insert(P(t, R + s), 1, 0), s / 11 * 64, t * R * 4) for s in np.linspace(-11, 11, 5)] for t in an[lo:hi]]
                ch.mesh("road4").grid(face_up(rows))
            rows = [[V(*np.insert(P(t, r), 1, CURB), *(np.array(P(t, r)) - (X, Z)) * 8, (190, 190, 196)) for t in an] for r in (R + 11, R + 14)]; ch.mesh("walk").grid(face_up(rows))
            rows = [[V(*np.insert(P(t, R + 14), 1, y), t * 76 * 8, v, (235, 235, 235)) for t in an[::-1]] for y, v in ((0, 31), (1.15, 1))]; ch.mesh("barrier").grid(rows)
            if b == 0 or True:
                rows = [[V(*np.insert(P(t, r), 1, CURB if b == 0 else -.02), *(np.array(P(t, r)) - (X, Z)) * 4, (50, 70, 60)) for t in an[::2]] for r in (R + 14, R + 34)]
                if b == 0: ch.mesh("grass").grid(face_up(rows))
            for t in (.2, .5, .8): lx, lz = P(t * np.pi / 2, R + 13.5); lamp(ch, lx, lz, sx * np.cos(t * np.pi / 2), sz * np.sin(t * np.pi / 2))
            if b == 0:
                e = 14 + 34
                for (qx, qz, w, d) in ((X - sx * 41, Z + sz * 36, 24, 52), (X + sx * 36, Z - sz * 41, 52, 24), (X - sx * 16, Z - sz * 16, 26, 26)):
                    building(ch, qx - w / 2, qz - d / 2, qx + w / 2, qz + d / 2, ("e" if sx > 0 else "w") + ("s" if sz > 0 else "n"), "down" if w == d else "mid0")

def street_side(x, z):
    """can this point be seen from a street at ground level (not inside a block)?"""
    xi, zi = int((x - GX0) / GS), int((z - GZ0) / GS)
    return 0 <= xi < OPEN.shape[1] and 0 <= zi < OPEN.shape[0] and OPEN[zi, xi]

# ================================================================ build
for i in range(NX):                         # north-south streets
    for j in range(NZ - 1):
        a = ZS[j] + (R if is_corner(i, j) else hwz(j)); b = ZS[j + 1] - (R if is_corner(i, j + 1) else hwz(j + 1))
        road_len(Chunk(f"v{i}{j}"), "z", XS[i], hwx(i), a, b)
for j in range(NZ):
    for i in range(NX - 1):
        a = XS[i] + (R if is_corner(i, j) else hwx(i)); b = XS[i + 1] - (R if is_corner(i + 1, j) else hwx(i + 1))
        road_len(Chunk(f"h{i}{j}"), "x", ZS[j], hwz(j), a, b)
for i in range(NX):
    for j in range(NZ):
        if is_corner(i, j): continue
        w, d = hwx(i), hwz(j); ch = Chunk(f"x{i}{j}"); ground(ch, "asph", XS[i] - w, ZS[j] - d, XS[i] + w, ZS[j] + d, 0, 7.5)
        if 0 < i < NX - 1 and 0 < j < NZ - 1:   # signals on the far kerbs
            for sx, sz, c in ((1, 1, (60, 255, 150)), (-1, -1, (60, 255, 150)), (1, -1, (255, 60, 50)), (-1, 1, (255, 60, 50))):
                x, z = XS[i] + sx * (w + .6), ZS[j] + sz * (d + .6); m = ch.mesh("flat", True); k = (60, 60, 66)
                for ax, az in ((.08, 0), (0, .08)): m.quad(V(x - ax, 0, z - az, c=k, lit=.4), V(x + ax, 0, z + az, c=k, lit=.4), V(x + ax, 4.6, z + az, c=k, lit=.4), V(x - ax, 4.6, z - az, c=k, lit=.4))
                ch.glows.append((x, 4.4, z, (i, j, 0), 1.5, 3 if sx * sz > 0 else 4)); light(x, 3.5, z, c, .5, 4); circles.append((x, z, .2))
for i in range(NX - 1):
    for j in range(NZ - 1): block(i, j)
rim()

BGRID = {}
for b in buildings:
    q = b["r"]
    for gx in range(int(q[0] // 20), int(q[2] // 20) + 1):
        for gz in range(int(q[1] // 20), int(q[3] // 20) + 1): BGRID.setdefault((gx, gz), []).append(b)

# height map, 2 m cells; flood fill from a street finds the ground a player can see
GS = 2.0; GX0, GZ0 = XS[0] - 90, ZS[0] - 90; GW, GH = int((XS[-1] + 90 - GX0) / GS), int((ZS[-1] + 90 - GZ0) / GS)
HM = np.zeros((GH, GW), np.float32); 
def cell(a, o): return int(round((a - o) / GS))
for b in buildings:
    q = b["r"]; s = np.s_[max(0, cell(q[1], GZ0)):cell(q[3], GZ0), max(0, cell(q[0], GX0)):cell(q[2], GX0)]; HM[s] = np.maximum(HM[s], b["h"])
OPEN = np.zeros_like(HM, bool); OPEN[cell(ZS[AVE_Z], GZ0), cell(XS[AVE_X], GX0)] = True
free = HM == 0
while True:
    n = OPEN.copy(); n[1:] |= OPEN[:-1]; n[:-1] |= OPEN[1:]; n[:, 1:] |= OPEN[:, :-1]; n[:, :-1] |= OPEN[:, 1:]; n &= free
    if (n == OPEN).all(): break
    OPEN = n
for b in buildings: finish_building(b)

# ---------------------------------------------------------------- baked light
L = np.array(lights); LG = {}
for k, l in enumerate(L): LG.setdefault((int(l[0] // 30), int(l[2] // 30)), []).append(k)
AMB = np.array([46, 50, 92.0])
def bake(v):
    if v[7] == 0: return v[5]
    gx, gz = int(v[0] // 30), int(v[2] // 30); ids = [k for a in (-1, 0, 1) for b in (-1, 0, 1) for k in LG.get((gx + a, gz + b), ())]; e = AMB.copy()
    if ids:
        l = L[ids]; d2 = ((l[:, :3] - np.array(v[:3])) ** 2 * (1, .35, 1)).sum(1); e += (l[:, 3:6] * (l[:, 6] / (1 + d2 / l[:, 7] ** 2) ** 1.7)[:, None]).sum(0)
    e = 255 * (1 - np.exp(-e / 190))                       # soft shoulder: pools glow without clipping
    k = v[7]; out = np.array(v[5][:3]) / 255 * (e * k * 1.18 + 255 * (1 - k)); return (*np.clip(out, 0, 255), 255)

pk = Packer(); chunk_rec, mesh_rec, glow_rec = [], [], []
for c in chunks:
    vs = [v for m in c.m.values() for p in m.patches for v in p[0]]; P = np.array([v[:3] for v in vs]); lo, hi = P.min(0), P.max(0)
    org = np.round(((lo + hi) / 2) * [1, 0, 1]); m0 = len(mesh_rec)
    if len(c.glows): G = np.array([g[:3] for g in c.glows]); lo, hi = np.minimum(lo, G.min(0) - 1), np.maximum(hi, G.max(0) + 1)
    for (mat, det), m in sorted(c.m.items(), key=lambda t: (MAT[t[0][0]], t[0][1])):
        for vl, _ in m.patches:
            for v in vl: v[5] = bake(v)
        b0, bn = pk.mesh(m, org, SC); mesh_rec.append((MAT[mat], int(det), b0, bn))
    c.id = len(chunk_rec); chunk_rec.append((org, lo, hi, m0, len(mesh_rec) - m0, len(glow_rec), len(c.glows))); glow_rec += c.glows

# ---------------------------------------------------------------- what can be seen from where
CM = np.full((GH, GW), -1, np.int32); PH = np.zeros((GH, GW), np.float32)
from_ground = {}
for c in chunks:                            # rasterise every chunk's ground
    if c.name == "sea": continue
    for (mat, det), m in c.m.items():
        if mat not in ("road4", "road2", "asph", "xwalk", "bays", "walk", "grass"): continue
        for vl, st in m.patches:
            for s in st:
                for a, b, d in zip(s, s[1:], s[2:]):
                    T = np.array([[vl[k][0], vl[k][2]] for k in (a, b, d)]); q0 = np.floor((T.min(0) - (GX0, GZ0)) / GS).astype(int); q1 = np.ceil((T.max(0) - (GX0, GZ0)) / GS).astype(int)
                    q0 = np.maximum(q0, 0); q1 = np.minimum(q1, (GW, GH)); CM[q0[1]:q1[1], q0[0]:q1[0]] = c.id
                    if mat in ("walk",): PH[q0[1]:q1[1], q0[0]:q1[0]] = 9
for b in buildings:
    q = b["r"]; CM[max(0, cell(q[1], GZ0)):cell(q[3], GZ0), max(0, cell(q[0], GX0)):cell(q[2], GX0)] = b["ch"].id
PH = np.maximum(PH, HM + (HM > 0) * 8); FAR = 430.0; CELL = 24.0
CW, CH_ = int(np.ceil(GW * GS / CELL)), int(np.ceil(GH * GS / CELL)); NC = len(chunks); NW = (NC + 31) // 32

def see(job):
    cz = job; res = np.zeros((CW, NC), bool); A = np.linspace(0, 2 * np.pi, 640, endpoint=False); ca, sa = np.cos(A).astype(np.float32), np.sin(A).astype(np.float32); steps = np.concatenate([np.arange(1, 60, 1.5), np.arange(60, FAR, 2.0)])
    for cx in range(CW):
        pts = [(GX0 + (cx + a) * CELL, GZ0 + (cz + b) * CELL) for a in (0, .25, .5, .75, 1) for b in (0, .25, .5, .75, 1)]
        pts = [p for p in pts if 0 <= (p[0] - GX0) / GS < GW - 1 and 0 <= (p[1] - GZ0) / GS < GH - 1 and OPEN[int((p[1] - GZ0) / GS), int((p[0] - GX0) / GS)]]
        if not pts: continue
        P = np.array(pts, np.float32); X, Z = P[:, :1], P[:, 1:]; top = np.full((len(pts), len(A)), -9.0, np.float32); eye = 3.6
        for d in steps:
            xi = ((X + ca * d - GX0) / GS).astype(np.int32); zi = ((Z + sa * d - GZ0) / GS).astype(np.int32); ok = (xi >= 0) & (zi >= 0) & (xi < GW) & (zi < GH)
            xi = np.clip(xi, 0, GW - 1); zi = np.clip(zi, 0, GH - 1); vis = ok & ((PH[zi, xi] - eye) / d > top); ids = CM[zi, xi][vis]
            if len(ids): res[cx, ids[ids >= 0]] = True
            top = np.where(ok, np.maximum(top, (HM[zi, xi] - .5 - eye) / d * (HM[zi, xi] > 0) + -9 * (HM[zi, xi] == 0)), top)
    return res

if __name__ == "__main__":
    with mp.Pool(4) as p: S = np.array(p.map(see, range(CH_), chunksize=1))
    sea = next(c.id for c in chunks if c.name == "sea"); S[..., sea] = True
    cnt = S.sum(2); print("visible chunks: mean %.0f, max %d of %d" % (cnt[cnt > 1].mean(), cnt.max(), NC))
    bits = np.zeros((CH_, CW, NW), np.uint32)
    for k in range(NC): bits[..., k // 32] |= S[..., k].astype(np.uint32) << np.uint32(k % 32)

    # colliders, in 32 m cells
    QC = 32.0; QW, QH = int(np.ceil(GW * GS / QC)), int(np.ceil(GH * GS / QC)); cells = [[] for _ in range(QW * QH)]
    def put(x0, z0, x1, z1, k):
        for a in range(max(0, int((z0 - 3 - GZ0) // QC)), min(QH - 1, int((z1 + 3 - GZ0) // QC)) + 1):
            for b in range(max(0, int((x0 - 3 - GX0) // QC)), min(QW - 1, int((x1 + 3 - GX0) // QC)) + 1): cells[a * QW + b].append(k)
    O = 14.0
    rects += [(XS[0] - 60, ZS[0] - O - 20, XS[-1] + 60, ZS[0] - O), (XS[0] - 60, ZS[-1] + O, XS[-1] + 60, ZS[-1] + O + 20), (XS[0] - O - 20, ZS[0] - 60, XS[0] - O, ZS[-1] + 60), (XS[-1] + O, ZS[0] - 60, XS[-1] + O + 20, ZS[-1] + 60)]
    for k, r in enumerate(rects): put(*r, k)
    for k, (x, z, r) in enumerate(circles): put(x, z, x, z, len(rects) + k)
    start = np.cumsum([0] + [len(c) for c in cells]); flat = [k for c in cells for k in c]

    # ground type: 0 road, 1 raised (pavement, grass), 2 m cells, for the car's ride height and grip
    raised = np.zeros((GH, GW), np.uint8)
    for c in chunks:
        for (mat, det), m in c.m.items():
            if mat not in ("walk", "grass"): continue
            for vl, st in m.patches:
                for s in st:
                    for a, b, d in zip(s, s[1:], s[2:]):
                        T = (np.array([[vl[k][0], vl[k][2]] for k in (a, b, d)]) - (GX0, GZ0)) / GS; q0 = np.maximum(np.floor(T.min(0)).astype(int), 0); q1 = np.minimum(np.ceil(T.max(0)).astype(int), (GW, GH))
                        for zz in range(q0[1], q1[1]):
                            for xx in range(q0[0], q1[0]):
                                p = np.array([xx + .5, zz + .5]); e = [np.cross(np.append(T[(k + 1) % 3] - T[k], 0), np.append(p - T[k], 0))[2] for k in range(3)]
                                if min(e) >= -1e-6 or max(e) <= 1e-6: raised[zz, xx] = 2 if mat == "grass" else 1

    sec = []
    sec.append(b"".join(struct.pack(">3f3f3fHHHH", *o, *a, *b, m0, mn, g0, gn) for o, a, b, m0, mn, g0, gn in chunk_rec))
    sec.append(b"".join(struct.pack(">BBHHH", m, d, bn, b0 >> 16, b0 & 65535) for m, d, b0, bn in mesh_rec))
    sec.append(pk.batch_bytes()); sec.append(bytes(pk.verts)); sec.append(pk.idx_bytes())
    sec.append(b"".join(struct.pack(">4f3BB", x, y, z, s, *c, k) for x, y, z, c, s, k in glow_rec))
    sec.append(bits.astype(">u4").tobytes()); sec.append(b"".join(struct.pack(">4f", *r) for r in rects)); sec.append(b"".join(struct.pack(">3f", *c) for c in circles))
    sec.append(struct.pack(">%dH" % len(start), *start)); sec.append(struct.pack(">%dH" % len(flat), *flat)); sec.append(raised.tobytes())
    sec.append(struct.pack(">%df" % (NX + NZ), *XS, *ZS))
    head = [0x53523143, NC, len(mesh_rec), len(pk.batches), len(pk.verts) // 32, len(pk.idx), len(glow_rec), CW, CH_, NW, len(rects), len(circles), QW, QH, GW, GH, NX, NZ]
    off = 4 * (len(head) + 2 + len(sec)); off = (off + 15) & ~15; offs = []; body = b""
    for s in sec: offs.append(off + len(body)); body += s + bytes(-len(s) % 16)
    h = struct.pack(">%dI2f%dI" % (len(head), len(sec)), *head, GX0, GZ0, *offs); os.makedirs(ROOT + "/assets/data", exist_ok=True)
    open(ROOT + "/assets/data/city.bin", "wb").write(h + bytes(-len(h) % 16) + body)
    print(f"{NC} chunks, {len(mesh_rec)} meshes, {len(pk.batches)} batches, {pk.nv} vertices, {pk.nt} triangles, {len(buildings)} buildings, {len(lights)} lights, {len(h + body) // 1024} KB")

    # the minimap: 1 px = 3 m, transparent off the streets
    mpx = 3.0; W, H = 320, 288; assert (XS[-1] - GX0 + 20) / mpx < W and (ZS[-1] - GZ0 + 20) / mpx < H, "the map picture is too small for the city"; im = Image.new("LA", (W, H), (0, 0)); d = ImageDraw.Draw(im); T = lambda x, z: ((x - GX0) / mpx, (z - GZ0) / mpx)
    for w, col in ((2, (60, 200)), (0, (235, 255))):
        for i in range(NX):
            for j in range(NZ - 1): a = ZS[j] + (R if is_corner(i, j) else 0); b = ZS[j + 1] - (R if is_corner(i, j + 1) else 0); q = hwx(i) * .75; p0, p1 = T(XS[i] - q, a), T(XS[i] + q, b); d.rectangle([p0[0] - w / 2, p0[1], p1[0] + w / 2, p1[1]], fill=col)
        for j in range(NZ):
            for i in range(NX - 1): a = XS[i] + (R if is_corner(i, j) else 0); b = XS[i + 1] - (R if is_corner(i + 1, j) else 0); q = hwz(j) * .75; p0, p1 = T(a, ZS[j] - q), T(b, ZS[j] + q); d.rectangle([p0[0], p0[1] - w / 2, p1[0], p1[1] + w / 2], fill=col)
        for a in (0, 1):
            for b in (0, 1):
                cx, cz = T((XS[0] + R) if a == 0 else XS[-1] - R, (ZS[0] + R) if b == 0 else ZS[-1] - R); r = (R + 8) / mpx + w / 2; s = {(0, 0): 180, (1, 0): 270, (1, 1): 0, (0, 1): 90}[(a, b)]
                d.arc([cx - r, cz - r, cx + r, cz + r], s, s + 90, fill=col, width=int(16 / mpx + w))
    for (i, j) in PARKING | PARK:
        p0, p1 = T(XS[i] + hwx(i) + 3, ZS[j] + hwz(j) + 3), T(XS[i + 1] - hwx(i + 1) - 3, ZS[j + 1] - hwz(j + 1) - 3); d.rectangle([*p0, *p1], fill=(120, 200))
    im.save(ROOT + "/assets/gfx/map.ia8.png")
