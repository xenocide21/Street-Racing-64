"""The highway's road map: a ring round the city with two separate carriageways, and three junctions where ramps lead up to a bridge
across it: DOWNTOWN in the west, the BRIDGE in the south-east, the AIRPORT in the north. gen_highway.py builds the place from it.
Metres; x is east, z is south, y is up, and the city lies where it lies on its own map. Everybody keeps right, so the inner
carriageway runs clockwise. `python3 tools/highway_plan.py out.png` draws the plan."""
import sys
from collections import defaultdict
import numpy as np
from roads import smooth, curve

X0, X1, Z0, Z1 = -960.0, 960.0, -832.0, 768.0
MED, HALF, SHOULDER = 6.0, 7.5, 2.0         # half the strip in the middle; half a carriageway (three lanes and a bit); from its edge to the barrier
OFF = MED + HALF                            # from the ring's centre line to that of a carriageway
RAMP, CROSS = 4.2, 6.5                      # half widths
UP = 7.4                                    # how high the ramps climb
# the ring's middle, clockwise from the north-west: long straights in the north and by the bay, sweeping bends between them
RING = [(-560, -600), (-300, -632), (0, -640), (300, -640), (560, -600), (742, -430), (700, -205), (790, 20), (788, 250), (700, 452), (480, 556), (214, 560), (-40, 604), (-300, 566), (-540, 604), (-730, 480), (-748, 270), (-712, 20), (-780, -220), (-730, -470)]
HIGH = [16, 16, 16, 17, 22, 34, 42, 29, 20, 13.5, 6, 4.5, 4.5, 5, 6, 9, 13, 16, 24, 20]        # at the same places
def _ring():
    P = np.array(RING, float); n = len(P); q = np.concatenate([P[-3:], P, P[:4]]); line = curve(q, 0, 0); h = np.array(HIGH * 3, float)[n - 3:2 * n + 4]
    a = int(np.hypot(*(line[:len(line) // 2] - P[0]).T).argmin()); b = len(line) // 2 + int(np.hypot(*(line[len(line) // 2:] - P[0]).T).argmin()); line = line[a:b]
    s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(np.concatenate([line, line[:1]]), axis=0).T))]); at = np.array([s[np.hypot(*(line - p).T).argmin()] for p in P]); at[0] = 0; L = s[-1]
    m = int(L); u = np.arange(m) * L / m; line = np.stack([np.interp(u, s, np.append(line[:, k], line[0, k])) for k in (0, 1)], 1)
    y = np.interp(u, np.append(at, L), HIGH + HIGH[:1]); k = np.hanning(281); k /= k.sum(); y = np.convolve(np.concatenate([y[-140:], y, y[:140]]), k, "valid"); return line, y
LINE, LINE_H = _ring(); LEN = len(LINE)                                         # a point a metre
def tangents(L, closed=False): t = (np.roll(L, -1, 0) - np.roll(L, 1, 0)) if closed else np.gradient(L, axis=0); return t / np.linalg.norm(t, axis=1)[:, None]
TAN = tangents(LINE, True); OUT = np.stack([TAN[:, 1], -TAN[:, 0]], 1)          # to the outside of the ring, the left of its clockwise way
def ring(s, v): k = int(round(s)) % LEN; return LINE[k] + OUT[k] * v
def heading(t): return float(np.degrees(np.arctan2(t[0], t[1])))

# junctions of the highway: name, near which place of the ring, which side the road leads off to, how far the ramps reach along the ring
JUNCTIONS = dict(AIRPORT=((0, -640), 1), BRIDGE=((788, 236), -1), DOWNTOWN=((-712, 20), -1)); REACH, NODE_V, GATE_V, DECK_V = 250, 84.0, 164.0, 46.0
NODE, ROADS, DECKS, SPOT = {}, {}, [], {}   # nodes: (x, z, height). Roads: a, b, half width, line, h, oneway
def road(name, a, b, hw, line, h, oneway=False): ROADS[name] = dict(a=a, b=b, hw=hw, line=line, h=h, oneway=oneway)
def piece(s0, s1, v):
    """along a carriageway, clockwise from s0 to s1"""
    k = np.arange(int(round(s0)), int(round(s1)) + 1) % LEN; return LINE[k] + OUT[k] * v, LINE_H[k]
