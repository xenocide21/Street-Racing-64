#!/usr/bin/env python3
"""Builds the hillside from the road map in hill_plan.py (tools/world.py packs it). Writes assets/data/hills.bin,
assets/gfx/hillmap.ia8.png and src/hill_line.h, the centre line of every road. Metres; x is east, z is south, y is up."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
from hill_plan import X0, X1, Z0, Z1, W, M, N, NODE, ROADS, NAMES, PADS, HIDES, PAD_W, PAD_D, VERGE, edge, room, height, coast, smooth
import world

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(1105)
W3 = (255, 255, 255); LAMP, WARM = (255, 190, 112), (255, 170, 84)

# ---------------------------------------------------------------- building; world.py lifts everything onto the hill afterwards
class Chunk:
    def __init__(self, name): self.name = name; self.m = {}; self.glows = []
    def mesh(self, mat, detail=False): return self.m.setdefault((mat, detail), Mesh())
CS = 56.0; squares = {}; lights = []; blocks = []
def at(x, z): k = (int((np.clip(x, X0, X1 - 1) - X0) // CS), int((np.clip(z, Z0, Z1 - 1) - Z0) // CS)); return squares.setdefault(k, Chunk("h%d_%d" % k))
def V(x, y, z, u=0, v=0, c=(200, 200, 200), lit=1.0): return [float(x), float(y), float(z), u, v, (*c, 255), (0, 1, 0), lit]
def A(x, y, z, *r, **k): return V(x, y - float(height(x, z)), z, *r, **k)                       # at a height above the sea instead of above the ground
def face_up(rows):
    a, b, c = rows[0][0], rows[0][1], rows[1][0]; n = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]); return rows if n > 0 else rows[::-1]
ALWAYS, NEAR, FAR_, MID = 0, 1, 2, 3                         # which meshes a chunk shows: those near by, from afar the simpler ground instead of the exact one
def light(x, y, z, c, p, r): lights.append((x, y, z, *c, p, r))
def normals(L): t = np.gradient(L, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; return np.stack([t[:, 1], -t[:, 0]], 1), t       # to the left of the way it runs
def village(x, z): x, z = np.asarray(x, float), np.asarray(z, float); return ((x + 130) / 235) ** 2 + ((z - 140) / 150) ** 2 < 1      # paved, with houses shoulder to shoulder
used = np.zeros((int((Z1 - Z0) / 2), int((X1 - X0) / 2)), bool)                            # 2 m squares that something stands on
def cells(q): return np.clip(((q[:, 1] - Z0) / 2).astype(int), 0, used.shape[0] - 1), np.clip(((q[:, 0] - X0) / 2).astype(int), 0, used.shape[1] - 1)

# ---------------------------------------------------------------- roads
def others(n, x, z):
    """metres to the nearest edge of a road that was laid before this one"""
    e = np.full(np.shape(x), 60.0)
    for m in NAMES[:NAMES.index(n)]: L = ROADS[m]["line"][::3]; e = np.minimum(e, np.hypot(np.asarray(x)[..., None] - L[:, 0], np.asarray(z)[..., None] - L[:, 1]).min(-1) - ROADS[m]["hw"])
    return e
def lay(name, L, hw):
    n, t = normals(L); h = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); k = np.abs(np.convolve(np.gradient(h), np.ones(9) / 9, "same")); stops = [0]; e = len(L) - 1
    while stops[-1] < e: s = stops[-1]; stops.append(min(e, s + (2 if k[min(e, s + 2)] > .05 else 3 if k[min(e, s + 3)] > .025 else 4 if k[min(e, s + 4)] > .01 else 6)))
    if len(stops) > 2 and stops[-1] - stops[-2] < 2: del stops[-2]
    wide = np.linspace(hw, -hw, 5 if hw > 5 else 4); X = L[:, None, 0] + n[:, None, 0] * wide; Z = L[:, None, 1] + n[:, None, 1] * wide; under = others(name, X, Z)
    s = 0
    while s < len(stops) - 1:                              # in pieces of a few rows, each in the square it is mostly in
        e = min(s + 7, len(stops) - 1); idx = stops[s:e + 1]; m = L[idx[len(idx) // 2]]; ch = at(*m); ox, oz = np.floor(m / 6.4) * 6.4           # 32 texels are 6.4 m, laid out from the map's corner so roads match where they meet
        keep = [k for k in idx if under[k].max() > -.3]
        if keep:
            a, b = max(0, idx.index(keep[0]) - 1), min(len(idx) - 1, idx.index(keep[-1]) + 1); rows = [[V(X[i, q], -.05 if under[i, q] < -.3 else 0, Z[i, q], (X[i, q] - ox) * 5, (Z[i, q] - oz) * 5, (188, 190, 200)) for q in range(len(wide))] for i in idx[a:b + 1]]
            if len(rows) > 1: ch.mesh("asph", MID).grid(face_up(rows))
        lines = [(hw - .45, .16, (225, 225, 220)), (-hw + .45, .16, (225, 225, 220))] * (hw > N) + [(.16, .09, (255, 190, 70)), (-.16, .09, (255, 190, 70))] * (hw == W) + [(0, .09, (225, 225, 220))] * (hw == M)
        for o, half, c in lines:                           # painted lines stop where another road joins
            run = []
            for i in [*idx, None]:
                p = None if i is None else L[i] + n[i] * o; ok = p is not None and sum(np.hypot(*(ROADS[m]["line"][::2] - p).T).min() < ROADS[m]["hw"] + (.6 if abs(o) > 1 else 1.5) for m in NAMES if m != name) == 0
                if ok: run.append(i)
                if (not ok or i == idx[-1]) and run:
                    if len(run) > 1 and not (o == 0 and (s // 7) % 2): ch.mesh("kerb", NEAR if o == 0 or half < .1 else MID).grid(face_up([[V(L[i, 0] + n[i, 0] * q, .02, L[i, 1] + n[i, 1] * q, (i - run[0]) * 4, v, c, .9) for i in run] for q, v in ((o + half, 19), (o - half, 29))]))
                    run = []
        s = e
for name, R in ROADS.items(): lay(name, R["line"], R["hw"])
def pad(p):
    t = np.radians(p["h"]); r = np.array([np.cos(t), -np.sin(t)]); f = np.array([np.sin(t), np.cos(t)]); return lambda a, b: np.array([p["x"], p["z"]]) + r * a + f * b        # along the road, and towards it
for p in PADS:
    q = pad(p); ch = at(p["x"], p["z"]); rows = [[q(a, b) for a in np.linspace(-PAD_W, PAD_W, 7)] for b in np.linspace(PAD_D + 1.2, -PAD_D - .6, 5)]
    if p["name"] == "rally": ch.mesh("dirt", MID).grid(face_up([[V(x, -.03, z, (x - p["x"]) * 4, (z - p["z"]) * 4, (196, 146, 100)) for x, z in r] for r in rows])); continue
    ch.mesh("asph", MID).grid(face_up([[V(x, -.03, z, (x - p["x"]) * 5, (z - p["z"]) * 5, (170, 172, 184)) for x, z in r] for r in rows]))

for p in HIDES:                             # a track into the trees, with a lantern at its mouth
    q = pad(p); w, d = p["w"], p["d"]
    for lo, hi in ((d + 1.2, 0), (0, -d - .6)):
        ch = at(*q(0, (lo + hi) / 2)); ch.mesh("dirt", MID).grid(face_up([[V(x, -.03, z, (x - p["x"]) * 4, (z - p["z"]) * 4, (150, 122, 92)) for x, z in [q(a, b) for a in np.linspace(-w, w, 5)]] for b in np.linspace(lo, hi, 5)]))
    p["mark"] = q(0, -d + 6.2); x, z = p["mark"]; light(x, 3, z, (130, 220, 190), 1.0, 9); x, z = q(w + .4, d - 2.5); light(x, 2.4, z, LAMP, 1.3, 8); at(x, z).glows.append((x, 2.6, z, LAMP, 1.6, 0)); m = at(x, z).mesh("flat", NEAR)
    for ax, az in ((.12, 0), (0, .12)): m.quad(V(x - ax, -.3, z - az, c=(70, 54, 40)), V(x + ax, -.3, z + az, c=(70, 54, 40)), V(x + ax, 2.5, z + az, c=(120, 92, 60)), V(x - ax, 2.5, z - az, c=(120, 92, 60)))

# ---------------------------------------------------------------- the land, cut out where the roads are
def clipped(poly, f):
    """the part of a polygon where f > 0"""
    out = []
    for (p, a), (q, b) in zip(zip(poly, f), zip(poly[1:] + poly[:1], f[1:] + f[:1])):
        if a > 0: out.append(p)
        if (a > 0) != (b > 0): t = a / (a - b); out.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
    return out
C = 8.0; EDGE = -.7; QUAY = -472.0          # here the land ends under the bridge, in a wall
def shade(x, z):
    e = 6.0; gx, gz = float(height(x + e, z) - height(x - e, z)) / 12, float(height(x, z + e) - height(x, z - e)) / 12; k = np.clip(1 - gx * .35 - gz * .5, .6, 1.35)      # the moon stands in the north-west
    patch = .5 + .5 * np.sin(x * .045 + 2 * np.sin(z * .021)) * np.sin(z * .052 + 1.3); c = np.array([64, 104, 62]) * (1 - patch) + np.array([88, 108, 56]) * patch; steep = smooth(.35, .7, np.hypot(gx, gz)); return tuple(int(v) for v in np.clip((c * (1 - steep) + np.array([104, 96, 88]) * steep) * k, 0, 255))
def land_mesh():
    nx, nz = int((X1 - X0) / C), int((Z1 - Z0) / C); gx, gz = X0 + np.arange(nx + 1) * C, Z0 + np.arange(nz + 1) * C; D = edge(*np.meshgrid(gx, gz)) - EDGE; sea = gx[None] < coast(gz)[:, None] - 6; full = np.ones((nz, nx), bool)
    def g(x, z, ox, oz, mat): return V(x, -.10, z, (x - ox) * (8 if mat == "walk" else 4), (z - oz) * (8 if mat == "walk" else 4), (176, 170, 164) if mat == "walk" else shade(x, z))
    pieces = {}
    def poly_add(ch, mat, poly, ox, oz): pieces.setdefault((int((poly[0][0] - X0) // 28), int((poly[0][1] - Z0) // 28), mat, ch.name, ox, oz), []).append((ch, poly))
    def flush():
        """neighbours share their corners, up to what one load of vertices takes"""
        for (_, _, mat, _, ox, oz), todo in pieces.items():
            vs, ids, strips = [], {}, []
            for ch, poly in todo + [(todo[0][0], None)]:
                new = 0 if poly is None else sum((round(x, 2), round(z, 2)) not in ids for x, z in poly)
                if strips and (poly is None or len(vs) + new > 56): ch.mesh(mat, MID).add(vs, strips); vs, ids, strips = [], {}, []
                if poly is None: break
                m = len(poly); order = [0]; lo, hi = 1, m - 1
                while lo <= hi:
                    order.append(lo); lo += 1
                    if lo <= hi: order.append(hi); hi -= 1
                P, Q, E = (poly[order[k]] for k in range(3))
                if (Q[1] - P[1]) * (E[0] - P[0]) - (Q[0] - P[0]) * (E[1] - P[1]) < 0: poly = poly[::-1]
                strip = []
                for o in order:
                    x, z = poly[o]; k = (round(x, 2), round(z, 2))
                    if k not in ids: ids[k] = len(vs); vs.append(g(x, z, ox, oz, mat))
                    strip.append(ids[k])
                strips.append(strip)
    for j in range(nz):
        for i in range(nx):
            if sea[j, i] and sea[j, i + 1] and sea[j + 1, i] and sea[j + 1, i + 1]: full[j, i] = False; continue
            f = [D[j, i], D[j, i + 1], D[j + 1, i + 1], D[j + 1, i]]; near = min(f) < 5; cx, cz = gx[i] + 4, gz[j] + 4
            if gx[i] < QUAY and abs(cz - 150) < 18: full[j, i] = False; continue                     # the bridge: water below
            if not near: continue
            full[j, i] = False; ch = at(cx, cz); ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32; mat = "walk" if village(cx, cz) and room(cx, cz) > -3 else "grass"
            q = [(gx[i], gz[j]), (gx[i] + C, gz[j]), (gx[i] + C, gz[j] + C), (gx[i], gz[j] + C)]; probe = edge(gx[i] + np.array([2, 4, 6, 4, 4]), gz[j] + np.array([4, 2, 4, 6, 4])) - EDGE
            if min(f) > 0 and probe.min() > 0: poly_add(ch, mat, q, ox, oz); continue
            if max(f) <= 0 and probe.max() <= 0: continue
            for a in range(2):                              # every 4 m, as the game knows the ground, where the road's edge runs
                for b in range(2):
                    x, z = gx[i] + 4 * a, gz[j] + 4 * b; q = [(x, z), (x + 4, z), (x + 4, z + 4), (x, z + 4)]; poly = clipped(q, [float(edge(*c)) - EDGE for c in q])
                    if len(poly) >= 3: poly_add(ch, mat, poly, ox, oz)
    flush(); n = int(CS / C)
    for cj in range(0, nz, n):
        for ci in range(0, nx, n):
            ch = at(X0 + ci * C + 1, Z0 + cj * C + 1)
            for j in range(cj, min(cj + n, nz)):
                i = ci
                while i < min(ci + n, nx):
                    if not full[j, i]: i += 1; continue
                    e = i
                    while e < min(ci + n, nx) and full[j, e]: e += 1
                    k = j
                    while k < min(cj + n, nz) and full[k, i:e].all(): full[k, i:e] = False; k += 1
                    ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32; ch.mesh("grass", MID).grid([[g(gx[a], gz[b], ox, oz, "grass") for a in range(i, e + 1)] for b in range(k, j - 1, -1)]); i = e
land_mesh()

# ---------------------------------------------------------------- the same from afar: the roads as plain strips, the land in a coarse grid that stays below them
for name, R in ROADS.items():
    L, hw = R["line"], R["hw"]; n, _ = normals(L); idx = list(range(0, len(L) - 1, 4)) + [len(L) - 1]
    for s in range(0, len(idx) - 1, 4):
        q = idx[s:s + 5]; ch = at(*L[q[len(q) // 2]]); ch.mesh("asph", FAR_).grid(face_up([[V(*np.insert(L[i] + n[i] * w, 1, .05), w * 5, i * 5, (188, 190, 200)) for w in (hw, -hw)] for i in q]))
def far_land(step=14.0):
    gx, gz = np.arange(X0, X1 + 1, step), np.arange(Z0, Z1 + 1, step); GX, GZ = np.meshgrid(gx, gz); H = height(GX, GZ); low = H.copy()
    for a in np.linspace(-step, step, 7):                # as low as the road comes near the point
        for b in np.linspace(-step, step, 7): low = np.minimum(low, np.where(edge(GX + a, GZ + b) < 2, height(GX + a, GZ + b) - .5, H))
    k = int(CS / step); sea = GX < coast(GZ) - 6
    for j in range(0, len(gz) - 1, k):
        for i in range(0, len(gx) - 1, k):
            J, I = np.arange(j, min(j + k, len(gz) - 1) + 1), np.arange(i, min(i + k, len(gx) - 1) + 1)
            if len(J) < 2 or len(I) < 2 or sea[np.ix_(J, I)].all(): continue
            m = (gx[I].mean(), gz[J].mean()); town = bool(village(*m)); ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32
            at(*m).mesh("walk" if town else "grass", FAR_).grid([[V(gx[a], low[b, a] - H[b, a] - .3, gz[b], (gx[a] - ox) * 4, (gz[b] - oz) * 4, (150, 146, 140) if town else shade(gx[a], gz[b])) for a in I] for b in J[::-1]])
far_land()

# ---------------------------------------------------------------- walls: stone in the village and up the lanes, crash barrier along the wide roads
def contour(step=4.0):
    """the lines where there is no more room, with the road on their left"""
    gx, gz = np.arange(X0, X1 + 1, step), np.arange(Z0, Z1 + 1, step); D = -room(*np.meshgrid(gx, gz)); D[D == 0] = 1e-3; nxt = {}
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
        a = next(iter(set(nxt) - set(nxt.values())), None); a = a if a else next(iter(nxt)); L = [a]
        while L[-1] in nxt: L.append(nxt.pop(L[-1]))
        loops.append(np.array(L))
    return loops
def wall(ch, mat, p, q, y0, y1, uv, c=W3, lit=0.0, detail=False, n=1, f=V):
    u0, u1, vt, vb = uv; g = lambda t, y, v: f(p[0] + (q[0] - p[0]) * t, y, p[1] + (q[1] - p[1]) * t, u0 + (u1 - u0) * t, v, c=c, lit=lit); ts = np.linspace(0, 1, n + 1); ch.mesh(mat, detail).grid([[g(t, y0, vb) for t in ts], [g(t, y1, vt) for t in ts]])
WP = np.concatenate([R["line"][::3] for R in ROADS.values() if R["hw"] == W]); nwall = 0
for L in contour():
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))])
    if s[-1] < 10: continue
    n = max(3, int(round(s[-1] / 5.0))); u = np.linspace(0, s[-1], n + 1); P = np.stack([np.interp(u, s, L[:, 0]), np.interp(u, s, L[:, 1])], 1); d = P[1] - P[0]; m = (P[0] + P[1]) / 2; nwall += 1
    if room(m[0] + d[1] * .3, m[1] - d[0] * .3) < room(m[0] - d[1] * .3, m[1] + d[0] * .3): P = P[::-1]
    fast = [np.hypot(*(WP - p).T).min() < 14 and not village(*p) for p in P]
    k = 0
    while k < n:
        e = k + 1
        while e < min(n, k + 7) and fast[e] == fast[k]: e += 1
        q = P[k:e + 1]; ch = at(*q[len(q) // 2])
        if fast[k]: ch.mesh("barrier", MID).grid([[V(x, y, z, i * 40, v, (225, 225, 230), .85) for i, (x, z) in enumerate(q)] for y, v in ((-.3, 31), (1.05, 1))])
        else: ch.mesh("stone", MID).grid([[V(x, y, z, i * 40, v, (220, 214, 210), .9) for i, (x, z) in enumerate(q)] for y, v in ((-.4, 38), (.95, 0))])
        k = e
print(nwall, "walls")

# ---------------------------------------------------------------- houses
ROOFS = [(150, 72, 58), (128, 66, 60), (88, 92, 112), (112, 84, 74), (76, 84, 100)]; WASH = [(255, 246, 232), (255, 228, 206), (232, 240, 250), (246, 226, 196), (226, 236, 222)]
def solid(q, h, x0=0): used[cells(q)] = True; blocks.append((q, h))
def inside(mid, r, f, hx, hz, step=1.0): return np.array([mid + r * a + f * b for a in np.arange(-hx, hx + .1, step) for b in np.arange(-hz, hz + .1, step)])
def house(mid, f, w, deep, h, wash, roof, front="cottage", detail=False, sign=None):
    """f: the way it faces. Its floor lies level at the highest corner, with stone below that"""
    r = np.array([f[1], -f[0]]); c = [mid - r * w / 2 + f * deep / 2, mid + r * w / 2 + f * deep / 2, mid + r * w / 2 - f * deep / 2, mid - r * w / 2 - f * deep / 2]      # front left, as seen from the road
    g = height(*np.array(c).T); lo, hi = float(g.min()) - .6, float(g.max()); ch = at(*mid); u = float(rng.integers(0, 2)) * 32
    for k in range(4):
        p, q = c[k], c[(k + 1) % 4]; L = np.hypot(*(q - p)); mat, uv = (sign, (0, 64, 0, 31.5)) if sign and k == 0 else (front, (u, u + round(L / 4) * 32, 64 - h * 8, 64))
        base = hi - lo > .9; light_ = 0 if sign and k == 0 else .5 if k == 0 else .62; wall(ch, mat, p, q, hi, hi + h, uv, wash, light_, MID if base else ALWAYS, f=A)
        if base:                                           # from afar the front reaches down in place of the stone
            wall(ch, "stone", p, q, lo, hi, (0, L * 8, 7, 7 + (hi - lo) * 8), (190, 184, 180), .8, MID, f=A); wall(ch, mat, p, q, lo, hi + h, uv, wash, light_, FAR_, f=A)
    e, y = .5, hi + h; peak = min(4.6, deep * .42)                     # the ridge runs along the road, or across it for narrow houses
    if w >= deep: a0, a1, b = c[0] - (c[1] - c[0]) / np.hypot(*(c[1] - c[0])) * e, c[1] + (c[1] - c[0]) / np.hypot(*(c[1] - c[0])) * e, c[3] - c[0]
    else: a0, a1, b = c[1] - (c[2] - c[1]) / np.hypot(*(c[2] - c[1])) * e, c[2] + (c[2] - c[1]) / np.hypot(*(c[2] - c[1])) * e, c[0] - c[1]
    L = np.hypot(*(a1 - a0)); bn = b / np.hypot(*b); peak = min(4.6, np.hypot(*b) * .42); m0, m1 = a0 + b / 2, a1 + b / 2
    for p, q, s, k in ((a0, a1, -1, 1.0), (a1 + b, a0 + b, 1, .74)):       # two slopes, with eaves
        p, q = p + bn * s * e, q + bn * s * e; t0, t1 = (m0, m1) if s < 0 else (m1, m0); cc = tuple(int(v * k) for v in roof)
        ch.mesh("tiles").quad(A(*np.insert(p, 1, y - .3), 0, 40, c=cc, lit=.35), A(*np.insert(q, 1, y - .3), L * 8, 40, c=cc, lit=.35), A(*np.insert(t1, 1, y + peak), L * 8, 0, c=cc, lit=.2), A(*np.insert(t0, 1, y + peak), 0, 0, c=cc, lit=.2))
    for p, q, m in ((a1 - (a1 - a0) / L * e, a1 - (a1 - a0) / L * e + b, m1), (a0 + (a1 - a0) / L * e + b, a0 + (a1 - a0) / L * e, m0)):     # gables
        m = m + (p + q - 2 * m) / 2; ch.mesh("flat").add([A(*np.insert(p, 1, y), c=wash, lit=.62), A(*np.insert(q, 1, y), c=wash, lit=.62), A(*np.insert(m, 1, y + peak - .15), c=tuple(int(v * .8) for v in wash), lit=.62)], [[0, 1, 2]])
    solid(inside(mid, r, f, w / 2, deep / 2), h + peak * .5 + hi - float(g.min())); return hi
def fits(q, gap): return (q[:, 0] > X0 + 4).all() and (abs(q[:, 1]) < 396).all() and not used[cells(q)].any() and (room(q[:, 0], q[:, 1]) < -gap).all() and (q[:, 0] > coast(q[:, 1]) + 26).all()
def gate(p):
    """the way into the rally park: a timber arch with its name, and a dirt track that goes off into the trees behind it"""
    q = pad(p); ch = at(p["x"], p["z"]); m = ch.mesh("flat"); b = -PAD_D + .6; g = float(height(*q(0, b))); wood, dark = (134, 94, 62), (96, 66, 44)
    def beam(a0, a1, b0, b1, y0, y1, c):
        k = [q(a0, b1), q(a1, b1), q(a1, b0), q(a0, b0)]
        for i in range(4): u, v = k[i], k[(i + 1) % 4]; cc = c if i % 2 == 0 else tuple(int(w * .75) for w in c); m.quad(A(u[0], y0, u[1], c=cc, lit=.6), A(v[0], y0, v[1], c=cc, lit=.6), A(v[0], y1, v[1], c=cc, lit=.4), A(u[0], y1, u[1], c=cc, lit=.4))
        m.quad(*[A(u[0], y1, u[1], c=c, lit=.4) for u in k])
    for s in (-1, 1): beam(s * 7 - .45, s * 7 + .45, b - .45, b + .45, g - 1, g + 8.6, wood); beam(s * 9.8 - .3, s * 9.8 + .3, b - .3, b + .3, g - 1, g + 3.2, dark)
    beam(-8.6, 8.6, b - .3, b + .3, g + 7.7, g + 8.5, dark)
    for s, o in ((1, .5), (-1, -.5)):
        u, v = q(-6 * s, b + o), q(6 * s, b + o); ch.mesh("rally").quad(A(u[0], g + 3.9 + .4, u[1], .5, 31.5, c=(255, 255, 255), lit=0), A(v[0], g + 3.9 + .4, v[1], 63.5, 31.5, c=(255, 255, 255), lit=0), A(v[0], g + 9.9, v[1], 63.5, .5, c=(255, 255, 255), lit=0), A(u[0], g + 9.9, u[1], .5, .5, c=(255, 255, 255), lit=0))
    r = np.array([q(0, b - d) for d in range(0, 21, 4)]); side = q(1, 0) - q(0, 0); w = np.linspace(3.6, 1.6, len(r))
    ch.mesh("dirt", MID).grid(face_up([[A(*np.insert(r[i] + side * o * w[i], 1, float(height(*(r[i] + side * o * w[i]))) + .06), (r[i] @ side + o * w[i] - p["x"]) * 4, i * 16, c=tuple(int(v * (1 - i * .1)) for v in (196, 146, 100)), lit=.7) for o in (-1, 0, 1)] for i in range(len(r))]))
    for a in (-5.6, 0, 5.6): x, z = q(a, b + .9); ch.glows.append((x, g + 4.1, z, (255, 196, 120), 2.6, 0))
    for a in (-7, 7): x, z = q(a, b + 2.5); light(x, g + 3, z, (255, 206, 140), 1.6, 11)
    for a in (-7, 7): solid(inside(q(a, b), q(1, 0) - q(0, 0), q(0, 1) - q(0, 0), .8, .8), 8)
    solid(inside(q(0, -PAD_D - 9), q(1, 0) - q(0, 0), q(0, 1) - q(0, 0), 6, 9), 0)
SHOP_H = 8.0
for p in PADS:                              # the shops, at the back of their forecourts
    if p["name"] == "rally": p["mark"] = pad(p)(0, 1.5); gate(p); continue
    q = pad(p); t = np.radians(p["h"]); f = np.array([np.sin(t), np.cos(t)]); mid = q(0, -PAD_D - 6.2); wash = {"barn": (190, 90, 70), "vista": (214, 200, 190), "owl": (150, 150, 196)}.get(p["name"], (206, 198, 190)); y = house(mid, f, 16, 11, SHOP_H, wash, ROOFS[len(p["name"]) % 5], front="conc", sign=p["name"])
    ch = at(p["x"], p["z"]); p["mark"] = q(0, 1.5)
    for a in (-6, 0, 6): x, z = q(a, -PAD_D + 1.5); light(x, 2.6, z, (255, 236, 205), 1.5, 9)
    for a in (-7.6, 7.6): x, z = q(a, -PAD_D - .4); ch.glows.append((x, 5.2, z, (255, 226, 180), 3.0, 0))
    solid(inside(np.array([p["x"], p["z"]]), np.array([f[1], -f[0]]), f, PAD_W, PAD_D, 1.0), 0)
marks = {"PLAZA": NODE["PLAZA"][:2]}
# landmarks: the chapel and its spire, a mill, and the mast with red lights on the summit
def spot(x, z, r, reach=60):
    for d in np.arange(0, reach, 3):
        for a in np.arange(0, 360, 20):
            m = np.array([x + d * np.cos(np.radians(a)), z + d * np.sin(np.radians(a))]); q = inside(m, np.array([1.0, 0]), np.array([0, 1.0]), r, r)
            if fits(q, 1.0): return m
    assert 0, "no room for a landmark"
def tower(ch, m, w, y0, y1, mat, c, uv=4, top=1.0, lit=.5):
    k = [np.array(o) for o in ((-1, 1), (1, 1), (1, -1), (-1, -1))]
    for i in range(4):
        p, q = m + k[i] * w, m + k[(i + 1) % 4] * w; p1, q1 = m + k[i] * w * top, m + k[(i + 1) % 4] * w * top
        ch.mesh(mat).quad(A(p[0], y0, p[1], 0, (y1 - y0) * uv, c=c, lit=lit), A(q[0], y0, q[1], w * 2 * uv, (y1 - y0) * uv, c=c, lit=lit), A(q1[0], y1, q1[1], w * 2 * uv, 0, c=c, lit=lit * .6), A(p1[0], y1, p1[1], 0, 0, c=c, lit=lit * .6))
m = spot(-160, 78, 9); g = float(height(*m)); f = np.array([0, -1.0]) if m[1] > 52 else np.array([0, 1.0]); y = house(m, f, 10, 16, 8, (250, 246, 240), (70, 78, 98), front="conc"); t = m + f * 10.4; ch = at(*m); g = float(height(*t)) - 1
tower(ch, t, 2.4, g, y + 15, "conc", (244, 238, 230)); tower(ch, t, 2.9, y + 15, y + 27, "tiles", (84, 92, 116), top=.02, lit=.3); solid(inside(t, np.array([1.0, 0]), np.array([0, 1.0]), 2.4, 2.4), 24); ch.glows.append((*[t[0], y + 28 - float(height(*t)), t[1]], (255, 236, 200), 4, 0))
for o in ((2.6, 0), (-2.6, 0), (0, 2.6), (0, -2.6)): ch.glows.append((t[0] + o[0], y + 12 - float(height(*t)), t[1] + o[1], WARM, 3.4, 0))
m = spot(-52, 286, 6); g = float(height(*m)) - 1; ch = at(*m); tower(ch, m, 4.2, g, g + 14, "stone", (232, 226, 220), uv=8, top=.72, lit=.7); tower(ch, m, 3.5, g + 14, g + 18, "tiles", (120, 60, 52), top=.05, lit=.3); solid(inside(m, np.array([1.0, 0]), np.array([0, 1.0]), 4, 4), 16)
R = np.hypot(*(ROADS["mill_w"]["line"] - m).T).argmin(); d = ROADS["mill_w"]["line"][R] - m; d /= np.hypot(*d); s = np.array([d[1], -d[0]]); hub = m + d * 4.2
for a in (.4, 1.97, 3.54, 5.11):            # its sails
    o, w = np.array([np.cos(a), np.sin(a)]), np.array([-np.sin(a), np.cos(a)]) * 1.1; q = [(o * 1.0 - w, 0), (o * 1.0 + w, 0), (o * 10 + w, 1), (o * 10 - w, 1)]; ch.mesh("flat").quad(*[A(hub[0] + s[0] * v[0], g + 14 + v[1], hub[1] + s[1] * v[0], c=(226, 218, 200) if k else (150, 130, 110), lit=.35) for v, k in q])
m = spot(436, -262, 4); g = float(height(*m)) - 1; ch = at(*m); tower(ch, m, 1.4, g, g + 46, "flat", (170, 60, 56), top=.25, lit=.25); solid(inside(m, np.array([1.0, 0]), np.array([0, 1.0]), 1.4, 1.4), 40)
for y in (16, 31, 46.5): ch.glows.append((m[0], y, m[1], (255, 40, 40), 5, 2))

count = 0; doors = []
def street(name, side, gap, chance, lo=0.0, hi=1.0):
    """houses along one side of a road"""
    global count
    R = ROADS[name]; L = R["line"]; n, t = normals(L); i = int(lo * len(L)) + 5
    while i < hi * len(L) - 5:
        w = float([8, 8, 12, 16][rng.integers(4)]); deep = float([8, 8, 10][rng.integers(3)]); k = min(int(i + w / 2), len(L) - 1); f = -n[k] * side; r = np.array([f[1], -f[0]])
        if rng.random() > chance: i += 9; continue
        for back in (.8, 2.4, 5):
            mid = L[k] - f * (R["hw"] + VERGE[R["hw"]] + back + deep / 2); q = inside(mid, r, f, w / 2 + .5, deep / 2 + .5)
            if fits(q, .5):
                h = 8.0 if rng.random() < .78 else 5.0; house(mid, f, w, deep, h, WASH[rng.integers(5)], ROOFS[rng.integers(5)]); count += 1; d = L[k] - f * (R["hw"] + VERGE[R["hw"]] - .2); doors.append((*d, *f)); light(d[0], 2.2, d[1], WARM, .8, 6); i += int(w + gap + rng.integers(0, 3)); break
        else: i += 3
for name, c in dict(high_w=.8, high_m=1, high_e=1, chapel=.95, steps=1, lantern=.95, plaza_n=1, well_w=.95, well_n=1, mill_w=.9, mill_n=.9, well_s=.6, terrace=.45, vale_w=.55, mill_s=.6, stack=.22, vale_e=.3, snake_a=.25, shore_s=.25, shore_n=.2, north_w=.2, north_e=.25, goat=.25, ridge=.15, woods_w=.12, woods_e=.10).items():
    for side in (1, -1): street(name, side, 1.0 if c > .7 else 5.0, c)
print(count, "houses")

# ---------------------------------------------------------------- lamps, lanterns over the lanes, reflectors in the bends
def lamp(x, z, dx, dz, h, arm, c, power, rad):
    ch = at(x, z); m = ch.mesh("flat", True); c0, c1 = (54, 52, 60), (110, 100, 92)
    for ax, az in ((.08, 0), (0, .08)): m.quad(V(x - ax, -.3, z - az, c=c0, lit=.3), V(x + ax, -.3, z + az, c=c0, lit=.3), V(x + ax, h, z + az, c=c1, lit=.3), V(x - ax, h, z - az, c=c1, lit=.3))
    if arm: px, pz = -dz * .14, dx * .14; m.quad(V(x - px, h, z - pz, c=c1, lit=.3), V(x + px, h, z + pz, c=c1, lit=.3), V(x + dx * arm + px, h + .3, z + dz * arm + pz, c=c1, lit=.3), V(x + dx * arm - px, h + .3, z + dz * arm - pz, c=c1, lit=.3))
    ch.glows.append((x + dx * arm, h + .1, z + dz * arm, c, 2.6 if arm else 2.2, 1)); light(x + dx * (arm + 1.5), h, z + dz * (arm + 1.5), c, power, rad)
lamps = []
for name, R in ROADS.items():
    L, hw = R["line"], R["hw"]; n, _ = normals(L); wide = hw == W; side = 1
    for i in range(14, len(L) - 8, 36 if wide else 26):
        side = -side; town = bool(village(*L[i])); step = 1
        if not town and not wide and (i // 26) % 2: continue            # darker up the hill
        for s in (side, -side):
            p = L[i] + n[i] * s * (hw + VERGE[hw] - .5)
            if room(*p) < .15 or edge(*p) < .8 or any(np.hypot(*(p - q)) < 17 for q in lamps): continue
            lamps.append(p); f = -n[i] * s; lamp(*p, *f, 7.4 if wide else 4.3, 2.6 if wide else 0, LAMP if wide else WARM, 1.7 if wide else 1.55, 11 if wide else 9); break
print(len(lamps), "lamps"); strings = 0
for name in ("lantern", "steps", "chapel", "mill_n", "plaza_n", "well_n", "high_e", "high_m"):       # strings of lanterns from wall to wall
    R = ROADS[name]; L = R["line"]; n, _ = normals(L); COL = [(255, 150, 70), (255, 90, 80), (255, 210, 110)]
    for i in range(12, len(L) - 10, 22 if R["hw"] == N else 40):
        a, b = (L[i] + n[i] * s * (R["hw"] + VERGE[R["hw"]]) for s in (1, -1))
        if min(room(*(a * 1.0 + (b - a) * .02)), .3) < -.5 or edge(*a) < R["hw"] * 0 + 1 or edge(*b) < 1: continue
        ch = at(*L[i]); q = [a + (b - a) * k / 5 for k in range(6)]; y = [6.2 - 1.3 * (1 - (2 * k / 5 - 1) ** 2) for k in range(6)]; m = ch.mesh("flat", True); strings += 1
        for k in range(5): m.quad(*[V(p[0], h, p[1], c=(70, 60, 60), lit=.2) for p, h in ((q[k], y[k] - .04), (q[k + 1], y[k + 1] - .04), (q[k + 1], y[k + 1] + .04), (q[k], y[k] + .04))])
        for k in range(1, 5): ch.glows.append((q[k][0], y[k] - .25, q[k][1], COL[(k + strings) % 3], 1.5, 0))
        light(*(lambda p: (p[0], 4.6, p[1]))((a + b) / 2), (255, 160, 90), .8, 7)
        for p, s in ((a, 1), (b, -1)):
            for ax, az in ((.06, 0), (0, .06)): m.quad(V(p[0] - ax, 0, p[1] - az, c=(60, 52, 50), lit=.3), V(p[0] + ax, 0, p[1] + az, c=(60, 52, 50), lit=.3), V(p[0] + ax, 6.25, p[1] + az, c=(80, 70, 64), lit=.3), V(p[0] - ax, 6.25, p[1] - az, c=(80, 70, 64), lit=.3))
print(strings, "strings of lanterns")

# ---------------------------------------------------------------- the bridge, the sea and what lies around
RED, DARK = (236, 84, 62), (150, 44, 44); BZ, DECK = 150.0, 9.0; far = Chunk("far"); ends = np.arange(-840, X0 + 1, 40.0); half = W + VERGE[W]
F = lambda x, y, z, u=0, v=0, c=W3, lit=0: V(x, y, z, u, v, c, lit)       # this chunk is not lifted
far.mesh("asph").grid([[F(x, DECK, z, z * 5, 0, (120, 122, 134)) for z in np.linspace(BZ - half, BZ + half, 3)] for x in ends[::-1]][::-1] and face_up([[F(x, DECK, z, (z - BZ) * 5, k * 200, (120, 122, 134)) for z in np.linspace(BZ - half, BZ + half, 3)] for k, x in enumerate(ends)]))
for s, zz in ((1, BZ + half), (-1, BZ - half)):
    for xs, ch, f, y in ((ends, far, F, lambda x: DECK), (np.arange(X0, -445, 14.0), None, A, lambda x: DECK)):
        for k in range(len(xs) - 1):
            c = ch or at(xs[k] + 2, zz); p, q = (xs[k], zz), (xs[k + 1], zz)
            for a, b in ((p, q), (q, p)):
                wall(c, "flat", a, b, DECK - 2.6, DECK + (.9 if f is F else 0), (0, 0, 0, 0), DARK, 0 if f is F else .5, f=f)
                if f is A: wall(c, "barrier", a, b, DECK, DECK + 1.05, ((xs[k] + 560) * 8 % 32, (xs[k] + 560) * 8 % 32 + 112, 1, 31), (235, 235, 235), 1.0, f=f)
for s in (1, -1):                           # the floor beside the lanes, out to the walls
    for x in np.arange(X0, -447, 14.0):
        at(x + 2, BZ + s * 9).mesh("asph", MID).grid(face_up([[V(q, -.02, BZ + s * o, (q - x) * 5, o * 5, (120, 122, 134)) for q in (x, x + 14)] for o in (W - .1, half + .05)]))
for a, b in ((BZ - 18, BZ - half), (BZ + half, BZ + 18)): wall(at(QUAY + 2, a), "stone", (QUAY + 2, a), (QUAY + 2, b), -9.5, 1.0, (0, 40, 0, 84), (190, 186, 190), .6, n=2)
for x in np.arange(-508, -455, 17.0):
    for s in (1, -1):
        if (int(x + 508) // 17 + (s > 0)) % 2: lamp(x, BZ + s * (half - .4), 0, -s, 6.5, 2.0, (255, 190, 120), 1.6, 11)
def leg(x, zz, w, y0, y1, c): 
    for dx, dz in ((1, 0), (0, 1)): far.mesh("flat").quad(F(x - w * dx, y0, zz - w * dz, c=DARK), F(x + w * dx, y0, zz + w * dz, c=DARK), F(x + w * dx, y1, zz + w * dz, c=c), F(x - w * dx, y1, zz - w * dz, c=c))
for tx in (-584.0, -800.0):
    for s in (1, -1): zz = BZ + s * (half + 1.4); leg(tx, zz, 1.4, -3, DECK + 44, RED); far.glows.append((tx, DECK + 45, zz, (255, 60, 50), 3.4, 2))
    for y in (DECK + 9, DECK + 24, DECK + 40):
        for a, b in ((BZ - half, BZ + half), (BZ + half, BZ - half)): wall(far, "flat", (tx, a), (tx, b), y, y + 2.4, (0, 0, 0, 0), RED, 0)
def cable(x): t = abs(x + 692) / 108; return DECK + 7 + 36 * t * t if t <= 1 else max(DECK + 1.2, DECK + 43 - (abs(x + 692) - 108) * .46)
for s in (1, -1):
    zz = BZ + s * (half + .5); xs = np.arange(-840, -487, 12.0)
    for a, b in zip(xs, xs[1:]):
        for p, q in ((a, b), (b, a)): far.mesh("flat").quad(F(p, cable(p) - .2, zz, c=(230, 120, 90)), F(q, cable(q) - .2, zz, c=(230, 120, 90)), F(q, cable(q) + .2, zz, c=(230, 120, 90)), F(p, cable(p) + .2, zz, c=(230, 120, 90)))
        far.glows.append((a, cable(a) + .4, zz, (255, 226, 190), 1.7, 0))
        if a > -800: far.mesh("flat").quad(F(a - .07, DECK, zz, c=(170, 96, 80)), F(a + .07, DECK, zz, c=(170, 96, 80)), F(a + .07, cable(a), zz, c=(170, 96, 80)), F(a - .07, cable(a), zz, c=(170, 96, 80)))
# the water reaches the shore; beyond the map's other sides dark hills fall away
S = (12, 20, 38); far.mesh("flat").grid(face_up([[F(x, 0, z, c=tuple(int(v * k) for v in S)) for x in (-1500, -900, X0, -470)] for z, k in ((-1300, .8), (-400, 1), (0, 1.1), (400, 1), (1300, .8))]))
G = (14, 22, 24)
for a, b, e, f, y in ((-470, -1300, 1500, Z0, 4), (-470, Z1, 1500, 1300, 2), (X1, Z0, 1500, Z1, 6)): far.mesh("flat").quad(*[F(x, y, z, c=G) for x, z in ((a, f), (e, f), (e, b), (a, b))])

# ---------------------------------------------------------------- trees
n = 0; tries = 0
while n < 1150 and tries < 60000:
    tries += 1; x, z = rng.uniform(X0 + 90, X1 - 4), rng.uniform(Z0 + 4, Z1 - 4); d = -float(room(x, z))
    if d < 1.8 or x < coast(z) + 16: continue
    wood = z > 285 and x > -230 or x > 300 or z < -200 or (x > 60 and z < 60 and d > 5); town = bool(village(x, z))
    if rng.random() > (1 if wood else .12 if town else .35) * (1 if d < 26 else .45): continue
    q = np.array([[x + a, z + b] for a in (-1.6, 0, 1.6) for b in (-1.6, 0, 1.6)])
    if used[cells(q)].any(): continue
    pine = not town and rng.random() < (.8 if wood else .4); s = rng.uniform(.8, 1.5) * (1.25 if pine and wood else 1); h, w = (10.5 * s, 2.7 * s) if pine else (7.4 * s, 2.1 * s); c = tuple(int(v * rng.uniform(.85, 1.1)) for v in ((170, 190, 190) if pine else (165, 175, 160)))
    m = at(x, z).mesh("pine" if pine else "tree", d > 15 and n % 3 > 0 or n % 5 == 0)
    for ax, az in ((w, 0), (0, w)): m.quad(V(x - ax, -.4, z - az, 0, 63, c, .8), V(x + ax, -.4, z + az, 32, 63, c, .8), V(x + ax, h, z + az, 32, 0, c, .5), V(x - ax, h, z - az, 0, 0, c, .5))
    used[cells(q[4:5])] = True; n += 1
print(n, "trees")

# ================================================================ pack it
if __name__ == "__main__":
    chunks = [squares[k] for k in sorted(squares)] + [far]; chunks = [c for c in chunks if c.m]; GS = 2.0; GW, GH = int((X1 - X0) / GS), int((Z1 - Z0) / GS); gx, gz = np.meshgrid(X0 + (np.arange(GW) + .5) * GS, Z0 + (np.arange(GH) + .5) * GS); D, RM = edge(gx, gz), room(gx, gz)
    HM = np.zeros((GH, GW), np.float32); CM = np.full((GH, GW), -1, np.int32); ids = {c.name: k for k, c in enumerate(chunks)}
    for q, h in blocks: HM[cells(q)] = np.maximum(HM[cells(q)], h)
    for j in range(GH):
        for i in range(GW): CM[j, i] = ids.get("h%d_%d" % (int((gx[j, i] - X0) // CS), int((gz[j, i] - Z0) // CS)), -1)
    world.HC = 4.0
    world.write(world.World(chunks=chunks, lights=lights, HM=HM, OPEN=RM > 0, CM=CM, raised=np.where((D > .8) & ~village(gx, gz) & ~((gx < -447) & (abs(gz - 150) < 13)), 2, 0).astype(np.uint8), x0=X0, z0=Z0, height=height, always=("far",), ambient=(38, 42, 74.0), wall=room), ROOT + "/assets/data/hills.bin")

    Wm, Hm = int((X1 - X0) / 3) // 8 * 8 + 8, int((Z1 - Z0) / 3) + 1; K = 4; im = Image.new("L", (Wm * K, Hm * K)); d = ImageDraw.Draw(im); T = lambda L: [((x - X0) / 3 * K, (z - Z0) / 3 * K) for x, z in L]
    for R in ROADS.values():
        w = {W: 5.4, M: 4.2, N: 3.0}[R["hw"]] * K; q = T(R["line"]); d.line(q, fill=255, width=int(w), joint="curve"); [d.ellipse([a - w / 2, b - w / 2, a + w / 2, b + w / 2], fill=255) for a, b in (q[0], q[-1])]
    a = np.array(im.resize((Wm, Hm), Image.BOX)); Image.fromarray(np.dstack([np.full_like(a, 235), a]), "LA").save(ROOT + "/assets/gfx/hillmap.ia8.png")
    nodes = list(NODE)
    with open(ROOT + "/src/hill_names.h", "w") as f: f.write("/* made by tools/gen_hills.py: the hillside's roads and junctions */\nenum { " + ", ".join("HS_" + n.upper() for n in NAMES) + ", HILL_SECTIONS };\nenum { " + ", ".join("HN_" + n for n in nodes) + ", HILL_NODES };\n")
    with open(ROOT + "/src/hill_hides.h", "w") as f: f.write("/* made by tools/gen_hills.py: where one can hide on the hillside */\n#define HILL_HIDES " + ", ".join("{ %.1ff, %.1ff, 0 }" % tuple(p["mark"]) for p in HIDES) + "\n")
    with open(ROOT + "/src/hill_line.h", "w") as f:
        w = lambda s: f.write(s + "\n"); w("/* made by tools/gen_hills.py: the centre line of each road, a point every 4 m or so, in 1/16 m */")
        start = [0]; pts = []
        for R in ROADS.values(): L = R["line"]; k = int(round(len(L) / 4)); pts += [L[int(round(i))] for i in np.linspace(0, len(L) - 1, k + 1)]; start.append(len(pts))
        w("static const net_road_t HILL_ROAD[] = { " + ", ".join("{ %d, %d, 0, %.1ff }" % (nodes.index(R["a"]), nodes.index(R["b"]), R["hw"]) for R in ROADS.values()) + " };")
        w("static const struct { float x, z, h; } HILL_PAD[] = { " + ", ".join("{ %.1ff, %.1ff, %.3ff }" % (*p["mark"], np.radians(p["h"])) for p in PADS) + " };       /* " + ", ".join(p["name"] for p in PADS) + " */")
        w("static const short HILL_FROM[] = { " + ", ".join(map(str, start)) + " };\nstatic const short HILL_LINE[][2] = {")
        for k in range(0, len(pts), 12): w("    " + " ".join("{ %d, %d }," % (round(p[0] * 16), round(p[1] * 16)) for p in pts[k:k + 12]))
        w("};")
