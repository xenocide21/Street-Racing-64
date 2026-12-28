"""The plan of the drift grounds: a parking garage with four levels, a stadium and a container yard, side by side in one world. What is solid
on which level, the ramps between them, and the routes of the races. tools/gen_drift.py builds it all; run this file for a drawing.
Metres; x is east, z is south, y is up."""
import math
import multiprocessing as mp
import numpy as np

X0, X1, Z0, Z1 = -256.0, 384.0, -112.0, 112.0
LEVELS, STOREY, STRIDE = 4, 4.0, X1 - X0          # what is solid on level k lies k * STRIDE farther east in the file's lists, so that one list does for all
rects = [[] for _ in range(LEVELS)]; circles = [[] for _ in range(LEVELS)]         # (x0, z0, x1, z1) and (x, z, r)

# ---------------------------------------------------------------- the garage
GX = -160.0; HX, HZ = 64.0, 36.0                                # its middle, and half its size
ISLES = {"a": (-48.0, -12.0), "b": (12.0, 48.0)}; ISLE_Z = 9.5     # two blocks of parked cars, with lanes all round
RAMP_W = 4.5                                                     # a ramp leads from the west end of a block up to its east end; half its width
RAMPS = {0: "a", 1: "b", 2: "a"}                                 # which block the ramp up from each level is in
def ramp(k): w = ISLES[RAMPS[k]][0]; return GX + w + 2, GX + w + 34       # its foot and its head
CX, CR, CW, CORE, OPEN = GX + HX + 14.0, 14.0, 4.75, 9.0, math.radians(46)      # the spiral: middle, radius, half its width, its core; it is level this far either side of west
GAP = 13.2                                                     # half the opening to it in the east wall
CAR_L, CAR_W, BAY = 4.4, 1.9, 2.75
parked = [[] for _ in range(LEVELS)]                            # x, z, heading, a number to pick its colour by
_r = np.random.default_rng(5)

def spiral(k):
    """the way up from level k: x, z, y, half the width"""
    n = 40; out = []
    for t in np.linspace(0, 1, n + 1): a = OPEN + (2 * math.pi - 2 * OPEN) * t; out.append((CX - CR * math.cos(a), -CR * math.sin(a), STOREY * (k + t), CW))
    return out
DECKS = [[(ramp(k)[0], 0.0, STOREY * k, RAMP_W), (ramp(k)[1], 0.0, STOREY * (k + 1), RAMP_W)] for k in range(3)] + [spiral(k) for k in range(3)]

