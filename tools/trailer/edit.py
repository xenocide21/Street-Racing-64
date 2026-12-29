#!/usr/bin/env python3
"""Street Racer 64 trailer: cuts the recorded takes to the score, adds titles, captions and the controls, mixes the sound; 1080p30.
python3 edit.py FOLDER [out.mp4]             the whole film
python3 edit.py FOLDER --sheet out.jpg       one small picture from every shot, twice
python3 edit.py FOLDER --still out.png T     one full picture
python3 edit.py FOLDER out.mp4 --only A B    renders again only what lies between seconds A and B; the rest is kept from before
FOLDER holds L-<scene>-<view>.mkv/.json/.wav from rec_live.js, t*.* from rec.js, logo.png, score.wav."""
import glob, json, math, os, subprocess, sys, wave
from multiprocessing import Pool
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
DIR = sys.argv[1]; REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
W, H, FPS, SR = 1920, 1080, 30, 44100; BAR = 240 / 140; TOTAL = 61 * BAR; NF = int(round(TOTAL * FPS))
HEAD, PIXEL = (REPO + "/assets/fonts/" + n for n in ("SairaStencilOne-Regular.ttf", "Silkscreen-Regular.ttf"))
GOLD, CYAN, NIGHT, PINK = (255, 206, 70), (90, 200, 255), (12, 8, 26), (255, 60, 140)

# ================================================================ the cut: bar, source, second of it to begin at. A number is a take of takes.h, a name a scene and its view in live.h
# HOW: "tv" shows the whole 4:3 picture, for shots with the game's own display; "slow" at half its speed
CUT = [(0, "chase:13", .7), (1.25, "chase:3", .9), (2.25, "chase:18", 1.2), (3, "lights", 0),
       (4, "chase:2", 3.2), (5, "chase:1", 3.3), (5.75, "chase:20", 4.1), (6.5, "chase:9", 3.7), (7.25, "chase:0", 4.3), (8.25, "chase:8", 12.3), (8.75, "chase:20", 13.0), (9.5, "chase:2", 13.0), (10.25, "chase:9", 13.0), (11, "chase:18", 12.4),
       (12, "hwy:6", 10.5), (13, "hwy:1", 5.6), (13.75, "hwy:9", 8.4), (14.5, "hwy:20", 13.6), (15.25, "hwy:2", 13.2),
       (16, "ram:9", 4.2), (17, "ram:1", 4.6), (17.5, "ram:6", 6.9), (18, "ram:3", 7.55), (19, "ram:9", 8.1),
       (20, "hide3:1", 4.7), (21.25, "hide3:14", 8.6), (22.75, "hide3:0", 11.2), (23.75, "hide3:16", 15.0), (25.75, "hide3:14", 13.0), (26.5, "hide3:0", 15.8),
       (28, "rally:13", 5.2), (29, "rally:7", 6.7), (29.75, "rally:3", 13.0), (30.5, "rally:8", 15.9), (31.25, "rally:20", 15.0),
       (32, "derby:6", 5.7), (33, "derby:1", 6.7), (33.75, "derby:12", 6.6), (34.25, "derby:4", 8.0), (35, "derby:0", 9.9),
       (36, "pits:1", 21.8), (37, "pits:15", 23.0), (38, "pits:12", 25.4), (39, "pits:4", 27.5), (39.5, "pits:0", 28.6), (40.5, "pits:1", 31.2),
       (41, "hall:14", .9), (42.25, "cup:0", 2.4), (43.25, "cup:0", 9.2),
       (44, "pinks:0", 4.8), (45, "pinks:0", 7.0), (46, "pinks:7", 15.7), (46.75, "pinks:20", 17.0), (47.5, "pinks:3", 19.0),
       (48, 14, .5), (48.5, 23, 1.2), (49, 18, .8), (49.5, 26, .5), (50, 33, .2), (50.25, 34, .2), (50.5, 36, .2), (50.75, 38, .2), (51, 67, 1.0), (51.5, 71, 1.0), (52, 69, 1.6), (52.5, 61, .2), (53, "rally:7", 16.6), (53.5, "chase:20", 5.0), (54, 47, .2), (55, "black", 0), (55.5, "hwy:6", 5.6), (61, None, 0)]
