#!/usr/bin/env python3
"""A cover for each short, 1080x1920: one moment of the game, two big lines, the logo.
python3 covers.py FOLDER [NAME ...]        into FOLDER/covers; texts stay clear of the top 180 and the bottom 330 lines, where apps put their own"""
import os, sys
import film
from film import *

W, H = 1080, 1920; film.DIR = sys.argv[1]; F = Film("covers", W, H, 1, [(0, "black", 0)], [], None)
def shot(src, at, w=W, h=H, zoom=1.0, cx=0, cy=0, only=None):
    """a sharpened, brighter crop of one picture, lights shining"""
    im = F.crop(F.cut_frames(src, at, 0, 1, only)[0], w, h, zoom, cx, cy)
    im = ImageEnhance.Color(ImageEnhance.Contrast(im.filter(ImageFilter.UnsharpMask(3, 60, 2)).point(F.LIFT)).enhance(1.15)).enhance(1.35)
    g = im.resize((w // 4, h // 4), Image.BILINEAR).point(lambda v: max(0, v - 150) * 2).filter(ImageFilter.GaussianBlur(9)).resize((w, h), Image.BICUBIC); return ImageChops.screen(im, g.point(lambda v: int(v * .45)))
def shade(im, top=1.0, bottom=1.0):
    g = Image.linear_gradient("L").resize((W, H)); im.paste((10, 3, 30), (0, 0), g.point(lambda v: int(max(0, min(200, (100 - v) * 2.6)) * top))); im.paste((8, 3, 24), (0, 0), g.point(lambda v: int(max(0, min(215, (v - 175) * 3.4)) * bottom))); return im
def title(im, a, b, y=360, size=230):
    """white line, golden line; as large as they fit"""
    p, q = F.fitting(a, size), F.fitting(b, size, GOLD); ha, hb = p.height / 1.9, q.height / 1.9; F.put(im, p, W // 2, y); F.put(im, q, W // 2, int(y + (ha + hb) / 2 * 1.02))
def logo(im, y=1500, w=560):
    p = Image.open(film.DIR + "/logo.png").convert("RGBA"); p = p.crop(p.getchannel("A").getbbox()); p = p.resize((w, p.height * w // p.width), Image.LANCZOS); at = ((W - w) // 2, y - p.height // 2)
    s = Image.new("L", im.size); s.paste(p.getchannel("A"), at); im.paste((8, 3, 24), (0, 0), s.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(20)).point(lambda v: min(255, int(v * 1.5)))); im.paste(p, at, p)

def cars():
    pick = (2, 14, 20, 27); n = len(pick); lean = 90; top, bottom = 560, 1440          # four of the thirty, in leaning strips
    h = (bottom - top) / n; im = shade(shot("morph0:26", 151 / 30 + (3 + pick[0] / 4 + .12) * BAR).filter(ImageFilter.GaussianBlur(24)))
    for k, j in enumerate(pick):
        s = shot("morph0:26", 151 / 30 + (3 + j / 4 + .12) * BAR, W, int(h) + lean, 1.0, 0, 4); y = int(top + k * h - lean / 2); m = Image.new("L", s.size); ImageDraw.Draw(m).polygon([(0, lean), (W, 0), (W, h - 10), (0, h + lean - 10)], fill=255); im.paste(s, (0, y), m)
    title(im, "30 CARS", "PICK YOURS", 290); logo(im, 1560, 520); return im
def home(): im = shade(shot("chase:9", 13.4, cx=20), bottom=.6); title(im, "YOU WON.", "NOW GET HOME."); logo(im, 1430); return im
def hop(): im = shade(shot("show:29", 4.6, zoom=1.15, cx=-24, cy=6)); title(im, "AN N64 GAME", "WITH HYDRAULICS"); logo(im); return im
def nine():
    im = Image.new("RGB", (W, H), (8, 3, 24)); c, top = W // 3, 560
    for k in range(9): x, y = k % 3 * c, top + k // 3 * 310; im.paste(shot(76 + k, 1.4, c - 8, 302, 1.0), (x + 4, y)); F.put(im, F.headline(str(k + 1), 110, GOLD), x + 62, y + 52)
    title(im, "WHICH ENGINE", "SOUNDS BEST?", 290); logo(im, 1620, 480); return im
def bowl(): im = shade(shot("derby:6", 7.3, zoom=1.25, cx=0, cy=20)); title(im, "8 CARS GO IN", "1 DRIVES OUT"); logo(im); return im
def twice():
    a, b = (shot(89, 1.2, cy=-10, only=d) for d in ("/s", "")); im = a.copy(); im.paste(b.crop((0, 0, W // 2, H)), (0, 0)); shade(im); d = ImageDraw.Draw(im, "RGBA"); d.rectangle([W // 2 - 5, 640, W // 2 + 5, 1330], fill=(255, 255, 255, 255))
    F.text(d, W // 4, 1290, "HD PICTURE", F.font(PIXEL, 60), GOLD + (255,), "ms"); F.text(d, W * 3 // 4, 1290, "ORIGINAL", F.font(PIXEL, 60), WHITE + (255,), "ms"); title(im, "SAME GAME.", "4X THE PICTURE."); logo(im); return im
def fowl(): im = shade(shot("fowlrun:27", 10.5, zoom=1.3, cx=8, cy=-24)); title(im, "THOSE USED", "TO BE CARS"); logo(im); return im
ALL = {"1-thirty-cars": cars, "2-now-get-home": home, "3-low-society": hop, "4-nine-engines": nine, "5-rust-bowl": bowl, "6-original-vs-hd": twice, "7-the-secret": fowl}
os.makedirs(film.DIR + "/covers", exist_ok=True)
for n, f in ALL.items():
    if len(sys.argv) < 3 or any(n.startswith(p) for p in sys.argv[2:]): o = f"{film.DIR}/covers/{n}.jpg"; f().save(o, quality=92); print(o, os.path.getsize(o))
