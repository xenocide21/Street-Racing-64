#!/usr/bin/env python3
"""The seven shorts for the days after version 1.0: 1080x1920, 30 pictures a second, 16 to 26 s each.
python3 shorts.py FOLDER                all of them, into FOLDER/shorts
python3 shorts.py FOLDER NAME ...       those | --sheet  small pictures instead"""
import sys
import film
from film import *
import finale
W, H = 1080, 1920
def end(b, n, hook):
    """what each of them ends with: the logo and where to get it, over the last picture; b its bar"""
    return {"at": b, "hook": hook, "n": n}
def over_of(card, more=None):
    logo = {}
    def over(self, img, k, i, f):
        b = f / FB
        if more: img = more(self, img, k, i, f, b) or img
        if b >= card["at"]:
            q = (b - card["at"]) * BAR; img = Image.blend(img, img.resize((54, 96), Image.BILINEAR).filter(ImageFilter.GaussianBlur(2)).resize((W, H), Image.BICUBIC).point(lambda v: int(v * .62)), ease(q / .25))
            if "p" not in logo: p = Image.open(film.DIR + "/logo.png").convert("RGBA"); logo["p"] = p.resize((960, 960 * p.height // p.width), Image.LANCZOS)
            self.put(img, logo["p"], W // 2, 640, 1, 1 + .3 * (1 - ease(q / .16)) + .01 * q)
            if q > .4: self.put(img, self.fitting(card["hook"], 84), W // 2, 900, ease((q - .4) / .12), 1 + .15 * (1 - ease((q - .4) / .12)))
            if q > .8: self.put(img, self.fitting("VERSION 1.0 OUT NOW", 96, GOLD), W // 2, 1040, ease((q - .8) / .12), 1 + .15 * (1 - ease((q - .8) / .12)))
            if q > 1.2: d = ImageDraw.Draw(img, "RGBA"); a = int(255 * ease((q - 1.2) / .2)); self.text(d, W // 2, 1170, "XENOCIDE21.ITCH.IO", self.font(PIXEL, 52), (255, 255, 255, a), "ms", 1); self.text(d, W // 2, 1236, "/STREET-RACER-64", self.font(PIXEL, 52), (255, 255, 255, a), "ms", 1)
            if q > 1.2: self.text(d, W // 2, 1330, "A FAN MADE GAME FOR THE NINTENDO 64", self.font(PIXEL, 28), (205, 205, 228, a), "ms", 1)
        return img
    return over
def small(self, img, y, s, size=30, a=1.0): self.text(ImageDraw.Draw(img, "RGBA"), W // 2, y, s, self.font(PIXEL, size), (230, 230, 245, int(235 * a)), "ms", 1)

def thirty(self, img, k, i, f, b):
    if 3 <= b < 10.25:
        j = int((b - 3) * 4 + 1e-6); q = (f - 3 * FB) % 12; maker, _, model = finale.GARAGE[j].partition(" "); self.band(img, 1130, 420, 1, 190); self.put(img, self.fitting(model, 118), W // 2, 1370, 1, 1 + .12 * max(0, 1 - q / 4)); small(self, img, 1260, maker, 40)
        self.put(img, self.headline("%d/30" % (j + 2), 150, GOLD), W // 2, 480, 1, 1 + .08 * max(0, 1 - q / 4))
ENGINES = ["V-TWIN", "INLINE FOUR", "FLAT FOUR", "ROTARY", "STRAIGHT SIX", "DIESEL", "V8", "V10", "V12"]; E0, EB = 1, 1.125
def engines(self, img, k, i, f, b):
    if E0 <= b < E0 + 9 * EB: j = int((b - E0) / EB + 1e-6); q = ((b - E0) / EB - j) * EB * BAR; self.put(img, self.headline(str(j + 1), 300, GOLD), W // 2, 360, 1, 1 + .2 * (1 - ease(q / .14))); self.put(img, self.fitting(ENGINES[j], 120), W // 2, 1540, 1, 1 + .15 * (1 - ease(q / .14)))
def wipe(self, got, u, i):
    """the same moment twice: as the console draws it, and in HD; the line between them moves"""
    a, b = (self.full(g) for g in got); t = i / 30; x = int(W * (0 if t < 2.4 else ease((t - 2.4) / 1.2) if t < 4.4 else 1 - ease((t - 4.4) / 1.0) * .5 + .32 * math.sin((t - 5.4) * 1.4) if t >= 5.4 else 1 - ease((t - 4.4) / 1.0) * .5))
    img = a.copy(); img.paste(b.crop((0, 0, x, H)), (0, 0)); d = ImageDraw.Draw(img, "RGBA")
    if 0 < x < W: d.rectangle([x - 4, 0, x + 4, H], fill=(255, 255, 255, 255))
    y = 1420
    if x > 420: self.text(d, max(20, x - 410), y, "HD PICTURE", self.font(PIXEL, 46), GOLD + (255,), "ls")
    if x < W - 420: self.text(d, min(W - 20, x + 430) if x > 0 else W - 40, y, "ORIGINAL N64", self.font(PIXEL, 46), WHITE + (255,), "rs")
    return img
def places(self, img, k, i, f, b):
    if 1 <= b < 10: j = int(b - 1); self.put(img, self.headline("%d" % (j + 1), 190, GOLD), W // 2, 400, 1, 1 + .12 * (1 - ease((b - 1 - j) * 6)))
D = 58 / 30
P = {"punch": 1, "loud": .7}; T = {"fit": 960, "top": 480, "zoom": 1.0}
def films(d):
    s = d + "/score.wav"; two = lambda other, **k: {"two": other, "zoom": 1.0, **k}
    return {
    "1-thirty-cars": Film("s1", W, H, 14, [(0, "morph0:26", 151 / 30, {"loud": .6, "to": 1.0}), (12, "morph0:26", 151 / 30 + 12 * BAR - .1, {"loud": 0, "flash": .6})], [(0, 1.5, "30 CARS|*ONE TAKE", "hook")] + [(k / 4, k / 4 + .25, t, "part") for k, t in enumerate(finale.PARTS)] + [(10.3, 11.9, "WHICH ONE IS YOURS?", "line")], (s, [(0, 8, 12), (12, 66.5, 2)]), over=over_of(end(12, 1, "PICK YOURS."), thirty), fade=(0, .4)),
    "2-now-get-home": Film("s2", W, H, 14, [(0, "hwy:2", 7, two("hwy:9", loud=.9)), (3, "chase:9", 11.2, two("chase:1", loud=.9)), (6, "ram:3", 3.2, two("ram:9", loud=1.1)), (9, "hwy:13", 12, two("hwy:9", loud=.9)), (12, "hwy:13", 17, {"loud": 0, "flash": .6})], [(0, 1.6, "YOU WON THE RACE.", "duo"), (1.7, 2.95, "*NOW GET HOME.", "duo"), (3.1, 5.9, "THEY HEARD YOU START", "duo"), (6.1, 8.9, "THEY DO NOT BRAKE", "duo"), (9.1, 11.9, "*COULD YOU LOSE THEM?", "duo")], (s, [(0, 34, 12), (12, 66.5, 2)]), over=over_of(end(12, 2, "OUTRUN THEM ALL.")), fade=(0, .4)),
    "3-low-society": Film("s3", W, H, 12, [(0, "show:29", D, P), (2, "show:30", D + 2 * BAR, P), (4, "show:29", D + 4 * BAR, P), (6, "show:30", D + 6 * BAR, P), (7, "show:29", D + 7 * BAR, P), (8, "show:29", D, P), (10, "show:30", D + 7 * BAR, {"loud": 0, "flash": .6})], [(0, 1.9, "AN N64 GAME|*WITH HYDRAULICS", "hook"), (4.05, 5.9, "OPEN IT ALL UP", "line"), (6.05, 7.9, "*MAKE IT HOP", "line")], (s, [(0, 42, 8), (8, 42, 2), (10, 66.5, 2)]), over=over_of(end(10, 3, "MAKE IT DANCE.")), fade=(0, .4)),
    "4-nine-engines": Film("s4", W, H, 13.5, [(0, 85, 1.0, {"loud": 1.3})] + [(E0 + k * EB, 76 + k, .9, {**T, "loud": 1.5, "flash": .3}) for k in range(9)] + [(E0 + 9 * EB, 84, 1.6, {"loud": 0, "flash": .6})], [(0, .96, "WHICH ENGINE|*SOUNDS BEST?", "hook")], (s, [(E0 + 9 * EB, 66.5, 2.375)]), over=over_of(end(E0 + 9 * EB, 4, "TELL ME YOUR NUMBER."), engines), fade=(0, .4)),
    "5-rust-bowl": Film("s5", W, H, 14, [(0, "derby:6", 5.6, {"loud": 1.3}), (2, "derby:1", 5.6 + 2 * BAR, {"loud": 1.4}), (4, "derby:6", 5.6 + 2 * BAR, {"loud": 1.4, "slow": 2}), (6, "derby:28", 7, {"loud": 1.4}), (8, "derby:6", 10, {"loud": 1.4}), (10, "derby:1", 10, {"loud": 1.4, "slow": 2}), (12, "derby:6", 12.5, {"loud": 0, "flash": .6})], [(0, 1.9, "8 CARS GO IN", "hook"), (2.05, 3.95, "*1 DRIVES OUT", "hook"), (6.05, 7.95, "EVERY DENT STAYS", "line"), (10.05, 11.95, "WELCOME TO|*THE RUST BOWL", "hook")], (s, [(0, 22, 12), (12, 66.5, 2)]), over=over_of(end(12, 5, "BRING SOMETHING HEAVY.")), fade=(0, .4)),
    "6-original-vs-hd": Film("s6", W, H, 13, [(0, "hdcompare", 5, {"of": "chase:28", "draw": wipe, "loud": .8}), (6, "hdcompare", 11, {"of": "chase:28", "draw": wipe, "loud": .8}), (11, "chase:28", 12, {"loud": 0, "flash": .6})], [(0, 1.4, "THIS IS AN|*N64 GAME", "hook"), (1.6, 3.9, "SAME GAME.|*4X THE PICTURE.", "hook"), (6.1, 8.4, "ONE CARTRIDGE.|*28 MEGABYTES.", "hook"), (8.6, 10.9, "WHICH DO YOU PLAY?", "hook")], (s, [(0, 28, 6), (6, 34, 5), (11, 66.5, 2)]), over=over_of(end(11, 6, "PLAY IT YOUR WAY.")), fade=(0, .4)),
    "7-the-secret": Film("s7", W, H, 11, [(0, "fowl:28", 3, {"loud": .9}), (3, "fowl:27", 5, {"loud": .9}), (6, "fowl:28", 9, {"loud": .9}), (9, "fowl:27", 12, {"loud": 0, "flash": .6})], [(0, 1.45, "WE HID SOMETHING|*IN OUR N64 GAME", "hook"), (3.05, 4.9, "THESE USED TO|*BE CARS", "hook"), (6.05, 8.9, "CAN YOU FIND|*HOW TO DO THIS?", "hook")], (s, [(0, 42, 9), (9, 66.5, 2)]), over=over_of(end(9, 7, "FIND THE ROOSTERS.")), fade=(0, .4)),
    }
if __name__ == "__main__":
    film.DIR = finale.film.DIR = sys.argv[1]; pick = [a for a in sys.argv[2:] if a[0] != "-"]; os.makedirs(film.DIR + "/shorts", exist_ok=True)
    for n, x in films(film.DIR).items():
        if pick and not any(n.startswith(p) for p in pick): continue
        if "--sheet" in sys.argv: x.sheet(film.DIR + "/sheet-" + n + ".jpg", [int(x.NF * (q + .5) / 16) for q in range(16)])
        else: x.render(film.DIR + "/shorts/" + n + ".mp4")
