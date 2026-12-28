"""The airport's map: runways, taxiways, the speedway between them, the terminal and the road round it all. gen_airport.py builds the
place from it. Metres; x is east, z is south. The way in from the highway is in the south. `python3 tools/airport_plan.py out.png`
draws the plan."""
import hashlib, os, sys, tempfile
import numpy as np
from roads import curve, smooth

X0, X1, Z0, Z1 = -960.0, 960.0, -736.0, 640.0
RUNWAY, STRIP, OVAL, TAXI, RING, FRONT, LINK = 22.0, 15.0, 9.0, 8.0, 7.0, 6.5, 6.0          # half widths
OC, OL, OR = (-370.0, -440.0), 290.0, 150.0                     # the speedway: its middle, half a straight, the radius of its turns
D0, D1 = np.array((250.0, -606.0)), np.array((770.0, 236.0))    # the short runway, where the drag races are
ROADS = {}                                  # name: line, half width, kind
def add(name, kind, hw, line): ROADS[name] = dict(kind=kind, hw=hw, line=np.asarray(line, float))
def straight(*p):
    out = []
    for a, b in zip(np.array(p[:-1], float), np.array(p[1:], float)): n = int(np.hypot(*(b - a))); out.append(a + (b - a) * np.linspace(0, 1, n + 1)[:-1, None])
    return np.concatenate(out + [np.array(p[-1:], float)])
def arc(c, r, a0, a1): a = np.radians(np.linspace(a0, a1, int(abs(a1 - a0) / 180 * np.pi * r) + 1)); return np.stack([c[0] + r * np.sin(a), c[1] + r * np.cos(a)], 1)
def on_strip(t): return D0 + (D1 - D0) * t

add("RUNWAY", "runway", RUNWAY, straight((-860, -110), (860, -110)))
add("STRIP", "runway", STRIP, straight(D0, D1))
add("TAXIWAY", "taxi", TAXI, straight((-860, 20), (860, 20)))
for k, x in enumerate((-860, -430, 0, 380, 860)): add("CROSS_%d" % k, "taxi", TAXI, straight((x, -110), (x, 20)))
(ox, oz), a = OC, OL
add("OVAL", "oval", OVAL, np.concatenate([straight((ox - a, oz + OR), (ox + a, oz + OR)), arc((ox + a, oz), OR, 0, 180), straight((ox + a, oz - OR), (ox - a, oz - OR)), arc((ox - a, oz), OR, 180, 360)]))
add("INFIELD", "oval", 7.0, curve([(ox + 200, oz + OR), (ox + 60, oz + 70), (ox + 110, oz - 20), (ox - 20, oz - 70), (ox - 110, oz + 30), (ox - 210, oz - 40), (ox - 200, oz - OR)], 270, 200))
add("GATE", "road", FRONT, straight((0, 632), (0, 500)))
add("ARRIVE", "road", FRONT, curve([(0, 500), (-190, 452), (-340, 335)], 235, 340 - 360 + 180))
add("LEAVE", "road", FRONT, curve([(340, 335), (190, 452), (0, 500)], 0, 305))
add("KERBSIDE", "road", 9.0, straight((-340, 335), (340, 335)))
W, E = [(-340, 335), (-600, 400), (-850, 270), (-915, -60), (-905, -470), (-760, -676), (-370, -694), (250, -694)], [(250, -694), (640, -690), (870, -560), (922, -150), (890, 220), (620, 400), (340, 335)]
add("RING_W", "road", RING, curve(W, 265, 90)); add("RING_E", "road", RING, curve(E, 90, 275))
add("APRON_W", "taxi", TAXI, straight((-430, 20), (-430, 335))); add("APRON_E", "taxi", TAXI, straight((380, 20), (380, 335)))
def ring_at(x=None, z=None, east=False):
    L = ROADS["RING_E" if east else "RING_W"]["line"]; k = abs(L[:, 1] - z).argmin() if x is None else abs(L[:, 0] - x).argmin(); return tuple(L[k])
