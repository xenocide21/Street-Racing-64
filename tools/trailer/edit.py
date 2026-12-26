#!/usr/bin/env python3
"""Street Racer 64 trailer: cuts the recorded takes to the score, adds titles, captions and the controls, mixes the sound; 1080p30.
python3 edit.py FOLDER [out.mp4]             the whole film
python3 edit.py FOLDER --sheet out.jpg       one small picture from every shot, twice
python3 edit.py FOLDER --still out.png T     one full picture
python3 edit.py FOLDER out.mp4 --only A B    renders again only what lies between seconds A and B; the rest is kept from before
FOLDER holds t*.mkv/.json/.wav from rec.js, net-*.* from rec_net.js, photo.* and awards.* from rec_pad.js, logo.png, score.wav."""
import glob, json, math, os, subprocess, sys, wave
from multiprocessing import Pool
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
DIR = sys.argv[1]; REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
W, H, FPS, SR = 1920, 1080, 30, 44100; BAR = 1.875; TOTAL = 58 * BAR; NF = int(round(TOTAL * FPS))
HEAD, PIXEL = (REPO + "/assets/fonts/" + n for n in ("SairaStencilOne-Regular.ttf", "Silkscreen-Regular.ttf"))
GOLD, CYAN, NIGHT, PINK = (255, 206, 70), (90, 200, 255), (12, 8, 26), (255, 60, 140)

# ================================================================ the cut: bar, source, second of it to begin at
CUT = [(0, 1, .05), (1.25, 85, .3),
       (4, 76, 1.0), (4.75, 77, 1.0), (5.5, 78, 1.0), (6.25, 79, .6), (7, 80, .4), (7.75, 81, .9), (8.5, 82, .8), (9.5, 83, 1.2), (10.75, 84, .6),
       (12, 58, .6), (13, 49, .7), (13.5, 53, .4), (14, 57, .3), (14.5, 52, 1.4), (15, 54, 1.1), (15.5, 50, 1.3),
       (16, 67, .4), (17, 73, .9), (18, 69, 1.9), (19, 70, 1.2), (20, 71, 1.0), (21, 74, 1.6),
       (22, 55, .07), (24, 75, .9), (26.5, 32, .3), (28, "photo", 0), (29.75, "awards", .7),
       (31, 59, 1.2), (31.75, 60, .5), (32.5, 61, 1.2), (33.25, 62, .9), (34, 23, 1.0), (34.75, 64, .9), (35.5, 65, 1.8), (36.25, 66, .4),
       (37, 33, .2), (37.5, 34, .2), (38, 36, .2), (38.5, 38, .2), (39, 39, 3.75), (40.25, 39, 7.93),
       (41, "card", 0), (42.5, "lobby", 0), (43, "race", 0),
       (46, 40, .4), (47, 41, .8), (47.5, 56, 2.5), (48, 43, .7), (48.5, 44, .8), (49, "race", 7.6), (49.5, 68, 1.3), (50, 45, .3), (50.5, 51, .8), (51, 42, .5), (51.5, 46, .75), (52, 47, 0), (53, "black", 0), (53.5, 48, 0), (58, None, 0)]
CRASH = 22 * BAR + 1.07                       # when the two cars meet; the score knows it too
DRIVE = [("STICK", "STICK", "STEER"), ("A", "A", "GAS"), ("B", "B", "BRAKE"), ("Z", "Z", "HANDBRAKE / SHIFT"), ("R", "R", "NITROUS"), ("CL", "C-LEFT", "MAP")]
PLAY = {75: ("01", "D-PAD DRIVING", ["NEW: A SECOND LAYOUT,", "STEER WITH YOUR THUMB"], ["STICK", "Z"], [("STICK", "D-PAD", "STEER")] + DRIVE[1:3] + [("Z", "L  OR  Z", "HANDBRAKE")] + DRIVE[4:]),
        32: ("02", "DRAG", ["Z SHIFTS: CATCH THE", "GREEN FOR A PERFECT"], ["A", "Z"], DRIVE),
        "photo": ("03", "PHOTO MODE", ["NEW: STOP THE NIGHT", "AND FLY AROUND IT"], ["ST", "C", "LOOK"], [("ST", "START", "PAUSE"), ("C", "C", "FLY"), ("LOOK", "STICK", "LOOK"), ("RZ", "R / Z", "UP / DOWN"), ("A", "A", "ZOOM")]),
        "awards": ("04", "ACHIEVEMENTS", ["NEW: AND THEY PAY", "REAL REWARDS"], ["1", "2"], [("1", "47", "ACHIEVEMENTS"), ("2", "183", "STEPS TO CLIMB")])}