TITLE = 55.5
TV = {7.25, 22.75, 26.5, 35, 39.5, 42.25, 43.25, 44, 45}; SLOW = {18, 19}
FLASH = {4: 1.0, 12: .9, 16: .8, 18: .7, 20: .5, 21.25: 0, 22.75: 0, 23.75: 0, 25.75: 0, 26.5: 0, 28: 1.0, 32: .9, 36: .6, 41: .7, 44: 0, 45: 0, 46: .9, 48: 1.0, 55.5: 1.0}
# bar, bar, words, how
SAY = [(.25, 1.8, "LAST TIME, YOU WOKE UP THE WHOLE CITY", "mid"), (3.05, 4, "SOMEBODY CALLED THE COPS", "big"),
       (4.1, 5.7, "POLICE CHASES|NEW: DRIVE LIKE THIS AND THEY COME FOR YOU", "place"), (8.8, 10.2, "THEY CALL BACKUP", "high"), (12.1, 13.7, "THE HIGHWAY|NOWHERE TO HIDE OUT HERE.  SO DO NOT LIFT", "place"),
       (16.1, 17.45, "THEY RAM", "low"), (18.1, 19.9, "AND THEY MEAN IT", "low"),
       (20.1, 21.2, "FIND A WAY OUT OF SIGHT", "mid"), (23.9, 25.6, "KEEP STILL", "mid"), (26.6, 27.9, "GONE", "big"),
       (28.1, 29.7, "MUDHOUND RALLY PARK|NEW: 32 RACES, AND NOT A METER OF ASPHALT", "place"), (32.1, 33.7, "THE RUST BOWL|NEW: EIGHT CARS GO IN.  ONE DRIVES OUT", "place"),
       (36.1, 37.9, "ENDURANCE|NEW: TIRES WEAR OUT, TANKS RUN DRY, YOUR CREW IS WAITING", "place"), (41.1, 42.2, "THE STREET CUP|NEW: 24 CUPS TO TAKE HOME", "place"),
       (44.05, 44.95, "WIN: THEIR CAR IS YOURS", "low"), (45.05, 45.95, "LOSE: WALK HOME", "low"),
       (48.05, 48.95, "8 CHAPTERS", "low"), (49.05, 49.95, "352 RACES", "low"), (50.05, 50.95, "30 VEHICLES", "low"), (51.05, 51.95, "280 TIME TRIALS", "low"), (52.05, 52.95, "70 ACHIEVEMENTS", "low"), (53.1, 54.9, "ALL OF IT ON ONE CARTRIDGE", "high")]
DUCK = ([0, 3.4, 3.5, 11.9, 12, 19.9, 20, 27.9, 28, 47.9, 48, 61], [.8, .8, 1, .92, .92, .92, .85, .85, .92, .92, .97, .97])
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
LIVE = {}
def live(src):
    """a live recording, and where in it a moment of the scene is"""
    if src not in LIVE: LIVE[src] = (f"{DIR}/L-{src.replace(':', '-')}", json.load(open(f"{DIR}/L-{src.replace(':', '-')}.json")))
    return LIVE[src]
def live_at(src, a): rows = live(src)[1]; return int(round(a * 30)) - rows[0]["frame"]

# ================================================================ drawing
_f = {}
def font(p, s): return _f.setdefault((p, s), ImageFont.truetype(p, s))
def ease(x): x = min(max(x, 0), 1); return x * x * (3 - 2 * x)
def width(s, f, sp): return sum(f.getlength(c) + sp for c in s) - sp
def text(d, x, y, s, f, fill, anchor="ls", sp=0, shadow=3):
    if isinstance(fill, tuple) and len(fill) > 3 and fill[3] <= 0: return           # PIL draws those in full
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