add("END_W", "taxi", LINK, straight((-860, -110), ring_at(z=-110))); add("END_E", "taxi", LINK, straight((860, -110), ring_at(z=-110, east=True)))
add("TO_STRIP", "taxi", LINK, straight((250, -694), D0)); add("FROM_STRIP", "taxi", LINK, straight(D1, ring_at(z=236, east=True)))
add("TO_OVAL", "taxi", LINK, straight((-430, -110), (-430, oz + OR))); add("OVAL_N", "taxi", LINK, straight((ox, oz - OR), (ox, -694)))
# what stands there: x, z, width, depth
TERMINAL = [(0, 268, 520, 56), (-190, 170, 34, 150), (0, 160, 34, 170), (190, 170, 34, 150)]
HANGARS = [(-700, 120, 90, 70), (-590, 120, 90, 70), (-700, 250, 90, 60), (530, 110, 90, 64), (520, 240, 110, 70), (640, 330, 90, 50)]
CARGO = [(-560, 270, 120, 50)]
STANDS = [(-515, -252, 130, 22), (-275, -252, 270, 22), (-450, -626, 140, 16), (-290, -626, 140, 16)]
TOWER = (285, 215)
PLANES = [(-250, 95, 90), (-130, 95, -90), (-60, 85, 90), (60, 85, -90), (130, 95, 90), (250, 95, -90), (-250, 180, 90), (250, 175, -90), (-700, 52, 0), (560, -560, 25), (-600, 52, 0)]

SIGNS = [(22, 545, 180, 0), (-458, 322, 90, 1), (408, 322, 270, 2), (24, 485, 0, 3), (-405, -150, 180, 1), (268, -655, 0, 2), (-392, 8, 180, 1), (408, -150, 90, 2)]          # x, z, which way it faces, what it says: TERMINAL, SPEEDWAY, DRAG STRIP, HIGHWAY
PARKED = [398, 434]                         # rows of parked cars, x from -150 to 150
DRIVE_THROUGH = 4                           # this hangar is open at both ends, west and east
PAVED = [("apron", -422, 28, 372, 240), ("apron", -760, 28, -530, 222), ("apron", -640, 200, -438, 302), ("apron", 388, 28, 600, 302), ("apron", 560, 268, 704, 306),       # x, z to x, z, beside the roads
         ("bays", -165, 370, 165, 460), ("asph", -70, 344, -56, 370), ("asph", 56, 344, 70, 370), ("walk", -260, 296, 260, 326),
         ("asph", -556, -326, -340, -304.5), ("asph", -606, -319, -556, -298.6), ("asph", -340, -319, -294, -298.6), ("asph", -424.4, -216, -399, -184)]      # the pit lane with its way in and out, and where one signs up for the endurance races
PIT_WALL, PIT_BOX = (-552, -304, -344, -302.6), [(-410 - 30 * k, -322) for k in range(4)]          # the lane is driven toward +x; src/pits.h has the same numbers
PIT_GATE = (-395, -200)

