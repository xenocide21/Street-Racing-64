#!/usr/bin/env python3
"""Builds the city: streets, buildings, signs, lamps, baked street lighting,
colliders, the road network and the table of what can be seen from where.
Writes assets/data/city.bin and assets/gfx/map.ia8.png. Units: metres here,
1/16 m in the file. x is east, z is south, y is up."""
import os, sys
import numpy as np
import deck_plan
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
import world, scrap

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(1964)
XS = [-400, -285, -140, 0, 120, 255, 380]                 # street centre lines
ZS = [-340, -225, -110, 20, 145, 250, 350]
AVE_X, AVE_Z = 3, 3
NX, NZ = len(XS), len(ZS)
R = 62.0                                                  # ring road corner radius
WALK, CURB = 5.0, 0.125
# a shop stands in the middle of its lot, facing north: texture, colour of its light. src/game.c has the markers
SHOPS = {(1, 4): ("garage", (255, 60, 45)), (4, 1): ("dealer", (90, 170, 255)), (5, 3): ("body", (255, 90, 200)), (0, 2): ("chroma", (80, 255, 170)), (3, 5): ("bassline", (150, 90, 255)), (2, 1): ("tuner", (255, 170, 40)), (3, 4): ("home", (255, 206, 110)), (2, 4): ("rustbowl", (255, 130, 50)), (3, 3): ("cuphall", (255, 214, 90))}
PARKING, PARK = set(SHOPS), {(2, 4)}                      # there was a park before the derby came
LATER = {(3, 4), (2, 4), (3, 3)}                                          # lots that came after the city was built: the dice still fall for the houses there, so all the others stay as they were
def hwx(i): return 11.0 if i in (0, NX - 1, AVE_X) else 7.5
def hwz(j): return 11.0 if j in (0, NZ - 1, AVE_Z) else 7.5
# how high each junction is, in metres; north at the top. The streets are level across, and flat where they meet, so a
# fast car takes off at some of the crossings. Corners of the ring road match their neighbours, and the south is the sea.
HILLS = np.array([[26, 26, 36, 25, 14, 15, 15],
                  [26, 40, 46, 30, 12,  6, 15],
                  [23, 27, 30, 16,  7, 10, 20],
                  [20, 22, 13, 11,  3, 17, 20],
                  [ 9,  9,  6,  1, 11, 16, 12],
                  [ 0,  7,  5,  0,  3,  8,  0],
                  [ 0,  0,  0,  0,  0,  0,  0]], float)
def ease(v, at, half):
    """which street v is past, and how far up the slope to the next (0..1): flat, a curve, straight, a curve, flat"""
    k = np.clip(np.searchsorted(at, v, side="right") - 1, 0, len(at) - 2); a, b = np.array(at, float)[k], np.array(at, float)[k + 1]; h = np.array([half(q) + 4.0 for q in range(len(at))])
    t = np.clip((v - a - h[k]) / (b - a - h[k] - h[k + 1]), 0, 1); c = .22                          # c: the share that curves, at each end
    m = 1 / (1 - c); return k, np.where(t < c, m * t * t / (2 * c), np.where(t > 1 - c, 1 - m * (1 - t) ** 2 / (2 * c), m * (t - c / 2)))
def streets_at(x, z):
    """as high as the streets would have it"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); i, u = ease(x, XS, hwx); j, v = ease(z, ZS, hwz)
    return (HILLS[j, i] * (1 - u) + HILLS[j, i + 1] * u) * (1 - v) + (HILLS[j + 1, i] * (1 - u) + HILLS[j + 1, i + 1] * u) * v
# a shop's lot is level where the shop, its forecourt and the dyno are; banks go up or down to the streets round it.
# The game keeps a height every 8 m, so the banks have their corners there, and nothing outside a lot changes.
GRID, G0X, G0Z = 8.0, XS[0] - 90, ZS[0] - 90
def _lots():
    out = []
    for i, j in SHOPS:
        x0, x1 = XS[i] + hwx(i), XS[i + 1] - hwx(i + 1); z0, z1 = ZS[j] + hwz(j), ZS[j + 1] - hwz(j + 1); xm, zm = (x0 + x1) / 2, (z0 + z1) / 2
        nx = G0X + GRID * np.arange(np.floor((x0 - G0X) / GRID), np.ceil((x1 - G0X) / GRID) + 1); nz = G0Z + GRID * np.arange(np.floor((z0 - G0Z) / GRID), np.ceil((z1 - G0Z) / GRID) + 1); X, Z = np.meshgrid(nx, nz); zm = min(zm, nz[nz <= z1 - 8].max() - 32.5)        # the back of the shop is on level ground too
        up = lambda v, at, to: np.clip((v - at) / (to - at), 0, 1)
        w = np.minimum(np.minimum(up(X, x0 + 7.9, xm - 35), up(-X, 7.9 - x1, -xm - 35)), up(Z, z0 + 7.9, zm - 19))
        inside = (X >= x0 + 8) & (X <= x1 - 8) & (Z >= z0 + 8) & (Z <= z1 - 8); w = np.where(inside, w, 0); g = streets_at(X, Z); level = float(streets_at(xm, zm))
        out.append(dict(at=(i, j), zm=zm, box=(x0, z0, x1, z1), nx=nx, nz=nz, g=g, h=g + w * (level - g), level=level))
    return out
LOTS = _lots()
def _between(L, H, x, z):
    a, b = (x - L["nx"][0]) / GRID, (z - L["nz"][0]) / GRID; i, j = np.clip(a.astype(int), 0, len(L["nx"]) - 2), np.clip(b.astype(int), 0, len(L["nz"]) - 2); a, b = a - i, b - j
    return (H[j, i] * (1 - a) + H[j, i + 1] * a) * (1 - b) + (H[j + 1, i] * (1 - a) + H[j + 1, i + 1] * a) * b
def ground_at(x, z):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); h = np.array(streets_at(x, z), float)
    for L in LOTS:
        x0, z0, x1, z1 = L["box"]; m = (x > x0) & (x < x1) & (z > z0) & (z < z1)
        if m.any(): X, Z = x[m], z[m]; k = np.clip(1 - np.minimum(np.minimum(X - x0, x1 - X), np.minimum(Z - z0, z1 - Z)) / 8, 0, 1); h[m] = _between(L, L["h"], X, Z) + k * (h[m] - _between(L, L["g"], X, Z))
    return h
DECK = deck_plan.strips(ground_at)                         # the way out to the hillside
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

def on_bends(a, b, o):
    """from a to b by way of the lines where the game keeps a height, so that what is drawn is as high as what one drives on"""
    v = o + GRID * np.arange(np.ceil((a - o + .8) / GRID), np.floor((b - o - .8) / GRID) + 1); return np.array([a, *v, b])

def finer(xs, zs, most=.32):
    """a sheet of ground with twice the corners, where its squares are twisted so much that two triangles would lie well above or below the ground in them"""
    h = ground_at(*np.meshgrid(xs, zs))
    if np.abs(h[1:, 1:] - h[1:, :-1] - h[:-1, 1:] + h[:-1, :-1]).max() < most: return xs, zs
    half = lambda v: np.sort(np.concatenate([v, (np.array(v[1:]) + v[:-1]) / 2])); return half(xs), half(zs)[::1 if zs[0] < zs[-1] else -1]

def ground(ch, mat, x0, z0, x1, z1, y=0.0, step=9.0, uv=None, c=GREY, cols=None, bends=False):
    """flat rectangle seen from above"""
    nx = cols or max(1, int(round((x1 - x0) / step))); nz = max(1, int(round((z1 - z0) / step)))
    uv = uv or (lambda x, z: ((x - x0) * 4, (z - z0) * 4))
    xs, zs = np.linspace(x0, x1, nx + 1), np.linspace(z1, z0, nz + 1)
    if bends: nx, nz, xs, zs = *(len(v) - 1 for v in (on_bends(x0, x1, G0X), on_bends(z0, z1, G0Z))), on_bends(x0, x1, G0X), on_bends(z0, z1, G0Z)[::-1]
    if nx > 12:
        mid = xs[nx // 2]; ground(ch, mat, x0, z0, mid, z1, y, step, uv, c, bends=bends); ground(ch, mat, mid, z0, x1, z1, y, step, uv, c, bends=bends); return
    if bends: xs, zs = finer(xs, zs)
    ch.mesh(mat).grid([[V(x, y, z, *uv(x, z), c) for x in xs] for z in zs])

def wall(ch, mat, p0, p1, y0, y1, uv, c0, c1, lit=(1, 1), detail=False, n=1, level=None, tile=0):
    """upright rectangle; p0 is its left end as seen from the front; uv = (u0, u1, v at y1, v at y0).
    level: the building's own ground height; its top stays level then, and windows (tile texels a metre) hang from there"""
    u0, u1, vt, vb = uv; ts = np.linspace(0, 1, n + 1)
    f = lambda t, y, v, c, l: V(p0[0] + (p1[0] - p0[0]) * t, y, p0[1] + (p1[1] - p0[1]) * t, u0 + (u1 - u0) * t, v, c, l)
    dy = [0 if level is None else float(level - ground_at(p0[0] + (p1[0] - p0[0]) * t, p0[1] + (p1[1] - p0[1]) * t)) for t in ts]
    ch.mesh(mat, detail).grid([[f(t, y0, vb + d * tile, c0, lit[0]) for t, d in zip(ts, dy)], [f(t, y1 + d, vt, c1, lit[1]) for t, d in zip(ts, dy)]])

def light(x, y, z, col, power, rad): lights.append((x, y, z, *col, power, rad))
SODIUM = (255, 176, 92)

# ---------------------------------------------------------------- landmarks: a street that goes through the hill, an elevated freeway, a bridge along the bay
TUNNEL = (2, 1, -118.0, -24.0)                            # which street (from XS[i], along ZS[j]), from where to where
FREEWAY = 4                                               # over the street along ZS[4]
BRIDGE = (-118.0, 98.0)                                   # its towers stand here, over the road along the bay
def in_tunnel(x, z): return TUNNEL[2] - 3 < x < TUNNEL[3] + 3 and abs(z - ZS[TUNNEL[1]]) < 13

# ---------------------------------------------------------------- streets
def road_len(ch, axis, c, hw, a, b):
    """a road along `axis` from a to b with its centre line at c, zebra crossings at the ends"""
    mat = "road4" if hw > 9 else "road2"; zc = 3.0
    ends = [(a, a + zc), (b - zc, b)]
    n = max(2, int(round((b - a - 2 * zc) / 8))); al = np.linspace(a + zc, b - zc, n + 1)
    lat = np.linspace(-hw, hw, 5)
    if axis == "z":
        ch.mesh(mat).grid([[V(c + s, 0, t, s / hw * 64, (t - a) * 4) for s in lat] for t in al[::-1]])
        for e0, e1 in ends: ch.mesh("xwalk").grid([[V(c + s, 0, t, (t - e0) / zc * 26, s * 16) for s in lat] for t in (e1, e0)])
    else:
        ch.mesh(mat).grid([[V(t, 0, c - s, -s / hw * 64, (t - a) * 4) for s in lat] for t in al[::-1]])
        for e0, e1 in ends: ch.mesh("xwalk").grid([[V(t, 0, c - s, (t - e0) / zc * 26, s * 16) for s in lat] for t in (e1, e0)])

def lamp(ch, x, z, dx, dz, arm=2.2, h=7.6):
    """street lamp leaning over the road in direction (dx, dz)"""
    if in_tunnel(x, z): return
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
    if in_tunnel(x, z): return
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
TOPS = {}                                                 # how high the roofs are that a car can stand on, by their boxes in rects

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

ROOF = (104, 100, 122)
def roof(ch, x0, z0, x1, z1, y):
    """level, y above the sea; cars land on it"""
    ch.mesh("conc").quad(*[V(x, y - float(ground_at(x, z)), z, (x - x0) * 4, (z - z0) * 4, ROOF, 0) for x, z in ((x0, z1), (x1, z1), (x1, z0), (x0, z0))])

def finish_building(b):
    if b.get("done"): return
    if b.get("ghost"): n = len(lights); draw_building({**b, "ch": Chunk("")}); chunks.pop(); del lights[n:]; return       # torn down for the bridge: the dice still fall for it
    draw_building(b)

