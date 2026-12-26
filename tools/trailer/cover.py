#!/usr/bin/env python3
"""The trailer's cover picture, 1920x1080: a car in the air, cut out of take 56, before the empty street of the same take.
python3 cover.py FOLDER out.jpg"""
import os, sys
FOLDER, OUT = sys.argv[1:3]; sys.argv = ["edit.py", FOLDER]; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import edit
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter
W, H = 1920, 1080
def frame(k): p, i, _, _ = edit.TAKES[56]; return edit.screen(edit.frames(p, i + k, 1)[0], 1280, 960)
def layer(): return Image.new("RGBA", (W, H))
def under(img, mask, colour, at): img.paste(colour, at, mask)

# the street, rushing towards us
bg = frame(12).crop((0, 60, 1280, 780)).resize((W, H), Image.BICUBIC); cx, cy = 1180, 470; acc = bg
for k in range(1, 9):
    z = 1 + k * .009; b = (cx - cx / z, cy - cy / z, cx + (W - cx) / z, cy + (H - cy) / z); acc = Image.blend(acc, bg.resize((W, H), Image.BILINEAR, box=b), 1 / (k + 1))
bg = ImageEnhance.Brightness(ImageEnhance.Color(acc).enhance(1.7)).enhance(1.0)
glow = Image.new("L", (W // 8, H // 8)); ImageDraw.Draw(glow).ellipse([80, 15, 225, 110], fill=120); glow = glow.filter(ImageFilter.GaussianBlur(20)).resize((W, H), Image.BICUBIC)
bg = Image.composite(ImageChops.screen(bg, Image.new("RGB", (W, H), (255, 60, 150))), bg, glow)
dark = Image.linear_gradient("L").resize((W, H)).point(lambda v: max(0, int((110 - v) * 1.7))); bg.paste((14, 4, 40), (0, 0), dark)

# the car: its outline in frame 93, traced by eye
OUTLINE = [(70, 252), (100, 245), (150, 250), (185, 215), (240, 185), (295, 168), (340, 168), (375, 182), (412, 202), (470, 188), (510, 177), (560, 185), (600, 198), (650, 218), (675, 233), (682, 262), (677, 298), (650, 305), (610, 306), (606, 330), (590, 352), (565, 366), (540, 364), (515, 350), (500, 337), (470, 340), (440, 350), (410, 350), (300, 368), (230, 379), (170, 379), (110, 373), (78, 373), (74, 330), (72, 285), (98, 266), (72, 262)]
src = frame(93).crop((480, 60, 1240, 500)); m = Image.new("L", (3040, 1760)); ImageDraw.Draw(m).polygon([(x * 4, y * 4) for x, y in OUTLINE], fill=255); m = m.resize(src.size, Image.LANCZOS)
src = src.resize((1520, 880), Image.BICUBIC).filter(ImageFilter.MedianFilter(9)).resize(src.size, Image.LANCZOS)      # rounds off the steps
car = ImageEnhance.Color(ImageEnhance.Contrast(ImageEnhance.Brightness(src).enhance(1.3)).enhance(1.12)).enhance(1.5); car.putalpha(m.filter(ImageFilter.MinFilter(5)))
s = 1.72; car = car.resize((int(car.width * s), int(car.height * s)), Image.BICUBIC).rotate(7, Image.BICUBIC, expand=True)
L = layer(); L.paste(car, (600, 238), car); A = L.getchannel("A")
halo = A.filter(ImageFilter.MaxFilter(25)).filter(ImageFilter.GaussianBlur(34)).point(lambda v: min(255, int(v * 1.5))); bg.paste((255, 225, 120), (0, 0), halo)
edge = A.resize((W // 2, H // 2)).filter(ImageFilter.MaxFilter(9)).resize((W, H), Image.BILINEAR); bg.paste((255, 255, 255), (0, 0), edge); bg.paste(L, (0, 0), L)
lamp = Image.new("L", (W, H)); d = ImageDraw.Draw(lamp); x, y = LAMP = (1700, 660); d.ellipse([x - 70, y - 60, x + 70, y + 60], fill=255); lamp = lamp.filter(ImageFilter.GaussianBlur(38)); bg = ImageChops.screen(bg, Image.merge("RGB", [lamp, lamp.point(lambda v: int(v * .95)), lamp.point(lambda v: int(v * .75))]))

# the words
def headline(s, size, fill, at, turn):
    global bg
    f = edit.font(edit.HEAD, size); w = int(f.getlength(s)); m = Image.new("L", (w + 260, int(size * 1.7))); ImageDraw.Draw(m).text((110, int(size * 1.25)), s, font=f, fill=255, anchor="ls")
    m = m.transform(m.size, Image.AFFINE, (1, .16, -.16 * size, 0, 1, 0), Image.BICUBIC).rotate(turn, Image.BICUBIC, expand=True); r = max(3, size // 26) | 1
    fat = m
    for _ in range(3): fat = fat.filter(ImageFilter.MaxFilter(r))
    for k in range(size // 14, -1, -2): bg.paste((10, 4, 26), (at[0] + k, at[1] + k), fat)
    bg.paste(fill, at, m)
headline("THIS IS", 180, (255, 255, 255), (-50, -50), 3)
headline("N64?!", 380, (255, 222, 30), (-60, 40), 3)
# an arrow, as there has to be one
a = Image.new("L", (W, H)); d = ImageDraw.Draw(a); C = [(250 + 330 * t, 975 - 20 * t - 125 * t * t) for t in (k / 40 for k in range(41))]; [d.ellipse([x - 24 - 8 * i / 40, y - 24 - 8 * i / 40, x + 24 + 8 * i / 40, y + 24 + 8 * i / 40], fill=255) for i, (x, y) in enumerate(C)]; d.polygon([(735, 735), (655, 925), (520, 745)], fill=255)
fat = a
for _ in range(2): fat = fat.filter(ImageFilter.MaxFilter(11))
bg.paste((255, 255, 255), (0, 0), fat); bg.paste((240, 20, 40), (0, 0), a)
bg.save(OUT, quality=93); print(OUT, os.path.getsize(OUT))