for k in range(LEVELS):
    R = rects[k]; W = 1.0
    D = 5.0                                                    # deeper than they look, or a parked car could push a fast one out through them
    R += [(GX - HX - D, -HZ - D, GX + HX + D, -HZ), (GX - HX - D, HZ, GX + HX + D, HZ + D), (GX - HX - D, -HZ, GX - HX, HZ), (GX + HX, -HZ, GX + HX + D, -GAP), (GX + HX, GAP, GX + HX + D, HZ)]
    circles[k] += [(CX, 0.0, CORE)]
    if k == LEVELS - 1:                                        # at the top nothing leads on up, and at the bottom nothing on down
        a = OPEN + .10; circles[k] += [(CX - r * math.cos(a), -r * math.sin(a), 1.2) for r in (10.5, 12.5, 14.5, 16.5, 18.5)]
    if k == 0: a = OPEN + .10; circles[k] += [(CX - r * math.cos(a), r * math.sin(a), 1.2) for r in (10.5, 12.5, 14.5, 16.5, 18.5)]
    for name, (a, b) in ISLES.items():
        a, b = GX + a, GX + b; up = RAMPS.get(k) == name; down = RAMPS.get(k - 1) == name
        if up or down:
            f, h = ramp(k if up else k - 1); R += [(f, -RAMP_W - .5, h, -RAMP_W), (f, RAMP_W, h, RAMP_W + .5), (h, -RAMP_W - .5, h + .5, RAMP_W + .5) if up else (f - .5, -RAMP_W - .5, f, RAMP_W + .5)]
            rows = ((-RAMP_W - .7 - CAR_L / 2, math.pi), (RAMP_W + .7 + CAR_L / 2, 0)); lo, hi = f + 1.5, h - 1.5
        else: rows = ((-2.6, 0), (2.6, math.pi)); lo, hi = a, b
        for z, h in rows:
            n = int((hi - lo) / BAY)
            for i in range(n):
                if _r.random() < (.72 if k < 3 else .4): parked[k].append((lo + (hi - lo - n * BAY) / 2 + BAY * (i + .5), z, h, int(_r.integers(99))))
        for x in np.linspace(a + 1, b - 1, 4) if k < 3 else ():
            for z in ((-ISLE_Z + .2, ISLE_Z - .2) if up or down else (0,)): circles[k].append((x, z, .55))
    for z, h in ((-HZ + 2.6, 0), (HZ - 2.6, math.pi)):          # and along the walls
        n = int((2 * HX - 34) / BAY)
        for i in range(n):
            if _r.random() < (.62 if k < 3 else .3): parked[k].append((GX - n * BAY / 2 + BAY * (i + .5), z, h, int(_r.integers(99))))
    for x, z, h, _ in parked[k]: R.append((x - CAR_W / 2, z - CAR_L / 2, x + CAR_W / 2, z + CAR_L / 2))

# ---------------------------------------------------------------- the stadium
SX, AX, AZ, AR = 70.0, 62.0, 42.0, 36.0                       # its middle, half the arena, and how round its corners are
def arena(d=0.0, step=4.0):
    """the edge of the arena, d metres farther out, clockwise on a map from the middle of the north side"""
    r = AR + d; x, z = AX - AR, AZ - AR; P = [(0, -z - r)]; 
    for sx, sz, a0 in ((1, -1, -90), (1, 1, 0), (-1, 1, 90), (-1, -1, 180)):
        n = max(3, int(round(r * math.pi / 2 / step))); P += [(sx * x + r * math.cos(math.radians(a0 + 90 * i / n)), sz * z + r * math.sin(math.radians(a0 + 90 * i / n))) for i in range(n + 1)]
    return [(SX + a, b) for a, b in P + P[:1]]
_e = np.array(arena()); _n = np.diff(_e, axis=0)
for (x, z), (dx, dz) in zip(_e[:-1], _n):                       # round things as large as this behind the edge make it smooth
    l = math.hypot(dx, dz)
    if l > .5:
        for t in np.arange(0, l, 3.0): circles[0].append((x + dx * t / l + dz / l * 9, z + dz * t / l - dx / l * 9, 9.0))
STATUE = (SX, 0.0, 5.5); KERBS = [(SX - 33.0, 0.0, 3.2), (SX + 33.0, 0.0, 3.2)]          # the cockerel, and two rings of tires
circles[0] += [STATUE, *KERBS]

# ---------------------------------------------------------------- the container yard
DX = 270.0; YX, YN, YS = 80.0, -56.0, 66.0                       # its middle, half its width, its north fence and the quay
BW, BD = 24.6, 9.9                                               # a block: two containers long, four wide
BLOCKS = [(DX + x, z, h) for x, z, h in ((-57, -37, 3), (-20, -37, 4), (20, -37, 2), (57, -37, 3), (-57, -10, 4), (-20, -10, 2), (57, -10, 4), (-57, 17, 2), (-20, 17, 3), (20, 17, 3), (57, 17, 2))]
CRANES = [DX - 40.0, DX + 34.0]
MAST = (DX + 20.0, -10.0, 2.2)          # and a lamp mast to go round
LEGS = [(x + a, z) for x in CRANES for a in (-9.0, 9.0) for z in (39.0, 59.0)]
rects[0] += [(DX - YX - 1, YN - 1, DX + YX + 1, YN), (DX - YX - 1, YS, DX + YX + 1, YS + 1), (DX - YX - 1, YN, DX - YX, YS), (DX + YX, YN, DX + YX + 1, YS)]
rects[0] += [(x - BW / 2, z - BD / 2, x + BW / 2, z + BD / 2) for x, z, _ in BLOCKS] + [(x - .8, z - .8, x + .8, z + .8) for x, z in LEGS]; circles[0].append(MAST)