def draw_building(b):
    x0, z0, x1, z1 = b["r"]; h, ch, tint = b["h"], b["ch"], b["tint"]
    ends = {"s": ((x0, z1), (x1, z1)), "e": ((x1, z1), (x1, z0)), "n": ((x1, z0), (x0, z0)), "w": ((x0, z0), (x0, z1))}
    level = float(ground_at((x0 + x1) / 2, (z0 + z1) / 2))
    if h < 40: roof(ch, x0, z0, x1, z1, h + level); TOPS[b["r"]] = h + level         # seen from the hills, and now and then a car comes down on it
    shop = b["dist"] in ("neon", "down") or rng.random() < .25
    uoff = int(rng.integers(0, 4)) * 16
    for s, (p, q) in ends.items():
        dx, dz = SIDES[s]; L = abs(p[0] - q[0]) + abs(p[1] - q[1])
        pts = [(p[0] + (q[0] - p[0]) * t + dx * 1.0, p[1] + (q[1] - p[1]) * t + dz * 1.0) for t in (.04, .25, .5, .75, .96)]
        low = min(height_at(x, z, b) for x, z in pts); onroad = s in b["front"] or any(street_side(x, z) for x, z in pts)
        if low >= h: continue
        y0 = max(low - 4 if low else 0, 0 if onroad else 7.0)            # a neighbour may stand lower
        if y0 >= h: continue
        front = s in b["front"]; dim = 1.0 if front else .72
        top = tuple(int(c * (.62 if h > 40 else .74) * dim) for c in tint); bot = tuple(int(c * dim) for c in tint)
        if y0 < 4.5:
            if front and shop:
                mat = ["shopa", "shopb", "shopc"][rng.integers(3)]; o = int(rng.integers(2)) * 32
                wall(ch, mat, p, q, -.1, 4.5, (o, o + round(L / 8) * 32, 0, 31.5), (255, 255, 255), (255, 255, 255), (0, 0), n=max(1, round(L / 12)))
                gl = SHOPGLOW[mat]; n = max(1, round(L / 12))
                for k in range(n):
                    t = (k + .5) / n; light(p[0] + (q[0] - p[0]) * t + dx * 1.2, 2.4, p[1] + (q[1] - p[1]) * t + dz * 1.2, gl, .85, 5.5)
            else: wall(ch, "conc", p, q, -.1, 4.5, (0, round(L / 4) * 16, 46, 62), tint, tint, (1, 1), n=max(1, round(L / 14)))
            y0 = 4.5
        wall(ch, b["fac"], p, q, y0, h, (uoff, uoff + round(L / 4) * 16, 0, (h - y0) * 4), bot, top, (.55 if front else .35, 0), n=max(1, round(L / 12)) if y0 < 9 else 1, level=level, tile=4)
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
            wall(ch, ["boarda", "boardb"][rng.integers(2)], (mx - ux, mz - uz), (mx + ux, mz + uz), h + .6 + level - float(ground_at(mx, mz)), h + 7.6 + level - float(ground_at(mx, mz)), (.5, 63.5, .5, 31.5), W3, W3, (0, 0))
            mx, mz = mx - dx * .15, mz - dz * .15; wall(ch, "flat", (mx + ux, mz + uz), (mx - ux, mz - uz), h + .6 + level - float(ground_at(mx, mz)), h + 7.6 + level - float(ground_at(mx, mz)), (0, 0, 0, 0), (36, 36, 44), (36, 36, 44), (0, 0))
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
        L = abs(p[0] - q[0]) + abs(p[1] - q[1]); wall(ch, "flat", p, q, -.15, y, (0, 0, 0, 0), (110, 110, 116), (180, 180, 186), n=max(1, int(L / 18)))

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
    y = h + float(ground_at(xm, z0 + 9)); roof(ch, x0, z0, x1, z1, y); TOPS[x0, z0, x1, z1] = y
    rects.append((x0, z0, x1, z1)); buildings.append(dict(ch=ch, r=(x0, z0, x1, z1), h=h, done=True))

def bowl(ch, xm, zm):
    """the way into the Rust Bowl, where the demolition derbies are: a gate in the back of the stands, facing north, with floodlights over it and scrap in front"""
    x0, x1, z0, z1, h, top = xm - 32, xm + 32, zm + 10.5, zm + 32.5, 10.5, 17.0; W3 = (255, 255, 255); T, D, S = (176, 150, 132), (112, 92, 84), (92, 74, 70); AMBER, FIRE = (255, 170, 50), (255, 130, 50)
    wall(ch, "rustbowl", (xm + 10, z0 - .5), (xm - 10, z0 - .5), 0, 10, (0, 64, 0, 31.5), W3, W3, (0, 0))
    for s in (1, -1):
        a, b = (x1, xm + 10) if s > 0 else (xm - 10, x0); wall(ch, "conc", (a, z0), (b, z0), 0, h, (0, 88, 20, 62), T, D, (1, .5), n=2); wall(ch, "flat", (a, z0 - .1), (b, z0 - .1), h - .6, h, (0, 0, 0, 0), AMBER, AMBER, (0, 0))
        m = xm + s * 21; wall(ch, "boarda" if s > 0 else "boardb", (m + 7, z0 - .3), (m - 7, z0 - .3), 2.4, 9.4, (.5, 63.5, .5, 31.5), W3, W3, (0, 0)); light(m, 4, z0 - 5, FIRE, .8, 10)
    for p, q in (((x0, z0), (x0, z1)), ((x0, z1), (x1, z1)), ((x1, z1), (x1, z0))): wall(ch, "conc", p, q, 0, h, (0, round((abs(p[0] - q[0]) + abs(p[1] - q[1])) / 4) * 16, 20, 62), T, D, (1, .3), n=2)
    u0, u1, w0 = x0 + 3, x1 - 3, z0 + 7                     # the upper stands, further in, and the ledge in front of them
    ch.mesh("flat").quad(V(x1, h, z0, c=S, lit=.4), V(x0, h, z0, c=S, lit=.4), V(x0, h, z1, c=S, lit=.4), V(x1, h, z1, c=S, lit=.4)); y = float(ground_at(xm, z0 + 9)); roof(ch, u0, w0, u1, z1, top + y); TOPS[x0, z0, x1, z1] = h + y; TOPS[u0, w0, u1, z1] = top + y
    for p, q in (((u1, w0), (u0, w0)), ((u0, w0), (u0, z1)), ((u0, z1), (u1, z1)), ((u1, z1), (u1, w0))): wall(ch, "conc", p, q, h, top, (0, round((abs(p[0] - q[0]) + abs(p[1] - q[1])) / 4) * 16, 0, 26), D, S, (.4, .2)); wall(ch, "flat", p, q, top, top + .5, (0, 0, 0, 0), FIRE, FIRE, (0, 0))
    for x in np.linspace(u0 + 4, u1 - 4, 5): ch.glows.append((x, top + .7, w0, AMBER, 2.2, 1))
    for s in (1, -1):                                         # floodlights that look into the ring, and two over the gate
        x = xm + s * 27
        for ax, az in ((.3, 0), (0, .3)): ch.mesh("flat").quad(V(x - ax, h, w0 - 1 - az, c=(96, 98, 112), lit=.5), V(x + ax, h, w0 - 1 + az, c=(96, 98, 112), lit=.5), V(x + ax, 26, w0 - 1 + az, c=(96, 98, 112), lit=.3), V(x - ax, 26, w0 - 1 - az, c=(96, 98, 112), lit=.3))
        wall(ch, "flat", (x + 4, w0 - 1), (x - 4, w0 - 1), 24.5, 28.5, (0, 0, 0, 0), (60, 58, 70), (60, 58, 70), (.3, .3)); wall(ch, "flat", (x - 4, w0 - .9), (x + 4, w0 - .9), 24.8, 28.2, (0, 0, 0, 0), W3, W3, (0, 0))
        for k in (-2.4, 0, 2.4): ch.glows.append((x + k, 28.6, w0 - 1, (240, 244, 255), 4.5, 0))
        light(xm + s * 6, 5, z0 - 4, FIRE, 1.3, 13); ch.glows.append((xm + s * 9, 10.6, z0 - .8, FIRE, 3.0, 0))
        x = xm + s * 14; m = ch.mesh("flat", True); r = [(x + .5 * np.cos(t), z0 - 2 + .5 * np.sin(t)) for t in np.linspace(0, 2 * np.pi, 7)]        # a fire in a drum
        m.grid([[V(a, y, b, c=(130, 60, 40), lit=.8) for a, b in r[::-1]] for y in (0, 1.1)]); ch.glows += [(x, 1.6, z0 - 2, FIRE, 2.2, 0), (x, 2.2, z0 - 2, (255, 210, 110), 1.1, 0)]; light(x, 2, z0 - 3, FIRE, 1.2, 8); circles.append((x, z0 - 2, .6))
        dice = np.random.default_rng(77 + s); x = xm + s * 30.5  # wrecks in a heap on either side
        for k in range(3):
            for q in range(int(dice.integers(2, 4))): scrap.wreck(ch.mesh("flat", True), V, dice.uniform(-.12, .12, 6), x + dice.uniform(-.3, .3), z0 - 5 - 4.2 * k, np.pi / 2 + dice.uniform(-.1, .1) + np.pi * dice.integers(2), int(dice.integers(99)), q * 1.05, .84)
        rects.append((x - 2.2, z0 - 14.6, x + 2.2, z0 - 3.8))
    rects.extend([(x0, z0, x1, z1), (u0, w0, u1, z1), (xm - 10, z0 - .6, xm + 10, z0)]); buildings.append(dict(ch=ch, r=(x0, z0, x1, z1), h=h, done=True))

def post(ch, x, z, r, y0, y1, c0, c1, lit=1.0, mat="flat", detail=False, rz=None):
    """a square pillar"""
    rz = rz or r; q = [(x - r, z + rz), (x + r, z + rz), (x + r, z - rz), (x - r, z - rz)]
    for a, b in zip(q, q[1:] + q[:1]): wall(ch, mat, a, b, y0, y1, (0, 16, 0, (y1 - y0) * 4), c0, c1, (lit, lit), detail)

def turned(ch, x, z, y, prof, n=8, sx=1.0):
    """a round thing, turned on a lathe: (radius, height, colour) from the bottom up; lit from inside, brighter on the side towards the street"""
    t = np.linspace(0, 2 * np.pi, n + 1)[::-1]; shade = lambda a, c: tuple(int(v * (.70 + .30 * -np.sin(a + .5))) for v in c)
    ch.mesh("flat").grid([[V(x + r * sx * np.cos(a), y + h, z + r * np.sin(a), c=shade(a, c), lit=0) for a in t] for r, h, c in prof])