# ---------------------------------------------------------------- the roads as a net: cut where they meet
KINDS = {n: R["kind"] for n, R in ROADS.items()}
def _net():
    ends = []                               # the places where a road starts or ends, or crosses another one
    def node(p):
        for k, q in enumerate(ends):
            if np.hypot(q[0] - p[0], q[1] - p[1]) < 4: return k
        ends.append((float(p[0]), float(p[1]))); return len(ends) - 1
    lines = {n: R["line"] for n, R in ROADS.items()}
    for n, L in lines.items():
        if n != "OVAL": node(L[0]); node(L[-1])
    for a, b in (("STRIP", "RUNWAY"), ("STRIP", "TAXIWAY")): A, B = lines[a], lines[b]; d = np.hypot(A[:, None, 0] - B[None, :, 0], A[:, None, 1] - B[None, :, 1]); node(A[np.unravel_index(d.argmin(), d.shape)[0]])
    net = {}
    for n, L in lines.items():
        cuts = {}
        for k, q in enumerate(ends):
            d = np.hypot(*(L - q).T); i = int(d.argmin())
            if d[i] < 4: cuts[i] = k
        at_ = sorted(cuts)
        if n == "OVAL": L = np.concatenate([L[at_[0]:-1], L[:at_[0] + 1]]); at_ = [i - at_[0] for i in at_]; cuts = dict(zip(at_, [cuts[i] for i in sorted(cuts)])); at_.append(len(L) - 1); cuts[at_[-1]] = cuts[0]
        for j, (i, e) in enumerate(zip(at_, at_[1:])): net[n if len(at_) == 2 else "%s_%d" % (n, j)] = dict(a=cuts[i], b=cuts[e], hw=ROADS[n]["hw"], kind=ROADS[n]["kind"], line=L[i:e + 1], of=n)
    return ends, net
NODES, NET = _net()

# ---------------------------------------------------------------- the ground: level, but for the turns of the speedway, which are banked
BANK, BANK_IN, BANK_OUT = .105, -20.0, 14.0          # how steep, and from where to where across the oval's line
def from_oval(x, z):
    """metres outside the oval's middle line; below zero inside it"""
    dx = np.maximum(abs(x - OC[0]) - OL, 0); return np.hypot(dx, z - OC[1]) - OR
def _height(x, z):
    x, z = np.asarray(x, float), np.asarray(z, float); d = from_oval(x, z); t = smooth(232, 350, abs(x - OC[0])); up = np.clip(d - BANK_IN, 0, BANK_OUT - BANK_IN) * BANK
    return up * t * (1 - smooth(BANK_OUT + 5, BANK_OUT + 34, d))
