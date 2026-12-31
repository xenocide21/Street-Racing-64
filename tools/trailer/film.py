"""What finale.py and shorts.py are cut with: footage, lettering, and the mix. A film is a list of shots and a list of words, counted in bars of 1.6 s
(150 beats a minute), which are 48 pictures; so every cut falls on a picture.
A shot: (bar, source, second of it to begin at, how). Sources: "chase:2" a scene of scenes.sh and its view, 86 a take of takes.h, "net" the four consoles,
"black", "lights". How: fit ("wide" fills the frame with the middle of the picture, "tv" shows all of it), zoom, cy (moves the crop down, in 240ths),
slow (half speed), punch (a jolt on every beat), flash, loud, to (the zoom it ends with)."""
import glob, json, math, os, subprocess, sys, wave
from multiprocessing import Pool
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageFont
REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."); SR = 44100; BAR = 1.6; FB = 48
HEAD, PIXEL = (REPO + "/assets/fonts/" + n for n in ("SairaStencilOne-Regular.ttf", "Silkscreen-Regular.ttf"))
GOLD, CYAN, WHITE, PINK, RED = (255, 206, 70), (90, 200, 255), (255, 255, 255), (255, 60, 140), (255, 70, 60)
def ease(x): x = min(max(x, 0), 1); return x * x * (3 - 2 * x)

