#!/usr/bin/env python3
"""The itch.io cover: a scene from the game's bridge (cover-scene.jpg), the logo drawn large and two lines in the game's fonts.

    python3 itch/cover.py        ->  itch/images/cover.png (1260x1000) and cover-630x500.png

The scene is take 40 of the trailer build (tools/trailer), recorded with ares drawing at four times the N64's resolution
(NETCART_QUALITY=UHD). itch.io shows covers at 315x250 and asks for 630x500; the larger one is for sharp screens."""
import os, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFilter, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); W, H = 1260, 1000
HEAD, PIXEL = (os.path.join(ROOT, "assets/fonts", n) for n in ("SairaStencilOne-Regular.ttf", "Silkscreen-Regular.ttf"))
NIGHT = Image.new("RGB", (W, H), (10, 5, 26))


def line(img, y, text, font, size, colour):
    """A centred line of text over a soft shadow."""
    f = ImageFont.truetype(font, size); x = (W - ImageDraw.Draw(img).textlength(text, font=f)) / 2
    shade = Image.new("L", (W, H), 0); ImageDraw.Draw(shade).text((x, y + 3), text, font=f, fill=255, stroke_width=5, stroke_fill=255)
    img.paste((4, 2, 14), (0, 0), shade.filter(ImageFilter.GaussianBlur(5))); ImageDraw.Draw(img).text((x, y), text, font=f, fill=colour)


def cover():
    art = Image.open(os.path.join(HERE, "cover-scene.jpg")).convert("RGB"); h = 1060; art = art.resize((art.width * h // art.height, h), Image.LANCZOS)
    x = 130; img = art.crop((x, 60, x + W, 60 + H)).point(lambda v: min(255, int((v / 255) ** .82 * 262)))       # the night is lighter here: covers are seen small
    fade = Image.new("L", (1, H)); fade.putdata([int(max(205 * (1 - y / 430) ** .8 if y < 430 else 0, 225 * min(1, (y - 820) / 110) if y > 820 else 0)) for y in range(H)])
    img = Image.composite(NIGHT, img, fade.resize((W, H)))
    with tempfile.TemporaryDirectory() as d:
        subprocess.run([sys.executable, os.path.join(ROOT, "tools/trailer/logo.py"), d + "/logo.png"], check=True); logo = Image.open(d + "/logo.png").convert("RGBA")
    logo = logo.crop(logo.getbbox()); w = 1130; logo = logo.resize((w, logo.height * w // logo.width), Image.LANCZOS)
    m = Image.new("L", (W, H)); m.paste(logo.getchannel("A"), ((W - w) // 2, 34))
    img.paste((190, 30, 130), (0, 0), m.filter(ImageFilter.GaussianBlur(26)).point(lambda v: int(v * .55))); img.paste(logo, ((W - w) // 2, 34), logo)
    line(img, H - 132, "OPEN-WORLD RACING FOR N64", HEAD, 62, (255, 206, 70)); line(img, H - 58, "ONLINE PLAY WITH NETCART", PIXEL, 34, (150, 220, 255))
    return img


if __name__ == "__main__":
    out = os.path.join(HERE, "images"); os.makedirs(out, exist_ok=True); img = cover()
    img.save(out + "/cover.png"); img.resize((630, 500), Image.LANCZOS).save(out + "/cover-630x500.png"); print("cover.png, cover-630x500.png")