def cuphall(ch, xm, zm):
    """the Street Cup's home: a hall of light facing north, with columns, flags, the winners' steps in front and the cup itself, as big as a house, on its roof"""
    x0, x1, z0, z1, h = xm - 30, xm + 30, zm + 10.5, zm + 32.5, 11.0; W3 = (255, 255, 255); T, D, N = (214, 210, 224), (120, 118, 140), (40, 44, 84); GOLD, PALE, DARK = (255, 200, 56), (255, 236, 160), (190, 120, 20)
    wall(ch, "cuphall", (xm + 10, z0 - .5), (xm - 10, z0 - .5), 0, 10, (0, 64, 0, 31.5), W3, W3, (0, 0))
    for s in (1, -1):                                         # its front: tall windows, and a gold edge along the top
        a, b = (x1, xm + 10) if s > 0 else (xm - 10, x0); wall(ch, "glass", (a, z0), (b, z0), 0, h, (0, 80, 0, 44), T, T, (.5, .2), n=2)
        q = ((xm + 10, z0), (xm + 10, z0 - .5)) if s > 0 else ((xm - 10, z0 - .5), (xm - 10, z0)); wall(ch, "flat", *q, 0, 10, (0, 0, 0, 0), D, D, (.6, .6))
        for k in range(3): x = xm + s * (12.5 + 7.5 * k); post(ch, x, z0 - 1.6, .55, 0, h - .8, (236, 230, 214), (190, 184, 180), .9); circles.append((x, z0 - 1.6, .8)); light(x, 3, z0 - 3.4, (255, 226, 160), 1.0, 8)
    wall(ch, "flat", (x1 + .5, z0 - 2.4), (x0 - .5, z0 - 2.4), h - .8, h + .5, (0, 0, 0, 0), N, N, (.4, .4)); wall(ch, "flat", (x1 + .5, z0 - 2.45), (x0 - .5, z0 - 2.45), h + .1, h + .5, (0, 0, 0, 0), GOLD, GOLD, (0, 0))
    for y, c in ((h - .8, (70, 66, 80)), (h + .5, (60, 58, 76))): ch.mesh("flat").quad(V(x1 + .5, y, z0 - 2.4, c=c, lit=.4), V(x0 - .5, y, z0 - 2.4, c=c, lit=.4), V(x0 - .5, y, z0, c=c, lit=.4), V(x1 + .5, y, z0, c=c, lit=.4))        # the ledge the columns carry
    for x, s in ((x1 + .5, 1), (x0 - .5, -1)): q = ((x, z0), (x, z0 - 2.4)); wall(ch, "flat", *(q if s > 0 else q[::-1]), h - .8, h + .5, (0, 0, 0, 0), N, N, (.4, .4))
    for p, q in (((x0, z0), (x0, z1)), ((x0, z1), (x1, z1)), ((x1, z1), (x1, z0))): L = abs(p[0] - q[0]) + abs(p[1] - q[1]); wall(ch, "conc", p, q, 0, h + .5, (0, round(L / 4) * 16, 16, 62), T, D, (1, .3), n=2)
    ch.mesh("flat").grid(face_up([[V(x, h + .5, z, c=(44, 44, 62), lit=.3) for x in np.linspace(x0, x1, 4)] for z in (z0, z1)]))
    # the cup, on a drum on the roof
    cz, y = z0 + 9, h + .5; STONE = (150, 146, 170)
    turned(ch, xm, cz, y, [(5.6, 0, N), (5.6, 2.2, STONE), (4.4, 2.2, STONE), (4.4, 3.4, N), (0, 3.4, N)])
    turned(ch, xm, cz, y + 3.4, [(2.9, 0, DARK), (2.6, .9, GOLD), (.8, 2.0, DARK), (.7, 3.4, GOLD), (1.3, 3.9, PALE), (.9, 4.4, DARK), (3.0, 6.0, GOLD), (4.1, 8.4, PALE), (4.4, 11.2, GOLD), (4.7, 11.6, PALE), (4.2, 11.6, DARK), (0, 9.4, (120, 70, 10))], 10)
    for s in (1, -1):                                         # its handles, seen from both sides
        arc = [(xm + s * (3.6 + 3.1 * np.sin(t)), y + 3.4 + 8.2 + 2.6 * np.cos(t), 2.6) for t in np.linspace(.15, np.pi - .1, 7)]
        for (ax, ay, _), (bx, by, _) in zip(arc, arc[1:]):
            c = [(xm + s * 3.6 + (px - xm - s * 3.6) * .72, y + 11.6 + (py - y - 11.6) * .72) for px, py in ((ax, ay), (bx, by))]
            for e, f in (((ax, ay), (bx, by)), ((bx, by), (ax, ay))):
                g = c if (e[0], e[1]) == (ax, ay) else c[::-1]; ch.mesh("flat").quad(V(e[0], e[1], cz, c=GOLD, lit=0), V(f[0], f[1], cz, c=GOLD, lit=0), V(g[1][0], g[1][1], cz, c=DARK, lit=0), V(g[0][0], g[0][1], cz, c=DARK, lit=0))
        ch.glows.append((xm + s * 5.0, y + 2.6, cz - 3, (255, 226, 150), 4.0, 0))
    ch.glows += [(xm, y + 16.4, cz, (255, 214, 110), 9.0, 0), (xm, y + 11, cz - 4.6, (255, 244, 200), 3.4, 1)]
    for s in (1, -1): light(xm + s * 6, 5, z0 - 5, (255, 214, 120), 1.5, 14)
    # the winners' steps on one side of the way in, a row of flags on the other and beyond
    px, pz = xm + 21, zm + 1.5
    for dx, top, c in ((0, 1.5, GOLD), (2.6, 1.0, (200, 210, 226)), (-2.6, .7, (214, 136, 78))):
        post(ch, px + dx, pz, 1.3, 0, top, D, W3, .8, rz=1.2); ch.mesh("flat").quad(*[V(px + dx + a * 1.3, top, pz + b * 1.2, c=c, lit=.2) for a, b in ((-1, 1), (1, 1), (1, -1), (-1, -1))]); wall(ch, "flat", (px + dx + .8, pz - 1.24), (px + dx - .8, pz - 1.24), top - .45, top - .15, (0, 0, 0, 0), c, c, (0, 0))
    rects.append((px - 3.9, pz - 1.2, px + 3.9, pz + 1.2)); light(px, 4, pz - 2, (255, 240, 210), 1.2, 9)
    for x, c in ((-29, (255, 60, 80)), (-24, (60, 200, 255)), (-19, (255, 206, 70)), (-14, (120, 255, 140)), (29, (200, 90, 255))):
        x += xm; z = zm + 2; post(ch, x, z, .09, 0, 9, (150, 154, 170), (190, 194, 210), .5, detail=True); circles.append((x, z, .25))
        for a, b in ((0, 1), (1, 0)):                         # a chequered end on each
            f = lambda u, v: (x + .1 + 2.7 * u, 8.9 - 2.2 * v - .25 * u); P = lambda u, v, k: V(f(u, v)[0], f(u, v)[1], z, c=k, lit=0)
            u0, u1 = (0, .6) if a == 0 else (.6, 0); ch.mesh("flat", True).quad(P(u0, 1, c), P(u1, 1, c), P(u1, 0, c), P(u0, 0, c))
            for i in range(2):
                for j in range(3): l, r_ = .6 + .2 * (i + a), .6 + .2 * (i + b); k = W3 if (i + j) % 2 else (16, 16, 22); ch.mesh("flat", True).quad(P(l, (j + 1) / 3, k), P(r_, (j + 1) / 3, k), P(r_, j / 3, k), P(l, j / 3, k))
    rects.append((x0, z0 - .6, x1, z1)); buildings.append(dict(ch=ch, r=(x0, z0, x1, z1), h=h, done=True))

