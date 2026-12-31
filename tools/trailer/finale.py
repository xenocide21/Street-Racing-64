#!/usr/bin/env python3
"""The last trailer of Street Racer 64, for version 1.0: 78 bars, 124.8 s, 1080p30.
python3 finale.py FOLDER [out.mp4]      cut it. FOLDER holds the recordings, score.wav and logo.png
python3 finale.py FOLDER --sheet x.jpg  small pictures of every shot | --still BAR x.jpg | --only A B  draws those bars anew"""
import sys
import film
from film import *
if __name__ == "__main__": film.DIR = sys.argv[1]
GARAGE = """NORDEN N40|NORDEN N40 ESTATE|BRANNOCK RANCHER|BRANNOCK OUTLAW|WASP T3|HALCYON PARCEL|ALBARO GRILLO|ORYX TERRANE|HOSHU ARASHI|BRANNOCK HAULMASTER|NORDEN N60|BRANNOCK COPPERHEAD|HOSHU TANUKI|BRANNOCK RIDGEBACK|BRANNOCK VIGILANTE
ORYX SANDSTORM|STRAUBEN KOMET|NORDEN KURIER|KAZE RONIN|BRANNOCK IRONSIDE|HOSHU YAMA|ORYX SIDEWINDER|STRAUBEN GIPFEL|GALLUCCI MASTINO|KAZE RAIJIN|ALBARO FRECCIA|HALCYON COMET GT|GALLUCCI TEMPESTA|GALLUCCI IMPERATORE""".replace("\n", "|").split("|")
PARTS = ["RIMS|DEEP DISH", "WIDER TYRES|DEEP DISH", "BODY KIT|WIDEBODY", "CARBON HOOD|BLACKWEAVE", "GT WING|WIDEBODY", "HALO LIGHTS|HIGH BEAM", "TWIN PIPES|DEEP DISH", "TINTED GLASS|BASSLINE", "FRESH PAINT|CHROMA", "TRIBAL BLADES|CHROMA", "NEON|BASSLINE", "KAZE TENSHI|YOUR OWN"]
F, B, L = {"flash": 0}, {"flash": .5}, {"loud": 1.4}
MORPH = (8, "morph1100:25", 151 / 30, {"flash": .5, "loud": 1.0, "to": 1.0}); D = 58 / 30
def dance(bar): return D + (bar - 42) * BAR
CUT = [(0, 101, .3, {"loud": .4}), (1.5, "hwy:2", 7.6), (2.25, "chase:9", 11.2), (3, "black", 0),
       (4, 86, 3.3, {"zoom": 1.0, "loud": 1.2, "flash": 0}), (6, 87, .6, {"loud": 1.5}), (7, 88, .7, {"loud": 1.6}), MORPH,
       (20, 89, .8, B), (21, 90, .8), (22, 91, .8), (23, 92, .8), (24, 93, .8), (25, 94, .8), (26, 95, .8), (27, "derby:6", 6.4, L),
       (28, 73, 1.0, B), (28.5, 71, 1.0), (29, "rally:3", 11.0), (29.5, 60, .9), (30, "derby:1", 6.0, L), (30.5, 55, 1.5, L), (31, 64, .9), (31.5, 74, 1.6), (32, 65, 1.4), (32.5, 43, .8), (33, 52, 1.2, L), (33.5, 42, 2.2),
       (34, "street:20", 5.4, {"flash": .5}), (35, "street:9", 6.4), (36, "hwy:9", 5.2), (37, "hwy:2", 10.5), (37.5, "hwy:13", 12), (38, "ram:9", 8.6, {"slow": 2, "loud": 1.6}), (39, "ram:3", 5.0, {"slow": 2, "loud": 1.4}), (40, "chase:9", 13), (41, "hwy:13", 14.5),
       (42, "show:24", dance(42), {"punch": 1, "loud": .5, "flash": .5}), (43, "show:21", dance(43), {"punch": 1, "loud": .5}), (44, "show:23", dance(44), {"punch": 1, "loud": .5}), (45, "show:21", dance(45), {"punch": 1, "loud": .7}), (46, "show:24", dance(46), {"punch": 1, "loud": .5}), (48, "show:21", dance(48), {"punch": 1, "loud": .7}), (49, "show:24", dance(49), {"punch": 1, "loud": .7}),
       (50, "net", .2, {"build": 1, "flash": .5}), (52, "net", 3.7), (54, "net", 7.4),
       (56, 101, 1.2, {"flash": .3, "loud": .4}), (57, 62, .9), (58, 38, .2), (58.5, 36, .2), (59, "hall:12", 6), (60, 74, 1.4), (61, "show:24", 13.0), (62, 97, .9, {"flash": .5, "zoom": 1.35, "to": 1.42, "cx": 8, "cy": 14}), (63, 98, .15), (64.125, 99, .3, L), (65.25, 100, .02, {"loud": 1.6, "zoom": 1.7, "to": 1.0}), (66.125, "black", 0, F),
       (66.5, 48, .5, {"flash": 1, "loud": 0, "zoom": 1.0, "to": 1.10}), (76, "black", 0, F), (76.25, "fowl:2", 7.4, {"flash": .4, "loud": 1.6})]
