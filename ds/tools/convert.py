"""Turns Street Racer 64's own files (argument 1: its folder) into data/world.bin, textures and sounds for the DS."""
import struct, sys, os, types
import numpy as np
from PIL import Image, ImageDraw
SRC = sys.argv[1]; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data")
sys.path.insert(0, SRC + "/tools")
from mesh import MATS, MAT
d = open(SRC + "/assets/data/city.bin", "rb").read(); h = struct.unpack(">24I", d[:96]); off = struct.unpack(">17I", d[96:164])
x0, z0 = struct.unpack(">2f", d[88:96]); NC, NM = h[1], h[2]; NG = h[6]
GAMMA = .78                                                # the DS Lite's screen is darker than a television
def col(c): r, g, b = [int(round((max(0, min(255, v)) / 255) ** GAMMA * 31)) for v in c[:3]]; return r | g << 5 | b << 10

# ---------------------------------------------------------------- textures: fixed places in video memory, so the display lists can hold them
tex, pal = bytearray(), bytearray(); TEX = {}
MIRROR = {"road4", "road2"}; CUT = {"tree"}
def log(n): return {8: 0, 16: 1, 32: 2, 64: 3, 128: 4, 256: 5}[n]
def rgb15(p): return b"".join(struct.pack("<H", col(c)) for c in p)
def put(name, im, flip=False, cut=False, repeat=True, most=16):
    w, hh = im.size; n = most - cut; q = im.convert("RGB").quantize(n, method=Image.Quantize.MEDIANCUT, dither=0); P = q.getpalette()[: n * 3]; P += [0] * (n * 3 - len(P)); a = np.array(q).astype(np.uint8)
    if cut: a = np.where(np.array(im.convert("RGBA"))[..., 3] > 100, a + 1, 0).astype(np.uint8); P = [0, 0, 0] + P
    while len(tex) % 8: tex.append(0)
    while len(pal) % 16: pal.append(0)
    at = len(tex); f = a.ravel(); tex.extend((f[::2] | f[1::2] << 4).astype(np.uint8).tobytes() if most == 16 else f.tobytes())
    TEX[name] = (at >> 3 | (3 << 16 if repeat else 0) | (1 << 18 if flip else 0) | log(w) << 20 | log(hh) << 23 | (3 if most == 16 else 4) << 26 | (1 << 29 if cut else 0), len(pal) >> 4); pal.extend(rgb15([P[i:i + 3] for i in range(0, len(P), 3)]))
def put_alpha(name, im):                                   # white, with 32 steps of see-through
    a = np.array(im.convert("L")); w, hh = im.size
    while len(tex) % 8: tex.append(0)
    while len(pal) % 16: pal.append(0)
    TEX[name] = (len(tex) >> 3 | log(w) << 20 | log(hh) << 23 | 6 << 26, len(pal) >> 4); tex.extend(((a >> 3) << 3).astype(np.uint8).tobytes()); pal.extend(b"\xff\x7f" * 8)
def image(name):
    for k in ("ci4", "ci8", "ia8", "i8", "rgba16"):
        f = f"{SRC}/assets/gfx/{name}.{k}.png"
        if os.path.exists(f): return Image.open(f), k

