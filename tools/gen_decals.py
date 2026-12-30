#!/usr/bin/env python3
"""The pictures among the paint shop's decals: assets/gfx/d_NAME.i4.png, 128 x 64 each. The upper half goes along the sides, nose to tail; below it are one half of the hood
and one half of the roof and the trunk's lid, from the middle outwards. A texel says how deep inside the shape it is: the renderer cuts at the middle grey, so
edges stay sharp from close up, and shades from the edge's colour at 8 to the full one at 15 (tools/car_parts.py lays them out, src/render.c draws them)."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt as edt
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets/gfx"); P = 400                 # dots a metre
AREA = dict(side=((0, 0, 128, 32), 4.4, .72), hood=((0, 32, 64, 64), 1.2, .72), top=((64, 32, 128, 64), 1.3, .62))      # texels, length, height or half the width in metres


class Pen:
    """one of the three pictures, in metres: x from the nose back, y up from the sill, or out from the middle"""
    def __init__(self, area): self.box, self.L, self.H = AREA[area]; self.area = area; self.im = Image.new("L", (int(self.L * P), int(self.H * P))); self.d = ImageDraw.Draw(self.im); self.r = np.random.default_rng(5)
    def T(self, pts): return [(x * P, (self.H - y) * P if self.area == "side" else y * P) for x, y in pts]
    def poly(self, *pts, on=1): self.d.polygon(self.T(pts), fill=255 * on)
    def disc(self, x, y, r, on=1): (a, b), = self.T([(x, y)]); r *= P; self.d.ellipse([a - r, b - r, a + r, b + r], fill=255 * on)
    def blade(self, pts, w, on=1, tip=0, back=.35, n=26):
        """a curved stroke along a Bezier curve, w wide, that swells and runs out in a point; tip: how wide its start is, of w"""
        q = np.array(pts, float); t = np.linspace(0, 1, n)[:, None]; c = [q[None, k] * np.ones((n, 1)) for k in range(len(q))]
        while len(c) > 1: c = [a * (1 - t) + b * t for a, b in zip(c, c[1:])]
        c = c[0]; g = np.gradient(c, axis=0); g /= np.linalg.norm(g, axis=1)[:, None] + 1e-9; s = t[:, 0]; k = np.where(s < back, tip + (1 - tip) * np.sin(np.pi / 2 * s / back), np.cos(np.pi / 2 * (s - back) / (1 - back)) ** .9) * w / 2; o = np.stack([-g[:, 1], g[:, 0]], 1) * k[:, None]
        self.poly(*(c + o), *(c - o)[::-1], on=on)
    def tongue(self, pts, w, flat=.25, power=1.0, n=40):
        """a flame through these points: as wide as w (or from one width to another) at first, then ever thinner"""
        q = np.array([pts[0], *pts, pts[-1]], float); c = []
        for a, b, d, e in zip(q, q[1:], q[2:], q[3:]):
            for t in np.linspace(0, 1, n // len(pts), endpoint=False): c.append(.5 * (2 * b + (d - a) * t + (2 * a - 5 * b + 4 * d - e) * t * t + (3 * b - a - 3 * d + e) * t ** 3))
        c = np.array(c + [q[-1]]); g = np.gradient(c, axis=0); g /= np.linalg.norm(g, axis=1)[:, None] + 1e-9; s = np.linspace(0, 1, len(c)); k = np.where(s < flat, 1, ((1 - s) / (1 - flat)) ** power) * w / 2; o = np.stack([-g[:, 1], g[:, 0]], 1) * k[:, None]; self.poly(*(c + o), *(c - o)[::-1])
    def line(self, pts, w, on=1):
        for a, b in zip(pts, pts[1:]): self.d.line(self.T([a, b]), fill=255 * on, width=int(w * P))
        [self.disc(x, y, w / 2, on) for x, y in pts]
    def zag(self, pts, w0, w1):
        """a bolt of lightning, wide at its start"""
        p = np.array(pts, float); n = len(p); up, lo = [], []
        for k in range(n):
            a, b = p[max(0, k - 1)], p[min(n - 1, k + 1)]; g = (b - a) / np.linalg.norm(b - a); o = np.array([-g[1], g[0]]) * (w0 + (w1 - w0) * k / (n - 1)) / 2; up.append(p[k] + o); lo.append(p[k] - o)
        self.poly(*up, *lo[::-1])
    def star(self, x, y, r, a=0, n=5, k=.42): self.poly(*[(x + np.cos(a + np.pi * i / n) * r * (k if i & 1 else 1), y + np.sin(a + np.pi * i / n) * r * (k if i & 1 else 1)) for i in range(2 * n)])
    def texels(self, deep, soft=1.0):
        m = np.array(self.im) > 127; x0, y0, x1, y1 = self.box; one = P * self.H / (y1 - y0); m = np.pad(m, 40, mode="edge")
        m = edt(edt(~m) <= .55 * one) > .55 * one; m = edt(~(edt(m) > .3 * one)) <= .3 * one          # no slits and no hairs finer than a texel: they would only flicker
        v = np.where(m, .5 + .5 * np.minimum(1, edt(m) / (deep * P)), .5 - .5 * np.minimum(1, edt(~m) / (one * 1.3 * soft)))[40:-40, 40:-40]
        return np.array(Image.fromarray((v * 255).astype(np.uint8)).resize((x1 - x0, y1 - y0), Image.BOX))


def flames(p):
    """hot rod: a front that burns, and long tongues that lick back from it"""
    if p.area == "side":
        p.poly((0, .0), (1.20, .0), (1.26, .10), (1.16, .20), (1.28, .33), (1.14, .46), (1.22, .60), (1.10, .72), (0, .72))
        for q, w in (([(1.0, .56), (1.45, .58), (1.95, .50), (2.45, .60), (3.05, .55), (3.75, .64)], .19), ([(1.0, .33), (1.50, .34), (1.95, .25), (2.45, .37), (2.95, .30), (3.35, .40)], .18), ([(1.0, .10), (1.45, .11), (1.85, .045), (2.30, .15), (2.75, .10)], .16)): p.tongue(q, w, .12, .8)
        for q, w in (([(2.05, .15), (2.35, .22), (2.75, .19), (3.15, .28)], .055), ([(2.75, .43), (3.1, .48), (3.5, .44), (4.0, .52)], .06), ([(3.2, .20), (3.6, .28), (4.0, .22), (4.35, .32)], .07)): p.blade(q, w)
    else:
        n = 1 if p.area == "hood" else 1.08; p.poly((0, 0), (.24, 0), (.18, .09), (.25, .20), (.17, .31), (.23, .43), (.15, .55), (.2, .72), (0, .72))
        for q, w in (([(.1, .0), (1.15, .0)], .17), ([(.1, .20), (.34, .20), (.55, .14), (.75, .19), (.98, .14)], .15), ([(.1, .43), (.34, .43), (.56, .33), (.80, .39), (1.08, .30)], .15), ([(.1, .65), (.30, .65), (.50, .55), (.68, .59), (.88, .52)], .13)): p.tongue([(x * n, y) for x, y in q], w, .22, .85)
        p.blade([(.62, .27), (.80, .29), (.95, .22), (1.14, .22)], .035); p.blade([(.62, .50), (.80, .50), (.95, .42), (1.12, .44)], .04)

def ghost(p):
    """long thin flames, only their outlines"""
    p2 = Pen(p.area); flames(p2); m = np.array(p2.im) > 127; p.im.paste(255, (0, 0), Image.fromarray(((m & (edt(np.pad(m, 9, mode='edge'))[9:-9, 9:-9] < .024 * P)) * 255).astype(np.uint8)))

def lightning(p):
    if p.area == "side":
        p.zag([(.05, .60), (.95, .42), (.80, .34), (1.95, .30), (1.76, .46), (2.85, .40), (2.70, .27), (4.25, .52)], .21, .02)
        for q, w in (([(.85, .36), (1.30, .13), (1.24, .20), (1.75, .06)], .08), ([(1.72, .45), (2.20, .62), (2.14, .54), (2.75, .68)], .08), ([(2.75, .28), (3.10, .12), (3.05, .18), (3.55, .07)], .07), ([(.45, .56), (.80, .67), (.78, .61), (1.2, .68)], .06)): p.zag(q, w, .008)
    else: p.zag([(.02, .10), (.42, .34), (.38, .20), (.80, .46), (.74, .34), (1.18, .62)], .15, .01); p.zag([(.36, .22), (.60, .10), (.58, .16), (.95, .03)], .07, .008); p.zag([(.30, .30), (.44, .52), (.48, .46), (.66, .68)], .07, .008)

def storm(p):
    """a web of thin sparks"""
    r = np.random.default_rng(11)
    def spark(a, b, w, deep):
        q = [np.array(a, float)]; b = np.array(b, float); n = 9 if deep == 2 else 5
        for k in range(1, n + 1): t = k / n; c = np.array(a) * (1 - t) + b * t; q.append(c + (r.uniform(-1, 1, 2) * (.05, .10) if k < n else 0))
        p.zag(q, w, .012)
        if deep:
            for k in range(1, n - 1, 2 if deep == 2 else 3): e = q[k] + np.array((r.uniform(.3, .6) * (1 if p.area == "side" else .5), r.choice((-1, 1)) * r.uniform(.16, .30))); spark(q[k], e, w * .6, deep - 1)
    if p.area == "side": spark((0, .5), (4.3, .42), .075, 2); spark((.1, .2), (3.0, .16), .05, 1)
    else: spark((0, .08), (1.2, .40), .06, 2); spark((0, .45), (1.0, .60), .045, 1)

def tribal(p):
    """hooked blades"""
    B = p.blade
    if p.area == "side":
        B([(.05, .30), (.9, .62), (1.7, .52), (2.35, .16)], .16); B([(2.05, .10), (2.6, .52), (3.4, .60), (4.3, .34)], .15); B([(.55, .10), (1.0, .10), (1.5, .24), (1.75, .44)], .12); B([(1.15, .66), (1.7, .72), (2.1, .60), (2.45, .36)], .10)
        B([(2.45, .08), (3.0, .06), (3.4, .20), (3.55, .40)], .11); B([(2.75, .64), (3.1, .72), (3.6, .66), (3.9, .52)], .08); B([(.15, .52), (.45, .70), (.85, .70), (1.10, .58)], .08); B([(3.35, .10), (3.7, .10), (4.0, .20), (4.1, .32)], .08)
        for a in ([(1.0, .50), (1.15, .36), (1.12, .26), (.98, .20)], [(2.95, .50), (3.12, .40), (3.10, .30), (2.95, .22)], [(1.85, .42), (2.0, .56), (2.2, .62), (2.4, .60)]): B(a, .08, tip=1, back=.15)
    else:
        B([(.02, .05), (.40, .02), (.70, .16), (.86, .46)], .13); B([(1.18, .02), (.85, .02), (.62, .22), (.55, .52)], .11); B([(.10, .30), (.35, .18), (.55, .30), (.60, .60)], .10); B([(.12, .58), (.22, .42), (.36, .42), (.46, .62)], .07); B([(.80, .10), (1.0, .16), (1.10, .34), (1.08, .56)], .09)

def blades(p):
    """long swept thorns"""
    if p.area == "side":
        for x0, y0, x1, y1, w, h in ((.05, .16, 3.0, .34, .14, .30), (.6, .52, 3.7, .60, .13, -.20), (1.6, .10, 4.3, .30, .11, .16), (2.4, .44, 4.35, .48, .09, .10)): p.blade([(x0, y0), (x0 + (x1 - x0) * .4, y0 + h), (x1, y1)], w, back=.45)
        for x, y, s in ((.95, .36, 1), (1.45, .40, 1), (1.95, .39, 1), (1.35, .46, -1), (1.95, .47, -1), (2.6, .23, 1), (3.1, .29, -1), (3.5, .33, 1)): p.blade([(x, y), (x + .10, y + s * .08), (x + .36, y + s * .15)], .075, tip=1, back=.1)
    else:
        for y0, x1, y1, w in ((.03, 1.18, .04, .09), (.18, 1.10, .34, .10), (.34, .95, .58, .10)): p.blade([(.02, y0), (.5, y0 - .02), (x1, y1)], w, back=.4)
        for x, y, s in ((.35, .18, 1), (.60, .21, -1), (.42, .37, 1), (.62, .05, 1)): p.blade([(x, y), (x + .06, y + s * .07), (x + .22, y + s * .12)], .06, tip=1, back=.1)

def claws(p):
    """four rips through the paint"""
    r = np.random.default_rng(3)
    def rip(a, b, w):
        a, b = np.array(a), np.array(b); g = (b - a) / np.linalg.norm(b - a); o = np.array((-g[1], g[0])); t = np.linspace(0, 1, 22); k = np.sin(np.pi * t ** .8) ** .7 * w / 2; j = lambda: k * r.uniform(.72, 1.25, 22); m = [a + (b - a) * s + o * .035 * np.sin(s * 3) for s in t]
        p.poly(*[c + o * d for c, d in zip(m, j())], *[c - o * d for c, d in zip(m, j())][::-1])
    if p.area == "side": [rip((x, .70 - y), (x + 1.05, .02 + y * .4), w) for x, y, w in ((1.02, .10, .11), (1.38, .02, .16), (1.78, .02, .16), (2.16, .08, .11))]
    else: [rip((.08 + k * .07, .06 + k * .17), (1.08 - k * .02, .12 + k * .19), w) for k, w in enumerate((.075, .085, .070))]

def tiger(p):
    r = np.random.default_rng(8)
    if p.area == "side":
        for k in range(15): x = .18 + k * .285; up = k % 2; y = r.uniform(.26, .40); p.blade([(x, .73 if up else -.01), (x + .10, .55 if up else .16), (x - .05, y + .05), (x + r.uniform(.1, .22), y)], r.uniform(.12, .16), tip=.9, back=.2)
        for k in range(7): x = .45 + k * .56; p.blade([(x, .42), (x + .08, .36), (x + .02, .30), (x + .1, .22)], .055)
    else: [p.blade([(.08 + k * .19, .73), (.16 + k * .19, .50), (.05 + k * .19, .30), (.16 + k * .19, .12 + .08 * (k % 2))], .10, tip=.9, back=.2) for k in range(6)]

def splatter(p):
    r = np.random.default_rng(21)
    def blot(x, y, s, n):
        a = np.sort(r.uniform(0, 2 * np.pi, n)); q = []
        for k in range(n): q += [(x + np.cos(a[k] - .13) * s * .72, y + np.sin(a[k] - .13) * s * .72), (x + np.cos(a[k]) * s * r.uniform(1.0, 1.75), y + np.sin(a[k]) * s * r.uniform(1.0, 1.5))]
        p.disc(x, y, s * .84); p.poly(*q)
        for _ in range(n): b, d = r.uniform(0, 2 * np.pi), r.uniform(1.3, 2.7) * s; p.disc(x + np.cos(b) * d * 1.3, y + np.sin(b) * d, s * r.uniform(.07, .22))
    if p.area == "side": [blot(*b) for b in ((.55, .40, .20, 13), (1.35, .24, .13, 11), (1.95, .50, .15, 12), (2.75, .28, .19, 13), (3.45, .52, .11, 10), (3.95, .26, .12, 10))]
    else: [blot(*b) for b in ((.30, .20, .17, 12), (.78, .46, .15, 12), (1.02, .12, .08, 9), (.20, .58, .07, 8))]

def checkers(p):
    """a flag that comes apart towards the tail"""
    if p.area == "side":
        s = .12
        for i in range(36):
            for j in range(6):
                k = s * np.clip(1.16 - (i * s / 4.3) ** 1.3 * 1.05, 0, 1.02) / 2; x, y = (i + .5) * s, (j + .5) * s
                if (i + j) % 2 == 0 and k > .012: p.poly((x - k, y - k), (x + k, y - k), (x + k, y + k), (x - k, y + k))
    else:
        s = .12
        for i in range(11):
            for j in range(6):
                k = s * np.clip(1.15 - i / 11, 0, 1.02) / 2; x, y = (i + .5) * s, (j + .5) * s
                if (i + j) % 2 == 0: p.poly((x - k, y - k), (x + k, y - k), (x + k, y + k), (x - k, y + k))

def shards(p):
    """broken glass"""
    r = np.random.default_rng(14); L = p.L
    if p.area == "side":
        for x0, y0, x1, y1, x2, y2 in ((.0, .10, 1.55, .66, .25, .68), (.35, .04, 2.30, .60, 1.75, .66), (.85, .03, 1.75, .05, 2.75, .48), (1.95, .06, 2.85, .10, 3.35, .52), (2.55, .60, 3.00, .52, 3.70, .69), (3.10, .10, 3.55, .22, 4.05, .50), (3.65, .14, 3.85, .14, 4.32, .42), (2.05, .62, 2.40, .57, 2.5, .69)): p.poly((x0, y0), (x1, y1), (x2, y2))
        for _ in range(9): x, y, s = r.uniform(2.2, 4.1), r.uniform(.08, .62), r.uniform(.05, .09); a = r.uniform(0, 6); p.poly(*[(x + np.cos(a + k) * s * 1.6, y + np.sin(a + k) * s) for k in (0, 1.9, 3.6)])
    else:
        for q in (((.02, .0), (.62, .0), (.10, .26)), ((.05, .34), (.66, .06), (.42, .40)), ((.08, .44), (.44, .46), (.20, .70)), ((.74, .02), (1.15, .0), (.82, .24)), ((.56, .42), (.98, .22), (.80, .62))): p.poly(*q)

def camo(p):
    r = np.random.default_rng(2); h, w = np.array(p.im).shape; n = np.zeros((h, w))
    for k, a in ((5, 1.0), (11, .45)): g = r.normal(size=(max(3, int(p.H * k * .9) + 2), int(p.L * k * .62) + 3)).astype(np.float32); n += a * np.array(Image.fromarray(g).resize((w, h), Image.BICUBIC))
    p.im.paste(255, (0, 0), Image.fromarray(((n > np.quantile(n, .54)) * 255).astype(np.uint8)))

def circuit(p):
    w = .030
    if p.area == "side":
        for k, y in enumerate((.10, .22, .34, .46, .58)):
            x = 0; q = [(0, y)]; r = np.random.default_rng(40 + k)
            while x < 3.0 + .25 * k: s = r.uniform(.35, .8); x += s; q.append((x, y)); d = (r.choice((-1, 1)) * .06); q.append((x + .09, y + d)); x += r.uniform(.25, .5); q.append((x, y + d)); q.append((x + .09, y)); x += .09
            p.line(q, w); p.disc(*q[-1], .048); p.disc(*q[-1], .018, 0)
        for x, y in ((.8, .28), (1.6, .52), (2.3, .16), (3.1, .40)): p.poly((x, y - .075), (x + .26, y - .075), (x + .26, y + .075), (x, y + .075)); p.poly((x + .05, y - .035), (x + .21, y - .035), (x + .21, y + .035), (x + .05, y + .035), on=0)
    else:
        for q in ([(0, .08), (.40, .08), (.55, .20), (1.05, .20)], [(0, .24), (.30, .24), (.48, .40), (.90, .40)], [(0, .42), (.20, .42), (.38, .58), (.72, .58)], [(.62, .05), (1.12, .05)]): p.line(q, w); p.disc(*q[-1], .046); p.disc(*q[-1], .017, 0)

def stars(p):
    if p.area == "side":
        for k, (x, y, s) in enumerate(((.42, .36, .27), (1.05, .50, .16), (1.28, .20, .15), (1.75, .42, .17), (2.10, .16, .11), (2.35, .56, .11), (2.68, .34, .13), (3.05, .55, .08), (3.12, .18, .09), (3.50, .38, .09), (3.80, .56, .06), (3.88, .22, .065), (4.18, .40, .055))): p.star(x, y, s, .3 + k * .7)
    else: [p.star(x, y, s, a) for x, y, s, a in ((.30, .0, .24, 0), (.36, .42, .17, .5), (.72, .20, .14, 1.2), (.82, .52, .10, .2), (1.02, .06, .09, .8), (1.08, .36, .07, 0))]

def waves(p):
    """breakers with curling crests"""
    if p.area == "side":
        x = np.linspace(0, 4.4, 90); p.poly((0, 0), *zip(x, .13 + .05 * np.sin(x * 4.6)), (4.4, 0))
        for k in range(5):
            c = .30 + k * .86; s = 1 - k * .10; B = lambda q, w, **kw: p.blade([(c + a * s, b * s) for a, b in q], w * s, **kw)
            B([(-.10, .08), (.16, .18), (.20, .66), (.62, .72), (.72, .46)], .20, tip=1, back=.12); B([(.20, .06), (.42, .16), (.40, .44), (.58, .44)], .085, tip=1, back=.1); p.disc(c + .83 * s, .56 * s, .028); p.disc(c + .78 * s, .38 * s, .02)
    else:
        for x, y, s in ((.05, .10, 1), (.42, .26, .9), (.78, .12, .8)): p.blade([(x, y - .1), (x + .16 * s, y + .02), (x + .16 * s, y + .36 * s), (x + .44 * s, y + .38 * s), (x + .46 * s, y + .20 * s)], .12 * s, tip=1, back=.12)
        p.blade([(0, .55), (.4, .66), (.8, .56), (1.2, .66)], .06)

def scallops(p):
    """the long points of the fifties"""
    if p.area == "side":
        p.poly((0, .02), (.42, .02), (.42, .68), (0, .68))
        for y, x in ((.60, 2.5), (.36, 4.2), (.12, 2.9)): p.poly((.40, y - .095), (.40, y + .095), (.9, y + .070), (x, y + .004), (x, y - .004), (.9, y - .070))
        for y in (.24, .48): p.disc(.42, y, .052, 0)
    else:
        p.poly((0, 0), (.14, 0), (.14, .72), (0, .72))
        for y, x in ((0, 1.18), (.24, .85), (.48, 1.02), (.70, .7)): p.poly((.13, y - .095), (.13, y + .095), (.30, y + .066), (x, y + .004), (x, y - .004), (.30, y - .066))
        for y in (.12, .36, .59): p.disc(.145, y, .034, 0)

def halftone(p):
    """dots that fade away"""
    s = .10
    for i in range(int(p.L / s * 1.16) + 2):
        for j in range(9):
            x, y = i * s * .866, (j + .5 * (i & 1)) * s; t = x / p.L + (.18 * (y / p.H - .5) if p.area == "side" else 0); k = s * .60 * np.clip(1.08 - t * 1.12, 0, 1)
            if k > .012: p.disc(x, y, k)

DESIGNS = [flames, ghost, lightning, storm, tribal, blades, claws, tiger, splatter, checkers, shards, camo, circuit, stars, waves, scallops, halftone]
DEEP = dict(ghost=.02, storm=.03, circuit=.02, camo=.05, tribal=.06, blades=.05, lightning=.07, flames=.10, halftone=.05, checkers=.05)
if __name__ == "__main__":
    sheet = Image.new("L", (128 * 4 * 3 + 20, (64 * 4 + 8) * 6))
    for n, f in enumerate(DESIGNS):
        im = Image.new("L", (128, 64))
        for a in AREA: p = Pen(a); f(p); im.paste(Image.fromarray(p.texels(DEEP.get(f.__name__, .06))), AREA[a][0][:2])
        q = np.round(np.array(im) / 17).astype(np.uint8) * 17; Image.fromarray(q).save(os.path.join(OUT, "d_%s.i4.png" % f.__name__))
        big = np.array(Image.fromarray(q).resize((512, 256), Image.BILINEAR)); sheet.paste(Image.fromarray(np.where(big > 127, big, big // 8).astype(np.uint8)), (n % 3 * 518, n // 3 * 264))
    if len(sys.argv) > 1: sheet.save(sys.argv[1])
