"""The speedometer's pictures: python3 tools/dial.py writes source/dial.h (16 colours, 8x8 tiles)"""
import math, os
from PIL import Image, ImageDraw, ImageFont
K = 8; PAL = [(0,0,0), (14,14,26), (40,44,70), (70,76,110), (120,128,160), (180,186,210), (255,255,255), (30,90,140), (88,190,255), (50,130,195), (255,48,56), (150,30,44), (255,120,40), (160,70,40), (90,26,40), (30,32,52)]
F = lambda s: ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", s)
def tiles(im, cells):       # cells: the 64x64 (or 16x16) sprites, left to right, top to bottom
    out = []
    px = im.load(); size = cells[0][2]
    for cx, cy, _ in cells:
        for ty in range(0, size, 8):
            for tx in range(0, size, 8):
                for y in range(8):
                    w = 0
                    for x in range(8):
                        r, g, b, a = px[cx + tx + x, cy + ty + y]
                        c = 0 if a < 128 else min(range(1, 16), key=lambda i: sum((p - q) ** 2 for p, q in zip(PAL[i], (r, g, b))))
                        w |= c << (4 * x)
                    out.append(w)
    return out
def ang(v): return math.radians(225 - 270 * v / 240)
S = 128 * K; M = S / 2; im = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im); P = lambda r, a: (M + r * K * math.cos(a), M - r * K * math.sin(a))
d.ellipse([M - 44 * K, M - 44 * K, M + 44 * K, M + 44 * K], fill=PAL[1] + (255,))
for lo, hi, c in ((0, 180, PAL[8]), (180, 240, PAL[10])): d.arc([M - 43 * K, M - 43 * K, M + 43 * K, M + 43 * K], -math.degrees(ang(lo)), -math.degrees(ang(hi)), fill=c + (255,), width=2 * K)
for v in range(0, 241, 10): big = v % 40 == 0; d.line([P(41, ang(v)), P(35 if big else 38, ang(v))], fill=(PAL[10] if v >= 180 else PAL[6 if big else 4]) + (255,), width=int((1.8 if big else 1) * K))
im = im.resize((128, 128), Image.BOX); d = ImageDraw.Draw(im); d.fontmode = "1"
for v in range(40, 201, 40): a = ang(v); d.text((64 + 27 * math.cos(a), 64 - 27 * math.sin(a)), str(v), font=F(9), anchor="mm", fill=(PAL[10] if v >= 180 else PAL[5]) + (255,))
face = tiles(im, [(0, 0, 64), (64, 0, 64), (0, 64, 64), (64, 64, 64)])
n = Image.new("RGBA", (64 * K,) * 2, (0, 0, 0, 0)); d = ImageDraw.Draw(n); c = 32 * K; d.polygon([(c - 2 * K, c + 5 * K), (c + 2 * K, c + 5 * K), (c + .7 * K, 1 * K), (c - .7 * K, 1 * K)], fill=PAL[12] + (255,)); d.ellipse([c - 4 * K, c - 4 * K, c + 4 * K, c + 4 * K], fill=PAL[3] + (255,))
needle = tiles(n.resize((64, 64), Image.BOX), [(0, 0, 64)])
digit = []
for k in range(10): g = Image.new("RGBA", (16, 16), (0, 0, 0, 0)); d = ImageDraw.Draw(g); d.fontmode = "1"; d.text((8, 8), str(k), font=F(15), anchor="mm", fill=(255, 255, 255, 255)); digit += tiles(g, [(0, 0, 16)])
with open(os.path.dirname(os.path.abspath(__file__)) + "/../source/dial.h", "w") as f:
    f.write("/* made by tools/dial.py */\n"); f.write("static const u16 DIAL_PAL[16] = { %s };\n" % ", ".join("0x%04x" % (r >> 3 | g >> 3 << 5 | b >> 3 << 10) for r, g, b in PAL))
    for name, t in (("FACE", face), ("NEEDLE", needle), ("DIGIT", digit)): f.write("static const u32 DIAL_%s[%d] = { %s };\n" % (name, len(t), ",".join("0x%x" % v for v in t)))
