"""The highway, in one world with the city: run by convert.py, in its names. The N64 game's map of the highway has the ring where it lies round the city; what is
new here are the two roads between them and the land in between, which there is a change of area."""
from highway_plan import ROADS, HX, HZ, ring, across, edge, shore, smooth, SPOT, REACH, LEN, LINE, tangents, NODE
from roads import curve
hw = open(SRC + "/assets/data/highway.bin", "rb").read(); hh_ = struct.unpack(">24I", hw[:96]); ho = struct.unpack(">17I", hw[96:164]); X0, Z0 = struct.unpack(">2f", hw[88:96])
HT = (np.frombuffer(hw, ">i2", hh_[18] * hh_[19], ho[13]).reshape(hh_[19], hh_[18]) / 128).astype(float)
CT = (np.frombuffer(d, ">i2", h[18] * h[19], off[13]).reshape(h[19], h[18]) / 128).astype(float)
BOX = (-441.0, 421.0, -385.0, 372.0)                       # the city's own ground ends here
def city_h(x, z): a = np.clip((np.asarray(x, float) - x0) / 8, 0, h[18] - 1.001); b = np.clip((np.asarray(z, float) - z0) / 8, 0, h[19] - 1.001); i, j = a.astype(int), b.astype(int); a, b = a - i, b - j; return (CT[j, i] * (1 - a) + CT[j, i + 1] * a) * (1 - b) + (CT[j + 1, i] * (1 - a) + CT[j + 1, i + 1] * a) * b
# the two roads: from the city's gates to those of the highway
def link(p, hp, q, hq, name):
    L = curve([*p, q], hp, hq); g = ROADS[name]; s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(L, axis=0).T))]); a, b = float(city_h(*p[1])), float(g["h"][-1]); lo, hi = s[np.hypot(*(L - p[1]).T).argmin()] + 8, s[-1] - 8
    y = np.interp(s, [0, lo, hi, s[-1]], [a, a, b, b]); k = np.hanning(33); k /= k.sum(); y = np.convolve(np.concatenate([[a] * 16, y, [b] * 16]), k, "valid"); y[: int(lo) - 8] = city_h(*L[: int(lo) - 8].T); w = np.interp(s, [40, 90], [7.5, 6.5]); return L, y, w
deg = lambda a: float(np.degrees(a))
def into(name): L = ROADS[name]["line"]; t = L[-4] - L[-1]; return deg(np.arctan2(t[0], t[1]))
rail = lambda w: w + 2 - .5 * (np.minimum(w, 7.5) - 6.5)      # from the middle to the rail: 9 m as in the city's gate, 8.5 on the highway
LINKS = [link([(-411, 20), (-441, 20)], -90.0, tuple(ROADS["DOWNTOWN_gate"]["line"][-1]), into("DOWNTOWN_gate"), "DOWNTOWN_gate"), link([(391, 250), (421, 250), (520, 168)], 90.0, tuple(ROADS["BRIDGE_gate"]["line"][-1]), into("BRIDGE_gate"), "BRIDGE_gate")]
for L, y, w in LINKS: print("link", len(L), "m, from", np.round(y[0], 1), "to", np.round(y[-1], 1), "steepest %.0f%%" % (abs(np.gradient(y)).max() * 100))
open(OUT + "/../source/links.h", "w").write("/* made by highway.py: the two roads between city and highway, for the map */\nstatic const short LINK[2][25][2] = {\n" + "".join("    { " + ", ".join("{ %d, %d }" % tuple(np.round(L[int(round(k * (len(L) - 1) / 24))])) for k in range(25)) + " },\n" for L, y, w in LINKS) + "};\n")
LP = np.concatenate([np.stack([L[:, 0], L[:, 1], y, w], 1) for L, y, w in LINKS])
def to_links(x, z):                                        # metres from the middle, height, half width of the nearest place
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); D = np.hypot(x[..., None] - LP[:, 0], z[..., None] - LP[:, 1]); k = (D - LP[:, 3]).argmin(-1); return np.take_along_axis(D, k[..., None], -1)[..., 0], LP[k, 2], LP[k, 3]
GX, GZ = np.meshgrid(HX, HZ); out = np.maximum(np.maximum(BOX[0] - GX, GX - BOX[1]), np.maximum(BOX[2] - GZ, GZ - BOX[3])); ld, ly, lw = to_links(GX, GZ)
k = smooth(0, 90, out); J = city_h(GX, GZ) * (1 - k) + HT * k; sea_ = smooth(-6, 30, shore(GX) - GZ); J = np.where(GZ > 372, HT, J); k = smooth(10, 46, ld - np.minimum(lw, 9) + 6.5 - 6.5); J = np.where((np.hypot(GX, GZ) < 720) & (ld < 60), ly * (1 - k) + J * k, J); ends_ = np.cumsum([len(L) for L, y, w in LINKS]) - 1; near_ = np.hypot(GX[..., None] - LP[:, 0], GZ[..., None] - LP[:, 1]).argmin(-1); beside = (ld < 26) & ~np.isin(near_, ends_)          # a corner beside one of the two roads belongs to that road up to its very end: the highway's own ground there was 1.3 m lower
J = np.where((edge(GX, GZ) < 14) & ~beside, HT, J)
def jh(x, z): a = np.clip((np.asarray(x, float) - X0) / 8, 0, 239.999); b = np.clip((np.asarray(z, float) - Z0) / 8, 0, 199.999); i, j = a.astype(int), b.astype(int); a, b = a - i, b - j; return (J[j, i] * (1 - a) + J[j, i + 1] * a) * (1 - b) + (J[j + 1, i] * (1 - a) + J[j + 1, i + 1] * a) * b