ENGINES = [(4, "V-TWIN"), (4.75, "INLINE FOUR"), (5.5, "FLAT FOUR"), (6.25, "ROTARY"), (7, "SIX"), (7.75, "DIESEL"), (8.5, "V8"), (9.5, "V10"), (10.75, "V12"), (12, "")]
# bar, bar, words, how
SAY = [(.12, 1.2, "YOU KNOW THE CITY", "mid"), (1.5, 3.3, "NOW HEAR IT", "mid")] + [(b + .04, e - .04, n, "low") for (b, n), (e, _) in zip(ENGINES, ENGINES[1:])] + [
       (12.3, 13.95, "THIS IS LAP TWO", "high"), (14.3, 15.9, "NEW PLACES TO SLIDE", "high"),
       (16.1, 17.9, "THE PARKING GARAGE|NEW: DRIFT IT, LEVEL BY LEVEL", "place"), (18.1, 19.9, "THE CONTAINER YARD|NEW: NOT MUCH ROOM TO BE SIDEWAYS IN", "place"), (20.1, 21.9, "THE STADIUM|NEW: THIS TIME THERE IS A CROWD", "place"),
       (22.95, 23.95, "HIT HARD", "low"),
       (31.1, 32.4, "THE HILLSIDE|YOU REMEMBER THE HAIRPINS.  NOW SPONSORS DO TOO", "place"), (32.6, 33.9, "THE HIGHWAY|STILL FLAT OUT AROUND THE WHOLE MAP", "place"), (34.1, 35.4, "THE AIRPORT|NEW SPONSOR RACES BETWEEN THE RUNWAYS", "place"), (35.6, 36.9, "THE RACEWAY|STILL A TRACK THAT CHANGES SHAPE", "place"),
       (37.05, 37.95, "30 VEHICLES", "low"), (38.05, 38.95, "296 RACES", "low"), (39.1, 40.2, "BUILD IT", "top"), (40.3, 40.95, "DRIVE IT", "top"),
       (43.2, 44.7, "FOUR CONSOLES.  ONE CITY.", "big"), (50.1, 51.95, "COME TAKE IT BACK", "high")]
NOTE = "NETCART HARDWARE IN DEVELOPMENT  -  MULTIPLAYER FOOTAGE: FOUR EMULATED CONSOLES"
def shot_at(t):
    k = 0
    while CUT[k + 1][0] * BAR <= t + 1e-6 and CUT[k + 1][1] is not None: k += 1
    return k

# ================================================================ footage
def index():
    """for every take the newest recording that has it whole"""
    out = {}
    for j in sorted(glob.glob(DIR + "/t*.json"), key=os.path.getmtime):
        rows = json.load(open(j)); first = {}
        for i, r in enumerate(rows): first.setdefault(r["take"], [i, 0]); first[r["take"]][1] += 1
        for k, (i, n) in first.items(): out[k] = (j[:-5], i, n, rows[i:i + n])
    return out
TAKES = index()
def frames(path, first, n):
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-ss", "%.4f" % max(0, (first - .4) / 30), "-i", path + ".mkv", "-frames:v", str(n), "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
    return np.frombuffer(raw, np.uint8).reshape(-1, 240, 640, 3)
NET = [json.load(open(f"{DIR}/net-{i}.json")) for i in range(4)] if os.path.exists(DIR + "/net-3.json") else None
def net_first(what, late):
    """where the four recordings stand at the same moment"""
    m = dict((k, v) for k, v in NET[0]["marks"]); at = m["race"]
    if what == "lobby": r = NET[0]["rows"]; at = r[max(0, min(range(len(r)), key=lambda k: abs(r[k][0] - m["all in"])) - 16)][0]
    return [min(range(len(n["rows"])), key=lambda k: abs(n["rows"][k][0] - at)) + int(late * 30) for n in NET]