# ================================================================ footage
DIR = "."
PEAK = .87  # highest sample; the shorts set it lower
AAC = "-c:a aac -b:a 384k -aac_coder fast -aac_pns 0 -aac_is 0 -aac_tns 0".split()  # the defaults put noise and clicks on the drum hits
_size, _rows, _takes = {}, {}, {}
def size(p):
    if p not in _size: _size[p] = tuple(int(v) for v in subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", p], capture_output=True, text=True).stdout.strip().split(","))
    return _size[p]
def frames(path, first, n):
    w, h = size(path + ".mkv"); raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-ss", "%.4f" % max(0, (first - .4) / 30), "-i", path + ".mkv", "-frames:v", str(n), "-threads", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
    return np.frombuffer(raw, np.uint8).reshape(-1, h, w, 3)
def find(name):
    for d in (DIR, DIR + "/s"):             # the sharp recordings, else the quick ones for trying out
        if os.path.exists(f"{d}/{name}.json"): return f"{d}/{name}"
    raise FileNotFoundError(name)
def source(src, only=None):
    """where a source is recorded, its rows, and the row at which it begins; only: look in this folder and no other"""
    if (src, only) in _rows: return _rows[src, only]
    if isinstance(src, int):
        best = None
        for d in ((DIR + "/s", DIR) if only is None else (DIR + only,)):
            for j in sorted(glob.glob(d + "/t*.json"), key=os.path.getmtime):
                rows = json.load(open(j)); i = next((k for k, r in enumerate(rows) if r["take"] == src), None)
                if i is not None: best = (j[:-5], rows, i)
        if not best: raise FileNotFoundError("take %d" % src)
        _rows[src, only] = best
    elif src.startswith("net"): p = find("net-" + src[3]); _rows[src, only] = (p, json.load(open(p + ".json")), 0)
    else: p = find("L-" + src.replace(":", "-")) if only is None else DIR + only + "/L-" + src.replace(":", "-"); rows = json.load(open(p + ".json")); _rows[src, only] = (p, rows, -rows[0]["frame"])
    return _rows[src, only]
def net_at(i, a):
    """the picture of console i, a seconds after the race began, by the clock they share"""
    p, d, _ = source("net%d" % i); t0 = dict(d["marks"])["race"] + a * 1000; return min(range(len(d["rows"])), key=lambda k: abs(d["rows"][k][0] - t0))

CUR = None                      # the film at work: the four helpers are forks and find it here
def _thumb(f): return CUR.thumb(f)
def _segment(s): return CUR.segment(s)

class Film:
    def __init__(self, name, w, h, bars, cut, say, score, duck=((0,), (.95,)), over=None, fade=(.5, .9), focus=.5, cover=None):
        self.name, self.W, self.H, self.bars, self.cut, self.words, self.score, self.duck, self.over, self.fade = name, w, h, bars, [(*c, {}) if len(c) == 3 else c for c in cut], say, score, duck, over, fade
        self.NF = int(round(bars * FB)); self.pic = {}; y, x = np.mgrid[0:h // 8, 0:w // 8]; v = np.clip(1.22 - .5 * (((x - w / 16) / (w / 16)) ** 2 + ((y - h / 16) / (h / 16)) ** 2), .55, 1); self.vig = Image.fromarray((v * 255).astype(np.uint8)).resize((w, h), Image.BILINEAR).convert("RGB")
        self.starts = [int(round(c[0] * FB)) for c in self.cut] + [self.NF]
    # ------------------------------------------------------------ pictures
    LIFT = [min(255, int(255 * (v / 255) ** .80 * 1.04)) for v in range(256)] * 3
    def crop(self, fr, w, h, zoom=1.0, cx=0.0, cy=0.0):
        """the middle of the picture, w to h: cx and cy in 320ths and 240ths of it"""
        fh, fw = fr.shape[:2]; ux, uy = fw / 320, fh / 240; hh = 116 if w / h < 1.32 else 155.5 * h / w; hw = hh * w / h; hh /= zoom; hw /= zoom
        x = min(max(160 + cx, 4.5 + hw), 315.5 - hw); y = min(max(122 + cy, 4.2 + hh), 239.5 - hh); return Image.fromarray(fr).resize((w, h), Image.BICUBIC, box=((x - hw) * ux, (y - hh) * uy, (x + hw) * ux, (y + hh) * uy))
    def full(self, fr, zoom=1.0, cx=0.0, cy=0.0): return ImageChops.multiply(self.crop(fr, self.W, self.H, zoom, cx, cy).point(self.LIFT), self.vig)
    def behind(self, fr, k=.42):
        im = Image.fromarray(fr[fr.shape[0] // 30:]).resize((64, 48), Image.BILINEAR).filter(ImageFilter.GaussianBlur(4)); w, h = self.W, self.H; r = max(w / 64, h / 48); im = im.resize((int(64 * r), int(48 * r)), Image.BICUBIC); im = im.crop(((im.width - w) // 2, (im.height - h) // 2, (im.width - w) // 2 + w, (im.height - h) // 2 + h)); return im.point(lambda v: int(v * k))
    def tv(self, fr, top=None):
        img = self.behind(fr); w = min(self.W, self.H * 4 // 3); h = w * 3 // 4; fh, fw = fr.shape[:2]; p = Image.fromarray(fr).resize((w, h), Image.BICUBIC, box=(fw * 9 / 640, fh / 60, fw * 631 / 640, fh)).point(self.LIFT); img.paste(p, ((self.W - w) // 2, (self.H - h) // 2 if top is None else top)); return img
    def square(self, fr, top, h, zoom=1.0): img = self.behind(fr, .6); img.paste(self.crop(fr, self.W, h, zoom).point(self.LIFT), (0, top)); return img
    def lights(self, t):
        w, h = self.W, self.H; gy, gx = np.mgrid[0:h // 8, 0:w // 8]; k = int(t * 10) % 4; a = np.zeros((h // 8, w // 8, 3), np.float32)
        for x, c, on in ((-6, (255, 24, 40), k in (0, 1)), (w // 8 + 6, (40, 80, 255), k in (2, 3))): d = np.hypot((gx - x) / 1.4, (gy - h / 16) / max(1, h / w)); a += np.exp(-d / (w / 46))[:, :, None] * np.array(c) * (1.0 if on else .10)
        return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
    def four(self, got, i, j, how):
        """four consoles, one after the other on the beat"""
        W, H = self.W, self.H; img = Image.blend(self.behind(got[0][min(j, len(got[0]) - 1)], .5), Image.new("RGB", (W, H), (6, 3, 18)), .35); th = H // 2; tw = th * 4 // 3; x0 = (W - 2 * tw) // 2; at = [(x0, 0), (x0 + tw, 0), (x0, th), (x0 + tw, th)]
        for q in range(4):
            since = i - 12 * q * how.get("build", 0)
            if since < 0: continue
            g = got[q][min(j, len(got[q]) - 1)]; gh, gw = g.shape[:2]; p = Image.fromarray(g).resize((tw - 6, th - 6), Image.BICUBIC, box=(gw * 9 / 640, gh / 80, gw * 631 / 640, gh)).point(self.LIFT)
            if how.get("build") and since < 5: p = Image.blend(p, Image.new("RGB", p.size, (255, 250, 240)), .8 * (1 - since / 5))
            img.paste(p, (at[q][0] + 3, at[q][1] + 3)); d = ImageDraw.Draw(img); c = (GOLD, RED, PINK, CYAN)[q]; d.rectangle([at[q][0] + 3, at[q][1] + th - 9, at[q][0] + tw - 4, at[q][1] + th - 4], fill=c)
        return img
    # ------------------------------------------------------------ letters
    _f, _w = {}, {}
    @classmethod
    def font(k, p, s): return k._f.setdefault((p, s), ImageFont.truetype(p, s))
    @staticmethod
    def width(s, f, sp): return sum(f.getlength(c) + sp for c in s) - sp
    @classmethod
    def text(k, d, x, y, s, f, fill, anchor="ls", sp=0, shadow=3):
        if len(fill) > 3 and fill[3] <= 0: return
        if anchor[0] == "m": x -= k.width(s, f, sp) / 2
        if anchor[0] == "r": x -= k.width(s, f, sp)
        for c in s:
            if shadow: d.text((x + shadow, y + shadow), c, font=f, fill=(0, 0, 0, fill[3] if len(fill) > 3 else 255), anchor="l" + anchor[1])
            d.text((x, y), c, font=f, fill=fill, anchor="l" + anchor[1]); x += f.getlength(c) + sp
    @classmethod
    def headline(k, s, size, fill=WHITE, lean=.18):
        """leaning letters with a dark edge and a glow behind"""
        if (s, size, fill) in k._w: return k._w[s, size, fill]
        f = k.font(HEAD, size); w, h = int(k.width(s, f, 4) + 160), int(size * 1.9); m = Image.new("L", (w, h)); k.text(ImageDraw.Draw(m), 80, int(size * 1.3), s, f, (255,), sp=4, shadow=0)
        m = m.transform(m.size, Image.AFFINE, (1, lean, -lean * size, 0, 1, 0), Image.BICUBIC); out = Image.new("RGBA", m.size)
        dark = m.filter(ImageFilter.GaussianBlur(16)).point(lambda v: min(255, int(v * 1.5))); out.paste((8, 4, 24, 255), (0, 0), dark)
        out.paste((8, 4, 24, 255), (4, 5), m.filter(ImageFilter.MaxFilter(5))); out.paste(fill + (255,), (0, 0), m); k._w[s, size, fill] = out; return out
    def fitting(self, s, size, fill=WHITE, room=None):
        room = room or self.W * .95
        while self.width(s, self.font(HEAD, size), 4) > room - 60: size -= 4
        return self.headline(s, size, fill)
    @staticmethod
    def put(img, pic, cx, cy, a=1.0, scale=1.0):
        if a <= 0: return
        if scale != 1: pic = pic.resize((max(1, int(pic.width * scale)), max(1, int(pic.height * scale))), Image.BILINEAR)
        if a < 1: pic = pic.copy(); pic.putalpha(pic.getchannel("A").point(lambda v: int(v * a)))
        img.paste(pic, (int(cx - pic.width / 2), int(cy - pic.height / 2)), pic)
    def band(self, img, y, h, a, dark=190):
        b = Image.new("RGBA", (1, h)); b.putdata([(6, 3, 18, int(dark * math.sin(math.pi * k / (h - 1)) * a)) for k in range(h)]); b = b.resize((self.W, h)); img.paste(b, (0, y), b)
    def say(self, img, f):
        """words: (bar, bar, text, how): mid, big, high, low, place and part for a wide film; hook, line and tag for a tall one. More lines with |"""
        b = f / FB; W, H = self.W, self.H; tall = H > W
        for b0, b1, s, how in self.words:
            if not b0 - 1e-6 <= b < b1 - 1e-6: continue
            q, left = (b - b0) * BAR, (b1 - b) * BAR; a = min(1, .35 + q / .10) * ease(left / .12); slam = 1 + .28 * (1 - ease(q / .15)) + .012 * q; lines = s.split("|")
            if how in ("big", "high"): self.put(img, self.fitting(s, 112), W // 2, H // 2 + 10 if how == "big" else 190, a, slam)
            elif how == "mid": self.put(img, self.fitting(s, 84), W // 2, H // 2 + 410, min(ease(q / .5), ease(left / .3)), 1 + .02 * q)
            elif how == "low": self.put(img, self.fitting(s, 132, GOLD), W // 2, 925, a, slam)
            elif how == "place":
                d = ImageDraw.Draw(img, "RGBA"); x = 90 - (1 - ease(q / .25)) * 160; self.band(img, 830, 230, a); d.rectangle([x, 880, x + 10, 1000], fill=GOLD + (int(255 * a),)); p = self.headline(lines[0], 96); self.put(img, p, x + 26 + p.width / 2 - 50, 926, a); d = ImageDraw.Draw(img, "RGBA")
                self.text(d, x + 56, 1002, lines[1], self.font(PIXEL, 32), (230, 230, 245, int(255 * a)), sp=1)
            elif how == "part":         # what has just been fitted, and where from: right, small line above
                y = 880 if not tall else 1330; a = min(1, .4 + q / .06) * ease(left / .06); self.band(img, y - 90, 230, a, 170); p = self.fitting(lines[0], 104 if not tall else 96, GOLD); self.put(img, p, W // 2, y + 28, a, 1 + .16 * (1 - ease(q / .12))); d = ImageDraw.Draw(img, "RGBA"); self.text(d, W // 2, y - 46, ("SHOP: " if lines[1] != "YOUR OWN" else "") + lines[1], self.font(PIXEL, 27 if not tall else 34), (225, 225, 245, int(255 * a)), "mm", 2)
            elif how == "duo": self.band(img, H // 2 - 190, 380, a, 210); self.put(img, self.fitting(s.lstrip("*"), 124, GOLD if s[0] == "*" else WHITE), W // 2, H // 2 + 10, a, slam)
            elif how in ("hook", "line", "tag"):
                y = {"hook": 330, "line": 1330, "tag": 1500}[how]; size = {"hook": 122, "line": 104, "tag": 60}[how]
                if how == "hook": self.band(img, y - 190, 260 + 130 * len(lines), a, 150)
                for i, l in enumerate(lines): self.put(img, self.fitting(l.lstrip("*"), size, GOLD if l.startswith("*") else WHITE), W // 2, y + i * int(size * 1.12), a, slam if how != "tag" else 1)
    # ------------------------------------------------------------ one picture
    def shot_at(self, f):
        k = 0
        while k + 1 < len(self.cut) and self.starts[k + 1] <= f: k += 1
        return k
    def read(self, k, i0, n):
        b, src, a, how = self.cut[k]; slow = how.get("slow", 1); i1, n1 = i0 // slow, n // slow + 2
        if src in ("black", "lights"): return None
        if src == "net": got = [frames(source("net%d" % q)[0], net_at(q, a) + i1, n1) for q in range(4)]; return got
        if src == "hdcompare": return [self.cut_frames(s_, a, i1, n1, d) for s_, d in ((how["of"], "/s"), (how["of"], ""))]
        if how.get("two"): return [self.cut_frames(s_, a, i1, n1) for s_ in (src, how["two"])]
        return self.cut_frames(src, a, i1, n1)
    def cut_frames(self, src, a, i, n, only=None):
        p, rows, i0 = source(src, only); first = i0 + int(round(a * 30)) + i; last = len(rows)
        if isinstance(src, int): last = i0 + sum(1 for r in rows if r["take"] == src)
        first = min(first, last - 1); return frames(p, first, max(1, min(n, last - first)))
    def paint(self, k, i, j, got):
        b, src, a, how = self.cut[k]; n = self.starts[k + 1] - self.starts[k]; f = self.starts[k] + i; t = i / 30; slow = how.get("slow", 1); j = (i % slow + j) // slow if slow > 1 else j; g = None
        z = how.get("zoom", 1.0); z += (how.get("to", z + .035) - z) * i / n
        if how.get("punch"): z *= 1 + .05 * max(0, 1 - (f % (12 * how["punch"])) / 5)
        if src == "black": img = Image.new("RGB", (self.W, self.H))
        elif src == "lights": img = self.lights(t)
        elif src == "net": img = self.four(got, i, j, how)
        elif how.get("two"):
            hh = self.H // 2; img = Image.new("RGB", (self.W, self.H)); [img.paste(self.crop(got[q][min(j, len(got[q]) - 1)], self.W, hh - 4, z).point(self.LIFT), (0, q * (hh + 4))) for q in range(2)]
        elif src == "hdcompare": img = how["draw"](self, [g_[min(j, len(g_) - 1)] for g_ in got], i / n, i, f)
        else:
            g = got[min(j, len(got) - 1)]; img = self.tv(g, how.get("top")) if how.get("fit") == "tv" else self.square(g, how["top"], how["fit"], z) if how.get("fit") else self.full(g, z, how.get("cx", 0), how.get("cy", 0))
        if self.over: img = self.over(self, img, k, i, f) or img
        self.say(img, f)
        flash = how.get("flash", .16 if k else 0)
        if how.get("beatflash"): q = f % (12 * how["beatflash"]); img = Image.blend(img, Image.new("RGB", img.size, (255, 250, 240)), .30 * max(0, 1 - q / 4)) if q < 4 else img
        if flash and i < 6: img = Image.blend(img, Image.new("RGB", img.size, (255, 250, 240)), flash * (1 - i / 6))
        dim = min(ease((f + 1) / 30 / self.fade[0]) if self.fade[0] else 1, ease((self.NF - f) / 30 / self.fade[1]) if self.fade[1] else 1)
        return img if dim >= 1 else Image.blend(Image.new("RGB", img.size), img, dim)
    # ------------------------------------------------------------ the whole of it
    SEG = 96
    def segment(self, s):
        out = f"{DIR}/seg/{self.name}-{s:03d}.mp4"; ff = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{self.W}x{self.H}", "-r", "30", "-i", "-", "-threads", "1", "-c:v", "libx264", "-preset", "medium", "-crf", "17", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-vf", "scale=out_color_matrix=bt709", out], stdin=subprocess.PIPE)
        f = s * self.SEG; end = min(self.NF, f + self.SEG)
        while f < end:
            k = self.shot_at(f); f0, f1 = self.starts[k], min(end, self.starts[k + 1]); got = self.read(k, f - f0, f1 - f)
            for j in range(f1 - f): ff.stdin.write(self.paint(k, f - f0 + j, j, got).tobytes())
            f = f1
        ff.stdin.close(); ff.wait(); return s
    def one(self, f): k = self.shot_at(f); i = f - self.starts[k]; return self.paint(k, i, 0, self.read(k, i, 1))
    def thumb(self, f): return self.one(f).resize((384, 216) if self.W > self.H else (216, 384), Image.BILINEAR)
    def sheet(self, out, fs=None, cols=8):
        if fs is None:
            fs = []
            for k in range(len(self.cut)): a, b = self.starts[k], self.starts[k + 1]; fs += [int(a + (b - a) * p) for p in ((.3, .75) if b - a < 60 else (.12, .45, .85))]
        globals()['CUR'] = self
        with Pool(4) as p: pics = p.map(_thumb, fs)
        w, h = pics[0].size; S = Image.new("RGB", (w * cols, h * ((len(pics) + cols - 1) // cols)))
        for i, q in enumerate(pics): S.paste(q, (i % cols * w, i // cols * h)); ImageDraw.Draw(S).text((i % cols * w + 4, i // cols * h + 3), "%.2f" % (fs[i] / FB), fill=(255, 255, 0))
        S.save(out, quality=88)
    def music(self, n):
        """the score, or pieces of it: (path, [(to bar, from bar, bars)])"""
        out = np.zeros((n, 2), np.float32)
        if not self.score: return out
        path, pieces = self.score if isinstance(self.score, tuple) else (self.score, [(0, 0, self.bars)]); all_ = wav(path)
        for to, frm, ln in pieces:
            i, j = (int(round(v * FB)) * 1470 for v in (to, frm)); x = all_[j:j + int(ln * BAR * SR)].copy()[:n - i]; e = min(220, len(x)); x[:e] *= np.linspace(0, 1, e)[:, None]; x[-e:] *= np.linspace(1, 0, e)[:, None]; out[i:i + len(x)] += x
        return out
    def sound(self, out):
        n = int(self.NF / 30 * SR); score = self.music(n); game = np.zeros((n, 2), np.float32)
        for k, (b, src, a, how) in enumerate(self.cut):
            g = how.get("loud", 1.0); d = (self.starts[k + 1] - self.starts[k]) / 30
            if not g or src in ("black", "lights"): continue
            if src == "hdcompare": src = how["of"]
            if src == "net": p, rows, i0 = source("net0"); at = rows["rows"][net_at(0, a)][1]
            else: p, rows, i0 = source(src); at = rows[min(len(rows) - 1, max(0, i0 + int(round(a * 30))))]["at"] - 2 * 735
            x = wav(p + ".wav")[max(0, at):max(0, at) + int(d * SR)].copy(); e = min(len(x), 600)
            if not e: continue
            if how.get("slow", 1) > 1: m = len(x) // 2; x = np.stack([np.interp(np.arange(2 * m) / 2, np.arange(m), x[:m, c]) for c in (0, 1)], 1)
            x[:e] *= np.linspace(0, 1, e)[:, None]; x[-e:] *= np.linspace(1, 0, e)[:, None]; rms = np.sqrt((x ** 2).mean()) + 1e-4; x *= g * min(6, .10 / rms); i = int(self.starts[k] / 30 * SR); x = x[:n - i]; game[i:i + len(x)] += x
        game = np.tanh(game * 1.2) / 1.2; duck = np.interp(np.arange(n) / SR / BAR, *self.duck)[:, None]; mix = np.tanh((score * duck + game) * .95) * .88
        if self.fade[1]: m = int(self.fade[1] * SR); mix[-m:] *= np.linspace(1, 0, m)[:, None]
        with wave.open(out, "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((mix * 32000).astype(np.int16).tobytes())
    def render(self, out, only=None):
        os.makedirs(DIR + "/seg", exist_ok=True); allsegs = range((self.NF + self.SEG - 1) // self.SEG); segs = [s for s in allsegs if not only or (s * self.SEG / FB < only[1] and (s + 1) * self.SEG / FB > only[0])]
        globals()['CUR'] = self
        with Pool(4) as p:
            for s in p.imap_unordered(_segment, segs): print(s, end=" ", flush=True)
        mix = f"{DIR}/seg/{self.name}.wav"; self.sound(mix); gain = -14 - loudness(mix); lst = f"{DIR}/seg/{self.name}.txt"; open(lst, "w").write("".join(f"file '{self.name}-{s:03d}.mp4'\n" for s in allsegs))
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-i", lst, "-i", mix, "-af", "volume=%.2fdB,alimiter=limit=%.2f:level=false:attack=2:release=60" % (gain, PEAK), "-c:v", "copy", *AAC, "-movflags", "+faststart", "-shortest", out], check=True); print(out)
def loudness(p):
    """in LUFS; YouTube plays everything at -14"""
    e = subprocess.run(["ffmpeg", "-hide_banner", "-i", p, "-af", "ebur128", "-f", "null", "-"], capture_output=True, text=True).stderr; return float(e[e.rindex("I:") + 2:].split()[0])
def wav(p):
    with wave.open(p) as w: return np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).astype(np.float32) / 32768