def lot(ch, L):
    """the ground of a shop's lot: bays along the streets, asphalt, and grass where a bank is too steep to park on"""
    x0, z0, x1, z1 = L["box"]; xs = [x0, *[x for x in L["nx"] if x0 + 1.5 < x < x1 - 1.5], x1]; zs = [z0, z0 + 6, *[z for z in L["nz"] if z0 + 7.5 < z < z1 - 7.5], z1 - 6, z1]; NI, NJ = len(xs) - 1, len(zs) - 1
    def steep(a, b):
        if not 0 < b < NJ - 1 or not 0 <= a < NI: return False
        q = ground_at(np.array([xs[a], xs[a + 1], xs[a], xs[a + 1]]), np.array([zs[b], zs[b], zs[b + 1], zs[b + 1]])); return float(np.hypot(max(abs(q[1] - q[0]), abs(q[3] - q[2])) / (xs[a + 1] - xs[a]), max(abs(q[2] - q[0]), abs(q[3] - q[1])) / (zs[b + 1] - zs[b]))) > .30
    G = np.array([[steep(a, b) for a in range(NI)] for b in range(NJ)])
    for b in range(NJ):
        a = 0
        while a < NI:
            e = a + 1
            while e < NI and e - a < 7 and G[b, e] == G[b, a]: e += 1
            mat = "grass" if G[b, a] else "bays" if b in (0, NJ - 1) else "dirt" if L["at"] == (2, 4) else "asph"; y = CURB if G[b, a] else 0; c = (70, 130, 80) if G[b, a] else (206, 150, 108) if mat == "dirt" else GREY; ox, oz = (xs[a] // 8) * 8, (zs[b] // 8) * 8
            uv = (lambda x, z: ((x - xs[a]) * 11.85, (z - zs[b]) * 4)) if mat == "bays" else (lambda x, z: ((x - ox) * 4, (z - oz) * 4))
            X, Z = finer(xs[a:e + 1], (zs[b + 1], zs[b])); [ch.mesh(mat).grid([[V(x, y, z, *uv(x, z), c) for x in X[k:k + 9]] for z in Z]) for k in range(0, len(X) - 1, 8)]; a = e
    at = lambda a, b: 0 <= a < NI and 0 <= b < NJ and G[b, a]
    for b in range(NJ):                       # the kerb round the grass
        for a in range(NI):
            if not G[b, a]: continue
            for q, p0, p1 in (((a, b + 1), (xs[a], zs[b + 1]), (xs[a + 1], zs[b + 1])), ((a + 1, b), (xs[a + 1], zs[b + 1]), (xs[a + 1], zs[b])), ((a, b - 1), (xs[a + 1], zs[b]), (xs[a], zs[b])), ((a - 1, b), (xs[a], zs[b]), (xs[a], zs[b + 1]))):
                if not at(*q): wall(ch, "flat", p0, p1, -.1, CURB, (0, 0, 0, 0), (110, 110, 116), (180, 180, 186))

def block(i, j):
    x0, x1 = XS[i] + hwx(i), XS[i + 1] - hwx(i + 1); z0, z1 = ZS[j] + hwz(j), ZS[j + 1] - hwz(j + 1)
    cxm, czm = (x0 + x1) / 2, (z0 + z1) / 2; dist = district(cxm, czm)
    if (i, j) in PARKING:
        L = next(L for L in LOTS if L["at"] == (i, j)); czm = L["zm"]; lot(Chunk(f"lot{i}{j}"), L); ch = chunks[-1]
        for fx in (.25, .75):
            for fz in (.3, .7): lamp(ch, x0 + (x1 - x0) * fx, z0 + (z1 - z0) * fz, 1 if fx < .5 else -1, 0, 1.5, 9)
        if SHOPS[i, j][0] == "rustbowl": bowl(Chunk(f"shop{i}{j}"), cxm, czm)
        elif SHOPS[i, j][0] == "cuphall": cuphall(Chunk(f"shop{i}{j}"), cxm, czm)
        else: garage(Chunk(f"shop{i}{j}"), cxm, czm, *SHOPS[i, j])
        print("shop", SHOPS[i, j][0], "marker", cxm, czm - .5)
        return
    if (i, j) in PARK:
        ch = Chunk(f"park{i}{j}"); pavement(ch, x0, z0, x1, z0 + WALK, "n"); pavement(ch, x0, z1 - WALK, x1, z1, "s")
        pavement(ch, x0, z0 + WALK, x0 + WALK, z1 - WALK, "w"); pavement(ch, x1 - WALK, z0 + WALK, x1, z1 - WALK, "e")
        ground(ch, "grass", x0 + WALK, z0 + WALK, x1 - WALK, z1 - WALK, CURB, 11, c=(70, 130, 80), bends=True)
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
            rows = [[V(*np.insert(P(t, r), 1, CURB), *(np.array(P(t, r)) - (X, Z)) * (8 if mat == "walk" else 4), col) for t in an] for r in np.linspace(ro, rin, 2 if mat == "walk" else 5)]
            ch.mesh(mat).grid(face_up(rows))
        rows = [[V(*np.insert(P(t, ri), 1, y), c=(150, 150, 156)) for t in an] for y in (0, CURB)]
        ch.mesh("flat").grid(rows)
        q = sorted((X + sx * 26, X + sx * ri)); r_ = sorted((Z + sz * 26, Z + sz * ri))
        lo, hi = (wz0, wz1) if a == 0 else (ez0, ez1)
        if 0 < hi - lo < 12:                  # too little room for a house beside it: this one reaches the row behind, or there would be a way in between
            u0, u1 = sorted((X + sx * WALK, q[0] if a == 0 else q[1])); ground(ch, "grass", u0, lo, u1, hi, CURB, 14, c=(70, 130, 80), bends=True); r_ = [lo, r_[1]] if b == 1 else [r_[0], hi]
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
W3 = (255, 255, 255)
GATES = {"w": 20.0, "e": 250.0}; GATE_HALF = 9.0       # where the streets at these z go on out of the city, onto the highway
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
            g = GATES.get(side, 1e9); parts = [(t0, t1)] if not t0 < g < t1 else [(t0, g - GATE_HALF), (g + GATE_HALF, t1)]
            for u0, u1 in parts: ground(ch, "walk", *box(u0, u1, q0, q1), CURB, 9, c=(190, 190, 196), uv=(lambda x, z: ((x - t0) * 8, (z - q0) * 8)) if horiz else (lambda x, z: ((x - q0) * 8, (z - t0) * 8)))
            bl = out + sg * B
            for u0, u1 in parts:
                p, q = ((u0, bl), (u1, bl)) if horiz else ((bl, u0), (bl, u1))
                inward = {"n": True, "s": False, "w": False, "e": True}[side]
                if not inward: p, q = q, p
                k0, k1 = [((v[0], out) if horiz else (out, v[1])) for v in (p, q)]; wall(ch, "flat", k0, k1, -.15, CURB, (0, 0, 0, 0), (110, 110, 116), (180, 180, 186), n=max(1, int((u1 - u0) / 18)))        # the kerb
                wall(ch, "barrier", p, q, 0, 1.15, (0, max(1, round((u1 - u0) / 4)) * 32, 1, 31), (235, 235, 235), (235, 235, 235), n=max(2, int((u1 - u0) / 12)))
            for f in (.25, .75):
                t = t0 + (t1 - t0) * f; t += 14 * (t > g) if abs(t - g) < GATE_HALF + 3 else 0; lx, lz = (t, bl - sg * .5) if horiz else (bl - sg * .5, t); lamp(ch, lx, lz, 0 if horiz else -sg, -sg if horiz else 0)
            if side == "s": continue
            e0, e1 = (a - 60 if k == 0 else t0), (b + 60 if k == n - 1 else t1)
            gz = sorted((bl, bl + sg * 8)); [ground(ch, "grass", *box(u0, u1, *gz), CURB, 14, c=(50, 70, 60)) for u0, u1 in parts]; first = len(buildings)
            bz = sorted((bl + sg * 8, bl + sg * (8 + D))); dist = "ware" if side == "w" else ("home" if side == "n" else "down" if k in (1, 2, 3) else "neon")
            opp = {"n": "s", "w": "e", "e": "w"}[side]
            row(ch, t0, t1, lambda u0, u1: building(ch, *box(u0, u1, *bz), opp, dist), dist)
            for house in buildings[first:]:
                if side in GATES and house["r"][1] < g + GATE_HALF + 1 and house["r"][3] > g - GATE_HALF - 1: house["ghost"] = house["gate"] = True
    ch = Chunk("sea")                       # the bay to the south: nearly a mirror
    for k in range(6):
        xa, xb = X0 - 420 + k * 270, X0 - 420 + (k + 1) * 270
        ch.mesh("water").quad(V(xa, 0, Z1 + 430, c=(24, 40, 84), lit=0), V(xb, 0, Z1 + 430, c=(24, 40, 84), lit=0), V(xb, 0, Z1 + O + B, c=(16, 26, 56), lit=0), V(xa, 0, Z1 + O + B, c=(16, 26, 56), lit=0))
    FAR_C, NEAR_C = (24, 40, 84), (16, 26, 56); wq = lambda *q: ch.mesh("water").add([V(x, 0, z, c=c, lit=0) for x, z, c in q], [list(range(len(q)))]); zs, zc = Z1 + O + B, Z1 - R       # and round the two corners: beyond the bend, and out behind the houses
    for sx, X in ((1, X0), (-1, X1)):
        cx = X + sx * R; t = np.linspace(0, np.pi / 2, 13); arc = [(cx - sx * (R + O + B - .3) * np.cos(k), zc + (R + O + B - .3) * np.sin(k)) for k in t]; edge = [((x, z, NEAR_C), (x, zs, NEAR_C)) for x, z in arc]
        for near, end in (zip(edge, edge[1:])): q = [near[1], end[1], near[0], end[0]] if sx > 0 else [near[0], end[0], near[1], end[1]]; wq(*q)
        e = X - sx * (O + B - .3); o = X - sx * 420; q = [(o, zs, FAR_C), (e, zs, NEAR_C), (o, zc, FAR_C), (e, zc, NEAR_C)]; wq(*(q if sx > 0 else [q[1], q[0], q[3], q[2]]))
        e = X - sx * (O + B + 28); q = [(o, zc, FAR_C), (e, zc, NEAR_C), (o, zc - 420, FAR_C), (e, zc - 420, NEAR_C)]; wq(*(q if sx > 0 else [q[1], q[0], q[3], q[2]]))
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
            ch.mesh("flat").grid([[V(*np.insert(P(t, R + 11), 1, y), c=c) for t in an[::-1]] for y, c in ((-.15, (110, 110, 116)), (CURB, (180, 180, 186)))])
            if b == 0 or True:
                rows = [[V(*np.insert(P(t, r), 1, CURB if b == 0 else -.02), *(np.array(P(t, r)) - (X, Z)) * 4, (50, 70, 60)) for t in an[::2]] for r in (R + 14, R + 34)]
                if b == 0: ch.mesh("grass").grid(face_up(rows))
            for t in (.2, .5, .8): lx, lz = P(t * np.pi / 2, R + 13.5); lamp(ch, lx, lz, sx * np.cos(t * np.pi / 2), sz * np.sin(t * np.pi / 2))
            if b == 0:
                e = 14 + 34
                for (qx, qz, w, d) in ((X - sx * 41, Z + sz * 36, 24, 52), (X + sx * 36, Z - sz * 41, 52, 24), (X - sx * 16, Z - sz * 16, 26, 26)):
                    building(ch, qx - w / 2, qz - d / 2, qx + w / 2, qz + d / 2, ("e" if sx > 0 else "w") + ("s" if sz > 0 else "n"), "down" if w == d else "mid0")

def gate(side):
    """a street that goes on out of the city: under a sign, along between two barriers, and below the highway into the dark"""
    g = GATES[side]; sg = -1 if side == "w" else 1; X = (XS[0] if sg < 0 else XS[-1]) + sg * 11; at = lambda d: X + sg * d; W = GATE_HALF - .6; ch = Chunk("gate" + side); END = 68.0; r = np.random.default_rng(ord(side))
    ch.mesh("road2").grid(face_up([[V(at(d), 0, g + q * 7.5, 64 + q * 64, d * 4, (206, 208, 216)) for q in (-1, -.5, 0, .5, 1)] for d in np.linspace(0, END, 8)]))
    for s in (1, -1):
        ch.mesh("asph").grid(face_up([[V(at(d), -.01, g + s * v, v * 5, d * 5) for v in (7.5, GATE_HALF)] for d in np.linspace(0, END, 6)]))
        p, q = (at(3), g + s * GATE_HALF), (at(END), g + s * GATE_HALF); p, q = (p, q) if s * sg < 0 else (q, p); wall(ch, "barrier", p, q, 0, 1.15, (0, 16 * 32, 1, 31), (235, 235, 235), (235, 235, 235), n=6)
        a, b = sorted((g + s * GATE_HALF, g + s * 46)); c, d_ = sorted((at(11), at(END))); ground(ch, "grass", c, a, d_, b, CURB, 14, c=(50, 74, 62))
        for d in np.arange(14, 46, 6.5): tree(ch, at(d + r.uniform(-1, 1)), g + s * (GATE_HALF + r.uniform(3, 6)))
        lamp(ch, at(22), g + s * (GATE_HALF + .4), 0, -s)
    # the sign
    post = [(at(5), g - s * (GATE_HALF + .5)) for s in (1, -1)]; steel = (120, 124, 134)
    for x, z in post:
        for ax, az in ((.16, 0), (0, .16)): ch.mesh("flat").quad(V(x - ax, 0, z - az, c=steel, lit=.6), V(x + ax, 0, z + az, c=steel, lit=.6), V(x + ax, 8.4, z + az, c=steel, lit=.6), V(x - ax, 8.4, z - az, c=steel, lit=.6))
    left, right = (g + W, g - W) if sg < 0 else (g - W, g + W); face = lambda mat, z0, z1, y0, y1, uv, c, d: wall(ch, mat, (at(d), z0), (at(d), z1), y0, y1, uv, c, c, (0, 0))      # towards those who leave
    face("flat", left, right, 8.0, 8.4, (0, 0, 0, 0), steel, 5); face("flat", right, left, 5.2, 8.4, (0, 0, 0, 0), (40, 44, 50), 5.1); m = (left + right) / 2; k = np.sign(right - left)
    face("ways", m - k * 7.6, m - k * .3, 5.2, 8.2, (.5, 63.5, .5, 15.5), W3, 4.9); face("ways", m + k * .3, m + k * 7.6, 5.2, 8.2, (.5, 63.5, 16.5, 31.5), W3, 4.9)
    # the highway over it, and nothing to be seen below
    for y0, y1, mat, c, d, w in ((5.4, 7.6, "conc", (150, 148, 160), 50, 46), (7.6, 8.7, "barrier", (235, 235, 235), 50, 46), (-.5, 5.5, "flat", (7, 7, 13), 66, 46)): u = 0 if mat == "flat" else w * 8; face(mat, m - k * w, m + k * w, y0, y1, (0, u, 1, 31) if mat == "barrier" else (0, u // 2, 0, 9), c, d)
    face("flat", m - k * 46, m + k * 46, 5.4, 5.65, (0, 0, 0, 0), (255, 190, 80), 49.9)
    for s in (1, -1): wall(ch, "conc", *[(at(50), g + s * v) for v in ((9, 12) if s * k > 0 else (12, 9))], -.5, 5.4, (0, 12, 0, 24), (130, 128, 140), (130, 128, 140))
    for v in (-34, -12, 12, 34): ch.glows.append((at(51), 14.5, g + v, SODIUM, 2.6, 1))

SHOWN, APPROACH = [], []
def way_out():
    """the bridge to the hillside (deck_plan.py): two blocks of the city, the deck and the loop"""
    global OLD, LIFT
    OLD = len(buildings); X, H = deck_plan.DECK_X, deck_plan.DECK_HALF + .8; x0, x1 = XS[4] + hwx(4), XS[5] - hwx(5); Rim, Face, Under = (196, 192, 204), (168, 164, 176), (110, 108, 122); D = 20.0
    A = lambda x, y, z, *r, **k: V(x, y - float(ground_at(x, z)), z, *r, **k)          # as high above the sea
    # ---- the first block: houses on both sides of the approach
    za, zb = ZS[4] + hwz(4), ZS[5] - hwz(5); w, e = Chunk("way0w"), Chunk("way0e"); wx, ex = X - H - 1, X + H + 1; dist = district(190, 200)
    for ch, a, b in ((w, x0, X - H), (e, X + H, x1)): pavement(ch, a, za, b, za + WALK, "n"); pavement(ch, a, zb - WALK, b, zb, "s")
    pavement(w, x0, za + WALK, x0 + WALK, zb - WALK, "w"); pavement(e, x1 - WALK, za + WALK, x1, zb - WALK, "e")
    row(w, x0 + WALK, wx, lambda a, b: building(w, a, za + WALK, b, za + WALK + D, "n" + ("w" if a < x0 + 6 else "") + ("e" if b > wx - 1 else ""), dist), dist)
    row(w, x0 + WALK, wx, lambda a, b: building(w, a, zb - WALK - D, b, zb - WALK, "s" + ("w" if a < x0 + 6 else "") + ("e" if b > wx - 1 else ""), dist), dist)
    row(w, za + WALK + D, zb - WALK - D, lambda a, b: building(w, x0 + WALK, a, x0 + WALK + D, b, "w", dist), dist); row(w, za + WALK + D, zb - WALK - D, lambda a, b: building(w, wx - D, a, wx, b, "e", dist), dist)
    row(e, za + WALK, zb - WALK, lambda a, b: building(e, ex, a, x1 - WALK, b, "ew" + ("n" if a < za + 6 else "") + ("s" if b > zb - 6 else ""), dist), dist)
    for x in (x0 + 24, x0 + 52): lamp(w, x, za + .9, 0, -1); lamp(w, x, zb - .9, 0, 1)
    lamp(e, x1 - 8, za + .9, 0, -1); lamp(e, x1 - 8, zb - .9, 0, 1)
    # ---- the second: the loop in its green, and houses along the street in the east
    zc, zd = ZS[5] + hwz(5), ZS[6] - hwz(6); g = Chunk("way1g"); e2 = Chunk("way1e"); mouth = (deck_plan.LOOP_X - 8, deck_plan.LOOP_X + 8); dist = district(230, 300)
    pavement(g, x0, zc, X, zc + WALK, "n"); pavement(e2, X, zc, x1, zc + WALK, "n"); pavement(g, x0, zc + WALK, x0 + WALK, zd - WALK, "w"); pavement(e2, x1 - WALK, zc + WALK, x1, zd - WALK, "e")
    pavement(g, x0, zd - WALK, mouth[0], zd, "s"); pavement(g, mouth[1], zd - WALK, X, zd, "s"); pavement(e2, X, zd - WALK, x1, zd, "s")
    for q in ((x0 + WALK, zc + WALK, ex, zd - 34), (x0 + WALK, zd - 34, mouth[0], zd - WALK), (mouth[1], zd - 34, ex, zd - WALK)): ground(g, "grass", *q, CURB, 11, c=(70, 130, 80), bends=True)
    ground(g, "asph", mouth[0], zd - 34, mouth[1], zd + .01, -.02, 8)
    row(e2, zc + WALK, zd - WALK, lambda a, b: building(e2, ex, a, x1 - WALK, b, "ew" + ("n" if a < zc + 6 else "") + ("s" if b > zd - 6 else ""), dist), dist)
    for k in range(400):
        x, z = rng.uniform(x0 + 8, X - H - 3), rng.uniform(zc + 8, zd - 8)
        if k % 9 == 0 and max(float(deck_plan.inside(S, x, z)[0]) for S in DECK) < -3.5: tree(g, x, z)
    edge = [(x0 + WALK, zd - WALK), (mouth[0], zd - WALK)], [(mouth[1], zd - WALK), (X - H, zd - WALK)], [(X - H, zc + WALK), (x0 + WALK, zc + WALK)], [(x0 + WALK, zc + WALK), (x0 + WALK, zd - WALK)]
    for p, q in edge: L = np.hypot(q[0] - p[0], q[1] - p[1]); wall(g, "conc", p, q, 0, 1.0, (0, L * 4, 8, 12), Rim, Rim, n=max(1, int(L / 9)))
    rects.extend([(x0 + WALK, zc + WALK, mouth[0] + 1, zd - WALK), (mouth[1] - 1, zc + WALK, ex, zd - WALK), (x0 + WALK, zc + WALK, ex, zc + 24)])
    # ---- the deck and the loop
    pieces = {}
    def over(k, x, z): return float(deck_plan.inside(DECK[1 - k], x, z)[0])
    for k, S in enumerate(DECK):
        t = np.gradient(S[:, :2], axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; n = np.stack([t[:, 1], -t[:, 0]], 1); s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(S[:, :2], axis=0).T))])      # n: to the left
        for p in range(0, len(S) - 1, 6):
            idx = range(p, min(p + 7, len(S))); ch = Chunk(f"way{k}_{p}"); SHOWN.append(ch.name); mid = S[min(p + 3, len(S) - 1)]
            wide = (1, .5, 0, -.5, -1) if k == 0 else (1, 0, -1)
            ch.mesh("road2" if k == 0 else "asph").grid(face_up([[A(*np.insert(S[i, :2] + n[i] * S[i, 3] * q, 1, S[i, 2] + (.02 if k == 0 else 0)), q * 64 if k == 0 else q * 25, s[i] * (4 if k == 0 else 5), c=(196, 198, 208)) for q in wide] for i in idx]))
            for side in (1, -1):
                e_ = [S[i, :2] + n[i] * (S[i, 3] + .1) * side for i in idx]; o_ = [S[i, :2] + n[i] * (S[i, 3] + .8) * side for i in idx]
                for a in range(len(e_) - 1):               # no parapet where the loop joins the deck
                    i, j = idx[a], idx[a + 1]
                    def part(P, Q, d):                        # as far as it stands free: to where the two parapets cross
                        at_ = lambda t: over(k, *(P + (Q - P) * t)) + d; f0, f1 = at_(0) > 0, at_(1) > 0
                        if f0 and f1: return None
                        if f0 == f1: return 0.0, 1.0
                        lo_, hi_ = 0.0, 1.0
                        for _ in range(20): md = (lo_ + hi_) / 2; lo_, hi_ = (md, hi_) if (at_(md) > 0) == f0 else (lo_, md)
                        return (lo_, 1.0) if f0 else (0.0, lo_)
                    free = part(e_[a], e_[a + 1], .1)
                    if not free: continue
                    ta, tb = free; free = part(o_[a], o_[a + 1], .8) or ((tb, tb) if ta == 0 else (ta, ta))
                    keep = e_[a], e_[a + 1], o_[a], o_[a + 1]; cut_ = lambda p, q, t: p + (q - p) * t
                    e_[a], e_[a + 1], o_[a], o_[a + 1] = cut_(keep[0], keep[1], ta), cut_(keep[0], keep[1], tb), cut_(keep[2], keep[3], free[0]), cut_(keep[2], keep[3], free[1])
                    ha, hb = cut_(S[i, 2], S[j, 2], ta), cut_(S[i, 2], S[j, 2], tb); L_ = (s[j] - s[i]) * 8; u0_ = s[i] * 8 % 32 + L_ * ta; m = ch.mesh("barrier"); u = (u0_, u0_ + L_ * (tb - ta)); lo = lambda q: float(ground_at(*q)) - .2
                    q4 = lambda mat, P, Q, y, v, c, lit=1.0: ch.mesh(mat).grid([[A(P[0], y[0], P[1], u[0], v[0], c, lit), A(Q[0], y[1], Q[1], u[1], v[0], c, lit)], [A(P[0], y[2], P[1], u[0], v[1], c, lit), A(Q[0], y[3], Q[1], u[1], v[1], c, lit)]])
                    f = (lambda P, Q: (P, Q)) if side < 0 else (lambda P, Q: (Q, P)); F = lambda ya, yb: (ya, yb) if side < 0 else (yb, ya)
                    P, Q = f(e_[a + 1], e_[a]); y = F(hb, ha); q4("barrier", P, Q, (*y, y[0] + 1.05, y[1] + 1.05), (31, 1), (235, 235, 235))        # towards the road
                    # it stands free over the streets and the bay; the rest reaches the ground, and ends at the walls across (below), not somewhere in the street
                    cz = [zd - 1] if k else [zb - 1, zc + 1, zd - 1]; za_, zb_ = o_[a][1], o_[a + 1][1]
                    ts = [0.0] + sorted(t for t in ((c_ - za_) / (zb_ - za_) for c_ in cz if abs(zb_ - za_) > 1e-6) if .001 < t < .999) + [1.0]
                    for t0, t1 in zip(ts, ts[1:]):
                        o0, o1 = cut_(o_[a], o_[a + 1], t0), cut_(o_[a], o_[a + 1], t1); h0, h1 = cut_(ha, hb, t0), cut_(ha, hb, t1); zm = (o0[1] + o1[1]) / 2
                        P, Q = f(o0, o1); y = F(h0, h1); ut = u; u = (ut[0] + (ut[1] - ut[0]) * t0, ut[0] + (ut[1] - ut[0]) * t1)
                        under = zm > zd - 1 and p > 6 if k else zb - 1 < zm < zc + 1 or zm > zd - 1
                        g_ = F(lo(o0), lo(o1)) if not under else (y[0] - 1.5, y[1] - 1.5); g_ = (min(g_[0], y[0]), min(g_[1], y[1]))
                        q4("conc", P, Q, (*g_, y[0] + 1.05, y[1] + 1.05), ((y[0] + 1.05 - g_[0]) * 4, 0), Face); u = ut
                    P, Q = (e_[a], e_[a + 1]) if side > 0 else (e_[a + 1], e_[a]); O, N = (o_[a], o_[a + 1]) if side > 0 else (o_[a + 1], o_[a]); y = F(hb, ha)
                    ch.mesh("flat").grid(face_up([[A(q[0], h + 1.05, q[1], c=Rim, lit=.7) for q, h in ((e_[a], ha), (e_[a + 1], hb))], [A(q[0], h + 1.05, q[1], c=Rim, lit=.7) for q, h in ((o_[a], ha), (o_[a + 1], hb))]]))
                    if a % 3 == 1 and (k == 1 or side == (1 if (i // 3) % 2 else -1)):
                        q = (o_[a] + e_[a]) / 2; y0 = ha + 1.0 - float(ground_at(*q)); d = -n[i] * side; fl = ch.mesh("flat", True); c = (112, 98, 88)
                        for ax, az in ((.09, 0), (0, .09)): fl.quad(V(q[0] - ax, y0, q[1] - az, c=c, lit=.4), V(q[0] + ax, y0, q[1] + az, c=c, lit=.4), V(q[0] + ax, y0 + 6, q[1] + az, c=c, lit=.4), V(q[0] - ax, y0 + 6, q[1] - az, c=c, lit=.4))
                        r = d * 1.6; w_ = np.array([-d[1], d[0]]) * .16; fl.quad(*[V(*np.insert(q + v, 1, y0 + 6), c=(255, 232, 190), lit=0) for v in (-w_, w_, r + w_, r - w_)]); fl.quad(*[V(*np.insert(q + v, 1, y0 + 6), c=(255, 232, 190), lit=0) for v in (w_, -w_, r - w_, r + w_)])
                        ch.glows.append((*np.insert(q + r, 1, y0 + 5.9), SODIUM, 2.6, 1)); light(q[0] + r[0] * 2, y0 + 5, q[1] + r[1] * 2, SODIUM, 1.6, 10)
                    e_[a], e_[a + 1], o_[a], o_[a + 1] = keep
            r = [i for i in idx if S[i, 1] > zd - 5 and p > 6]
            if k and len(r) > 1: ch.mesh("conc").grid(face_up([[A(*np.insert(S[i, :2] + n[i] * (S[i, 3] + .8) * q, 1, S[i, 2] - 1.5), q * 24, S[i, 1] * 4, c=Under) for q in (1, -1)] for i in r])[::-1])
            if k == 0:                                      # its underside, where one drives below it
                r = [i for i in idx if zb - 8 < S[i, 1] < zc + 8 or S[i, 1] > zd - 8]
                if len(r) > 1: ch.mesh("conc").grid([[A(X + q, S[i, 2] - 1.5, S[i, 1], q * 4, S[i, 1] * 4, c=Under) for q in (H, 0, -H)][::1 if face_up([[A(X + q, 0, S[i, 1]) for q in (H, 0, -H)] for i in r])[0][0][2] != S[r[0], 1] else -1] for i in r])
    dh = lambda z: float(np.interp(z, DECK[0][:, 1], DECK[0][:, 2])); ab = by_name[f"h4{5}"]
    for z, s, W in ((zb - 1, 1, 0), (zc + 1, -1, 0), (zd - 1, 1, 3)):    # where it leaves the ground: a wall across, with a lit edge
        y = float(ground_at(X, z)); p, q = ((X - H - W, z), (X + H, z)) if s > 0 else ((X + H, z), (X - H, z)); ch = Chunk(f"abut{int(z)}"); SHOWN.append(ch.name)
        ch.mesh("conc").grid([[A(p[0] + (q[0] - p[0]) * t, h, z, t * H * 8, (dh(z) - h) * 4, c=Face) for t in (0, .5, 1)] for h in (y - .4, dh(z) - 1.4)])
        ch.mesh("flat").grid([[A(p[0] + (q[0] - p[0]) * t, h, z + s * .06, c=(255, 190, 80), lit=0) for t in (0, 1)] for h in (dh(z) - 1.4, dh(z) - 1.0)])
        light(X, 4, z + s * 3, (255, 200, 130), 1.3, 8); rects.append((X - H - W, min(z, z - s * 6), X + H, max(z, z - s * 6)))
    rects.append((X - H, za + 5.5, X + H, zb - 1)); rects.append((X + H - 3, zb - 1 - 80, X + H + 2, zb - 6)); APPROACH.extend((r, dh(zb) + 1) for r in rects[-2:])
    pier = Chunk("piers"); SHOWN.append("piers")
    for z in (376, 416):
        for s in (1, -1):
            for a, b in (((-1, 1), (1, 1)), ((1, 1), (1, -1)), ((1, -1), (-1, -1)), ((-1, -1), (-1, 1))): wall(pier, "conc", (X + s * 5.5 + a[0], z + a[1]), (X + s * 5.5 + b[0], z + b[1]), -1, dh(z) - 1.4, (0, 8, 0, 40), Under, Face)
    # ---- on over the bay: always drawn, never driven on
    far = Chunk("span"); RED, DARK = (236, 84, 62), (150, 44, 44); m = far.mesh("flat"); z0 = DECK[0][-1, 1]; y0 = DECK[0][-1, 2]; T = (520.0, 740.0); W = deck_plan.DECK_HALF; Y = lambda z: y0 + 6 * np.sin(np.pi * np.clip((z - z0) / 480, 0, 1))
    zs = np.arange(z0, 921, 40.0); far.mesh("road2").grid(face_up([[V(X + q * W, Y(z), z, q * 64, (z - z0) * 1, lit=.3) for q in (1, 0, -1)] for z in zs]))
    for s in (1, -1):
        for a, b in zip(zs, zs[1:]):
            for p, q in ((a, b), (b, a)): m.quad(V(X + s * H, Y(p) - 1.6, p, c=DARK, lit=0), V(X + s * H, Y(q) - 1.6, q, c=DARK, lit=0), V(X + s * H, Y(q) + 1.1, q, c=RED, lit=0), V(X + s * H, Y(p) + 1.1, p, c=RED, lit=0))
        for t in T:
            xx = X + s * (H + 1); far.glows.append((xx, y0 + 47, t, (255, 60, 50), 3.4, 2))
            for dx, dz in ((1.3, 0), (0, 1.3)): m.quad(V(xx - dx, -3, t - dz, c=DARK, lit=0), V(xx + dx, -3, t + dz, c=DARK, lit=0), V(xx + dx, y0 + 46, t + dz, c=RED, lit=0), V(xx - dx, y0 + 46, t - dz, c=RED, lit=0)); m.quad(V(xx + dx, -3, t + dz, c=DARK, lit=0), V(xx - dx, -3, t - dz, c=DARK, lit=0), V(xx - dx, y0 + 46, t - dz, c=RED, lit=0), V(xx + dx, y0 + 46, t + dz, c=RED, lit=0))
        cable = lambda z: Y(z) + (6 + 36 * ((z - 630) / 110) ** 2 if T[0] <= z <= T[1] else max(1.1, 42 - (abs(z - 630) - 110) * .5)); cs = np.arange(436, 830, 14.0)
        for i, (a, b) in enumerate(zip(cs, cs[1:])):
            for p, q in ((a, b), (b, a)): m.quad(V(X + s * H, cable(p) - .2, p, c=(230, 120, 90), lit=0), V(X + s * H, cable(q) - .2, q, c=(230, 120, 90), lit=0), V(X + s * H, cable(q) + .2, q, c=(230, 120, 90), lit=0), V(X + s * H, cable(p) + .2, p, c=(230, 120, 90), lit=0))
            if i % 2: far.glows.append((X + s * H, cable(a) + .4, a, (255, 226, 190), 1.6, 0)); [m.quad(V(X + s * H, Y(a), a - d, c=(170, 96, 80), lit=0), V(X + s * H, Y(a), a + d, c=(170, 96, 80), lit=0), V(X + s * H, cable(a), a + d, c=(170, 96, 80), lit=0), V(X + s * H, cable(a), a - d, c=(170, 96, 80), lit=0)) for d in (.08, -.08)]
    for t in T:
        for y in (12, 27, 40):
            for p, q in ((X - H - 1, X + H + 1), (X + H + 1, X - H - 1)): m.quad(V(p, y0 + y, t, c=RED, lit=0), V(q, y0 + y, t, c=RED, lit=0), V(q, y0 + y + 2.4, t, c=RED, lit=0), V(p, y0 + y + 2.4, t, c=RED, lit=0))
    # ---- for the sight from up there
    xx, zz = np.meshgrid(GX0 + (np.arange(GW) + .5) * GS, GZ0 + (np.arange(GH) + .5) * GS); LIFT = np.zeros((GH, GW), np.float32)
    for S in DECK: q, h = deck_plan.inside(S, xx, zz); LIFT = np.maximum(LIFT, np.where(q > 0, np.maximum(h - ground_at(xx, zz), .05), 0)).astype(np.float32)
    with open(ROOT + "/src/deck_line.h", "w") as f:
        f.write("/* made by tools/gen_city.py from tools/deck_plan.py: x, z, height, half width along the bridge to the hillside and the ramp up to it */\n")
        for name, S in zip(("DECK_MAIN", "DECK_LOOP"), DECK): f.write(f"static const float {name}[][4] = {{\n" + "".join("    { %s },\n" % ", ".join("%.2ff" % v for v in p) for p in S) + "};\n")

def street_side(x, z):
    """can this point be seen from a street at ground level (not inside a block)?"""
    if abs(abs(x - deck_plan.DECK_X) - deck_plan.DECK_HALF - .8) < 3 and ZS[4] < z < ZS[6]: return True        # it stands beside the way out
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
    for j in range(NZ - 1):
        if (i, j) in LATER:
            PARKING.discard((i, j)); lists = (chunks, lights, rects, circles, buildings); n = [len(l) for l in lists]; block(i, j)
            for l, k in zip(lists, n): del l[k:]
            PARKING.add((i, j))
        n = [len(l) for l in (chunks, lights, rects, circles, buildings)]; block(i, j)
        if (i, j) in deck_plan.BLOCKS:                     # they made way for the bridge to the hillside
            for l, k in zip((chunks, lights, rects, circles), n): del l[k:]
            for b in buildings[n[4]:]: b["ghost"] = True
rim(); [gate(s) for s in GATES]

def segment(x, j):
    """the piece of the street along ZS[j] that x lies in: what stands on it belongs to the same chunk, so both are seen together"""
    for i in range(1, NX - 1):
        if abs(x - XS[i]) <= hwx(i): return by_name[f"x{i}{j}"]
    if j not in (0, NZ - 1):
        if x < XS[0] + hwx(0): return by_name[f"x0{j}"]
        if x > XS[-1] - hwx(NX - 1): return by_name[f"x{NX - 1}{j}"]
    return by_name[f"h{int(np.clip(np.searchsorted(XS, x) - 1, 0, NX - 2))}{j}"]
def along(x0, x1, j, step):
    """x0 to x1 in pieces that end where the street's chunks do; each with its chunk"""
    cuts = sorted({x0, x1} | {c for i in range(1, NX - 1) for c in (XS[i] - hwx(i), XS[i] + hwx(i)) if x0 < c < x1} | ({c for c in (XS[0] + hwx(0), XS[-1] - hwx(NX - 1)) if x0 < c < x1} if j not in (0, NZ - 1) else set()))
    for a, b in zip(cuts, cuts[1:]): yield segment((a + b) / 2, j), np.linspace(a, b, max(1, int(np.ceil((b - a) / step))) + 1)
def strip(ch, mat, xs, prof, z, tex=4.0, lit=1.0, detail=False):
    """a profile of (across, height, colour) drawn along a street; seen from the side that lies to the left of the way the profile runs, looking along +x"""
    L = np.concatenate([[0], np.cumsum([np.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(prof, prof[1:])])])
    m = ch.mesh(mat, detail)
    for k in range(len(prof) - 1):
        for p in range(0, len(xs) - 1, 8):
            X = xs[p:p + 9]; m.grid([[V(x, q[1], z + q[0], (x - xs[0]) * tex, l * tex, q[2], lit) for x in X] for q, l in ((prof[k], L[k]), (prof[k + 1], L[k + 1]))])
def beam(ch, x, z0, z1, r, y0, y1, c, lit=1.0, mat="flat"):
    """a girder across the street"""
    for a, b in (((x - r, z0), (x - r, z1)), ((x + r, z1), (x + r, z0))): wall(ch, mat, a, b, y0, y1, (0, 32, 0, 8), c, c, (lit, lit))
    ch.mesh(mat).quad(V(x - r, y0, z0, c=c, lit=lit), V(x + r, y0, z0, c=c, lit=lit), V(x + r, y0, z1, c=c, lit=lit), V(x - r, y0, z1, c=c, lit=lit))

def tunnel():
    i, j, x0, x1 = TUNNEL; z = ZS[j]; W, T = (206, 200, 190), (150, 140, 132)
    for ch, xs in along(x0, x1, j, 8.5):
        for s in (1, -1):                       # the walls lean into the roof; a bright band runs along each
            p = [(9.5 * s, 0, T), (9.5 * s, 1.5, W)]; q = [(9.5 * s, 1.9, W), (9.5 * s, 4.3, T), (6.4 * s, 6.3, T), (0, 6.8, (120, 112, 110))]
            band = [(9.5 * s, 1.5, (255, 170, 70)), (9.5 * s, 1.9, (255, 170, 70))]
            for prof, mat, lit in ((p, "conc", 1), (q, "conc", 1), (band, "flat", 0)): strip(ch, mat, xs, prof if s < 0 else prof[::-1], z, lit=lit)
        B, E = (92, 88, 102), (142, 134, 146)          # its outside: for whoever stands in the lot beside it, or looks down on it
        for prof in ([(13, 0, B), (13, 8.6, E)], [(13, 8.6, (74, 74, 88)), (-13, 8.6, (74, 74, 88))], [(-13, 8.6, E), (-13, 0, B)]): strip(ch, "conc", xs, prof, z)
    for k, x in enumerate(np.arange(x0 + 5, x1 - 2, 10.5)):
        ch = segment(x, j); c = (255, 226, 178)
        for s in (1, -1):
            ch.mesh("flat").quad(V(x - 1.3, 6.42, z + 5.0 * s - .25, c=c, lit=0), V(x + 1.3, 6.42, z + 5.0 * s - .25, c=c, lit=0), V(x + 1.3, 6.42, z + 5.0 * s + .25, c=c, lit=0), V(x - 1.3, 6.42, z + 5.0 * s + .25, c=c, lit=0))
        ch.glows.append((x, 6.2, z + 5.0 * (1 if k & 1 else -1), SODIUM, 1.8, 1)); light(x, 5.2, z, (255, 170, 90), 1.7, 8)
    for x, s in ((x0, -1), (x1, 1)):            # a portal at each end: what is left of the wall round the opening
        ch = segment(x, j); m = ch.mesh("conc"); arch = [(-9.5, 0), (-9.5, 4.3), (-6.4, 6.3), (0, 6.8), (6.4, 6.3), (9.5, 4.3), (9.5, 0)]; rim_ = [(-13, 0), (-13, 8.6), (-6.4, 9.2), (0, 9.4), (6.4, 9.2), (13, 8.6), (13, 0)]
        A = [[V(x, y, z - a * s, -a * 4 * s, -y * 4, (176, 170, 176)) for a, y in e] for e in (arch, rim_)]; m.grid(A)
        wall(ch, "flat", (x + s * .15, z + 13 * s), (x + s * .15, z - 13 * s), 9.0, 9.4, (0, 0, 0, 0), (255, 170, 70), (255, 200, 110), (0, 0))
        light(x + s * 4, 6, z, (255, 180, 100), 1.2, 9)
    for s in (1, -1): rects.append((x0, min(z + s * 9.5, z + s * 13), x1, max(z + s * 9.5, z + s * 13))); TOPS[rects[-1]] = -8.6        # as high as OVER in src/streets.c

def freeway():
    j = FREEWAY; z = ZS[j]; x0, x1 = XS[0] - 21.5, XS[-1] + 21.5; U, F, R_ = (120, 118, 132), (196, 192, 204), (150, 150, 160)
    for ch, xs in along(x0, x1, j, 13):
        strip(ch, "conc", xs, [(6.4, 11.6, F), (6.4, 9.6, R_), (5.2, 9.2, U), (-5.2, 9.2, U), (-6.4, 9.6, R_), (-6.4, 11.6, F)][::-1], z)
        strip(ch, "road2", xs, [(6.2, 10.7, R_), (-6.2, 10.7, R_)], z, tex=5)
        for s in (6.2, -6.2): strip(ch, "barrier", xs, [(s, 10.7, F), (s, 11.6, F)] if s > 0 else [(s, 11.6, F), (s, 10.7, F)], z, lit=.6)
    for i in range(NX - 1):
        a, b = XS[i] + hwx(i) + 15, XS[i + 1] - hwx(i + 1) - 15; n = int((b - a) // 24) + 1
        for x in np.linspace(a, b, n):
            ch = segment(x, j)
            for s in (1, -1): post(ch, x, z + 8.7 * s, .62, 0, 8.4, (150, 146, 158), (176, 170, 180), mat="conc"); circles.append((x, z + 8.7 * s, .8))
            beam(ch, x, z - 9.3, z + 9.3, .7, 8.3, 9.3, (168, 164, 176), mat="conc")
            ch.mesh("flat").quad(V(x - .3, 8.26, z - 3, c=(210, 236, 255), lit=0), V(x + .3, 8.26, z - 3, c=(210, 236, 255), lit=0), V(x + .3, 8.26, z + 3, c=(210, 236, 255), lit=0), V(x - .3, 8.26, z + 3, c=(210, 236, 255), lit=0))
            ch.glows.append((x, 8.1, z, (190, 225, 255), 2.6, 0)); light(x, 6.5, z, (170, 205, 255), 1.3, 8)
    for x in (x0 + .5, x1 - .5): post(segment(x, j), x, z, 1.4, 0, 12.6, (110, 108, 120), (150, 146, 160), mat="conc", rz=7)

def bridge():
    j = NZ - 1; z = ZS[j]; a, b = BRIDGE; TOP, LOW, SIDE = 44.0, 7.5, 88.0; RED, DARK = (236, 84, 62), (150, 44, 44)
    for x in (a, b):
        ch = segment(x, j)
        for s in (1, -1):
            zz = z + (13.0 if s > 0 else -13.2) ; post(ch, x, zz, 1.25, 0, TOP + 2, DARK, RED, .55); circles.append((x, zz, 1.6)); ch.glows.append((x, TOP + 2.6, zz, (255, 60, 50), 3.4, 2))
            light(x + 4, 5, zz - s * 2, (255, 120, 80), 1.0, 8); light(x - 4, 5, zz - s * 2, (255, 120, 80), 1.0, 8)
        for y0, y1 in ((10, 12.4), (25, 27), (TOP - 4, TOP - 1.6)): beam(ch, x, z - 13.2, z + 13, .9, y0, y1, RED, .5)
    def cable(x):
        if a <= x <= b: t = (x - (a + b) / 2) / ((b - a) / 2); return LOW + (TOP - LOW) * t * t
        t = min(abs(x - a), abs(x - b)) / SIDE; return TOP + (1.2 - TOP) * (t * (2 - t) * .35 + t * .65)
    for s in (1, -1):
        zz = z + (13.0 if s > 0 else -13.2)
        for ch, xs in along(a - SIDE, b + SIDE, j, 9):
            c = (255, 150, 110); m = ch.mesh("flat")
            for u, v in zip(xs, xs[1:]):
                for f in ((u, v), (v, u)): m.quad(V(f[0], cable(f[0]) - .22, zz, c=c, lit=.2), V(f[1], cable(f[1]) - .22, zz, c=c, lit=.2), V(f[1], cable(f[1]) + .22, zz, c=c, lit=.2), V(f[0], cable(f[0]) + .22, zz, c=c, lit=.2))
        for k, x in enumerate(np.arange(a - SIDE + 9, b + SIDE - 4, 9.0)):
            if abs(x - a) < 3 or abs(x - b) < 3: continue
            ch = segment(x, j); y = cable(x)
            if k % 2 == 0: ch.glows.append((x, y + .3, zz, (255, 226, 190), 1.5, 0))
            if s < 0 and (136 < x < 153 or any(abs(x - XS[i]) < hwx(i) + 1 for i in range(1, NX - 1))): continue
            c = (190, 110, 90)
            for w in (.07, -.07): ch.mesh("flat", True).quad(V(x - w, 0, zz, c=c, lit=.4), V(x + w, 0, zz, c=c, lit=.4), V(x + w, y, zz, c=c, lit=.4), V(x - w, y, zz, c=c, lit=.4))

by_name = {c.name: c for c in chunks}
tunnel(); freeway(); bridge()

# ---------------------------------------------------------------- the yards one can drive into: gaps between the houses of a block, an alley in the open or a parking garage behind them
CUTS = {(3, 2): ("garage", (("n", .70), ("w", .55))), (0, 4): ("garage", (("e", .35), ("s", .60))), (5, 1): ("garage", (("w", .60), ("s", .40))), (1, 0): ("garage", (("s", .35), ("e", .50))),
        (3, 0): ("alley", (("s", .30), ("e", .50))), (4, 2): ("alley", (("w", .40), ("n", .65))), (3, 1): ("alley", (("w", .60), ("s", .70))), (1, 2): ("alley", (("n", .30), ("s", .65))),
        (2, 3): ("alley", (("n", .65), ("w", .45))), (5, 4): ("alley", (("w", .50), ("n", .40))), (1, 5): ("alley", (("n", .40), ("e", .50))), (0, 1): ("alley", (("e", .60), ("s", .50))),
        (4, 0): ("shop", (("s", .50),)), (2, 5): ("shop", (("n", .45),)), (0, 3): ("shop", (("e", .50),)), (5, 2): ("shop", (("s", .45),))}
INSIDE = {(4, 0): (0, (200, 214, 240)), (2, 5): (1, (255, 206, 110)), (0, 3): (2, (120, 226, 255)), (5, 2): (3, (150, 255, 90))}        # shops in a hall like a garage's: which row of yardsign.ci4 and wares.ci4, and their colour. src/shop.c has the rest, in this order
INSHOPS = {}
GAP, ROOM, HALL, TOP = 5.2, 3.6, 5.1, 6.0           # half a gap; how high a car can get in a garage, its ceiling, and its roof
YARDS, SPOTS = [], []                               # for src/city_yards.h: the garages' roofs, and where one can hide
def cut(at):
    kind, gaps = CUTS[at]; i, j = at; dice = np.random.default_rng(1000 + i * 10 + j); x0, x1 = XS[i] + hwx(i), XS[i + 1] - hwx(i + 1); z0, z1 = ZS[j] + hwz(j), ZS[j + 1] - hwz(j + 1)
    D = 28.0 if district((x0 + x1) / 2, (z0 + z1) / 2) == "down" else 22.0; X0, X1, Z0, Z1 = x0 + WALK + D, x1 - WALK - D, z0 + WALK + D, z1 - WALK - D; ways = []
    ch = Chunk(f"yard{i}{j}"); ch.floors = [(X0, Z0, X1, Z1)]; W3 = (255, 255, 255); FLOOR, WALLC, BEAM, STEEL = (150, 150, 162), (168, 166, 178), (120, 120, 134), (96, 98, 112)
    tile = lambda x, z: ((x - X0) * 4, (z - Z0) * 4)
    for s, f in gaps:
        ns = s in "ns"; lo, hi = (X0, X1) if ns else (Z0, Z1); kerb = {"n": z0, "s": z1, "w": x0, "e": x1}[s]
        posts = [c[0 if ns else 1] for c in circles if abs(c[1 if ns else 0] - kerb) < 3]                   # lamps and trees along that kerb
        cs = [c for c in np.arange(lo + GAP + .5, hi - GAP - .4, .5) if all(abs(c - q) > GAP + .9 for q in posts)]; c = float(min(cs, key=lambda c: abs(c - lo - (hi - lo) * f))); a, b = c - GAP, c + GAP
        for q in [q for q in buildings if q["ch"].name == f"b{i}{j}{s}" and not q.get("gate")]:
            r = q["r"]; u0, u1 = (r[0], r[2]) if ns else (r[1], r[3])
            if u1 <= a or u0 >= b: continue
            q["gate"] = q["ghost"] = True                       # the dice still fall for the house that was whole
            for v0, v1 in ((u0, a), (b, u1)):
                if v1 - v0 < 5: a, b = (min(a, u0), b) if v0 == u0 else (a, max(b, u1)); continue        # too small for a house
                n = (v0, r[1], v1, r[3]) if ns else (r[0], v0, r[2], v1); lost = {(True, True): "e", (True, False): "w", (False, True): "s", (False, False): "n"}[ns, v0 == u0]
                buildings.append(dict(ch=q["ch"], r=n, h=q["h"], front=q["front"].replace(lost, ""), dist=q["dist"], fac=q["fac"], tint=q["tint"], half=True)); rects.append(n)
        out = {"n": z0 + WALK, "s": z1 - WALK, "w": x0 + WALK, "e": x1 - WALK}[s]; inn = {"n": Z0, "s": Z1, "w": X0, "e": X1}[s]; q0, q1 = sorted((out, inn)); floor = (a, q0, b, q1) if ns else (q0, a, q1, b); ground(ch, "asph", *floor, CURB, 7, uv=tile, c=FLOOR, bends=True); ch.floors.append(floor)
        ways.append((s, (a + b) / 2)); d = {"n": -1, "s": 1, "w": -1, "e": 1}[s]; P = (lambda t, o: (t, out + d * o)) if ns else (lambda t, o: (out + d * o, t)); right = (s in "se") == ns; L, R_ = (a, b) if (s in "sw") else (b, a)
        # over the way in, for whoever comes along the street: a sign for a garage, a cable with lamps for an alley
        col = (70, 190, 255) if kind == "garage" else SODIUM; mx = (a + b) / 2
        if kind == "shop":
            row, col = INSIDE[at]; dim = tuple(v // 5 for v in col); k = 1 if R_ > L else -1
            for y0, y1, c0, o in ((5.0, 7.6, dim, -.25), (5.0, 5.25, col, -.2), (7.35, 7.6, col, -.2)): wall(ch, "flat", P(L, o), P(R_, o), y0, y1, (0, 0, 0, 0), c0, c0, (0, 0))
            wall(ch, "flat", P(R_, -.4), P(L, -.4), 5.0, 7.6, (0, 0, 0, 0), STEEL, STEEL, (.5, .5)); wall(ch, "yardsign", P(mx - k * 4.0, -.1), P(mx + k * 4.0, -.1), 5.33, 7.28, (.5, 63.5, row * 16 + .5, row * 16 + 15.5), W3, W3, (0, 0))
            light(*P(mx, 2)[:1], 4.6, P(mx, 2)[1], col, 1.8, 12)
            for e in (a, b): x, z = P(e, 0); ch.glows.append((x, 5.1, z, col, 2.4, 0))
        elif kind == "garage":
            for y0, y1, mat, uv, c0, o in ((5.0, 7.6, "flat", (0, 0, 0, 0), (24, 52, 120), -.25), (5.0, 5.25, "flat", (0, 0, 0, 0), (120, 220, 255), -.2), (7.35, 7.6, "flat", (0, 0, 0, 0), (120, 220, 255), -.2)): wall(ch, mat, P(L, o), P(R_, o), y0, y1, uv, c0, c0, (0, 0))
            wall(ch, "flat", P(R_, -.4), P(L, -.4), 5.0, 7.6, (0, 0, 0, 0), STEEL, STEEL, (.5, .5)); k = 1 if R_ > L else -1
            wall(ch, "parking", P(mx - k * 4.6, -.1), P(mx + k * 4.6, -.1), 5.35, 7.25, (.5, 63.5, .5, 15.5), W3, W3, (0, 0))
            light(*P(mx, 2)[:1], 4.6, P(mx, 2)[1], (90, 190, 255), 1.6, 11)
            for e in (a, b): x, z = P(e, 0); ch.glows.append((x, 5.1, z, (90, 190, 255), 2.4, 0))
        else:
            x, z = P(mx, -6); ch.glows.append((x, 5.6, z, SODIUM, 2.4, 1)); light(x, 4.6, z, SODIUM, 1.3, 9)
            for u, v in ((L, R_), (R_, L)): wall(ch, "flat", P(u, -6), P(v, -6), 5.85, 5.93, (0, 0, 0, 0), (40, 38, 46), (40, 38, 46), (.4, .4))
    ground(ch, "asph", X0, Z0, X1, Z1, CURB, 7, uv=tile, c=FLOOR, bends=True); w, l = X1 - X0, Z1 - Z0
    clear = lambda x, z, m: all(abs((x if s in "ns" else z) - c) > m for s, c in ways)
    # the hiding spot: as far from the ways in as it gets
    best = max(((x, z) for x in np.linspace(X0 + 7, X1 - 7, 9) for z in np.linspace(Z0 + 7, Z1 - 7, 9)), key=lambda p: min(abs((p[0] if s in "ns" else p[1]) - c) for s, c in ways)); shop = kind == "shop"
    if shop:                                # the vehicle stands with its back to the wall it is nearest to, under the name
        row, col = INSIDE[at]; bx, bz = map(float, best); back = min("nswe", key=lambda s: {"n": bz - Z0, "s": Z1 - bz, "w": bx - X0, "e": X1 - bx}[s]); INSHOPS[row] = (bx, bz, {"n": 0, "s": np.pi, "w": np.pi / 2, "e": -np.pi / 2}[back]); kind = "garage"; tint = tuple((255 + v) // 2 for v in col)
    else: SPOTS.append((*map(float, best), CURB))
    away = lambda x, z, m: np.hypot(x - best[0], z - best[1]) > m
    if kind == "garage":
        YARDS.append((X0, X1, (Z0 + Z1) / 2, l / 2)); tile_ = 10 if shop else 7; nx, nz = max(1, round(w / tile_)), max(1, round(l / tile_)); xs, zs = np.linspace(X0, X1, nx + 1), np.linspace(Z0, Z1, nz + 1); XR, ZR = np.linspace(X0, X1, max(1, round(w / 15)) + 1), np.linspace(Z0, Z1, max(1, round(l / 15)) + 1)      # the roof, of one brightness, in larger pieces
        for k in range(0, nx, 8):
            X = xs[k:k + 9]; ch.mesh("conc").grid([[V(x, HALL, z, *tile(x, z), (126, 126, 142), .8) for x in X] for z in zs])
        ch.mesh("conc").grid([[V(x, TOP, z, *tile(x, z), ROOF, 0) for x in XR] for z in ZR[::-1]])
        for s, c in ways:                       # the edge of its roof over each way in
            p, q = {"n": ((X1, Z0), (X0, Z0)), "s": ((X0, Z1), (X1, Z1)), "w": ((X0, Z0), (X0, Z1)), "e": ((X1, Z1), (X1, Z0))}[s]; wall(ch, "conc", p, q, HALL, TOP, (0, 64, 0, 4), BEAM, WALLC, (.8, .4), n=4)
        px, pz = max(2, round(w / 15)), max(2, round(l / 15))
        for a in range(1, px):
            for b in range(1, pz):
                x, z = X0 + w * a / px, Z0 + l * b / pz
                if clear(x, z, GAP + 1) and away(x, z, 7): post(ch, x, z, .4, 0, HALL, (255, 200, 60), WALLC, .8, mat="conc"); circles.append((x, z, .6))
        for a in range(px):
            for b in range(pz):                 # tubes under the ceiling
                x, z = X0 + w * (a + .5) / px, Z0 + l * (b + .5) / pz; ch.mesh("flat").quad(V(x - 1.6, HALL - .06, z - .2, c=(220, 240, 255), lit=0), V(x + 1.6, HALL - .06, z - .2, c=(220, 240, 255), lit=0), V(x + 1.6, HALL - .06, z + .2, c=(220, 240, 255), lit=0), V(x - 1.6, HALL - .06, z + .2, c=(220, 240, 255), lit=0))
                light(x, 3.8, z, (200, 226, 255), 1.7, 10); (a + b) % 2 or ch.glows.append((x, HALL - .3, z, (200, 228, 255), 2.0, 0))
        if shop:
            p = lambda t, o=0: {"n": (bx + t, Z0 + o), "s": (bx - t, Z1 - o), "w": (X0 + o, bz - t), "e": (X1 - o, bz + t)}[back]        # t to the right as one looks at that wall, o off it
            wall(ch, "yardsign", p(-4.6, .12), p(4.6, .12), 2.85, 4.85, (.5, 63.5, row * 16 + .5, row * 16 + 15.5), W3, W3, (0, 0)); u, v = (row & 1) * 32, (row >> 1) * 32
            for y0 in (2.7, 4.85): wall(ch, "flat", p(-7.4, .12), p(7.4, .12), y0, y0 + .12, (0, 0, 0, 0), col, col, (0, 0))
            for t in (-7.2, -4.9, -2.3, .1, 2.5, 5.0): wall(ch, "wares", p(t, .1), p(t + 2.2, .1), .55, 2.55, (u + .5, u + 31.5, v + .5, v + 31.5), W3, W3, (.35, .35))
            along = back in "ns"; hx, hz = (1.75, 3.3) if along else (3.3, 1.75)
            for x0_, z0_, x1_, z1_ in ((bx - hx, bz - hz, bx + hx, bz - hz + .16), (bx - hx, bz + hz - .16, bx + hx, bz + hz), (bx - hx, bz - hz, bx - hx + .16, bz + hz), (bx + hx - .16, bz - hz, bx + hx, bz + hz)): ground(ch, "flat", x0_, z0_, x1_, z1_, CURB + .04, 7, c=col)
            for t in (-3.5, 3.5): ch.glows.append((*[(q[0], 3.4, q[1]) for q in [p(t, 9.5)]][0], (255, 244, 226), 1.2, 0))          # lamps in front, that light the vehicle
            light(bx, 3.6, bz, tint, 2.2, 13); light(*[(q[0], 3.2, q[1]) for q in [p(0, 2.5)]][0], col, 1.6, 9)
        side = [("n", X0, X1), ("s", X0, X1), ("w", Z0, Z1), ("e", Z0, Z1)]
        for s, u0, u1 in side:                  # bays along the walls, but not across a way in
            n = int((u1 - u0) // 2.7); u0 += (u1 - u0 - n * 2.7) / 2; k = 0
            free = [all(not (s == t and abs(u0 + (m + .5) * 2.7 - c) < GAP + 1.4) for t, c in ways) and 2 <= m < n - 2 for m in range(n)] + [False]
            while k < n:
                if not free[k]: k += 1; continue
                e = k
                while free[e] and e - k < 8: e += 1
                a, b = u0 + k * 2.7, u0 + e * 2.7; q = {"n": (a, Z0, b, Z0 + 5.4), "s": (a, Z1 - 5.4, b, Z1), "w": (X0, a, X0 + 5.4, b), "e": (X1 - 5.4, a, X1, b)}[s]
                uv = (lambda x, z, a=a, z_=q[1]: ((x - a) * 11.85, (z - z_) * 4)) if s in "ns" else (lambda x, z, a=a, x_=q[0]: ((z - a) * 11.85, (x - x_) * 4)); ground(ch, "bays", *q, CURB + .02, 7, uv=uv, bends=True); k = e
    else:
        x, z = X0 + w / 2, Z0 + l / 2; ch.glows.append((x, 7.2, z, SODIUM, 3.0, 1)); light(x, 5.6, z, SODIUM, 1.7, 16); light(best[0], 4, best[1], (120, 220, 190), .9, 10)
        for k in range(60):                     # rubbish containers and crates along the walls
            s = "nswe"[dice.integers(4)]; t = dice.uniform(.1, .9); x, z = {"n": (X0 + w * t, Z0 + 1.3), "s": (X0 + w * t, Z1 - 1.3), "w": (X0 + 1.3, Z0 + l * t), "e": (X1 - 1.3, Z0 + l * t)}[s]
            if k > 40 or sum(np.hypot(x - c[0], z - c[1]) < 6 for c in circles) or not clear(x, z, GAP + 3) or not away(x, z, 9): continue
            r, q = (1.5, .95) if s in "ns" else (.95, 1.5); c = [(60, 120, 84), (70, 96, 140), (150, 84, 60)][dice.integers(3)]; post(ch, x, z, r, 0, 1.5, tuple(int(v * .7) for v in c), c, .9, rz=q); ch.mesh("flat").quad(V(x - r, 1.5, z + q, c=(40, 42, 48)), V(x + r, 1.5, z + q, c=(40, 42, 48)), V(x + r, 1.5, z - q, c=(40, 42, 48)), V(x - r, 1.5, z - q, c=(40, 42, 48))); circles.append((x, z, 1.5))
for q in CUTS: cut(q)

BGRID = {}
def enter(b):
    q = b["r"]
    for gx in range(int(q[0] // 20), int(q[2] // 20) + 1):
        for gz in range(int(q[1] // 20), int(q[3] // 20) + 1): BGRID.setdefault((gx, gz), []).append(b)
for b in buildings:
    if not b.get("gate"): enter(b)

# height map, 2 m cells; flood fill from a street finds the ground a player can see
GS = 2.0; GX0, GZ0 = XS[0] - 90, ZS[0] - 90; GW, GH = int((XS[-1] + 90 - GX0) / GS), int((ZS[-1] + 90 - GZ0) / GS)
HM = np.zeros((GH, GW), np.float32); 
def cell(a, o): return int(round((a - o) / GS))
for b in buildings:
    if b.get("gate"): continue
    q = b["r"]; s = np.s_[max(0, cell(q[1], GZ0)):cell(q[3], GZ0), max(0, cell(q[0], GX0)):cell(q[2], GX0)]; HM[s] = np.maximum(HM[s], b["h"])
OPEN = np.zeros_like(HM, bool); OPEN[cell(ZS[AVE_Z], GZ0), cell(XS[AVE_X], GX0)] = True
free = HM == 0
while True:
    n = OPEN.copy(); n[1:] |= OPEN[:-1]; n[:-1] |= OPEN[1:]; n[:, 1:] |= OPEN[:, :-1]; n[:, :-1] |= OPEN[:, 1:]; n &= free
    if (n == OPEN).all(): break
    OPEN = n
for b in buildings:
    if not b.get("half"): finish_building(b)
rng, dice = np.random.default_rng(2064), rng               # the halves have dice of their own
for b in buildings:
    if b.get("half"): finish_building(b)
rng = dice
gone = {b["r"] for b in buildings if b.get("gate")}; rects[:] = [r for r in rects if tuple(r) not in gone]; buildings[:] = [b for b in buildings if not b.get("ghost")]; way_out(); BGRID.clear()
for b in buildings: enter(b)
rng = np.random.default_rng(64)
for b in buildings[OLD:]: finish_building(b)

def yards():
    """between the houses of a block there is nothing, not even a floor: a car that comes over the roofs finds a flat roof there too, as high as the lowest
    house round it. So it can always get out over that one"""
    for r in set(TOPS) - {tuple(r) for r in rects}: del TOPS[r]                    # houses that made way for the bridge
    ch = Chunk("yards"); x0, z0, x1, z1 = XS[0], ZS[0], XS[-1], ZS[-1]; n = 0; X, Z = np.meshgrid(np.arange(x0, x1) + .5, np.arange(z0, z1) + .5); solid = np.zeros(X.shape, bool)
    for a, b, c, d in rects: solid |= (X >= a) & (X <= c) & (Z >= b) & (Z <= d)          # houses that touch leave no slit
    cells = (np.floor((Z - GZ0) / GS).astype(int), np.floor((X - GX0) / GS).astype(int)); todo = ~solid & ~OPEN[cells]; near = OPEN[cells] & ~solid
    for _ in range(2): q = near.copy(); q[1:] |= near[:-1]; q[:-1] |= near[1:]; q[:, 1:] |= near[:, :-1]; q[:, :-1] |= near[:, 1:]; near = q
    todo &= ~near; yard = todo.copy()
    for j, i in zip(*np.nonzero(todo)):
        if not todo[j, i]: continue
        P = np.zeros(todo.shape, bool); P[j, i] = True; stack = [(j, i)]; todo[j, i] = False
        while stack:
            a, b = stack.pop()
            for c, d in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
                if 0 <= c < todo.shape[0] and 0 <= d < todo.shape[1] and todo[c, d]: todo[c, d] = False; P[c, d] = True; stack.append((c, d))
        if P.sum() < 6: continue
        wide = P.copy()                                                             # where there is room for a car, not the slits between the houses
        for grow in (0, 1):
            for k in (0, 1): wide = np.all([np.roll(wide, s, k) for s in range(-2, 3)], 0) if not grow else np.any([np.roll(wide, s, k) for s in range(-2, 3)], 0)
        side = [(np.roll(wide, 2 * s, k), k) for k in (0, 1) for s in (1, -1)]; within = lambda q: (X > q[0]) & (X < q[2]) & (Z > q[1]) & (Z < q[3])
        low = [t for q, t in TOPS.items() if t > 0 and max((e & within(q)).any(k).sum() for e, k in side) >= 5]        # those it shares a wall of five metres with, wide enough for a car
        if not low: print("no way out of the yard at", X[j, i], Z[j, i]); y = None
        else: y = min(low)
        a, b, c, d = np.nonzero(P.any(1))[0][[0, -1]].tolist() + np.nonzero(P.any(0))[0][[0, -1]].tolist(); box = np.s_[a:b + 1, c:d + 1]
        if not (~solid & ~P & ~yard)[box].any() and y is not None and all(t >= y or not within(q)[box].any() for q, t in TOPS.items() if t > 0): P[box] = True         # one box, under the houses, where none is lower
        while P.any():                                                              # in boxes, which reach a little into the houses
            a, b = np.argwhere(P)[0]; c = b
            while c < P.shape[1] and P[a, c]: c += 1
            d = a
            while d < P.shape[0] and P[d, b:c].all(): P[d, b:c] = False; d += 1
            r = (float(x0 + b - .6), float(z0 + a - .6), float(x0 + c + .6), float(z0 + d + .6)); rects.append(r); n += 1
            if y is not None: roof(ch, *r, y); TOPS[r] = y
    print(n, "roofs over yards")
yards(); TOPS.update(APPROACH)                            # from a roof beside the bridge one drops onto it

# ================================================================ pack it
if __name__ == "__main__":
    for b in buildings: q = b["r"]; b["cells"] = np.s_[max(0, cell(q[1], GZ0)):cell(q[3], GZ0), max(0, cell(q[0], GX0)):cell(q[2], GX0)]
    CM = np.full((GH, GW), -1, np.int32)
    for k, c in enumerate(chunks): c.id = k
    for b in buildings: CM[b["cells"]] = b["ch"].id
    O = 14.0
    rects += [(XS[0] - 60, ZS[0] - O - 20, XS[-1] + 60, ZS[0] - O), (XS[0] - 60, ZS[-1] + O, XS[-1] + 60, ZS[-1] + O + 20), ]
    for sg, X, g in ((-1, XS[0] - O, GATES["w"]), (1, XS[-1] + O, GATES["e"])):      # with a gap for the street that goes on, and an end to that
        for z0, z1 in ((ZS[0] - 60, g - GATE_HALF), (g + GATE_HALF, ZS[-1] + 60)): rects.append((min(X, X + sg * 62), z0, max(X, X + sg * 62), z1))
        rects.append((min(X + sg * 58, X + sg * 78), g - 20, max(X + sg * 58, X + sg * 78), g + 20))
    world.write(world.World(chunks=chunks, lights=lights, rects=rects, circles=circles, HM=HM, OPEN=OPEN | (LIFT > 0), CM=CM, x0=GX0, z0=GZ0, xs=XS, zs=ZS, height=ground_at, always=("sea", "span"), shown=SHOWN, lift=LIFT, tops=TOPS, aloft=("yards",), paved=tuple(f"yard{i}{j}" for i, j in CUTS)), ROOT + "/assets/data/city.bin")

    with open(ROOT + "/src/city_yards.h", "w") as f:
        f.write("/* made by tools/gen_city.py: the roofs of the parking garages, as in OVER in streets.c, and the hiding spots in the yards of the city */\n#define GARAGE_ROOFS " + ", ".join("{ %.2ff, %.2ff, %.2ff, %.2ff, %.1ff, %.1ff }" % (*q, ROOM, TOP) for q in YARDS) + "\n#define YARD_SPOTS " + ", ".join("{ %.1ff, %.1ff, 0 }" % q[:2] for q in SPOTS) + "\n/* where a vehicle stands in the shops inside the buildings, and which way it points */\n#define YARD_SHOPS " + ", ".join("{ %.1ff, %.1ff, %.4ff }" % INSHOPS[k] for k in range(len(INSHOPS))) + "\n")

    # the minimap: 1 px = 3 m, transparent off the streets
    mpx = 3.0; W, H = 320, 288; assert (XS[-1] - GX0 + 20) / mpx < W and (ZS[-1] - GZ0 + 20) / mpx < H, "the map picture is too small for the city"; im = Image.new("LA", (W, H), (0, 0)); d = ImageDraw.Draw(im); T = lambda x, z: ((x - GX0) / mpx, (z - GZ0) / mpx)
    for w, col in ((2, (60, 200)), (0, (235, 255))):
        for i in range(NX):
            for j in range(NZ - 1): a = ZS[j] + (R if is_corner(i, j) else 0); b = ZS[j + 1] - (R if is_corner(i, j + 1) else 0); q = hwx(i) * .75; p0, p1 = T(XS[i] - q, a), T(XS[i] + q, b); d.rectangle([p0[0] - w / 2, p0[1], p1[0] + w / 2, p1[1]], fill=col)
        for sg, X, g in ((-1, XS[0], GATES["w"]), (1, XS[-1], GATES["e"])): p0, p1 = T(min(X, X + sg * 74), g - 6), T(max(X, X + sg * 74), g + 6); d.rectangle([p0[0], p0[1] - w / 2, p1[0], p1[1] + w / 2], fill=col)
        for S in DECK: d.line([T(x, q) for x, q, *_ in S], fill=col, width=int(round(S[-1][3] * 2 * .75 / mpx + w)), joint="curve")
        for j in range(NZ):
            for i in range(NX - 1): a = XS[i] + (R if is_corner(i, j) else 0); b = XS[i + 1] - (R if is_corner(i + 1, j) else 0); q = hwz(j) * .75; p0, p1 = T(a, ZS[j] - q), T(b, ZS[j] + q); d.rectangle([p0[0], p0[1] - w / 2, p1[0], p1[1] + w / 2], fill=col)
        for a in (0, 1):
            for b in (0, 1):
                cx, cz = T((XS[0] + R) if a == 0 else XS[-1] - R, (ZS[0] + R) if b == 0 else ZS[-1] - R); r = (R + 8) / mpx + w / 2; s = {(0, 0): 180, (1, 0): 270, (1, 1): 0, (0, 1): 90}[(a, b)]
                d.arc([cx - r, cz - r, cx + r, cz + r], s, s + 90, fill=col, width=int(16 / mpx + w))
    for (i, j) in CUTS:
        ch = next(c for c in chunks if c.name == f"yard{i}{j}"); [d.rectangle([*T(*q[:2]), *T(*q[2:])], fill=(120, 200)) for q in ch.floors]
    for (i, j) in PARKING | PARK:
        p0, p1 = T(XS[i] + hwx(i) + 3, ZS[j] + hwz(j) + 3), T(XS[i + 1] - hwx(i + 1) - 3, ZS[j + 1] - hwz(j + 1) - 3); d.rectangle([*p0, *p1], fill=(120, 200))
    im.save(ROOT + "/assets/gfx/map.ia8.png")
