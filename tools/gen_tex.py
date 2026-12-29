#!/usr/bin/env python3
"""Draws every texture in Street Racer 64 (numpy + Pillow). Writes assets/gfx/*.png.
The file name's last part is the N64 texture format the Makefile converts it to."""
import os, glob
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.environ.get("GFX_OUT") or os.path.join(ROOT, "assets", "gfx")
FONT = os.path.join(ROOT, "assets", "fonts", "SairaStencilOne-Regular.ttf")
rng = np.random.default_rng(64)
for f in glob.glob(OUT + "/*.png"): os.remove(f)


def save(name, im): im.save(os.path.join(OUT, name + ".png"))

def quant(im, n, transparent=False):
    """RGBA image reduced to n colours; with transparent, alpha becomes 1 bit and one entry is clear."""
    rgb = im.convert("RGB")
    if transparent:
        a = np.array(im.convert("RGBA"))[..., 3] > 110
        q = np.array(rgb.quantize(n - 1, method=Image.Quantize.MEDIANCUT, dither=0).convert("RGB"))
        out = np.zeros(q.shape[:2] + (4,), np.uint8)
        out[..., :3] = q; out[..., 3] = 255; out[~a] = 0
        return Image.fromarray(out, "RGBA")
    return rgb.quantize(n, method=Image.Quantize.MEDIANCUT, dither=0).convert("RGB")

def tnoise(w, h, cells, seed=0):
    """smooth noise that tiles, 0..1"""
    r = np.random.default_rng(seed)
    g = r.random((cells, cells))
    y = np.arange(h) * cells / h; x = np.arange(w) * cells / w
    yi, xi = y.astype(int), x.astype(int); fy = (y - yi)[:, None]; fx = (x - xi)[None]
    fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
    G = lambda a, b: g[np.ix_(a % cells, b % cells)]
    return (G(yi, xi) * (1 - fy) + G(yi + 1, xi) * fy) * (1 - fx) + (G(yi, xi + 1) * (1 - fy) + G(yi + 1, xi + 1) * fy) * fx

def ia(i, a): return Image.fromarray(np.dstack([np.clip(i, 0, 255), np.clip(a, 0, 255)]).astype(np.uint8), "LA")


# ---------------------------------------------------------------- roads
# IA8: intensity is the asphalt, alpha is how much of it covers the reflection
# drawn underneath: low alpha is standing water.
def asphalt(w, h, seed):
    grain = rng.normal(0, 13, (h, w))
    i = 118 + 34 * (tnoise(w, h, 4, seed) - .5) + grain
    wet = tnoise(w, h, 4, seed + 7) * .65 + tnoise(w, h, 8, seed + 9) * .35
    a = 95 + 150 * np.clip((wet - .28) * 1.9, 0, 1)
    return i, a