# ---------------------------------------------------------------- how high the ground is for somebody at height y
def level(y): return max(0, min(LEVELS - 1, int((y + 1.5) / STOREY)))
def on_deck(x, z, y):
    best = None
    for d in DECKS:
        for a, b in zip(d, d[1:]):
            vx, vz = b[0] - a[0], b[1] - a[1]; t = ((x - a[0]) * vx + (z - a[1]) * vz) / (vx * vx + vz * vz)
            if (t < 0 and a is d[0]) or (t > 1 and b is d[-1]) or t < -.3 or t > 1.3: continue
            t = max(0, min(1, t)); h = a[2] + (b[2] - a[2]) * t; r = math.hypot(x - a[0] - vx * t, z - a[1] - vz * t)
            if r < a[3] and abs(h - y) < 1.8 and (best is None or a[3] - r > best[1]): best = (h, a[3] - r)
    return best
def surface(x, z, y): d = on_deck(x, z, y); return d[0] if d else STOREY * level(y) if x < CX + 20 else 0.0
def room(x, z, y):
    """how far it is to the nearest solid thing"""
    d = on_deck(x, z, y)
    if d: return d[1]
    k = level(y) if x < CX + 20 else 0; m = 99.0
    for a, b, c, e in rects[k]: m = min(m, math.hypot(max(a - x, 0, x - c), max(b - z, 0, z - e)))
    for a, b, r in circles[k]: m = min(m, math.hypot(x - a, z - b) - r)
    return m

# ---------------------------------------------------------------- the routes
def curve(P, step=1.0):
    """a smooth line through points; the way it points at each comes from its neighbours"""
    P = np.array(P, float); n = len(P); d = np.linalg.norm(np.diff(P, axis=0), axis=1); T = np.zeros_like(P); T[0], T[-1] = (P[1] - P[0]) / d[0], (P[-1] - P[-2]) / d[-1]
    for k in range(1, n - 1): v = (P[k] - P[k - 1]) / d[k - 1] ** 2 + (P[k + 1] - P[k]) / d[k] ** 2; T[k] = v / np.linalg.norm(v)
    out = []
    for k in range(n - 1): t = np.linspace(0, 1, max(2, int(d[k] * 2)) + 1)[:-1, None]; a, b = P[k], P[k + 1]; m = d[k] * 1.05; out.append((2 * t**3 - 3 * t**2 + 1) * a + (t**3 - 2 * t**2 + t) * m * T[k] + (-2 * t**3 + 3 * t**2) * b + (t**3 - t**2) * m * T[k + 1])
    L = np.concatenate(out + [P[-1:]]); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]); u = np.linspace(0, s[-1], int(round(s[-1] / step)) + 1)
    return np.stack([np.interp(u, s, L[:, 0]), np.interp(u, s, L[:, 1])], 1)

# in the garage, from its middle: lanes round the blocks. N and S: the north and the south lane, W and E the ends, M the lane between the blocks
N_, S_, W_, E_ = -20.0, 20.0, -56.0, 56.0
def spiral_up(turns=1):
    c = CX - GX; p = [(47, 14), (57, 5)]
    for _ in range(turns): p += [(c + CR * math.cos(math.radians(a)), -CR * math.sin(math.radians(a))) for a in range(150, -151, -30)] + ([(c - CR, 0)] if _ < turns - 1 else [])
    return p + [(57, -5), (47, -14)]
