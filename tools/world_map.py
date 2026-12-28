#!/usr/bin/env python3
"""One map of the whole game: the city, the raceway, the highway, the hillside and the airport, each joined to the others at the gates that
lead there. PLACE says where an area lies, on the city's own map; x is east, z is south. `python3 tools/world_map.py out.png [pixels a metre]` draws the poster,
with no arguments it makes the picture the game shows (assets/gfx/worldmap.ci4.png, 10 m a pixel; src/ui.c puts the names on it)."""
import os, re, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import airport_plan as A, highway_plan as W, hill_plan as H
from deck_plan import LOOP_X, LOOP_R, LOOP_TOP

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
AIR = 1436.0; COAST = 1010.0; RACE = np.array([1520.0, 20.0]); RALLY = np.array([-390.0, 1850.0])       # how far north the airport lies; where the bridge meets the hillside; the middle of the raceway, and of the rally park
PLACE = dict(city=lambda p: p, highway=lambda p: p, airport=lambda p: p - (0, AIR), hills=lambda p: np.stack([214 - (p[:, 1] - 150), COAST + p[:, 0] + 505], 1), track=lambda p: p + RACE, rally=lambda p: p + RALLY)
XS = [-400, -285, -140, 0, 120, 255, 380]; ZS = [-340, -225, -110, 20, 145, 250, 350]; BIG = {0, 3, 6}
def track(name="TRACK"):
    s = open(ROOT + "/src/%s_line.h" % name.lower()).read(); at = [int(v) for v in re.search(name + r"_FROM\[\] = \{([^}]*)\}", s)[1].split(",") if v.strip()]; p = np.array([(int(a), int(b)) for a, b in re.findall(r"\{ (-?\d+), (-?\d+) \}", s[s.index(name + "_LINE["):])], float) / 16
    return [p[a:b] for a, b in zip(at, at[1:])]
B = (-1070.0, 2130.0, -2210.0, 2180.0)       # what the picture shows

