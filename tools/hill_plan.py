"""The hillside's road map: junctions, the roads between them, and how high everything lies.
gen_hills.py builds the place from it. Metres; x is east, z is south, y is up. The bridge to the city comes in from the west.
`python3 tools/hill_plan.py out.png` draws the plan."""
import sys
from collections import defaultdict
import numpy as np
from roads import smooth, curve

X0, X1, Z0, Z1 = -560.0, 560.0, -400.0, 400.0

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
VERGE = {W: 5.0, M: 3.2, N: 2.4}; PV = np.array([VERGE[w] for w in PW])           # from the road's edge to the wall
def _near(x, z, reach=2):
    f = np.asarray(x, float).ravel(); g = np.asarray(z, float).ravel(); key = np.stack([f // 40, g // 40], 1).astype(int); order = np.lexsort(key.T); cut = np.flatnonzero(np.any(np.diff(key[order], axis=0), axis=1)) + 1
    for ids in np.split(order, cut):
        if not len(ids): continue
        c, d = key[ids[0]]; near = [k for i in range(-reach, reach + 1) for j in range(-reach, reach + 1) for k in _G.get((c + i, d + j), ())]
        if near: near = np.array(near); yield ids, near, np.hypot(f[ids, None] - P[None, near, 0], g[ids, None] - P[None, near, 1])
def _index():
    _G.clear()
    for k, p in enumerate(P): _G[int(p[0] // 40), int(p[1] // 40)].append(k)
_G = defaultdict(list); _index()

# ---------------------------------------------------------------- forecourts: a level place beside a road, with a shop at the back of it
HIDES = []                                  # like them, but narrow and deep: a track into the trees, where one can hide from the police
PADS = []                                   # name, middle, the way the shop faces (degrees), its road
PAD_W, PAD_D = 11.0, 7.0                    # half its width along the road, half its depth
def pad_box(p, x, z):
    """metres outside a forecourt; below zero in it"""
    t = np.radians(p["h"]); dx, dz = np.asarray(x) - p["x"], np.asarray(z) - p["z"]; a = np.abs(dx * np.cos(t) - dz * np.sin(t)) - p.get("w", PAD_W); b = np.abs(dx * np.sin(t) + dz * np.cos(t)) - p.get("d", PAD_D)
    return np.hypot(np.maximum(a, 0), np.maximum(b, 0)) + np.minimum(np.maximum(a, b), 0)
def edge(x, z, pads=True):
    """metres beyond the edge of the nearest road; below zero on it"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); out = np.full(x.size, 60.0)
    for ids, near, d in _near(x, z): out[ids] = np.minimum(60, (d - PW[near]).min(1))
    out = out.reshape(x.shape)
    for p in PADS + HIDES if pads else (): out = np.minimum(out, pad_box(p, x, z))
    return out
def room(x, z):
    """metres to the wall for somebody on a road; below zero behind it"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); out = np.full(x.size, -60.0)
    for ids, near, d in _near(x, z): out[ids] = np.maximum(-60, (PW[near] + PV[near] - d).max(1))
    out = out.reshape(x.shape)
    for p in PADS + HIDES: out = np.maximum(out, .6 - pad_box(p, x, z))
    return out
def _site(name, road, lo, hi):
    """the best spot for a forecourt between two shares of a road: level, and nothing else near"""
    R = ROADS[road]; L = R["line"]; t = np.gradient(L, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; best = None
    for i in range(int(lo * len(L)), int(hi * len(L)), 2):
        for side in (1, -1):
            n = np.array([t[i, 1], -t[i, 0]]) * side; at = lambda a, b: L[i] + t[i] * a + n * (R["hw"] + b); q = np.array([at(a, b) for a in np.linspace(-14, 14, 8) for b in (6, 13, 20, 27)]); e = edge(q[:, 0], q[:, 1]) - np.tile([4, 6, 6, 6], 8)
            if e.min() < 0 or abs(q[:, 1]).max() > 392: continue
            g = abs(R["h"][min(i + 12, len(L) - 1)] - R["h"][max(i - 12, 0)]) + 9 * np.linalg.norm(t[min(i + 12, len(L) - 1)] - t[max(i - 12, 0)])
            if best is None or g < best[0]: m = at(0, PAD_D - .5); best = (g, dict(name=name, x=float(m[0]), z=float(m[1]), h=float(np.degrees(np.arctan2(-n[0], -n[1]))), road=road))
    assert best, "no room for " + name
    return best[1]
for _n, _r, _lo, _hi in (("peak", "high_e", .1, .9), ("vista", "vale_w", .1, .9), ("vine", "shore_n", .1, .4), ("lacquer", "high_w", .1, .9), ("owl", "vale_e", .1, .9), ("barn", "canyon", .05, .9), ("home", "high_m", .02, .98), ("rally", "woods_e", .1, .9)): PADS.append(_site(_n, _r, _lo, _hi))
HIDE_W, HIDE_D = 6.2, 13.0
def _hide(road, lo, hi):
    R = ROADS[road]; L = R["line"]; t = np.gradient(L, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; best = None
    for i in range(int(lo * len(L)), int(hi * len(L)), 2):
        for side in (1, -1):
            n = np.array([t[i, 1], -t[i, 0]]) * side; at = lambda a, b: L[i] + t[i] * a + n * (R["hw"] + b); q = np.array([at(a, b) for a in np.linspace(-10, 10, 6) for b in (7, 13, 19, 25, 31, 36)]); e = edge(q[:, 0], q[:, 1]) - np.tile([5, 7, 7, 7, 7, 7], 6)
            if e.min() < 0 or abs(q[:, 1]).max() > 390 or abs(q[:, 0]).max() > 550 or (q[:, 0] < coast(q[:, 1]) + 14).any() or any(np.hypot(*(at(0, 13) - (p["x"], p["z"]))) < 45 for p in PADS): continue
            up = land(q[:, 0], q[:, 1]) - R["h"][i]; g = abs(R["h"][min(i + 12, len(L) - 1)] - R["h"][max(i - 12, 0)]) + 9 * np.linalg.norm(t[min(i + 12, len(L) - 1)] - t[max(i - 12, 0)]) + .25 * abs(up).max()
            if best is None or g < best[0]: m = at(0, HIDE_D - 1); best = (g, dict(name="hide", x=float(m[0]), z=float(m[1]), h=float(np.degrees(np.arctan2(-n[0], -n[1]))), road=road, w=HIDE_W, d=HIDE_D))
    assert best, "no room to hide by " + road
    return best[1]
def coast(z): return -484 + 7 * np.sin(np.asarray(z) / 47) + 4 * np.sin(np.asarray(z) / 19)
for _r, _lo, _hi in (("shore_n", .5, .95), ("shore_s", .2, .9), ("north_e", .1, .9), ("ridge", .1, .9), ("canyon", .1, .55), ("canyon", .6, .95), ("woods_w", .1, .9), ("woods_e", .1, .9), ("terrace", .1, .9), ("snake_b", .05, .95)): HIDES.append(_hide(_r, _lo, _hi))
# they are as high as the road beside them
for p in PADS + HIDES:
    t = np.radians(p["h"]); wide, back = (10, 10) if p in PADS else (6, p["d"] + 2); q = np.array([(p["x"] + a * np.cos(t) + b * np.sin(t), p["z"] - a * np.sin(t) + b * np.cos(t)) for a in np.arange(-wide, wide + 1, 2.5) for b in np.arange(-back, back - 4, 2.5)]); L = ROADS[p["road"]]; i = np.hypot(q[:, None, 0] - L["line"][None, :, 0], q[:, None, 1] - L["line"][None, :, 1]).argmin(1); p["pts"] = (q, L["h"][i])
_n0 = len(P); P = np.concatenate([P] + [p["pts"][0] for p in PADS + HIDES]); PH = np.concatenate([PH] + [p["pts"][1] for p in PADS + HIDES]); PW = np.concatenate([PW, np.full(len(P) - _n0, 1.0)]); PV = np.concatenate([PV, np.full(len(P) - _n0, 0.0)]); _index()

def _height(x, z):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); h = land(x, z).ravel()
    for ids, near, d in _near(x, z):
        e = np.maximum(d - PW[near] - 3, 0); w = 1 / (e * e + .5) ** 2 * np.exp(-(d / 9) ** 2 * .02); r = (w * PH[near]).sum(1) / w.sum(1); t = smooth(3, 46, (d - PW[near]).min(1)); h[ids] = r * (1 - t) + h[ids] * t
    h = h.reshape(x.shape); k = smooth(-2, 24, x - coast(z)) ; on = smooth(18, 14, abs(z - 150)) * (x < -430)        # down to the sea, but not under the bridge, up to its walls
    k = np.maximum(k, on); return h * k - 2.5 * (1 - k)
HC = 4.0; HX, HZ = np.arange(X0, X1 + 1, HC), np.arange(Z0, Z1 + 1, HC); HG = np.round(_height(*np.meshgrid(HX, HZ)) * 128) / 128
def height(x, z):
    """the ground as the game has it: known every 4 m, and straight in between"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); a = np.clip((x - X0) / HC, 0, len(HX) - 1.001); b = np.clip((z - Z0) / HC, 0, len(HZ) - 1.001); i, j = a.astype(int), b.astype(int); a = a - i; b = b - j
    return (HG[j, i] * (1 - a) + HG[j, i + 1] * a) * (1 - b) + (HG[j + 1, i] * (1 - a) + HG[j + 1, i + 1] * a) * b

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