# ---------------------------------------------------------------- display lists
NOP, PAL, TEXF, COLOR, UV, V16, ATTR, BEGIN = 0, 0x2B, 0x2A, 0x20, 0x22, 0x23, 0x29, 0x40
VXY, VXZ, VYZ, VDIFF = 0x25, 0x26, 0x27, 0x28              # a corner in half the room: when one number is as it was, or all are near
class List:
    def __init__(s): s.c = []; s.npoly = s.nvert = 0; s.last = s.at = None; s.slack = 0
    def cmd(s, op, *a): s.c.append((op, a))
    def material(s, name, attr):
        t = TEX.get(name, (0, 0)); s.cmd(ATTR, attr); s.cmd(TEXF, t[0]); s.cmd(PAL, t[1]); s.textured = name in TEX; s.last = None
    def strip(s, v):                                       # v: (x, y, z as 4.12, s, t as 12.4, colour)
        n = len(v); quads = n % 2 == 0; s.cmd(BEGIN, 3 if quads and n > 4 else 1 if quads else 2 if n > 3 else 0)
        if n == 4: v = [v[0], v[1], v[3], v[2]]
        s.npoly += (n - 2) // 2 if quads else n - 2; s.nvert += n
        for x, y, z, a, b, c in v:
            if s.last is None or max(abs((c >> k & 31) - (s.last >> k & 31)) for k in (0, 5, 10)) > s.slack: s.cmd(COLOR, c); s.last = c
            if s.textured: s.cmd(UV, (a & 0xffff) | (b & 0xffff) << 16)
            o = s.at; s.at = (x, y, z); M = 0xffff
            if o and z == o[2]: s.cmd(VXY, (x & M) | (y & M) << 16)
            elif o and y == o[1]: s.cmd(VXZ, (x & M) | (z & M) << 16)
            elif o and x == o[0]: s.cmd(VYZ, (y & M) | (z & M) << 16)
            elif o and max(abs(a - b) for a, b in zip(o, s.at)) < 511: s.cmd(VDIFF, sum((a - b & 1023) << 10 * k for k, (a, b) in enumerate(zip(s.at, o))))
            else: s.cmd(V16, (x & M) | (y & M) << 16, z & M)
    def words(s):
        if not s.c: return b""
        c = s.c + [(NOP, ())] * (-len(s.c) % 4); w = []
        for k in range(0, len(c), 4): w.append(sum(c[k + j][0] << 8 * j for j in range(4))); [w.extend(c[k + j][1]) for j in range(4)]
        return struct.pack("<I%dI" % len(w), len(w), *w)
FOG, BACK, NONE = 1 << 15, 2 << 6, 3 << 6                   # culls the back; draws both sides
TWO_SIDED = {"barrier", "tiles", "stone", "flat", "tree", "pine"}
def attr(name, fog=True, two=None): return (NONE if (name in TWO_SIDED if two is None else two) else BACK) | 31 << 16 | 1 << 24 | (FOG if fog else 0)

used = set()
for m in range(NM): used.add(MATS[d[off[1] + m * 8]])
for n in sorted((used - {"dirt"}) | {"parts", "hway", "kerb", "signs", "pine", "stone", "spona", "sponb", "sponc", "lamps", "rimsa", "rimsb"}):
    q = image(n)
    if q and n not in ("water", "flat"): put(n, q[0].convert("RGBA") if n in CUT else q[0].convert("L").convert("RGB") if q[1] in ("ia8", "i8") else q[0], n in MIRROR, n in CUT, most=256 if q[1] == "ci8" else 16)