def road(name, lines, seed):
    w, h = 64, 32
    i, a = asphalt(w, h, seed)
    # worn, wetter wheel tracks
    for x0, x1, kind in lines:
        v = slice(0, h) if kind != "dash" else slice(0, h // 2)
        i[v, x0:x1] = 235 + rng.normal(0, 10, i[v, x0:x1].shape); a[v, x0:x1] = 235
    save(name + ".ia8", ia(i, a))

road("road4", [(1, 3, "solid"), (30, 32, "dash"), (59, 61, "solid")], 3)   # half of a 22 m avenue
road("road2", [(0, 1, "dash"), (45, 47, "solid")], 5)                      # half of a 15 m street
i, a = asphalt(32, 32, 11); save("asph.ia8", ia(i, a))
i, a = asphalt(32, 32, 12); i[:, 4:20] = 225 + rng.normal(0, 12, (32, 16)); a[:, 4:20] = 225; save("xwalk.ia8", ia(i, a))
# parking bays, 32 px = one 2.7 m bay
i, a = asphalt(32, 32, 14); i[:, 0:2] = 235; a[:, 0:2] = 235; save("bays.ia8", ia(i, a))

g = 150 + 30 * (tnoise(32, 32, 4, 21) - .5) + rng.normal(0, 8, (32, 32))
g[::16] = 95; g[:, ::16] = 95; g[1::16] += 18
save("walk.i8", Image.fromarray(np.clip(g, 0, 255).astype(np.uint8), "L"))
g = 150 + 70 * (tnoise(32, 32, 8, 22) - .5) + rng.normal(0, 16, (32, 32))
save("grass.i8", Image.fromarray(np.clip(g, 0, 255).astype(np.uint8), "L"))


# ---------------------------------------------------------------- facades (64x64 = 16 x 16 m, 4 floors)
WARM = [(255, 214, 140), (255, 190, 104), (248, 232, 190)]
COOL = [(170, 214, 255), (206, 232, 255), (140, 190, 240)]
S = 4
def facade(name, base, win, cols, lit, dark, colours, rows=4, frame=None, ledge=None, seed=1):
    r = np.random.default_rng(seed)
    im = Image.new("RGB", (64 * S, 64 * S), base); d = ImageDraw.Draw(im)
    cw, ch = 64 * S / cols, 64 * S / rows
    for y in range(rows):
        if ledge: d.rectangle([0, y * ch + ch - 2 * S, 64 * S, y * ch + ch - 1], fill=ledge)
        rowlit = r.random() < .35
        for x in range(cols):
            x0, y0 = x * cw + cw * win[0], y * ch + ch * win[1]
            x1, y1 = x * cw + cw * win[2], y * ch + ch * win[3]
            on = r.random() < (min(1, lit * 1.8) if rowlit else lit)
            c = colours[r.integers(len(colours))] if on else dark
            if on:
                k = .62 + .38 * r.random(); c = tuple(int(v * k) for v in c)
            if frame: d.rectangle([x0 - S, y0 - S, x1 + S, y1 + S], fill=frame)
            d.rectangle([x0, y0, x1, y1], fill=c)
            if on and r.random() < .5:   # blinds, or someone home
                d.rectangle([x0, y0, x1, y0 + (y1 - y0) * r.uniform(.2, .6)], fill=tuple(int(v * .62) for v in c))
    save(name + ".ci4", quant(im.resize((64, 64), Image.BOX), 16))

facade("office", (52, 56, 72), (.10, .2, .90, .8), 6, .42, (24, 30, 46), COOL + WARM[2:], ledge=(74, 80, 98), seed=4)
facade("glass", (20, 34, 56), (.06, .06, .94, .94), 8, .24, (34, 58, 88), COOL + [(120, 240, 230)], rows=8, seed=8)
facade("apt", (84, 66, 62), (.26, .24, .74, .76), 4, .46, (30, 28, 38), WARM, frame=(112, 94, 86), ledge=(100, 80, 74), seed=15)
facade("brick", (92, 48, 40), (.28, .22, .72, .78), 5, .34, (26, 24, 34), WARM + COOL[:1], frame=(128, 100, 84), seed=23)
facade("conc", (70, 70, 76), (.05, .36, .95, .6), 2, .22, (30, 34, 42), WARM[2:] + COOL[:1], ledge=(56, 56, 62), seed=31)


# ---------------------------------------------------------------- shop fronts (CI8 64x32 = 16 x 4.5 m)
def text(d, box, s, fill, size):
    f = ImageFont.truetype(FONT, size)
    while size > 6:
        f = ImageFont.truetype(FONT, size); b = d.textbbox((0, 0), s, font=f)
        if b[2] - b[0] <= box[2] - box[0] and b[3] - b[1] <= box[3] - box[1]: break
        size -= 1
    d.text(((box[0] + box[2] - b[0] - b[2]) / 2, (box[1] + box[3] - b[1] - b[3]) / 2), s, font=f, fill=fill)

def shops(name, fronts, seed):
    r = np.random.default_rng(seed); K = 8
    im = Image.new("RGB", (64 * K, 32 * K), (38, 36, 44)); d = ImageDraw.Draw(im)
    w = 64 * K // len(fronts)
    for n, (label, sign, ink, glow, kind) in enumerate(fronts):
        x = n * w
        d.rectangle([x + 4, 10 * K, x + w - 5, 30 * K], fill=glow)
        if kind == "shutter":
            for y in range(10 * K, 30 * K, K * 2): d.rectangle([x + 4, y, x + w - 5, y + K], fill=tuple(int(v * .7) for v in glow))
        else:
            for _ in range(16):     # things in the window
                sx = x + r.integers(8, w - 24); sy = r.integers(16, 26) * K; q = r.uniform(.25, .8)
                d.rectangle([sx, sy, sx + r.integers(8, 28), 29 * K], fill=tuple(int(v * q) for v in glow))
            d.rectangle([x + w // 2 - 3, 10 * K, x + w // 2 + 3, 30 * K], fill=(40, 40, 50))
            d.rectangle([x + 4, 10 * K, x + w - 5, 12 * K], fill=tuple(min(255, int(v * 1.25)) for v in glow))
        d.rectangle([x + 2, K, x + w - 3, 9 * K], fill=sign); text(d, (x + 10, K, x + w - 10, 9 * K), label, ink, 72)
    d.rectangle([0, 30 * K, 64 * K, 32 * K], fill=(30, 30, 36))
    save(name + ".ci8", im.resize((64, 32), Image.LANCZOS).quantize(200, dither=0).convert("RGB"))

shops("shopa", [("RAMEN", (200, 30, 34), (255, 240, 200), (255, 196, 110), ""), ("24H", (24, 120, 220), (255, 255, 255), (214, 240, 255), "")], 1)
shops("shopb", [("TUNE", (250, 150, 20), (30, 16, 10), (180, 190, 210), "shutter"), ("BAR", (150, 20, 150), (255, 190, 255), (255, 110, 190), "")], 2)
shops("shopc", [("CAFE", (20, 110, 80), (230, 255, 230), (255, 214, 150), ""), ("ARCADE", (70, 30, 200), (120, 255, 250), (120, 150, 255), "")], 3)

K = 12; im = Image.new("RGB", (64 * K, 32 * K), (30, 32, 42)); d = ImageDraw.Draw(im)      # the performance shop: one bay of 16 x 8 m
d.rectangle([0, 0, 64 * K, 10 * K], fill=(200, 22, 26)); d.rectangle([0, 9 * K, 64 * K, 10 * K], fill=(255, 220, 200)); d.rectangle([0, 0, 64 * K, K // 2], fill=(255, 120, 90)); text(d, (2 * K, K, 62 * K, 8 * K + 6), "REDLINE", (255, 246, 230), 110)
d.rectangle([4 * K, 13 * K, 60 * K, 31 * K], fill=(196, 208, 224)); d.rectangle([4 * K, 13 * K, 60 * K, 15 * K], fill=(250, 252, 255)); d.rectangle([4 * K, 26 * K, 60 * K, 31 * K], fill=(120, 130, 150))
d.rectangle([7 * K, 18 * K, 17 * K, 27 * K], fill=(210, 40, 36)); [d.line([7 * K, y * K, 17 * K, y * K], fill=(90, 14, 14), width=5) for y in (20, 22, 24)]        # tool chest
d.rounded_rectangle([24 * K, 21 * K, 46 * K, 25 * K], 20, fill=(36, 50, 84)); d.polygon([(28 * K, 21 * K), (31 * K, 18 * K), (39 * K, 18 * K), (43 * K, 21 * K)], fill=(52, 70, 110))              # a car on a lift
for x in (28, 42): d.ellipse([(x - 2) * K, 23 * K, (x + 2) * K, 27 * K], fill=(16, 16, 20))
d.rectangle([34 * K, 25 * K, 36 * K, 31 * K], fill=(250, 190, 30)); d.rectangle([25 * K, 26 * K, 45 * K, 27 * K], fill=(250, 190, 30))
for y in range(3): d.ellipse([51 * K, (17 + y * 4) * K, 56 * K, (21 + y * 4) * K], fill=(28, 28, 34)); d.ellipse([52.6 * K, (18.5 + y * 4) * K, 54.4 * K, (19.5 + y * 4) * K], fill=(150, 150, 160))
save("garage.ci8", im.resize((64, 32), Image.LANCZOS).quantize(200, dither=0).convert("RGB"))

# the other shops: the same 16 x 8 m bay in their own colours, each with something of its trade inside
def shopfront(name, sign, bg, ink, edge, room, thing):
    K = 12; im = Image.new("RGB", (64 * K, 32 * K), (30, 32, 42)); d = ImageDraw.Draw(im); B = lambda a, b, c, e: [a * K, b * K, c * K, e * K]
    d.rectangle(B(0, 0, 64, 10), fill=bg); d.rectangle(B(0, 9, 64, 10), fill=edge); d.rectangle(B(0, 0, 64, .5), fill=edge); text(d, (2 * K, K, 62 * K, 8 * K + 6), sign, ink, 110)
    d.rectangle(B(4, 13, 60, 31), fill=room); d.rectangle(B(4, 13, 60, 15), fill=(250, 252, 255)); d.rectangle(B(4, 27, 60, 31), fill=tuple(int(v * .6) for v in room))
    def car(x, y, c): d.rounded_rectangle(B(x, y + 3, x + 22, y + 7), 20, fill=c); d.polygon([(q * K, r * K) for q, r in ((x + 4, y + 3), (x + 7, y), (x + 15, y), (x + 19, y + 3))], fill=tuple(int(v * .7) for v in c)); [d.ellipse(B(w - 2, y + 5, w + 2, y + 9), fill=(16, 16, 20)) for w in (x + 4, x + 18)]
    thing(d, B, car); save(name + ".ci8", im.resize((64, 32), Image.LANCZOS).quantize(200, dither=0).convert("RGB"))
def t_dealer(d, B, car): car(6, 20, (250, 190, 30)); car(35, 20, (40, 130, 240)); d.line(B(32, 15, 32, 31), fill=(40, 50, 60), width=10)
def t_body(d, B, car):
    car(8, 20, (150, 154, 164)); d.rectangle(B(36, 19, 57, 20.5), fill=(230, 60, 160)); d.rectangle(B(39, 20.5, 40.5, 24), fill=(60, 60, 70)); d.rectangle(B(52, 20.5, 53.5, 24), fill=(60, 60, 70)); d.pieslice(B(36, 22, 46, 34), 180, 360, fill=(230, 60, 160)); d.pieslice(B(38.5, 25, 43.5, 31), 180, 360, fill=(180, 184, 196))
def t_paint(d, B, car):
    for k, c in enumerate(((240, 50, 50), (250, 150, 30), (250, 230, 50), (60, 210, 90), (50, 140, 250), (170, 70, 240))): d.rectangle(B(6 + k * 4, 17, 9 + k * 4, 26), fill=c); d.rectangle(B(6.6 + k * 4, 16, 8.4 + k * 4, 17), fill=(90, 90, 100))
    car(34, 19, (40, 220, 180))
def t_audio(d, B, car):
    for x in (6, 45):
        d.rectangle(B(x, 16, x + 12, 30), fill=(22, 22, 30))
        for y, q in ((17, 4), (22, 7)): d.ellipse(B(x + 6 - q / 2, y, x + 6 + q / 2, y + q), fill=(90, 90, 110), outline=(70, 240, 255), width=9)
    car(21, 20, (110, 50, 220))
shopfront("dealer", "MOTOR ROW", (16, 70, 170), (240, 248, 255), (120, 200, 255), (206, 214, 226), t_dealer)
shopfront("body", "WIDEBODY", (150, 16, 100), (255, 235, 250), (255, 120, 210), (186, 176, 196), t_body)
shopfront("chroma", "CHROMA", (12, 110, 90), (230, 255, 240), (110, 255, 190), (220, 226, 222), t_paint)
def t_tuner(d, B, car):
    d.rectangle(B(6, 16, 24, 28), fill=(16, 22, 34)); d.line([(8 * 12 + t * 14 * 12, (26 - 8 * np.sin(t * 2.2)) * 12) for t in np.linspace(0, 1, 20)], fill=(80, 230, 255), width=10); d.line([(8 * 12 + t * 14 * 12, (26 - 7 * t ** 1.5) * 12) for t in np.linspace(0, 1, 20)], fill=(255, 190, 50), width=10)      # a dyno's screen
    d.rectangle(B(29, 28, 58, 30), fill=(60, 64, 76)); d.rectangle(B(29, 28, 58, 28.5), fill=(250, 190, 30)); car(33, 19, (240, 90, 30))
shopfront("tuner", "DIALED IN", (214, 120, 12), (30, 18, 6), (255, 220, 140), (190, 196, 206), t_tuner)
def t_home(d, B, car): car(5, 20, (220, 60, 40)); car(36, 20, (60, 170, 110)); d.rectangle(B(29, 17, 34, 30), fill=(190, 36, 32)); [d.line(B(29, y, 34, y), fill=(80, 14, 12), width=6) for y in (20, 23, 26)]
shopfront("home", "GARAGE", (34, 36, 46), (255, 226, 150), (255, 206, 90), (226, 214, 190), t_home)
def t_bowl(d, B, car):
    d.rectangle(B(4, 13, 60, 31), fill=(40, 26, 26)); d.pieslice(B(10, 12, 54, 52), 180, 360, fill=(255, 150, 60)); d.pieslice(B(14, 16, 50, 48), 180, 360, fill=(255, 214, 130)); d.rectangle(B(4, 28, 60, 31), fill=(96, 62, 44))        # the lit ring behind the gate,
    car(9, 20, (60, 40, 50)); car(33, 20, (70, 34, 30)); d.polygon([(q * 12, r * 12) for q, r in ((28, 25), (30, 19), (32, 23), (35, 17), (35, 23), (38, 22), (34, 27))], fill=(255, 250, 210))       # and two cars that have just met
    for x in (4, 58): [d.rectangle(B(x, y, x + 2, y + 3), fill=(250, 190, 30) if y % 2 else (24, 22, 26)) for y in range(13, 31, 3)]
shopfront("rustbowl", "RUST BOWL", (112, 36, 14), (255, 226, 150), (255, 140, 40), (40, 26, 26), t_bowl)
def t_rally(d, B, car):
    d.rectangle(B(4, 13, 60, 31), fill=(44, 62, 58)); [d.polygon([(q * 12, r * 12) for q, r in ((x, 27), (x + 5, y), (x + 10, 27))], fill=(26, 78, 54)) for x, y in ((3, 16), (11, 14), (40, 15), (50, 17))]
    d.polygon([(q * 12, r * 12) for q, r in ((4, 31), (4, 28), (22, 23), (36, 26), (60, 24), (60, 31))], fill=(176, 116, 70)); car(20, 15.5, (240, 120, 30)); [d.ellipse(B(x, y, x + w, y + w * .7), fill=(206, 154, 106)) for x, y, w in ((14, 21, 7), (9, 19, 8), (5, 21, 6))]       # one of them in the air, dust behind it
shopfront("rally", "MUDHOUND", (58, 34, 18), (255, 206, 110), (232, 112, 30), (44, 62, 58), t_rally)
def t_cup(d, B, car):
    d.rectangle(B(4, 13, 60, 31), fill=(120, 74, 24)); d.pieslice(B(12, 10, 52, 50), 180, 360, fill=(214, 150, 54)); d.pieslice(B(19, 15, 45, 41), 180, 360, fill=(255, 226, 150))        # a lit hall,
    G, H = (255, 196, 40), (255, 244, 190)          # and in it the cup
    for x in (23, 35): d.ellipse(B(x, 15, x + 6, 22), outline=(196, 130, 10), width=14)
    d.pieslice(B(25, 6, 39, 26), 0, 180, fill=(224, 150, 14)); d.rectangle(B(25, 14.5, 39, 16.5), fill=H); d.rectangle(B(27, 17, 29, 22), fill=H); d.rectangle(B(31, 25, 33, 28), fill=G); d.rectangle(B(28, 28, 36, 31), fill=(70, 40, 20)); d.rectangle(B(28, 28, 36, 28.8), fill=G)
    for x in (4, 56): d.rectangle(B(x, 13, x + 4, 31), fill=(236, 230, 214)); d.rectangle(B(x + 3, 13, x + 4, 31), fill=(170, 160, 150))
    for x in range(8, 56, 4): d.rectangle(B(x, 13, x + 2, 15), fill=(20, 20, 26)); d.rectangle(B(x + 2, 13, x + 4, 15), fill=(250, 250, 250))
shopfront("cuphall", "STREET CUP", (20, 24, 58), (255, 220, 110), (255, 206, 70), (120, 74, 24), t_cup)
shopfront("bassline", "BASSLINE", (60, 20, 140), (150, 255, 250), (170, 110, 255), (120, 104, 168), t_audio)

# ---------------------------------------------------------------- neon signs: 4 rows of 64x16
def neon(name, rows):
    K = 6; im = Image.new("RGB", (64 * K, 64 * K), (12, 8, 22)); 
    glow = Image.new("RGB", im.size, (12, 8, 22)); gd = ImageDraw.Draw(glow); d = ImageDraw.Draw(im)
    for n, (s, c) in enumerate(rows):
        b = (4 * K, (16 * n + 3) * K, 60 * K, (16 * n + 13) * K)
        gd.rounded_rectangle([K, (16 * n + 1) * K, 63 * K, (16 * n + 15) * K], 14, outline=c, width=8); text(gd, b, s, c, 90)
    im = np.maximum(np.array(glow.filter(ImageFilter.GaussianBlur(9))) * 1.1, np.array(glow))
    core = Image.new("L", glow.size, 0); cd = ImageDraw.Draw(core)
    for n, (s, c) in enumerate(rows): text(cd, (4 * K, (16 * n + 3) * K, 60 * K, (16 * n + 13) * K), s, 150, 90)
    im = np.clip(im + np.array(core)[..., None] * .55, 0, 255).astype(np.uint8)
    save(name + ".ci4", quant(Image.fromarray(im).resize((64, 64), Image.LANCZOS), 16))

neon("neona", [("HOTEL", (255, 40, 90)), ("KARAOKE", (40, 220, 255)), ("SUSHI", (255, 120, 20)), ("CLUB 64", (200, 60, 255))])
neon("neonb", [("NITRO", (60, 255, 120)), ("PACHI", (255, 220, 40)), ("LOTUS", (255, 80, 200)), ("DRIFT", (70, 120, 255))])

def board(name, bg0, bg1, big, small, ink):
    K = 8; y = np.linspace(0, 1, 32 * K)[:, None, None]
    im = Image.fromarray(np.broadcast_to(np.array(bg0) * (1 - y) + np.array(bg1) * y, (32 * K, 64 * K, 3)).astype(np.uint8)); d = ImageDraw.Draw(im)
    for k in range(5): d.polygon([(k * 130 - 60, 256), (k * 130, 256), (k * 130 + 120, 0), (k * 130 + 60, 0)], fill=tuple(int(v * .86) for v in bg1))
    text(d, (20, 16, 492, 160), big, ink, 150); text(d, (40, 176, 472, 236), small, (255, 255, 255), 60)
    save(name + ".ci8", im.resize((64, 32), Image.LANCZOS).quantize(200, dither=0).convert("RGB"))
board("boarda", (255, 60, 20), (120, 0, 60), "VOLT", "ENERGY DRINK", (255, 240, 60))
board("boardb", (20, 200, 255), (10, 30, 140), "KAZURA", "MOTOR WORKS", (255, 255, 255))

im = Image.new("RGB", (32, 32), (120, 120, 126)); d = ImageDraw.Draw(im)      # crash barrier, 4 x 1.1 m
d.rectangle([0, 0, 31, 5], fill=(160, 160, 166)); d.rectangle([0, 24, 31, 31], fill=(70, 70, 76))
for x in (0, 16): d.polygon([(x, 20), (x + 8, 20), (x + 14, 9), (x + 6, 9)], fill=(255, 60, 40) if x else (250, 250, 250))
save("barrier.ci4", quant(im, 16))

K = 6; im = Image.new("RGBA", (32 * K, 64 * K), (0, 0, 0, 0)); d = ImageDraw.Draw(im)           # street tree
d.rectangle([14 * K, 34 * K, 18 * K, 64 * K], fill=(58, 42, 34, 255))
for _ in range(120):
    x, y = rng.normal(16, 6.2), rng.normal(19, 7.5); r = rng.uniform(2, 4.4)
    if abs(x - 16) + r < 16 and y - r > 0 and y < 40:
        k = np.clip(1.15 - y / 48 + rng.uniform(-.15, .15), .3, 1.2); d.ellipse([(x - r) * K, (y - r) * K, (x + r) * K, (y + r) * K], fill=(int(60 * k), int(118 * k), int(66 * k), 255))
save("tree.ci4", quant(im.resize((32, 64), Image.BOX), 16, True))

# ---------------------------------------------------------------- effects
yy, xx = np.mgrid[0:32, 0:32] + .5; r = np.hypot(xx - 16, yy - 16) / 16
gl = np.clip(1 - r, 0, 1) ** 2.2 * 215 + np.clip(1 - r * 3.4, 0, 1) * 90
save("glow.i8", Image.fromarray(np.clip(gl, 0, 255).astype(np.uint8), "L"))
sm = np.clip(1 - r, 0, 1) ** .9 * (.55 + .6 * tnoise(32, 32, 6, 5)) * 255
save("smoke.i8", Image.fromarray(np.clip(sm, 0, 255).astype(np.uint8), "L"))
# two headlight beams on the ground; v = distance ahead
yy, xx = np.mgrid[0:64, 0:32]; z = (63 - yy) / 63; b = np.zeros((64, 32))
for s in (-1, 1):
    w = 1.6 + 7.5 * z; b += np.exp(-((xx + .5 - 16 - s * (3.2 + 2.6 * z)) / w) ** 2)
b *= np.clip(z * 9, 0, 1) * np.clip(1 - z, 0, 1) ** 1.3; b[:, 0] = b[:, -1] = 0; b[0] = b[-1] = 0
save("beam.i8", Image.fromarray(np.clip(b * 205, 0, 255).astype(np.uint8), "L"))
yy, xx = np.mgrid[0:32, 0:16] + .5
sh = np.clip(1.25 - np.maximum(np.abs(xx - 8) / 8, np.abs(yy - 16) / 16) ** 4 * 1.25, 0, 1)
save("shadow.i8", Image.fromarray((sh * 210).astype(np.uint8), "L"))

# ---------------------------------------------------------------- cars
# what the paint mirrors: dark street below, a bright horizon of city lights, dark sky with lamps
K = 4; im = np.zeros((32 * K, 32 * K, 3)); y = (np.mgrid[0:32 * K, 0:32 * K][0]) / (32 * K)
im += np.exp(-((y - .5) / .05) ** 2)[..., None] * np.array([120, 96, 110])
im += (np.clip(.5 - y, 0, 1) * 70)[..., None] * np.array([.35, .4, .8])
img = Image.fromarray(np.clip(im, 0, 255).astype(np.uint8)); d = ImageDraw.Draw(img)
r2 = np.random.default_rng(9)
for _ in range(16):
    x = r2.integers(0, 32 * K); hh = r2.integers(4, 26); c = [(255, 190, 110), (120, 200, 255), (255, 90, 160), (230, 230, 255)][r2.integers(4)]
    d.rectangle([x, 62 - hh, x + r2.integers(2, 9), 62], fill=tuple(int(v * r2.uniform(.4, .85)) for v in c))
for x in (16, 80): d.ellipse([x, 12, x + 26, 24], fill=(255, 226, 180))
img = img.filter(ImageFilter.GaussianBlur(1.6)).resize((32, 32), Image.BOX)
# paint + reflection is one sum in the RDP, which wraps round above 1.5: keep reflections under half
img = Image.fromarray((np.array(img) * (118 / max(118, np.array(img).max()))).astype(np.uint8))
save("env.rgba16", img)

# car parts atlas 64x64: see UV boxes in gen_car.py
K = 8; im = Image.new("RGB", (64 * K, 64 * K), (16, 16, 20)); d = ImageDraw.Draw(im)
def R(x, y, w, h, c): d.rectangle([x * K, y * K, (x + w) * K - 1, (y + h) * K - 1], fill=c)
R(0, 0, 32, 16, (26, 26, 32)); R(2, 2, 28, 12, (120, 130, 145))                     # headlight
for x in (9, 22): d.ellipse([(x - 6) * K, 2.5 * K, (x + 6) * K, 13.5 * K], fill=(255, 255, 246), outline=(150, 160, 180), width=8)
R(32, 0, 32, 16, (60, 4, 8)); R(33, 1, 30, 14, (190, 10, 16))                       # tail light
for x in (40, 54): d.ellipse([(x - 5) * K, 3 * K, (x + 5) * K, 13 * K], fill=(255, 70, 50), outline=(110, 0, 4), width=10)
R(0, 16, 32, 16, (10, 10, 13))                                                       # grille mesh
for k in range(0, 32, 4): R(k, 16, 1, 16, (52, 54, 62))
for k in range(16, 32, 4): R(0, k, 32, 1, (52, 54, 62))
R(32, 16, 32, 16, (236, 236, 228)); text(d, (34 * K, 18 * K, 62 * K, 30 * K), "SR-64", (30, 50, 130), 100)   # plate
d.rectangle([0, 32 * K, 32 * K, 64 * K], fill=(14, 14, 16))                          # wheel
d.ellipse([1 * K, 33 * K, 31 * K, 63 * K], fill=(30, 30, 33)); d.ellipse([5 * K, 37 * K, 27 * K, 59 * K], fill=(178, 184, 196)); d.ellipse([7 * K, 39 * K, 25 * K, 57 * K], fill=(26, 26, 32))
for k in range(5):
    a = k * 2 * np.pi / 5 + .3; p = np.array([np.cos(a), np.sin(a)]); q = np.array([-p[1], p[0]]); c0 = np.array([16, 48])
    d.polygon([tuple((c0 + v) * K) for v in (q * 2, p * 10 + q * 1.5, p * 10 - q * 1.5, -q * 2)], fill=(206, 212, 224))
d.ellipse([13 * K, 45 * K, 19 * K, 51 * K], fill=(120, 126, 140))
R(32, 32, 16, 16, (20, 20, 24)); R(48, 32, 16, 16, (90, 92, 100)); R(32, 48, 16, 16, (255, 150, 30)); R(48, 48, 16, 16, (225, 225, 235))
save("parts.ci4", quant(im.resize((64, 64), Image.BOX), 16))

# ---------------------------------------------------------------- sky: distant skyline, 256x32, tiles in x
K = 4; W = 256; im = Image.new("RGBA", (W * K, 32 * K), (0, 0, 0, 0)); d = ImageDraw.Draw(im); r2 = np.random.default_rng(77)
for layer, (col, lo, hi) in enumerate([((40, 30, 66), 8, 30), ((24, 20, 46), 4, 20)]):
    x = 0
    while x < W:
        w = int(r2.integers(5, 15)); h = int(lo + (hi - lo) * r2.random() ** 1.8); w = min(w, W - x)
        d.rectangle([x * K, (32 - h) * K, (x + w) * K - 1, 32 * K], fill=col + (255,))
        for wy in range(32 - h + 1, 32, 2):
            for wx in range(x + 1, x + w - 1, 2):
                if r2.random() < .3: d.rectangle([wx * K, wy * K, wx * K + 3, wy * K + 3], fill=[(255, 200, 120), (150, 190, 255), (210, 150, 90)][r2.integers(3)] + (255,))
        x += w
save("skyline.ci4", quant(im.resize((W, 32), Image.BOX), 16, True))

# ---------------------------------------------------------------- HUD
K = 6; im = Image.new("RGBA", (72 * K, 72 * K), (0, 0, 0, 0)); d = ImageDraw.Draw(im); c = 36 * K                    # rev counter, 0..9000
d.ellipse([2 * K, 2 * K, 70 * K, 70 * K], fill=(8, 10, 22, 175)); d.arc([3 * K, 3 * K, 69 * K, 69 * K], 135, 360, fill=(90, 190, 255, 255), width=8)
d.arc([3 * K, 3 * K, 69 * K, 69 * K], 330, 405, fill=(255, 50, 60, 255), width=16)
f = ImageFont.truetype(FONT, 9 * K)
for k in range(10):
    a = np.radians(135 + 30 * k); u = np.array([np.cos(a), np.sin(a)]); col = (255, 90, 90, 255) if k >= 7 else (235, 245, 255, 255)
    d.line([tuple(c + u * 32 * K), tuple(c + u * 27.5 * K)], fill=col, width=9)
    if k in (0, 9): continue                # the speed sits between these two
    b = d.textbbox((0, 0), str(k), font=f); p = c + u * 21.5 * K
    d.text((p[0] - (b[0] + b[2]) / 2, p[1] - (b[1] + b[3]) / 2), str(k), font=f, fill=col)
save("tach.rgba32", im.resize((72, 72), Image.BOX))
# the boost gauge: 0 to 25 psi over 240 degrees, red from 20
im = Image.new("RGBA", (32 * 8, 32 * 8), (0, 0, 0, 0)); d = ImageDraw.Draw(im); c = 128
d.ellipse([4, 4, 252, 252], fill=(8, 10, 24, 175)); d.arc([10, 10, 246, 246], 150, 342, fill=(255, 150, 60, 255), width=11); d.arc([10, 10, 246, 246], 342, 390, fill=(255, 60, 70, 255), width=11)
for k in range(6):
    a = np.radians(150 + 48 * k); d.line([c + 88 * np.cos(a), c + 88 * np.sin(a), c + 112 * np.cos(a), c + 112 * np.sin(a)], fill=(255, 255, 255, 255), width=10)
save("boost.rgba32", im.resize((32, 32), Image.BOX))
print("textures:", len(glob.glob(OUT + "/*.png")))

# ---------------------------------------------------------------- holograms
yy, xx = np.mgrid[0:32, 0:32]; w = 170 + 60 * (yy % 4 < 2) + 25 * (xx % 8 == 0)
save("holo.i8", Image.fromarray(np.clip(w, 0, 255).astype(np.uint8), "L"))
K = 16; im = Image.new("L", (64 * K, 64 * K), 0); d = ImageDraw.Draw(im); P = lambda ox, oy, pts: [((ox + x) * K, (oy + y) * K) for x, y in pts]
# top left: a flag for a race; top right: a spanner for the shop; bottom left: a chevron; bottom right: chequers
d.line(P(0, 0, [(6, 30), (6, 2)]), fill=255, width=3 * K)
for r in range(3):
    for c in range(3): x, y = 7.5 + c * 7.6, 3 + r * 6; w = lambda x: 1.6 * np.sin((x - 7) / 24 * 6.28); d.polygon(P(0, 0, [(x, y + w(x)), (x + 7.6, y + w(x + 7.6)), (x + 7.6, y + 6 + w(x + 7.6)), (x, y + 6 + w(x))]), fill=60 if (r + c) % 2 else 255)
sp = Image.new("L", (32 * K, 32 * K), 0); e = ImageDraw.Draw(sp)
e.rectangle([13 * K, 9 * K, 19 * K, 24 * K], fill=255)
for y, s_ in ((8, -1), (24, 1)): e.ellipse([9.5 * K, (y - 6.5) * K, 22.5 * K, (y + 6.5) * K], fill=255); e.rectangle([13.4 * K, min(y, y + s_ * 8) * K, 18.6 * K, max(y, y + s_ * 8) * K], fill=0)
im.paste(sp.rotate(-40, Image.BICUBIC), (32 * K, 0)); d = ImageDraw.Draw(im)
d.polygon(P(0, 32, [(6, 3), (15, 3), (27, 16), (15, 29), (6, 29), (18, 16)]), fill=255)
for r in range(4):
    for c in range(4): d.rectangle([(32 + c * 8) * K, (32 + r * 8) * K, (40 + c * 8) * K, (40 + r * 8) * K], fill=255 if (r + c) % 2 else 40)
save("icons.i8", im.resize((64, 64), Image.BOX))

# four more of each: races (a loop, a drag tree, a slide, two against each other) and shops (a car, a brush, a speaker, a wing)
def sheet(name, draw):
    im = Image.new("L", (64 * K, 64 * K), 0); d = ImageDraw.Draw(im)
    for n, f in enumerate(draw): f(d, lambda pts, ox=(n & 1) * 32, oy=(n >> 1) * 32: [((ox + x) * K, (oy + y) * K) for x, y in pts])
    save(name + ".i8", im.resize((64, 64), Image.BOX))
def i_loop(d, P): d.rounded_rectangle([c for p in P([(3, 7), (29, 25)]) for c in p], 9 * K, outline=255, width=4 * K); d.polygon(P([(12, 1), (22, 9), (12, 17)]), fill=255)
def i_tree(d, P):
    d.rectangle([c for p in P([(14.5, 2), (17.5, 30)]) for c in p], fill=150)
    for k, v in enumerate((110, 160, 210, 255)):
        for x in (8, 24): d.ellipse([c for p in P([(x - 3.2, 2 + k * 7), (x + 3.2, 8.4 + k * 7)]) for c in p], fill=v)
def i_slide(d, P):
    for o in (0, 9): d.line(P([(4 + o + 6 * np.sin(t / 27 * 6.28), 2 + t) for t in np.linspace(0, 27, 24)]), fill=255, width=int(3.4 * K), joint="curve")
    d.polygon(P([(20, 5), (30, 9), (22, 17)]), fill=255)
def i_duel(d, P):
    for x, s in ((2, 1), (30, -1)): d.polygon(P([(x, 5), (x + s * 7, 5), (x + s * 13, 16), (x + s * 7, 27), (x, 27), (x + s * 6, 16)]), fill=255 if s > 0 else 170)
def i_car(d, P): d.rounded_rectangle([c for p in P([(2, 14), (30, 23)]) for c in p], 3 * K, fill=255); d.polygon(P([(7, 14), (11, 7), (20, 7), (26, 14)]), fill=200); [d.ellipse([c for p in P([(x - 4, 18), (x + 4, 26)]) for c in p], fill=90, outline=255, width=K) for x in (8.5, 23.5)]
def i_brush(d, P): d.rounded_rectangle([c for p in P([(4, 3), (26, 12)]) for c in p], 2 * K, fill=255); d.line(P([(26, 7), (29, 7), (29, 16), (16, 16), (16, 19)]), fill=200, width=2 * K, joint="curve"); d.rounded_rectangle([c for p in P([(13.5, 18), (18.5, 30)]) for c in p], K, fill=255)
def i_speaker(d, P): d.rounded_rectangle([c for p in P([(7, 1), (25, 31)]) for c in p], 2 * K, fill=255); [d.ellipse([c for p in P([(16 - r, y - r), (16 + r, y + r)]) for c in p], fill=30, outline=190, width=K) for y, r in ((8, 3.6), (20.5, 7))]
def i_wing(d, P): d.polygon(P([(1, 6), (31, 6), (31, 12), (1, 12)]), fill=255); [d.polygon(P([(x, 12), (x + 4, 12), (x + 5, 25), (x + 1, 25)]), fill=190) for x in (7, 20)]; d.rounded_rectangle([c for p in P([(2, 25), (30, 30)]) for c in p], 2 * K, fill=255)
sheet("icons2", (i_loop, i_tree, i_slide, i_duel)); sheet("icons3", (i_car, i_brush, i_speaker, i_wing))
def i_gauge(d, P):
    d.arc([c for p in P([(2, 4), (30, 32)]) for c in p], 150, 390, fill=255, width=int(3.4 * K)); d.line(P([(16, 18), (24, 9)]), fill=255, width=3 * K); d.ellipse([c for p in P([(12.8, 14.8), (19.2, 21.2)]) for c in p], fill=255)
    for a in (180, 225, 270): t = np.radians(a); d.line(P([(16 + 9 * np.cos(t), 18 + 9 * np.sin(t)), (16 + 12 * np.cos(t), 18 + 12 * np.sin(t))]), fill=200, width=2 * K)
def i_cash(d, P):
    d.rounded_rectangle([c for p in P([(1, 7), (31, 25)]) for c in p], 2 * K, fill=110, outline=255, width=int(1.8 * K)); d.ellipse([c for p in P([(9.5, 9.5), (22.5, 22.5)]) for c in p], fill=30)
    f = ImageFont.truetype(os.path.join(ROOT, "assets/fonts/SairaStencilOne-Regular.ttf"), 15 * K); d.text(P([(16, 16)])[0], "$", font=f, fill=255, anchor="mm"); [d.ellipse([c for p in P([(x - 1.6, 14.4), (x + 1.6, 17.6)]) for c in p], fill=255) for x in (6, 26)]
def i_tip(d, P):
    d.ellipse([c for p in P([(6, 1), (26, 21)]) for c in p], fill=255); d.polygon(P([(9.5, 17), (22.5, 17), (20, 24), (12, 24)]), fill=255); [d.rounded_rectangle([c for p in P([(12, y), (20, y + 2)]) for c in p], K, fill=190) for y in (25.2, 28.4)]
    d.line(P([(12, 10), (14.5, 13.5), (16, 10), (17.5, 13.5), (20, 10)]), fill=40, width=int(1.6 * K), joint="curve"); d.line(P([(16, 13), (16, 23)]), fill=40, width=int(1.4 * K))
def i_home(d, P): d.polygon(P([(1, 14), (16, 2), (31, 14)]), fill=255); d.rectangle([c for p in P([(4, 13), (28, 30)]) for c in p], fill=255); d.rectangle([c for p in P([(8, 17), (24, 30)]) for c in p], fill=40); [d.rectangle([c for p in P([(8, y), (24, y + 1.6)]) for c in p], fill=190) for y in (18.5, 22, 25.5)]
sheet("icons4", (i_gauge, i_cash, i_tip, i_home))
def i_crown(d, P): d.polygon(P([(3, 25), (1, 7), (9, 15), (16, 3), (23, 15), (31, 7), (29, 25)]), fill=255); d.rectangle([c for p in P([(3, 26.5), (29, 30)]) for c in p], fill=190); [d.ellipse([c for p in P([(x - 2, y - 2), (x + 2, y + 2)]) for c in p], fill=60) for x, y in ((9, 21), (16, 19), (23, 21))]
def i_done(d, P): d.line(P([(4, 17), (12, 26), (28, 6)]), fill=255, width=int(5 * K), joint="curve")
def i_deal(d, P): d.rounded_rectangle([c for p in P([(5, 2), (25, 30)]) for c in p], 2 * K, fill=255); [d.rectangle([c for p in P([(9, y), (21, y + 1.8)]) for c in p], fill=70) for y in (7, 11.5, 16)]; d.line(P([(12, 26), (17, 23), (29, 11)]), fill=40, width=int(4.4 * K)); d.line(P([(17, 23), (29, 11)]), fill=190, width=int(2.4 * K))
def i_trophy(d, P): d.arc([c for p in P([(2, 4), (30, 18)]) for c in p], 0, 360, fill=170, width=int(2.4 * K)); d.pieslice([c for p in P([(8, -12), (24, 21)]) for c in p], 0, 180, fill=255); d.rectangle([c for p in P([(14, 20), (18, 26)]) for c in p], fill=255); d.rectangle([c for p in P([(9, 26), (23, 30)]) for c in p], fill=200)
sheet("icons5", (i_crown, i_done, i_deal, i_trophy))
def i_cone(d, P): d.polygon(P([(13.5, 1), (18.5, 1), (26, 27), (6, 27)]), fill=255); d.rounded_rectangle([c for p in P([(2, 26), (30, 31)]) for c in p], K, fill=230)
def i_band(d, P): d.polygon(P([(12, 10), (20, 10), (22.2, 17), (9.8, 17)]), fill=255)
def i_star(d, P): d.polygon(P([(16 + r * np.sin(a), 17 - r * np.cos(a)) for k in range(10) for a, r in [(k * np.pi / 5, 15 if k % 2 == 0 else 6)]]), fill=255)
def i_crash(d, P):          # two noses, and what flies between them
    for s in (1, -1): X = lambda x, y: (16 - s * (16 - x), y); d.polygon(P([X(0, 13), X(4, 13), X(8, 19), X(13, 21), X(14.5, 24), X(13, 28), X(0, 28)]), fill=255 if s > 0 else 180); d.ellipse([c for p in P([(X(6, 0)[0] - 3.4, 24.6), (X(6, 0)[0] + 3.4, 31.4)]) for c in p], fill=30, outline=255, width=int(1.6 * K))
    d.polygon(P([(16, 19), (11, 13), (13.5, 11.5), (10, 4), (15, 8), (17, 1), (18.5, 8), (23, 5), (19.5, 11.5), (22, 13)]), fill=255)
sheet("icons6", (i_cone, i_band, i_star, i_crash))
# the shops inside the buildings: a hood with its weave, a wheel, a lamp with its beam, a car on its hind legs
def i_weave(d, P):
    d.polygon(P([(3, 28), (6, 4), (26, 4), (29, 28)]), fill=255); [d.rectangle([c for p in P([(8 + a * 4 + (b % 2) * 2, 7 + b * 3), (9.6 + a * 4 + (b % 2) * 2, 8.6 + b * 3)]) for c in p], fill=70) for a in range(4) for b in range(6)]
def i_rim(d, P):
    d.ellipse([c for p in P([(1, 1), (31, 31)]) for c in p], fill=255); d.ellipse([c for p in P([(5, 5), (27, 27)]) for c in p], fill=30)
    for k in range(5): a = k * 1.2566; d.line(P([(16, 16), (16 + 11.5 * np.sin(a), 16 - 11.5 * np.cos(a))]), fill=255, width=int(3.6 * K))
    d.ellipse([c for p in P([(12.5, 12.5), (19.5, 19.5)]) for c in p], fill=255)
def i_lamp(d, P): d.chord([c for p in P([(2, 4), (24, 28)]) for c in p], 90, 270, fill=255); d.rectangle([c for p in P([(12.4, 4), (15, 28)]) for c in p], fill=190); [d.line(P([(18, y), (30, y + s)]), fill=255, width=int(2.4 * K)) for y, s in ((7, -2), (13, 0), (19, 0), (25, 2))]
def i_hop(d, P): d.polygon(P([(2, 20), (5, 15), (11, 11), (18, 5), (25, 6), (30, 9), (30, 14), (4, 25)]), fill=255); [d.ellipse([c for p in P([(x - 4, y - 4), (x + 4, y + 4)]) for c in p], fill=60, outline=255, width=int(1.6 * K)) for x, y in ((8, 26), (26, 17))]; d.line(P([(26, 22), (26, 29)]), fill=190, width=2 * K); d.polygon(P([(22, 26), (30, 26), (26, 31)]), fill=190)
sheet("icons7", (i_weave, i_rim, i_lamp, i_hop))

# the makers' badges, 32x32 each, five to a row, in the order of src/garage.h
K = 16; im = Image.new("RGBA", (160 * K, 64 * K), (0, 0, 0, 0)); D = ImageDraw.Draw(im)
class Badge:
    def __init__(s, n): s.x, s.y = n % 5 * 32, n // 5 * 32
    def p(s, *q): return [((s.x + x) * K, (s.y + y) * K) for x, y in q]
    def poly(s, c, *q): D.polygon(s.p(*q), fill=c)
    def disc(s, c, x, y, r, r2=None): r2 = r2 or r; D.ellipse(s.p((x - r, y - r2), (x + r, y + r2)), fill=c)
    def line(s, c, w, *q): D.line(s.p(*q), fill=c, width=int(w * K), joint="curve")
    def arc(s, c, w, x, y, r, a, b): D.arc(s.p((x - r, y - r), (x + r, y + r)), a, b, fill=c, width=int(w * K))
SILVER, WHITE, INK, GOLD_ = (200, 206, 218), (250, 250, 250), (18, 20, 28), (255, 200, 60)
b = Badge(0); b.disc((210, 30, 40), 16, 16, 15); b.disc(WHITE, 16, 16, 12.6); [b.line((210, 30, 40), 2.6, (6 + o, y), (18, y), (24, y - 4), (26, y - 5)) for o, y in ((0, 14), (2, 19), (6, 24))]          # KAZE: wind
b = Badge(1); b.disc(SILVER, 16, 16, 15); b.disc((24, 60, 130), 16, 16, 12.8); [b.poly(c, (16, 16), *q) for c, q in ((WHITE, ((13, 13), (16, 3), (19, 13))), (SILVER, ((19, 13), (29, 16), (19, 19))), (WHITE, ((19, 19), (16, 29), (13, 19))), (SILVER, ((13, 19), (3, 16), (13, 13))))]          # NORDEN: a compass
b = Badge(2); b.poly(SILVER, (2, 5), (30, 5), (27, 21), (16, 30), (5, 21)); b.poly((170, 20, 26), (4.5, 7), (27.5, 7), (25, 20), (16, 27), (7, 20)); b.poly(WHITE, (7, 10), (13, 14), (19, 14), (25, 10), (21, 18), (18, 24), (14, 24), (11, 18))          # BRANNOCK: a bull
b = Badge(3); b.disc((206, 120, 30), 16, 17, 14); b.disc(INK, 16, 17, 11.8); b.line(GOLD_, 2.4, (14, 24), (11, 12), (6, 3)); b.line(GOLD_, 2.4, (18, 24), (21, 12), (26, 3)); b.poly(GOLD_, (12, 19), (20, 19), (17.5, 27), (14.5, 27))          # ORYX: its horns
b = Badge(4); b.poly((20, 150, 170), (16, 1), (31, 16), (16, 31), (1, 16)); b.poly(WHITE, (6, 17), (17, 8), (26, 9), (18, 13), (24, 16), (16, 17), (19, 22), (11, 20))          # HALCYON: a kingfisher
b = Badge(5); b.poly((255, 206, 30), *[(16 + 15 * np.cos(a), 16 + 15 * np.sin(a)) for a in np.arange(6) * np.pi / 3]); [b.poly(INK, (16 - w, y), (16 + w, y), (16 + w - 1.6, y + 3.4), (16 - w + 1.6, y + 3.4)) for y, w in ((8, 9), (14.4, 12), (20.8, 8))]          # WASP: its stripes
b = Badge(6); b.disc((24, 40, 90), 16, 16, 15); b.poly(WHITE, *[(16 + r * np.sin(a), 16 - r * np.cos(a)) for k in range(5) for r, a in ((12, k * 1.2566), (4.8, k * 1.2566 + .6283))])          # HOSHU: a star
b = Badge(7); [b.poly(SILVER, *[(16 + x * np.cos(a) - y * np.sin(a), 16 + x * np.sin(a) + y * np.cos(a)) for x, y in ((9, -3), (15.4, -2), (15.4, 2), (9, 3))]) for a in np.arange(8) * np.pi / 4]; b.disc(SILVER, 16, 16, 12.4); b.disc(INK, 16, 16, 10); b.line((255, 80, 30), 3, (20.5, 10.5), (13, 10.5), (12, 13.5), (20, 18), (19, 21.5), (11.5, 21.5))          # STRAUBEN: a gear and an S
b = Badge(8); b.disc((240, 240, 235), 16, 16, 15); b.poly((20, 120, 80), (3, 20), (29, 20), (25, 27), (16, 30), (7, 27)); b.disc((240, 120, 30), 16, 20, 7); b.poly((20, 120, 80), (3, 20), (29, 20), (25, 27), (16, 30), (7, 27)); [b.line((240, 120, 30), 1.8, (16 + 8.6 * np.cos(a), 20 - 8.6 * np.sin(a)), (16 + 12.6 * np.cos(a), 20 - 12.6 * np.sin(a))) for a in np.linspace(.25, np.pi - .25, 6)]          # ALBARO: dawn
b = Badge(9); b.poly(GOLD_, (3, 1), (29, 1), (29, 18), (16, 31.5), (3, 18)); b.poly((10, 84, 52), (5, 3), (27, 3), (27, 17), (16, 28.5), (5, 17))          # GALLUCCI: a cockerel
b.poly(WHITE, (12, 12), (18, 10), (20, 14), (21, 20), (16, 26), (10, 21)); b.disc(WHITE, 15.5, 11.5, 4.4); b.poly((225, 30, 34), (11, 8), (11.5, 4), (14, 6.2), (15.6, 3.4), (17.4, 6.2), (20, 5), (19.4, 9)); b.poly(GOLD_, (11.8, 10), (6.4, 12.4), (12, 14)); b.poly((225, 30, 34), (11.6, 14), (14, 14), (13, 19)); b.disc(INK, 14, 11, 1.1)
save("badges.rgba16", im.resize((160, 64), Image.BOX))
# two cloths for the garage's walls: the cockerel, and the game's own
ban = Image.new("RGBA", (64 * K, 32 * K), (120, 14, 20, 255)); d = ImageDraw.Draw(ban); d.rectangle([32 * K, 0, 64 * K, 32 * K], fill=(16, 22, 44, 255)); [d.rectangle([(x + .5) * K, .5 * K, (x + 31.5) * K, 31.5 * K], outline=GOLD_ + (255,), width=K) for x in (0, 32)]
bird = im.crop((128 * K, 32 * K, 160 * K, 64 * K)).resize((27 * K, 27 * K), Image.LANCZOS); ban.paste(bird, (int(2.5 * K), int(2.5 * K)), bird)
f = ImageFont.truetype(os.path.join(ROOT, "assets/fonts/SairaStencilOne-Regular.ttf"), 14 * K); d.text((48 * K, 10 * K), "SR", font=f, fill=(90, 200, 255, 255), anchor="mm"); d.text((48 * K, 22 * K), "64", font=f, fill=GOLD_ + (255,), anchor="mm")
save("banner.rgba16", ban.resize((64, 32), Image.BOX))
# the crews of the campaign, 64x64 each, four to a row, in the order of src/chapters.c
K = 8; im = Image.new("RGBA", (256 * K, 128 * K), (0, 0, 0, 0)); D = ImageDraw.Draw(im); STENCIL = os.path.join(ROOT, "assets/fonts/SairaStencilOne-Regular.ttf")
class Crew:
    def __init__(s, n): s.x, s.y = n % 4 * 64, n // 4 * 64
    def p(s, q): return [((s.x + x) * K, (s.y + y) * K) for x, y in q]
    def poly(s, c, *q): D.polygon(s.p(q), fill=c)
    def disc(s, c, x, y, r, r2=None): r2 = r2 or r; D.ellipse([v for p in s.p([(x - r, y - r2), (x + r, y + r2)]) for v in p], fill=c)
    def ring(s, c, x, y, r, w): D.ellipse([v for p in s.p([(x - r, y - r), (x + r, y + r)]) for v in p], outline=c, width=int(w * K))
    def box(s, c, x0, y0, x1, y1, r=0): D.rounded_rectangle([v for p in s.p([(x0, y0), (x1, y1)]) for v in p], r * K, fill=c)
    def line(s, c, w, *q): D.line(s.p(q), fill=c, width=int(w * K), joint="curve")
    def text(s, c, size, x, y, t): D.text(s.p([(x, y)])[0], t, font=ImageFont.truetype(STENCIL, size * K), fill=c, anchor="mm")
def star(x, y, a, b, n=5, turn=0): return [(x + r * np.sin(t + turn), y - r * np.cos(t + turn)) for k in range(n) for r, t in ((a, k * 2 * np.pi / n), (b, (k + .5) * 2 * np.pi / n))]
INK, WHITE = (16, 18, 30), (245, 245, 250)
c = Crew(0); c.poly((250, 200, 40), (32, 1), (63, 32), (32, 63), (1, 32)); c.poly(INK, (32, 6), (58, 32), (32, 58), (6, 32)); c.line((250, 200, 40), 5, (20, 46), (20, 30), (44, 30), (44, 20)); c.poly((250, 200, 40), (44, 10), (53, 22), (35, 22))          # SIDE STREET KIDS: a road sign that turns off
c = Crew(1); c.disc((230, 60, 170), 32, 32, 31); c.disc(INK, 32, 32, 27)          # THE SLIPSTREAM CLUB: two lines of rubber
for o, q in ((0, (90, 230, 255)), (10, WHITE)): c.line(q, 5, *[(14 + o + t * 26 + 7 * np.sin(t * 6.28), 50 - t * 36) for t in np.linspace(0, 1, 40)])
c = Crew(2); c.poly((200, 24, 34), (6, 4), (58, 4), (58, 38), (32, 62), (6, 38)); c.poly(INK, (10, 8), (54, 8), (54, 36), (32, 56.5), (10, 36)); c.poly((255, 206, 70), (16, 22), (14, 11), (23, 16), (32, 9), (41, 16), (50, 11), (48, 22)); c.text((240, 50, 56), 22, 32, 36, "1/4")          # REDLINE ROYALS
c = Crew(3); c.poly((214, 120, 30), *[(32 + 31 * np.sin(a), 32 - 31 * np.cos(a)) for a in np.arange(6) * np.pi / 3]); c.poly(INK, *[(32 + 26 * np.sin(a), 32 - 26 * np.cos(a)) for a in np.arange(6) * np.pi / 3])          # THE HAULERS: a truck's face
c.box((214, 120, 30), 17, 16, 47, 46, 3); c.box(INK, 21, 20, 43, 29, 1); [c.box(INK, 25, y, 39, y + 2) for y in (33, 37, 41)]; [c.disc((255, 230, 150), x, 37, 2.8) for x in (21, 43)]; c.box(WHITE, 14, 46, 50, 49, 1); [c.box(WHITE, x, 10, x + 3, 22, 1) for x in (13, 48)]
c = Crew(4); c.box((206, 20, 30), 8, 2, 56, 62, 8); c.box(WHITE, 11, 5, 53, 59, 6); c.box((206, 20, 30), 13, 7, 51, 57, 5); c.text(WHITE, 46, 32, 32, "9"); c.box((30, 140, 70), 13, 7, 18, 57); c.box((30, 140, 70), 46, 7, 51, 57)          # SCUDERIA NOVE
c = Crew(5); c.disc((120, 40, 190), 32, 32, 31); c.disc((40, 14, 70), 32, 32, 27); [c.disc((190, 120, 255), x, y, r) for x, y, r in ((20, 42, 9), (32, 45, 9), (44, 42, 8), (25, 32, 8), (38, 31, 9), (30, 21, 6), (37, 15, 3.6))]; c.poly((255, 220, 90), *star(32, 37, 11, 4.6))          # VELVET SMOKE
c = Crew(6); c.ring((70, 110, 220), 32, 32, 31, 4); c.disc((12, 14, 34), 32, 32, 27.5); c.disc((236, 238, 250), 32, 27, 17); c.disc((12, 14, 34), 39, 22, 14)          # THE NIGHT RING: a raven under the moon
c.poly((96, 130, 236), (4, 40), (18, 36), (28, 42), (32, 36), (38, 34), (42, 38), (36, 41), (46, 38), (60, 40), (47, 45), (42, 53), (35, 48), (32, 58), (28, 49), (19, 52), (16, 45))
c = Crew(7); c.poly((255, 206, 70), *star(32, 33, 31, 25, 12)); c.disc((24, 16, 40), 32, 33, 23); c.poly((255, 206, 70), (17, 43), (14, 23), (24, 31), (32, 17), (40, 31), (50, 23), (47, 43)); c.box((255, 236, 160), 17, 45, 47, 48.5); [c.disc((220, 40, 70), x, y, 2) for x, y in ((24, 38), (32, 36), (40, 38))]          # THE CROWN
save("crews.ci8", quant(im.resize((256, 128), Image.BOX), 256, True)); K = 16

# ---------------------------------------------------------------- the raceway
g = 112 + 26 * (tnoise(32, 32, 4, 91) - .5) + rng.normal(0, 9, (32, 32))
save("track.i8", Image.fromarray(np.clip(g, 0, 255).astype(np.uint8), "L"))
g = np.zeros((64, 32, 3)); g[:16, :16] = (216, 40, 36); g[:16, 16:] = (238, 238, 240); g[16:32] = (226, 226, 230); g[32:] = (24, 24, 28); g[32:, :16] = (236, 236, 238); g[40:48] = g[40:48, ::-1]; g[56:] = g[56:, ::-1]
g[14:16] *= .7; g[:2] *= .85; save("kerb.ci4", quant(Image.fromarray(np.clip(g + rng.normal(0, 5, (64, 32, 1)), 0, 255).astype(np.uint8)), 16))
im = Image.new("RGB", (64, 32), (30, 32, 46)); d = ImageDraw.Draw(im)         # a crowd: two rows of heads and shirts
for row in (0, 1):
    y = 16 * row; d.rectangle([0, y + 13, 63, y + 15], fill=(74, 78, 100))
    for x in range(0, 64, 5):
        if rng.random() < .12: continue
        c = [(220, 60, 60), (240, 200, 60), (70, 130, 230), (235, 235, 240), (60, 180, 110), (200, 90, 200), (60, 62, 80)][rng.integers(7)]; o = int(rng.integers(0, 3)); s = [(236, 190, 150), (190, 130, 90), (120, 80, 60)][rng.integers(3)]
        d.rectangle([x, y + 6 + o, x + 3, y + 13], fill=c); d.rectangle([x + 1, y + 2 + o, x + 2, y + 5 + o], fill=s)
        if rng.random() < .3: d.rectangle([x, y + 1 + o, x, y + 7 + o], fill=c)
save("stand.ci8", im.quantize(120, dither=0).convert("RGB"))
def banners(name, rows):
    K = 8; im = Image.new("RGB", (64 * K, 32 * K)); d = ImageDraw.Draw(im)
    for n, (s, bg, ink, bar) in enumerate(rows):
        y = 16 * n * K; d.rectangle([0, y, 64 * K, y + 16 * K], fill=bg); d.polygon([(0, y), (9 * K, y), (5 * K, y + 16 * K), (0, y + 16 * K)], fill=bar); d.rectangle([0, y + 14 * K, 64 * K, y + 16 * K - 1], fill=bar); text(d, (10 * K, y + 2 * K, 62 * K, y + 13 * K), s, ink, 100)
    save(name + ".ci8", im.resize((64, 32), Image.LANCZOS).quantize(200, dither=0).convert("RGB"))
banners("spona", [("BRISKO", (226, 30, 48), (255, 255, 255), (255, 210, 60)), ("KUROGAI", (250, 208, 40), (20, 20, 26), (20, 20, 26))])
banners("sponb", [("OKTANIA", (20, 120, 70), (255, 255, 255), (250, 240, 90)), ("ZENKA", (40, 24, 90), (120, 240, 255), (255, 70, 190))])
banners("sponc", [("GRIPWORKS", (24, 26, 34), (255, 130, 30), (255, 130, 30)), ("NITRONIX", (24, 90, 220), (255, 255, 255), (160, 230, 255))])

# ================================================================ the logo: chrome letters that lean into the wind, and the 64
def logo():
    K = 6; W, H = 256, 92
    def letters(s, size, x, y, lean=.22, sx=1.0):
        """a mask of these letters, leaning; x, y: the left end of the baseline"""
        f = ImageFont.truetype(FONT, int(size * K)); m = Image.new("L", (W * K, H * K)); d = ImageDraw.Draw(m); d.text((x * K / sx, y * K), s, font=f, fill=255, anchor="ls")
        return m.transform(m.size, Image.AFFINE, (1 / sx, lean / sx, -lean * y * K / sx, 0, 1, 0), Image.BICUBIC)
    grow = lambda m, r: m.filter(ImageFilter.GaussianBlur(r * K / 2)).point(lambda v: 255 if v > 24 else int(v * 10))
    def ramp(y0, y1, stops):
        y = np.clip((np.arange(H * K) / K - y0) / (y1 - y0), 0, 1); return np.repeat(np.stack([np.interp(y, [s[0] for s in stops], [s[1][c] for s in stops]) for c in range(3)], 1)[:, None], W * K, 1)
    CHROME = [(0, (70, 110, 190)), (.18, (190, 220, 255)), (.40, (255, 255, 255)), (.50, (228, 238, 250)), (.515, (22, 26, 54)), (.62, (66, 60, 104)), (.80, (214, 150, 160)), (.93, (255, 236, 214)), (1, (255, 255, 255))]
    HOT = [(0, (255, 236, 150)), (.45, (255, 150, 40)), (.5, (150, 20, 40)), (.56, (220, 30, 70)), (1, (255, 70, 150))]
    out = np.zeros((H * K, W * K, 4))
    def lay(rgb, mask, a=1.0):
        m = np.asarray(mask, float)[..., None] / 255 * a; old = out[..., 3:]; out[..., :3] = np.where(m + old > 0, (out[..., :3] * old * (1 - m) + np.asarray(rgb, float) * m) / np.maximum(m + old * (1 - m), 1e-6), 0); out[..., 3:] = m + old * (1 - m)
    a = letters("STREET", 46, 8, 42, sx=1.12); b = letters("RACER", 46, 2, 82, sx=1.12); word = Image.fromarray(np.maximum(np.asarray(a), np.asarray(b))); six = letters("64", 52, 178, 82, sx=1.0)
    for m, tops, stops, rim in ((six, ((46, 82),), HOT, (90, 6, 30)), (word, ((9, 42), (49, 82)), CHROME, (14, 18, 44))):
        lay(rim, grow(m, 3.4)); lay((236, 244, 255) if stops is CHROME else (255, 220, 170), grow(m, 1.0))
        face = ramp(*tops[0], stops)
        if len(tops) > 1: low = ramp(*tops[1], stops); face[int(45.5 * K):] = low[int(45.5 * K):]
        n = np.asarray(m.filter(ImageFilter.GaussianBlur(.8 * K)), float); gy, gx = np.gradient(n); edge = np.clip((gy * .8 + gx * .6) * K / 60, -1, 1)[..., None]       # light from the upper left on the bevel
        lay(np.clip(face + edge * 110, 0, 255), m)
    im = Image.fromarray(np.dstack([np.clip(out[..., :3], 0, 255), out[..., 3] * 255]).astype(np.uint8), "RGBA").resize((W, H), Image.LANCZOS)
    save("logo.rgba32", im)
logo()

# ---------------------------------------------------------------- the hillside: its houses, walls and trees, and its own shops
rng = np.random.default_rng(6464); K = 12; TIMBER, PLASTER, PANE = (74, 50, 40), (214, 200, 178), (255, 214, 130)
im = Image.new("RGB", (64 * K, 64 * K), PLASTER); d = ImageDraw.Draw(im); B = lambda a, b, c, e: [a * K, b * K, c * K, e * K]        # 8 x 8 m of a cottage: two floors
d.rectangle(B(0, 34, 64, 64), fill=(176, 158, 142))
for y in range(57, 64, 3):                  # a foot of rough stone
    for x in range(-2 + y % 2 * 3, 64, 7): d.rounded_rectangle(B(x, y, x + 6.4, y + 2.6), 10, fill=tuple(int(v * rng.uniform(.8, 1.1)) for v in (122, 116, 118)))
for y in (0, 30, 33): d.rectangle(B(0, y, 64, y + 2), fill=TIMBER)
for x in (0, 21, 42, 62): d.rectangle(B(x, 0, x + 2, 32), fill=TIMBER)
for a, b in (((2, 30), (10, 2)), ((62, 30), (54, 2))): d.line([(a[0] * K, a[1] * K), (b[0] * K, b[1] * K)], fill=TIMBER, width=2 * K)
def pane(x, y, w, h, c):
    d.rectangle(B(x - 1, y - 1, x + w + 1, y + h + 1), fill=(236, 230, 220)); d.rectangle(B(x, y, x + w, y + h), fill=c); d.rectangle(B(x, y, x + w, y + h * .3), fill=tuple(min(255, int(v * 1.1)) for v in c)); d.rectangle(B(x + w / 2 - .5, y, x + w / 2 + .5, y + h), fill=(236, 230, 220))
pane(26, 9, 12, 14, PANE); pane(46, 10, 9, 12, (54, 58, 84)); pane(9, 10, 8, 12, (236, 170, 96)); pane(40, 40, 16, 13, PANE)
d.rounded_rectangle(B(12, 37, 24, 62), 40, fill=(236, 230, 220)); d.rounded_rectangle(B(13, 38, 23, 62), 36, fill=(140, 48, 44)); d.rectangle(B(16, 41, 20, 46), fill=PANE); d.ellipse(B(27, 38, 31, 43), fill=(255, 236, 170))
save("cottage.ci4", quant(im.resize((64, 64), Image.BOX), 16))
im = Image.new("RGB", (32 * K, 32 * K), (90, 84, 88)); d = ImageDraw.Draw(im)       # roof tiles, 4 x 4 m
for row in range(8):
    for x in range(-1, 9): k = rng.uniform(.78, 1.12); d.rounded_rectangle(B(x * 4 + row % 2 * 2 + .2, row * 4 - 2, x * 4 + row % 2 * 2 + 3.8, row * 4 + 3.6), 18, fill=tuple(int(v * k) for v in (208, 200, 200)))
save("tiles.ci4", quant(im.resize((32, 32), Image.BOX), 16))
im = Image.new("RGB", (32 * K, 32 * K), (62, 60, 66)); d = ImageDraw.Draw(im)       # a dry stone wall, 4 x 1.1 m, with its capping
for row in range(5):
    x = -3 + row % 2 * 3.0
    while x < 32: w = [6.0, 8.0, 7.0][int(rng.integers(3))]; k = rng.uniform(.75, 1.15); d.rounded_rectangle(B(x + .4, 7.4 + row * 5, x + w - .4, 7.4 + row * 5 + 4.4), 16, fill=tuple(int(v * k) for v in (150, 144, 146))); x += w
d.rectangle(B(0, 0, 32, 6.4), fill=(196, 192, 190)); [d.rectangle(B(x, 0, x + .8, 6.4), fill=(120, 116, 118)) for x in (0, 16)]
save("stone.ci4", quant(im.resize((32, 32), Image.BOX), 16))
im = Image.new("RGBA", (32 * K, 64 * K), (0, 0, 0, 0)); d = ImageDraw.Draw(im); d.rectangle(B(14.6, 52, 17.4, 64), fill=(52, 38, 32, 255))       # a pine
for k in range(8):
    y, w = 57 - k * 7.3, 15.5 - k * 1.75; c = (int(26 + k * 4), int(66 + k * 7), int(52 + k * 4), 255)
    d.polygon([(int((16 + x * w) * K), int((y + q) * K)) for x, q in ((0, -15), (.5, -4), (1, 1), (.72, .4), (.55, 2.4), (.3, .8), (.05, 3), (-.25, .8), (-.5, 2.6), (-.7, .4), (-1, 1), (-.5, -4))], fill=c)
save("pine.ci4", quant(im.resize((32, 64), Image.BOX), 16, True))
def t_peak(d, B, car): d.polygon([(q * 12, r * 12) for q, r in ((5, 30), (17, 16), (23, 23), (27, 19), (35, 30))], fill=(90, 110, 150)); d.polygon([(q * 12, r * 12) for q, r in ((13.6, 20), (17, 16), (20, 19.6), (17, 21))], fill=(250, 250, 255)); car(35, 19, (230, 60, 40))
def t_vista(d, B, car): car(5, 20, (230, 230, 236)); car(22, 21, (200, 30, 40)); car(38, 20, (40, 60, 120))
def t_vine(d, B, car): d.rectangle(B(7, 18, 24, 19.4), fill=(60, 180, 90)); d.rectangle(B(9, 19, 10.4, 25), fill=(60, 60, 70)); d.rectangle(B(20, 19, 21.4, 25), fill=(60, 60, 70)); car(31, 20, (90, 190, 110))
def t_lacquer(d, B, car): [d.ellipse(B(6 + k * 8, 18, 13 + k * 8, 25), fill=c) for k, c in enumerate(((190, 30, 40), (230, 170, 50), (30, 60, 130)))]; car(33, 19, (150, 20, 34))
def t_owl(d, B, car): t_audio(d, B, car); d.ellipse(B(28, 15, 31, 18), fill=(255, 220, 80)); d.ellipse(B(33, 15, 36, 18), fill=(255, 220, 80))
shopfront("peak", "PEAK POWER", (30, 60, 110), (255, 255, 255), (150, 200, 255), (200, 206, 220), t_peak)
shopfront("vista", "VISTA AUTO", (120, 24, 34), (255, 236, 200), (255, 190, 110), (220, 210, 196), t_vista)
shopfront("vine", "VINE & CO", (24, 84, 48), (236, 255, 220), (150, 230, 130), (206, 210, 190), t_vine)
shopfront("lacquer", "LACQUER", (96, 12, 24), (255, 214, 120), (255, 180, 70), (214, 196, 180), t_lacquer)
shopfront("owl", "NIGHT OWL", (28, 24, 70), (255, 220, 90), (130, 120, 255), (96, 90, 140), t_owl)
shopfront("barn", "DYNO BARN", (150, 44, 24), (255, 244, 220), (255, 200, 150), (206, 190, 170), t_tuner)

# ---------------------------------------------------------------- the highway: half of a carriageway of three lanes, and the green signs over it
road("hway", [(15, 18, "dash"), (51, 54, "solid")], 71)
K = 8; im = Image.new("RGB", (64 * K, 64 * K)); d = ImageDraw.Draw(im)
for n, (s, bg) in enumerate((("DOWNTOWN", (8, 96, 62)), ("BRIDGE", (8, 96, 62)), ("AIRPORT", (20, 70, 170)), ("EXIT", (8, 96, 62)))):
    y = 16 * n * K; d.rectangle([0, y, 64 * K, y + 16 * K - 1], fill=bg); d.rounded_rectangle([K, y + K, 63 * K, y + 15 * K], 2 * K, outline=(235, 240, 238), width=K); text(d, ((4 if n < 3 else 3) * K, y + 3 * K, (60 if n < 3 else 36) * K, y + 13 * K), s, (250, 252, 250), 100)
    if n == 3: d.polygon([(q * K, y + r * K) for q, r in ((41, 13), (52, 5), (47.5, 4.5), (59, 3), (57.5, 12), (55.5, 7.6), (45.5, 13))], fill=(255, 220, 70))
save("signs.ci4", quant(im.resize((64, 64), Image.LANCZOS), 16))
im = Image.new("RGB", (64 * K, 32 * K)); d = ImageDraw.Draw(im)                  # and over the two ways out of the city to it
for n, s in enumerate(("HIGHWAY", "RING")):
    y = 16 * n * K; d.rectangle([0, y, 64 * K, y + 16 * K - 1], fill=(8, 96, 62)); d.rounded_rectangle([K, y + K, 63 * K, y + 15 * K], 2 * K, outline=(235, 240, 238), width=K); text(d, (4 * K, y + 3 * K, (60 if n == 0 else 32) * K, y + 13 * K), s, (245, 248, 246), 90)
    if n: d.rounded_rectangle([36 * K, y + 3 * K, 59 * K, y + 13 * K], 2 * K, fill=(250, 220, 90)); text(d, (39 * K, y + 4 * K, 56 * K, y + 12 * K), "64", (20, 24, 30), 90)
save("ways.ci4", quant(im.resize((64, 32), Image.LANCZOS), 16))

# ---------------------------------------------------------------- the airport: slabs of concrete, the lit hall of the terminal (16 x 8 m), a hangar's front and side, signs, an airliner's side
i, a = asphalt(32, 32, 81); i = i + 34; i[:1] = 70; i[:, :1] = 70; i[1:2] += 16; a = np.clip(a + 26, 0, 255); save("apron.ia8", ia(i, a))
K = 8; im = Image.new("RGB", (64 * K, 32 * K), (196, 168, 118)); d = ImageDraw.Draw(im); d.rectangle([0, 0, 64 * K, 3 * K], fill=(70, 78, 96)); d.rectangle([0, 3 * K, 64 * K, 9 * K], fill=(255, 226, 164)); d.rectangle([0, 25 * K, 64 * K, 32 * K], fill=(120, 100, 84)); [d.rectangle([x * K, 4 * K, (x + 5) * K, 5 * K], fill=(255, 250, 226)) for x in range(2, 64, 10)]
d.rectangle([6 * K, 11 * K, 26 * K, 16 * K], fill=(16, 22, 48)); [d.rectangle([8 * K, y * K, (24 - 4 * (y % 3)) * K, y * K + K // 2], fill=c) for y, c in ((12, (255, 200, 60)), (13, (120, 230, 255)), (14, (255, 200, 60)))]
for x, c in ((9, (190, 60, 60)), (14, (60, 90, 160)), (21, (50, 50, 60)), (35, (220, 220, 224)), (41, (60, 130, 90)), (46, (90, 60, 110)), (55, (200, 150, 60)), (59, (40, 44, 60))): d.rectangle([x * K, 19 * K, (x + 2.6) * K, 26 * K], fill=c); d.rectangle([(x + .6) * K, 17 * K, (x + 2) * K, 19 * K], fill=(210, 160, 124)); d.rectangle([(x + .3) * K, 26 * K, (x + 2.3) * K, 29 * K], fill=(36, 36, 48))
[d.rectangle([x * K, 0, (x + 1) * K - 1, 32 * K], fill=(54, 62, 80)) for x in range(0, 64, 8)]; d.rectangle([0, 30 * K, 64 * K, 32 * K], fill=(58, 60, 72)); save("terminal.ci8", im.resize((64, 32), Image.LANCZOS).quantize(200, dither=0).convert("RGB"))
im = Image.new("RGB", (64 * K, 64 * K), (96, 106, 124)); d = ImageDraw.Draw(im); [d.rectangle([x * K, 0, (x + 1) * K - 1, 64 * K], fill=(80, 90, 108)) for x in range(0, 64, 2)]
d.rectangle([0, 0, 64 * K, 5 * K], fill=(60, 74, 104)); d.rectangle([4 * K, 7 * K, 60 * K, 32 * K], fill=(255, 220, 150)); d.rectangle([4 * K, 7 * K, 60 * K, 9 * K], fill=(255, 246, 214)); d.rectangle([4 * K, 27 * K, 60 * K, 32 * K], fill=(150, 130, 104)); d.ellipse([24 * K, 13 * K, 40 * K, 26 * K], fill=(236, 238, 244)); d.rectangle([10 * K, 22 * K, 54 * K, 23 * K], fill=(196, 200, 210)); d.rectangle([31 * K, 9 * K, 33 * K, 15 * K], fill=(40, 110, 220)); d.rectangle([27 * K, 16 * K, 37 * K, 18 * K], fill=(30, 40, 60)); [d.ellipse([x * K, 22 * K, (x + 4) * K, 26 * K], fill=(70, 76, 92)) for x in (15, 45)]
[d.rectangle([a_ * K, 6 * K, (a_ + 8) * K, 32 * K], fill=(118, 130, 150), outline=(70, 80, 98), width=K // 2) for a_ in (0, 56)]; [d.rectangle([x * K, 38 * K, (x + 5) * K, 42 * K], fill=(255, 226, 150)) for x in (6, 22, 38, 54)]; d.rectangle([0, 58 * K, 64 * K, 64 * K], fill=(66, 72, 86)); save("hangar.ci4", quant(im.resize((64, 64), Image.BOX), 16))
im = Image.new("RGB", (64 * K, 64 * K)); d = ImageDraw.Draw(im)
for n, (s, bg, ink) in enumerate((("TERMINAL", (250, 200, 40), (20, 20, 26)), ("SPEEDWAY", (190, 30, 44), (255, 255, 255)), ("DRAG STRIP", (24, 26, 34), (255, 206, 60)), ("HIGHWAY", (8, 96, 62), (250, 252, 250)))): y = 16 * n * K; d.rectangle([0, y, 64 * K, y + 16 * K - 1], fill=bg); d.rounded_rectangle([K, y + K, 63 * K, y + 15 * K], 2 * K, outline=ink, width=K // 2); text(d, (4 * K, y + 3 * K, 60 * K, y + 13 * K), s, ink, 100)
save("airsigns.ci4", quant(im.resize((64, 64), Image.LANCZOS), 16))
g = np.zeros((32, 64, 3)); g[:] = (238, 240, 246); g[9:13, 2::5] = (255, 226, 150); g[9:13, 3::5] = (255, 226, 150); g[8:9] = (206, 210, 222); g[17:21] = (150, 154, 166); g[21:] = (188, 192, 204); save("plane.ci4", quant(Image.fromarray(g.astype(np.uint8)), 16))

# ---------------------------------------------------------------- the drift grounds: the garage's signs, 32 x 16 each, and the side, doors and plain steel of a container, to be tinted
im = Image.new("RGB", (64 * K, 64 * K)); d = ImageDraw.Draw(im); BLUE, GREEN, RED, AMBER = (24, 70, 190), (10, 120, 70), (190, 34, 44), (250, 196, 40)
def arrow(x, y, up, c): d.polygon([((x + q) * K, (y + (r if up else 10 - r)) * K) for q, r in ((4, 0), (8.5, 4.5), (5.6, 4.5), (5.6, 10), (2.4, 10), (2.4, 4.5), (-.5, 4.5))], fill=c)
for n, (s, bg, ink) in enumerate((("P1", BLUE, (255, 255, 255)), ("P2", BLUE, (255, 255, 255)), ("P3", BLUE, (255, 255, 255)), ("ROOF", BLUE, (255, 255, 255)), ("UP", GREEN, (255, 255, 255)), ("DOWN", RED, (255, 255, 255)), ("EXIT", GREEN, (255, 255, 255)), ("3.2 M", AMBER, (20, 20, 26)))):
    x, y = n % 2 * 32, n // 2 * 16; d.rectangle([x * K, y * K, (x + 32) * K, (y + 16) * K], fill=bg); d.rounded_rectangle([(x + 1) * K, (y + 1) * K, (x + 31) * K, (y + 15) * K], 2 * K, outline=ink, width=K // 2)
    way = s in ("UP", "DOWN"); text(d, ((x + 3) * K, (y + 3) * K, (x + (20 if way else 29)) * K, (y + 13) * K), s, ink, 110)
    if way: arrow(x + 21, y + 3, s == "UP", ink)
save("park.ci4", quant(im.resize((64, 64), Image.LANCZOS), 16))
im = Image.new("RGB", (64 * K, 64 * K), (206, 206, 206)); d = ImageDraw.Draw(im)
for x in range(0, 64, 2): d.rectangle([x * K, 0, (x + .9) * K, 64 * K], fill=(158, 158, 158))
for a, b, c, e in ((0, 0, 64, 32), (0, 32, 32, 64), (32, 32, 64, 64)): d.rectangle([a * K, b * K, c * K, e * K], outline=(112, 112, 112), width=int(1.5 * K))
d.rectangle([12 * K, 9 * K, 52 * K, 22 * K], fill=(182, 182, 182)); text(d, (14 * K, 10 * K, 50 * K, 21 * K), "KAZURA", (255, 255, 255), 120)
d.rectangle([1.5 * K, 33.5 * K, 30.5 * K, 62.5 * K], fill=(190, 190, 190)); d.rectangle([15.5 * K, 33 * K, 16.5 * K, 63 * K], fill=(96, 96, 96))
for x in (6, 11, 20.5, 25.5): d.rectangle([x * K, 34 * K, (x + .9) * K, 62 * K], fill=(240, 240, 240))
save("crate.ci4", quant(im.resize((64, 64), Image.BOX), 16))

# ---- over the way into a parking garage: a white P in its blue square, and the word
K = 8; im = Image.new("RGB", (64 * K, 16 * K), (18, 44, 112)); d = ImageDraw.Draw(im); d.rounded_rectangle([K, K, 15 * K, 15 * K], 2 * K, fill=(40, 120, 255)); text(d, (3 * K, 2 * K, 13 * K, 14 * K), "P", (255, 255, 255), 120); text(d, (17 * K, 3 * K, 63 * K, 13 * K), "PARKING", (225, 240, 255), 100)
save("parking.ci4", quant(im.resize((64, 16), Image.LANCZOS), 16))

# ---------------------------------------------------------------- what the shops fit: lamps 64x64 (LAMP in car_parts.py): four heads, then four tails; carbon; eight rims, four to a picture
K = 8; im = Image.new("RGB", (64 * K, 64 * K), (10, 10, 13)); d = ImageDraw.Draw(im)
def R(x, y, w, h, c): d.rectangle([x * K, y * K, (x + w) * K - 1, (y + h) * K - 1], fill=c)
def ball(x, y, r, c, o=None, w=0): d.ellipse([(x - r) * K, (y - r) * K, (x + r) * K, (y + r) * K], fill=c, outline=o, width=w)
W, GL, CH, BK = (255, 255, 250), (150, 175, 205), (96, 102, 116), (16, 17, 22)
R(0, 0, 32, 16, BK); [(ball(x, 8, 6, CH), ball(x, 8, 4.6, BK), ball(x, 8, 3.6, W)) for x in (9, 23)]                                             # projectors
R(32, 0, 32, 16, BK); [(ball(x, 8, 6.6, W), ball(x, 8, 4.8, BK), ball(x, 8, 2.8, GL)) for x in (41, 55)]                                           # rings
R(0, 16, 32, 16, BK); d.polygon([(1 * K, 27 * K), (31 * K, 29 * K), (31 * K, 26 * K), (12 * K, 24 * K), (1 * K, 19 * K)], fill=W); [ball(x, 21, 1.6, GL) for x in (16, 21, 26)]      # a blade of light
R(32, 16, 32, 16, (40, 42, 52)); [(ball(x, 24, 5.6, CH), ball(x, 24, 3.4, W)) for x in (41, 55)]; [R(32, y, 32, 1, (70, 74, 88)) for y in (17, 30)]                # smoked glass
RD, HOT, DK = (190, 14, 18), (255, 84, 60), (70, 6, 10)
R(0, 32, 32, 16, BK); [(ball(x, 40, 6.6, RD), ball(x, 40, 3.6, HOT)) for x in (8.5, 23.5)]                                                       # two rounds
R(32, 32, 32, 16, DK); R(33, 34, 30, 4, HOT); R(33, 42, 30, 4, HOT); R(33, 34, 4, 12, HOT)                                                     # a bar of light
R(0, 48, 32, 16, (176, 182, 196)); [(ball(x, 56, 5.4, CH), ball(x, 56, 4.2, RD), ball(x, 56, 1.8, HOT)) for x in (9, 23)]                             # clear glass
R(32, 48, 32, 16, (26, 10, 14)); [R(34 + 5 * k, 50, 3, 12, RD if k % 2 else HOT) for k in range(6)]                                             # smoked, with ribs
save("lamps.ci4", quant(im.resize((64, 64), Image.BOX), 16))

g = np.zeros((32, 32, 3)); y, x = np.mgrid[0:32, 0:32]; twill = (x + y) % 4 < 2; warp = x % 2 == 0
g[:] = (40, 42, 50); g[twill] = (72, 76, 88); g[twill & warp] = (82, 87, 100); g[~twill & warp] = (33, 35, 42)
g *= (1 + .22 * np.sin((x + y) * np.pi / 16))[:, :, None]; save("carbon.ci4", quant(Image.fromarray(np.clip(g, 0, 255).astype(np.uint8)), 16))

def rims(name, which):
    K = 12; im = Image.new("RGB", (64 * K, 64 * K), (15, 15, 17)); d = ImageDraw.Draw(im); S, L, B, H = (200, 206, 218), (232, 236, 244), (22, 22, 27), (120, 126, 140)
    for n, k in enumerate(which):
        cx, cy = 16 + 32 * (n & 1), 16 + 32 * (n >> 1); o = lambda r, c: d.ellipse([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], fill=c)
        def arm(a, r0, r1, w0, w1, c=S, bend=0): p, q, e = np.array([np.cos(a), np.sin(a)]), np.array([-np.sin(a), np.cos(a)]), np.array([np.cos(a + bend), np.sin(a + bend)]); f = np.array([-e[1], e[0]]); d.polygon([tuple((np.array([cx, cy]) + v) * K) for v in (p * r0 + q * w0, e * r1 + f * w1, e * r1 - f * w1, p * r0 - q * w0)], fill=c)
        A = lambda m, off=0: [2 * np.pi * i / m + off for i in range(m)]
        o(15, (30, 30, 33)); o(12.6, L); o(11.2, B)
        if k == 0: [arm(a, 0, 11.6, 1.9, 1.3) for a in A(6)]; o(2.8, H)                                          # six spokes
        if k == 1: o(11.2, S); o(9.6, B); [arm(a + s * .16, 1, 11, .75, .75) for a in A(5) for s in (-1, 1)]; o(3, S); o(1.6, H)          # five pairs
        if k == 2: [arm(a + s, 2, 11.6, .55, .5, S, s * 1.5) for a in A(8) for s in (-.12, .12)]; o(3.4, S); o(2, H)                 # mesh
        if k == 3: o(11.4, S); [d.ellipse([(cx + 7.4 * np.cos(a) - 1.7) * K, (cy + 7.4 * np.sin(a) - 1.7) * K, (cx + 7.4 * np.cos(a) + 1.7) * K, (cy + 7.4 * np.sin(a) + 1.7) * K], fill=B) for a in A(8)]; o(3.2, H)      # a dish with holes
        if k == 4: [arm(a, 0, 11.6, 1.6, 3.4) for a in A(4, .4)]; o(3.4, L); o(1.8, H)                                   # four blades
        if k == 5: [arm(a, 1, 11.6, .9, .8) for a in A(12)]; o(3.4, S); o(1.8, H)                                   # twelve spokes
        if k == 6: [arm(a, 1.5, 11.6, 1.6, 2.0, S, .55) for a in A(7)]; o(3, L); o(1.7, H)                               # a turbine
        if k == 7: [arm(a, 0, 11.6, 1.3, 3.2) for a in A(5, .3)]; [arm(a, 5, 11, .1, 1.5, B) for a in A(5, .3)]; o(2.6, H)      # five split spokes
    save(name + ".ci4", quant(im.resize((64, 64), Image.BOX), 16))
rims("rimsa", range(4)); rims("rimsb", range(4, 8))

# ---- the four shops inside the city's buildings: their names, 64 x 16 each, and what hangs on their walls, 32 x 32 each
im = Image.new("RGB", (256, 256)); d = ImageDraw.Draw(im); FN = os.path.join(ROOT, "assets/fonts/SairaStencilOne-Regular.ttf")
for k, (n, bg, fg) in enumerate((("BLACKWEAVE", (20, 22, 28), (210, 220, 240)), ("DEEP DISH", (62, 40, 8), (255, 214, 120)), ("HIGH BEAM", (8, 34, 58), (150, 236, 255)), ("LOW SOCIETY", (16, 44, 14), (160, 255, 100)))):
    d.rectangle([0, k * 64, 255, k * 64 + 63], fill=bg); d.rectangle([3, k * 64 + 4, 252, k * 64 + 59], outline=fg, width=4); s = 48
    while d.textlength(n, font=ImageFont.truetype(FN, s)) > 228: s -= 1
    d.text((128, k * 64 + 32), n, font=ImageFont.truetype(FN, s), fill=fg, anchor="mm")
save("yardsign.ci4", quant(im.resize((64, 64), Image.LANCZOS), 16))
im = Image.new("RGB", (256, 256), (52, 54, 64)); d = ImageDraw.Draw(im)
for x in (0, 128):
    for y in (0, 128): d.rectangle([x, y, x + 127, y + 127], outline=(30, 31, 38), width=5)
for y in range(16, 112, 12):
    for x in range(12, 118, 12): d.ellipse([x, y, x + 4, y + 4], fill=(38, 39, 47))
for x, c in ((14, (24, 25, 30)), (68, (206, 60, 36))): d.polygon([(x, 108), (x + 6, 22), (x + 40, 22), (x + 46, 108)], fill=c, outline=(200, 205, 216)); d.line([(x + 14, 60), (x + 32, 60)], fill=(200, 205, 216), width=4); d.line([(x + 13, 72), (x + 33, 72)], fill=(200, 205, 216), width=4)
for x, y in ((160, 32), (224, 32), (160, 96), (224, 96)):
    d.ellipse([x - 25, y - 25, x + 25, y + 25], fill=(20, 20, 24)); d.ellipse([x - 19, y - 19, x + 19, y + 19], fill=(226, 190, 100) if (x + y) % 128 else (206, 212, 224)); [d.line([(x, y), (x + 19 * np.sin(a), y - 19 * np.cos(a))], fill=(40, 40, 48), width=5) for a in np.arange(5) * 1.2566]
for x, y, c in ((12, 146, (225, 240, 255)), (70, 146, (110, 180, 255)), (12, 202, (255, 60, 44)), (70, 202, (255, 176, 50))): d.rounded_rectangle([x, y, x + 46, y + 32], 9, fill=(16, 17, 22), outline=(200, 205, 216), width=3); d.ellipse([x + 11, y + 4, x + 35, y + 28], fill=c)
for x in (146, 196): d.rounded_rectangle([x, 176, x + 38, 238], 6, fill=(150, 156, 170)); d.rectangle([x + 13, 146, x + 25, 178], fill=(226, 230, 240)); d.rectangle([x, 194, x + 38, 204], fill=(130, 220, 70))
save("wares.ci4", quant(im.resize((64, 64), Image.LANCZOS), 16))
