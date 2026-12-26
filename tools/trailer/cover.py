#!/usr/bin/env python3
"""The trailer's cover picture, 1920x1080: one picture of the game (take 40, the bridge; 58 70 is the neon street), the logo, one line.
python3 cover.py FOLDER out.jpg [take picture]"""
import os, sys
FOLDER, OUT, TAKE, PICTURE = sys.argv[1], sys.argv[2], *(map(int, sys.argv[3:5]) if len(sys.argv) > 4 else (40, 30))
sys.argv = ["edit.py", FOLDER]; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import edit
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter
W, H = 1920, 1080; UP = 14                      # lines of the game's picture that the frame is moved up, for more sky
p, i, _, _ = edit.TAKES[TAKE]; fr = edit.frames(p, i + PICTURE, 1)[0]
im = Image.fromarray(fr).filter(ImageFilter.GaussianBlur(.7)).resize((W, H), Image.BICUBIC, box=(9, 32.5 - UP, 631, 207.5 - UP)).filter(ImageFilter.UnsharpMask(5, 90, 2))
im = ImageEnhance.Color(ImageEnhance.Contrast(im.point(edit.LIFT)).enhance(1.18)).enhance(1.4)
glow = im.resize((W // 4, H // 4), Image.BILINEAR).point(lambda v: max(0, v - 150) * 2).filter(ImageFilter.GaussianBlur(9)).resize((W, H), Image.BICUBIC)      # the lights shine
im = ImageChops.screen(im, glow.point(lambda v: int(v * .55)))
g = Image.linear_gradient("L").resize((W, H)); im.paste((10, 3, 30), (0, 0), g.point(lambda v: max(0, int((105 - v) * 1.7)))); im.paste((8, 3, 24), (0, 0), g.point(lambda v: max(0, int((v - 185) * 3))))
logo = edit.LOGO; logo = logo.crop(logo.getchannel("A").getbbox()); w = 900; logo = logo.resize((w, int(logo.height * w / logo.width)), Image.LANCZOS)
at = ((W - w) // 2, 26); sh = Image.new("L", (W, H)); sh.paste(logo.getchannel("A"), at); sh = sh.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(22)).point(lambda v: min(255, int(v * 1.5)))
im.paste((8, 3, 24), (0, 0), sh); im.paste(logo, at, logo)
edit.put(im, edit.words("A NEW GAME FOR THE NINTENDO 64", 80), W // 2 - 20, 975)
im.save(OUT, quality=94); print(OUT, os.path.getsize(OUT))