for n, (p, side) in JUNCTIONS.items(): SPOT[n] = int(np.hypot(*(LINE - p).T).argmin())
ORDER = sorted(SPOT, key=SPOT.get)
for n in ORDER:
    s = SPOT[n]; side = JUNCTIONS[n][1]; h0 = LINE_H[s]; o = OUT[s]; c = LINE[s]; top = h0 + UP
    for tag, u, v in (("IN_A", -REACH, -OFF), ("IN_B", REACH, -OFF), ("OUT_A", REACH, OFF), ("OUT_B", -REACH, OFF)): NODE[n + "_" + tag] = (*ring(s + u, v), LINE_H[(s + u) % LEN])          # A: where the ramp leaves, B: where it joins
    NODE[n + "_I"] = (*(c - o * NODE_V), top); NODE[n + "_O"] = (*(c + o * NODE_V), top); NODE[n + "_GATE"] = (*(c + o * side * GATE_V), top)
    for tag, v, way in (("I", -1, 1), ("O", 1, -1)):         # way: +1 for the carriageway that runs clockwise
        for leaving in (True, False):
            u0 = -REACH * way if leaving else REACH * way; k = (s + u0) % LEN; end = np.array(NODE["%s_%s" % (n, tag)][:2]); t = TAN[int(k)] * way; toward = 1 if leaving else -1
            mid = ring(s + u0 * .46, v * 43); start = ring(s + u0, v * OFF); a = o * v + TAN[s] * way * 1.5 * toward
            pts = [start, mid, end]; L = curve(pts, heading(t), heading(a)) if leaving else curve(pts[::-1], heading(-o * v + TAN[s] * way * 1.5), heading(t))
            q = np.linspace(0, 1, len(L)); f = q if leaving else 1 - q; climb = smooth(.34, .96, f); base = LINE_H[np.round(s + u0 * (1 - f)).astype(int) % LEN]; H = base * (1 - climb) + top * climb
            a_, b_ = "%s_%s_%s" % (n, "IN" if v < 0 else "OUT", "A" if leaving else "B"), "%s_%s" % (n, tag); road("%s_%s_%s" % (n, tag, "off" if leaving else "on"), *((a_, b_) if leaving else (b_, a_)), RAMP, L, H, True)
    I, O, G = (np.array(NODE[n + q][:2]) for q in ("_I", "_O", "_GATE"))
    straight = lambda a, b: a + (b - a) * np.linspace(0, 1, int(np.hypot(*(b - a))) + 1)[:, None]
    L = straight(I, O); road(n + "_over", n + "_I", n + "_O", CROSS, L, np.full(len(L), top)); a = n + ("_O" if side > 0 else "_I"); L = straight(O if side > 0 else I, G); road(n + "_gate", a, n + "_GATE", CROSS, L, np.full(len(L), top))
    DECKS.append(dict(name=n, a=c - o * DECK_V, b=c + o * DECK_V, h=float(top), half=CROSS + 1.2))
for k, n in enumerate(ORDER):                # the carriageways: through each junction, and on to the next
    m = ORDER[(k + 1) % len(ORDER)]; s, e = SPOT[n], SPOT[m] + (LEN if k == len(ORDER) - 1 else 0)
    for name, a, b, v in (("in", "IN_A", "IN_B", -OFF), ("out", "OUT_A", "OUT_B", OFF)):
        L, h = piece(s - REACH, s + REACH, v); road(f"{n}_{name}", n + "_" + a, n + "_" + b, HALF, *((L, h) if v < 0 else (L[::-1], h[::-1])), True)
        L, h = piece(s + REACH, e - REACH, v); road(f"{n}_{m}_{name}" if v < 0 else f"{m}_{n}_{name}", *((n + "_IN_B", m + "_IN_A") if v < 0 else (m + "_OUT_B", n + "_OUT_A")), HALF, *((L, h) if v < 0 else (L[::-1], h[::-1])), True)
NAMES = list(ROADS)