SAY = [(.15, 1.45, "FIRST, YOU WOKE THE CITY UP.", "mid"), (1.55, 2.95, "THEN IT CAME AFTER YOU.", "mid"), (3.05, 3.95, "TONIGHT, IT IS YOURS.", "big"),
       (4.4, 5.9, "EVERY LEGEND STARTS STOCK", "mid")] + [(8 + k / 4, 8.25 + k / 4, s, "part") for k, s in enumerate(PARTS)] + [
       (18.35, 19.9, "THIRTY VEHICLES. ONE TAKE.", "mid")] + [(20.04 + k, 20.96 + k, s, "place") for k, s in enumerate(["THE CITY|WHERE IT ALL STARTS", "THE HILLSIDE|HAIRPINS IN THE DARK", "THE HIGHWAY|FLAT OUT, AROUND THE WHOLE MAP", "THE AIRPORT|RACE THE PLANES", "THE RACEWAY|IT CHANGES SHAPE", "THE CONTAINER YARD|MIND THE STEEL", "THE RALLY PARK|LEAVE THE ROAD", "THE RUST BOWL|EIGHT GO IN"])] + [
       (28.05, 28.95, "DRIFT", "low"), (29.05, 29.95, "RACE", "low"), (30.05, 30.95, "WRECK", "low"), (32.05, 33.9, "OWN THE NIGHT", "low"),
       (34.1, 35.9, "STREET RACES ARE ILLEGAL", "mid"), (36.1, 37.9, "THEY HEARD YOU START", "mid"), (40.1, 41.9, "WIN IT. THEN LOSE THEM.", "mid"),
       (42.5, 43.9, "SHOW OFF", "low"), (52.1, 53.9, "BRING THREE FRIENDS", "big"), (54.1, 55.9, "FOUR CONSOLES. ONE CITY.", "big"), (76.85, 77.9, "YES, THAT IS IN THE GAME", "mid")]
