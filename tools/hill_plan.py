"""The hillside's road map: junctions, the roads between them, and how high everything lies.
gen_hills.py builds the place from it. Metres; x is east, z is south, y is up. The bridge to the city comes in from the west.
`python3 tools/hill_plan.py out.png` draws the plan."""
import sys
from collections import defaultdict
import numpy as np

X0, X1, Z0, Z1 = -560.0, 560.0, -400.0, 400.0

def smooth(a, b, v): t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def unit(a): return np.array([np.sin(np.radians(a)), np.cos(np.radians(a))])       # headings: 0 is +z, 90 is +x
def curve(pts, h0, h1, step=1.0):
    """a smooth line through the points, leaving with heading h0 and arriving with h1 (degrees)"""
    P = np.array(pts, float); n = len(P); d = np.linalg.norm(np.diff(P, axis=0), axis=1); T = np.zeros_like(P); T[0], T[-1] = unit(h0), unit(h1)
    for k in range(1, n - 1): v = (P[k] - P[k - 1]) / d[k - 1] ** 2 + (P[k + 1] - P[k]) / d[k] ** 2; T[k] = v / np.linalg.norm(v)
    out = []
    for k in range(n - 1):
        t = np.linspace(0, 1, max(2, int(d[k])) + 1)[:-1, None]; m = d[k]; a, b = P[k], P[k + 1]
        out.append((2 * t**3 - 3 * t**2 + 1) * a + (t**3 - 2 * t**2 + t) * m * T[k] + (-2 * t**3 + 3 * t**2) * b + (t**3 - t**2) * m * T[k + 1])
    L = np.concatenate(out + [P[-1:]]); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]); u = np.linspace(0, s[-1], int(round(s[-1] / step)) + 1)
    return np.stack([np.interp(u, s, L[:, 0]), np.interp(u, s, L[:, 1])], 1)

# ---------------------------------------------------------------- the junctions: place and height
NODE = dict(
    BRIDGE=(-548, 150, 9), GATE=(-430, 150, 9), WEST=(-318, -262, 26), SOUTH=(-300, 330, 9),
    CROSS=(-262, 132, 15), CHAPEL=(-160, 52, 23), MARKET=(-128, 172, 17), WELL=(-200, 252, 12), MILL=(-52, 262, 14), PLAZA=(-6, 124, 20), LANTERN=(-20, 26, 28),
    TOP=(128, -196, 62), SUMMIT=(408, -214, 74), FORK=(212, 92, 30), EAST=(392, 236, 18), LOOK=(276, -92, 56),
            VINE=(-104, -270, 44), DAM=(-14, 345, 10))