# ---------------------------------------------------------------- the ground
TUNNEL = (int(np.hypot(*(LINE - (724, -330)).T).argmin()), int(np.hypot(*(LINE - (712, -120)).T).argmin()))      # from here to there along the ring
def shore(x):
    """the land ends here, south of the city; beyond it is the bay"""
    return np.interp(x, [-960, -820, -700, -600, -420, 420, 560, 680, 760, 960], [660, 640, 520, 455, 425, 425, 470, 540, 600, 610]) + 6 * np.sin(np.asarray(x) / 37)
_P = []                                     # x, z, height, half width
for n, R in ROADS.items():
    L, H, hw = R["line"], R["h"], R["hw"]; keep = np.ones(len(L), bool)
    if n.endswith("_over"): keep = abs(np.arange(len(L)) - (len(L) - 1) / 2) >= DECK_V - 5            # the bridge itself is not ground
    _P.append(np.stack([L[:, 0], L[:, 1], H, np.full(len(L), hw)], 1)[keep][::2])
P = np.concatenate(_P); _G = defaultdict(list)
for k, p in enumerate(P): _G[int(p[0] // 40), int(p[1] // 40)].append(k)
def _near(x, z):
    f, g = np.asarray(x, float).ravel(), np.asarray(z, float).ravel(); key = np.stack([f // 40, g // 40], 1).astype(int); order = np.lexsort(key.T)
    if not len(order): return
    cut = np.flatnonzero(np.any(np.diff(key[order], axis=0), axis=1)) + 1
    for ids in np.split(order, cut):
        c, d = key[ids[0]]; near = [k for i in range(-2, 3) for j in range(-2, 3) for k in _G.get((c + i, d + j), ())]
        if near: near = np.array(near); yield ids, near, np.hypot(f[ids, None] - P[None, near, 0], g[ids, None] - P[None, near, 1])
def edge(x, z):
    """metres beyond the edge of the nearest road; below zero on it"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); out = np.full(x.size, 60.0)
    for ids, near, d in _near(x, z): out[ids] = np.minimum(60, (d - P[near, 3]).min(1))
    return out.reshape(x.shape)
def room(x, z): return SHOULDER - edge(x, z)              # metres to the barrier for somebody on a road; below zero behind it
def across(x, z):
    """the nearest place along the ring, and how far outside it that is"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); q = np.stack([x.ravel(), z.ravel()], 1); k = np.empty(len(q), int); d = np.empty(len(q))
    for a in range(0, len(q), 4000): e = np.hypot(q[a:a + 4000, None, 0] - LINE[None, ::6, 0], q[a:a + 4000, None, 1] - LINE[None, ::6, 1]); j = e.argmin(1); k[a:a + 4000] = j * 6; d[a:a + 4000] = e[np.arange(len(j)), j]
    side = np.sign(((q - LINE[k]) * OUT[k]).sum(1)); return k.reshape(x.shape), (d * side).reshape(x.shape)
def land(x, z):
    """the country without its roads: as high as the ring near by, with hills in the east, level where the city lies, down to the bay"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); k, v = across(x, z); h = LINE_H[k] * np.where(v > 0, 1, 1 - .5 * smooth(40, 300, -v)) + 5 * np.sin(x / 71) * np.sin(z / 58 + 1) * smooth(25, 120, abs(v))
    hill = np.exp(-((x - 820) / 190) ** 2 - ((z + 230) / 260) ** 2) * 46; h = h + hill * smooth(28, 130, v) + hill * .5 * smooth(28, 110, -v)
    t = smooth(-6, 30, shore(x) - z); return h * t - 3 * (1 - t)
def _height(x, z):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); h = land(x, z).ravel()
    for ids, near, d in _near(x, z):
        e = np.maximum(d - P[near, 3] - 3, 0); w = 1 / (e * e + .5) ** 2 * np.exp(-(d / 9) ** 2 * .02); r = (w * P[near, 2]).sum(1) / w.sum(1); t = smooth(4, 44, (d - P[near, 3]).min(1)); h[ids] = r * (1 - t) + h[ids] * t
    return h.reshape(x.shape)
HC = 8.0; HX, HZ = np.arange(X0, X1 + 1, HC), np.arange(Z0, Z1 + 1, HC); HG = np.round(_height(*np.meshgrid(HX, HZ)) * 128) / 128
def height(x, z):
    """the ground as the game has it: known every 8 m, and straight in between"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); a = np.clip((x - X0) / HC, 0, len(HX) - 1.001); b = np.clip((z - Z0) / HC, 0, len(HZ) - 1.001); i, j = a.astype(int), b.astype(int); a = a - i; b = b - j
    return (HG[j, i] * (1 - a) + HG[j, i + 1] * a) * (1 - b) + (HG[j + 1, i] * (1 - a) + HG[j + 1, i + 1] * a) * b

if __name__ == "__main__":
    from PIL import Image, ImageDraw, ImageFont
    K = 1.0; W, H = int((X1 - X0) * K), int((Z1 - Z0) * K); S = 2; im = Image.new("RGB", (W * S, H * S), (30, 44, 40)); d = ImageDraw.Draw(im); T = lambda L: [((x - X0) * K * S, (z - Z0) * K * S) for x, z in L]
    F = lambda n: ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", n * S)
    d.polygon(T([(X0, 640), (-820, 600), (-640, 470), (-420, 400), (-100, 410), (150, 405), (400, 420), (560, 470), (680, 560), (800, 600), (X1, 590), (X1, Z1), (X0, Z1)]), fill=(20, 44, 84))
    for x in (-400, -285, -140, 0, 120, 255, 380): d.line(T([(x, -340), (x, 350)]), fill=(86, 92, 112), width=12 * S)
    for z in (-340, -225, -110, 20, 145, 250, 350): d.line(T([(-400, z), (380, z)]), fill=(86, 92, 112), width=12 * S)
    d.line(T([(214, 154), (214, 768)]), fill=(214, 80, 62), width=14 * S)
    d.line(T([(-420, -790), (440, -790)]), fill=(70, 74, 88), width=30 * S); d.line(T([(-400, -790), (420, -790)]), fill=(230, 230, 235), width=2 * S)       # the runway to come
    for a, b in (((-548, 20), (-400, 20)), ((624, 250), (380, 250))): d.line(T([a, b]), fill=(120, 220, 150), width=7 * S)
    for wide, c in ((4, (12, 12, 18)), (0, None)):
        for n, R in ROADS.items(): col = c or ((255, 200, 80) if R["hw"] == HALF else (120, 220, 255) if R["hw"] == RAMP else (240, 240, 245)); d.line(T(R["line"]), fill=col, width=int((R["hw"] * 2 + wide) * K * S), joint="curve")
    def label(x, z, t, size=20, c=(255, 255, 255)): p = T([(x, z)])[0]; d.text(p, t, font=F(size), fill=c, anchor="mm", stroke_width=3 * S, stroke_fill=(10, 12, 20))
    label(-10, -40, "THE CITY", 34); label(250, -760, "AIRPORT (next)", 24, (190, 200, 220)); label(300, -560, "AIRPORT EXIT"); label(560, 215, "BRIDGE EXIT"); label(-540, -20, "DOWNTOWN EXIT"); label(330, 700, "BRIDGE TO THE HILLSIDE", 18, (255, 150, 130)); label(560, -300, "HILLS, TUNNEL", 18, (200, 220, 200)); label(-230, 510, "BAY STRAIGHT", 18, (170, 200, 240)); label(-330, -655, "1 KM STRAIGHT", 14, (255, 220, 140))
    im.resize((W, H), Image.LANCZOS).save(sys.argv[1]); print("ring", LEN, "m")
    for n, R in ROADS.items():
        L = R["line"]; t = tangents(L); a = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); c = np.convolve(np.gradient(a), np.ones(9) / 9, "same")[5:-5]; g = np.gradient(R["h"]); print(f"{n:22} {len(L):4} m  grade {abs(g).max() * 100:4.1f}%  tightest {1 / max(abs(c).max(), 1e-4):6.1f} m  height {R['h'].min():.0f}..{R['h'].max():.0f}  off by {abs(height(*L.T) - R["h"]).max():.2f}")
