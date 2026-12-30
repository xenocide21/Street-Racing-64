#!/usr/bin/env python3
"""The trailer's cover picture, 1920x1080: one picture of the game, the logo, one line.
python3 cover.py FOLDER out.jpg [source second]"""
import os, sys
import film
from film import *
FOLDER, OUT = sys.argv[1:3]; SRC, AT = (sys.argv[3], float(sys.argv[4])) if len(sys.argv) > 4 else ("hwy:2", 12.0)
film.DIR = FOLDER; W, H = 1920, 1080; F = Film("cover", W, H, 1, [(0, "black", 0)], [], None); UP = 14           # 240ths of the game's picture that the frame is moved up, for more sky
fr = F.cut_frames(int(SRC) if SRC.isdigit() else SRC, AT, 0, 1)[0]
im = ImageEnhance.Color(ImageEnhance.Contrast(F.crop(fr, W, H, 1.0, 0, -UP).filter(ImageFilter.UnsharpMask(3, 60, 2)).point(F.LIFT)).enhance(1.15)).enhance(1.3)
glow = im.resize((W // 4, H // 4), Image.BILINEAR).point(lambda v: max(0, v - 150) * 2).filter(ImageFilter.GaussianBlur(9)).resize((W, H), Image.BICUBIC)      # the lights shine
im = ImageChops.screen(im, glow.point(lambda v: int(v * .5)))
g = Image.linear_gradient("L").resize((W, H)); im.paste((10, 3, 30), (0, 0), g.point(lambda v: max(0, int((105 - v) * 1.7)))); im.paste((8, 3, 24), (0, 0), g.point(lambda v: max(0, int((v - 185) * 3))))
logo = Image.open(FOLDER + "/logo.png").convert("RGBA"); logo = logo.crop(logo.getchannel("A").getbbox()); w = 900; logo = logo.resize((w, int(logo.height * w / logo.width)), Image.LANCZOS)
at = ((W - w) // 2, 26); sh = Image.new("L", (W, H)); sh.paste(logo.getchannel("A"), at); sh = sh.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(22)).point(lambda v: min(255, int(v * 1.5)))
im.paste((8, 3, 24), (0, 0), sh); im.paste(logo, at, logo)
F.put(im, F.headline("THE CITY IS YOURS", 104), W // 2 - 20, 965)
im.save(OUT, quality=94); print(OUT, os.path.getsize(OUT))
