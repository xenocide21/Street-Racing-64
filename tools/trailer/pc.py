#!/usr/bin/env python3
"""The "Now on PC" video: 31.5 bars of 1.6 s, 50.4 s, 1080p60. Recorded with rec_pc.js from the version for computers itself.
python3 pc.py FOLDER out.mp4 | --sheet x.jpg | --still BAR x.jpg | --cover x.jpg       FOLDER holds m/ (recordings), q*.png (settings), menu.mkv and .json, clip.mp4, finale.mp4, score.wav, logo.png"""
import sys
import film
from film import *
FPS = 60; FB = 96; BARS = 31.5; NF = int(BARS * FB); W, H = 1920, 1080; D = sys.argv[1] if __name__ == "__main__" else "."
T = Film("pc", W, H, BARS, [(0, "black", 0)], [], None); LIFT = Film.LIFT
# bar, recording, its picture to begin at, more
CUT = [(0, "m/street-20o43", 0, {"old": 1}), (3, "m/street-20", 288, {"flash": .9, "wipe": "m/street-20o43", "loud": 1.1}), (5, "m/chase-9", 4, {"loud": 1.3}), (7, "m/hwy-2", 60), (8, "m/hwy-20", 20),
       (9, "m/rally-20", 4, {"split": "m/rally-20o"}), (11, "menu", 0, {"mouse": 1, "loud": .5}), (12, "panel", 0, {"loud": 0}), (14, "m/derby-20", 64, {"flash": .4, "loud": 1.3}), (15, "m/ram-20", 8, {"loud": 1.3}),
       (16, "clip", 612, {"flash": .5, "rec": 1, "loud": 1.2}), (18, "finale", 0, {"flash": .3, "loud": .8}), (20, "m/hwyrace-20", 10, {"flash": .5}), (22, "save", 0, {"loud": 0}), (23, "m/show-24", 8, {"loud": .5}),
       (24, "m/morph1100-25", 24, {"flash": .5}), (25, "m/ram-20", 110, {"loud": 1.3}), (26, "m/chase-9", 104, {"loud": 1.2}), (27, "m/show-23", 0, {"flash": 1, "loud": 0, "slow": 2.06, "title": 1})]
SAY = [(.25, 2.8, "IT WAS MADE FOR THE NINTENDO 64", "low"), (3.06, 4.9, "NOW ON PC", "huge"), (5.1, 6.9, "NO EMULATOR NEEDED", "big"), (7.05, 7.95, "60 FPS", "top"), (8.05, 8.95, "ANY RESOLUTION. WIDESCREEN.", "big"),
       (9.15, 10.9, "KEEP THE N64 LOOK. OR DON'T.", "low"), (11.1, 11.95, "MOUSE MENUS", "right"), (12.1, 13.9, "SETTINGS FOR SLOW PCS, TOO", "low"), (14.1, 15.9, "PLUG IN YOUR GAMEPAD|ANALOG GAS AND BRAKE, AND RUMBLE", "two"),
       (16.1, 17.9, "RECORD YOUR RACES|F9 RECORDS. F8 KEEPS THE LAST SECONDS.", "two"), (18.9, 19.95, "FRIENDS ON N64?", "big"), (20.1, 21.9, "RACE THEM FROM YOUR PC|UP TO FOUR PLAYERS ONLINE, IN ANY MIX", "two"), (22.1, 23.9, "BRING YOUR N64 SAVE", "low"),
       (24.05, 24.95, "30 VEHICLES", "top"), (25.05, 25.95, "352 RACES", "top"), (26.05, 26.9, "THE WHOLE GAME. FREE.", "big")]