def draw(S, least=0):       # least: no road narrower than this, in metres
    size = int((B[1] - B[0]) * S), int((B[3] - B[2]) * S); T = lambda L: [((x - B[0]) * S, (z - B[2]) * S) for x, z in np.asarray(L, float)]
    im = Image.new("RGB", size, (13, 26, 48)); d = ImageDraw.Draw(im); glow = Image.new("RGB", size); g = ImageDraw.Draw(glow)
    def blob(L, w, c): L = T(L); d.line(L, fill=c, width=int(w * S), joint="curve"); [d.ellipse([x - w * S / 2, y - w * S / 2, x + w * S / 2, y + w * S / 2], fill=c) for x, y in (L[0], L[-1])]
    LAND, PARK, BLOCK = (24, 38, 46), (28, 52, 48), (36, 42, 66)
    # the land: the plain in the north with the shore of highway_plan.py, and the hillside's own coast over the bay
    x = np.arange(B[0], B[1] + 1, 10.0); s = np.where(abs(x) < 960, W.shore(np.clip(x, -960, 960)), np.where(x > 0, 610, 660) + (6 + np.minimum(8, (abs(x) - 960) / 20)) * np.sin(np.asarray(x) / 37)); d.polygon(T(np.concatenate([[(B[0], B[2]), (B[1], B[2])], np.stack([x, s], 1)[::-1]])), fill=LAND)
    z = np.arange(-392, 393, 8.0); shore = np.stack([H.coast(z), z], 1); isle = np.concatenate([shore, np.stack([np.linspace(-440, 560, 60), 408 + 9 * np.sin(np.linspace(0, 19, 60))], 1), np.stack([572 + 8 * np.sin(z / 40), z], 1)[::-1], np.stack([np.linspace(560, -440, 60), -408 + 9 * np.sin(np.linspace(0, 17, 60))], 1)]); isle = PLACE["hills"](isle); d.polygon(T(isle), fill=PARK)
    for L in (np.concatenate([isle, isle[:1]]), np.stack([x, s], 1)): d.line(T(L), fill=(70, 110, 120), width=int(4 * S), joint="curve")
    # the grounds of each area
    d.rounded_rectangle([*T([(-440, -380)])[0], *T([(420, 395)])[0]], 70 * S, fill=(30, 34, 54))
    for a, b, i in zip(XS, XS[1:], range(6)):
        for e, f, j in zip(ZS, ZS[1:], range(6)): d.rounded_rectangle([*T([(a + 13, e + 13)])[0], *T([(b - 13, f - 13)])[0]], 8 * S, fill=BLOCK)
    ring = np.concatenate([A.ROADS[n]["line"] for n in ("RING_W", "RING_E")] + [A.ROADS["KERBSIDE"]["line"][::-1]]); d.polygon(T(PLACE["airport"](ring)), fill=PARK); box = lambda q, c: d.rectangle([*T(PLACE["airport"](np.array([(q[0] - q[2] / 2, q[1] - q[3] / 2)])))[0], *T(PLACE["airport"](np.array([(q[0] + q[2] / 2, q[1] + q[3] / 2)])))[0]], fill=c)
    for p in A.PAVED: box(((p[1] + p[3]) / 2, (p[2] + p[4]) / 2, p[3] - p[1], p[4] - p[2]), (52, 58, 74))
    for q in A.TERMINAL + A.HANGARS + A.CARGO: box(q, (132, 156, 190))
    for q in A.STANDS: box(q, (190, 84, 150))
    c = np.stack([np.cos(np.linspace(0, 2 * np.pi, 60)) * 520, np.sin(np.linspace(0, 2 * np.pi, 60)) * 375], 1); d.polygon(T(c + RACE), fill=PARK); d.polygon(T(c * (.76, .78) + RALLY), fill=PARK)
    # roads, the lower ones first
    roads = []
    for L in track(): roads.append((PLACE["track"](L), 14, (255, 116, 96)))
    for L in track("RALLY"): roads.append((PLACE["rally"](L), 14, (255, 116, 96)))
    for k, a in enumerate(XS): roads.append(([(a, -340 + (62 if k in (0, 6) else 0)), (a, 350 - (62 if k in (0, 6) else 0))], 20 if k in BIG else 13, (120, 176, 255)))
    for k, a in enumerate(ZS): roads.append(([(-400 + (62 if k in (0, 6) else 0), a), (380 - (62 if k in (0, 6) else 0), a)], 20 if k in BIG else 13, (120, 176, 255)))
    for cx, cz, a0 in ((-338, -278, 180), (318, -278, 270), (318, 288, 0), (-338, 288, 90)): t = np.radians(np.linspace(a0, a0 + 90, 20)); roads.append((np.stack([cx + 62 * np.cos(t), cz + 62 * np.sin(t)], 1), 20, (120, 176, 255)))
    for R in H.ROADS.values(): roads.append((PLACE["hills"](R["line"]), max(12, R["hw"] * 2.2), (120, 230, 160)))
    for n, R in A.ROADS.items(): roads.append((PLACE["airport"](R["line"]), R["hw"] * 2, dict(runway=(214, 220, 236), taxi=(140, 128, 84), oval=(255, 116, 96), road=(190, 140, 255))[R["kind"]]))
    gate = {n: np.array(W.NODE[n + "_GATE"][:2]) for n in ("AIRPORT", "BRIDGE", "DOWNTOWN")}
    link = [([gate["AIRPORT"], (0, 640 - AIR)], 14, (255, 200, 80)), ([gate["DOWNTOWN"], (-400, 20)], 14, (255, 200, 80)), ([gate["BRIDGE"], (380, 250)], 14, (255, 200, 80))]
    for R in W.ROADS.values(): roads.append((R["line"], R["hw"] * 2, (255, 200, 80)))
    span = ([(214, 154), (214, COAST + 12)], 20, (255, 110, 84)); loop = (np.concatenate([[(LOOP_X, 344), (LOOP_X, LOOP_TOP)], np.stack([LOOP_X + LOOP_R + LOOP_R * np.cos(np.linspace(np.pi, 0, 14)), LOOP_TOP - LOOP_R * np.sin(np.linspace(np.pi, 0, 14))], 1), [(214, 350)]]), 12, (255, 110, 84))
    way = np.array([(380, 82), (640, 82), (900, 60), (RACE[0] - 455, 60)]); roads = [r for r in roads] + link + [loop, span]
    roads = [(L, max(w, least), c) for L, w, c in roads]
    for L, w, c in roads: blob(L, w + 9, (8, 11, 22))
    for k in range(0, 40): a, b = (np.array([np.interp(q, np.linspace(0, 1, 4), way[:, m]) for m in (0, 1)]) for q in (k / 40, (k + .5) / 40)); blob([a, b], 13, (255, 206, 90))
    a, b = PLACE["hills"](np.array([next((p["x"], p["z"]) for p in H.PADS if p["name"] == "rally")]))[0], RALLY + (318, -130)
    for k in range(0, 14): blob([a + (b - a) * k / 14, a + (b - a) * (k + .5) / 14], 13, (255, 206, 90))        # the way from its gate
    for L, w, c in roads: blob(L, w, c); g.line(T(L), fill=tuple(v // 3 for v in c), width=int((w + 14) * S), joint="curve")
    im = Image.fromarray(np.clip(np.array(im, np.int16) + np.array(glow.filter(ImageFilter.GaussianBlur(9 * S)), np.int16) // (99 if least else 2), 0, 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    P = PLACE["airport"](np.array([(q, -110.0) for q in np.arange(-800, 800, 60)])); [d.line(T([p, p + (30, 0)]), fill=(60, 66, 84), width=max(1, int(3 * S))) for p in P]
    return im, d, T, gate

def label(d, T, x, z, s, size, c, S, face="SairaStencilOne-Regular.ttf"): d.text(T([(x, z)])[0], s, font=ImageFont.truetype(ROOT + "/assets/fonts/" + face, int(size * S)), fill=c, anchor="mm", stroke_width=max(1, int(size * S * .11)), stroke_fill=(6, 8, 18))
if __name__ == "__main__" and len(sys.argv) < 2:
    im = draw(.4, 21)[0]; im = im.resize((im.width // 4, im.height // 4), Image.BOX)
    C = np.array([(13, 26, 48), (24, 38, 46), (28, 52, 48), (36, 42, 66), (52, 58, 74), (70, 110, 120), (132, 156, 190), (190, 84, 150), (120, 176, 255), (255, 200, 80), (120, 230, 160), (255, 116, 96), (214, 220, 236), (140, 128, 84), (190, 140, 255), (8, 11, 22)])
    a = np.array(im).astype(int); im = Image.fromarray(C[((a[:, :, None] - C) ** 2).sum(3).argmin(2)].astype(np.uint8)); im.save(ROOT + "/assets/gfx/worldmap.ci4.png"); print(im.size)
elif __name__ == "__main__":
    S = float(sys.argv[2]) if len(sys.argv) > 2 else .5; Q = S * 2; im, d, T, gate = draw(Q); t = lambda *a: label(d, T, *a[:5], Q)
    small = lambda x, z, s, c=(214, 226, 245), size=38: label(d, T, x, z, s, size, c, Q)
    t(1450, -2060, "STREET RACER 64", 116, (255, 206, 90)); t(1450, -1950, "THE WHOLE MAP", 72, (240, 244, 255))
    t(-10, -455, "THE CITY", 96, (200, 224, 255)); t(60, -1628, "THE AIRPORT", 84, (228, 210, 255)); t(-420, 1420, "THE HILLSIDE", 96, (200, 255, 220)); t(1520, -430, "SR64 RACEWAY", 84, (255, 200, 186)); t(-560, 720, "THE HIGHWAY", 80, (255, 224, 150))
    small(214 + 230, 800, "THE RED BRIDGE", (255, 170, 150)); small(-370, -1436 - 440, "SPEEDWAY", (255, 170, 150)); small(560, -1436 - 330, "DRAG STRIP"); small(RALLY[0], RALLY[1] - 20, "RALLY PARK", (255, 170, 150)); small(-60 - 420, -1436 - 62, "MAIN RUNWAY"); small(0, -1436 + 268, "TERMINAL"); small(860, -300, "TUNNEL", (255, 224, 150)); small(0, 640, "BAY STRAIGHT", (255, 224, 150))
    for (x, z), s, dx, dz in ((gate["AIRPORT"], "AIRPORT GATE", 250, 0), (gate["DOWNTOWN"], "DOWNTOWN GATE", 10, -56), (gate["BRIDGE"], "BRIDGE GATE", -20, 62), ((214, 400), "BRIDGE", 130, 0), ((214, COAST), "HILLSIDE GATE", 250, 0), ((380, 82), "RACEWAY GATE", 160, -48)):
        p = T([(x, z)])[0]; r = 20 * Q; d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=(255, 255, 255), outline=(240, 60, 90), width=int(9 * Q)); small(x + dx, z + dz, s, (255, 255, 255), 34)
    for k, (s, c) in enumerate((("CITY STREETS", (120, 176, 255)), ("HIGHWAY", (255, 200, 80)), ("HILL ROADS", (120, 230, 160)), ("RACE TRACKS", (255, 116, 96)), ("RUNWAYS", (214, 220, 236)), ("AIRPORT ROADS", (190, 140, 255)))):
        z = 1180 + k * 90; d.line(T([(1150, z), (1290, z)]), fill=c, width=int(24 * Q)); d.text(T([(1330, z)])[0], s, font=ImageFont.truetype(ROOT + "/assets/fonts/SairaStencilOne-Regular.ttf", int(54 * Q)), fill=(230, 236, 250), anchor="lm")
    d.line(T([(1150, 1800), (1650, 1800)]), fill=(230, 236, 250), width=int(8 * Q)); [d.line(T([(x, 1775), (x, 1825)]), fill=(230, 236, 250), width=int(8 * Q)) for x in (1150, 1650)]; small(1400, 1870, "500 METRES")
    im.resize((im.width // 2, im.height // 2), Image.LANCZOS).save(sys.argv[1]); print(im.width // 2, im.height // 2)
