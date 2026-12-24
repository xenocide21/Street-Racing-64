#!/usr/bin/env python3
"""Builds the highway from the road map in highway_plan.py (tools/world.py packs it). Writes assets/data/highway.bin,
assets/gfx/hwaymap.ia8.png, src/highway_names.h and src/highway_line.h. Metres; x is east, z is south, y is up."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
from roads import smooth
from highway_plan import *
import world

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
rng = np.random.default_rng(6464)
W3 = (255, 255, 255); SODIUM, WHITE, BLUE = (255, 184, 104), (214, 226, 255), (90, 130, 255)
ALWAYS, NEAR, FAR_, MID = 0, 1, 2, 3        # which meshes a chunk shows, see gen_hills.py

# ---------------------------------------------------------------- building; world.py lifts everything onto the ground afterwards
class Chunk:
    def __init__(self, name): self.name = name; self.m = {}; self.glows = []
    def mesh(self, mat, detail=ALWAYS): return self.m.setdefault((mat, detail), Mesh())
CS = 80.0; squares = {}; plains = {}; lights = []; blocks = []
def at(x, z): k = (int((np.clip(x, X0, X1 - 1) - X0) // CS), int((np.clip(z, Z0, Z1 - 1) - Z0) // CS)); return squares.setdefault(k, Chunk("w%d_%d" % k))
def wide(x, z): k = (int((np.clip(x, X0, X1 - 1) - X0) // 240), int((np.clip(z, Z0, Z1 - 1) - Z0) // 240)); return plains.setdefault(k, Chunk("p%d_%d" % k))       # the coarse land
def V(x, y, z, u=0, v=0, c=(200, 200, 200), lit=1.0): return [float(x), float(y), float(z), u, v, (*c, 255), (0, 1, 0), lit]
def A(x, y, z, *r, **k): return V(x, y - float(height(x, z)), z, *r, **k)                       # at a height above the sea instead of above the ground
def face_up(rows):
    a, b, c = rows[0][0], rows[0][1], rows[1][0]; n = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]); return rows if n > 0 else rows[::-1]
def light(x, y, z, c, p, r): lights.append((x, y, z, *c, p, r))
def wall(ch, mat, p, q, y0, y1, uv, c=W3, lit=0.0, detail=ALWAYS, n=1, f=V):
    """upright; p is its left end as seen from the front"""
    u0, u1, vt, vb = uv; g = lambda t, y, v: f(p[0] + (q[0] - p[0]) * t, y, p[1] + (q[1] - p[1]) * t, u0 + (u1 - u0) * t, v, c=c, lit=lit); ts = np.linspace(0, 1, n + 1); ch.mesh(mat, detail).grid([[g(t, y0, vb) for t in ts], [g(t, y1, vt) for t in ts]])
used = np.zeros((int((Z1 - Z0) / 2), int((X1 - X0) / 2)), bool)                            # 2 m squares that something stands on
def cells(q): return np.clip(((q[:, 1] - Z0) / 2).astype(int), 0, used.shape[0] - 1), np.clip(((q[:, 0] - X0) / 2).astype(int), 0, used.shape[1] - 1)
def inside(mid, r, f, hx, hz, step=1.0): return np.array([mid + r * a + f * b for a in np.arange(-hx, hx + .1, step) for b in np.arange(-hz, hz + .1, step)])
def solid(q, h): used[cells(q)] = True; blocks.append((q, h))
def fits(q, gap): return (abs(q[:, 0]) < X1 - 6).all() and (q[:, 1] > Z0 + 6).all() and (q[:, 1] < Z1 - 6).all() and not used[cells(q)].any() and (room(q[:, 0], q[:, 1]) < -gap).all() and (q[:, 1] < shore(q[:, 0]) - 10).all()
def sea(x, z): return z > shore(x) + 8
def ringat(s): return (s % LEN)
def in_junction(s, more=0):
    s = s % LEN; return any(min(abs(s - SPOT[n]), LEN - abs(s - SPOT[n])) < REACH + 26 + more for n in ORDER)
def tunnel(s): return TUNNEL[0] <= s % LEN <= TUNNEL[1]

# ---------------------------------------------------------------- roads
def tiles(L, straight=16, bend=8):
    t = tangents(L); h = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); k = np.abs(np.convolve(np.gradient(h), np.ones(9) / 9, "same")); stops = [0]; e = len(L) - 1
    while stops[-1] < e: s = stops[-1]; stops.append(min(e, s + (4 if k[s:s + 8].max() > .02 else bend if k[s:s + 16].max() > .0022 else straight)))
    if len(stops) > 2 and stops[-1] - stops[-2] < 3: del stops[-2]
    return stops
MAINS = [n for n, R in ROADS.items() if R["hw"] == HALF]; SIDE = [n for n in ROADS if n not in MAINS]
def lay(name):
    R = ROADS[name]; L, hw = R["line"], R["hw"]; t = tangents(L); n = np.stack([t[:, 1], -t[:, 0]], 1); main = name in MAINS; stops = tiles(L, *((16, 8) if main else (12, 6))); s = 0
    if name.endswith("_over"): keep = [(0, int(len(L) / 2 - DECK_V) + 1), (int(len(L) / 2 + DECK_V), len(L) - 1)]
    else: keep = [(0, len(L) - 1)]
    for lo, hi in keep:
        run = sorted({lo, hi, *(k for k in stops if lo < k < hi)})
        for s in range(0, len(run) - 1, 4):
            idx = run[s:s + 5]; ch = at(*L[idx[len(idx) // 2]]); u0 = idx[0] // 12 * 12
            if main: ch.mesh("hway").grid(face_up([[V(*np.insert(L[i] + n[i] * w * hw, 1, 0), w * 64, (i - u0) * 32 / 12, (196, 198, 208)) for w in (1, .5, 0, -.5, -1)] for i in idx]))
            else:                                          # the ramps lie a little lower where they leave the lanes
                low = [-.05 if min(edge_main(*(L[i] + n[i] * q * hw)) for q in (-1, 0, 1)) < .3 else 0 for i in idx]; o = np.floor(L[idx[0]] / 6.4) * 6.4
                ch.mesh("asph").grid(face_up([[V(*np.insert(L[i] + n[i] * w, 1, y), (L[i] + n[i] * w - o)[0] * 5, (L[i] + n[i] * w - o)[1] * 5, (188, 190, 200)) for w in (hw, 0, -hw)] for i, y in zip(idx, low)]))
                for w in (hw - .4, .4 - hw):               # painted edges, once it is on its own
                    part = [i for i in idx if edge_main(*(L[i] + n[i] * w)) > .5 and i > lo + (0 if lo else 9) * (R["hw"] == RAMP)]
                    if len(part) > 1: ch.mesh("kerb", NEAR).grid(face_up([[V(*np.insert(L[i] + n[i] * q, 1, .02), (i - part[0]) * 4, v, (225, 225, 220), .9) for i in part] for q, v in ((w + .1, 19), (w - .1, 29))]))
MP = np.concatenate([ROADS[n]["line"][::3] for n in MAINS])
def edge_main(x, z): return float(np.hypot(MP[:, 0] - x, MP[:, 1] - z).min()) - HALF
for name in ROADS: lay(name)

# ---------------------------------------------------------------- land: strips along the ring, a cut-out sheet at the junctions, a coarse sheet everywhere else
def clipped(poly, f):
    """the part of a polygon where f > 0"""
    out = []
    for (p, a), (q, b) in zip(zip(poly, f), zip(poly[1:] + poly[:1], f[1:] + f[:1])):
        if a > 0: out.append(p)
        if (a > 0) != (b > 0): t = a / (a - b); out.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t))
    return out
def shade(x, z):
    e = 8.0; gx, gz = float(height(x + e, z) - height(x - e, z)) / 16, float(height(x, z + e) - height(x, z - e)) / 16; k = np.clip(1 - gx * .5 - gz * .7, .6, 1.4)
    patch = .5 + .5 * np.sin(x * .031 + 2 * np.sin(z * .017)) * np.sin(z * .039 + 1.3); c = np.array([58, 92, 58]) * (1 - patch) + np.array([88, 100, 54]) * patch; return tuple(int(v) for v in np.clip(c * k, 0, 255))
def strip(rows_s, vs, mat="grass", uv=4, detail=ALWAYS, y=-.08, col=None):
    """a sheet along the ring: at these places along it, from here to there across it"""
    for a in range(0, len(rows_s) - 1, 5):
        S = rows_s[a:a + 6]; p = ring(S[len(S) // 2], (vs[0] + vs[-1]) / 2); ch = at(*p); s0 = S[0]
        ch.mesh(mat, detail).grid(face_up([[V(*np.insert(ring(s, v), 1, y), (v - vs[0]) * uv % 4096, (s - s0) * uv, col or shade(*ring(s, v))) for v in vs] for s in S]))
free = [s for s in range(0, LEN) if not in_junction(s)]; RUNS = []          # stretches away from the junctions
for s in free:
    if RUNS and s == RUNS[-1][1] + 1: RUNS[-1][1] = s
    else: RUNS.append([s, s])
if RUNS[0][0] == 0 and RUNS[-1][1] == LEN - 1: RUNS[-1][1] = RUNS.pop(0)[1] + LEN
EDGE_V = OFF + HALF; WALL_V = EDGE_V + SHOULDER
for a, b in RUNS:
    S = list(range(a, b, 16)) + [b]; S = S[:-2] + S[-1:] if S[-1] - S[-2] < 6 else S
    for sgn in (1, -1):
        dry = [s for s in S]; part = []
        for s in S + [None]:
            wet = s is None or sea(*ring(s, sgn * 40)) or sea(*ring(s, sgn * 66))
            if not wet and not tunnel(s): part.append(s)
            elif part:
                if len(part) > 1:
                    strip(part, [sgn * v for v in (EDGE_V - .5, WALL_V + 1, 34, 48, 68)], detail=MID)
                    far = part[::2] + ([part[-1]] if len(part) % 2 == 0 else []); strip(far, [sgn * v for v in (EDGE_V - .5, 38, 68)], detail=FAR_, y=-.2)
                part = []
        part = []
        for s in S + [None]:                               # over the water: a kerb of concrete, and the wall down to the sea
            wet = s is not None and (sea(*ring(s, sgn * 40)) or sea(*ring(s, sgn * 66)))
            if wet or (part and s is not None and s - part[-1] <= 16 and len(part) and part[-1] is not None and wet): part.append(s)
            elif part:
                if s is not None: part.append(s)
                part.insert(0, max(a, part[0] - 16)) if part[0] - 16 >= a else None
                strip(part, [sgn * EDGE_V - sgn * .5, sgn * (WALL_V + .7)], "walk", 8, col=(170, 168, 166))
                for k in range(0, len(part) - 1, 5):
                    q = part[k:k + 6]; ch = at(*ring(q[len(q) // 2], sgn * WALL_V)); rows = [[(A if y is None else V)(*np.insert(ring(i, sgn * (WALL_V + .7)), 1, -2.0 if y is None else y), (i - q[0]) * 4, vv, c=c, lit=.6) for i in (q if sgn > 0 else q[::-1])] for y, vv, c in ((None, 62, (90, 92, 100)), (.2, 46, (170, 170, 176)))]
                    ch.mesh("conc").grid(rows)
                part = []
S = list(range(0, LEN, 16))
S[-1] = LEN if LEN - S[-1] < 8 else S[-1]; S += [LEN] if S[-1] != LEN else []
strip(S, [-(MED + .5), 0, MED + .5], detail=MID); strip(S[::2] + ([S[-1]] if len(S) % 2 == 0 else []), [-(MED + .5), MED + .5], detail=FAR_, y=-.15)                       # between the carriageways
SHEET = 8.0
def land_sheets():
    gx, gz = X0 + np.arange(int((X1 - X0) / SHEET) + 1) * SHEET, Z0 + np.arange(int((Z1 - Z0) / SHEET) + 1) * SHEET; GX, GZ = np.meshgrid(gx, gz); K, VV = across(GX, GZ); D = edge(GX, GZ) + .5; zone = np.array([in_junction(s, -12) for s in range(LEN)])
    near = zone[K] & (abs(VV) < 128); wet = sea(GX, GZ); med = abs(VV) < MED; pieces = {}
    def put(ch, poly, o): pieces.setdefault((int((poly[0][0] - X0) // 40), int((poly[0][1] - Z0) // 40), ch.name, *o), []).append((ch, poly))
    done = np.zeros((len(gz) - 1, len(gx) - 1), bool); full = done.copy()
    for j in range(len(gz) - 1):
        for i in range(len(gx) - 1):
            c = np.s_[j:j + 2, i:i + 2]
            if not near[c].all() or wet[c].all(): continue
            done[j, i] = True; d = D[c]; o = (np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32)
            if d.min() > 6: full[j, i] = True; continue
            if med[c].any() and abs(VV[c]).max() < 13: continue
            x, z = gx[i], gz[j]; ch = at(x + 4, z + 4); q = [(x, z), (x + 8, z), (x + 8, z + 8), (x, z + 8)]; probe = edge(x + np.array([2, 4, 6, 4, 4]), z + np.array([4, 2, 4, 6, 4])) + .5
            if d.min() > 0 and probe.min() > 0: put(ch, q, o); continue
            if d.max() <= 0 and probe.max() <= 0: continue
            straight = abs(probe[-1] - d.mean()) < .25 and (d > 0).sum() in (1, 2, 3)
            for a in range(1 if straight else 2):
                for b in range(1 if straight else 2):
                    w = 8 if straight else 4; xx, zz = x + w * a, z + w * b; q = [(xx, zz), (xx + w, zz), (xx + w, zz + w), (xx, zz + w)]; p = clipped(q, [float(edge(*c)) + .5 for c in q])
                    if len(p) >= 3 and abs(across(*np.mean(p, 0))[1]) > MED + 2: put(ch, p, o)
    for (_, _, _, ox, oz), todo in pieces.items():
        vs, ids, strips = [], {}, []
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
    for j in range(0, full.shape[0]):                      # plain squares, joined into larger sheets
        for i in range(full.shape[1]):
            if not full[j, i]: continue
            e = i
            while e < full.shape[1] and full[j, e] and e - i < 6 and (e // 10 == i // 10): e += 1
            k = j
            while k < full.shape[0] and k - j < 6 and full[k, i:e].all() and k // 10 == j // 10: full[k, i:e] = False; k += 1
            ox, oz = np.floor(gx[i] / 32) * 32, np.floor(gz[j] / 32) * 32; at(gx[i] + 1, gz[j] + 1).mesh("grass", MID).grid([[V(gx[a], -.08, gz[b], (gx[a] - ox) * 4, (gz[b] - oz) * 4, shade(gx[a], gz[b])) for a in range(i, e + 1)] for b in range(k, j - 1, -1)])
    # the rest: every 40 m, sunk a little where the finer land lies over it
    n = 5; fx, fz = gx[::n], gz[::n]; FX, FZ = np.meshgrid(fx, fz); fk, fv = across(FX, FZ); H = height(FX, FZ); low = H.copy()
    for a in np.linspace(-40, 40, 9):
        for b in np.linspace(-40, 40, 9): X, Z = np.clip(FX + a, X0, X1), np.clip(FZ + b, Z0, Z1); low = np.where((abs(across(X, Z)[1]) < 72) | (edge(X, Z) < 12), np.minimum(low, height(X, Z) - 1.6), low)
    for j in range(len(fz) - 1):
        for i in range(len(fx) - 1):
            c = np.s_[j:j + 2, i:i + 2]
            if sea(FX[c], FZ[c]).all(): continue
            if (abs(fv[c]) < 60).all() and not zone[fk[c]].any(): continue
            whole = done[j * n:j * n + n, i * n:i * n + n].all()
            if abs(fv[c]).min() > 360: continue               # nobody can see that far
            (at(fx[i] + 20, fz[j] + 20).mesh("grass", FAR_) if whole else wide(fx[i] + 1, fz[j] + 1).mesh("grass")).grid([[V(fx[a], low[b, a] - H[b, a] - .2, fz[b], (fx[a] - fx[i]) * 2, (fz[b] - fz[j]) * 2, shade(fx[a], fz[b])) for a in (i, i + 1)] for b in (j + 1, j)])
land_sheets()

# ---------------------------------------------------------------- barriers, where the room ends
def barriers():
    todo = []
    for name, R in ROADS.items():
        L, hw = R["line"], R["hw"]; t = tangents(L); n = np.stack([t[:, 1], -t[:, 0]], 1)
        for sgn in (1, -1): todo.append((name, L + n * sgn * (hw + SHOULDER), sgn))
    for name, R in ROADS.items():                          # round the ends of the roads: across the head of each overpass, where the ramps turn off
        if name.endswith("_gate"): continue
        for L in (R["line"], R["line"][::-1]):
            t = L[-1] - L[-4]; t = t / np.hypot(*t); r = R["hw"] + SHOULDER; q = np.linspace(0, np.pi, int(np.pi * r) + 1)[:, None]; todo.append((name + "_end", L[-1] + r * (np.array([t[1], -t[0]]) * np.cos(q) + t * np.sin(q)), 1))
    for name, Q, sgn in todo:
        ok = room(Q[:, 0], Q[:, 1]) < .12; name, cap = name.replace("_end", ""), name.endswith("_end")
        if name.endswith("_over") and not cap: ok &= abs(np.arange(len(Q)) - (len(Q) - 1) / 2) >= DECK_V
        ok[1:-1] |= ok[:-2] & ok[2:]; edges = np.flatnonzero(np.diff(np.concatenate([[0], ok.astype(int), [0]]))); stops = tiles(Q)
        for a, b in zip(edges[::2], edges[1::2] - 1):
            if b - a < (1 if cap else 3): continue
            run = sorted({a, b, *(k for k in stops if a + 2 < k < b - 2)})
            for k in range(0, len(run) - 1, 4):
                q = run[k:k + 5]; mid = Q[q[len(q) // 2]]; side = ROADS[name]["hw"] != HALF; rows = [[V(*np.insert(Q[i], 1, y), (i - q[0]) * 8, v, (225, 225, 230), .85) for i in (q if sgn > 0 else q[::-1])] for y, v in ((-.3, 31), (1.05, 1))]
                at(*mid).mesh("barrier").grid(rows)
    for n in ORDER:                                        # across the end of each road that leaves the highway
        for tag in ("_I", "_O", "_GATE"): pass
barriers()

# ---------------------------------------------------------------- the bridges over the highway
for d in DECKS:
    a, b, h, w = d["a"], d["b"], d["h"], d["half"]; t = (b - a) / np.hypot(*(b - a)); r = np.array([-t[1], t[0]]); L = np.hypot(*(b - a)); ks = np.linspace(0, L, 7); ch = at(*((a + b) / 2)); P_ = lambda k, s: a + t * k + r * s
    ch.mesh("asph").grid(face_up([[A(*np.insert(P_(k, s), 1, h), s * 5, k * 5 % 640, c=(188, 190, 200)) for s in (-w, 0, w)] for k in ks]))
    ch.mesh("flat").grid(face_up([[A(*np.insert(P_(k, s), 1, h - 1.1), c=(48, 48, 58), lit=.5) for s in (-w, w)] for k in ks])[::-1])
    for s in (w, -w):
        e = [P_(k, s) for k in ks]
        for q, back in ((e, 0), (e[::-1], 1)):
            if s < 0: q = q[::-1]
            inner = back == (0 if s > 0 else 0); y0, y1 = (h - 1.3, h + 1.05) if not back else (h - .05, h + 1.05)
            ch.mesh("barrier" if back else "conc").grid([[A(*np.insert(p, 1, y), i * 32, v, c=(225, 225, 230) if back else (170, 172, 182), lit=.8) for i, p in enumerate(q)] for y, v in (((y0, 31), (y1, 1)) if back else ((y0, 62), (y1, 46)))])
    for k in (L / 2, L / 2 - WALL_V - 2.2, L / 2 + WALL_V + 2.2):          # piers
        for s in (-4, 4):
            m = P_(k, s)
            for u in range(4):
                c = [m + t * p * .7 + r * q * .7 for p, q in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; p, q = c[u], c[(u + 1) % 4]
                if (q - p)[0] * (m - p)[1] - (q - p)[1] * (m - p)[0] > 0: p, q = q, p
                ch.mesh("flat").quad(A(*np.insert(p, 1, float(height(*p)) - .3), c=(120, 118, 124), lit=.8), A(*np.insert(q, 1, float(height(*q)) - .3), c=(120, 118, 124), lit=.8), A(*np.insert(q, 1, h - 1), c=(80, 80, 88), lit=.6), A(*np.insert(p, 1, h - 1), c=(80, 80, 88), lit=.6))
    d["glow"] = [P_(k, s * (w - .3)) for k in (12, L / 2, L - 12) for s in (1, -1)]
    for p in d["glow"][::2] + d["glow"][1::2]: ch.glows.append((p[0], h + 1.6 - float(height(*p)), p[1], SODIUM, 1.6, 1))

# ---------------------------------------------------------------- signs over the road, each says what comes next
ROW = dict(DOWNTOWN=0, BRIDGE=1, AIRPORT=2, EXIT=3)
def panel(ch, mid, right, y, w, h, row, f=A):
    """right: to the right of whoever reads it"""
    a, b = mid - right * w, mid + right * w; wall(ch, "signs", a, b, y, y + h, (.5, 63.5, row * 16 + .5, row * 16 + 15.5), W3, 0, f=f); d = np.array([right[1], -right[0]]) * .2; wall(ch, "flat", b + d, a + d, y, y + h, (0, 0, 0, 0), (40, 44, 50), 0, f=f)
def gantry(s, way, rows):
    s = int(s) % LEN; v = -OFF * way; t = TAN[s] * way; right = np.array([-t[1], t[0]]); c = ring(s, v); ch = at(*c); g = float(height(*c)); lo, hi = c - right * (HALF + 1.7), c + right * (HALF + 3.2)
    for p in (lo, hi):
        for q in (right, t): ch.mesh("flat").quad(V(*np.insert(p - q * .16, 1, -.3), c=(120, 124, 134), lit=.6), V(*np.insert(p + q * .16, 1, -.3), c=(120, 124, 134), lit=.6), A(*np.insert(p + q * .16, 1, g + 8.2), c=(120, 124, 134), lit=.6), A(*np.insert(p - q * .16, 1, g + 8.2), c=(120, 124, 134), lit=.6))
    for y in (6.0, 7.9): wall(ch, "flat", lo, hi, g + y, g + y + .25, (0, 0, 0, 0), (130, 134, 144), .5, f=A)
    n = len(rows)
    for k, r in enumerate(rows): m = c + right * ((k - (n - 1) / 2) * 7.6 + (2.5 if n == 1 else .5)) - t * .3; panel(ch, m, right, g + 5.4, 3.5, 2.9, r)
    light(*np.insert(c - t * 3, 1, 5), WHITE, .7, 9)
for n in ORDER:
    s = SPOT[n]
    for way in (1, -1): r = ROW[n]; gantry(s - way * (REACH + 170), way, [r]); gantry(s - way * (REACH + 6), way, [r, ROW["EXIT"]]);
    for m in ORDER:                                        # and what is further on
        if m == n: continue
    for tag, sgn in (("I", -1), ("O", 1)):                 # by the crossing roads: the way to the place
        p = np.array(NODE[f"{n}_{tag}"][:2]); o = OUT[s] * JUNCTIONS[n][1]; e = p + o * (13 if sgn == JUNCTIONS[n][1] else -14); g = float(height(*p)); right = np.array([-o[1], o[0]]); ch = at(*e); m = e + right * (CROSS + 5.2); m = m if room(*m) < -.6 else e + right * (CROSS + 7)
        gg = float(height(*m)); panel(ch, m, right, gg + 2.6, 2.9, 2.2, ROW[n]); [ch.mesh("flat").quad(V(*np.insert(m + right * k - right * .1, 1, -.2), c=(120, 124, 134)), V(*np.insert(m + right * k + right * .1, 1, -.2), c=(120, 124, 134)), A(*np.insert(m + right * k + right * .1, 1, gg + 2.7), c=(120, 124, 134)), A(*np.insert(m + right * k - right * .1, 1, gg + 2.7), c=(120, 124, 134))) for k in (-2, 2)]

# ---------------------------------------------------------------- the tunnel, and the hill it goes through
def through_the_hill():
    a, b = TUNNEL; S = list(np.linspace(a, b, (b - a) // 12 + 1).round().astype(int)); CEIL = 7.2; half = HALF + SHOULDER
    for k in range(0, len(S) - 1, 4):
        q = S[k:k + 5]; ch = at(*ring(q[len(q) // 2], 0))
        for c in (OFF, -OFF):
            for v, out in ((c - half, 1), (c + half, -1)):
                L = q if out < 0 else q[::-1]; ch.mesh("conc").grid([[V(*np.insert(ring(s, v), 1, y), (s - q[0]) * 4, t, (210, 200, 190), .9) for s in L] for y, t in ((-.2, 62), (1.4, 54), (CEIL, 34))])
                lamp = [ring(s, v + out * .12) for s in L]; ch.mesh("flat").grid([[V(*np.insert(p, 1, y), c=(255, 206, 130), lit=0) for p in lamp] for y in (4.6, 4.95)])
            ch.mesh("conc").grid(face_up([[V(*np.insert(ring(s, c + w), 1, CEIL), w * 4, (s - q[0]) * 4, (120, 112, 106), .8) for w in (-half, 0, half)] for s in q])[::-1])
        top = [-68, -46, -28, 0, 28, 46, 68]; up = [0, 9, 15, 19, 16, 11, 2]
        ch.mesh("grass").grid(face_up([[A(*np.insert(ring(s, v), 1, LINE_H[s % LEN] * (1 if abs(v) < 60 else 0) + (float(height(*ring(s, v))) if abs(v) >= 60 else 0) + (u if abs(v) < 60 else -.1) + 1.6 * np.sin(s * .05 + v)), v * 4, (s - q[0]) * 4, c=shade(*ring(s, v)), lit=.7) for v, u in zip(top, up)] for s in q]))
        for s in q[:-1]:
            for c in (OFF, -OFF): p = ring(s, c); light(p[0], 5.5, p[1], (255, 176, 90), 1.5, 13)
    for s, way in ((a, 1), (b, -1)):                       # the portals
        ch = at(*ring(s, 0)); right = lambda v: ring(s, v * -way); g = LINE_H[s % LEN]; col = (196, 190, 186)
        def block(v0, v1, y0, y1): p, q = right(v0), right(v1); wall(ch, "stone", p, q, g + y0, g + y1, (v0 * 8 % 32, v0 * 8 % 32 + (v1 - v0) * 8, 0, (y1 - y0) * 8), col, .8, n=max(1, int((v1 - v0) / 12)), f=A)
        inner, outer = OFF - half, OFF + half
        for v0, v1 in ((-outer, -inner), (inner, outer)): block(v0, v1, CEIL, 13)
        block(-inner, inner, -.3, 13); block(-46, -outer, -4, 13); block(outer, 46, -4, 13); block(-34, 34, 13, 17.5)
        for v in (-OFF, OFF): p = right(v) - TAN[s] * way * .4; ch.glows.append((p[0], g + 8.4 - float(height(*p)), p[1], SODIUM, 5, 0)); light(p[0], 6, p[1], SODIUM, 1.3, 14)
    for s in range(a, b, 4): solid(np.array([ring(s, v) for v in np.arange(-44, 45, 3)]), 0)
through_the_hill()

# ---------------------------------------------------------------- lamps in the middle, one for each side
def post(ch, p, d, h, c=(96, 98, 108)):
    for q in (d, np.array([d[1], -d[0]])): ch.mesh("flat", NEAR).quad(V(*np.insert(p - q * .1, 1, -.3), c=c, lit=.3), V(*np.insert(p + q * .1, 1, -.3), c=c, lit=.3), V(*np.insert(p + q * .1, 1, h), c=c, lit=.3), V(*np.insert(p - q * .1, 1, h), c=c, lit=.3))
n = LEN // 46
for k in range(n):
    s = int(k * LEN / n)
    if tunnel(s) or tunnel(s + 6) or tunnel(s - 6) or any(abs(s - SPOT[j]) < 12 for j in ORDER): continue
    p, o, t = ring(s, 0), OUT[s], TAN[s]; ch = at(*p); post(ch, p, t, 9.4)
    ch.mesh("flat", NEAR).quad(V(*np.insert(p - o * 5, 1, 9.75), c=(110, 112, 120), lit=.3), V(*np.insert(p + o * 5, 1, 9.75), c=(110, 112, 120), lit=.3), V(*np.insert(p + o * 5, 1, 9.95), c=(110, 112, 120), lit=.3), V(*np.insert(p - o * 5, 1, 9.95), c=(110, 112, 120), lit=.3))
    for v in (-5.2, 5.2): q = ring(s, v); ch.glows.append((q[0], 9.6, q[1], SODIUM, 3.0, 1)); q = ring(s, v * 2.1); light(q[0], 8, q[1], SODIUM, 1.9, 15)
for name in SIDE:                                          # and beside the ramps
    R = ROADS[name]; L = R["line"]; t = tangents(L); m = np.stack([t[:, 1], -t[:, 0]], 1)
    for i in range(70, len(L) - 6, 44):
        for sgn in (1, -1):
            p = L[i] + m[i] * sgn * (R["hw"] + SHOULDER + .6)
            if room(*p) < -.4 and not name.endswith("_over"):
                ch = at(*p); post(ch, p, t[i], 7); q = p - m[i] * sgn * 1.8; ch.mesh("flat", NEAR).quad(*[V(*np.insert(w, 1, y), c=(110, 112, 120), lit=.3) for w, y in ((p, 6.9), (q, 7.1), (q, 7.3), (p, 7.1))]); ch.glows.append((q[0], 7.1, q[1], SODIUM, 2.4, 1)); light(*np.insert(p - m[i] * sgn * 4, 1, 7), SODIUM, 1.5, 11); used[cells(p[None])] = True; break

# ---------------------------------------------------------------- what stands beside the road
TINT = {"glass": [(200, 215, 255), (170, 230, 240)], "office": [(255, 240, 230), (215, 220, 255)], "apt": [(255, 235, 215), (235, 220, 235)], "brick": [(255, 225, 215), (240, 215, 215)], "conc": [(225, 215, 205), (200, 205, 220)]}
def building(mid, f, w, deep, h, fac):
    r = np.array([f[1], -f[0]]); c = [mid - r * w / 2 + f * deep / 2, mid + r * w / 2 + f * deep / 2, mid + r * w / 2 - f * deep / 2, mid - r * w / 2 - f * deep / 2]; g = height(*np.array(c).T); lo, hi = float(g.min()) - .4, float(g.max()); ch = at(*mid); u = int(rng.integers(0, 4)) * 16; tint = TINT[fac][rng.integers(2)]
    for k in range(4): p, q = c[k], c[(k + 1) % 4]; L = np.hypot(*(q - p)); wall(ch, fac, p, q, lo, hi + h, (u, u + round(L / 4) * 16, 0, (hi + h - lo) * 4), tuple(int(v * (1 if k == 0 else .74)) for v in tint), .35, f=A)
    ch.mesh("flat").add([A(*np.insert(p, 1, hi + h), c=(26, 25, 38), lit=0) for p in c], [[0, 1, 3, 2]]); solid(inside(mid, r, f, w / 2, deep / 2, 1.5), h)
    if h > 30: ch.glows.append((mid[0], hi + h + 1 - float(height(*mid)), mid[1], (255, 40, 40), 5, 2))
def beside(s, v, w, deep): f = -OUT[s % LEN] * np.sign(v); r = np.array([f[1], -f[0]]); mid = ring(s, v); return mid, f, inside(mid, r, f, w / 2 + 1, deep / 2 + 1, 1.5)
def ad(s, v):
    mid, f, q = beside(s, v, 14, 2)
    if not fits(q, 1): return
    r = np.array([f[1], -f[0]]); way = 1 if v < 0 else -1; look = -TAN[s % LEN] * way + f * .35; look /= np.hypot(*look); r = np.array([-look[1], look[0]]) * -1; g = LINE_H[s % LEN]; ch = at(*mid); mat, uv = [("boarda", (.5, 63.5, .5, 31.5)), ("boardb", (.5, 63.5, .5, 31.5)), ("spona", (.5, 63.5, .5, 15.5)), ("sponb", (.5, 63.5, .5, 15.5)), ("sponc", (.5, 63.5, 16.5, 31.5)), ("sponb", (.5, 63.5, 16.5, 31.5))][rng.integers(6)]
    a, b = mid - r * 7, mid + r * 7; h = 7 if uv[3] - uv[2] > 20 else 3.6; wall(ch, mat, a, b, g + 6, g + 6 + h, uv, W3, 0, f=A); wall(ch, "flat", b, a, g + 6, g + 6 + h, (0, 0, 0, 0), (36, 36, 44), 0, f=A); solid(q, 0)
    for k in (-4, 4): p = mid + r * k; wall(ch, "flat", p - r * .25, p + r * .25, float(height(*p)) - .3, g + 6, (0, 0, 0, 0), (90, 92, 100), .4, f=A); wall(ch, "flat", p + r * .25, p - r * .25, float(height(*p)) - .3, g + 6, (0, 0, 0, 0), (90, 92, 100), .4, f=A)
    light(*np.insert(mid + look * 4, 1, 6), WHITE, 1, 9)
def zone(s):
    p = LINE[s % LEN]; return "air" if p[1] < -560 and abs(p[0]) < 560 else "hills" if p[0] > 560 and p[1] < 200 else "bay" if p[1] > 430 else "west"
for s in range(60, LEN, 150):
    for v in ((36, -36)[(s // 150) % 2],): ad(s, v)
count = 0
for s in range(0, LEN, 10):
    z = zone(s)
    for side in (1, -1):
        if tunnel(s) or tunnel(s + 30) or tunnel(s - 30): continue
        chance = {"west": .55, "air": .16 if side < 0 else 0, "hills": .05, "bay": .0}[z]
        if rng.random() > chance: continue
        w, deep = float([16, 24, 24, 32][rng.integers(4)]), float([12, 16, 20][rng.integers(3)]); v = side * (WALL_V + deep / 2 + rng.choice([7, 14, 32, 55])); mid, f, q = beside(s, v, w, deep)
        if not fits(q, 3): continue
        inner = side < 0; h = {"west": rng.choice([10, 16, 22, 34, 46] if inner else [8, 10, 14, 18]), "air": rng.choice([10, 14, 26]), "hills": 8}[z] + .5; fac = str(rng.choice(["office", "apt", "glass", "brick"] if h > 15 else ["conc", "brick", "conc", "apt"])); building(mid, f, w, deep, float(h), fac); count += 1
print(count, "buildings")
def tree(x, z, pine, s, detail):
    m = at(x, z).mesh("pine" if pine else "tree", detail); h, w = (10.5 * s, 2.7 * s) if pine else (7.4 * s, 2.1 * s); c = tuple(int(v * rng.uniform(.85, 1.1)) for v in ((170, 190, 190) if pine else (165, 175, 160)))
    for ax, az in ((w, 0), (0, w)): m.quad(V(x - ax, -.4, z - az, 0, 63, c, .8), V(x + ax, -.4, z + az, 32, 63, c, .8), V(x + ax, h, z + az, 32, 0, c, .5), V(x - ax, h, z - az, 0, 0, c, .5))
    used[cells(np.array([[x, z]]))] = True
n = tries = 0
while n < 900 and tries < 40000:
    tries += 1; s = int(rng.integers(LEN)); z = zone(s); side = rng.choice([1, -1]); v = side * (WALL_V + 3 + abs(rng.normal(0, 26))); x, y = ring(s, v)
    if rng.random() > {"hills": 1, "west": .22, "air": .25 if side < 0 else .05, "bay": .5}[z] or (tunnel(s) and abs(v) < 72): continue
    q = np.array([[x + a, y + b] for a in (-1.6, 0, 1.6) for b in (-1.6, 0, 1.6)])
    if not fits(q, 4.5): continue                          # crowns must not reach over the road
    pine = z == "hills" and rng.random() < .85; tree(x, y, pine, rng.uniform(.85, 1.4) * (1.25 if pine else 1), ALWAYS if n % 3 == 0 else NEAR); n += 1
print(n, "trees")
for s in range(0, LEN, 24):                                # reflectors on the barriers of the bends
    if tunnel(s): continue
    for v in (WALL_V - .1, -WALL_V + .1):
        p = ring(s, v)
        if abs(room(*p)) < .4: at(*p).glows.append((p[0], .95, p[1], (255, 150, 60) if v > 0 else (255, 236, 200), .5, 0))

# ---------------------------------------------------------------- the airport beyond the northern straight: what can be seen of it until it is built
def airport():
    RUN = -806.0
    for x in np.arange(-560, 561, 28.0):
        ch = at(x, RUN); y = lambda z: .7
        for z in (RUN - 11, RUN + 11): ch.glows.append((x, .8, z, (255, 244, 214), 1.6, 1))
        if int(x) % 56 == 0: ch.glows.append((x, .6, RUN + 24, BLUE, 1.5, 1))
    for x in np.arange(-560, 560, 56.0): at(x + 28, RUN).mesh("asph").grid(face_up([[V(a, 0.02, z, (a - x) * 5, (z - RUN) * 5, (150, 152, 164)) for a in (x, x + 28, x + 56)] for z in (RUN - 12, RUN + 12)]))
    def box(x, z, w, d, h, mat, c, uv=4, y0=0.0):
        k = [(x - w, z + d), (x + w, z + d), (x + w, z - d), (x - w, z - d)]; g = float(height(x, z)); ch = at(x, z)
        for i in range(4): p, q = np.array(k[i], float), np.array(k[(i + 1) % 4], float); wall(ch, mat, p, q, g + y0 - (.5 if not y0 else 0), g + y0 + h, (0, round(np.hypot(*(q - p)) / 4) * uv * 4, 0, h * uv), c, .4, f=A)
        ch.mesh("flat").add([A(a, g + y0 + h, b, c=(34, 34, 46), lit=0) for a, b in k], [[0, 1, 3, 2]])
        if not y0: solid(np.array([(a, b) for a in np.arange(x - w, x + w + 1, 1.5) for b in np.arange(z - d, z + d + 1, 1.5)]), h)
    box(250, -738, 62, 9, 11, "glass", (220, 230, 255)); box(250, -738, 20, 11, 16, "glass", (200, 220, 255)); [box(x, -742, 17, 11, 12, "conc", (200, 206, 220)) for x in (-330, -285, -240)]
    box(-150, -742, 3.2, 3.2, 30, "conc", (225, 225, 230)); box(-150, -742, 5.4, 5.4, 4.5, "glass", (190, 250, 255), y0=30); at(-150, -742).glows.append((-150, 36.5, -742, (255, 40, 40), 6, 2)); at(-150, -742).glows.append((-150, 32, -736, (160, 240, 255), 7, 0))
    for x in np.arange(196, 310, 18): at(x, -728).glows.append((x, 8.6, -728, WHITE, 3, 0)); light(x, 5, -725, WHITE, 1.2, 12)
    def jet(x, z, h, c):
        t = np.radians(h); f, r = np.array([np.sin(t), np.cos(t)]), np.array([-np.cos(t), np.sin(t)]); m = np.array([x, z], float); ch = at(x, z); g = float(height(x, z)) + 2.2; P_ = lambda a, b, y, col=(236, 238, 244), lit=.7: A(*np.insert(m + f * a + r * b, 1, g + y), c=col, lit=lit); fl = ch.mesh("flat")
        ringp = [(np.cos(k * np.pi / 3) * 1.9, 1.9 + np.sin(k * np.pi / 3) * 1.9) for k in range(7)]
        fl.grid([[P_(13, b, y) for b, y in ringp], [P_(-9, b, y) for b, y in ringp]]); fl.grid([[P_(17.5, b * .1, 1.6 + (y - 1.9) * .1, (200, 204, 214)) for b, y in ringp], [P_(13, b, y) for b, y in ringp]]); fl.grid([[P_(-9, b, y) for b, y in ringp], [P_(-18, b * .1, 3 + (y - 1.9) * .1) for b, y in ringp]])
        for s in (1, -1): fl.quad(P_(4, s * 1.5, 1.2), P_(-3, s * 1.5, 1.2), P_(-8, s * 17, 2.4), P_(-5.5, s * 17, 2.4)); fl.quad(P_(-13.5, s * .5, 3.2), P_(-17, s * .5, 3.2), P_(-19, s * 6, 3.6), P_(-17.4, s * 6, 3.6)); q = m + f * -7 + r * s * 17; ch.glows.append((q[0], g + 2.6 - float(height(*q)), q[1], (255, 40, 40) if s > 0 else (60, 255, 120), 1.4, 0))
        fl.quad(P_(-11, 0, 3.6, c), P_(-17, 0, 3.6, c), P_(-19.5, 0, 10, c), P_(-16.5, 0, 10, c)); solid(inside(m, r, f, 3, 16, 1.5), 0)
    jet(170, -764, 60, (226, 50, 60)); jet(215, -768, 25, (40, 120, 230)); jet(330, -766, -35, (250, 180, 40)); jet(-196, -770, 80, (60, 190, 130)); jet(-50, -806, 90, (226, 50, 60))
    G = np.array(NODE["AIRPORT_GATE"][:2]); o = OUT[SPOT["AIRPORT"]]; r = np.array([-o[1], o[0]]); e = G + o * 3.8; ch = at(*e); a, b = e - r * (CROSS + SHOULDER), e + r * (CROSS + SHOULDER)       # the gate, still shut
    wall(ch, "kerb", a, b, 0, 1.3, (0, 68, 0, 15), W3, .3, n=3); [wall(ch, "kerb", *p, 0, 1.3, (0, 16, 0, 15), W3, .3) for p in ((a - o * 5, a), (b, b - o * 5))]; panel(ch, e + o * .4, r, 2.8, 4.2, 3.2, ROW["AIRPORT"], f=V); [ch.glows.append((*np.insert(e + r * k, 1, 1.8), (255, 60, 40), 1.8, 2)) for k in (-7, 0, 7)]
airport()

# ---------------------------------------------------------------- the bay, the bridge to the hillside high above the road, and the plains beyond the map
far = Chunk("far"); F = V
WATER = (12, 20, 38); XS_ = [-1500, -960, -700, -420, 0, 420, 700, 960, 1500]
far.mesh("flat").grid(face_up([[F(x, 0, z if k else (float(shore(np.clip(x, -960, 960))) - 26), c=tuple(int(v * m) for v in WATER), lit=0) for x in XS_] for k, (z, m) in enumerate(((0, 1.1), (760, 1), (1400, .7)))]))
G = (16, 24, 24)
for a, b, e, f, y in ((-1500, -1500, 1500, Z0, 12), (-1500, Z0, X0, 660, 8), (X1, Z0, 1500, 600, 10)): far.mesh("flat").quad(*[F(x, y, z, c=G, lit=0) for x, z in ((a, f), (e, f), (e, b), (a, b))])
def red_bridge():
    X, W, T = 214.0, 8.0, (640.0,); RED, DARK = (236, 84, 62), (150, 44, 44); Y = lambda z: 13.6 + 3 * np.sin(np.pi * np.clip((z - 420) / 460, 0, 1)); ch = Chunk("span"); zs = np.arange(410, 921, 34.0)
    ch.mesh("road2").grid(face_up([[V(X + q * W, Y(z), z, q * 64, (z - 410) * 1, lit=.3) for q in (1, 0, -1)] for z in zs])); ch.mesh("flat").grid(face_up([[V(X + q * W, Y(z) - 1.6, z, c=(52, 30, 36), lit=.3) for q in (1, -1)] for z in zs])[::-1])
    for s in (1, -1):
        for back in (0, 1): L = zs if (s > 0) == (back > 0) else zs[::-1]; ch.mesh("flat").grid([[V(X + s * W, Y(z) + y, z, c=RED if y > 0 else DARK, lit=0) for z in L] for y in (-1.8, .9)])
        for tz in T:
            for dx, dz in ((1.3, 0), (0, 1.3)): ch.mesh("flat").quad(V(X + s * (W + 1.5) - dx, -3, tz - dz, c=DARK, lit=0), V(X + s * (W + 1.5) + dx, -3, tz + dz, c=DARK, lit=0), V(X + s * (W + 1.5) + dx, 62, tz + dz, c=RED, lit=0), V(X + s * (W + 1.5) - dx, 62, tz - dz, c=RED, lit=0))
            ch.glows.append((X + s * (W + 1.5), 63, tz, (255, 60, 50), 5, 2))
        cable = lambda z: Y(z) + 2 + 44 * (abs(z - T[0]) / 230 - 1) ** 2 if abs(z - T[0]) < 230 else Y(z) + 2
        for a, b in zip(np.arange(410, 900, 20.0), np.arange(430, 921, 20.0)):
            for p, q in ((a, b), (b, a)): ch.mesh("flat").quad(V(X + s * W, cable(p) - .25, p, c=(230, 120, 90), lit=0), V(X + s * W, cable(q) - .25, q, c=(230, 120, 90), lit=0), V(X + s * W, cable(q) + .25, q, c=(230, 120, 90), lit=0), V(X + s * W, cable(p) + .25, p, c=(230, 120, 90), lit=0))
            ch.glows.append((X + s * W, cable(a) + .4, a, (255, 226, 190), 1.7, 0))
    for y in (26, 44, 59):
        for a, b in ((X - W - 1.5, X + W + 1.5), (X + W + 1.5, X - W - 1.5)): wall(ch, "flat", (a, T[0]), (b, T[0]), y, y + 2.6, (0, 0, 0, 0), RED, 0)
    return ch
span = red_bridge()

# ---------------------------------------------------------------- downtown as it looks from out here: towers drawn from the back to the front, a set for each direction one can look from
SECTORS = 16; CITY = np.array([20.0, -40.0])
def towers():
    r = np.random.default_rng(99); T = []
    for x in np.arange(-370, 371, 46.0):
        for z in np.arange(-310, 321, 46.0):
            d = np.hypot(x - 110, (z + 90) * 1.1); p = (x + r.uniform(-9, 9), z + r.uniform(-9, 9)); h = r.uniform(70, 150) * np.exp(-(d / 210) ** 2) + r.uniform(16, 34)
            if r.random() < (.85 if d < 200 else .5): T.append((p, r.uniform(9, 15), r.uniform(9, 15), h, r.integers(2), (60, 66, 104) if r.random() < .5 else (84, 74, 104)))
    return T
sky = Chunk("skyline"); TOWERS = towers()
for s in range(SECTORS):
    t = (s + .5) * 2 * np.pi / SECTORS; look = np.array([np.sin(t), np.cos(t)]); eye = CITY + look * 640
    for p, w, d, h, odd, c in sorted(TOWERS, key=lambda q: -np.hypot(*(np.array(q[0]) - eye))):
        k = [(p[0] - w, p[1] + d), (p[0] + w, p[1] + d), (p[0] + w, p[1] - d), (p[0] - w, p[1] - d)]; g = 10.0
        for i, n_ in enumerate(((0, 1), (1, 0), (0, -1), (-1, 0))):
            if np.dot(n_, look) < -.42: continue
            a, b = k[i], k[(i + 1) % 4]; L = np.hypot(b[0] - a[0], b[1] - a[1]); f = (1.5 if n_[0] == 0 else 1.05); cc = tuple(min(255, int(v * f * 1.5)) for v in c); u = 16 * odd
            sky.mesh("glass" if False else "office", s).quad(V(a[0], g - 14, a[1], u, h * 4 + 56, cc, 0), V(b[0], g - 14, b[1], u + round(L / 4) * 16, h * 4 + 56, cc, 0), V(b[0], g + h, b[1], u + round(L / 4) * 16, 0, cc, 0), V(a[0], g + h, a[1], u, 0, cc, 0))
for p, w, d, h, odd, c in TOWERS:
    if h > 84: sky.glows.append((p[0], 11 + h, p[1], (255, 50, 50), 7, 2))

# ================================================================ pack it
if __name__ == "__main__":
    chunks = [squares[k] for k in sorted(squares)] + [plains[k] for k in sorted(plains)] + [far, span, sky]; chunks = [c for c in chunks if c.m]; GS = 2.0; GW, GH = int((X1 - X0) / GS), int((Z1 - Z0) / GS); gx, gz = np.meshgrid(X0 + (np.arange(GW) + .5) * GS, Z0 + (np.arange(GH) + .5) * GS); D = edge(gx, gz)
    HM = np.zeros((GH, GW), np.float32); CM = np.full((GH, GW), -1, np.int32); ids = {c.name: k for k, c in enumerate(chunks)}
    for q, h in blocks: HM[cells(q)] = np.maximum(HM[cells(q)], h)
    for j in range(int((Z1 - Z0) / CS)):
        for i in range(int((X1 - X0) / CS)): CM[j * 40:j * 40 + 40, i * 40:i * 40 + 40] = ids.get("w%d_%d" % (i, j), -1)
    world.write(world.World(chunks=chunks, lights=lights, HM=HM, OPEN=D < SHOULDER, CM=CM, raised=np.where(D > .8, 2, 0).astype(np.uint8), x0=X0, z0=Z0, height=height, always=("far", "span", "skyline"), shown=tuple(c.name for c in plains.values()), ambient=(38, 42, 74.0), wall=room), ROOT + "/assets/data/highway.bin")

    Wm, Hm = int((X1 - X0) / 6) // 8 * 8, int((Z1 - Z0) / 6) + 1; K = 4; im = Image.new("L", (Wm * K, Hm * K)); d = ImageDraw.Draw(im); T = lambda L: [((x - X0) / 6 * K, (z - Z0) / 6 * K) for x, z in L]
    for n, R in ROADS.items(): d.line(T(R["line"]), fill=255, width=int((3.4 if R["hw"] == HALF else 2.2) * K), joint="curve")
    a = np.array(im.resize((Wm, Hm), Image.BOX)); Image.fromarray(np.dstack([np.full_like(a, 235), a]), "LA").save(ROOT + "/assets/gfx/hwaymap.ia8.png"); print("map", Wm, Hm)
    nodes = list(NODE)
    with open(ROOT + "/src/highway_names.h", "w") as f: f.write("/* made by tools/gen_highway.py: the highway's roads and junctions */\nenum { " + ", ".join("HW_" + n.upper() for n in NAMES) + ", HIGHWAY_SECTIONS };\nenum { " + ", ".join("WN_" + n for n in nodes) + ", HIGHWAY_NODES };\n")
    with open(ROOT + "/src/highway_line.h", "w") as f:
        w = lambda s: f.write(s + "\n"); w("/* made by tools/gen_highway.py: the centre line of each road, a point every 8 m or so, in 1/16 m */")
        start = [0]; pts = []
        for R in ROADS.values(): L = R["line"]; k = int(round(len(L) / 8)); pts += [L[int(round(i))] for i in np.linspace(0, len(L) - 1, k + 1)]; start.append(len(pts))
        w("static const net_road_t HIGHWAY_ROAD[] = { " + ", ".join("{ %d, %d, %d, %.1ff }" % (nodes.index(R["a"]), nodes.index(R["b"]), R["oneway"], R["hw"]) for R in ROADS.values()) + " };")
        w("static const short HIGHWAY_FROM[] = { " + ", ".join(map(str, start)) + " };\nstatic const short HIGHWAY_LINE[][2] = {")
        for k in range(0, len(pts), 12): w("    " + " ".join("{ %d, %d }," % (round(p[0] * 16), round(p[1] * 16)) for p in pts[k:k + 12]))
        w("};")
    with open(ROOT + "/src/highway_deck.h", "w") as f:
        f.write("/* made by tools/gen_highway.py: the bridges over the highway, x, z, height, half width at both ends */\nstatic const float HIGHWAY_DECK[%d][2][4] = {\n" % len(DECKS) + "".join("    { { %.2ff, %.2ff, %.2ff, %.2ff }, { %.2ff, %.2ff, %.2ff, %.2ff } },     /* %s */\n" % (*d["a"], d["h"], d["half"], *d["b"], d["h"], d["half"], d["name"]) for d in DECKS) + "};\n")