# ================================================================ drawing
_f = {}
def font(p, s): return _f.setdefault((p, s), ImageFont.truetype(p, s))
def ease(x): x = min(max(x, 0), 1); return x * x * (3 - 2 * x)
def width(s, f, sp): return sum(f.getlength(c) + sp for c in s) - sp
def text(d, x, y, s, f, fill, anchor="ls", sp=0, shadow=3):
    if anchor[0] == "m": x -= width(s, f, sp) / 2
    if anchor[0] == "r": x -= width(s, f, sp)
    for c in s:
        if shadow: d.text((x + shadow, y + shadow), c, font=f, fill=(0, 0, 0, fill[3] if len(fill) > 3 else 255), anchor="l" + anchor[1])
        d.text((x, y), c, font=f, fill=fill, anchor="l" + anchor[1]); x += f.getlength(c) + sp
_w = {}
def words(s, size, fill=(255, 255, 255), lean=.18):
    """a headline as a picture: leaning letters with a dark edge and a glow behind"""
    if (s, size, fill) in _w: return _w[s, size, fill]
    f = font(HEAD, size); w, h = int(width(s, f, 4) + 160), int(size * 1.9); m = Image.new("L", (w, h)); text(ImageDraw.Draw(m), 80, int(size * 1.3), s, f, 255, sp=4, shadow=0)
    m = m.transform(m.size, Image.AFFINE, (1, lean, -lean * size * 1.0, 0, 1, 0), Image.BICUBIC); out = Image.new("RGBA", m.size)
    dark = m.filter(ImageFilter.GaussianBlur(16)).point(lambda v: min(255, int(v * 1.5))); out.paste((8, 4, 24, 255), (0, 0), dark)
    out.paste((8, 4, 24, 255), (4, 5), m.filter(ImageFilter.MaxFilter(5))); out.paste(fill + (255,), (0, 0), m); _w[s, size, fill] = out; return out
def put(img, pic, cx, cy, a=1.0, scale=1.0):
    if a <= 0: return
    if scale != 1: pic = pic.resize((max(1, int(pic.width * scale)), max(1, int(pic.height * scale))), Image.BILINEAR)
    if a < 1: pic = pic.copy(); pic.putalpha(pic.getchannel("A").point(lambda v: int(v * a)))
    img.paste(pic, (int(cx - pic.width / 2), int(cy - pic.height / 2)), pic)