def start(k): return int(round(CUT[k][0] * FB))
def shot(f): return max(k for k in range(len(CUT)) if start(k) <= f)
def more(k): return CUT[k][3] if len(CUT[k]) > 3 else {}
def file(s): return f"{D}/{s}.mkv" if s[:2] == "m/" or s == "menu" else f"{D}/{s}.mp4"
_dur = {}
def dims(p):
    if p not in _dur: _dur[p] = tuple(int(v) for v in subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v", "-show_entries", "stream=width,height", "-of", "csv=p=0", p], capture_output=True, text=True).stdout.strip().split(",")[:2])
    return _dur[p]
def grab(s, first, n):
    p = file(s); w, h = dims(p); at = max(0, (first - .4) / 60); vf = ["-vf", "fps=60"] if s in ("clip", "finale") else []
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-ss", "%.4f" % at, "-i", p, *vf, "-frames:v", str(n), "-threads", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
    a = np.frombuffer(raw, np.uint8).reshape(-1, h, w, 3); assert len(a), (s, first); return a
def old(fr):            # as a television shows it: 4:3, its own lines
    w = H * 4 // 3; p = Image.fromarray(fr).resize((fr.shape[1] * 4, fr.shape[0] * 4), Image.NEAREST).resize((w, H), Image.BILINEAR).point(LIFT); return p
def pointer(img, x, y, press=0):
    s = 2.1 - .25 * press; q = [(0, 0), (0, 17), (4, 13.2), (7, 20), (10, 18.7), (7.1, 12), (12.4, 12)]; d = ImageDraw.Draw(img, "RGBA"); P = [(x + a * s, y + b * s) for a, b in q]
    d.polygon([(a + 4, b + 5) for a, b in P], fill=(0, 0, 0, 110)); d.polygon(P, fill=(255, 255, 255, 255)); d.line(P + [P[0]], fill=(10, 6, 24, 255), width=3, joint="curve")
LOGO, MENU, STILL = None, None, {}
def still(n):
    if n not in STILL: STILL[n] = Image.open(f"{D}/{n}.png").convert("RGB")
    return STILL[n]
def panel(im, u, px=None, press=0):
    """a page of the settings, a little nearer: its rows are on the left"""
    im = im.copy()
    if px: pointer(im, px[0], px[1], press)
    w = 1620 - 40 * u; h = w * 9 / 16; return im.resize((W, H), Image.BICUBIC, box=(20, 0, 20 + w, h))
def over_light(img): return ImageChops.multiply(img.point(LIFT), T.vig)
def paint(f, got=None):
    global LOGO, MENU
    k = shot(f); _, src, a, *_r = CUT[k]; how = more(k); i = f - start(k); n = (start(k + 1) if k + 1 < len(CUT) else NF) - start(k); b = f / FB; t = i / FPS; g, g2 = got
    if src == "panel":
        q = min(5, max(0, (i - 20) // 24)) if i >= 20 else 0; near = (i - 20) % 24; img = panel(still("q%d" % q), i / n, (1508, 176), 1 if i >= 40 and near < 6 and q <= 5 and i < 20 + 24 * 6 else 0)
    elif src == "save": e = ease(i / 30); img = panel(still("q-S"), i / n, (900 - 560 * e, 560 - 272 * e), 1 if 50 < i < 60 else 0)
    elif how.get("old"): img = Image.new("RGB", (W, H)); img.paste(old(g), (240, 0))
    elif how.get("split"):
        img = over_light(Image.fromarray(g)); u = ease((i / n - .06) / .84); x = int(W * (.5 + .34 * math.sin(i / n * 2 * math.pi))); q = Image.fromarray(g2).resize((g2.shape[1] * 4, g2.shape[0] * 4), Image.NEAREST).resize((W, H), Image.BILINEAR).point(LIFT)
        img.paste(q.crop((0, 0, x, H)), (0, 0)); d = ImageDraw.Draw(img, "RGBA"); d.rectangle([x - 4, 0, x + 4, H], fill=GOLD + (255,)); T.text(d, x - 30, 90, "N64 LOOK", T.font(HEAD, 54), WHITE, "rs", 2); T.text(d, x + 30, 90, "PC LOOK", T.font(HEAD, 54), GOLD, "ls", 2)
    else:
        h, w = g.shape[:2]; z = 1 + (.05 if not how.get("mouse") else 0) * i / n
        if how.get("wipe") or src == "finale": z = 1
        ch = min(h, w * 9 / 16) / z; cw = ch * 16 / 9; x, y = (w - cw) / 2, (h - ch) * (.62 if how.get("rec") else .5); im0 = im = Image.fromarray(g)
        im = im if (cw, ch) == (W, H) else im.resize((W, H), Image.BICUBIC, box=(x, y, x + cw, y + ch)); img = im if src in ("clip", "finale", "menu") else over_light(im)
        if how.get("wipe") and i < 26:       # the black at the sides opens
            e = ease(i / 26) ; x = int(240 * (1 - e)); d = ImageDraw.Draw(img); d.rectangle([0, 0, x, H], fill=(0, 0, 0)); d.rectangle([W - x, 0, W, H], fill=(0, 0, 0)); d.rectangle([x, 0, x + 6, H], fill=GOLD); d.rectangle([W - x - 6, 0, W - x, H], fill=GOLD)
        if how.get("mouse"): MENU = MENU or json.load(open(D + "/menu.json")); pointer(img, *MENU[min(i, len(MENU) - 1)], 1 if i > 84 else 0)
        if how.get("rec"):              # all of it, in a frame
            img = T.behind(g, .30); w_, h_, x, y = 1472, 920, 224, 84; img.paste(im0.resize((w_, h_), Image.BICUBIC), (x, y)); d = ImageDraw.Draw(img, "RGBA"); d.rectangle([x - 4, y - 4, x + w_ + 3, y + h_ + 3], outline=(255, 255, 255, 230), width=4)
            if t % 1 < .6: d.ellipse([x + 2, 32, x + 30, 60], fill=RED + (255,))
            T.text(d, x + 46, 62, "REC", T.font(HEAD, 44), WHITE, "ls", 3); T.text(d, W // 2, 1050, "A REAL DRIVE, RECORDED IN THE GAME ON A WINDOWS PC", T.font(PIXEL, 26), (235, 235, 250, 230), "ms", 1, 2)
    for b0, b1, s, mode in SAY:
        if not b0 <= b < b1: continue
        q, left = (b - b0) * BAR, (b1 - b) * BAR; al = min(1, .35 + q / .10) * ease(left / .12); slam = 1 + .28 * (1 - ease(q / .15)) + .012 * q; l = s.split("|")
        if mode == "huge": T.band(img, H // 2 - 260, 520, al, 150); T.put(img, T.fitting(s, 250, GOLD), W // 2, H // 2 + 10, al, slam)
        elif mode == "top": T.band(img, -60, 560, al, 150); T.put(img, T.fitting(s, 220, GOLD), W // 2, 215, al, slam)
        elif mode == "big": T.band(img, H // 2 - 190, 380, al, 150); T.put(img, T.fitting(s, 124), W // 2, H // 2 + 10, al, slam)
        elif mode == "low": T.band(img, 800, 280, al, 215); T.put(img, T.fitting(s, 104), W // 2, 950, al, slam)
        elif mode == "right": T.put(img, T.headline(s, 92, GOLD), 1400, 860, al, slam)
        elif mode == "two": y = 800 if not how.get("rec") else 760; T.band(img, y - 130, 360, al, 205); T.put(img, T.fitting(l[0], 116), W // 2, y + 20, al, slam); T.text(ImageDraw.Draw(img, "RGBA"), W // 2, y + 125, l[1], T.font(PIXEL, 36), GOLD + (int(255 * al),), "ms", 1)
    if how.get("title"):
        q = t; img.paste(Image.new("RGB", img.size, (6, 3, 18)), (0, 0), Image.new("L", img.size, int(135 * ease(q / .5)))); LOGO = LOGO or Image.open(D + "/logo.png").convert("RGBA"); w = 1060
        T.put(img, LOGO.resize((w, w * LOGO.height // LOGO.width), Image.LANCZOS), W // 2, 300, 1, 1 + .30 * (1 - ease(q / .18)) + .004 * q)
        for at, s, size, y, c in ((.8, "NOW ON PC", 150, 590, GOLD), (1.6, "WINDOWS   LINUX   MAC", 84, 735, WHITE)):
            if q > at: e = ease((q - at) / .15); T.put(img, T.headline(s, size, c), W // 2, y, e, 1 + .2 * (1 - e))
        if q > 2.4: T.text(ImageDraw.Draw(img, "RGBA"), W // 2, 870, "FREE AT XENOCIDE21.ITCH.IO/STREET-RACER-64", T.font(PIXEL, 46), (255, 255, 255, int(255 * ease((q - 2.4) / .3))), "ms", 1)
        if q > 3.2: [T.text(ImageDraw.Draw(img, "RGBA"), W // 2, 950 + 36 * j, s, T.font(PIXEL, 21), (205, 205, 228, int(235 * ease((q - 3.2) / .5))), "ms", 0, 2) for j, s in enumerate(("EVERYTHING HERE WAS RECORDED FROM THE GAME.  THE N64 VERSION IS STILL FREE, TOO", "A FAN MADE GAME, NOT A NINTENDO PRODUCT"))]
    fl = how.get("flash", .16 if k else 0)
    if fl and i < 12: img = Image.blend(img, Image.new("RGB", img.size, (255, 250, 240)), fl * (1 - i / 12))
    dim = min(ease((f + 1) / 24), ease((NF - f) / 50)); return img if dim >= 1 else Image.blend(Image.new("RGB", img.size), img, dim)
def need(k, i, n):
    """the pictures of a shot, from its i-th on, as (picture, second picture) for each"""
    _, src, a, *_r = CUT[k]; how = more(k)
    if src in ("panel", "save"): return [(None, None)] * n
    s = how.get("slow", 1); first = a + int(i / s); g = grab(src, first, int(n / s) + 2); g2 = grab(how["split"], first, n) if how.get("split") else None
    return [(g[min(len(g) - 1, a + int((i + j) / s) - first)], g2[min(j, len(g2) - 1)] if g2 is not None else None) for j in range(n)]
SEG = 96
def segment(s):
    out = f"{D}/seg/{s:03d}.mp4"; ff = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", "60", "-i", "-", "-threads", "1", "-c:v", "libx264", "-preset", "medium", "-crf", "18", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-vf", "scale=out_color_matrix=bt709", out], stdin=subprocess.PIPE)
    f = s * SEG; end = min(NF, f + SEG)
    while f < end:
        k = shot(f); f1 = min(end, start(k + 1) if k + 1 < len(CUT) else NF, f + 48)
        for j, g in enumerate(need(k, f - start(k), f1 - f)): ff.stdin.write(paint(f + j, g).tobytes())
        f = f1
    ff.stdin.close(); ff.wait(); return s
def one(f): k = shot(f); return paint(f, need(k, f - start(k), 1)[0])
def thumb(f): return one(f).resize((480, 270), Image.BILINEAR)
def cover(out):
    """the picture for YouTube: the yellow car among the police, the logo, one line"""
    img = over_light(Image.fromarray(grab("m/ram-20", 146, 1)[0]).resize((W, H), Image.LANCZOS)).convert("RGB").point([min(255, int(v * 1.22)) for v in range(256)] * 3)
    img = img.transform((W, H), Image.AFFINE, (.94, 0, 60, 0, .94, 0), Image.BICUBIC); d = Image.new("L", (1, H)); d.putdata([int(215 * max(0, min(1, (520 - y) / 300))) for y in range(H)]); img.paste((8, 4, 22), (0, 0), d.resize((W, H)))
    T.put(img, T.fitting("NOW ON PC", 400, GOLD), W // 2, 250, 1, 1)
    l = Image.open(f"{D}/logo.png").convert("RGBA"); l = l.crop(l.getbbox()); w = 640; l = l.resize((w, int(l.height * w / l.width)), Image.LANCZOS); img.paste(l, (W - 50 - w, 560), l)
    T.text(ImageDraw.Draw(img, "RGBA"), W - 50 - w // 2, 850, "FREE.  WINDOWS  LINUX  MAC", T.font(HEAD, 40), WHITE, "ms", 4); img.save(out, quality=92)
def sound(out):
    n = int(NF / 60 * SR); score = wav(D + "/score.wav")[:n].copy(); score = np.pad(score, ((0, n - len(score)), (0, 0))); game = np.zeros((n, 2), np.float32)
    for k, (b, src, a, *_r) in enumerate(CUT):
        how = more(k); g = how.get("loud", 1.0); d = ((start(k + 1) if k + 1 < len(CUT) else NF) - start(k)) / 60
        if not g: continue
        raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-ss", "%.4f" % (a / 60), "-i", file(src)[:-3] + "wav" if src not in ("clip", "finale") else file(src), "-t", "%.4f" % d, "-vn", "-ac", "2", "-ar", str(SR), "-f", "f32le", "-"], capture_output=True).stdout
        x = np.frombuffer(raw, np.float32).reshape(-1, 2).copy(); e = min(len(x), 600)
        if not e: print("no sound:", src); continue
        x[:e] *= np.linspace(0, 1, e)[:, None]; x[-e:] *= np.linspace(1, 0, e)[:, None]; x *= g * min(6, .10 / (np.sqrt((x ** 2).mean()) + 1e-4)); i = int(start(k) / 60 * SR); x = x[:n - i]; game[i:i + len(x)] += x
    mix = np.tanh((score * .93 + np.tanh(game * 1.2) / 1.2) * .95) * .88
    with wave.open(out, "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((mix * 32000).astype(np.int16).tobytes())
if __name__ == "__main__":
    a = sys.argv
    if "--sheet" in a:
        fs = [int(start(k) + ((start(k + 1) if k + 1 < len(CUT) else NF) - start(k)) * p) for k in range(len(CUT)) for p in ((.3, .8) if k < len(CUT) - 1 else (.15, .6))]
        with Pool(4) as p: pics = p.map(thumb, fs)
        S = Image.new("RGB", (480 * 4, 270 * ((len(pics) + 3) // 4))); [S.paste(q, (i % 4 * 480, i // 4 * 270)) for i, q in enumerate(pics)]; S.save(a[a.index("--sheet") + 1], quality=88)
    elif "--cover" in a: cover(a[a.index("--cover") + 1])
    elif "--still" in a: one(int(float(a[a.index("--still") + 1]) * FB)).save(a[a.index("--still") + 2], quality=94)
    else:
        os.makedirs(D + "/seg", exist_ok=True); N = (NF + SEG - 1) // SEG; only = [int(v) for v in a[a.index("--only") + 1].split(",")] if "--only" in a else range(N)
        with Pool(4) as p: [print(s, end=" ", flush=True) for s in p.imap_unordered(segment, only)]
        mix = D + "/seg/mix.wav"; sound(mix); gain = -14 - loudness(mix); open(D + "/seg/list.txt", "w").write("".join(f"file '{s:03d}.mp4'\n" for s in range(N)))
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-i", D + "/seg/list.txt", "-i", mix, "-af", "volume=%.2fdB,alimiter=limit=.87:level=false:attack=2:release=60" % gain, "-c:v", "copy", *AAC, "-movflags", "+faststart", "-shortest", a[2]], check=True); print(a[2])