def spiral_down(turns=1): return [(x, z) for x, z in spiral_up(turns)[::-1]]
def rise(k): f, h = ramp(k); return [(f - GX + 5, 0), (f - GX + 16, 0), (h - GX - 5, 0)]
def bow(x, z, d): return [(x, z * 20), (x + 7 * d, z * 17), (x + 10 * d, z * 10), (x + 7 * d, z * 3), (x, 0)]      # half a circle from a lane (z -1: the north one) round the end of a block to its ramp
NE, SE = [(44, N_ + 1), (53, -12), (E_ - 1, 0)], [(53, 12), (44, S_ - 1)]; SW, NW = [(-44, S_ - 1), (-53, 12), (W_ + 1, 0)], [(-53, -12), (-44, N_ + 1)]
DOWN_M, UP_M = [(12, N_ + 1), (1, -10), (-1, 10), (-12, S_ - 1)], [(12, S_ - 1), (1, 10), (-1, -10), (-12, N_ + 1)]          # through the lane between the blocks
G = {
    # figures of eight round both blocks, on the ground floor
    "GROUND_FLOOR": (0, [(-46, S_ + 1), (-28, S_), (0, S_), (28, S_), *SE[::-1], *NE[::-1], (28, N_), *DOWN_M, (-28, S_), *SW, *NW, (-28, N_), (-12, N_ + 1), (-1, -10), (1, 10), (12, S_ - 1), (28, S_), *SE[::-1], *NE[::-1], (28, N_), *DOWN_M, (-28, S_), *SW, *NW, (-28, N_), (0, N_), (30, N_)]),
    # up the straight ramps, a loop on every level, to the roof
    "TICKET": (0, [(34, N_), (0, N_), (-28, N_), *bow(-46, -1, -1), *rise(0), (-8, 1), (0, 8), (12, S_ - 1), (28, S_), *SE[::-1], *NE[::-1], (28, N_), *bow(14, -1, -1), *rise(1), *bow(46, 1, 1)[::-1], (28, S_), (0, S_), (-28, S_), *bow(-46, 1, -1), *rise(2), (-8, -1), (0, -8), (12, N_ + 1), (28, N_), *NE, *SE, (28, S_), (0, S_), (-34, S_)]),
    # the spiral to the first floor, round a block, and on to the roof
    "ROOFTOP": (0, [(-46, S_), (-28, S_), (0, S_), (20, S_), (36, S_ - 1), *spiral_up(1), (28, N_), *DOWN_M[:-1], (2, 14), (14, S_), (28, S_), *spiral_up(2), (28, N_), (0, N_), (-28, N_), *NW[::-1], *SW[::-1], (-28, S_), (-12, S_ - 1), (-1, 10), (1, -10), (12, N_ + 1), (34, N_)]),
    # from the roof down the spiral to the ground, without a break
    "SHOWSTOPPER": (3, [(-46, N_), (-28, N_), (0, N_), (20, N_), (36, N_ + 1), *spiral_down(3), (28, S_), *UP_M, (-28, N_), *NW[::-1], *SW[::-1], (-28, S_), (0, S_), (34, S_)]),
    # from the roof down the straight ramps
    "AVALANCHE": (3, [(40, S_), (28, S_), (12, S_ - 1), (0, 8), (-8, 1), *rise(2)[::-1], *bow(-46, -1, -1)[::-1], (-28, N_), (0, N_), (28, N_), *bow(46, -1, 1), *rise(1)[::-1], *bow(14, 1, -1)[::-1], (28, S_), *SE[::-1], *NE[::-1], (28, N_), (12, N_ + 1), (0, -8), (-8, -1), *rise(0)[::-1], *bow(-46, 1, -1)[::-1], (-28, S_), (0, S_), (34, S_)]),
    # the first drift boss: up a level by the spiral, down again by the ramp
    "NIGHT_SHIFT": (0, [(-46, S_), (-28, S_), (0, S_), (20, S_), (36, S_ - 1), *spiral_up(1), (28, N_), (12, N_ + 1), (0, -8), (-8, -1), *rise(0)[::-1], *bow(-46, 1, -1)[::-1], (-28, S_), (-12, S_ - 1), (-1, 10), (1, -10), (12, N_ + 1), (28, N_), *NE, *SE, (28, S_), (0, S_), (-34, S_)]),
}
def rep(p, n, last): return (p * n) + last
B = {       # in the stadium, from its middle
    "CENTRE_RING": rep([(-20, 32), (4, 33), (34, 27), (50, 0), (34, -27), (0, -22), (-14, 0), (0, 15), (17, 0), (0, -17), (-34, -28), (-51, 0), (-38, 28)], 2, [(-20, 32), (4, 33), (30, 30)]),                 # rings round the cockerel
    "EIGHTS": rep([(-8, 24), (10, 14), (18, -2), (30, -15), (49, 0), (33, 17), (17, 4), (4, -15), (-12, -10), (-19, 2), (-33, 16), (-49, 0), (-33, -17), (-17, -4), (-15, 14)], 3, [(-8, 26), (10, 31), (30, 31)]),        # eights round the tires
    "BIG_OVAL": rep([(-14, 33), (6, 34), (28, 32), (49, 14), (49, -14), (28, -32), (0, -34), (-28, -32), (-46, -22), (-33, -11), (-19, 0), (-27, 13), (-26, 26)], 2, [(-14, 33), (6, 34), (28, 32), (49, 14), (49, -14), (28, -32), (0, -34), (-20, -33)]),
    "SNAKE_PIT": rep([(-30, -31), (-6, -30), (4, -16), (18, -8), (26, 10), (38, 14), (50, 0), (44, -20), (24, -32), (8, -26), (-12, -12), (-20, 4), (-32, 16), (-50, 2), (-46, -20)], 2, [(-30, -31), (-6, -32), (24, -32)]),
    "RODEO": rep([(20, 33), (-6, 31), (-15, 13), (-22, -14), (-36, -20), (-53, -2), (-36, 19), (-15, 4), (-2, -19), (16, -14), (21, 3), (33, 14), (47, 2), (38, -10), (26, -21), (30, -35), (47, -33), (57, -14), (56, 8), (44, 28)], 2, [(20, 33), (-10, 33), (-30, 30)]),
    "EARTHQUAKE": rep([(-30, 30), (0, 32), (18, 14), (14, -10), (-6, -17), (-18, 0), (-4, 17), (18, 12), (33, 13), (46, 0), (33, -14), (10, -24), (-24, -26), (-46, -18), (-52, 6)], 3, [(-30, 30), (0, 34), (30, 31)]),
}
D = {       # in the yard, from its middle: lanes x -74, -38, 0, 38, 74; z -23.5 and 3.5, and the quay from 24 to 64
    "HARBOUR": [(-68, 32), (-40, 31), (-14, 32), (0, 20), (0, 6), (14, -8), (32, -12), (40, -4), (40, 14), (48, 30), (64, 36), (66, 50), (44, 52), (16, 48), (-6, 40), (-34, 31), (-40, 18), (-40, 0), (-30, 3.5), (-12, 3.5), (2, 12), (0, 26), (16, 48), (44, 52), (66, 50), (62, 34), (42, 28), (40, 8), (24, -8), (4, -10), (0, 4), (-2, 24), (-18, 48), (-54, 50)],
    "SERPENT_STACKS": [(70, 40), (48, 50), (16, 48), (-4, 34), (0, 16), (-8, 3.5), (-28, 3.5), (-40, -4), (-40, -18), (-28, -23.5), (-8, -23.5), (8, -16), (22, -4), (34, 2), (41, 16), (34, 31), (12, 32), (-14, 32), (-34, 30), (-40, 16), (-48, 3.5), (-66, 1), (-74.5, -10), (-66, -22), (-40, -23.5), (-20, -23.5), (0, -22), (18, -8), (4, 0), (0, 16), (8, 30), (34, 32), (60, 34), (64, 50), (40, 50), (10, 50), (-20, 50)],
    "LOOSE_LOAD": rep([(-60, 32), (-34, 31), (-8, 34), (18, 48), (44, 50), (66, 42), (56, 30), (30, 31), (4, 28), (-14, 48), (-48, 51), (-70, 44)], 3, [(-60, 32), (-34, 31), (0, 32)]),
    "FORKLIFT": [(14, 32), (34, 28), (39, 14), (33, -7), (22, -23), (8, -16), (8, -3), (20, 3), (32, -6), (28, -21), (12, -21), (3, -8), (0, 14), (-8, 31), (-28, 32), (-38, 18), (-38, -10), (-28, -23.5), (-6, -23.5), (16, -22), (33, -8), (39, 10), (46, 30), (62, 38), (62, 50), (40, 52), (14, 48), (-3, 34), (0, 14), (10, 0), (24, 3), (33, -8), (24, -22), (10, -19), (4, -6), (0, 14), (-10, 40), (-34, 50), (-62, 48)],
    "BALLET": [(-68, 50), (-44, 51), (-14, 48), (10, 40), (32, 32), (39, 16), (33, -7), (20, -23), (7, -14), (10, 1), (24, 2), (33, -10), (20, -24), (0, -23.5), (-26, -23.5), (-38, -12), (-38, 14), (-30, 30), (-8, 34), (16, 48), (48, 51), (66, 44), (60, 32), (42, 26), (38, 6), (24, -12), (6, -8), (0, 8), (-4, 28), (-24, 44), (-54, 50), (-70, 40), (-56, 31), (-30, 31), (0, 32), (30, 31)],
}
def solid(k): return np.array(rects[k]), np.array(circles[k])
SOLID = [solid(k) for k in range(LEVELS)]
def push(P, k, want):
    """moves points away from what is solid on that level"""
    R, C = SOLID[k]; x, z = P[:, :1], P[:, 1:]
    dx = x - np.clip(x, R[:, 0], R[:, 2]); dz = z - np.clip(z, R[:, 1], R[:, 3]); a = np.hypot(dx, dz); ex, ez = x - C[:, 0], z - C[:, 1]; b = np.hypot(ex, ez)
    D = np.concatenate([a, b - C[:, 2]], 1); X = np.concatenate([dx / (a + 1e-6), ex / (b + 1e-6)], 1); Z = np.concatenate([dz / (a + 1e-6), ez / (b + 1e-6)], 1); w = np.maximum(0, want - D)
    return np.stack([(X * w).sum(1), (Z * w).sum(1)], 1) / np.maximum(1, (w > 0).sum(1))[:, None]