def vignette():
    y, x = np.mgrid[0:H // 8, 0:W // 8]; v = np.clip(1.22 - .5 * (((x - W / 16) / (W / 16)) ** 2 + ((y - H / 16) / (H / 16)) ** 2), .55, 1); return Image.fromarray((v * 255).astype(np.uint8)).resize((W, H), Image.BILINEAR).convert("RGB")
VIG = vignette()
LIFT = [min(255, int(255 * (v / 255) ** .80 * 1.04)) for v in range(256)] * 3      # a television is brighter than a monitor
def wide(fr, zoom=1.0):
    ww, hh = 311 / zoom, 87.5 / zoom; im = Image.fromarray(fr).resize((W, H), Image.BICUBIC, box=(320 - ww, 120 - hh, 320 + ww, 120 + hh)); return ImageChops.multiply(im.point(LIFT), VIG)
def screen(fr, w, h): return Image.fromarray(fr[4:, 9:631]).resize((w, h), Image.BICUBIC).point(LIFT)

def panel(fr, key, t, row, held):
    small = Image.fromarray(fr[8:]).resize((96, 54), Image.BILINEAR).filter(ImageFilter.GaussianBlur(3)).resize((W, H), Image.BICUBIC); img = Image.blend(small, Image.new("RGB", (W, H), NIGHT), .74)
    img.paste(screen(fr, 1248, 936), (64, 72)); d = ImageDraw.Draw(img, "RGBA"); d.rectangle([60, 68, 1315, 1011], outline=(70, 60, 120), width=4)
    n, name, lines, keys, ctrl = PLAY[key]; a = ease(t / .25); x = 1376 + (1 - a) * 40; al = int(255 * a)
    text(d, x, 168, n, font(HEAD, 110), GOLD + (al,)); big = 60
    while width(name, font(HEAD, big), 2) > 500: big -= 2
    text(d, x, 244, name, font(HEAD, big), (255, 255, 255, al), sp=2)
    for i, s in enumerate(lines): text(d, x, 300 + 40 * i, s, font(PIXEL, 24), (205, 205, 225, al), sp=1)
    for i, (k, label, what) in enumerate(ctrl):
        y = 420 + i * 92; g = held.get(k, 0); on = k in keys; fill = tuple(int(p + (q - p) * g) for p, q in zip((34, 28, 62), (255, 170, 40)))
        d.rounded_rectangle([1376, y, 1536, y + 66], 12, fill=fill + (255,), outline=GOLD if on else (84, 74, 130), width=4 if on else 2)
        if k == "STICK": s = row.get("steer", 0) if row else 0; s = max(-1, min(1, s)); d.rounded_rectangle([1376, y + 72, 1536, y + 78], 3, fill=(50, 42, 88, 255)); c = 1456 - s * 66; d.ellipse([c - 8, y + 67, c + 8, y + 83], fill=GOLD + (255,))
        text(d, 1456, y + 34, label, font(PIXEL, 26), (20, 12, 30) if g > .6 else (255, 255, 255), "mm", shadow=0); text(d, 1560, y + 34, what, font(PIXEL, 24), (255, 255, 255) if on or g > .3 else (150, 146, 180), "lm", shadow=0)
    return img
def hands(rows, i):
    out = {}
    for b in range(9):
        if i - b < 0: break
        r = rows[i - b]; g = 1 - b / 9
        for k, on in (("A", r["gas"]), ("B", r["brake"]), ("Z", r["slide"] or (r["gear"] and r["take"] == 32)), ("R", r["nitro"]), ("STICK", abs(r["steer"]) > .25 and b == 0)):
            if on: out[k] = max(out.get(k, 0), g if k != "STICK" else abs(r["steer"]))
    return out

def card(t):
    img = Image.new("RGB", (W, H), NIGHT); d = ImageDraw.Draw(img, "RGBA")
    for k in range(14): y = 700 + int(380 * (((k + t * .8) % 14) / 14) ** 2.2); d.line([(0, y), (W, y)], fill=(150, 50, 190, 90), width=2)        # a road of light to the horizon
    for k in range(-16, 17): d.line([(W // 2 + k * 60, 700), (W // 2 + k * 420, H)], fill=(150, 50, 190, 80), width=2)
    put(img, words("NETCART", 150), W // 2, 170, ease(t / .3), 1 + .25 * (1 - ease(t / .4)))
    a = ease((t - .35) / .3); text(d, W // 2, 292, "CONSOLE-TO-CONSOLE MULTIPLAYER", font(PIXEL, 34), CYAN + (int(255 * a),), "mm", 3)
    pos = [(420, 500), (1500, 500), (420, 780), (1500, 780)]; k = ease((t - .7) / .6)
    for i, (x, y) in enumerate(pos):
        for x2, y2 in pos[i + 1:]: d.line([(x, y), (x + (x2 - x) * k, y + (y2 - y) * k)], fill=GOLD + (110,), width=3)
        for q in range(3): r = 60 + ((t * .8 + q / 3 + i * .1) % 1) * 130; d.ellipse([x - r, y - r, x + r, y + r], outline=CYAN + (int(130 * k * (1 - (r - 60) / 130)),), width=3)
    for i, (x, y) in enumerate(pos):
        a = int(255 * ease((t - .4 - i * .12) / .25)); d.rectangle([x - 46, y - 84, x + 46, y - 44], fill=(96, 92, 120, a)); d.rounded_rectangle([x - 125, y - 50, x + 125, y + 50], 18, fill=(44, 40, 66, a), outline=(140, 132, 180, a), width=3); d.rectangle([x - 54, y - 50, x + 54, y - 40], fill=GOLD + (a,))
        text(d, x, y + 6, f"CONSOLE {i + 1}", font(PIXEL, 23), (240, 240, 250, a), "mm", shadow=0)
    b = ease((t - 1.35) / .3); put(img, words("UP TO 4 PLAYERS", 78), W // 2, 610, b); d = ImageDraw.Draw(img, "RGBA"); text(d, W // 2, 694, "OVER THE NETCART'S OWN WI-FI", font(PIXEL, 26), (225, 225, 240, int(255 * b)), "mm", 2)
    c = ease((t - 2.1) / .3); text(d, W // 2, 975, "NO PC  -  NO ROUTER  -  NO INTERNET", font(PIXEL, 32), GOLD + (int(255 * c),), "mm", 3); return img
def grid(four):
    img = Image.new("RGB", (W, H), (4, 2, 12)); d = ImageDraw.Draw(img, "RGBA"); w, h, g = 696, 522, 10; x0, y0 = (W - 2 * w - g) // 2, 4
    for i, fr in enumerate(four):
        x, y = x0 + i % 2 * (w + g), y0 + i // 2 * (h + g); img.paste(Image.fromarray(fr[:, 9:631]).resize((w, h), Image.BICUBIC).point(LIFT), (x, y)); left = i % 2 == 0; m = x - 22 if left else x + w + 22
        d.rectangle([m - 5 if left else m, y + 12, m if left else m + 5, y + 84], fill=(GOLD, CYAN, PINK, (120, 255, 130))[i]); text(d, m - 16 if left else m + 16, y + 30, f"CONSOLE {i + 1}", font(PIXEL, 23), (255, 255, 255), "rm" if left else "lm", 1, 0); text(d, m - 16 if left else m + 16, y + 66, ("ACE", "MIKO", "TAO", "ROXY")[i], font(PIXEL, 23), (GOLD, CYAN, PINK, (120, 255, 130))[i], "rm" if left else "lm", 1, 0)
    return img
LOGO = Image.open(DIR + "/logo.png").convert("RGBA")
def title(fr, t):
    img = Image.blend(wide(fr, 1.0 + .02 * t), Image.new("RGB", (W, H), (6, 3, 18)), .28 + .25 * ease((t - 2.4) / .5)); a = ease(t / .10); s = .74 + .45 * (1 - ease(t / .22)) + .006 * t
    glow = LOGO.getchannel("A").resize((LOGO.width // 8, LOGO.height // 8)); put(img, LOGO, W // 2, 330, a, s); d = ImageDraw.Draw(img, "RGBA")
    b = ease((t - 2.6) / .3); put(img, words("SAME CITY.  LOUDER NIGHT.", 74), W // 2, 690, b); d = ImageDraw.Draw(img, "RGBA"); c = int(255 * ease((t - 3.6) / .4))
    text(d, W // 2, 800, "FOR NINTENDO 64  -  EXPANSION PAK REQUIRED", font(PIXEL, 32), GOLD + (c,), "mm", 3); text(d, W // 2, 856, "NETCART MULTIPLAYER, UP TO 4 CONSOLES  (HARDWARE IN DEVELOPMENT)", font(PIXEL, 24), (225, 225, 240, c), "mm", 2)
    text(d, W // 2, 1030, "ALL FOOTAGE IS THE GAME ITSELF, RECORDED IN AN EMULATOR", font(PIXEL, 18), (170, 168, 195, c), "mm", 1); return img

def say(img, t):
    b = t / BAR
    for b0, b1, s, how in SAY:
        if not b0 <= b < b1: continue
        q, left = (b - b0) * BAR, (b1 - b) * BAR; a = min(ease(q / .14), ease(left / .16)); slam = 1 + .30 * (1 - ease(q / .18)) + .012 * q
        if how in ("big", "high"): put(img, words(s, 104 if len(s) < 25 else 92), W // 2, H // 2 + 10 if how == "big" else 200, a, slam)
        elif how == "mid": put(img, words(s, 84), W // 2, 850, min(ease(q / .5), ease(left / .3)), 1 + .02 * q)
        elif how in ("low", "top"): put(img, words(s, 120, GOLD), W // 2, 930 if how == "low" else 150, a, slam)
        elif how == "place":
            name, sub = s.split("|"); d = ImageDraw.Draw(img, "RGBA"); x = 90 - (1 - ease(q / .25)) * 160; band = Image.new("RGBA", (1, 230)); band.putdata([(6, 3, 18, int(190 * math.sin(math.pi * k / 229) * a)) for k in range(230)]); band = band.resize((W, 230)); img.paste(band, (0, 830), band)
            d.rectangle([x, 880, x + 10, 1000], fill=GOLD + (int(255 * a),)); p = words(name, 96); put(img, p, x + 26 + p.width / 2 - 50, 926, a); d = ImageDraw.Draw(img, "RGBA"); text(d, x + 38, 1000, sub, font(PIXEL, 27), (230, 230, 245, int(255 * a)), sp=1)

def shot_frames(k, i0, n):
    """the pictures of shot k from its frame i0 on"""
    b, src, a = CUT[k]; first = int(round(a * 30)) + i0
    if isinstance(src, int): path, i, m, rows = TAKES[src]; got = frames(path, i + first, min(n, m - first)); return got, rows, first
    if src in ("photo", "awards"): return frames(f"{DIR}/{src}", first, n), None, first
    if src in ("lobby", "race"): f = net_first(src, a); return [frames(f"{DIR}/net-{c}", f[c] + i0, n) for c in range(4)], None, first
    return None, None, first
def paint(k, i, j, got, rows, first):
    """shot k, its frame i, which is picture j of what was read"""
    b, src, _ = CUT[k]; t = i / 30; T = b * BAR + t; last = (CUT[k + 1][0] - b) * BAR
    pick = lambda g: g[min(j, len(g) - 1)]
    if src == "black": return Image.new("RGB", (W, H))
    if src == "card": img = card(t)
    elif src in ("lobby", "race"): img = grid([pick(g) for g in got])
    elif src == 48: img = title(pick(got), t)
    elif src in PLAY: r = None if rows is None else rows[min(first + j, len(rows) - 1)]; img = panel(pick(got), src, t, r, hands(rows, min(first + j, len(rows) - 1)) if rows else {"C": .9, "LOOK": .5} if src == "photo" else {})
    else: img = wide(pick(got), 1 + .035 * t / last)
    say(img, T)
    if src in ("card", "lobby", "race") and T < 46 * BAR and src != "card": d = ImageDraw.Draw(img, "RGBA"); d.rectangle([0, H - 26, W, H], fill=(0, 0, 0, 215)); text(d, W // 2, H - 12, NOTE, font(PIXEL, 17), (190, 188, 215), "mm", 1, 0)
    # light: a flash on the blows, out of the black, into it
    flash = {4: .7, 12: 1.0, 16: .8, 18: .7, 20: .7, 22: 0, 24: .6, 31: .7, 32.5: .5, 34: .5, 35.5: .5, 37: .8, 43: .7, 46: 1.0, 53.5: 1.0}.get(b, .18 if 4 < b < 53 else 0)
    if flash and t < .2: img = Image.blend(img, Image.new("RGB", (W, H), (255, 250, 240)), flash * (1 - t / .2))
    if 0 <= T - CRASH < .25: img = Image.blend(img, Image.new("RGB", (W, H), (255, 250, 240)), .8 * (1 - (T - CRASH) / .25))
    dim = min(ease((T + .02) / .9), ease((TOTAL - T) / .9), ease((4 * BAR - .09 - T) / .05) if T < 4 * BAR else 1)
    if dim < 1: img = Image.blend(Image.new("RGB", (W, H)), img, dim)
    return img
SEG = 90
def segment(s):
    """frames SEG*s .. of the film"""
    out = f"{DIR}/seg/{s:03d}.mp4"; ff = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", "30", "-i", "-", "-threads", "1", "-c:v", "libx264", "-preset", "medium", "-crf", "17", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-vf", "scale=out_color_matrix=bt709", out], stdin=subprocess.PIPE)
    f = s * SEG; end = min(NF, f + SEG)
    while f < end:
        k = shot_at(f / 30); f0 = int(math.ceil(CUT[k][0] * BAR * 30 - 1e-6)); f1 = min(end, int(math.ceil(CUT[k + 1][0] * BAR * 30 - 1e-6))); got, rows, first = shot_frames(k, f - f0, f1 - f)
        for j in range(f1 - f): ff.stdin.write(paint(k, f - f0 + j, j, got, rows, first).tobytes())
        f = f1
    ff.stdin.close(); ff.wait(); return s
def one(f):
    k = shot_at(f / 30); f0 = int(math.ceil(CUT[k][0] * BAR * 30 - 1e-6)); got, rows, first = shot_frames(k, f - f0, 1); return paint(k, f - f0, 0, got, rows, first)
def thumb(f): return one(f).resize((384, 216), Image.BILINEAR)

# ================================================================ the sound: the score, and under it the game's own
def wav(p):
    with wave.open(p) as w: return np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).astype(np.float32) / 32768
LOUD = {1: 0, 85: 1.9, **{k: 2.0 for k in range(76, 85)}, 55: 1.8, 39: 1.1, "photo": .6, "awards": .5, "lobby": .8, "race": .9, 48: 0}
def sound(out):
    n = int(TOTAL * SR); score = wav(DIR + "/score.wav")[:n]; game = np.zeros((n, 2), np.float32)
    for k, (b, src, a) in enumerate(CUT[:-1]):
        d = (CUT[k + 1][0] - b) * BAR; g = LOUD.get(src, 1.5 if src in PLAY else 1.0)
        if not g or src in ("card", "black"): continue
        if isinstance(src, int): path, i, m, rows = TAKES[src]; at = rows[min(m - 1, int(a * 30))]["at"] - 2 * 735
        elif src in ("lobby", "race"): path = DIR + "/net-0"; at = NET[0]["rows"][net_first(src, a)[0]][1] - 2 * 735
        else: path = f"{DIR}/{src}"; at = int(a * SR)
        x = wav(path + ".wav")[max(0, at):max(0, at) + int(d * SR)].copy(); e = min(len(x), 600)
        if not e: continue
        x[:e] *= np.linspace(0, 1, e)[:, None]; x[-e:] *= np.linspace(1, 0, e)[:, None]; rms = np.sqrt((x ** 2).mean()) + 1e-4; x *= g * min(6, .10 / rms); i = int(b * BAR * SR); x = x[:n - i]; game[i:i + len(x)] += x
    game = np.tanh(game * 1.2) / 1.2; duck = np.interp(np.arange(n) / SR / BAR, [0, 3.9, 4, 11.9, 12, 23.9, 24.1, 30.9, 31.1, 40.9, 41.1, 42.9, 43, 58], [.75, .75, .52, .52, .96, .96, .80, .80, .90, .90, 1, 1, .96, .96])[:, None]
    mix = score * duck + game; mix = np.tanh(mix * .95) * .97
    with wave.open(out, "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((mix * 32000).astype(np.int16).tobytes())

if __name__ == "__main__":
    A = sys.argv[2:]
    if A[0] == "--still": one(int(float(A[2]) * 30)).save(A[1]); sys.exit()
    if A[0] == "--sheet":
        fs = []
        for k in range(len(CUT) - 1): f0, f1 = (CUT[q][0] * BAR * 30 for q in (k, k + 1)); fs += [int(f0 + (f1 - f0) * p) for p in ((.3, .75) if f1 - f0 < 80 else (.2, .5, .85))]
        with Pool(4) as p: pics = p.map(thumb, fs)
        c = 8; S = Image.new("RGB", (384 * c, 216 * ((len(pics) + c - 1) // c)))
        for i, q in enumerate(pics): S.paste(q, (i % c * 384, i // c * 216)); ImageDraw.Draw(S).text((i % c * 384 + 4, i // c * 216 + 3), "%.1f" % (fs[i] / 30), fill=(255, 255, 0))
        S.save(A[1], quality=88); sys.exit()
    os.makedirs(DIR + "/seg", exist_ok=True); segs = range((NF + SEG - 1) // SEG)
    if "--only" in A: a, b = (float(x) for x in A[A.index("--only") + 1:][:2]); segs = [s for s in segs if s * SEG / 30 < b and (s + 1) * SEG / 30 > a]
    with Pool(4) as p:
        for s in p.imap_unordered(segment, segs): print(s, end=" ", flush=True)
    sound(DIR + "/mix.wav"); open(DIR + "/seg/list", "w").write("".join(f"file '{s:03d}.mp4'\n" for s in range((NF + SEG - 1) // SEG)))
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-i", DIR + "/seg/list", "-i", DIR + "/mix.wav", "-c:v", "copy", "-c:a", "aac", "-b:a", "256k", "-movflags", "+faststart", "-shortest", A[0]], check=True); print(A[0])