# ---- what is drawn: a chunk's corners are measured from its own middle, so that they stay small
HC_ = []; hg = b""; ng = 0; skipped = {}; DROP = {"office"}
class Piece:
    def __init__(s, x, z): s.o = (int(round(x / 64)) * 64, int(round(z / 64)) * 64); s.two = [List(), List()]; s.b = [[], [], []]; s.glow = []
    def put(s, name, near, verts, two=None):                  # verts: (x, y, z, u, v, colour) in metres and 1/16 dots
        L = s.two[near]; key = (name, two); L.slack = 2 if name == 'grass' else 1
        if getattr(L, "mat", None) != key: L.material(name, attr(name, two=two)); L.mat = key
        v = []
        for x, y, z, a, b, c in verts:
            v.append((int(round((x - s.o[0]) * 64)), int(round(y * 64)), int(round((z - s.o[1]) * 64)), int(a), int(b), c)); [q.append(w) for q, w in zip(s.b, (x, y, z))]
        L.strip(v)
def center(c): return (c[3] + c[6]) / 2, (c[5] + c[8]) / 2
pieces = []; fakes = 0; JUNC = [any(min(abs(s - SPOT[q]), LEN - abs(s - SPOT[q])) < REACH + 26 for q in SPOT) for s in range(LEN)]
for k in range(hh_[1]):
    c = struct.unpack_from(">13f4H", hw, ho[0] + k * 60); m0, mn, g0, gn = c[13:]; cx, cz = center(c); wide_ = c[6] - c[3] > 200 or c[8] - c[5] > 200; P_ = Piece(cx, cz)
    for m in range(m0, m0 + mn):
        mat, det, nb, bh, bl = struct.unpack_from(">BBHHH", hw, ho[1] + m * 8); name = MATS[mat]
        if det > 3 or name in DROP or name == "hway" or (name == "grass" and wide_) or (det == 2 and name != "grass"): skipped[name] = skipped.get(name, 0) + nb; continue
        near = det == 1
        for b in range(nb):
            va, ia, nv, ni = struct.unpack_from(">IIHH", hw, ho[2] + ((bh << 16 | bl) + b) * 12); idx = struct.unpack_from(">%dH" % ni, hw, ho[4] + ia * 2); V = []
            for p in range(nv // 2): q = struct.unpack_from(">3hH3hH4B4B4h", hw, ho[3] + (va + p) * 32); V.append((q[0:3], q[8:12], q[16:18])); V.append((q[4:7], q[12:16], q[18:20]))
            strips = []
            for i in idx:
                if i & 0x8000: strips.append([])
                strips[-1].append(i & 0x7fff)
            for s in strips:
                v = [(V[i][0][0] / 16 + c[0], V[i][0][1] / 16, V[i][0][2] / 16 + c[2], V[i][2][0] // 2, V[i][2][1] // 2, col(V[i][1])) for i in s]; mx = sum(a[0] for a in v) / len(v); mz = sum(a[2] for a in v) / len(v)
                if det in (2, 3) and name == "grass" and (det == 3) != bool(JUNC[int(across(mx, mz)[0])]): continue
                if det == 2 and abs(float(across(mx, mz)[1])) > 69: continue
                if BOX[0] - 30 < mx < BOX[1] + 30 and BOX[2] - 10 < mz < 1000 and name not in ("hway", "barrier", "grass", "conc"): fakes += 1; continue
                if 195 < mx < 235 and mz > 300 and abs(mz - 560) > 20: fakes += 1; continue          # the other world's bridge to the hillside
                P_.put(name, near, v)
    gl2 = [struct.unpack_from(">4f4B", hw, ho[5] + q * 20) for q in range(g0, g0 + gn)]; P_.glow = [g for g in gl2 if not (BOX[0] - 20 < g[0] < BOX[1] + 20 and BOX[2] - 10 < g[2] < 1000)]
    pieces.append(P_)
print("highway: left out", skipped, fakes)

# ---- the carriageways: two strips each instead of the four of the N64 game, in its light
hv = []
for k in range(hh_[1]):
    c = struct.unpack_from(">13f4H", hw, ho[0] + k * 60)
    for m in range(c[13], c[13] + c[14]):
        mat, det, nb, bh, bl = struct.unpack_from(">BBHHH", hw, ho[1] + m * 8)
        if MATS[mat] != "hway": continue
        for b in range(nb):
            va, ia, nv, ni = struct.unpack_from(">IIHH", hw, ho[2] + ((bh << 16 | bl) + b) * 12)
            for p in range(nv // 2): q = struct.unpack_from(">3hH3hH4B4B4h", hw, ho[3] + (va + p) * 32); hv += [(q[0] / 16 + c[0], q[2] / 16 + c[2], q[1] / 16, *q[8:11]), (q[4] / 16 + c[0], q[6] / 16 + c[2], q[5] / 16, *q[12:15])]
hv = np.array(hv); near_hv = lambda p: ((hv[:, 0] - p[0]) ** 2 + (hv[:, 1] - p[1]) ** 2).argmin()
for name, R in ROADS.items():
    if R["hw"] != 7.5: continue
    L = R["line"]; t = tangents(L); n = np.stack([t[:, 1], -t[:, 0]], 1); hd = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); kk = np.abs(np.convolve(np.gradient(hd), np.ones(9) / 9, "same")); stops = [0]
    while stops[-1] < len(L) - 1: s = stops[-1]; stops.append(min(len(L) - 1, s + (8 if kk[s:s + 16].max() > .0022 else 16)))
    if len(stops) > 2 and stops[-1] - stops[-2] < 3: del stops[-2]
    def at4(i, v): x, z = L[i] + n[i] * v; q = hv[near_hv((x, z))]; return x, q[2], z, tuple(q[3:6])
    for a in range(0, len(stops) - 1, 6):
        run = stops[a:a + 7]; P_ = Piece(*L[run[len(run) // 2]]); pieces.append(P_); r0 = run[0] // 12 * 12
        for v0, v1 in ((7.5, 0), (0, -7.5)):
            v = []
            for i in run:
                for w_ in (v0, v1): x, y_, z, cc = at4(i, w_); v.append((x, y_, z, w_ / 7.5 * 64 * 16, (i - r0) * 32 / 12 * 16, col(cc)))
            P_.put("hway", False, v, True)
# ---- the two roads, with their edges and rails
GRASS = lambda x, z: shade_(x, z)
def shade_(x, z):
    e = 8.0; gx, gz = float(jh(x + e, z) - jh(x - e, z)) / 16, float(jh(x, z + e) - jh(x, z - e)) / 16; kk = np.clip(1 - gx * .5 - gz * .7, .6, 1.4); patch = .5 + .5 * np.sin(x * .031 + 2 * np.sin(z * .017)) * np.sin(z * .039 + 1.3); cc = np.array([58, 92, 58]) * (1 - patch) + np.array([88, 100, 54]) * patch; return tuple(int(v * .42) for v in np.clip(cc * kk, 0, 255))
lamps_ = []
for L, y, w in LINKS:
    t = tangents(L); n = np.stack([t[:, 1], -t[:, 0]], 1); stops = list(range(0, len(L) - 6, 8)) + [len(L) - 1]; lit = lambda s: (.62 + .22 * np.cos(s * 2 * np.pi / 40)) * float(np.interp(s, [0, 24, len(L) - 30, len(L) - 1], [.62, 1, 1, .62]))
    for a in range(0, len(stops) - 1, 6):
        run = stops[a:a + 7]; mid = run[len(run) // 2]; P_ = Piece(*L[mid]); pieces.append(P_); at3 = lambda i, v, up: (L[i][0] + n[i][0] * v, y[i] + up, L[i][1] + n[i][1] * v)
        side = lambda v0, v1, u0, u1, name, up0, up1, near, colour, two=None, r=run: P_.put(name, near, [(*at3(i, v0(i) if q == 0 else v1(i), up0 if q == 0 else up1), *((u0, (i - r[0]) * 80) if name == "asph" and q == 0 else (u1, (i - r[0]) * 80) if name == "asph" else ((i - r[0]) * 128, u0 if q == 0 else u1)), col(tuple(v * lit(i) for v in colour))) for i in r for q in (0, 1)], two)
        side(lambda i: w[i], lambda i: 0, 0, int(6.5 * 80), "asph", 0, 0, False, (188, 190, 200), True); side(lambda i: 0, lambda i: -w[i], 0, int(6.5 * 80), "asph", 0, 0, False, (188, 190, 200), True)
        for v in (w, -w): f = np.sign(v[0]); side(lambda i: v[i] - f * .3, lambda i: v[i] - f * .5, 304, 464, "kerb", .03, .03, True, (225, 225, 220), True)
        side(lambda i: .12, lambda i: -.12, 304, 464, "kerb", .03, .03, True, (255, 200, 80), True)
        for f in (1, -1):
            side(lambda i: f * rail(w[i]), lambda i: f * rail(w[i]), 496, 16, "barrier", -.3, 1.05, False, (225, 225, 230), True)
            side(lambda i: f * (w[i] - .2), lambda i: f * (w[i] + 2.3), 0, 130, "grass", -.04, -.06, False, (40, 58, 36), True)
            side(lambda i: f * (w[i] + 2.3), lambda i: f * (w[i] + 11), 130, 600, "grass", -.06, -.5, False, (30, 46, 28), True)
        for i in run[1:-1:3]:
            if i < 40: continue                              # the city has its own there
            f = 1 if (i // 8) % 2 else -1; g = at3(i, f * (w[i] + 2.6), 0); P_.glow.append((g[0] - n[i][0] * f * 2, g[1] + 8, g[2] - n[i][1] * f * 2, 2.6, 255, 190, 110, 1))
            P_.put("flat", True, [(g[0] - .1, g[1] - .5, g[2], 0, 0, col((40, 40, 48))), (g[0] + .1, g[1] - .5, g[2], 0, 0, col((40, 40, 48))), (g[0] - .1, g[1] + 8, g[2], 0, 0, col((70, 66, 60))), (g[0] + .1, g[1] + 8, g[2], 0, 0, col((70, 66, 60)))], True)

# the yellow line goes on along the highway's own gate roads, up to where the ramps part
for name in ("DOWNTOWN_gate", "BRIDGE_gate"):
    L = ROADS[name]["line"][20:]; yy = ROADS[name]["h"][20:]; t = tangents(L); n = np.stack([t[:, 1], -t[:, 0]], 1); P_ = Piece(*L[len(L) // 2]); pieces.append(P_)
    P_.put("kerb", True, [(L[i][0] + n[i][0] * v, yy[i] + .04, L[i][1] + n[i][1] * v, i * 128, 304 if v > 0 else 464, col((158, 124, 50))) for i in [*range(0, len(L) - 6, 12), len(L) - 1] for v in (.12, -.12)], True)
# the green signs over the two gates
for gx_, gz_, sg in ((-411, 20, -1), (391, 250, 1)):
    P_ = Piece(gx_ + sg * 5, gz_); pieces.append(P_); y_ = float(city_h(gx_ + sg * 5, gz_)); xs_ = gx_ + sg * 4.8
    for z0_, z1_, v0 in ((-7.6, -.3, 0), (.3, 7.6, 16)): P_.put("ways", False, [(xs_, y_ + yy, gz_ + sg * zz, uu, vv, col((255, 255, 255))) for zz, uu in ((z0_, 8), (z1_, 1016)) for yy, vv in ((8.2, v0 * 16 + 8), (5.2, v0 * 16 + 248))], True)
# ---- the land between and around, a corner every 40 m, a little lower where the finer land by the road lies over it; and the bay
S40 = np.arange(-960, 961, 40.0), np.arange(-840, 801, 40.0); FX, FZ = np.meshgrid(*S40); low = jh(FX, FZ) - .35
for a in np.linspace(-40, 40, 9):
    for b in np.linspace(-40, 40, 9): Xq, Zq = FX + a, FZ + b; l_ = to_links(Xq, Zq); low = np.where((abs(across(Xq, Zq)[1]) < 72) | (edge(Xq, Zq) < 12) | (l_[0] < 16), np.minimum(low, jh(Xq, Zq) - 1.6), low)
low = np.maximum(low, -2.6); zone_ = np.array([any(min(abs(s - SPOT[q]), LEN - abs(s - SPOT[q])) < REACH + 14 for q in SPOT) for s in range(LEN)]); fk, fv = across(FX, FZ); land_ = {}
for j in range(len(S40[1]) - 1):
    for i in range(len(S40[0]) - 1):
        c = np.s_[j:j + 2, i:i + 2]; x, z = S40[0][i], S40[1][j]
        if (FZ[c] > shore(FX[c]) + 8).all() or abs(fv[c]).min() > 300 and out[int((z - Z0) // 8) % 201, int((x - X0) // 8) % 241] > 80: continue
        if x >= -425 and x + 40 <= 410 and z >= -365 and z < 372: continue
        if (abs(fv[c]) < 60).all() and not zone_[fk[c]].any(): continue
        key = (i // 4, j // 4); P_ = land_.setdefault(key, Piece((i // 4) * 160 - 960 + 80, (j // 4) * 160 - 840 + 80)); q = [(x, low[j, i], z), (x, low[j + 1, i], z + 40), (x + 40, low[j, i + 1], z), (x + 40, low[j + 1, i + 1], z + 40)]
        P_.put("grass", False, [(*p, (p[0] - x) * 32, (p[2] - z) * 32, col(shade_(p[0], p[2]))) for p in q])
pieces += land_.values()
for x in range(-960, 960, 160):
    for z in range(360, 1000, 160):
        if z + 160 < shore(np.array([x, x + 160.])).min(): continue
        P_ = Piece(x + 80, z + 80); pieces.append(P_); P_.put("water", False, [(a, -.8, b, 0, 0, col((16, 25, 54) if b < 600 else (10, 15, 36))) for a in (x, x + 160) for b in (z, z + 160)])

hchunks = bytearray(); hglow = b""; ng = 0; tot2 = [0, 0]; was = len(lists)
size = {}
for P_ in pieces:
    for L in P_.two:
        now_ = None
        for o, a in L.c:
            if o == TEXF: now_ = next((n for n, t in TEX.items() if t[0] == a[0]), "-")
            size[now_] = size.get(now_, 0) + 1 + 4 * len(a)
    if not P_.b[0]: continue
    if max(max(P_.b[0]) - P_.o[0], P_.o[0] - min(P_.b[0]), max(P_.b[2]) - P_.o[1], P_.o[1] - min(P_.b[2])) > 500: print('left out, too wide:', len(P_.b[0])); continue       # the far plain of the N64 game: a corner reaches 512 m at most
    a = [add(L) for L in P_.two]; lo = [min(q) for q in P_.b]; hi = [max(q) for q in P_.b]
    hglow += b"".join(struct.pack("<4h4B", *[round(v * 16) for v in g[:3]], round(g[3] * 256) if g[3] < 127 else 32767, *g[4:]) for g in P_.glow)
    hchunks += struct.pack("<6iII4H2h", *[int(round(v * 16)) for v in lo + hi], *a, P_.two[0].npoly, P_.two[1].npoly, NG + ng, len(P_.glow), *P_.o); ng += len(P_.glow); tot2[0] += P_.two[0].npoly + P_.two[1].npoly; tot2[1] += P_.two[0].nvert + P_.two[1].nvert
print({k: v // 1024 for k, v in sorted(size.items(), key=lambda t: -t[1])}); NH = len(hchunks) // struct.calcsize("<6iII4H2h"); print("highway:", NH, "chunks", tot2, "polygons, vertices;", (len(lists) - was) // 1024, "KB of lists,", ng, "lamps")

# ---- where one can go: the way to the nearest wall, every 4 m, and grass or road, every 2 m. In blocks; one that is all the same takes no room
W = np.frombuffer(hw, ">i1", hh_[20] * hh_[21], ho[14]).reshape(hh_[21], hh_[20]).astype(int); wx, wz = np.meshgrid(X0 + np.arange(hh_[20]) * 4, Z0 + np.arange(hh_[21]) * 4); q = to_links(wx, wz); W = np.maximum(W, np.round((rail(q[2]) - q[0]) * 4)); W = np.clip(W, -60, 127).astype(int)
raw = np.frombuffer(hw, np.uint8, hh_[14] * hh_[15] // 8, ho[11]); R_ = np.unpackbits(raw)[: hh_[14] * hh_[15]].reshape(hh_[15], hh_[14]) * 2; gx, gz = np.meshgrid(X0 + 1 + np.arange(hh_[14]) * 2, Z0 + 1 + np.arange(hh_[15]) * 2)
for L, y, w in LINKS:
    lo, hi = L.min(0) - 30, L.max(0) + 30; m = np.nonzero((gx > lo[0]) & (gx < hi[0]) & (gz > lo[1]) & (gz < hi[1])); q = to_links(gx[m], gz[m]); R_[m] = np.where(q[0] < q[2], 0, R_[m])
def blocks(A, n, pack):
    hb, wb = -(-A.shape[0] // n), -(-A.shape[1] // n); A = np.pad(A, ((0, hb * n - A.shape[0]), (0, wb * n - A.shape[1])), mode="edge"); index, body_, seen = [], b"", {}
    for j in range(hb):
        for i in range(wb):
            B_ = A[j * n:j * n + n, i * n:i * n + n]
            if (B_ == B_[0, 0]).all(): index.append(0x8000 | int(B_[0, 0]) & 0xff); continue
            z_ = pack(B_); k = seen.setdefault(z_, len(seen)); body_ += z_ if k == len(seen) - 1 and len(body_) == k * len(z_) else b""; index.append(k)
    return struct.pack("<%dH" % len(index), *index) + bytes(-len(index) * 2 % 4), body_, wb
two_bits = lambda B_: (lambda f: (f[0::4] | f[1::4] << 2 | f[2::4] << 4 | f[3::4] << 6).astype(np.uint8).tobytes())(B_.ravel())
C_ = np.frombuffer(d, np.uint8, h[14] * h[15], off[11]).reshape(h[15], h[14]); print("city ground kinds", np.unique(C_))
g_city, g_hway, w_hway = blocks(C_.astype(int), 16, two_bits), blocks(R_.astype(int), 16, two_bits), blocks(W, 8, lambda B_: B_.astype(np.int8).tobytes())
print("ground %d + %d KB, walls %d KB" % tuple((len(a[0]) + len(a[1])) // 1024 for a in (g_city, g_hway, w_hway)))
H_MAP = np.round(J * 128).astype("<i2")