W, M, N = 7.0, 5.6, 4.2                    # half widths: a wide road, a normal one, a narrow lane
# name: (from, to, half width, heading out, heading in, points between)
ROAD = {
    "span":     ("BRIDGE", "GATE", W, 90, 90, []),
    # along the shore
    "shore_n":  ("GATE", "WEST", W, 180, 60, [(-440, 60), (-404, -40), (-432, -140), (-392, -232)]),
    "shore_s":  ("GATE", "SOUTH", W, 0, 90, [(-436, 220), (-396, 296)]),
    # the village: one street through it, and lanes that wind about it
    "high_w":   ("GATE", "CROSS", M, 90, 100, [(-372, 138), (-318, 122)]),
    "high_m":   ("CROSS", "MARKET", M, 100, 70, [(-216, 160), (-170, 182)]),
    "high_e":   ("MARKET", "PLAZA", M, 70, 90, [(-84, 140), (-46, 118)]),
    "chapel":   ("CROSS", "CHAPEL", N, 170, 100, [(-254, 92), (-222, 78), (-206, 44)]),
    "steps":    ("CHAPEL", "MARKET", N, 20, 30, [(-168, 90), (-128, 112), (-142, 142)]),
    "lantern":  ("CHAPEL", "LANTERN", N, 100, 110, [(-124, 62), (-96, 30), (-60, 12)]),
    "plaza_n":  ("PLAZA", "LANTERN", N, 170, 200, [(8, 90), (-22, 66)]),
    "well_w":   ("CROSS", "WELL", N, 20, 60, [(-268, 176), (-240, 206), (-234, 240)]),
    "well_n":   ("WELL", "MARKET", N, 140, 140, [(-172, 224), (-150, 200)]),
    "mill_w":   ("WELL", "MILL", N, 60, 110, [(-164, 244), (-122, 268), (-92, 252)]),
    "mill_n":   ("MILL", "PLAZA", N, 110, 170, [(-20, 238), (-34, 212), (-6, 164)]),
    "well_s":   ("SOUTH", "WELL", N, 160, 120, [(-282, 296), (-246, 284)]),
    # the way up: a stack of hairpins, and a wilder one to the east
    "stack":    ("LANTERN", "TOP", M, 70, 160, [(50, 26), (128, 34), (150, 10), (124, -10), (60, -16), (26, -34), (48, -56), (110, -60), (152, -80), (128, -104), (66, -108), (34, -130), (56, -154), (100, -160)]),
    "north_w":  ("WEST", "VINE", W, 60, 110, [(-236, -300), (-160, -262)]),
    "north_e":  ("VINE", "TOP", W, 110, 90, [(-54, -294), (28, -278), (76, -214)]),
    "ridge":    ("TOP", "SUMMIT", W, 90, 60, [(190, -240), (268, -308), (352, -288)]),
    "snake_a":  ("FORK", "LOOK", N, 180, 90, [(212, 48), (246, 22), (252, -10), (214, -24), (204, -56), (236, -78)]),
    "snake_b":  ("LOOK", "SUMMIT", N, 90, 180, [(312, -76), (330, -108), (300, -136), (316, -170), (362, -160), (396, -180)]),
    "goat":     ("TOP", "LOOK", N, 20, 60, [(150, -168), (190, -170), (204, -132), (240, -114)]),
    # the far side: fast, wide curves down through the trees
    "canyon":   ("SUMMIT", "EAST", W, 60, 270, [(486, -176), (506, -84), (438, -24), (424, 44), (490, 112), (470, 206)]),
    "vale_w":   ("PLAZA", "FORK", M, 90, 90, [(60, 150), (132, 128)]),
    "vale_e":   ("FORK", "EAST", M, 90, 30, [(284, 78), (330, 126), (364, 184)]),
    "woods_w":  ("SOUTH", "DAM", W, 90, 85, [(-210, 352), (-110, 328)]),
    "woods_e":  ("DAM", "EAST", W, 85, 160, [(96, 318), (190, 352), (300, 340), (376, 296)]),
    # two more ways out of the village: up past the terraces, and down to the dam
    "terrace":  ("CHAPEL", "VINE", N, 200, 150, [(-184, 6), (-236, -30), (-262, -84), (-226, -128), (-170, -120), (-124, -90), (-84, -118), (-96, -170), (-140, -206)]),
    "mill_s":   ("MILL", "DAM", N, 20, 20, [(-26, 286), (-52, 312)]),
}
ROADS = {k: dict(a=a, b=b, hw=hw, line=curve([NODE[a][:2], *p, NODE[b][:2]], h0, h1)) for k, (a, b, hw, h0, h1, p) in ROAD.items()}
NAMES = list(ROADS)

# ---------------------------------------------------------------- heights: every road climbs evenly, and the land follows the roads
def land(x, z):
    """the hill without its roads"""
    e = 64 * np.exp(-((x - 240) / 270) ** 2 - ((z + 190) / 190) ** 2) + 22 * np.exp(-((x + 120) / 170) ** 2 - ((z + 170) / 120) ** 2) + 12 * smooth(-420, 60, x) + 14 * np.exp(-((x - 420) / 130) ** 2 - ((z + 260) / 120) ** 2)
    return 1.5 + e * smooth(-540, -380, x)
for R in ROADS.values():
    L = R["line"]; s = np.arange(len(L)); a, b = NODE[R["a"]][2], NODE[R["b"]][2]; n = len(L) - 1; h = land(L[:, 0], L[:, 1])
    t = s / n; even = a + (b - a) * (t * t * (3 - 2 * t) * .35 + t * .65); w = min(1.0, n / 300) * .45           # long roads roll with the land a little
    h = even + (h - np.interp(s, [0, n], [h[0], h[-1]]) - 0) * w * np.sin(np.pi * t) ** .5
    k = np.hanning(61); k /= k.sum(); h = np.convolve(np.pad(h, 30, mode="reflect", reflect_type="odd"), k, "valid"); R["h"] = h; h[0], h[-1] = a, b
