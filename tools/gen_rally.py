#!/usr/bin/env python3
"""Builds the rally park up on the hillside: dirt roads through the woods, whose sections open and close as at the raceway (tools/world.py packs it).
Writes assets/data/rally.bin, assets/gfx/rallymap.ia8.png and src/rally_line.h, the centre line of every section. Metres; x is east, z is south,
y is up. src/track.c strings the sections together into layouts. `python3 tools/gen_rally.py plan.png` only draws the plan."""
import os, sys
from collections import defaultdict
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
from roads import smooth, curve
import world

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(1932)
X0, X1, Z0, Z1 = -432.0, 432.0, -328.0, 328.0
HW, WALL = 6.5, 14.0                    # half the road's width; from the centre line to the bank that holds everybody in
LINE_X = -170.0                         # the start line, on the straight before the stand

# ---------------------------------------------------------------- the sections; headings: 0 is +z, 90 is +x
S = {                                                       # name: line
    "straight": curve([(-230, 215), (-80, 215), (60, 215)], 90, 90),
    "jumps":    curve([(60, 215), (130, 224), (205, 217), (270, 190)], 90, 122),
    "twist":    curve([(60, 215), (98, 202), (112, 168), (138, 142), (176, 146), (200, 172), (230, 192), (270, 190)], 90, 122),
    "east":     curve([(270, 190), (328, 158), (346, 92), (338, 20)], 122, 188),
    "cut":      curve([(338, 20), (312, -24), (268, -34), (222, -16), (175, -20)], 188, 262),
    "quarry":   curve([(338, 20), (344, -50), (322, -120), (346, -190), (306, -244), (254, -218), (264, -156), (242, -96), (212, -44), (175, -20)], 188, 262),
    "middle":   curve([(175, -20), (122, -34), (72, -14), (20, -40)], 262, 250),
    "ridge":    curve([(20, -40), (-18, -92), (-4, -160), (-46, -216), (-118, -200), (-176, -240), (-248, -238), (-300, -190), (-322, -128), (-310, -70)], 250, 10),
    "switch":   curve([(20, -40), (-44, -36), (-76, -72), (-66, -122), (-104, -150), (-136, -118), (-124, -62), (-152, -26), (-190, -48), (-190, -108), (-222, -146), (-262, -130), (-284, -92), (-310, -70)], 250, 10),
    "creek":    curve([(20, -40), (-22, 4), (-24, 62), (-72, 92), (-120, 60), (-166, 40), (-210, 74), (-262, 66), (-315, 90)], 250, 350),
    "down":     curve([(-310, -70), (-296, -14), (-324, 38), (-315, 90)], 10, 350),
    "last":     curve([(-315, 90), (-334, 146), (-300, 200), (-230, 215)], 350, 90),
}
NAMES = list(S); ALL = np.concatenate([L[::2] for L in S.values()])

# table-tops and crests to fly over: section, share of it, height, and how long the way up, the top and the way down are. The same from both sides
JUMPS = [("jumps", .17, 1.25, 17, 5), ("jumps", .43, 1.3, 17, 6), ("east", .55, 1.1, 17, 4), ("quarry", .16, 1.3, 18, 5), ("quarry", .86, 1.0, 16, 4), ("middle", .5, 1.2, 17, 4),
         ("ridge", .20, 1.2, 17, 4), ("ridge", .66, 1.5, 19, 7), ("creek", .44, 1.1, 16, 4), ("down", .5, 1.3, 18, 5), ("last", .22, .9, 16, 4)]
# the hills, and the hollow the creek runs through: x, z, height, and how wide each way
HILLS = [(-150, -215, 30, 150, 80), (330, -190, 24, 85, 90), (210, -110, -4, 50, 50), (-330, -20, 12, 60, 90), (-120, 62, -5, 90, 34), (120, 40, 9, 90, 60), (330, 95, 8, 70, 60), (20, -90, 7, 60, 60), (150, 160, 4, 40, 30)]

