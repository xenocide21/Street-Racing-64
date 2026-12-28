#!/usr/bin/env python3
"""Builds the airport from the plan in airport_plan.py (tools/world.py packs it). Writes assets/data/airport.bin,
assets/gfx/airmap.ia8.png, src/airport_names.h and src/airport_line.h. Metres; x is east, z is south, y is up."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
from roads import smooth
from airport_plan import *
from downtown import skyline
import world

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(747)
W3 = (255, 255, 255); SODIUM, WHITE, BLUE, RED, GREEN, AMBER = (255, 184, 104), (214, 226, 255), (90, 130, 255), (255, 50, 40), (60, 255, 120), (255, 200, 60)
ALWAYS, NEAR, FAR_, MID = 0, 1, 2, 3        # which meshes a chunk shows, see gen_hills.py

# ---------------------------------------------------------------- building; world.py lifts everything onto the ground afterwards
class Chunk:
    def __init__(self, name): self.name = name; self.m = {}; self.glows = []
    def mesh(self, mat, detail=ALWAYS): return self.m.setdefault((mat, detail), Mesh())
CS = 96.0; squares = {}; lights = []; blocks = []
def at(x, z): k = (int((np.clip(x, X0, X1 - 1) - X0) // CS), int((np.clip(z, Z0, Z1 - 1) - Z0) // CS)); return squares.setdefault(k, Chunk("a%d_%d" % k))
def V(x, y, z, u=0, v=0, c=(200, 200, 200), lit=1.0): return [float(x), float(y), float(z), u, v, (*c, 255), (0, 1, 0), lit]
def face_up(rows):
    a, b, c = rows[0][0], rows[0][1], rows[1][0]; n = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]); return rows if n > 0 else rows[::-1]
def light(x, y, z, c, p, r): lights.append((x, y, z, *c, p, r))
def glow(x, y, z, c, s, kind=0): at(x, z).glows.append((x, y, z, c, s, kind))
def wall(mat, p, q, y0, y1, uv, c=W3, lit=0.0, detail=ALWAYS, n=1, ch=None):
    """upright; p is its left end as seen from the front"""
    u0, u1, vt, vb = uv; p, q = np.asarray(p, float), np.asarray(q, float); g = lambda t, y, v: V(p[0] + (q[0] - p[0]) * t, y, p[1] + (q[1] - p[1]) * t, u0 + (u1 - u0) * t, v, c=c, lit=lit); ts = np.linspace(0, 1, n + 1)
    (ch or at(*((p + q) / 2))).mesh(mat, detail).grid([[g(t, y0, vb) for t in ts], [g(t, y1, vt) for t in ts]])
def long_wall(mat, p, q, y0, y1, per, vt, vb, c=W3, lit=0.0, most=48.0):
    """the same in pieces, with so many texels a metre along it"""
    p, q = np.asarray(p, float), np.asarray(q, float); L = np.hypot(*(q - p)); n = max(1, int(np.ceil(L / most - .01)))
    for k in range(n): a, b = p + (q - p) * k / n, p + (q - p) * (k + 1) / n; wall(mat, a, b, y0, y1, (0, round(L / n * per / 16) * 16, vt, vb), c, lit)
def corners(x, z, w, d): return [np.array(p, float) for p in ((x - w / 2, z + d / 2), (x + w / 2, z + d / 2), (x + w / 2, z - d / 2), (x - w / 2, z - d / 2))]       # front, seen from the south, then round to the right
def flat(x0, z0, x1, z1, y, c, lit=0.0, step=48.0, under=False, mat="flat"):
    xs, zs = np.linspace(x0, x1, max(2, int(np.ceil((x1 - x0) / step)) + 1)), np.linspace(z0, z1, max(2, int(np.ceil((z1 - z0) / step)) + 1))
    for a, b in zip(xs, xs[1:]):
        for e, f in zip(zs, zs[1:]): rows = face_up([[V(p, y, q, c=c, lit=lit) for p in (a, b)] for q in (e, f)]); at((a + b) / 2, (e + f) / 2).mesh(mat).grid(rows[::-1] if under else rows)
def box(x, z, w, d, h, mat, c=W3, y0=0.0, per=4, vt=0, vb=None, lit=.4, roof=(34, 34, 46), sink=.3):
    k = corners(x, z, w, d); vb = h * 4 if vb is None else vb
    for i in range(4): long_wall(mat, k[i], k[(i + 1) % 4], y0 - (0 if y0 else sink), y0 + h, per, vt, vb, tuple(int(v * (1 if i % 2 == 0 else .8)) for v in c), lit)
    if roof: flat(x - w / 2, z - d / 2, x + w / 2, z + d / 2, y0 + h, roof, 0)
def solid(x0, z0, x1, z1, h): blocks.append((x0, z0, x1, z1, h))
def post(p, h, c=(96, 98, 108), w=.12, y0=-.3):
    for q in ((w, 0), (0, w)): at(*p).mesh("flat", NEAR).quad(V(p[0] - q[0], y0, p[1] - q[1], c=c, lit=.3), V(p[0] + q[0], y0, p[1] + q[1], c=c, lit=.3), V(p[0] + q[0], h, p[1] + q[1], c=c, lit=.3), V(p[0] - q[0], h, p[1] - q[1], c=c, lit=.3))
def cross(a, b): return a[0] * b[1] - a[1] * b[0]
def tangents(L): t = np.gradient(L, axis=0); return t / np.linalg.norm(t, axis=1)[:, None]
def paint(p, q, w, c=(236, 236, 240), v=(20, 28), y=.02, detail=ALWAYS, n=1, u=2):
    """a painted stripe on the ground from p to q"""
    p, q = np.asarray(p, float), np.asarray(q, float); L = np.hypot(*(q - p)); t = (q - p) / L; r = np.array([-t[1], t[0]]) * w / 2
    m = int(np.ceil(L / 90)) if n == 1 else n
    for k in range(m): a, b = p + (q - p) * k / m, p + (q - p) * (k + 1) / m; at(*((a + b) / 2)).mesh("kerb", detail).grid(face_up([[V(*np.insert(e - r, 1, y), i * u * L / m, v[0], c, .8), V(*np.insert(e + r, 1, y), i * u * L / m, v[1], c, .8)] for i, e in ((0, a), (1, b))]))

# ---------------------------------------------------------------- roads
FIRST = ["RUNWAY", "STRIP", "RING_W", "RING_E", "KERBSIDE", "GATE", "ARRIVE", "LEAVE", "TAXIWAY", "CROSS_0", "CROSS_1", "CROSS_2", "CROSS_3", "CROSS_4", "INFIELD", "APRON_W", "APRON_E", "END_W", "END_E", "TO_STRIP", "FROM_STRIP", "TO_OVAL", "OVAL_N"]
laid = [("OVAL", ROADS["OVAL"]["line"][::2], OVAL)]
def over(p, but=()): return min([float(np.hypot(L[:, 0] - p[0], L[:, 1] - p[1]).min()) - hw for n, L, hw in laid if n not in but], default=9.0)        # beyond the edge of what lies there already
TINT = dict(runway=(150, 154, 168), taxi=(184, 184, 190), road=(196, 198, 208), oval=(186, 188, 198))
def lay(name):
    R = ROADS[name]; L, hw, kind = R["line"], R["hw"], R["kind"]; t = tangents(L); n = np.stack([t[:, 1], -t[:, 0]], 1); bend = np.abs(np.gradient(np.unwrap(np.arctan2(t[:, 0], t[:, 1])))); stops = [0]; e = len(L) - 1; c = TINT[kind]
    while stops[-1] < e: s = stops[-1]; stops.append(min(e, s + (4 if bend[s:s + 8].max() > .02 else 12 if bend[s:s + 16].max() > .0022 else 24)))
    if len(stops) > 2 and stops[-1] - stops[-2] < 3: del stops[-2]
    wide = (1, .5, 0, -.5, -1) if hw > 12 else (1, 0, -1); on = [[over(L[i] + n[i] * w * hw) for w in wide] for i in stops]; run = []
    def flush():
        nonlocal run
        for k in range(0, len(run) - 1, 4):
            q = run[k:k + 5]; o = np.floor(L[stops[q[0]]] / 6.4) * 6.4
            at(*L[stops[q[len(q) // 2]]]).mesh("asph").grid(face_up([[V(*np.insert(L[i] + n[i] * w * hw, 1, -.05 if min(on[j]) < .4 else 0), *((L[i] + n[i] * w * hw - o) * 5), c) for w in wide] for j in q for i in (stops[j],)]))
        run = []
    for j in range(len(stops)):
        if run and max(on[j] + on[run[-1]]) < -1: flush()
        if j < len(stops) - 1 and max(on[j] + on[j + 1]) < -1: (run.append(j) if run else None); flush(); continue
        run.append(j)
    flush(); laid.append((name, L[::2], hw))
    clear = lambda p, m=.4: over(p, (name,)) > m
    if kind in ("road",) or name == "INFIELD":              # white along the edges
        for w in (hw - .4, .4 - hw):
            part = []
            for i in stops + [None]:
                if i is not None and clear(L[i] + n[i] * w): part.append(i); continue
                for k in range(0, len(part) - 1, 6): q = part[k:k + 7]; at(*L[q[len(q) // 2]]).mesh("kerb", NEAR).grid(face_up([[V(*np.insert(L[i] + n[i] * p, 1, .02), (i - q[0]) * 4, v, (225, 225, 220), .9) for i in q] for p, v in ((w + .1, 19), (w - .1, 29))]))
                part = []
    if kind == "road" and hw < 8:
        for i in range(8, len(L) - 10, 16):
            if clear(L[i]) and clear(L[i + 5]): paint(L[i], L[i + 5], .16, detail=NEAR)
    if kind == "taxi":                                      # a yellow line to follow, and blue lamps
        for i in range(0, len(L) - 1, 40):
            q = min(len(L) - 1, i + 40)
            if over(L[i], (name, "OVAL")) > -14 or over(L[q], (name,)) > -14: paint(L[i], L[q], .3, (255, 206, 60))
        for i in range(16, len(L) - 4, 32):
            for s in (1, -1):
                p = L[i] + n[i] * s * (hw + 1)
                if float(edge(*p)) > .3: glow(p[0], .5, p[1], BLUE, 1.2, 1)
for name in FIRST: lay(name)

def oval():
    """banked in the turns; its surface lies on top of whatever joins it"""
    L = ROADS["OVAL"]["line"][:-1]; L = L[:-1] if np.hypot(*(L[-1] - L[0])) < .4 else L; N = len(L); g = lambda i: L[i % N]; T = np.roll(L, -2, 0) - np.roll(L, 2, 0); T /= np.linalg.norm(T, axis=1)[:, None]; out = np.stack([-T[:, 1], T[:, 0]], 1)
    if np.dot(out[0], L[0] - np.array(OC)) < 0: out = -out
    turn = lambda i: abs(g(i)[0] - OC[0]) > OL - 6; S = [0]
    while S[-1] < N: S.append(min(N, S[-1] + (8 if turn(S[-1]) or turn(S[-1] + 8) else 16)))
    if S[-1] - S[-2] < 4: del S[-2]
    P = lambda i, v: g(i) + out[i % N] * v
    for k in range(0, len(S) - 1, 4):
        q = S[k:k + 5]; m = q[len(q) // 2]; ch = at(*g(m)); o = np.floor(g(q[0]) / 6.4) * 6.4
        ch.mesh("track").grid(face_up([[V(*np.insert(P(i, v), 1, .01), *((P(i, v) - o) * 5), (206, 208, 220)) for v in (-OVAL, -3, 3, OVAL)] for i in q]))
        for v, w, c, vv in ((-OVAL - .5, .5, W3, (0, 15)), (OVAL - .6, .12, (236, 236, 240), (20, 28)), (-OVAL + 1.6, .12, (255, 214, 70), (20, 28))):        # red and white inside; lines where the track ends
            if vv[0] == 0 and not turn(m): continue
            rows = [[V(*np.insert(P(i, v + s * w), 1, .05), (i - q[0]) * 4, t, c, .9) for i in q] for s, t in ((-1, vv[0]), (1, vv[1]))]; ch.mesh("kerb", NEAR if vv[0] else ALWAYS).grid(face_up(rows))
    far = OVAL + WALL
    def gap(i): p = P(i, far + 3); return (abs(p[0] + 430) < 9 and p[1] > OC[1]) or (abs(p[0] - OC[0]) < 9 and p[1] < OC[1])
    runs, r = [], []
    first = next(i for i in range(N) if gap(i))
    for i in range(first, first + N + 1):
        if not gap(i): r.append(i)
        elif r: runs.append(r); r = []
    for r in runs:                                          # the wall, its top and its back; and boards on it along the straights
        S2 = r[0::8] + [r[-1]]; S2 = S2[:-2] + S2[-1:] if S2[-1] - S2[-2] < 4 else S2
        for k in range(0, len(S2) - 1, 5):
            q = S2[k:k + 6]; ch = at(*P(q[len(q) // 2], far)); side = cross(T[q[0] % N], out[q[0] % N]) < 0
            for v, back in ((far, False), (far + 1, True)): seq = q if side != back else q[::-1]; ch.mesh("barrier").grid([[V(*np.insert(P(i, v), 1, y), (i - q[0]) * 8, t, (225, 225, 230), .85) for i in seq] for y, t in ((-.4, 31), (1.15, 1))])
            ch.mesh("flat").grid(face_up([[V(*np.insert(P(i, v), 1, 1.15), c=(150, 152, 164), lit=.7) for v in (far, far + 1)] for i in q]))
        for i in range(r[0] + 14, r[-1] - 12, 26):
            if turn(i) or turn(i + 14): glow(*np.insert(P(i, far + .3), 1, 1.7), (255, 236, 200), 1.6, 1); continue
            mat, uv = [("spona", (.5, 63.5, .5, 15.5)), ("sponb", (.5, 63.5, .5, 15.5)), ("sponc", (.5, 63.5, 16.5, 31.5)), ("sponb", (.5, 63.5, 16.5, 31.5)), ("spona", (.5, 63.5, 16.5, 31.5)), ("sponc", (.5, 63.5, .5, 15.5))][(i // 26) % 6]
            a, b = P(i, far + .4), P(i + 12, far + .4); a, b = (a, b) if side else (b, a); wall(mat, a, b, 1.2, 3.6, uv, W3, 0); wall("flat", b, a, 1.2, 3.6, (0, 0, 0, 0), (40, 42, 52), .4)
    for i in range(0, N, 34):                               # floodlights inside the turns, lamps over the straights
        if turn(i): p = P(i, -OVAL - 9); post(p, 13); q = P(i, -OVAL - 7); glow(p[0], 13.2, p[1], WHITE, 4.2, 1); light(*np.insert(P(i, 0), 1, 7), WHITE, 1.7, 19)
        else: light(*np.insert(P(i, 0), 1, 7), WHITE, 1.9, 19)
    x = -300; paint((x, OC[1] + OR - OVAL), (x, OC[1] + OR + OVAL), 2.4, W3, (32.5, 63.5), .04, n=1, u=8)             # the line, in front of the stand
oval()

def digits(mid, up, text, h=14.0):
    """large painted numbers, read by somebody looking along `up`"""
    SEG = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "7": "abc", "9": "abcdfg", "5": "afgcd", "8": "abcdefg", "4": "fgbc", "6": "afgedc"}; up = np.asarray(up, float); r = np.array([-up[1], up[0]]); w = h * .5; E = dict(a=((0, 1), (1, 1)), b=((1, 1), (1, .5)), c=((1, .5), (1, 0)), d=((0, 0), (1, 0)), e=((0, 0), (0, .5)), f=((0, .5), (0, 1)), g=((0, .5), (1, .5)))
    for k, ch in enumerate(text):
        o = np.asarray(mid, float) + r * ((k - (len(text) - 1) / 2) * w * 1.7 - w / 2)
        for s in SEG[ch]: a, b = (o + r * p[0] * w + up * (p[1] - .5) * h for p in E[s]); t = (b - a) / np.hypot(*(b - a)); paint(a - t * .8, b + t * .8, 1.7)
def runway(a, b, hw, names, step):
    a, b = np.asarray(a, float), np.asarray(b, float); L = np.hypot(*(b - a)); u = (b - a) / L; n = np.array([-u[1], u[0]]); P = lambda s, v: a + u * s + n * v
    for s in np.arange(90, L - 110, 50): paint(P(s, 0), P(s + 28, 0), .9)
    for v in (hw - 1.2, 1.2 - hw):
        for s in np.arange(4, L - 4, 80): paint(P(s, v), P(min(L - 4, s + 80), v), .7, n=1)
    for o, d, t in ((a, u, names[0]), (b, -u, names[1])):
        m = np.array([-d[1], d[0]])
        for q in np.linspace(-.78, .78, 8): paint(o + d * 8 + m * hw * q, o + d * 34 + m * hw * q, hw * .11)
        digits(o + d * 54, d, t, min(15, hw * .75))
        for q in np.linspace(-1, 1, 9): p = o - d * 1 + m * hw * q; glow(p[0], .5, p[1], GREEN if t == names[0] else RED, 1.7, 1)
        for k in range(1, 5):                               # lamps that lead up to it, as far as the ground is free
            for q in (-2, 0, 2):
                p = o - d * k * 13 + m * q
                if float(edge(*p)) > 1 and float(room(*p)) > 0: glow(p[0], .5, p[1], WHITE, 1.8, 1)
    for s in np.arange(0, L + 1, step):
        for v in (hw + 1, -hw - 1):
            p = P(s, v)
            if 0 < float(edge(*p)) < 3: glow(p[0], .6, p[1], (255, 240, 206) if L - s > 300 else AMBER, 1.7, 1)
    for s in np.arange(step / 2, L, step): light(*np.insert(P(s, 0), 1, 7), (190, 206, 255), .95, 24)
runway((-860, -110), (860, -110), RUNWAY, ("09", "27"), 43)
runway(D0, D1, STRIP, ("15", "33"), 38)
def strip():
    """the drag races: lanes, the line, and boards at a quarter of a mile"""
    L = np.hypot(*(D1 - D0)); u = (D1 - D0) / L; n = np.array([-u[1], u[0]]); P = lambda s, v: D0 + u * s + n * v
    for v in (-5.1, 5.1):
        for s in range(70, 470, 20): paint(P(s, v), P(s + 14, v), .22, (255, 206, 60), detail=NEAR)
    for s in (72, 474): paint(P(s, -STRIP + 2), P(s, STRIP - 2), 1.6, W3, (32.5, 63.5), .04, u=8)
    for s in range(60, 500, 44):
        for v in (STRIP + 6, -STRIP - 6): p = P(s, v); post(p, 10); glow(p[0], 10.2, p[1], WHITE, 3.4, 1); light(*np.insert(P(s, v * .6), 1, 7), WHITE, 1.5, 15)
strip()

# ---------------------------------------------------------------- the apron and the other paved places
def pave(mat, x0, z0, x1, z1):
    xs = np.linspace(x0, x1, max(2, int(round((x1 - x0) / 16)) + 1)); zs = np.linspace(z0, z1, max(2, int(round((z1 - z0) / 16)) + 1)); c = dict(apron=(186, 190, 204), bays=(190, 192, 204), asph=(190, 192, 204), walk=(190, 186, 180))[mat]; per = dict(apron=4, bays=32 / 2.7, asph=5, walk=8)[mat]; y = .1 if mat == "walk" else 0; gone = np.zeros((len(zs) - 1, len(xs) - 1), bool)
    for j in range(len(zs) - 1):
        for i in range(len(xs) - 1):                       # nothing under the buildings
            q = [(xs[i] + (xs[i + 1] - xs[i]) * a, zs[j] + (zs[j + 1] - zs[j]) * b) for a in (.02, .5, .98) for b in (.02, .5, .98)]; gone[j, i] = all(any(abs(p[0] - b[0]) < b[2] / 2 and abs(p[1] - b[1]) < b[3] / 2 for b in TERMINAL + [h for k, h in enumerate(HANGARS) if k != DRIVE_THROUGH] + CARGO) for p in q)
    for j in range(0, len(zs) - 1, 5):
        for i in range(0, len(xs) - 1, 6):
            for b in range(j, min(j + 5, len(zs) - 1)):
                a = i
                while a < min(i + 6, len(xs) - 1):
                    if gone[b, a]: a += 1; continue
                    e = a
                    while e < min(i + 6, len(xs) - 1) and not gone[b, e]: e += 1
                    ox, oz = np.floor(xs[a] / 32) * 32, np.floor(zs[b] / 32) * 32; at((xs[a] + xs[e]) / 2, (zs[b] + zs[b + 1]) / 2).mesh(mat).grid(face_up([[V(x, y, z, (x - ox) * per, (z - oz) * (6.4 if mat == "bays" else per), c) for x in xs[a:e + 1]] for z in zs[b:b + 2]])); a = e
for p in PAVED: pave(*p)
long_wall("kerb", (-260, 326), (260, 326), -.1, .1, 4, 20, 28)
def wander(points, c=(255, 206, 60)):
    for a, b in zip(points, points[1:]): paint(a, b, .3, c)
for x, z, h in PLANES[:8]: d = 1 if h == 90 else -1; wander([(x - d * 40, 28), (x - d * 40, z), (x, z)])            # the way in for the airliners
wander([(-60, 46), (380, 46)], (236, 236, 240)); wander([(-422, 46), (-60, 46)], (236, 236, 240))

# ---------------------------------------------------------------- grass: a cut-out sheet near by, a coarse one far away
def clipped(poly, f):
    """the part of a polygon where f > 0"""
    out = []
    for (p, a), (q, b) in zip(zip(poly, f), zip(poly[1:] + poly[:1], f[1:] + f[:1])):
        if a > 0: out.append(p)
        if (a > 0) != (b > 0): t = a / (a - b); out.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
    return out
def shade(x, z):
    e = 8.0; k = np.clip(1 - float(height(x + e, z) - height(x - e, z)) / 16 * .5 - float(height(x, z + e) - height(x, z - e)) / 16 * .7, .6, 1.4)
    patch = .5 + .5 * np.sin(x * .031 + 2 * np.sin(z * .017)) * np.sin(z * .039 + 1.3); mown = 1 + .1 * np.sign(np.sin(x * .13)) * (float(room(x, z)) > 0); c = np.array([60, 96, 60]) * (1 - patch) + np.array([84, 100, 56]) * patch; return tuple(int(v) for v in np.clip(c * k * mown, 0, 255))
SHEET = 8.0
def land():
    nx, nz = int((X1 - X0) / SHEET), int((Z1 - Z0) / SHEET); gx, gz = X0 + np.arange(nx + 1) * SHEET, Z0 + np.arange(nz + 1) * SHEET; D = edge(*np.meshgrid(gx, gz)) + .5; H = height(*np.meshgrid(gx, gz)); BIG = int(CS / SHEET); pieces = {}; full = np.zeros((nz, nx), bool); some = full.copy()
    off = room(*np.meshgrid(gx, gz))
    for j in range(nz):
        for i in range(nx):
            c = np.s_[j:j + 2, i:i + 2]
            if off[c].max() < -34: continue                # behind the fence only the coarse sheet
            x, z = gx[i], gz[j]; d = D[c]; probe = edge(x + np.array([2, 4, 6, 4, 4]), z + np.array([4, 2, 4, 6, 4])) + .5
            if d.min() > 6 or (d.min() > 0 and probe.min() > 0): full[j, i] = some[j, i] = True; continue
            if d.max() <= 0 and probe.max() <= 0: some[j, i] = True; continue
            some[j, i] = True; straight = abs(probe[-1] - d.mean()) < .25 and (d > 0).sum() in (1, 2, 3); w = 8 if straight else 4
            for a in range(8 // w):
                for b in range(8 // w):
                    xx, zz = x + w * a, z + w * b; q = [(xx, zz), (xx + w, zz), (xx + w, zz + w), (xx, zz + w)]; p = clipped(q, [float(edge(*c)) + .5 for c in q])
                    if len(p) >= 3: pieces.setdefault((i // 6, j // 6, at(x + 4, z + 4).name), []).append((at(x + 4, z + 4), p))
    for (i, j, _), todo in pieces.items():
        vs, ids, strips = [], {}, []; ox, oz = np.floor(gx[i * 6] / 32) * 32, np.floor(gz[j * 6] / 32) * 32
        for ch, poly in todo + [(todo[0][0], None)]:
            new = 0 if poly is None else sum((round(x, 2), round(z, 2)) not in ids for x, z in poly)
            if strips and (poly is None or len(vs) + new > 56): ch.mesh("grass", MID).add(vs, strips); vs, ids, strips = [], {}, []
            if poly is None: break
            order = [0]; lo, hi = 1, len(poly) - 1
            while lo <= hi:
                order.append(lo); lo += 1
                if lo <= hi: order.append(hi); hi -= 1
            Pp, Q, E = (poly[order[k]] for k in range(3))
            if (Q[1] - Pp[1]) * (E[0] - Pp[0]) - (Q[0] - Pp[0]) * (E[1] - Pp[1]) < 0: poly = poly[::-1]
            st = []
            for k in order:
                x, z = poly[k]; key = (round(x, 2), round(z, 2))
                if key not in ids: ids[key] = len(vs); vs.append(V(x, -.08, z, (x - ox) * 4, (z - oz) * 4, shade(x, z)))
                st.append(ids[key])
            strips.append(st)
    up = np.array([[H[j:j + 2, i:i + 2].max() > .02 for i in range(nx)] for j in range(nz)])
    for j in range(nz):                                     # plain squares, joined into larger ones: on level ground the corners are enough
        for i in range(nx):
            if not full[j, i]: continue
            e = i; most = 3 if up[j, i] else 6
            while e < nx and full[j, e] and up[j, e] == up[j, i] and e - i < most and e // BIG == i // BIG: e += 1
            k = j
            while k < nz and k - j < most and full[k, i:e].all() and (up[k, i:e] == up[j, i]).all() and k // BIG == j // BIG: full[k, i:e] = False; k += 1
            xs = gx[i:e + 1] if up[j, i] else gx[sorted({i, *range(i, e, 3), e})]; zs = gz[j:k + 1] if up[j, i] else gz[sorted({j, *range(j, k, 3), k})]; ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32
            at(gx[i] + 1, gz[j] + 1).mesh("grass", MID).grid(face_up([[V(x, -.08, z, (x - ox) * 4, (z - oz) * 4, shade(x, z)) for x in xs] for z in zs]))
    n = 6; fx, fz = gx[::n], np.append(gz[::n], [gz[-1]] if (len(gz) - 1) % n else []); low = lambda x, z: min(float(height(np.clip(x + a, X0, X1), np.clip(z + b, Z0, Z1))) for a in (-40, -20, 0, 20, 40) for b in (-40, -20, 0, 20, 40)) - .25
    for j in range(len(fz) - 1):
        for i in range(len(fx) - 1):
            a0, b0 = i * n, j * n; near = some[b0:b0 + n, a0:a0 + n]
            if near.all() and D[b0:b0 + n + 1, a0:a0 + n + 1].max() < 0: continue
            at(fx[i] + 1, fz[j] + 1).mesh("grass", FAR_ if near.all() else ALWAYS).grid(face_up([[V(x, low(x, z) - float(height(x, z)), z, (x - fx[i]) * 2, (z - fz[j]) * 2, shade(x, z)) for x in (fx[i], fx[i + 1])] for z in (fz[j], fz[j + 1])]))
land()

# ---------------------------------------------------------------- the fence round it all, and lamps along the perimeter road and in front of the terminal
def fence():
    for name, off in (("RING_W", RING + FENCE), ("RING_E", RING + FENCE), ("ARRIVE", FRONT + 3), ("LEAVE", FRONT + 3), ("GATE", FRONT + 3)):
        L = ROADS[name]["line"]; t = tangents(L); n = np.stack([t[:, 1], -t[:, 0]], 1)
        for sgn in (1, -1):
            Q = L + n * sgn * off; ok = abs(room(Q[:, 0], Q[:, 1])) < 1.0; edges = np.flatnonzero(np.diff(np.concatenate([[0], ok.astype(int), [0]])))
            for a, b in zip(edges[::2], edges[1::2] - 1):
                if b - a < 3: continue
                run = list(range(a, b, 10)) + [b]
                for k in range(0, len(run) - 1, 5): q = run[k:k + 6]; at(*Q[q[len(q) // 2]]).mesh("barrier").grid([[V(*np.insert(Q[i], 1, y), (i - q[0]) * 8, v, (225, 225, 230), .85) for i in (q if sgn > 0 else q[::-1])] for y, v in ((-.3, 31), (1.25, 1))])
                for i in range(a + 6, b - 3, 24): glow(Q[i][0], 1.5, Q[i][1], RED if (i // 24) % 4 == 0 else (255, 170, 80), .8, 0)
        for i in range(20, len(L) - 10, 52 if name[0] == "R" else 34):
            s = 1 if name in ("RING_W", "RING_E") else -1
            for sgn in (1, -1):
                p = L[i] + n[i] * sgn * (off + .8)
                if room(*p) < 0 and room(*(L[i] + n[i] * sgn * off * .8)) > 0: post(p, 8.4); q = p - n[i] * sgn * 2.2; at(*p).mesh("flat", NEAR).quad(*[V(*np.insert(w, 1, y), c=(110, 112, 120), lit=.3) for w, y in ((p, 8.2), (q, 8.5), (q, 8.7), (p, 8.4))]); glow(q[0], 8.4, q[1], SODIUM, 2.7, 1); light(*np.insert(L[i], 1, 7), SODIUM, 1.7, 15); break
fence()

# ---------------------------------------------------------------- the terminal, its piers and the airliners at them
def terminal():
    x, z, w, d = TERMINAL[0]; H = 14.0; HALL = (255, 250, 240); k = corners(x, z, w, d)
    for i, c in enumerate((HALL, (210, 204, 196), HALL, (210, 204, 196))): long_wall("terminal", k[i], k[(i + 1) % 4], -.2, H, 4, 32 - H * 4, 32, c, .1)
    flat(x - w / 2, z - d / 2, x + w / 2, z + d / 2, H, (40, 44, 62)); solid(x - w / 2, z - d / 2, x + w / 2, z + d / 2, H)
    for y, c, e in ((H - .2, (90, 210, 255), .25), (H + .5, (52, 58, 80), .7)):                 # a band of light under the roof's edge
        q = corners(x, z, w + 1.4, d + 1.4)
        for i in range(4): long_wall("flat", q[i], q[(i + 1) % 4], y - .3 if e < .5 else y - .7, y + e, 0, 0, 0, c, 0, most=96)
    for a in np.arange(-240, 241, 60.0): box(x + a, z, 26, 30, 3.2, "glass", (255, 236, 200), y0=H, lit=0, roof=(30, 32, 46))        # lanterns in the roof
    flat(-256, 298, 256, 329, 6.4, (62, 68, 92)); flat(-256, 298, 256, 329, 6.0, (255, 214, 150), 0, under=True); long_wall("flat", (-256, 329), (256, 329), 6.0, 6.4, 0, 0, 0, (255, 236, 190), 0, most=96); long_wall("flat", (256, 298), (-256, 298), 6.0, 6.4, 0, 0, 0, (70, 76, 98), 0, most=96)       # the roof over the pavement
    for a in np.arange(-248, 249, 31.0): post((a, 324.5), 6.1, (190, 196, 214), .3); light(a, 5, 332, (255, 222, 170), 2.0, 14); glow(a + 15.5, 5.8, 327, (255, 224, 170), 2.0, 0)
    for f, q in ((1, (z + d / 2 + 1.0)), (-1, (z - d / 2 - 1.0))): a, b = (-26 * f, q), (26 * f, q); wall("airsigns", a, b, H - 1, H + 12, (.5, 63.5, .5, 15.5), W3, 0); wall("flat", b, a, H - 1, H + 12, (0, 0, 0, 0), (30, 32, 44), 0)
    for x, z, w, d in TERMINAL[1:]:
        k = corners(x, z, w, d)
        for i in (1, 2, 3): long_wall("terminal", k[i], k[(i + 1) % 4], 1.4, 9.4, 4, 0, 32, HALL, .1)
        for i in (1, 2, 3): long_wall("conc", k[i], k[(i + 1) % 4], -.2, 1.4, 4, 48, 54, (190, 190, 200), .8)
        flat(x - w / 2, z - d / 2, x + w / 2, z + d / 2, 9.4, (44, 48, 68)); solid(x - w / 2, z - d / 2, x + w / 2, z + d / 2, 9.4)
        for s in (1, -1):
            for t in np.arange(z - d / 2 + 14, z + d / 2 - 8, 42): p = (x + s * (w / 2 - 1), t); post(p, 17, y0=9.4); glow(p[0], 17.2, p[1], WHITE, 5, 1); light(x + s * (w / 2 + 14), 7, t, WHITE, 2.2, 22)
terminal()
LIVERY = [(226, 50, 60), (40, 120, 230), (250, 180, 40), (60, 190, 130), (150, 70, 200)]
def jet(ch, m, h, c, g0=2.0, lamps=True):
    """an airliner, 38 m long; its nose points along the heading"""
    f, r = plane_axes(h); m = np.asarray(m, float); P = lambda a, b, y, u=0, v=4, col=W3, lit=.45: V(*np.insert(m + f * a + r * b, 1, g0 + y), u, v, col, lit); K = 8; R = 2.1; fl = ch.mesh("flat")
    S = [(20.0, .06, 1.3), (18.6, .42, 1.6), (16.2, .82, 1.95), (13.5, 1, 2.1), (-9, 1, 2.1), (-14, .72, 2.6), (-20, .12, 3.5)]
    def ring_(a, s, y):
        out = []
        for k in range(K + 1): t = 2 * np.pi * k / K; out.append(P(a, np.sin(t) * R * s, y + np.cos(t) * R * s, (20 - a) * 4, (t if t <= np.pi + .01 else 2 * np.pi - t) / np.pi * 31))
        return out
    rows = [ring_(*q) for q in S]; ch.mesh("plane").grid(rows[::-1])
    for y0, y1, b in ((2.5, 3.1, 1.2), ): fl.quad(P(18.2, b * .9, y0, col=(20, 26, 44), lit=0), P(18.2, -b * .9, y0, col=(20, 26, 44), lit=0), P(17.0, -b, y1, col=(60, 80, 120), lit=0), P(17.0, b, y1, col=(60, 80, 120), lit=0))
    G, D = (226, 228, 236), (176, 180, 194)
    for s in (1, -1):
        fl.quad(P(5, s * 1.6, .9, col=G), P(-4, s * 1.6, .9, col=D), P(-10, s * 18, 2.3, col=D), P(-7.2, s * 18, 2.3, col=G)); fl.quad(P(-14.5, s * .5, 3.1, col=G), P(-18.5, s * .5, 3.1, col=D), P(-20.5, s * 6.6, 3.6, col=D), P(-18.6, s * 6.6, 3.6, col=G)); fl.quad(P(-7.2, s * 18, 2.3, col=c), P(-10, s * 18, 2.3, col=c), P(-10.8, s * 18.4, 4, col=c), P(-9.4, s * 18.4, 4, col=c))
        e = lambda a, q: [P(a, s * 6 + np.sin(t) * q, -.1 + np.cos(t) * q, col=c if a > 2 else (90, 94, 108)) for t in np.arange(7) * np.pi / 3]; fl.grid([e(4.6, 1.05), e(0, .8)]); fl.add([P(4.5, s * 6, -.1, col=(30, 32, 40), lit=0)] + e(4.6, .95), [[1, 2, 0, 3], [0, 3, 4], [4, 5, 0, 6], [0, 6, 7]])
        fl.quad(P(-2, s * 2.6 - .3, -g0, col=(30, 30, 36)), P(-2, s * 2.6 + .3, -g0, col=(30, 30, 36)), P(-2, s * 2.6 + .3, .8, col=(120, 124, 136)), P(-2, s * 2.6 - .3, .8, col=(120, 124, 136)))
        q = m + f * -9.4 + r * s * 18.4; ch.glows.append((q[0], g0 + 3.0, q[1], RED if s > 0 else GREEN, 1.6, 0))
    fl.quad(P(15, -.3, -g0, col=(30, 30, 36)), P(15, .3, -g0, col=(30, 30, 36)), P(15, .3, .6, col=(120, 124, 136)), P(15, -.3, .6, col=(120, 124, 136)))
    fl.quad(P(-12, 0, 4.2, col=c), P(-18.6, 0, 4.4, col=c), P(-21.4, 0, 11, col=c), P(-18.2, 0, 11, col=c)); q = m + f * -19.8; ch.glows.append((q[0], g0 + 11.3, q[1], RED, 2.2, 2))
for k, (x, z, h) in enumerate(PLANES):
    jet(at(x, z), (x, z), h, LIVERY[k % 5]); f, r = plane_axes(h); solid(x - 3 - abs(f[0]) * 14, z - 3 - abs(f[1]) * 14, x + 3 + abs(f[0]) * 14, z + 3 + abs(f[1]) * 14, 0)
    if k < 8:                                               # the bridge from the pier to its door
        pier = min(TERMINAL[1:], key=lambda b: abs(b[0] - x)); s = 1 if h == 90 else -1; a = pier[0] - s * 17; b = x + s * 12.5; zz = z - s * 0 + 3.6; mid = ((a + b) / 2, zz + 1.5); box(mid[0], mid[1], abs(a - b), 3.2, 3.0, "conc", (200, 206, 224), y0=3.0, lit=.5, vt=34, vb=46, roof=(60, 64, 84)); post((b + s * 5, zz + 1.5), 3.0, (150, 154, 168), .35)
def tower():
    x, z = TOWER; P = lambda t, r, y, u, v, c, lit: V(x + np.sin(t) * r, y, z + np.cos(t) * r, u, v, c, lit); ch = at(x, z); T = np.linspace(0, 2 * np.pi, 9)
    for mat, prof in (("conc", ((-.3, 5.2, 62), (12, 4.4, 14))), ("conc", ((12, 4.4, 62), (30, 4.0, 14))), ("flat", ((30, 4.0, 0), (33, 7.6, 0))), ("glass", ((33, 7.6, 16), (37.5, 8.6, 0))), ("flat", ((37.5, 8.9, 0), (38.6, 8.4, 0)))):
        c = {"conc": (226, 228, 236), "flat": (70, 78, 104), "glass": (190, 255, 246)}[mat]; ch.mesh(mat).grid([[P(t, r, y, k * 16, v, c, .5 if mat == "conc" else 0) for k, t in enumerate(T)] for y, r, v in prof])
    ch.mesh("flat").add([P(0, 0, 40, 0, 0, (50, 56, 76), 0)] + [P(t, 8.4, 38.6, 0, 0, (50, 56, 76), 0) for t in T], [[0, k, k + 1] for k in range(1, 9)]); post((x, z), 47, (150, 154, 168), .2, 38); glow(x, 47.3, z, RED, 5, 2); solid(x - 9, z - 9, x + 9, z + 9, 34)
    for t in T[:-1:2]: glow(x + np.sin(t) * 9.4, 35.5, z + np.cos(t) * 9.4, (150, 240, 255), 5, 0)
    light(x, 6, z + 14, WHITE, 1.4, 14); light(x, 6, z - 14, WHITE, 1.4, 14)
tower()

# ---------------------------------------------------------------- hangars and cargo
def gable(x, z, w, d, h, up, c=(74, 84, 108), along=1):
    """a low roof; along=1: its ridge runs north to south"""
    ch = at(x, z); e = 1.2
    if along: k = lambda s, t, y: V(x + s * (w / 2 + (e if y == h else 0)), y, z + t * (d / 2 + e), c=c if s >= 0 else tuple(int(v * .8) for v in c), lit=.35)
    else: k = lambda s, t, y: V(x + t * (w / 2 + e), y, z + s * (d / 2 + (e if y == h else 0)), c=c if s >= 0 else tuple(int(v * .8) for v in c), lit=.35)
    ch.mesh("flat").grid(face_up([[k(s, t, y) for s, y in ((-1, h), (0, h + up), (1, h))] for t in (-1, 1)]))
    for t in (-1, 1): ch.mesh("flat").add([k(-.98, t * .985, h), k(.98, t * .985, h), k(0, t * .985, h + up - .1)], [[0, 1, 2]])
def hangar(n, x, z, w, d):
    H = 14.0; k = corners(x, z, w, d); solid(x - w / 2, z - d / 2, x + w / 2, z + d / 2, 0 if n == DRIVE_THROUGH else H)
    if n == DRIVE_THROUGH:
        for s in (1, -1):
            zz = z + s * d / 2; q = zz - s * 4.6
            for a, b, y in (((x - w / 2, zz), (x + w / 2, zz), 0), ((x + w / 2, q), (x - w / 2, q), 0)): a, b = (a, b) if s > 0 else (b, a); long_wall("hangar", a, b, -.2, H, 4, 33, 63.5, (220, 224, 236) if y == 0 else W3, .4)
            for e in (1, -1): a, b = (x + e * w / 2, zz), (x + e * w / 2, q); a, b = (a, b) if (s > 0) == (e > 0) else (b, a); wall("hangar", a, b, -.2, H, (0, 7, 7, 31), W3, .4)
        gable(x, z, w, d, H, 5, along=0); ch = at(x, z); ch.mesh("flat").grid(face_up([[V(x + a * w / 2, H - .1, z + b * (d / 2 - 4.6), c=(104, 88, 70), lit=0) for a in (-1, 0, 1)] for b in (-1, 1)])[::-1])
        for a in (-36, 0, 36):
            for b in (-16, 16): light(x + a, 9, z + b, (255, 226, 170), 2.3, 17); glow(x + a, H - .7, z + b, (255, 232, 190), 4, 0)
        for e in (1, -1):                                   # what is above the way through, with the sign of lamps round it
            X = x + e * (w / 2 + .3); a, b = ((X, z + d / 2 - 4.6), (X, z - d / 2 + 4.6)) if e > 0 else ((X, z - d / 2 + 4.6), (X, z + d / 2 - 4.6)); wall("hangar", a, b, 10, H, (0, 240, 58, 63.5), W3, .3); wall("hangar", b, a, 10, H, (0, 240, 58, 63.5), W3, .3)
            for b in np.arange(-28, 29, 8): glow(X + e * .3, 10, z + b, AMBER if int(b) % 16 else (255, 120, 40), 1.6, 0)
        wander([(x - w / 2 - 20, z), (x + w / 2 + 20, z)]); return
    for i in range(4):
        a, b = k[i], k[(i + 1) % 4]; c = (232, 236, 248) if n % 2 else (214, 226, 255)
        if i == 2: wall("hangar", a, b, -.2, H, (.5, 63.5, .5, 31.5), W3, .15, n=3)         # the open doors look to the north
        else: long_wall("hangar", a, b, -.2, H, 4, 33, 63.5, tuple(int(v * (1 if i == 0 else .82)) for v in c), .4)
    gable(x, z, w, d, H, 5); light(x - 18, 7, z - d / 2 - 12, (255, 224, 160), 2.4, 18); light(x + 18, 7, z - d / 2 - 12, (255, 224, 160), 2.4, 18)
    for s in (-1, 1): glow(x + s * w * .46, H + .5, z - d / 2 - .6, WHITE, 3.2, 1)
for n, b in enumerate(HANGARS): hangar(n, *b)
x, z, w, d = CARGO[0]; box(x - 26, z, w - 52, d, 9, "conc", (196, 204, 220), lit=.5); solid(x - w / 2, z - d / 2, x + w / 2, z + d / 2, 9)
for a in (-52, -30, -8): wall("garage", (x + a + 7, z - d / 2 - .1), (x + a - 7, z - d / 2 - .1), -.1, 6, (.5, 63.5, .5, 31.5), W3, .1); light(x + a, 5, z - d / 2 - 9, SODIUM, 1.8, 13)
for i in range(4):                                          # containers, piled up
    for j in range(5):
        for y in range(int(rng.integers(1, 4))): c = [(190, 60, 50), (40, 90, 160), (220, 150, 40), (60, 130, 90), (150, 150, 160)][rng.integers(5)]; box(x + 15 + i * 13, z - 20 + j * 10, 12.2, 2.6 * 2, 2.6, "hangar", c, y0=y * 2.6 + .001, vt=44, vb=57, lit=.8, roof=tuple(int(v * .5) for v in c), per=2)
light(x + 34, 9, z - 32, WHITE, 1.6, 20)

# ---------------------------------------------------------------- the speedway's stands, and signs beside the roads
def stand(x, z, w, d, face):
    """rows of people; face: 1 looks south, -1 north"""
    n = int(d // 4.4); front = z + face * d / 2; solid(x - w / 2, z - d / 2, x + w / 2, z + d / 2, n * 2.3); y = 1.4; q = front; m = max(1, int(round(w / 34)))
    A = lambda t: (x - face * w / 2 + face * w * t)
    for i in range(m):
        a, b = A(i / m), A((i + 1) / m); wall("conc", (a, front), (b, front), -.3, 1.4, (0, 128, 40, 46), (210, 210, 222), .7); y = 1.4; q = front
        for r in range(n): at((a + b) / 2, z).mesh("stand").grid([[V(p, y, q, (p - a) * face * 4, 31, W3, .3) for p in (a, (a + b) / 2, b)], [V(p, y + 2.3, q - face * 4.4, (p - a) * face * 4, 1, W3, .3) for p in (a, (a + b) / 2, b)]]); y += 2.3; q -= face * 4.4
        wall("conc", (b, q), (a, q), -.3, y + 6, (0, 128, 0, 60), (150, 154, 170), .7); wall("conc", (a, q + face * .1), (b, q + face * .1), y - .1, y + 6, (0, 128, 0, 24), (120, 124, 140), .5); rf = [[V(p, y + 6 + (2.4 if s else 0), (front + face * 2) if s else q, c=(60, 66, 92), lit=0) for p in (a, b)] for s in (0, 1)]; at((a + b) / 2, z).mesh("flat").grid(face_up(rf)); at((a + b) / 2, z).mesh("flat").grid([[[*v[:5], (120, 116, 130, 255), *v[6:]] for v in w_] for w_ in face_up(rf)[::-1]])
        wall("flat", (a, front + face * 2.05), (b, front + face * 2.05), y + 7.4, y + 8.6, (0, 0, 0, 0), (255, 90, 190) if i % 2 else (90, 220, 255), 0); glow((a + b) / 2, y + 7.6, front + face * 2.4, WHITE, 4.5, 1); light((a + b) / 2, 7, front + face * 10, WHITE, 1.8, 17)
    for s in (0, 1): c = A(s); lo, hi = (c, front), (c, q); a, b = (hi, lo) if s == 0 else (lo, hi); at(x, z).mesh("flat").add([V(a[0], -.3, a[1], c=(90, 94, 112), lit=.6), V(b[0], -.3, b[1], c=(90, 94, 112), lit=.6), V(*np.insert(hi, 1, y), c=(90, 94, 112), lit=.6)], [[0, 1, 2]])
for k, (x, z, w, d) in enumerate(STANDS): stand(x, z, w, d, -1 if z > OC[1] else 1)
def pylon(x, z):                                            # the lap board in the infield
    box(x, z, 3, 3, 24, "flat", (30, 32, 44), lit=0, roof=None); solid(x - 2, z - 2, x + 2, z + 2, 0)
    for k in range(8):
        for f in (1, -1): a, b = (x - f * 1.4, z + f * 1.6), (x + f * 1.4, z + f * 1.6); wall("flat", a, b, 21.5 - k * 2.4, 23 - k * 2.4, (0, 0, 0, 0), AMBER if k else RED, 0)
    glow(x, 25, z, AMBER, 5, 0)
pylon(-370.0, -338.0)
def pits():
    """the wall between the pit lane and the track, a box for each of the four, and a roof for their crews"""
    x0, z0, x1, z1 = PIT_WALL; solid(x0, z0, x1, z1, 1.1); long_wall("barrier", (x0, z1), (x1, z1), -.3, 1.1, 8, 1, 31, (225, 225, 230), .8); long_wall("barrier", (x1, z0), (x0, z0), -.3, 1.1, 8, 1, 31, (225, 225, 230), .8)
    for x, a, b in ((x0, z0, z1), (x1, z1, z0)): wall("barrier", (x, a), (x, b), -.3, 1.1, (0, 11, 1, 31), (255, 120, 110), .8)
    flat(x0, z0, x1, z1, 1.1, (150, 152, 164), .7); glow(x0, 1.6, (z0 + z1) / 2, AMBER, 2.2, 2); glow(x1, 1.6, (z0 + z1) / 2, GREEN, 1.8, 1)
    for x in (x0, x1): paint((x, z0 - .4), (x, -318.6), .5, W3, n=1)                            # the limit counts between these
    digits((-577, -308.5), (1, 0), "80", 8); paint((x0, -318.6), (x1, -318.6), .2, W3); paint((-600, -312), (x0, z0 - .6), .25, (255, 206, 60)); paint((x1, z0 - .6), (-304, -311), .25, (255, 206, 60))
    for k, (x, z) in enumerate(PIT_BOX):
        c = ((255, 206, 70), (90, 220, 255), (255, 90, 190), (120, 235, 130))[k]; d = tuple(int(v * .45) for v in c)
        for a, b in (((x - 7, -318.8), (x - 7, -325.6)), ((x + 7, -325.6), (x + 7, -318.8)), ((x + 7, -325.6), (x - 7, -325.6))): paint(a, b, .3, c)
        paint((x + 3.2, z - 1.6), (x + 3.2, z + 1.6), .35, c, detail=NEAR)                       # the nose goes here
        solid(x - 7, -331, x + 7, -327, 1.1); box(x, -327.6, 11, .9, 1.05, "flat", d, lit=.5, roof=tuple(int(v * .7) for v in c)); wall("flat", (x - 5.5, -327.12), (x + 5.5, -327.12), .72, .92, (0, 0, 0, 0), c, 0)
        for s_ in (-6, 6): post((x + s_, -327.4), 3.3, w=.1); post((x + s_, -330.6), 3.5, w=.1)
        flat(x - 6.4, -331, x + 6.4, -326.6, 3.35, c, .55); flat(x - 6.4, -331, x + 6.4, -326.6, 3.3, d, .3, under=True); m, v = ("spona", "sponb", "sponc", "sponb")[k], (.5, 15.5) if k % 2 == 0 else (16.5, 31.5)
        wall(m, (x - 6, -326.55), (x + 6, -326.55), 3.35, 5.75, (.5, 63.5, *v), W3, 0); wall("flat", (x + 6, -326.65), (x - 6, -326.65), 3.35, 5.75, (0, 0, 0, 0), (40, 42, 52), .3)
        for q in range(3):                                  # sets of tires, and the churns of fuel
            t = at(x, -329).mesh("flat", NEAR); a, w = x - 4.4 + q * 1.1, .36; e = corners(a, -326.55 - .05, w * 2, w * 1.4)
            for i in (0, 1, 3): p_, q_ = e[i], e[(i + 1) % 4]; wall("flat", p_, q_, 0, .9 if q < 2 else .65, (0, 0, 0, 0), (26, 26, 30) if q < 2 else (190, 40, 36), .6, NEAR)
            flat(a - w, -326.6 - w * .7, a + w, -326.6 + w * .7, .9 if q < 2 else .65, (52, 52, 58) if q < 2 else (230, 80, 60), .6)
        glow(x, 3.2, -326.9, WHITE, 3.2, 1); light(x, 4, -323, WHITE, 1.9, 13)
    x, z = PIT_GATE; solid(x - 3, z - 8, x + 3, z + 8, 4)                                      # where one signs up: a hut by the way in
    box(x, z, 6, 16, 3.6, "conc", (190, 190, 205), per=4, vt=0, vb=24, roof=(40, 42, 56)); w = x - 3.04; wall("glass", (w, z - 6), (w, z + 6), .9, 2.5, (0, 48, 4, 28), W3, 0)
    wall("airsigns", (x - 2.4, z - 3.2), (x - 2.4, z + 3.2), 3.7, 6.0, (.5, 63.5, 16.5, 31.5), W3, 0); wall("flat", (x - 2.3, z + 3.2), (x - 2.3, z - 3.2), 3.7, 6.0, (0, 0, 0, 0), (40, 42, 52), 0)
    for y, c in ((2.75, (255, 206, 70)), (3.2, (255, 90, 80))): wall("flat", (w - .02, z - 8), (w - .02, z + 8), y, y + .16, (0, 0, 0, 0), c, 0)
    for q in (-6, 6): glow(w - .4, 3.1, z + q, SODIUM, 3.0, 1)
    light(x - 8, 4, z, SODIUM, 1.9, 16); paint((-424, -186), (-401, -186), .25, (255, 206, 60)); paint((-401, -214), (-424, -214), .25, (255, 206, 60))
pits()
for x, z, h, row in SIGNS:
    f, r = plane_axes(h); m = np.array([x, z], float); a, b = m - r * 3.2, m + r * 3.2; a, b = (a, b) if cross(b - a, f) > 0 else (b, a)
    wall("airsigns", a + f * .15, b + f * .15, 1.6, 3.9, (.5, 63.5, row * 16 + .5, row * 16 + 15.5), W3, 0); wall("flat", b, a, 1.6, 3.9, (0, 0, 0, 0), (40, 42, 52), 0); post(a * .85 + b * .15, 1.7, w=.2); post(b * .85 + a * .15, 1.7, w=.2); light(*np.insert(m + f * 4, 1, 4), WHITE, .9, 8)

# ---------------------------------------------------------------- the car park, trees and what stands outside
def parked(x, z, c, s):
    m = at(x, z).mesh("flat", NEAR); P = lambda a, y, b, k, lit=.7: V(x + a, y, z + b * s, c=tuple(int(v * k) for v in c), lit=lit); G = lambda a, y, b: V(x + a, y, z + b * s, c=(26, 32, 50), lit=.3)
    q = lambda *v: m.quad(*(v if s > 0 else v[::-1])); q(P(-.9, .25, 2.1, .8), P(.9, .25, 2.1, .8), P(.9, .85, 2.1, .9), P(-.9, .85, 2.1, .9)); q(P(.9, .25, -2.1, .8), P(-.9, .25, -2.1, .8), P(-.9, .9, -2.1, .9), P(.9, .9, -2.1, .9)); q(P(-.9, .85, 2.1, 1), P(.9, .85, 2.1, 1), P(.9, .9, -2.1, 1), P(-.9, .9, -2.1, 1))
    for e in (1, -1): v = (P(e * .9, .2, 2.1, .6), P(e * .9, .2, -2.1, .6), P(e * .9, .9, -2.1, .75), P(e * .9, .85, 2.1, .75)); q(*(v if e > 0 else v[::-1])); v = (G(e * .8, .85, .9), G(e * .8, .9, -1.5), G(e * .62, 1.35, -1.0), G(e * .62, 1.35, .2)); q(*(v if e > 0 else v[::-1]))
    q(G(-.8, .85, .95), G(.8, .85, .95), G(.62, 1.35, .2), G(-.62, 1.35, .2)); q(G(.8, .9, -1.6), G(-.8, .9, -1.6), G(-.62, 1.35, -1.0), G(.62, 1.35, -1.0)); q(P(-.62, 1.35, .2, .9), P(.62, 1.35, .2, .9), P(.62, 1.35, -1.0, .9), P(-.62, 1.35, -1.0, .9))
for z in PARKED:
    for k, x in enumerate(np.arange(-148.5, 149, 5.4)):
        if rng.random() < .62: parked(x, z + rng.uniform(-.3, .3), [(200, 40, 44), (40, 80, 170), (210, 212, 220), (40, 42, 50), (90, 130, 90), (210, 160, 50), (120, 122, 134)][rng.integers(7)], rng.choice((1, -1)))
    for x in np.arange(-146, 147, 37): post((x + 2.7, z), 9); glow(x + 2.7, 9.3, z, SODIUM, 3.4, 1); light(x + 2.7, 7, z + 6, SODIUM, 1.6, 15)
used = []
def fits(x, z, r): return abs(x) < X1 - r - 4 and Z0 + r + 4 < z < Z1 - r - 4 and all((x - a) ** 2 + (z - b) ** 2 > (r + c) ** 2 for a, b, c in used) and all(room(x + r * a, z + r * b) < -3.5 and edge(x + r * a, z + r * b) > 2 for a, b in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1), (.7, .7), (-.7, .7), (.7, -.7), (-.7, -.7)))
TONE = {"glass": [(200, 215, 255), (170, 230, 240)], "office": [(255, 240, 230), (215, 220, 255)], "apt": [(255, 235, 215), (235, 220, 235)], "brick": [(255, 225, 215), (240, 215, 215)], "conc": [(225, 215, 205), (200, 205, 220)]}
n = tries = 0
while n < 46 and tries < 6000:                              # hotels, offices and warehouses along the south and the corners
    tries += 1; x, z = rng.uniform(X0, X1), rng.uniform(Z0, Z1); south = z > 340; w, d = float(rng.choice([24, 32, 40])), float(rng.choice([16, 20, 24])); r = np.hypot(w, d) / 2
    if not fits(x, z, r + 2) or (not south and rng.random() < .5): continue
    h = float(rng.choice([18, 26, 34, 42] if south and abs(x) < 420 else [9, 12, 18])); fac = str(rng.choice(["glass", "office", "apt"] if h > 17 else ["conc", "brick"])); c = TONE[fac][rng.integers(2)]; box(x, z, w, d, h + .5, fac, c, lit=.35, roof=(26, 25, 38)); solid(x - w / 2, z - d / 2, x + w / 2, z + d / 2, h); used.append((x, z, r + 3)); n += 1
    if h > 30: glow(x, h + 1.6, z, RED, 5, 2)
print(n, "buildings")
def tree(x, z, pine, s, detail):
    m = at(x, z).mesh("pine" if pine else "tree", detail); h, w = (10.5 * s, 2.7 * s) if pine else (7.4 * s, 2.1 * s); c = tuple(int(v * rng.uniform(.85, 1.1)) for v in ((170, 190, 190) if pine else (165, 175, 160)))
    for ax, az in ((w, 0), (0, w)): m.quad(V(x - ax, -.4, z - az, 0, 63, c, .8), V(x + ax, -.4, z + az, 32, 63, c, .8), V(x + ax, h, z + az, 32, 0, c, .5), V(x - ax, h, z - az, 0, 0, c, .5))
n = tries = 0
while n < 420 and tries < 40000:
    tries += 1; x, z = rng.uniform(X0 + 5, X1 - 5), rng.uniform(Z0 + 5, Z1 - 5); d = float(room(x, z))
    if d > -3 or d < -39 and rng.random() < .85 or edge(x, z) < 4 or any((x - a) ** 2 + (z - b) ** 2 < (c - 1) ** 2 for a, b, c in used) or any(abs(x - b[0]) < b[2] / 2 + 3 and abs(z - b[1]) < b[3] / 2 + 3 for b in TERMINAL + HANGARS + CARGO + STANDS) or abs(from_oval(x, z) - 14) < 9: continue
    if abs(x) < 170 and 370 < z < 460: continue
    tree(x, z, rng.random() < .5 and z < 300, rng.uniform(.9, 1.4), ALWAYS if n % 3 == 0 else NEAR); n += 1
print(n, "trees")

# ---------------------------------------------------------------- the plains beyond, an airliner that comes and goes, and downtown on the horizon
far = Chunk("far"); G = (16, 24, 24); E = 2000
for a, b, e, f in ((-E, -E, E, Z0), (-E, Z0, X0, Z1), (X1, Z0, E, Z1), (-E, Z1, E, E)): far.mesh("flat").quad(*[V(x, -.3, z, c=G, lit=0) for x, z in ((a, f), (e, f), (e, b), (a, b))])
flying = Chunk("flying"); jet(flying, (0, 0), 90, LIVERY[0], 0.0); flying.glows += [(17, .4, 0, (255, 250, 230), 9, 1), (3, .6, 5, (255, 250, 230), 6, 1), (3, .6, -5, (255, 250, 230), 6, 1)]
sky = skyline(Chunk("skyline"), V, 1436.0, range(4, 12))

# ================================================================ pack it
if __name__ == "__main__":
    chunks = [squares[k] for k in sorted(squares)] + [far, flying, sky]
    for a, b, c, d in world.holes(chunks, lambda x, z: room(x, z) > -3, X0, Z0, X1, Z1, ("far", "flying", "skyline")): at((a + c) / 2, (b + d) / 2).mesh("asph").grid([[V(x, -.14, z, (x - a) * 5, (z - b) * 5, (150, 152, 164)) for x in (a, c)] for z in (d, b)])
    chunks = [c for c in chunks if c.m]; GS = 2.0; GW, GH = int((X1 - X0) / GS), int((Z1 - Z0) / GS); gx, gz = np.meshgrid(X0 + (np.arange(GW) + .5) * GS, Z0 + (np.arange(GH) + .5) * GS)
    HM = np.zeros((GH, GW), np.float32); CM = np.full((GH, GW), -1, np.int32); ids = {c.name: k for k, c in enumerate(chunks)}; n = int(CS / GS)
    for x0, z0, x1, z1, h in blocks: s = (gx > x0) & (gx < x1) & (gz > z0) & (gz < z1); HM[s] = np.maximum(HM[s], h)
    for j in range(int(np.ceil((Z1 - Z0) / CS))):
        for i in range(int(np.ceil((X1 - X0) / CS))): CM[j * n:j * n + n, i * n:i * n + n] = ids.get("a%d_%d" % (i, j), -1)
    world.write(world.World(chunks=chunks, lights=lights, HM=HM, OPEN=room(gx, gz) > 0, CM=CM, raised=np.where(edge(gx, gz) > .6, 2, 0).astype(np.uint8), x0=X0, z0=Z0, height=height, always=("far", "flying", "skyline"), ambient=(40, 44, 76.0), wall=room), ROOT + "/assets/data/airport.bin")

    M = 6; Wm, Hm = int((X1 - X0) / M) // 8 * 8, int((Z1 - Z0) / M) + 1; K = 4; im = Image.new("L", (Wm * K, Hm * K)); d = ImageDraw.Draw(im); T = lambda L: [((x - X0) / M * K, (z - Z0) / M * K) for x, z in L]
    for b in TERMINAL + HANGARS + CARGO + STANDS: d.rectangle(T([(b[0] - b[2] / 2, b[1] - b[3] / 2), (b[0] + b[2] / 2, b[1] + b[3] / 2)]), fill=95)
    for n_, R in ROADS.items(): d.line(T(R["line"]), fill=255 if R["kind"] != "taxi" else 170, width=int(max(1.8, R["hw"] * 2 / M) * K), joint="curve")
    a = np.array(im.resize((Wm, Hm), Image.BOX)); Image.fromarray(np.dstack([np.full_like(a, 235), a]), "LA").save(ROOT + "/assets/gfx/airmap.ia8.png"); print("map", Wm, Hm)
    with open(ROOT + "/src/airport_names.h", "w") as f: f.write("/* made by tools/gen_airport.py: the airport's roads and junctions */\nenum { " + ", ".join("AP_" + n_.upper() for n_ in NET) + ", AIRPORT_SECTIONS };\nenum { AIRPORT_NODES = %d, AIRPORT_GATE_NODE = %d };\n" % (len(NODES), NET["GATE"]["a"]))
    with open(ROOT + "/src/airport_line.h", "w") as f:
        w = lambda s: f.write(s + "\n"); w("/* made by tools/gen_airport.py: the centre line of each road, a point every 8 m or so, in 1/16 m; and whether traffic keeps off it */")
        start = [0]; pts = []
        for R in NET.values(): L = R["line"]; k = max(2, int(round(len(L) / 8))); pts += [L[int(round(i))] for i in np.linspace(0, len(L) - 1, k + 1)]; start.append(len(pts))
        w("static const net_road_t AIRPORT_ROAD[] = { " + ", ".join("{ %d, %d, %d, %.1ff }" % (R["a"], R["b"], 0 if R["kind"] == "road" else ROAD_CLOSED, R["hw"]) for R in NET.values()) + " };")
        w("static const short AIRPORT_FROM[] = { " + ", ".join(map(str, start)) + " };\nstatic const short AIRPORT_LINE[][2] = {")
        for k in range(0, len(pts), 12): w("    " + " ".join("{ %d, %d }," % (round(p[0] * 16), round(p[1] * 16)) for p in pts[k:k + 12]))
        w("};")