P = np.concatenate([R["line"][::2] for R in ROADS.values()]); PH = np.concatenate([R["h"][::2] for R in ROADS.values()]); PW = np.concatenate([np.full(len(R["line"][::2]), R["hw"]) for R in ROADS.values()])
PR = np.concatenate([np.full(len(R["line"][::2]), k) for k, R in enumerate(ROADS.values())])
_G = defaultdict(list)
for k, p in enumerate(P): _G[int(p[0] // 40), int(p[1] // 40)].append(k)
def _near(x, z, reach=2):
    f = np.asarray(x, float).ravel(); g = np.asarray(z, float).ravel(); key = np.stack([f // 40, g // 40], 1).astype(int); order = np.lexsort(key.T); cut = np.flatnonzero(np.any(np.diff(key[order], axis=0), axis=1)) + 1
    for ids in np.split(order, cut):
        if not len(ids): continue
        c, d = key[ids[0]]; near = [k for i in range(-reach, reach + 1) for j in range(-reach, reach + 1) for k in _G.get((c + i, d + j), ())]
        if near: near = np.array(near); yield ids, near, np.hypot(f[ids, None] - P[None, near, 0], g[ids, None] - P[None, near, 1])
def edge(x, z):
    """metres beyond the edge of the nearest road; below zero on it"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); out = np.full(x.size, 60.0)
    for ids, near, d in _near(x, z): out[ids] = np.minimum(60, (d - PW[near]).min(1))
    return out.reshape(x.shape)
def height(x, z):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); h = land(x, z).ravel()
    for ids, near, d in _near(x, z):
        e = np.maximum(d - PW[near] - 2.5, 0); w = 1 / (e * e + .5) ** 2 * np.exp(-(d / 9) ** 2 * .02); r = (w * PH[near]).sum(1) / w.sum(1); t = smooth(3, 46, e.min(1)); h[ids] = r * (1 - t) + h[ids] * t
    return h.reshape(x.shape)

if __name__ == "__main__":
    from PIL import Image, ImageDraw, ImageFont
    K = 1.5; Wp, Hp = int((X1 - X0) * K), int((Z1 - Z0) * K); gx, gz = np.meshgrid(X0 + (np.arange(0, Wp, 3) + .5) / K, Z0 + (np.arange(0, Hp, 3) + .5) / K); H = height(gx, gz)
    sx, sz = np.gradient(H, 2.0)[::-1]; sh = np.clip(.75 - sx * .9 - sz * .9, .3, 1.3); g = np.stack([(34 + H * 1.1) * sh, (60 + H * .9) * sh, (52 + H * .55) * sh], -1); g[(gx < -500 - 14 * np.sin(gz / 50))] = (18, 38, 74)
    im = Image.fromarray(np.clip(g, 0, 255).astype(np.uint8)).resize((Wp, Hp), Image.BILINEAR); d = ImageDraw.Draw(im); T = lambda L: [((x - X0) * K, (z - Z0) * K) for x, z in L]
    for wide, c in ((3.5, (20, 20, 28)), (0, None)):
        for R in ROADS.values():
            w = int((R["hw"] * 2 + wide) * K); q = T(R["line"]); col = c or {W: (255, 206, 90), M: (240, 240, 245), N: (150, 215, 255)}[R["hw"]]; d.line(q, fill=col, width=w, joint="curve")
            for a, b in (q[0], q[-1]): d.ellipse([a - w / 2, b - w / 2, a + w / 2, b + w / 2], fill=col)
    im.save(sys.argv[1]); worst = []
    for n, R in ROADS.items():
        L = R["line"]; t = np.gradient(L, axis=0); a = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); c = np.convolve(np.gradient(a), np.ones(7) / 7, "same")[4:-4]; x, z = L.T; g = np.gradient(R["h"]); real = height(x, z)
        print(f"{n:9} {len(L):4} m  grade max {abs(g).max() * 100:4.1f}%  tightest {1 / max(abs(c).max(), 1e-3):5.1f} m  height {R['h'].min():.0f}..{R['h'].max():.0f}  off by {abs(real - R['h']).max():.1f}")
    names = np.array(NAMES)
    for k, n in enumerate(NAMES):               # roads that come too close without meeting
        R = ROADS[n]; A = R["line"][::3]; near = {}
        for q, m in enumerate(NAMES):
            if q <= k: continue
            Q = ROADS[m]; e = np.hypot(A[:, None, 0] - Q["line"][None, ::3, 0], A[:, None, 1] - Q["line"][None, ::3, 1]) - R["hw"] - Q["hw"]
            for nn in {R["a"], R["b"]} & {Q["a"], Q["b"]}: p = NODE[nn]; e[np.hypot(A[:, 0] - p[0], A[:, 1] - p[1]) < 45] = 99
            if e.min() < 9: i = np.unravel_index(e.argmin(), e.shape); print("close:", n, m, round(e.min(), 1), A[i[0]].round())