put_alpha("glow", image("glow")[0]); put_alpha("shadow", image("shadow")[0]); put_alpha("decal", Image.new("L", (128, 64)))         # the picture on the player's own car: fetched from the card
logo = Image.open(SRC + "/assets/gfx/logo.rgba32.png").convert("RGBA"); big = Image.new("RGBA", (256, 128), (0, 0, 0, 0)); big.paste(logo, (0, 0)); from PIL import ImageFont
ft = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 30); dl = ImageDraw.Draw(big)
for o, c in ((3, (20, 8, 40, 255)), (2, (20, 8, 40, 255)), (0, (90, 225, 255, 255))): dl.text((128 + o, 108 + o // 2), "P O C K E T", font=ft, anchor="mm", fill=c)
big.putalpha(big.getchannel("A").point(lambda v: 255 if v > 110 else 0)); put("logo", big, cut=True, most=256)
sky = Image.open(SRC + "/assets/gfx/skyline.ci4.png"); put("skyline", sky.convert("RGBA"), cut=True)

def squeeze(data, step=1):       # LZ77 as the DS's own routine takes it; it may write to video memory, so nothing is copied from one byte back
    data = bytes(data); n = len(data); out = bytearray(struct.pack("<I", 0x10 | n << 8)); k = 0; seen = {}
    while k < n:
        flag = len(out); out.append(0)
        for bit in range(8):
            if k >= n: break
            best, at = 0, 0
            for p in reversed(seen.get(data[k:k + 3], ())[-48:]):
                if k - p > 4096: break
                if k - p < 2: continue
                m = 3
                while m < 18 and k + m < n and data[p + m] == data[k + m]: m += 1
                if m > best:
                    best, at = m, k - p
                    if m == 18: break
            if best >= 3: out[flag] |= 128 >> bit; out += bytes([best - 3 << 4 | at - 1 >> 8, at - 1 & 255])
            else: best = 1; out.append(data[k])
            for q in range(k, k + best): seen.setdefault(data[q:q + 3], []).append(q)
            k += best
    return bytes(out) + bytes(-len(out) % 4)
lists = bytearray(); chunks = bytearray(); tot = [0, 0]; gl = [struct.unpack_from(">4f4B", d, off[5] + k * 20) for k in range(NG)]
def add(L):
    w = L.words()
    if not w: return 0xffffffff
    at = len(lists); lists.extend(w); return at
LIM = 32760
for k in range(NC):
    c = struct.unpack_from(">13f4H", d, off[0] + k * 60); org, lo, hi = c[:3], c[3:6], c[6:9]; m0, mn, g0, gn = c[13:]; two = [List(), List()]
    lo, hi = np.clip(lo, -511, 511), np.clip(hi, -511, 511)
    gate = next((g for g in ((-411, 20), (391, 250)) if abs(org[0] - g[0]) < 40 and abs(org[2] - g[1]) < 1 and hi[2] - lo[2] > 88), None)     # the way out of the city: its road, its rails and the painted bridge with the dark behind it are not needed here, highway.py lays a real road
    if gate: gn = 2
    for m in range(m0, m0 + mn):
        mat, det, nb, bh, bl = struct.unpack_from(">BBHHH", d, off[1] + m * 8); name = MATS[mat]
        if name == "water" or gate and name in ("road2", "asph", "barrier", "grass", "conc"): continue
        L = two[det]; L.material(name, attr(name))
        for b in range(nb):
            va, ia, nv, ni = struct.unpack_from(">IIHH", d, off[2] + ((bh << 16 | bl) + b) * 12); idx = struct.unpack_from(">%dH" % ni, d, off[4] + ia * 2); V = []
            for p in range(nv // 2):
                q = struct.unpack_from(">3hH3hH4B4B4h", d, off[3] + (va + p) * 32); V.append((q[0:3], q[8:12], q[16:18])); V.append((q[4:7], q[12:16], q[18:20]))
            if p < 0: continue
            strips = []
            for i in idx:
                if i & 0x8000: strips.append([])
                strips[-1].append(i & 0x7fff)
            for s in strips:
                v = []; out = False
                for i in s:
                    p, cc, uv = V[i]; w = [int(round((p[a] / 16 + (org[0], 0, org[2])[a]) * 64)) for a in range(3)]
                    if max(map(abs, w)) > LIM: out = True; w = [max(-LIM, min(LIM, a)) for a in w]
                    v.append((*w, uv[0] // 2, uv[1] // 2, col(cc)))
                if out and name != "water" or gate and max(abs(a[0] / 64 - gate[0]) for a in v) > 47: continue
                L.strip(v)
    for j, L in enumerate(two): tot[0] += L.npoly; tot[1] += L.nvert
    r = [round(float(a) * 16) for a in (*lo, *hi)]; chunks += struct.pack("<6iII4H2h", *r, add(two[0]), add(two[1]), two[0].npoly, two[1].npoly, g0, gn, 0, 0)
print(NC, "chunks", tot, "polygons, vertices;", len(lists) // 1024, "KB of lists; textures", len(tex) // 1024, "KB, palettes", len(pal) // 1024, "KB")

exec(compile(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "highway.py")).read(), "highway.py", "exec"))
CUT_ = len(lists)                                          # what comes after this stays in memory; the lists of the two areas do not
# ---------------------------------------------------------------- the sky: a cylinder with the skyline on it, and a dome of colour above
def point(a, r, y): return int(round(np.sin(a) * r * 64)), int(round(y * 64)), int(round(np.cos(a) * r * 64))
S = List(); S.material("-", attr("-", False, True)); N = 8
for (y_lo, c_lo), (y_hi, c_hi) in zip([(-60, (34, 26, 58)), (0, (51, 31, 77)), (130, (24, 17, 46))], [(0, (51, 31, 77)), (130, (24, 17, 46)), (420, (5, 5, 22))]):
    v = []
    for k in range(N + 1): a = k * 2 * np.pi / N; r = 490 if y_hi < 300 else 490; v += [(*point(a, r, y_lo), 0, 0, col(c_lo)), (*point(a, r if y_hi < 300 else 200, y_hi), 0, 0, col(c_hi))]
    S.strip(v)
S.material("skyline", attr("-", False, True)); W = col((215, 205, 235)); R = 440
for k in range(8):
    a, b = k * np.pi / 4, (k + 1) * np.pi / 4; u = (k & 1) * 128 * 16; S.strip([(*point(a, R, -4), u, 511, W), (*point(b, R, -4), u + 2047, 511, W), (*point(a, R, 92), u, 0, W), (*point(b, R, 92), u + 2047, 0, W)])
sky_at = add(S)

# ---------------------------------------------------------------- sounds: 4 bits for each sample
STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
def adpcm(x, turns=2):               # a loop: the second time round it starts as the first time ended, so there is no seam
    at, i = int(x[0]), 20
    for turn in range(turns):
        head, out = struct.pack("<hH", at, i), []
        for v in x:
            st = STEPS[i]; df = int(v) - at; c = 8 if df < 0 else 0; df = abs(df); g = st >> 3
            if df >= st: c |= 4; df -= st; g += st
            if df >= st >> 1: c |= 2; df -= st >> 1; g += st >> 1
            if df >= st >> 2: c |= 1; g += st >> 2
            at = max(-32767, min(32767, at - g if c & 8 else at + g)); i = max(0, min(88, i + (-1, -1, -1, -1, 2, 4, 6, 8)[c & 7])); out.append(c)
    return head + bytes(a | b << 4 for a, b in zip(out[::2], out[1::2]))
# ---------------------------------------------------------------- the car. 4.12 of 4 m, the unit of the picture
code = open(SRC + "/tools/gen_car.py").read(); cut = code.index("\nNP = "); G = types.ModuleType("g"); G.__file__ = SRC + "/tools/gen_car.py"; exec(compile(code[:cut], "gen_car", "exec"), G.__dict__)
p = G.VEHICLES["TENSHI"]; PAINT = (226, 62, 30); sun = np.array([.35, .85, .38]); sun /= np.linalg.norm(sun)
def shade(c, n, k=1): n = np.array(n, float); n /= max(1e-9, np.linalg.norm(n)); return tuple(v * (.34 + .66 * max(0, float(n @ sun)) + .10 * max(0, n[1])) * k for v in c)
def model(meshes, scale=1024, paint=PAINT, L=None):
    L = L or List()
    for name, m in meshes.items():
        name = name[0] if isinstance(name, tuple) else name; L.material(name if name == "parts" else "-", attr("car", False, name == "window"))
        for verts, strips in m.patches:
            for s in strips:
                v = []
                for i in s:
                    q = verts[i]; n = q[6] if len(q) > 6 else (0, 1, 0)
                    if name == "window": c = (22 + 50 * max(0, n[1]), 26 + 56 * max(0, n[1]), 44 + 70 * max(0, n[1]))
                    elif name == "parts": c = tuple(min(255, a * 1.0) for a in q[5][:3])
                    else: c = shade([a * b / 255 for a, b in zip(paint, q[5])], n) if len(q) > 5 else shade(paint, n)
                    v.append((*[int(round(a * scale)) for a in q[:3]], int(q[3] * 16), int(q[4] * 16), col(c)))
                L.strip(v)
    return L
B = model(G.car(p, True)); car_at = add(B); wh = model(G.wheel(10)); wheel_at = add(wh); print("car:", B.npoly, "polygons, wheel", wh.npoly)
# the traffic. Each as a car with its wheels on, and one for far away
LOOKS = [("ESTATE", (205, 210, 220)), ("NORDEN", (70, 96, 150)), ("PARCEL", (236, 236, 226)), ("RANCHER", (150, 60, 50)), ("TERRANE", (60, 84, 80)), ("GRILLO", (190, 200, 205))]
models = []
def turned(mesh, x, y, z, k, other):
    from mesh import Mesh
    f = -1 if other else 1; o = Mesh(); o.patches = [([[v[0] * f + x, v[1] * k + y, v[2] * f * k + z, *v[3:6], (v[6][0] * f, v[6][1], v[6][2] * f)] for v in vs], st) for vs, st in mesh.patches]; return o
import car_body, re
for n, paint in LOOKS:
    q = G.VEHICLES[n]; L = model(G.car(q, False), paint=paint); W8 = G.wheel(8)["parts"]; r = q.get("wheel", .31); t = car_body.track(q)
    for a in q["axles"]:
        for o in (False, True): model({"parts": turned(W8, -t if o else t, r, a, r / .31, o)}, L=L)
    T = model(G.tiny(q), paint=paint); models += [add(L), add(T)]; print(n, L.npoly, T.npoly, end="; ")
print()
# everything the dealer sells, in the order of garage.h: bodies without wheels, each in a colour of its own; last the hologram over the dealer's door
CLR = [(226, 62, 30), (215, 16, 24), (30, 90, 230), (206, 180, 130), (250, 200, 20), (225, 228, 236), (20, 170, 110), (235, 70, 20), (236, 236, 226), (140, 230, 30), (245, 50, 140), (30, 90, 230), (92, 98, 112), (96, 10, 34), (225, 228, 236), (235, 70, 20), (120, 210, 245), (160, 96, 44), (215, 16, 24), (206, 180, 130), (28, 30, 40), (30, 90, 230), (8, 92, 104), (250, 200, 20), (92, 98, 112), (120, 20, 190), (215, 16, 24), (250, 200, 20), (120, 210, 245), (120, 20, 190)]
KEYS = re.findall(r"V_(\w+)", re.search(r"enum \{ (V_TENSHI.*?)NUM_VEHICLES", open(SRC + "/src/garage.h").read(), re.S)[1]); assert len(KEYS) == len(CLR) == 30 and set(KEYS) == set(G.VEHICLES)
fleet, GEO = [], []
WHITE = (230, 230, 230); simple = []          # the game mixes the paint in
def rolling(n, paint):
    q = G.VEHICLES[n]; L = model(G.car(q, False), paint=paint); W8 = G.wheel(8)["parts"]; r = q.get("wheel", .31); t = car_body.track(q)
    for a in q["axles"]:
        for o in (False, True):
            if q.get("trike") and a < 0:
                if o: continue
                model({"parts": turned(W8, -.1, r, a, r / .31, False)}, L=L)
            else: model({"parts": turned(W8, -t if o else t, r, a, r / .31, o)}, L=L)
    return L
most = [0, 0, 0]
for n in KEYS:
    q = G.VEHICLES[n]; L = model(G.car(q, True), paint=WHITE); fleet.append(CUT_); N = rolling(n, WHITE); T = model(G.tiny(q), paint=WHITE); simple += [add(N), add(T)]; most = [max(a, len(b.words()) // 4) for a, b in zip(most, (L, N, T))]; GEO.append((q["axles"][0], q["axles"][1], car_body.track(q), q.get("wheel", .31), 3 if q.get("trike") else 4, L.npoly))
H_ = List(); H_.material("-", NONE | 13 << 16 | 41 << 24)
for name, m in G.tiny(G.VEHICLES["RONIN"]).items():
    for vs, st in m.patches:
        for s in st: H_.strip([(*[int(round(a * 1024)) for a in vs[i][:3]], 0, 0, col((60, 190 + 60 * max(0, vs[i][6][1]), 255) if sum(vs[i][5][:3]) > 120 else (20, 70, 160))) for i in s])
fleet.append(add(H_)); print("largest lists, in words:", most)
exec(compile(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "parts.py")).read(), "parts.py", "exec"))
def holo(faces):            # flat shapes of light: each a strip of (x, y, z) and a colour
    S_ = List(); S_.material("-", attr("-", False, True) & ~(31 << 16) & ~(63 << 24) | 20 << 16 | 42 << 24)
    for v, c in faces: S_.strip([(*[int(round(a * 1024)) for a in q], 0, 0, col(c)) for q in v])
    return add(S_)
RED, LIT = (255, 90, 60), (255, 190, 150); gear = []
for k in range(8):
    a, b, c, e = (k * np.pi / 4 + o for o in (0, .2, .55, np.pi / 4)); pt = lambda r, t, z: (r * np.sin(t), r * np.cos(t), z)
    for z in (-.15, .15): gear += [([pt(.5, a, z), pt(1.0, a, z), pt(.5, e, z), pt(1.0, e, z)], RED), ([pt(1.0, a, z), pt(1.35, b, z), pt(1.0, e, z), pt(1.35, c, z)], LIT)]
fleet.append(holo(gear)); drop = []
ring = [(1.3, 0, 0)] + [(y, r, 0) for y, r in ((.5, .42), (-.1, .8), (-.6, .72), (-.95, .3))]
for (y0, r0, _), (y1, r1, _), c in zip(ring, ring[1:], ((190, 255, 225), (120, 255, 190), (80, 235, 160), (60, 200, 140))):
    drop.append(([p for k in range(9) for p in ((r0 * np.sin(k * np.pi / 4), y0, r0 * np.cos(k * np.pi / 4)), (r1 * np.sin(k * np.pi / 4), y1, r1 * np.cos(k * np.pi / 4)))], c))
fleet.append(holo(drop)); print("fleet: ", sum(g[5] for g in GEO), "polygons, lists now", len(lists) // 1024, "KB")
E = open(SRC + "/src/car_sizes.h").read(); print("lamps", E[E.index("CAR_LAMPS"):][:140])

# ---------------------------------------------------------------- the street plan, as streets.c wants it
le = lambda k, n, t: np.frombuffer(d, ">" + t, n, off[k]).astype("<" + t).tobytes()
sec = [bytes(chunks), b"".join(struct.pack("<4h4B", *[round(v * 16) for v in g[:3]], round(g[3] * 256) if g[3] < 127 else 32767, *g[4:]) for g in gl) + hglow, le(6, h[7] * h[8] * h[9], "u4"),
       le(7, h[10] * 4, "f4"), le(8, h[11] * 3, "f4"), le(9, h[12] * h[13] + 1, "u2"), None, g_city[0] + g_city[1], le(12, h[16] + h[17], "f4"), le(13, h[18] * h[19], "i2"), le(15, h[10], "i2"), bytes(lists[CUT_:]), squeeze(tex), bytes(pal)]
sec[6] = le(10, int(np.frombuffer(sec[5], "<u2")[-1]), "u2")

# ---------------------------------------------------------------- the engine, in 8 bits
e = open(SRC + "/assets/data/engines.bin", "rb").read(); import re
src = open(SRC + "/tools/gen_engines.py").read(); ns = {}
NV = next(n for n in range(1, 40) if sum(struct.unpack_from(">I", e, (i * 3 + 1) * 4)[0] for i in range(n * 4)) * 2 + n * 48 == len(e)); loops = [struct.unpack_from(">3I", e, i * 12) for i in range(NV * 4)]; print(NV, "engines")
snd = b""; rec = []
for at, n, rpm in loops:
    q = np.frombuffer(e, ">i2", n, NV * 48 + at * 2).astype(float); m = (n // 2) & ~7; F = np.fft.rfft(q); q = np.fft.irfft(F[:m // 2 + 1], m) * m / n
    z = adpcm(np.clip(np.round(q * 1.5), -32767, 32767)); rec += [len(snd), len(z), rpm]; snd += z
sec += [struct.pack("<%dI" % len(rec), *rec), snd]; print("engine sounds:", len(snd) // 1024, "KB")

# ---------------------------------------------------------------- the map for the touch screen: 4.2 m a dot
m = Image.open(SRC + "/assets/gfx/map.ia8.png"); M = 4.2; mk = lambda ch: np.array(ch.transform((256, 192), Image.Transform.AFFINE, (M / 3, 0, (-418 - x0) / 3, 0, M / 3, (-384 - z0) / 3), Image.Resampling.BILINEAR)).astype(float) / 255
I, A = mk(m.getchannel(0)), mk(m.getchannel(1)); v = I * A; idx = np.clip(np.round(v * 11), 0, 11).astype(np.uint8) + 1; idx[:, 196:] = 13
im = Image.fromarray(idx); dr = ImageDraw.Draw(im); dr.line([196, 0, 196, 191], fill=14)
for y in (136, 164): dr.rounded_rectangle([200, y, 252, y + 22], 4, fill=14)
P = [(0, 0, 0)] + [(12 + 150 * t / 11, 10 + 120 * t / 11, 30 + 200 * t / 11) for t in range(12)] + [(8, 6, 18), (70, 34, 110), (0, 0, 0)]
sec += [squeeze(np.array(im).tobytes()), rgb15(P)]
import wave
sfx, tab = b"", []
for n in ("crash", "count", "go", "check", "win", "lose"):
    with wave.open(f"{SRC}/assets/audio/{n}.wav") as w: q = np.frombuffer(w.readframes(w.getnframes()), "<i2"); z = adpcm(q[: len(q) & ~7], 1); tab += [len(sfx), len(z), w.getframerate()]; sfx += z
sec += [struct.pack("<%dI" % len(models), *[a - CUT_ for a in models]), struct.pack("<%dI" % len(tab), *tab), sfx, struct.pack("<%dI" % len(fleet), *[a - CUT_ for a in fleet]), struct.pack("<%dI" % len(simple), *[a - CUT_ for a in simple])]
print('squeezed: textures', len(sec[12]) // 1024, 'map', len(sec[16]) // 1024, 'KB'); hm = H_MAP.ravel(); hm = np.diff(hm, prepend=np.int16(0)).astype('<i2').tobytes(); sec += [g_hway[0] + g_hway[1], w_hway[0] + w_hway[1], squeeze(hm[0::2] + hm[1::2])]; print('heights', len(sec[-1]) // 1024, 'KB')

# ---------------------------------------------------------------- the two areas, each a file of its own: only one is in memory at a time. At the gates each has a little of the other, for the eye
CH = "<6iII4H2h"; SZ = struct.calcsize(CH); GATE_AT = ((-441, 20), (421, 250)); allglow = sec[1]
def far_from_gate(c): return min(np.hypot(max(c[0] / 16 - x, 0, x - c[3] / 16), max(c[2] / 16 - z, 0, z - c[5] / 16)) for x, z in GATE_AT)
import zlib; AREA_ID = zlib.crc32(bytes(lists) + bytes(chunks) + bytes(hchunks)) & 0x7fffffff
def area(name, own, others, parts):
    L_, seen, ch, gs = bytearray(), {}, bytearray(), bytearray()
    def move(at):
        if at == 0xffffffff: return at
        if at not in seen: seen[at] = len(L_); L_.extend(lists[at: at + 4 + 4 * struct.unpack_from("<I", lists, at)[0]])
        return seen[at]
    for c in own + others: q = list(c); q[6], q[7] = move(q[6]), move(q[7]); g = q[10]; q[10] = len(gs) // 12; gs.extend(allglow[g * 12: (g + q[11]) * 12]); ch.extend(struct.pack(CH, *q))
    parts = {0: bytes(ch), 1: bytes(gs), 26: bytes(L_), **parts}; pos = 4 * 30; body = b""; offs = [0] * 27
    for k, s in parts.items(): offs[k] = pos + len(body); body += s + bytes(-len(s) % 4)
    b = struct.pack("<30I", len(own) + len(others), len(own), AREA_ID, *offs) + body; os.makedirs(OUT + "/../nitro", exist_ok=True); open(OUT + "/../nitro/" + name, "wb").write(b); print(name, len(own), "+", len(others), "chunks,", len(L_) // 1024, "KB of lists, in all", len(b) // 1024, "KB"); return len(b)
cc = list(struct.iter_unpack(CH, bytes(chunks))); hc = list(struct.iter_unpack(CH, bytes(hchunks)))
SIZES = (area("city.bin", cc, [c for c in hc if far_from_gate(c) < 150], {k: sec[k] for k in (2, 3, 4, 5, 6, 7, 9, 10)}), area("highway.bin", hc, [c for c in cc if far_from_gate(c) < 110 and c[3] - c[0] < 16 * 400], {23: sec[23], 24: sec[24], 25: sec[25]})); AREA_MOST = max(SIZES)
for k in (0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 23, 24, 25): sec[k] = b""
head = [NC, NH, *h[7:22], sky_at - CUT_, car_at - CUT_, wheel_at - CUT_]; pos = 4 * (len(head) + 2 + len(sec)); pos = pos + 31 & ~31; body = b""; offs = []
for s in sec: offs.append(pos + len(body)); body += s + bytes(-len(s) % 32)
H = struct.pack("<%dI2f%dI" % (len(head), len(sec)), *head, x0, z0, *offs); open(OUT + "/world.bin", "wb").write(H + bytes(-len(H) % 32) + body); print(len(H + body) // 1024, "KB")
with open(os.path.dirname(OUT) + "/source/made.h", "w") as f:
    f.write("/* made by tools/convert.py */\n" + "".join("#define TEX_%s 0x%xu\n#define PAL_%s %d\n" % (n.upper(), TEX[n][0], n.upper(), TEX[n][1]) for n in ("glow", "shadow", "logo", "decal")) + "#define AREA_MOST %d\n#define HIGHWAY_SIZE %d\n#define AREA_ID 0x%x\n" % (AREA_MOST + 31 & ~31, SIZES[1], AREA_ID) + LOOKS_H + "#define HEAD %d\n#define MAP_X(x) (((x) + 418) * (1 / 4.2f))\n#define MAP_Z(z) (((z) + 384) * (1 / 4.2f))\n" % len(head) + "/* axles, how far out the wheels stand, their radius, how many, polygons */\nstatic const struct { float front, rear, track, r; int wheels, poly; } GEO[] = {\n" + "".join("    { %.2ff, %.2ff, %.3ff, %.2ff, %d, %d },\n" % g for g in GEO) + "};\n/* the colour each one is sold in */\nstatic const uint8_t FACTORY[][3] = { " + ", ".join("{ %d, %d, %d }" % c for c in CLR) + " };\n")