NUMBERS = [(56, "8", "CHAPTERS"), (57, "352", "RACES"), (58, "30", "VEHICLES"), (59, "24", "CUPS"), (60, "280", "TIME TRIALS"), (61, "70", "ACHIEVEMENTS")]
NOTES = [(8, 20, "ONE UNBROKEN RECORDING OF THE GAME")]
LINKED = "FOUR EMULATED|CONSOLES, LINKED|BY NETCART.||NETCART HARDWARE|IS IN DEVELOPMENT".split("|")
SMALL = ["EVERY SCENE WAS RECORDED FROM THE GAME ITSELF, IN NETCART DESKTOP'S HD PICTURE", "NINTENDO 64 WITH EXPANSION PAK, OR PC WITH NETCART DESKTOP.  A FAN MADE GAME, NOT A NINTENDO PRODUCT"]
LOGO = None
def over(self, img, k, i, f):
    global LOGO
    b = f / FB; W, H = self.W, self.H; d = ImageDraw.Draw(img, "RGBA")
    if 11 <= b < 18.25:             # the counter, and whose turn it is
        j = int((b - 11) * 4 + 1e-6); q = (f - 11 * FB) % 12; n = GARAGE[j]; self.band(img, 800, 270, 1, 200); p = self.fitting(n, 88); self.put(img, p, 96 + p.width / 2 - 50, 950, 1, 1 + .10 * max(0, 1 - q / 4)); d = ImageDraw.Draw(img, "RGBA")
        self.text(d, W - 230, 978, "%d" % (j + 2), self.font(HEAD, 150), GOLD + (255,), "rs"); self.text(d, W - 214, 978, "/30", self.font(HEAD, 72), (230, 230, 245, 255))
    for a, n, what in NUMBERS:
        if a <= b < a + 1:
            q = (b - a) * BAR; al = min(1, .3 + q / .1) * ease((a + 1 - b) * BAR / .1); v = int(int(n) * ease(q / .55)) if int(n) > 30 else int(n); self.band(img, 180, 720, al, 150)
            self.put(img, self.headline(str(v), 380, GOLD), W // 2, 500, al, 1 + .22 * (1 - ease(q / .16)) + .02 * q); self.put(img, self.headline(what, 110), W // 2, 760, al)
    for a, e, s in NOTES:
        if a <= b < e: self.text(ImageDraw.Draw(img, "RGBA"), W - 40, 50, s, self.font(PIXEL, 21), (225, 225, 245, int(190 * ease((b - a) * 3) * ease((e - b) * 4))), "rs", 0, 2)
    if 50 <= b < 56: d = ImageDraw.Draw(img, "RGBA"); [self.text(d, 120, 900 + 26 * n, s, self.font(PIXEL, 17), (225, 225, 245, 200), "ms", 0, 2) for n, s in enumerate(LINKED)]
    if 66.5 <= b < 76:
        q = (b - 66.5) * BAR; img.paste(Image.new("RGB", img.size, (6, 3, 18)), (0, 0), Image.new("L", img.size, int(110 * ease(q / .6))))
        LOGO = LOGO or Image.open(DIR_() + "/logo.png").convert("RGBA"); w = 1180; p = LOGO.resize((w, w * LOGO.height // LOGO.width), Image.LANCZOS); hit = f - 3192; self.put(img, p, W // 2, 350, 1, 1 + .30 * (1 - ease(q / .18)) + .004 * q)
        if q > 1.6: self.put(img, self.headline("THE CITY IS YOURS.", 84), W // 2, 680, ease((q - 1.6) / .15), 1 + .2 * (1 - ease((q - 1.6) / .15)))
        if q > 3.2: self.put(img, self.headline("VERSION 1.0  OUT NOW", 104, GOLD), W // 2, 800, ease((q - 3.2) / .15), 1 + .2 * (1 - ease((q - 3.2) / .15)))
        if q > 4.8: self.text(ImageDraw.Draw(img, "RGBA"), W // 2, 918, "FREE AT XENOCIDE21.ITCH.IO/STREET-RACER-64", self.font(PIXEL, 44), (255, 255, 255, int(255 * ease((q - 4.8) / .3))), "ms", 1)
        if q > 6: [self.text(ImageDraw.Draw(img, "RGBA"), W // 2, 988 + 34 * n, s, self.font(PIXEL, 20), (205, 205, 228, int(230 * ease((q - 6) / .5))), "ms", 0, 2) for n, s in enumerate(SMALL)]
        if b > 75.4: img = Image.blend(img, Image.new("RGB", img.size), ease((b - 75.4) / .6))
    return img
def DIR_(): return film.DIR
if __name__ == "__main__":
    a = sys.argv; film_ = Film("finale", 1920, 1080, 78, CUT, SAY, a[1] + "/score.wav", over=over, duck=((0, 3.9, 4, 7.9, 8, 26.9, 27, 28, 38, 38.1, 40, 40.1), (.95, .95, .70, .70, .97, .97, .88, .92, .88, .75, .75, .95)))
    if "--sheet" in a: film_.sheet(a[a.index("--sheet") + 1])
    elif "--still" in a: film_.one(int(float(a[a.index("--still") + 1]) * FB)).save(a[a.index("--still") + 2])
    else: film_.render(a[2] if len(a) > 2 and a[2][0] != "-" else a[1] + "/finale.mp4", tuple(float(v) for v in a[a.index("--only") + 1:][:2]) if "--only" in a else None)