def ease(L, k, want=4.8, tight=11.5):
    """no bend tighter than that where it can be helped, and room on both sides. The ramps stay as they are"""
    n = int(len(L) / 2); P = L[np.linspace(0, len(L) - 1, n + 1).round().astype(int)].copy(); P0 = P.copy(); ys = walk(P, k); lv = np.array([level(y) for y in ys]); fixed = np.array([on_deck(x, z, y) is not None for (x, z), y in zip(P, ys)]) if P[0, 0] < CX + 20 else np.zeros(len(P), bool)
    fixed[:3] = fixed[-3:] = True
    for turn in range(900):
        m = np.zeros_like(P); w = 3; mid = (P[2 * w:] + P[:-2 * w]) / 2 - P[w:-w]; half = np.linalg.norm(P[2 * w:] - P[:-2 * w], axis=1) / 2; sag = np.linalg.norm(mid, axis=1); over = np.clip(sag / (half ** 2 / (2 * tight) + .05) - 1, 0, 1) ** .5
        m[w:-w] += mid * over[:, None] * .22; m[1:-1] += ((P[2:] + P[:-2]) / 2 - P[1:-1]) * .06; m += (P0 - P) * .004
        for q in range(LEVELS):
            i = (lv == q) & ~fixed
            if i.any(): m[i] += push(P[i], q, want) * .5
        m[fixed] = 0; P += m
    return curve(P)