_G = defaultdict(list)
for k, p in enumerate(ALL): _G[int(p[0] // 40), int(p[1] // 40)].append(k)
OF = np.concatenate([np.full(len(L[::2]), n) for n, L in enumerate(S.values())])
def dist(x, z, but=None):
    """to the nearest centre line, up to about 60 m; but: not this section's"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); out = np.full(x.shape, 60.0); f, a, b = out.reshape(-1), x.ravel(), z.ravel(); key = np.stack([a // 40, b // 40], 1).astype(int); order = np.lexsort(key.T); cut = np.flatnonzero(np.any(np.diff(key[order], axis=0), axis=1)) + 1
    for ids in np.split(order, cut):
        if not len(ids): continue
        gx, gz = key[ids[0]]; near = [k for i in (-2, -1, 0, 1, 2) for j in (-2, -1, 0, 1, 2) for k in _G.get((gx + i, gz + j), ()) if but is None or OF[k] != but]
        if near: P = ALL[near]; f[ids] = np.minimum(60, np.sqrt(((a[ids, None] - P[None, :, 0]) ** 2 + (b[ids, None] - P[None, :, 1]) ** 2).min(1)))
    return f.reshape(x.shape)

# ---------------------------------------------------------------- the ground
def _height(x, z):
    h = np.zeros(x.shape)
    for cx, cz, a, sx, sz in HILLS: h = h + a * np.exp(-((x - cx) / sx) ** 2 - ((z - cz) / sz) ** 2)
    h = h + .5 * np.sin(x * .061 + 1.3 * np.sin(z * .037)) * np.sin(z * .053 + 1)                    # nothing out here is quite level
    h = h * (1 - smooth(165, 200, z) * smooth(330, 250, abs(x + 90))) * smooth(X0, X0 + 50, x) * (1 - smooth(X1 - 50, X1, x)) * smooth(Z0, Z0 + 50, z)
    for name, share, up, ramp, top in JUMPS:
        L = S[name]; c = int(share * len(L)); a, b = max(0, c - 40), min(len(L), c + 41); Q = L[a:b]; near = (abs(x - L[c, 0]) < 60) & (abs(z - L[c, 1]) < 60)
        d = np.hypot(x[near][:, None] - Q[:, 0], z[near][:, None] - Q[:, 1]); i = d.argmin(1); along = abs(i + a - c); h[near] += up * (1 - smooth(top / 2, top / 2 + ramp, along)) * (1 - smooth(HW + 1, WALL + 2, d.min(1)))
    return h
HC = 4.0; HX, HZ = np.arange(X0, X1 + 1, HC), np.arange(Z0, Z1 + 1, HC); HG = np.round(_height(*np.meshgrid(HX, HZ)) * 128) / 128
def height(x, z):
    """the ground as the game has it: known every 4 m, and straight in between"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); a = np.clip((x - X0) / HC, 0, len(HX) - 1.001); b = np.clip((z - Z0) / HC, 0, len(HZ) - 1.001); i, j = a.astype(int), b.astype(int); a = a - i; b = b - j
    return (HG[j, i] * (1 - a) + HG[j, i + 1] * a) * (1 - b) + (HG[j + 1, i] * (1 - a) + HG[j + 1, i + 1] * a) * b

if __name__ == "__main__" and len(sys.argv) > 1:
    K = 1.5; gx, gz = np.meshgrid(np.arange(X0, X1, 2), np.arange(Z0, Z1, 2)); H = height(gx, gz); sx, sz = np.gradient(H, 2.0)[::-1]; sh = np.clip(.8 - sx * 2 - sz * 2, .3, 1.5); D = dist(gx, gz)
    g = np.where((D < HW)[..., None], [196, 150, 104], np.where((D < WALL)[..., None], [96, 128, 74], [44, 78, 54])) * sh[..., None]; im = Image.fromarray(np.clip(g, 0, 255).astype(np.uint8)).resize((int((X1 - X0) * K), int((Z1 - Z0) * K))); d = ImageDraw.Draw(im)
    for n, L in S.items():
        t = np.gradient(L, axis=0); a = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); c = np.convolve(np.gradient(a), np.ones(7) / 7, "same")[4:-4]; y = height(*L.T); print(f"{n:9} {len(L):4} m  tightest {1 / max(abs(c).max(), 1e-3):5.1f} m  grade max {abs(np.gradient(y)).max() * 100:4.1f}%  height {y.min():.0f}..{y.max():.0f}")
        m = L[len(L) // 2]; d.text(((m[0] - X0) * K, (m[1] - Z0) * K), n, fill=(255, 255, 255))
    im.save(sys.argv[1]); sys.exit()

# ---------------------------------------------------------------- building
class Chunk:
    def __init__(self, name): self.name = name; self.m = {}; self.glows = []
    def mesh(self, mat, detail=False): return self.m.setdefault((mat, detail), Mesh())
CS = 72.0; squares = {}; lights = []; blocks = []
def at(x, z): k = (int((x - X0) // CS), int((z - Z0) // CS)); return squares.setdefault(k, Chunk("t%d_%d" % k))
W3 = (255, 255, 255); FLOOD, WARM, RED, AMBER = (255, 226, 178), (255, 190, 112), (255, 60, 50), (255, 190, 60)
def dim(c, k): return tuple(int(max(0, min(255, v * k))) for v in c)
def V(x, y, z, u=0, v=0, c=(200, 200, 200), lit=1.0): return [float(x), float(y), float(z), u, v, (*c, 255), (0, 1, 0), lit]
def face_up(rows):
    a, b, c = rows[0][0], rows[0][1], rows[1][0]; n = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]); return rows if n > 0 else rows[::-1]
def light(x, y, z, c, p, r): lights.append((x, y, z, *c, p, r))
def normals(L): t = np.gradient(L, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; return np.stack([t[:, 1], -t[:, 0]], 1), t       # to the left of the way it runs

DIRT = (208, 154, 106); ruts = np.random.default_rng(5).normal(0, 1, 997)
def road(name, L):
    """dirt, darker at the edges and between the ruts. Where sections meet they lie on top of each other, so there they are all the same"""
    n, t = normals(L); h = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); k = np.abs(np.convolve(np.gradient(h), np.ones(9) / 9, "same")); y = height(*L.T); stops = [0]; e = len(L) - 1
    def flat(a, b): s = np.arange(a, b + 1); return abs(y[a:b + 1] - np.interp(s, [a, b], [y[a], y[b]])).max() < .05
    while stops[-1] < e:
        s = stops[-1]; w = 3 if k[min(e, s + 3)] > .03 else 5 if k[min(e, s + 4)] > .012 else 8
        while w > 3 and not flat(s, min(e, s + w)): w -= 1
        stops.append(min(e, s + w))
    if len(stops) > 2 and stops[-1] - stops[-2] < 3: del stops[-2]
    wide = np.linspace(HW, -HW, 5); tone = (.80, 1.06, .90, 1.06, .80); X = L[:, None, 0] + n[:, None, 0] * wide; Z = L[:, None, 1] + n[:, None, 1] * wide; alone = smooth(HW, HW + 4, dist(X, Z, NAMES.index(name)))
    s = 0
    while s < len(stops) - 1:                              # in pieces of a few rows, each in the square it is mostly in
        e = min(s + 7, len(stops) - 1); idx = stops[s:e + 1]; m = L[idx[len(idx) // 2]]; ox, oz = np.floor(m / 8) * 8           # 32 texels are 8 m, laid out from the map's corner so overlapping roads match
        at(*m).mesh("dirt").grid(face_up([[V(X[i, q], 0, Z[i, q], (X[i, q] - ox) * 4, (Z[i, q] - oz) * 4, dim(DIRT, 1 + (tone[q] - 1 + .05 * ruts[(i * 7 + q * 131) % 997]) * alone[i, q])) for q in range(5)] for i in idx])); s = e
for name, L in S.items(): road(name, L)

def clipped(poly, f):
    """the part of a polygon where f > 0"""
    out = []
    for (p, a), (q, b) in zip(zip(poly, f), zip(poly[1:] + poly[:1], f[1:] + f[:1])):
        if a > 0: out.append(p)
        if (a > 0) != (b > 0): t = a / (a - b); out.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
    return out
C = 8.0; EDGE = HW - .7
def grass():
    nx, nz = int((X1 - X0) / C), int((Z1 - Z0) / C); gx, gz = X0 + np.arange(nx + 1) * C, Z0 + np.arange(nz + 1) * C; D = dist(*np.meshgrid(gx, gz)) - EDGE; full = np.ones((nz, nx), bool)
    def g(x, z, ox, oz):
        d = float(dist(x, z)); p = .5 + .5 * np.sin(x * .05 + 2 * np.sin(z * .023)) * np.sin(z * .047 + 1.3); c = np.array([92, 112, 58]) * p + np.array([66, 110, 64]) * (1 - p); c = c * (1 - smooth(WALL + 2, 40, d) * .42) + np.array([60, 28, 6]) * (1 - smooth(HW, HW + 5, d))         # worn beside the road, dark under the trees
        return V(x, -.10, z, (x - ox) * 4, (z - oz) * 4, dim(c, 1))
    for j in range(nz):
        for i in range(nx):
            f = [D[j, i], D[j, i + 1], D[j + 1, i + 1], D[j + 1, i]]
            if min(f) > 0: continue
            full[j, i] = False
            if max(f) <= 0: continue
            h9 = height(*np.meshgrid(gx[i] + np.arange(3) * 4, gz[j] + np.arange(3) * 4)); u = np.array([0, .5, 1]); even = abs(h9 - (h9[0, 0] + (h9[0, 2] - h9[0, 0]) * u[None] + (h9[2, 0] - h9[0, 0]) * u[:, None])).max() < .06; cut = (1, 8) if even else (2, 4)
            for a in range(cut[0]):                         # where the road's edge runs, every 4 m, as the game knows the ground, unless that is even
                for b in range(cut[0]):
                    w = cut[1]; x, z = gx[i] + w * a, gz[j] + w * b; q = [(x, z), (x + w, z), (x + w, z + w), (x, z + w)]; poly = clipped(q, [float(dist(*c)) - EDGE for c in q])
                    if len(poly) < 3: continue
                    ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32; vs = [g(*c, ox, oz) for c in poly]; m = len(vs); order = [0]; lo, hi = 1, m - 1
                    while lo <= hi:
                        order.append(lo); lo += 1
                        if lo <= hi: order.append(hi); hi -= 1
                    A, B, E = (vs[order[k]] for k in range(3))
                    if (B[2] - A[2]) * (E[0] - A[0]) - (B[0] - A[0]) * (E[2] - A[2]) < 0: vs = vs[::-1]
                    at(gx[i] + 4, gz[j] + 4).mesh("grass").add(vs, [order])
    n = int(CS / C); far = np.minimum(np.minimum(D[:-1, :-1], D[1:, :-1]), np.minimum(D[:-1, 1:], D[1:, 1:])) > 26       # coarser where nobody goes
    for cj in range(0, nz, n):
        for ci in range(0, nx, n):
            ch = at(X0 + ci * C + 1, Z0 + cj * C + 1); J, I = min(cj + n, nz), min(ci + n, nx)
            for st, which in ((1, full & ~far), (2, full & far)):
                todo = np.zeros((nz, nx), bool); todo[cj:J, ci:I] = which[cj:J, ci:I]
                for j in range(cj, J):
                    i = ci
                    while i < I:
                        if not todo[j, i]: i += 1; continue
                        e = i
                        while e < I and todo[j, e]: e += 1
                        k = j
                        while k < J and todo[k, i:e].all(): todo[k, i:e] = False; k += 1
                        ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32
                        ch.mesh("grass").grid([[g(gx[a], gz[b], ox, oz) for a in [*range(i, e, st), e]] for b in [k, *reversed(range(j, k, st))]]); i = e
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
    """an advert, w wide, facing the road on its left; (tx, tz) is the way along it. Every fourth is the park's own"""
    k = rng.integers(8) if k is None else k; mat, v = SPON[k] if k < 6 else ("rally", 0); wall(at(x, z), mat, (x - tx * w / 2, z - tz * w / 2), (x + tx * w / 2, z + tz * w / 2), y0, y0 + h, (.5, 63.5, v + .5, v + (31.5 if mat == "rally" else 15.5)))
    n = np.array([-tz, tx]) * .12; back = [np.array(q) - n for q in ((x + tx * w / 2, z + tz * w / 2), (x - tx * w / 2, z - tz * w / 2))]; wall(at(x, z), "flat", *back, y0, y0 + h, (0, 0, 0, 0), (52, 40, 32), 0)

# a bank of earth along both sides, grass on top. Where the wall is it is as high as a door sill, a metre further back as high as a man's chest
BANK = [(-1.0, -.12, .84), (.35, .55, 1.0), (1.3, 1.25, 1.1), (3.4, 1.05, None), (5.6, -.15, None)]; EARTH, TURF = (176, 128, 88), (74, 98, 54); islands = 0
def bank():
    global islands
    for L in contour(WALL):
        s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))])
        if s[-1] < 14: continue
        n = max(4, int(round(s[-1] / 6.4))); u = np.linspace(0, s[-1], n + 1); P = np.stack([np.interp(u, s, L[:, 0]), np.interp(u, s, L[:, 1])], 1); mid = P[1] - P[0]; m = (P[0] + P[1]) / 2; islands += 1
        if dist(m[0] + mid[1] * .4, m[1] - mid[0] * .4) < dist(m[0] - mid[1] * .4, m[1] + mid[0] * .4): P = P[::-1]          # seen from the road, it runs from left to right
        T = np.roll(P[:-1], -1, 0) - np.roll(P[:-1], 1, 0); T /= np.linalg.norm(T, axis=1)[:, None]; O = np.stack([T[:, 1], -T[:, 0]], 1); O = np.vstack([O, O[:1]]); T = np.vstack([T, T[:1]]); q = P + O * 2
        if np.mean(dist(*q.T)) < np.mean(dist(*(P - O * 2).T)): O = -O
        small = s[-1] < 70                              # on a little island the back of the bank would come out at the other side
        for k in range(0, n, 6):
            e = min(n, k + 6); idx = range(k, e + 1); ch = at(*P[(k + e) // 2]); ox, oz = np.floor(P[k] / 8) * 8
            def row(o, y, tone): return [V(P[i, 0] + O[i, 0] * o, y, P[i, 1] + O[i, 1] * o, (P[i, 0] - ox + P[i, 1] - oz) * 4, o * 5, dim(EARTH, tone * (1 + .07 * ruts[(i * 13) % 997])) if tone else dim(TURF, 1 + .07 * ruts[(i * 17) % 997]), .95) for i in idx]
            ch.mesh("dirt").grid(face_up([row(*b) for b in BANK[:3]]))
            if small: continue
            top = [(*BANK[2][:2], None), *BANK[3:]]; ch.mesh("grass").grid(face_up([row(*b) for b in top]))
        if small: m = P[:-1].mean(0); r = [V(*np.insert(P[i] + O[i] * 1.3, 1, 1.25), c=TURF, u=0, v=0) for i in range(n)]; at(*m).mesh("grass").add([V(m[0], 1.4, m[1], c=dim(TURF, 1.1)), *r], [[0, i + 1, (i + 1) % n + 1] if (r[(i + 1) % n][0] - m[0]) * (r[i][2] - m[1]) - (r[(i + 1) % n][2] - m[1]) * (r[i][0] - m[0]) < 0 else [0, (i + 1) % n + 1, i + 1] for i in range(n)])
        for k in range(3, n - 2, 7):
            q = P[k] + O[k] * 2.3
            if rng.random() < .5 and dist(*q) > WALL + 1.6 and abs(height(*(q + T[k] * 4)) - height(*(q - T[k] * 4))) < .8: board(*q, *T[k], 7, 1.5, 1.9)
bank(); print(islands, "banks")

# ---------------------------------------------------------------- floodlights on wooden masts
def pole(x, z, h, k):
    ch = at(x, z); m = ch.mesh("flat"); c0, c1 = (62, 46, 34), (112, 86, 62)
    for ax, az in ((.16, 0), (0, .16)): m.quad(V(x - ax, -.3, z - az, c=c0, lit=.3), V(x + ax, -.3, z + az, c=c0, lit=.3), V(x + ax, h, z + az, c=c1, lit=.3), V(x - ax, h, z - az, c=c1, lit=.3))
    tx, tz = -k[1] * 1.3, k[0] * 1.3; m.quad(*[V(*p, c=(255, 244, 222), lit=0) for p in ((x - tx, h - .4, z - tz), (x + tx, h - .4, z + tz), (x + tx, h + .7, z + tz), (x - tx, h + .7, z - tz))])
    ch.glows.append((x + k[0] * .3, h + .2, z + k[1] * .3, FLOOD, 5.0, 1)); light(x + k[0] * 8, 9, z + k[1] * 8, FLOOD, 1.7, 19)
poles = []
for L in S.values():
    n, _ = normals(L)
    for i in range(12, len(L) - 6, 10):
        for side in (1, -1):
            p = L[i] + n[i] * side * 18.6
            if dist(*p) < 18 or (-240 < p[0] < 20 and p[1] > 215) or any(np.hypot(*(p - q)) < 44 for q in poles): continue
            poles.append(p); pole(*p, 11.5, -n[i] * side)
print(len(poles), "floodlights")

# ---------------------------------------------------------------- the straight: a stand, the service park, the arch over the line
def box(x0, z0, x1, z1, h, mat, c, uv, top=(40, 42, 54), y0=-.2, lit=.5):
    ch = at((x0 + x1) / 2, (z0 + z1) / 2)
    for k, (p, q) in enumerate((((x0, z1), (x1, z1)), ((x1, z1), (x1, z0)), ((x1, z0), (x0, z0)), ((x0, z0), (x0, z1)))): wall(ch, mat, p, q, y0, h, (0, uv(np.hypot(q[0] - p[0], q[1] - p[1])), 0, (h - y0) * 4), dim(c, 1 if k % 2 == 0 else .8), lit, n=max(1, int(np.hypot(q[0] - p[0], q[1] - p[1]) / 16)))
    ch.mesh("flat").quad(*[V(x, h, z, c=top, lit=.4) for x, z in ((x0, z1), (x1, z1), (x1, z0), (x0, z0))]); blocks.append((x0, z0, x1, z1, h))
none = lambda L: 0
for k in range(4):
    x0, x1 = -226 + k * 50, -180 + k * 50; ch = at((x0 + x1) / 2, 246); y, z = 1.6, 236.5
    wall(ch, "crate", (x1, z), (x0, z), -.2, y, (0, 184, 0, 8), (190, 150, 110), .6, n=3)
    for t in range(3):                      # three tiers of people
        ch.mesh("stand").grid([[V(x, y, z, (x1 - x) * 4, 31, W3, .45) for x in np.linspace(x1, x0, 4)], [V(x, y + 2.3, z + 4.4, (x1 - x) * 4, 1, W3, .45) for x in np.linspace(x1, x0, 4)]]); y += 2.3; z += 4.4
    for s, a, b in ((x0, 236.5, z), (x1, z, 236.5)): ch.mesh("flat").quad(V(s, -.2, a, c=(92, 68, 50), lit=.4), V(s, -.2, b, c=(92, 68, 50), lit=.4), V(s, y if b > a else 1.6, b, c=(120, 92, 68), lit=.4), V(s, 1.6 if b > a else y, a, c=(120, 92, 68), lit=.4))
    ch.mesh("flat").quad(V(x1, 11.6, 238, c=(110, 58, 34), lit=.3), V(x0, 11.6, 238, c=(110, 58, 34), lit=.3), V(x0, 12.8, z + 1, c=(150, 84, 48), lit=.2), V(x1, 12.8, z + 1, c=(150, 84, 48), lit=.2))
    mat, v = ("rally", 0) if k in (1, 2) else SPON[k]; w = 6 if mat == "rally" else 15; wall(ch, mat, ((x0 + x1) / 2 + w, 237.9), ((x0 + x1) / 2 - w, 237.9), 11.4, 17.4 if mat == "rally" else 15.1, (.5, 63.5, v + .5, v + (31.5 if mat == "rally" else 15.5))); wall(ch, "flat", ((x0 + x1) / 2 - w, 238.1), ((x0 + x1) / 2 + w, 238.1), 11.4, 17.4 if mat == "rally" else 15.1, (0, 0, 0, 0), (52, 40, 32), 0)
    wall(ch, "flat", (x0, z), (x1, z), 0, 12.8, (0, 0, 0, 0), (96, 72, 54), .3, n=3); wall(ch, "flat", (x1, z - .1), (x0, z - .1), y - .1, 12.8, (0, 0, 0, 0), (84, 62, 46), .3, n=3); blocks.append((x0, 237, x1, z, 12))
    for x in (x0 + 11, x1 - 11): ch.glows.append((x, 11.2, 239, (255, 226, 178), 3, 0)); light(x, 7, 241, (255, 226, 178), 1.6, 12)
TENT = [(214, 92, 40), (60, 110, 170), (226, 190, 70), (70, 132, 82), (190, 60, 56)]
def tent(x, z, w, d, c):
    """an awning on four poles, a truck beside it"""
    ch = at(x, z); top, low = 4.4, 2.9; m = ch.mesh("flat")
    for s in (1, -1): m.quad(*[V(*p, c=dim(c, 1 if s > 0 else .72), lit=.35) for p in (((x - w / 2, low, z + d / 2), (x + w / 2, low, z + d / 2), (x + w / 2, top, z), (x - w / 2, top, z)) if s > 0 else ((x + w / 2, low, z - d / 2), (x - w / 2, low, z - d / 2), (x - w / 2, top, z), (x + w / 2, top, z)))])
    for s in (1, -1): m.add([V(x + s * w / 2, low, z + s * d / 2, c=dim(c, .85), lit=.35), V(x + s * w / 2, low, z - s * d / 2, c=dim(c, .85), lit=.35), V(x + s * w / 2, top, z, c=c, lit=.35)], [[0, 1, 2]])
    for a in (-1, 1):
        for b in (-1, 1): px, pz = x + a * w / 2, z + b * d / 2; m.quad(V(px - .06, -.2, pz, c=(150, 150, 156), lit=.4), V(px + .06, -.2, pz, c=(150, 150, 156), lit=.4), V(px + .06, low, pz, c=(180, 180, 186), lit=.4), V(px - .06, low, pz, c=(180, 180, 186), lit=.4))
    ch.glows.append((x, 2.9, z, WARM, 2.4, 0)); light(x, 2.4, z, WARM, 1.3, 8)
for k, x in enumerate(np.arange(-206, 30, 26.0)):         # on the inside of the straight, behind its bank
    c = TENT[k % 5]; tent(x, 186, 9, 7, c); box(x + 7, 183, x + 9.6, 190.5, 3.1, "flat", dim((236, 236, 240), 1), none, dim(c, 1.1)); box(x + 7.1, 190.5, x + 9.5, 192.6, 2.3, "flat", c, none, dim(c, .8)); box(x - 3, 184.4, x - 1, 187.4, .9, "flat", (70, 74, 88), none, (130, 134, 150))
ch = at(LINE_X, 215)                                      # the arch, blown up like a tire, with the park's name on it
for s in (1, -1):
    z = 215 + s * 9.4
    for a in ((-.8, .8), (.8, .8), (.8, -.8), (-.8, -.8)): pass
    k4 = [(-.8, .8), (.8, .8), (.8, -.8), (-.8, -.8)]
    for i in range(4):
        (a, b), (c, d) = k4[i], k4[(i + 1) % 4]; wall(ch, "flat", (LINE_X + a, z + b), (LINE_X + c, z + d), -.3, 6.4, (0, 0, 0, 0), (214, 100, 36) if i % 2 else (236, 124, 50), .5)
for i, (p, q) in enumerate((((LINE_X - .8, 205.6), (LINE_X - .8, 224.4)), ((LINE_X + .8, 224.4), (LINE_X + .8, 205.6)))):
    for a, b in ((0, .5), (.5, 1)): e, f = (np.array(p) + (np.array(q) - p) * v for v in (a, b)); wall(ch, "rally", e, f, 6.2, 10.9, (.5, 63.5, .5, 31.5))
ch.mesh("flat").quad(*[V(x, 10.9, z, c=(214, 100, 36), lit=.3) for x, z in ((LINE_X - .8, 224.4), (LINE_X + .8, 224.4), (LINE_X + .8, 205.6), (LINE_X - .8, 205.6))]); ch.mesh("flat").quad(*[V(x, 6.2, z, c=(120, 54, 24), lit=.6) for x, z in ((LINE_X - .8, 205.6), (LINE_X + .8, 205.6), (LINE_X + .8, 224.4), (LINE_X - .8, 224.4))])
for z in (208, 215, 222): ch.glows.append((LINE_X - 1.0, 5.9, z, WARM, 2.0, 0)); ch.glows.append((LINE_X + 1.0, 5.9, z, WARM, 2.0, 0))
light(LINE_X, 5, 215, FLOOD, 1.5, 14); ch.mesh("kerb").grid(face_up([[V(LINE_X + o, .04, z, (z - 208.5) * 16, v, W3, .9) for z in np.linspace(208.5, 221.5, 4)] for o, v in ((-.6, 33), (.6, 47))]))

# ---------------------------------------------------------------- people on the banks where the cars fly, logs, trees
def crowd(name, share, side):
    L = S[name]; n, t = normals(L); i = int(share * len(L)); p, f, r = L[i] + n[i] * side * (WALL + 4.6), -n[i] * side, t[i] * side; q = p + n[i] * side * 5
    if dist(*p) < WALL + 4 or dist(*q) < WALL + 6: return False
    a, b = p + r * 9, p - r * 9; ch = at(*p)
    if dist(*a) < WALL + 2.5 or dist(*b) < WALL + 2.5: return False
    c, d = a - f * 3.4, b - f * 3.4; g = [V(*np.insert(v, 1, y), u, w, W3, .6) for v, y, u, w in ((b, .9, 0, 31), (a, .9, 72, 31), (c, 3.4, 72, 1), (d, 3.4, 0, 1))]; e = (g[1][0] - g[0][0]) * -f[1] + (g[1][2] - g[0][2]) * f[0]
    ch.mesh("stand").quad(*(g if e < 0 else [g[1], g[0], g[3], g[2]]))
    for u, v, y0, y1 in ((c, d, -.4, 3.4), (d, c, -.4, 3.4)): wall(ch, "flat", u, v, y0, y1, (0, 0, 0, 0), (70, 54, 42), .4)
    for u in (a, b): ch.glows.append((u[0], 3.4, u[1], AMBER, 1.8, 0))
    blocks.append((min(a[0], b[0], c[0], d[0]), min(a[1], b[1], c[1], d[1]), max(a[0], b[0], c[0], d[0]), max(a[1], b[1], c[1], d[1]), 3)); return True
print(sum(crowd(n, s + o, side) for n, s, *_ in JUMPS for o in (.0, .09) for side in (1, -1)), "crowds")
taken = np.zeros((int((Z1 - Z0) / 2), int((X1 - X0) / 2)), bool)
for a, b, c, d, h in blocks: taken[max(0, int((b - Z0) / 2) - 1):int((d - Z0) / 2) + 2, max(0, int((a - X0) / 2) - 1):int((c - X0) / 2) + 2] = True
def free(x, z): return not taken[int((z - Z0) / 2), int((x - X0) / 2)]
def logs(x, z, t):
    m = at(x, z).mesh("flat", True); r = np.array([-t[1], t[0]])
    for o, y in ((-.8, .5), (.05, .5), (.85, .5), (-.38, 1.25), (.42, 1.25), (0, 2.0)):
        p = np.array([x, z]) + r * o; a, b = p - t * 3.2, p + t * 3.2; c = dim((150, 104, 66), rng.uniform(.8, 1.1))
        for s, k in ((1, 1), (-1, .7)): e, f = (a, b) if s > 0 else (b, a); w = r * .4 * -s; m.quad(V(*np.insert(e + w, 1, y - .3), c=dim(c, .7 * k), lit=.6), V(*np.insert(f + w, 1, y - .3), c=dim(c, .7 * k), lit=.6), V(*np.insert(f, 1, y + .4), c=c, lit=.6), V(*np.insert(e, 1, y + .4), c=c, lit=.6)) 
    taken[int((z - Z0) / 2) - 1:int((z - Z0) / 2) + 3, int((x - X0) / 2) - 1:int((x - X0) / 2) + 3] = True
k = 0
for name, L in S.items():
    n, t = normals(L)
    for i in range(20, len(L) - 20, 70):
        side = 1 if rng.random() < .5 else -1; p = L[i] + n[i] * side * 22.5
        if dist(*p) > 21 and free(*p): logs(*p, t[i]); k += 1
print(k, "piles of logs")
def tree(x, z, s, pine):
    m = at(x, z).mesh("pine" if pine else "tree"); h, w = (10.5 * s, 2.7 * s) if pine else (7.6 * s, 2.3 * s); c = dim((170, 190, 190) if pine else (165, 165, 140), rng.uniform(.85, 1.1))
    for ax, az in ((w, 0), (0, w)): m.quad(V(x - ax, -.3, z - az, 0, 63, c, .8), V(x + ax, -.3, z + az, 32, 63, c, .8), V(x + ax, h, z + az, 32, 0, c, .5), V(x - ax, h, z - az, 0, 0, c, .5))
n = 0
while n < 400:
    x, z = rng.uniform(X0 + 6, X1 - 6), rng.uniform(Z0 + 6, Z1 - 6); d = dist(x, z)
    if d < WALL + 6.5 or not free(x, z) or (-240 < x < 40 and z > 225 and z < 256) or rng.random() > (1 if d < 34 else .35): continue
    tree(x, z, rng.uniform(.9, 1.7), rng.random() < .82); n += 1
sky = Chunk("skirt"); c = (16, 24, 24)
for a, b, e, f in ((-1400, -1400, 1400, Z0), (-1400, Z1, 1400, 1400), (-1400, Z0, X0, Z1), (X1, Z0, 1400, Z1)): sky.mesh("flat").quad(*[V(x, -.15, z, c=c, lit=0) for x, z in ((a, f), (e, f), (e, b), (a, b))])

# ================================================================ pack it
if __name__ == "__main__":
    chunks = [squares[k] for k in sorted(squares)] + [sky]
    for a, b, c, d in world.holes(chunks, lambda x, z: dist(x, z) < WALL + 3, X0, Z0, X1, Z1, ("skirt",)): at((a + c) / 2, (b + d) / 2).mesh("dirt").grid([[V(x, -.14, z, (x - a) * 4, (z - b) * 4, dim(DIRT, .8)) for x in (a, c)] for z in (d, b)])
    chunks = [c for c in chunks if c.m]; GS = 2.0; GW, GH = int((X1 - X0) / GS), int((Z1 - Z0) / GS); gx, gz = np.meshgrid(X0 + (np.arange(GW) + .5) * GS, Z0 + (np.arange(GH) + .5) * GS); D = dist(gx, gz)
    HM = np.zeros((GH, GW), np.float32); CM = np.full((GH, GW), -1, np.int32); ids = {c.name: k for k, c in enumerate(chunks)}
    for a, b, c, d, h in blocks: HM[int((b - Z0) / GS):int((d - Z0) / GS), int((a - X0) / GS):int((c - X0) / GS)] = h
    for j in range(GH):
        for i in range(GW): CM[j, i] = ids.get("t%d_%d" % (int((gx[j, i] - X0) // CS), int((gz[j, i] - Z0) // CS)), -1)
    world.HC = HC
    world.write(world.World(chunks=chunks, lights=lights, HM=HM, OPEN=D < WALL, CM=CM, raised=np.where(D > HW + .8, 2, 0).astype(np.uint8), x0=X0, z0=Z0, height=height, always=("skirt",), ambient=(44, 46, 70.0), wall=lambda x, z: WALL - dist(x, z)), ROOT + "/assets/data/rally.bin")

    W, H = int((X1 - X0) / 3) + 1, int((Z1 - Z0) / 3) + 1; W += -W % 8; K = 4; im = Image.new("L", (W * K, H * K)); d = ImageDraw.Draw(im); T = lambda L: [((x - X0) / 3 * K, (z - Z0) / 3 * K) for x, z in L]; w = 5
    for L in S.values(): d.line(T(L), fill=255, width=w * K, joint="curve"); [d.ellipse([a - w * K / 2, b - w * K / 2, a + w * K / 2, b + w * K / 2], fill=255) for a, b in (T(L)[0], T(L)[-1])]
    a = np.array(im.resize((W, H), Image.BOX)); Image.fromarray(np.dstack([np.full_like(a, 235), a]), "LA").save(ROOT + "/assets/gfx/rallymap.ia8.png")
    with open(ROOT + "/src/rally_line.h", "w") as f:
        f.write("/* made by tools/gen_rally.py: the centre line of each section of the rally park, a point every 4 m or so, in 1/16 m */\n#define RALLY_LINE_X %.1ff\n#define RALLY_LINE_Z 215.0f\n#define RALLY_HALF %.1ff\nenum { " % (LINE_X, HW) + ", ".join("RS_" + n.upper() for n in NAMES) + ", RALLY_SECTIONS };\n"); start = [0]; pts = []
        for L in S.values(): n = int(round(len(L) / 4)); pts += [L[int(round(i))] for i in np.linspace(0, len(L) - 1, n + 1)]; start.append(len(pts))
        f.write("static const short RALLY_FROM[] = { " + ", ".join(map(str, start)) + " };\nstatic const short RALLY_LINE[][2] = {\n")
        for k in range(0, len(pts), 12): f.write("    " + " ".join("{ %d, %d }," % (round(p[0] * 16), round(p[1] * 16)) for p in pts[k:k + 12]) + "\n")
        f.write("};\n")
    print({n: len(L) for n, L in S.items()})
