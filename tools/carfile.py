"""Reads the vehicles that tools/gen_car.py wrote: triangles in metres, corners anticlockwise from the front."""
import os, struct
import numpy as np
from mesh import MATS
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
D = open(ROOT + "/assets/data/cars.bin", "rb").read(); BITS = open(ROOT + "/assets/data/carbits.bin", "rb").read()
H = struct.unpack(">14I", D[:56]); NCH = H[1]; OCH, OMR, OBA, OVE, OIX, OWH = H[6:12]
names = [l.split("=")[0].strip() for l in open(ROOT + "/tools/gen_car.py") if l.startswith("    ") and "=dict(front=" in l]; N = len(names)
P = {}
exec("k = 0\n" + "\n".join("P['%s'] = %s" % tuple(e.strip().split(" = ")) for l in open(ROOT + "/src/car_parts.h") if "PIECE_NEAR" in l for e in l[l.index("{") + 1:l.index("}")].split(",") if "=" in e)); NP = P["PIECES"]
WHERE = struct.unpack(">%dI" % (N * NP + 1), BITS[OWH:OWH + 4 * (N * NP + 1)])
RIG, DRUM, WHEEL = N * 2, N * 2 + 1, N * 2 + 2

def _batch(G, V, X, v, i, n, c, mat, out):
    q = [struct.unpack(">3hH3hH4B4B4h", G[V + (v + (j >> 1)) * 32:][:32]) for j in range(n)]
    C = [((q[j][0:3], q[j][4:7])[j & 1], q[j][3 + 4 * (j & 1)], q[j][8 + 4 * (j & 1)], (q[j][16:18], q[j][18:20])[j & 1]) for j in range(n)]; strip = []
    for x in struct.unpack(">%dH" % c, G[X + i * 2:X + (i + c) * 2]):
        if x & 0x8000: strip = []
        strip.append(x & 0x7fff)
        if len(strip) > 2: t = strip[-3:]; out.append((mat, [C[j] for j in (t if len(strip) & 1 else (t[1], t[0], t[2]))]))

def normal(n): s = lambda v, b: v - (1 << b) if v >> b - 1 else v; return np.array((s(n >> 11, 5) / 15.5, s(n >> 5 & 63, 6) / 31.5, s(n & 31, 5) / 15.5))

def resident(model):
    """a model that is always in memory: [(material, three corners (position, normal, grey, texel))]"""
    m0, mn = struct.unpack(">HH", D[OCH + model * 60 + 52:OCH + model * 60 + 56]); out = []
    for k in range(m0, m0 + mn):
        mat, tag, bn, bh, bl = struct.unpack(">BBHHH", D[OMR + k * 8:OMR + k * 8 + 8])
        for b in range(bh << 16 | bl, (bh << 16 | bl) + bn): _batch(D, OVE, OIX, *struct.unpack(">IIHH", D[OBA + b * 12:OBA + b * 12 + 12]), (MATS[mat], tag & 63), out)
    return out

def piece(v, k):
    at, end = WHERE[v * NP + k], WHERE[v * NP + k + 1]; out = []
    if at == end: return out
    n, a, b, c = struct.unpack(">4H", BITS[at:at + 8])
    for j in range(n):
        mat, tag, bn, b0 = BITS[at + 8 + 4 * j:at + 12 + 4 * j]
        for q in range(b0, b0 + bn): vv, i, nv, ni = struct.unpack(">4H", BITS[at + a + 8 * q:at + a + 8 * q + 8]); _batch(BITS, at + b, at + c * 2, vv, i, nv, ni, ("stripe" if mat == 250 else "graphic" if mat == 251 else MATS[mat], tag & 63), out)
    return out

def points(T): return np.array([[c[0] for c in t] for _, t in T], float).reshape(-1, 3, 3) / 64
def measures(v): c = OCH + v * 2 * 60; return struct.unpack(">3f", D[c:c + 12]) + struct.unpack(">HH", D[c + 56:c + 60])        # axles, half the track, wheel's radius in mm, a trike