def walk(L, k):
    """the height all along a route"""
    y, out = STOREY * k, []
    for x, z in L: y = surface(x, z, y); out.append(y)
    return np.array(out)

PLACES = [(GX, G, 4.4), (SX, B, 5.0), (DX, D, 4.6)]; NAMES = [n for _, p, _ in PLACES for n in p]
def route(name):
    mid, way, half = next(q for q in PLACES if name in q[1]); k, p = way[name] if mid == GX else (0, way[name]); return ease(curve([(mid + x, z) for x, z in p]), k), k, half
def routes():
    """name: the line, the level it begins on, how much room there is on either side"""
    with mp.Pool(4) as pool: return dict(zip(NAMES, pool.map(route, NAMES, chunksize=1)))

# ---------------------------------------------------------------- barriers in the stadium, set up anew for every race there
LANE = 6.4                                                      # from the middle of the way to the barriers
def islands(L, want=LANE, s=.5):
    """closed lines round all the floor that a route does not need, as far from it as that"""
    from scipy.ndimage import distance_transform_edt, gaussian_filter
    X, Z = np.arange(SX - AX - 4, SX + AX + 4, s), np.arange(-AZ - 4, AZ + 4, s); on = np.ones((len(Z), len(X)), bool)
    fine = np.concatenate([np.linspace(p, q, 4)[:-1] for p, q in zip(L, L[1:])]); on[np.round((fine[:, 1] - Z[0]) / s).astype(int), np.round((fine[:, 0] - X[0]) / s).astype(int)] = False
    F = gaussian_filter(distance_transform_edt(on) * s, 1.5) - want; pts = {}; segs = []
    for j in range(len(Z) - 1):
        for i in range(len(X) - 1):
            c = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]; v = [F[b, a] for a, b in c]
            if min(v) >= 0 or max(v) < 0: continue
            e = []
            for k in range(4):
                a, b = v[k], v[(k + 1) % 4]
                if (a >= 0) != (b >= 0): t = a / (a - b); P, Q = c[k], c[(k + 1) % 4]; e.append((tuple(sorted((P, Q))), (X[0] + s * (P[0] + (Q[0] - P[0]) * t), Z[0] + s * (P[1] + (Q[1] - P[1]) * t))))
            for m in range(0, len(e) - 1, 2): segs.append((e[m][0], e[m + 1][0])); pts.update(e[m:m + 2])
    near = {}
    for a, b in segs: near.setdefault(a, []).append(b); near.setdefault(b, []).append(a)
    out, seen = [], set()
    for a in near:
        if a in seen: continue
        line = [a]; seen.add(a)
        while (n := next((q for q in near[line[-1]] if q not in seen), None)) is not None: line.append(n); seen.add(n)
        out.append(np.array([pts[q] for q in line]))
    return out
