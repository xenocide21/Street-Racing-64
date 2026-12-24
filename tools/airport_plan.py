"""The airport's map: runways, taxiways, the speedway between them, the terminal and the road round it all. gen_airport.py builds the
place from it. Metres; x is east, z is south. The way in from the highway is in the south. `python3 tools/airport_plan.py out.png`
draws the plan."""
import sys
import numpy as np
from roads import curve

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
STANDS = [(-515, -252, 130, 22), (-275, -252, 270, 22), (-370, -626, 300, 16)]
TOWER = (285, 215)
PLANES = [(-250, 95, 90), (-130, 95, -90), (-60, 85, 90), (60, 85, -90), (130, 95, 90), (250, 95, -90), (-250, 180, 90), (250, 175, -90), (-780, 20, 90), (560, -560, 25), (-630, 60, 0)]

if __name__ == "__main__":
    from PIL import Image, ImageDraw, ImageFont
    import os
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
    im.resize((W_, H_), Image.LANCZOS).save(sys.argv[1])
    for n, R in ROADS.items():
        L = R["line"]; t = np.gradient(L, axis=0); h = np.unwrap(np.arctan2(t[:, 0], t[:, 1])); c = abs(np.convolve(np.gradient(h), np.ones(9) / 9, "same")[6:-6]).max() if len(L) > 20 else 0; print("%-11s %5d m  tightest %6.0f m" % (n, len(L), 1 / max(c, 1e-4)))