def tv(fr):
    """the whole picture as a television shows it, with its own light spilling to both sides"""
    img = ImageChops.multiply(Image.fromarray(fr[8:]).resize((96, 54), Image.BILINEAR).filter(ImageFilter.GaussianBlur(5)).resize((W, H), Image.BICUBIC), Image.new("RGB", (W, H), (105, 100, 135)))
    img.paste(screen(fr, 1440, 1080), (240, 0)); return img
GY, GX = np.mgrid[0:H // 8, 0:W // 8]
def lights(t):
    """nothing but the light of a police car on the wall behind us"""
    k = int(t * 9) % 4; a = np.zeros((H // 8, W // 8, 3), np.float32)
    for x, c, on in ((-6, (255, 24, 40), k in (0, 1)), (W // 8 + 6, (40, 80, 255), k in (2, 3))): d = np.hypot((GX - x) / 1.4, GY - H / 16); a += np.exp(-d / 42)[:, :, None] * np.array(c) * (1.0 if on else .10)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)
LOGO = Image.open(DIR + "/logo.png").convert("RGBA")
def title(fr, t):
    img = Image.blend(wide(fr, 1.0 + .02 * t), Image.new("RGB", (W, H), (6, 3, 18)), .28 + .25 * ease((t - 2.4) / .5)); a = ease(t / .10); s = .74 + .45 * (1 - ease(t / .22)) + .006 * t
    glow = LOGO.getchannel("A").resize((LOGO.width // 8, LOGO.height // 8)); put(img, LOGO, W // 2, 330, a, s); d = ImageDraw.Draw(img, "RGBA")
    b = ease((t - 2.6) / .3); put(img, words("SAME CITY.  NOW IT HUNTS YOU.", 74), W // 2, 690, b); d = ImageDraw.Draw(img, "RGBA"); c = int(255 * ease((t - 3.6) / .4))
    text(d, W // 2, 800, "FOR NINTENDO 64  -  PLAY THE DEMO IN YOUR BROWSER", font(PIXEL, 32), GOLD + (c,), "mm", 3); text(d, W // 2, 862, "XENOCIDE21.ITCH.IO/STREET-RACER-64", font(PIXEL, 36), (235, 235, 248, c), "mm", 2)
    text(d, W // 2, 984, "ON A CONSOLE: EXPANSION PAK REQUIRED   -   NETCART MULTIPLAYER FOR UP TO 4 CONSOLES, HARDWARE IN DEVELOPMENT", font(PIXEL, 18), (190, 188, 215, c), "mm", 1); text(d, W // 2, 1024, "ALL FOOTAGE IS THE GAME ITSELF, RECORDED IN AN EMULATOR", font(PIXEL, 18), (170, 168, 195, c), "mm", 1); return img

def say(img, t):
    b = t / BAR
    for b0, b1, s, how in SAY:
        if not b0 <= b < b1: continue
        q, left = (b - b0) * BAR, (b1 - b) * BAR; a = min(ease(q / .14), ease(left / .16)); slam = 1 + .30 * (1 - ease(q / .18)) + .012 * q
        if how in ("big", "high"): put(img, words(s, 104 if len(s) < 25 else 92), W // 2, H // 2 + 10 if how == "big" else 200, a, slam)
        elif how == "mid": put(img, words(s, 84 if len(s) < 30 else 68), W // 2, 850, min(ease(q / .5), ease(left / .3)), 1 + .02 * q)
        elif how in ("low", "top"): put(img, words(s, 120, GOLD), W // 2, 930 if how == "low" else 150, a, slam)
        elif how == "place":
            name, sub = s.split("|"); d = ImageDraw.Draw(img, "RGBA"); x = 90 - (1 - ease(q / .25)) * 160; band = Image.new("RGBA", (1, 230)); band.putdata([(6, 3, 18, int(190 * math.sin(math.pi * k / 229) * a)) for k in range(230)]); band = band.resize((W, 230)); img.paste(band, (0, 830), band)
            d.rectangle([x, 880, x + 10, 1000], fill=GOLD + (int(255 * a),)); p = words(name, 96); put(img, p, x + 26 + p.width / 2 - 50, 926, a); d = ImageDraw.Draw(img, "RGBA"); text(d, x + 38, 1000, sub, font(PIXEL, 27), (230, 230, 245, int(255 * a)), sp=1)

def shot_frames(k, i0, n):
    """the pictures of shot k from its frame i0 on"""
    b, src, a = CUT[k]
    if b in SLOW: got, rows, first = shot_frames_(src, a, i0 // 2, n // 2 + 2); return (got[[min(len(got) - 1, (i0 % 2 + q) // 2) for q in range(n)]], rows, first)
    return shot_frames_(src, a, i0, n)
def shot_frames_(src, a, i0, n):
    first = int(round(a * 30)) + i0
    if isinstance(src, int): path, i, m, rows = TAKES[src]; got = frames(path, i + first, min(n, m - first)); return got, rows, first
    if isinstance(src, str) and ":" in src: path, rows = live(src); a0 = live_at(src, a); n = min(n, len(rows) - a0 - i0); return frames(path, a0 + i0, n), rows, a0 + i0
    return None, None, first
def paint(k, i, j, got, rows, first):
    """shot k, its frame i, which is picture j of what was read"""
    b, src, _ = CUT[k]; t = i / 30; T = b * BAR + t; last = (CUT[k + 1][0] - b) * BAR
    pick = lambda g: g[min(j, len(g) - 1)]
    if src == "black": return Image.new("RGB", (W, H))
    if src == "lights": img = lights(t)
    elif b == TITLE: img = title(pick(got), t)
    elif b in TV: img = tv(pick(got))
    else: img = wide(pick(got), 1 + .035 * t / last)
    say(img, T)
    # light: a flash on the blows, out of the black, into it
    flash = FLASH.get(b, .16 if 4 < b < 55 else 0)
    if flash and t < .2: img = Image.blend(img, Image.new("RGB", (W, H), (255, 250, 240)), flash * (1 - t / .2))
    dim = min(ease((T + .02) / .9), ease((TOTAL - T) / .9), 1)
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
LOUD = {0: .3, 1.25: .5, 2.25: .7, 20: .8, 21.25: .6, 22.75: .4, 23.75: 1.2, 25.75: .4, 26.5: .4, 44: .3, 45: .3, 55.5: 0}
def sound(out):
    n = int(TOTAL * SR); score = wav(DIR + "/score.wav")[:n]; game = np.zeros((n, 2), np.float32)
    for k, (b, src, a) in enumerate(CUT[:-1]):
        d = (CUT[k + 1][0] - b) * BAR; g = LOUD.get(b, 1.0)
        if not g or src in ("lights", "black"): continue
        if isinstance(src, int): path, i, m, rows = TAKES[src]; at = rows[min(m - 1, int(a * 30))]["at"] - 2 * 735
        else: path, rows = live(src); at = rows[live_at(src, a)]["at"] - 2 * 735
        x = wav(path + ".wav")[max(0, at):max(0, at) + int(d * SR)].copy(); e = min(len(x), 600)
        if not e: continue
        x[:e] *= np.linspace(0, 1, e)[:, None]; x[-e:] *= np.linspace(1, 0, e)[:, None]; rms = np.sqrt((x ** 2).mean()) + 1e-4; x *= g * min(6, .10 / rms); i = int(b * BAR * SR); x = x[:n - i]; game[i:i + len(x)] += x
    game = np.tanh(game * 1.2) / 1.2; duck = np.interp(np.arange(n) / SR / BAR, *DUCK)[:, None]
    mix = score * duck + game; mix = np.tanh(mix * .95) * .88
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