PIECE = 3.0
def course(L):
    """the barriers for a route: runs of points a piece apart"""
    runs = []; edge = np.array(arena(0, 1.0)); by_wall = lambda q: np.linalg.norm(edge - q, axis=1).min() < 6.0
    def add(run, a, b):
        if len(run) < 3 or (len(run) < 10 and a is not None and b is not None and by_wall(a) and by_wall(b)): return
        for end, on in ((0, a), (-1, b)):                       # where the stands take over, the barriers run up to them
            if on is None or not by_wall(on): continue
            q = run[end]; e = edge[np.linalg.norm(edge - q, axis=1).argmin()]; m = max(1, int(round(np.linalg.norm(e - q) / PIECE))); more = [q + (e - q) * i / m for i in range(1, m + 1)]
            run[:] = more[::-1] + run if end == 0 else run + more
        runs.append(np.array(run))
    for P in islands(L):
        P = np.vstack([P, P[:1]]); d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); n = int(round(d[-1] / PIECE))
        if n < 8: continue
        u = np.linspace(0, d[-1], n + 1); Q = np.stack([np.interp(u, d, P[:, 0]), np.interp(u, d, P[:, 1])], 1)
        inside = lambda x, z: math.hypot(max(abs(x - SX) - (AX - AR), 0), max(abs(z) - (AZ - AR), 0)) < AR
        ok = [inside(*q) and not by_wall(q) and all(math.hypot(q[0] - x, q[1] - z) > r + 1.2 for x, z, r in (STATUE, *KERBS)) for q in Q]
        if not all(ok): i = ok.index(False); Q, ok = np.vstack([Q[i:-1], Q[:i + 1]]), ok[i:-1] + ok[:i + 1]          # a loop begins where it is broken
        run, was = [], None
        for q, o in zip(Q, ok):
            if o: run.append(q)
            else: add(run, was, q); run, was = [], q
        add(run, was, None)
    return runs