OPEN = [[float(x) for x in l.replace("f", "").replace("{", "").replace("}", "").strip().rstrip(",").split(",")] for l in open(ROOT + "/src/car_sizes.h").read().split("CAR_OPEN[] = {\n")[1].split("\n};")[0].splitlines()]
PART, OVER = 16, 32                         # added to the tags of what the shops bolted on, and to those of thin sheets

def hinged(T, v, tag, how):
    """the triangles of a lid or a door, opened"""
    dx, dy, dz, hy, hz, ty, tz, up, _, back = OPEN[v]; at, ang, ax = {4: ((0, hy, hz), -how * .95, 0), 5: ((0, ty, tz), how * (1.1 if back == 0 else 1.2), 0), 7: ((dx, dy, dz), how * (1.0 if up else -1.05), 0 if up else 1), 8: ((-dx, dy, dz), how * (1.0 if up else 1.05), 0 if up else 1)}[tag]
    c, s = np.cos(ang), np.sin(ang); M = np.array([[1, 0, 0], [0, c, -s], [0, s, c]]) if ax == 0 else np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]); at = np.array(at) * 64
    return [(m, [(tuple(M @ (np.array(p[0]) - at) + at), *p[1:]) for p in q]) for m, q in T]

def dressed(v, front=None, rear=None, skirt=None, flare=None, far=False, drop=(), rim=0, wide=0, open=0, sound=0, **more):
    """a vehicle on its wheels with parts by name, as front=3 or wing=1. open: 1 the doors, 2 the hood, 4 the trunk"""
    more.update({k: w for k, w in dict(front=front, rear=rear, skirt=skirt, flare=flare).items() if w is not None}); drop = set(drop) | ({9} if "head" in more else set()) | ({10} if "tail" in more else set()) | ({1} if "mirror" in more else set()) | ({2} if "exhaust" in more or "rear" in more else set()) | ({3} if "wing" in more else set()) | ({4} if "hood" in more else set()) | ({5} if "trunk" in more and OPEN[v][9] == 0 else set()) | ({6} if open & 1 else set())
    T = [t for t in (resident(v * 2 + 1) if far else piece(v, 0)) if t[0][1] not in drop]
    if "decal" in more:
        n = more.pop("decal"); T += [((m[0], m[1] + OVER), c) for n in ([n, 3 + flare * 2 + n - 1] if n and flare is not None else [n]) for m, c in piece(v, P["PIECE_DECAL"] + n) if m[1] not in drop]
    lid = {"hood": 4, "trunk": 5, "scoop": 4 if not OPEN[v][8] else 5, "wing": 5 if OPEN[v][9] == 0 else 0}
    for k, w in more.items(): T += [((m[0], (m[1] or lid.get(k, 0)) + (OVER if k in ("head", "tail") else PART)), c) for m, c in piece(v, P["PIECE_" + k.upper()] + w)]
    S = lambda n: [((m[0], m[1] + PART * 4), c) for m, c in piece(v, P["PIECE_SHOW"] + n)]
    if open & 1: T += S(0) + S(1)
    if open & 2: T += S(2)
    if open & 4: T += S(3)
    if open & 6: T += [t for t in S(4) if open & (2 if t[0][1] & 15 == 4 else 4)] + (S(5) if open & (4 if OPEN[v][8] else 2) else []) + (S(5 + sound) if sound and open & (2 if OPEN[v][8] else 4) else [])
    for tag, bit in ((4, 2), (5, 4), (7, 1), (8, 1)):
        if open & bit: M = [t for t in T if t[0][1] & 15 == tag]; T = [t for t in T if t[0][1] & 15 != tag] + hinged(M, v, tag, 1)
    a0, a1, half, rad, trike = measures(v); rad /= 1000; w_ = 1 + .28 * wide + (.25 if rad > .37 else 0); half += .075 if flare is not None else 0; W = resident(WHEEL + rim + 9)
    for w in range(3 if trike else 4):
        s = -1 if w & 1 else 1; o = a1 if w > 1 else a0; x = -.1 * w_ if trike and w == 2 else half
        for m, c in W: T.append((m, [(tuple((np.array(q[0]) / 64 * [s * w_, rad / .31, s * rad / .31] + [s * x, rad, o]) * 64), q[1], q[2], q[3]) for q in c]))
    return T