HC = 8.0; HX, HZ = np.arange(X0, X1 + 1, HC), np.arange(Z0, Z1 + 1, HC); HG = np.round(_height(*np.meshgrid(HX, HZ)) * 128) / 128
def height(x, z):
    """the ground as the game has it: known every 8 m, and straight in between"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); a = np.clip((x - X0) / HC, 0, len(HX) - 1.001); b = np.clip((z - Z0) / HC, 0, len(HZ) - 1.001); i, j = a.astype(int), b.astype(int); a = a - i; b = b - j
    return (HG[j, i] * (1 - a) + HG[j, i + 1] * a) * (1 - b) + (HG[j + 1, i] * (1 - a) + HG[j + 1, i + 1] * a) * b

# ---------------------------------------------------------------- pictures of it all, a pixel a metre: how far it is to the edge of something
PW, PH = int(X1 - X0), int(Z1 - Z0)
def _away(mask, most=40):
    """metres from each pixel to the nearest one that is set, at most so many"""
    d = np.where(mask, 0.0, 1e3)
    for k in range(1, mask.shape[0]): d[k] = np.minimum(d[k], d[k - 1] + 1)
    for k in range(mask.shape[0] - 2, -1, -1): d[k] = np.minimum(d[k], d[k + 1] + 1)
    d = np.minimum(d, most) ** 2; out = d.copy()
    for s in range(1, most):
        out[:, s:] = np.minimum(out[:, s:], d[:, :-s] + s * s); out[:, :-s] = np.minimum(out[:, :-s], d[:, s:] + s * s)
    return np.sqrt(np.minimum(out, most * most))
def signed(mask):
    """to the edge of what is set: above zero outside, below zero in it"""
    return np.where(mask, .5 - _away(~mask), _away(mask) - .5)
def sample(F, x, z):
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); a = np.clip(x - X0 - .5, 0, PW - 1.001); b = np.clip(z - Z0 - .5, 0, PH - 1.001); i, j = a.astype(int), b.astype(int); a = a - i; b = b - j
    return (F[j, i] * (1 - a) + F[j, i + 1] * a) * (1 - b) + (F[j + 1, i] * (1 - a) + F[j + 1, i + 1] * a) * b
GX, GZ = np.meshgrid(X0 + .5 + np.arange(PW), Z0 + .5 + np.arange(PH))
def _along(L, r):
    """what lies within r of a line"""
    m = np.zeros((PH, PW), bool); R = int(r) + 2
    for x, z in L[::3]: i, j = int(x - X0), int(z - Z0); c = np.s_[max(0, j - R):j + R + 1, max(0, i - R):i + R + 1]; m[c] |= (GX[c] - x) ** 2 + (GZ[c] - z) ** 2 < r * r
    return m
def _box(x0, z0, x1, z1): return (GX > x0) & (GX < x1) & (GZ > z0) & (GZ < z1)
def road_edge(n):
    """how far beyond the edge of one road each pixel is, exact near it"""
    R = ROADS[n]; L = R["line"]; d = np.full((PH, PW), 60.0); s = max(1, int(R["hw"]))
    for q in range(0, len(L), 24):
        P = L[q:q + 25]; lo, hi = P.min(0) - 60, P.max(0) + 60; c = np.s_[max(0, int(lo[1] - Z0)):max(0, int(hi[1] - Z0)), max(0, int(lo[0] - X0)):max(0, int(hi[0] - X0))]; gx, gz = GX[c], GZ[c]
        if not gx.size: continue
        for a, b in zip(P[:-1:4], P[4::4] if (len(P) - 1) % 4 == 0 else np.concatenate([P[4::4], P[-1:]])): v = b - a; t = np.clip(((gx - a[0]) * v[0] + (gz - a[1]) * v[1]) / max(v @ v, 1e-6), 0, 1); d[c] = np.minimum(d[c], np.hypot(gx - a[0] - v[0] * t, gz - a[1] - v[1] * t) - R["hw"])
    return d
def _inside(P):
    m = np.zeros((PH, PW), bool)
    for (x0, z0), (x1, z1) in zip(P, np.roll(P, -1, 0)):
        if z0 != z1: m ^= ((GZ > min(z0, z1)) & (GZ <= max(z0, z1))) & (GX < x0 + (GZ - z0) * (x1 - x0) / (z1 - z0))
    return m
def box_edge(x0, z0, x1, z1): dx, dz = np.maximum(x0 - GX, GX - x1), np.maximum(z0 - GZ, GZ - z1); return np.where((dx < 0) & (dz < 0), np.maximum(dx, dz), np.hypot(np.maximum(dx, 0), np.maximum(dz, 0)))

ROAD_CLOSED = 2                             # in the net: one-way 1, no traffic 2, see src/roads.h
FENCE, WALL = 6.0, 2.5                      # from the edge of the perimeter road to the fence; from that of the speedway to its wall
def plane_axes(h): f = np.array([np.sin(np.radians(h)), np.cos(np.radians(h))]); return f, np.array([-f[1], f[0]])
def _solid():
    ring = np.concatenate([ROADS["RING_W"]["line"], ROADS["RING_E"]["line"], ROADS["KERBSIDE"]["line"][::-1]]); front = np.concatenate([ROADS["ARRIVE"]["line"], ROADS["KERBSIDE"]["line"], ROADS["LEAVE"]["line"]])
    free = _inside(ring[::4]) | _inside(front[::4]) | (EDGES["RING_W"] < FENCE) | (EDGES["RING_E"] < FENCE) | (EDGES["ARRIVE"] < 3) | (EDGES["LEAVE"] < 3) | (EDGES["GATE"] < 3); s = ~free
    for k, (x, z, w, d) in enumerate(TERMINAL + HANGARS + CARGO + STANDS):
        if k == len(TERMINAL) + DRIVE_THROUGH: s |= _box(x - w / 2, z - d / 2, x + w / 2, z - d / 2 + 5) | _box(x - w / 2, z + d / 2 - 5, x + w / 2, z + d / 2)
        else: s |= _box(x - w / 2, z - d / 2, x + w / 2, z + d / 2)
    s |= np.hypot(GX - TOWER[0], GZ - TOWER[1]) < 9
    for x, z, h, _ in SIGNS: s |= _box(x - 3.5, z - 2.5, x + 3.5, z + 2.5) if h in (0, 180) else _box(x - 2.5, z - 3.5, x + 2.5, z + 3.5)
    s |= _box(-374, -342, -366, -334) | _box(*PIT_WALL) | _box(PIT_GATE[0] - 3, PIT_GATE[1] - 8, PIT_GATE[0] + 3, PIT_GATE[1] + 8)
    for x, _ in PIT_BOX: s |= _box(x - 7, -331, x + 7, -327)
    for z in PARKED: s |= _box(-151, z - 2.8, 151, z + 2.8)
    for x, z, h in PLANES: f, r = plane_axes(h); u, v = (GX - x) * f[0] + (GZ - z) * f[1], (GX - x) * r[0] + (GZ - z) * r[1]; s |= (abs(u) < 17) & (abs(v) < 2.4)
    d = from_oval(GX, GZ); gap = ((abs(GX + 430) < 9) & (GZ > OC[1])) | ((abs(GX - OC[0]) < 9) & (GZ < OC[1])); s |= (d > OVAL + WALL) & (d < OVAL + WALL + 7) & ~gap
    return s
def _pictures():
    """they take half a minute, so they are kept until this file changes"""
    global EDGES
    here = os.path.abspath(__file__); key = hashlib.sha1(open(here, "rb").read()).hexdigest(); kept = os.path.join(tempfile.gettempdir(), "airport-%s.npz" % key[:16])
    if os.path.exists(kept): q = np.load(kept, allow_pickle=False); return q["pave"], q["solid"], q["room"]
    EDGES = {n: road_edge(n) for n in ROADS}; pave = np.minimum.reduce(list(EDGES.values()) + [box_edge(*p[1:]) for p in PAVED]).astype(np.float32); s = _solid(); q = dict(pave=pave, solid=s, room=signed(s).astype(np.float32)); np.savez(kept, **q)
    return q["pave"], q["solid"], q["room"]
PAVE, SOLID, ROOM = _pictures()             # PAVE: how far beyond the edge of anything paved
def edge(x, z): return sample(PAVE, x, z)
def room(x, z): return sample(ROOM, x, z)            # metres to the nearest wall, fence or plane; below zero in it

if __name__ == "__main__":
    from PIL import Image, ImageDraw, ImageFont
    S = 2; W_, H_ = int(X1 - X0), int(Z1 - Z0); im = Image.new("RGB", (W_ * S, H_ * S), (34, 50, 42)); d = ImageDraw.Draw(im); P = lambda x, z: ((x - X0) * S, (z - Z0) * S); T = lambda L: [P(*p) for p in L]
    fp = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets"); ft = lambda n: ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", n * S)
    box = lambda x, z, w, h, c, o=None: d.rectangle([*P(x - w / 2, z - h / 2), *P(x + w / 2, z + h / 2)], fill=c, outline=o, width=2 * S)
    box(-25, 130, 800, 232, (66, 70, 82)); box(0, 415, 330, 90, (52, 56, 68))                 # the apron, and the car park
    for x in range(-150, 151, 15):
        for z in (390, 420): d.line(T([(x, z - 9), (x, z + 9)]), fill=(120, 126, 140), width=S)
    d.line(T(straight((-680, -560), (-680, -560))), fill=0)
    COL = dict(runway=(104, 110, 126), oval=(255, 120, 96), taxi=(150, 130, 70), road=(236, 238, 245))
    for wide, dark in ((5, True), (0, False)):
        for kind in ("taxi", "road", "runway", "oval"):
            for n, R in ROADS.items():
                if R["kind"] == kind: L = T(R["line"]); w = int((R["hw"] * 2 + wide) * S); c = (12, 14, 20) if dark else COL[kind]; d.line(L, fill=c, width=w, joint="curve"); [d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=c) for x, y in (L[0], L[-1]) if kind != "runway"]
    for a, b, w in (((-860, -110), (860, -110), RUNWAY), (D0, D1, STRIP)):
        a, b = np.array(a, float), np.array(b, float); u = (b - a) / np.hypot(*(b - a)); n = np.array([-u[1], u[0]]); L = np.hypot(*(b - a))
        for s in np.arange(60, L - 80, 50): d.line(T([a + u * s, a + u * (s + 28)]), fill=(245, 245, 250), width=2 * S)
        for e in (a + u * 10, b - u * 34):
            for q in np.linspace(-.8, .8, 8): d.line(T([e + n * w * q, e + u * 24 + n * w * q]), fill=(245, 245, 250), width=S)
    for b in TERMINAL: box(*b, (150, 170, 200), (220, 236, 255))
    for b in HANGARS: box(*b, (112, 120, 140), (180, 190, 210))
    for b in CARGO: box(*b, (150, 120, 90), (210, 180, 140))
    for b in STANDS: box(*b, (190, 80, 150), (250, 170, 220))
    x, y = P(*TOWER); d.ellipse([x - 14 * S, y - 14 * S, x + 14 * S, y + 14 * S], fill=(120, 230, 220), outline=(230, 255, 250), width=2 * S)
    for x, z, h in PLANES:
        f = np.array([np.sin(np.radians(h)), np.cos(np.radians(h))]); r = np.array([-f[1], f[0]]); c = np.array([x, z]); q = lambda a, b: P(*(c + f * a + r * b))
        d.line([q(-21, 0), q(21, 0)], fill=(250, 250, 255), width=5 * S); d.polygon([q(6, 0), q(-9, 20), q(-13, 20), q(-5, 0), q(-13, -20), q(-9, -20)], fill=(250, 250, 255)); d.polygon([q(-15, 0), q(-22, 8), q(-22, -8)], fill=(250, 250, 255))
    def label(x, z, t, n=20, c=(255, 255, 255)): d.text(P(x, z), t, font=ft(n), fill=c, anchor="mm", stroke_width=3 * S, stroke_fill=(10, 12, 20))
    label(-80, -110, "MAIN RUNWAY, 1.7 KM", 24, (255, 224, 130)); label(470, -420, "DRAG STRIP", 24, (255, 224, 130)); label(470, -392, "1 KM RUNWAY", 14); label(-370, -470, "SPEEDWAY", 28, (255, 170, 150)); label(-370, -438, "2.1 KM OVAL + INFIELD", 14); label(0, 268, "TERMINAL", 22)
    label(120, 604, "FROM THE HIGHWAY", 18, (160, 235, 190)); label(-250, -252, "GRANDSTAND", 13, (255, 200, 235)); label(285, 190, "TOWER", 13, (170, 250, 240)); label(-645, 185, "HANGARS", 16); label(575, 175, "HANGARS", 16); label(-560, 270, "CARGO", 14); label(-700, 420, "PERIMETER ROAD, 5.4 KM LAP", 17, (220, 230, 245)); label(-200, 20, "TAXIWAY", 14, (255, 225, 150)); label(0, 415, "CAR PARK", 14)
    for n, R in NET.items(): print("%-11s %5d m  %d to %d" % (n, len(R["line"]), R["a"], R["b"]))
    im.resize((W_, H_), Image.LANCZOS).save(sys.argv[1])
    for n, R in ROADS.items():
        L = R["line"]; t = np.gradient(L, axis=0); h = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); c = abs(np.convolve(np.gradient(h), np.ones(9) / 9, "same")[6:-6]).max() if len(L) > 20 else 0; print("%-11s %5d m  tightest %6.0f m" % (n, len(L), 1 / max(c, 1e-4)))