if __name__ == "__main__":
    from PIL import Image, ImageDraw
    ROUTES = routes(); K = 3; W, H = int((X1 - X0) * K), int((Z1 - Z0) * K); sheets = []
    for n, (name, (L, k, half)) in enumerate(ROUTES.items()):
        ys = walk(L, k); gap = np.array([room(x, z, y) for (x, z), y in zip(L, ys)]); h = np.unwrap(np.arctan2(*np.gradient(L, axis=0).T)); bend = np.abs(np.convolve(np.gradient(h), np.ones(5) / 5, "same")); bad = [(round(x - (GX if x < CX + 20 else SX if x < 160 else DX), 1), round(z, 1), round(y, 1), round(g, 1)) for (x, z), y, g in zip(L, ys, gap) if g < 2.4]
        print("%-15s %5d m  levels %s to %s  least room %.1f  tightest radius %.0f" % (name, len(L), k, level(ys[-1]), gap.min(), 1 / bend[4:-4].max()), bad[::6][:6])
        im = Image.new("RGB", (W, H), (30, 32, 40)); d = ImageDraw.Draw(im); T = lambda x, z: ((x - X0) * K, (z - Z0) * K)
        for q in range(LEVELS):
            for a, b, c, e in rects[q]: d.rectangle([*T(a, b), *T(c, e)], fill=(90 + 30 * q, 90, 110) if q == k or x > -60 else None, outline=(120, 120, 140))
            for a, b, r in circles[q]: d.ellipse([*T(a - r, b - r), *T(a + r, b + r)], outline=(150, 150, 170))
        for D_ in DECKS: d.line([T(p[0], p[1]) for p in D_], fill=(60, 70, 90), width=int(2 * D_[0][3] * K))
        for (p, q, y) in zip(L, L[1:], ys): d.line([T(*p), T(*q)], fill=[(90, 200, 255), (120, 255, 120), (255, 220, 90), (255, 110, 110)][level(y)], width=3)
        d.ellipse([T(*L[0])[0] - 6, T(*L[0])[1] - 6, T(*L[0])[0] + 6, T(*L[0])[1] + 6], fill=(255, 255, 255)); c = {0: (0, 170 * K), 1: (100, 0)}; x0 = (GX - 70 if n < 6 else SX - 72 if n < 12 else DX - 84) - X0
        im = im.crop((int(x0 * K), int(38 * K), int((x0 + 168) * K), int((38 + 146) * K))); ImageDraw.Draw(im).text((8, 8), name); sheets.append(im)
    w, h = sheets[0].size; o = Image.new("RGB", (w * 4, h * 5))
    for n, s in enumerate(sheets): o.paste(s, (n % 4 * w, n // 4 * h))
    o.save("/tmp/drift_plan.png"); print(o.size, [len(r) for r in rects], [len(c) for c in circles])
