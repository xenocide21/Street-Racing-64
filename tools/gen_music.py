#!/usr/bin/env python3
"""Composes the music of the opening film and of the title screen, with the film's thunder, rain and impacts already in it, so
that they fall exactly on the cuts (numpy only). Writes assets/audio/film.wav and assets/audio/title.wav, stereo.
The film's cuts lie on this music's beats: src/cine.c counts in the same bars."""
import os, sys, wave
import numpy as np
SR = 44100; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "audio"); rng = np.random.default_rng(1247)
BEAT = 60 / 128; BAR = 4 * BEAT; STEP = BEAT / 4; T0 = 8.0                 # bar 0 starts eight seconds in
def bar(b, step=0): return T0 + b * BAR + step * STEP

# ---------------------------------------------------------------- tools
def filt(x, g): n = len(x); f = np.fft.rfftfreq(n * 2, 1 / SR); return np.fft.irfft(np.fft.rfft(x, n * 2) * g(f), n * 2)[:n]
def lp(fc, n=2): return lambda f: 1 / np.sqrt(1 + (f / fc) ** (2 * n))
def hp(fc, n=2): return lambda f: 1 / np.sqrt(1 + (fc / np.maximum(f, 1e-3)) ** (2 * n))
def bp(fc, q): return lambda f: 1 / np.sqrt(1 + (q * (f / fc - fc / np.maximum(f, 1e-3))) ** 2)
def T(d): return np.arange(int(SR * d)) / SR
def noise(d): return rng.standard_normal(int(SR * d))
def norm(x): return x / max(1e-9, np.abs(x).max())
def hz(n): return 440 * 2 ** ((n - 69) / 12)
def saw(f, t, ph=0.0, top=9000):
    """a sawtooth without aliasing; f may be an array"""
    f = np.broadcast_to(np.asarray(f, float), t.shape); p = 2 * np.pi * (np.cumsum(f) / SR + ph); x = np.zeros(len(t))
    for k in range(1, int(min(60, top / f.min())) + 1): x += np.sin(p * k) / k * (f * k < top)
    return x * .6
def fade(x, a=.003, b=.01): n, m = int(a * SR), int(b * SR); x = x.copy(); x[:n] *= np.linspace(0, 1, n); x[-m:] *= np.linspace(1, 0, m); return x
class Song:
    def __init__(self, d): self.x = np.zeros((int(SR * d), 2)); self.wet = np.zeros_like(self.x)
    def put(self, at, y, g=1.0, pan=0.0, wet=0.0, loop=False):
        i = int(round(at * SR)); l, r = g * min(1, 1 - pan), g * min(1, 1 + pan)
        if loop:
            idx = (i + np.arange(len(y))) % len(self.x)
            for c, k in ((0, l), (1, r)): np.add.at(self.x[:, c], idx, y * k); np.add.at(self.wet[:, c], idx, y * k * wet)
            return
        if i < 0: y = y[-i:]; i = 0
        y = y[:len(self.x) - i]; self.x[i:i + len(y), 0] += y * l; self.x[i:i + len(y), 1] += y * r
        if wet: self.wet[i:i + len(y), 0] += y * l * wet; self.wet[i:i + len(y), 1] += y * r * wet
    def room(self, d=2.2, loop=False):
        n = len(self.x)
        for c in (0, 1):
            t = T(d); h = rng.standard_normal(len(t)) * np.exp(-t * 6.9 / d); h = filt(h, lambda f: hp(220)(f) * lp(4200, 1)(f)); h /= np.sqrt((h ** 2).sum()); m = n if loop else n + len(h)
            self.x[:, c] += np.fft.irfft(np.fft.rfft(self.wet[:, c], m) * np.fft.rfft(h, m), m)[:n]

# ---------------------------------------------------------------- drums
t = T(.42); KICK = norm(np.tanh(2.4 * np.sin(2 * np.pi * (46 * t + 7.5 * (1 - np.exp(-t * 34)))) * np.exp(-t * 8)) + .25 * filt(noise(.42), hp(1800)) * np.exp(-t * 190))
t = T(.30); SNARE = norm(.9 * np.sin(2 * np.pi * (182 * t + 1.8 * (1 - np.exp(-t * 40)))) * np.exp(-t * 19) + 1.0 * norm(filt(noise(.30), lambda f: hp(900)(f) * lp(9500)(f))) * np.exp(-t * 15) + .5 * norm(filt(noise(.30), bp(2300, 1.4))) * np.exp(-t * 34)); SNARE = norm(np.tanh(SNARE * 2.2))
t = T(.05); HAT = norm(filt(noise(.05), hp(7200)) * np.exp(-t * 90)); t = T(.28); OPEN = norm(filt(noise(.28), hp(6400)) * np.exp(-t * 14)); t = T(.10); RIDE = norm(sum(np.sin(2 * np.pi * f * t) for f in (3170, 4230, 5380, 6890, 8110)) * np.exp(-t * 32))
t = T(1.8); CRASH = norm(filt(noise(1.8), lambda f: hp(3200)(f) * lp(13000)(f)) * np.exp(-t * 2.6)); t = T(.35); TOM = lambda f: norm(np.sin(2 * np.pi * (f * t + 2.2 * (1 - np.exp(-t * 26)))) * np.exp(-t * 9))
def boom(d=2.6, f=34): t = T(d); return norm(np.tanh(3 * np.sin(2 * np.pi * (f * t + 11 * (1 - np.exp(-t * 11)))) * np.exp(-t * 1.9)) + .5 * filt(noise(d), lp(700)) * np.exp(-t * 9))
def clank(seed, d=.7):
    """something metal struck"""
    r = np.random.default_rng(seed); t = T(d); return norm(sum(np.sin(2 * np.pi * f * t + r.random() * 6) * np.exp(-t * k) / (1 + n * .3) for n, (f, k) in enumerate(zip(np.sort(r.uniform(310, 5200, 11)), np.sort(r.uniform(6, 30, 11))))) + .4 * filt(noise(d), hp(2500)) * np.exp(-t * 80))
def riser(d, lo=300, hi=7000):
    n = int(SR * d); out = np.zeros(n); w = 4096; x = rng.standard_normal(n + w); win = np.hanning(w); f = np.fft.rfftfreq(w, 1 / SR)
    for i in range(0, n, w // 2):
        q = i / n; y = np.fft.irfft(np.fft.rfft(x[i:i + w] * win) * bp(lo * (hi / lo) ** q, 1.6)(f), w)[:max(0, min(w, n - i))]; out[i:i + len(y)] += y * q * q
    return norm(out)
def whoosh(d=.8): return riser(d * .55, 400, 3800).tolist() + (riser(d * .45, 250, 3800)[::-1]).tolist()
def drill(d=.26):
    """an air wrench"""
    t = T(d); k = np.sign(np.sin(2 * np.pi * 34 * t)) * .5 + .5; return fade(norm((saw(np.linspace(420, 610, len(t)), t) + .8 * filt(noise(d), bp(3300, 1.2))) * (.35 + .65 * k)), .004, .03)
def engine(rpm, cyl=8, cut=1600):
    """exhaust pulses at these revs (an array)"""
    ph = np.cumsum(rpm / 120 * cyl) / SR; x = np.exp(-7 * (ph % 1)) * (1 + .22 * np.sin(np.pi * np.floor(ph) * .5 + 1)); x = x - filt(x, lp(18)); return norm(np.tanh(1.8 * norm(filt(x + .05 * rng.standard_normal(len(x)), lambda f: lp(cut)(f) * hp(34)(f) + .8 * bp(150, 1.5)(f)))))

# ---------------------------------------------------------------- instruments
_kept = {}
def kept(name, f):
    if name not in _kept: _kept[name] = f()
    return _kept[name]
def bass(n, d, bite=1.0, cut=900):
    def make():
        t = T(d); f = hz(n); x = saw(f * 1.006, t, .1) + saw(f * .994, t, .55) + .9 * np.sin(2 * np.pi * f * t); x = np.tanh(1.6 * bite * x); env = np.exp(-t * 3.2); a = filt(x, lp(cut * .45)); b = filt(x, lp(cut * 2.2)); return fade(norm(a * (1 - env * .7) + b * env * .7), .002, .012)
    return kept(("bass", n, d, bite, cut), make)
def chug(n, d, open_=False):
    """an electric guitar's power chord, damped with the palm or left to ring"""
    def make():
        t = T(d); x = sum(saw(hz(n + k) * det, t, ph, 6000) * g for k, g in ((0, 1), (7, .8), (12, .6)) for det, ph in ((1.003, .13), (.997, .71))); x *= np.exp(-t * (1.6 if open_ else 15)); x = filt(x, hp(90)); y = np.tanh(9 * x) + .3 * np.tanh(30 * x)
        return fade(norm(filt(y, lambda f: (lp(3400, 3)(f) * hp(85)(f)) * (1 + .9 * bp(1700, 1.1)(f)))), .002, .012)
    return kept(("chug", n, d, open_), make)
def stab(ns, d, cut=2600, k=7): return kept(("stab", tuple(ns), d, cut, k), lambda: (lambda t: fade(norm(filt(sum(saw(hz(n) * det, t, (n * .37 + det * 91) % 1) for n in ns for det in (1, 1.007, .993)), lp(cut)) * np.exp(-t * k)), .002, .02))(T(d)))
def lead(n, d, bend=0.0):
    def make():
        t = T(d); f = hz(n) * 2 ** (bend * np.exp(-t * 22) / 12) * (1 + .006 * np.sin(2 * np.pi * 5.6 * t) * np.clip(t * 4 - .6, 0, 1)); x = saw(f, t) + saw(f * 1.008, t, .4) + .5 * saw(f * .5, t, .2); return fade(norm(np.tanh(1.7 * filt(x, lp(3800)))) * np.exp(-t * 1.2), .004, .03)
    return kept(("lead", n, d, bend), make)
def pad(ns, d, cut=1100, a=.8):
    t = T(d); x = sum(saw(hz(n) * det, t, (n * .37 + det * 91) % 1, 5000) for n in ns for det in (1, 1.004, .996)); x = norm(filt(x, lp(cut))); return x * np.minimum(1, t / a) * np.minimum(1, (d - t) / a)

E1, G1, A1, B1, C2, D2, E2 = 28, 31, 33, 35, 36, 38, 40
def beat(S, b, kick, snare, ghost="", hat="x.x.x.x.x.x.x.x.", opened="", g=1.0, loop=False):
    p = dict(loop=loop)
    for q in range(16):
        at = bar(b, q)
        if kick[q] == "x": S.put(at, KICK, .95 * g, **p)
        if snare[q] == "x": S.put(at, SNARE, .72 * g, wet=.10, **p)
        if ghost and ghost[q] == "x": S.put(at, SNARE, .20 * g, .15, **p)
        if hat[q] == "x": S.put(at + (.006 if q % 2 else 0), HAT, (.26 if q % 4 == 0 else .17) * g, .25, **p)
        if opened and opened[q] == "x": S.put(at, OPEN, .22 * g, -.2, **p)
BREAK = [("x.x.......xx....", "....x.......x...", ".......x.x.....x"), ("x.x.......x.....", "....x.........x.", ".......x.x..x..."), ("x.x...x...xx....", "....x.......x...", ".......x.x....xx"), ("x..x......x..x..", "....x..x....x.xx", ".........x......")]
RIFF = [[(0, 0), (2, 0), (3, 0), (6, 3), (8, 0), (10, 0), (11, 0), (13, 5), (14, 6)], [(0, 0), (2, 0), (3, 0), (6, 3), (8, 5), (10, 5), (12, 3), (14, -2)]]

# ================================================================ the film
def film():
    S = Song(77.0)
    # ---- the city sleeps: thunder, rain, an engine somewhere, and the pressure rising until the two cars come past
    d = 8.1; r = np.stack([filt(noise(d), lambda f: hp(900)(f) * lp(7000, 1)(f)) for _ in (0, 1)], 1); r /= np.abs(r).max(); env = np.minimum(1, T(d) / 1.2) * np.minimum(1, (d - T(d)) / .15); S.x[:len(r)] += r * env[:, None] * .20
    for k in range(260): S.put(rng.uniform(.2, 7.7), HAT[:500] * np.linspace(1, 0, 500), rng.uniform(.01, .05), rng.uniform(-.8, .8))
    for at, g, seed in ((.35, .95, 1), (4.05, .55, 2)):
        d = 3.6; t = T(d); x = filt(noise(d), lp(150, 1)) * np.exp(-t * 1.1) * (1 + .8 * np.interp(t * 9, np.arange(40), np.random.default_rng(seed).random(40))); x = norm(x) + .5 * norm(filt(noise(d), lambda f: hp(300)(f) * lp(2400)(f))) * np.exp(-t * 11); S.put(at, norm(fade(x, .004, .6)), g * .8, -.2 if seed == 1 else .4, .25)
    t = T(3.6); far = engine(2600 + 2300 * ((t * .8) % 1) + 500 * t / 3.6, 6, 700); S.put(1.6, filt(far, lp(500)) * np.hanning(len(far)), .22, -.5, 1.0)
    S.put(3.2, pad([E1, E1 + 12, B1 + 12], 4.55, 420, 2.4), .34); S.put(5.0, riser(2.75), .30, 0, .2)
    t = T(1.25); pas = engine(5200 + 1500 * t, 8, 2600) * np.exp(3.4 * (t - 1.25)); S.put(6.42, fade(pas, .2, .004), .62, -.35); S.put(6.45, fade(engine(5600 + 1500 * t, 6, 3000) * np.exp(3.4 * (t - 1.25)), .2, .004), .52, .4)
    n = int(7.72 * SR); m = int(8.0 * SR); S.x[n:m] *= np.exp(-np.linspace(0, 9, m - n))[:, None]       # cut to black
    # ---- the gathering: lamps hum and flicker; a low pulse; a blow of metal on every cut
    for b in range(6):
        for q in range(0, 16, 2): S.put(bar(b, q), bass(E1 if (b, q) not in ((3, 12), (3, 14), (5, 12), (5, 14)) else G1, .2, 1.0, 380 + 130 * b), .30 + .03 * b)
        if b >= 1:
            for q in range(16): S.put(bar(b, q), HAT, .05 + .02 * b + (.05 if q % 4 == 2 else 0), .3 if q % 2 else -.3)
        if b >= 2: beat(S, b, "x.........x.....", "........x.......", ".......x......x." if b > 3 else "", "................", g=.72)
        if b >= 2:
            for q, n in enumerate((0, 7, 12, 15, 12, 7, 10, 7, 0, 7, 12, 14, 12, 7, 10, 5)): S.put(bar(b, q), stab([E2 + 24 + n], .16, 900 + 380 * b, 13), .10, (-1) ** q * .5, .5)
    for k, b in enumerate((0, 1.25, 2.25, 3.25, 4.0, 4.75)): S.put(bar(b), clank(20 + k, .9), .34, (-1) ** k * .35, .9); S.put(bar(b), boom(1.0, 40), .34)
    hum = saw(120, T(1.3)) * .5 + filt(noise(1.3), bp(4200, 3)) * .05; gate = np.interp(T(1.3) * 14, np.arange(20), (rng.random(20) > .45).astype(float)); S.put(8.0, fade(norm(hum) * gate), .10, .3, .3)
    S.put(bar(4.9), riser(BAR * 1.1), .26, 0, .2)
    # ---- the starting line: a heartbeat, then a roll that tightens until the light turns green, and nothing
    for k in range(9):
        b = 6 + k * .5; S.put(bar(b), KICK, .85); S.put(bar(b, 3), KICK, .5); S.put(bar(b), bass(E1, .85, 1.3, 320), .40)
    for k, n in enumerate((0, 0, 1, 1, 3, 3, 5, 6, 7)): S.put(bar(6 + k * .5), stab([E2 + 12 + n, E2 + 19 + n], .8, 800 + 260 * k, 3), .13, 0, .6)
    for k in range(32):
        p = k / 32; b = 8.5 + 2 * p; S.put(bar(b), SNARE, .10 + .40 * p * p, 0, .2)
        if p > .5: S.put(bar(b) + STEP, SNARE, .08 + .34 * p * p, 0, .2)
    for q in range(0, 32, 2): S.put(bar(8.5, q), chug(E1 + 12, .14), .10 + .012 * q)
    S.put(bar(8.5), riser(BAR * 2 - .1), .42, 0, .2)
    S.put(bar(10.5), boom(2.0), .95, 0, .3); S.put(bar(10.5), CRASH, .42, 0, .3); S.put(bar(10.5), chug(E1 + 12, 1.7, True), .34, 0, .4)
    for q, f in ((10, 150), (11, 150), (12, 120), (13, 120), (14, 92), (15, 92)): S.put(bar(10.5, q), TOM(f), .62, (q - 12.5) * .16)
    # ---- own the streets: everything
    def heavy(b, k, hi, half=False):
        kick, snare, ghost = BREAK[k % 4]; beat(S, b, kick, snare, ghost, "x.x.x.x.x.x.x.x.", "......x.......x." if k % 2 else "..............x.")
        if hi:
            for q in range(0, 16, 2): S.put(bar(b, q), RIDE, .10, -.35)
        root = (0, 0, 3, -2)[(k // 2) % 4] if hi else 0; notes = RIFF[k % 2]
        for i, (q, n) in enumerate(notes):
            end = notes[i + 1][0] if i + 1 < len(notes) else 16; d = (end - q) * STEP; m = E1 + 12 + n + root
            S.put(bar(b, q), bass(m, round(d * .95, 3), 1.8, 1500), .42); long = end - q > 2
            S.put(bar(b, q), chug(m, round(d * .96, 3), long), .25, -.55); S.put(bar(b, q) + .011, chug(m, round(d * .96, 3), long), .25, .55)
    for k in range(10):
        b = 11.5 + k; heavy(b, k, k >= 5)
        if k in (0, 5): S.put(bar(b), CRASH, .5, .2, .2); S.put(bar(b), boom(1.4), .5)
        if k >= 2:
            for q, n in ((2, 19), (5, 19), (8, 22), (11, 17), (13, 19)): S.put(bar(b, q), stab([E2 + n, E2 + n + 7, E2 + n + 12], .20, 3200, 14), .13, (-1) ** q * .4, .5)
        if k >= 5:
            for q, n, d in (((0, 24, 5), (5, 27, 3), (8, 26, 4), (12, 22, 4)) if k % 2 else ((0, 31, 6), (6, 29, 2), (8, 27, 4), (12, 26, 4))): S.put(bar(b, q), lead(E2 + n, round(d * STEP, 3), 2), .13, .1, .5)
    for at in (5, 9, 14, 19, 24, 27, 30, 34): S.put(bar(11.5, at * 4) - .30, norm(np.array(whoosh(.62))), .15, rng.uniform(-.5, .5))
    S.put(bar(20.5), riser(BAR), .30, 0, .2)
    # ---- built to win: a tighter groove, and an air wrench for every part that goes on
    for k in range(5):
        b = 21.5 + k; last = k == 4
        beat(S, b, "x..x..x...x..... "[:16] if not last else "x.......x.......", "....x.......x..." if not last else "x.x.x.x.xxxxxxxx", "", "x.xxx.xxx.xxx.xx" if not last else "." * 16, "..x...x...x...x." if not last else "", .82)
        for i, (q, n) in enumerate([(0, 0), (3, 0), (6, 12), (8, 3), (10, 5), (11, 0), (14, 10)]):
            if not (last and q > 7): S.put(bar(b, q), bass(E1 + 12 + n, .2, 1.4, 1300), .42)
    S.put(bar(21.5), CRASH, .35, 0, .2)
    for k in range(8):
        at = bar(21.5, (k + 1) * 8); n = (0, 3, 5, 7, 10, 12, 15, 19)[k]; S.put(at - .27, drill(), .20, (-1) ** k * .4, .3); S.put(at, clank(40 + k, .5), .24, (-1) ** k * .3, .5); S.put(at, stab([E2 + 12 + n, E2 + 19 + n, E2 + 24 + n], .5, 3000, 6), .20, 0, .6); S.put(at, boom(.6, 48), .26)
    S.put(bar(25.75), riser(BAR * .75), .36, 0, .2); S.put(bar(25.5), boom(1.5), .6, 0, .3)
    # ---- one last race: the drums twice as busy, the chords ringing out under a tune, and it stops dead
    CH = (0, 3, -4, -2, 0, 5)
    for k in range(6):
        b = 26.5 + k; kick, snare, ghost = BREAK[(k + 2) % 4]; beat(S, b, kick, snare, ghost, "x" * 16, "..x...x...x...x."); m = E1 + 12 + CH[k]
        S.put(bar(b), CRASH, .34, (-1) ** k * .3, .2); S.put(bar(b), boom(1.0), .34)
        for q in range(16): S.put(bar(b, q), bass(m + (12 if q in (3, 11) else 0), .11, 1.8, 1500), .38)
        for g, p in ((0, -.55), (.011, .55)):
            S.put(bar(b) + g, chug(m, round(STEP * 6 * .97, 3), True), .27, p); S.put(bar(b, 6) + g, chug(m, round(STEP * 4 * .97, 3), True), .27, p); S.put(bar(b, 10) + g, chug(m + (0 if k % 2 else 3), round(STEP * 6 * .97, 3), True), .27, p)
        for q, n, d in (((0, 31, 3), (3, 34, 3), (6, 36, 6), (12, 34, 4)), ((0, 36, 3), (3, 34, 3), (6, 31, 6), (12, 29, 4)), ((0, 27, 3), (3, 31, 3), (6, 32, 6), (12, 34, 4)), ((0, 34, 3), (3, 33, 3), (6, 29, 6), (12, 33, 4)), ((0, 36, 3), (3, 39, 3), (6, 43, 6), (12, 41, 4)), ((0, 45, 3), (3, 43, 3), (6, 41, 3), (9, 43, 7)))[k]: S.put(bar(b, q), lead(E2 + n - 12, round(d * STEP * .98, 3), 1.5), .20, .05, .5)
        for q in range(16): S.put(bar(b, q), stab([E2 + 24 + CH[k] + (0, 7, 12, 15)[q % 4]], .12, 3600, 18), .06, (-1) ** q * .6, .4)
    S.put(bar(30.5), riser(BAR * 1.7), .40, 0, .2)
    S.room()
    a, b_ = int(bar(32.25) * SR), int(bar(32.25) * SR) + 500; S.x[a:b_] *= np.linspace(1, 0, b_ - a)[:, None]; S.x[b_:] = 0; S.wet[:] = 0       # complete silence
    # ---- the title: an engine out of the dark, over our heads, and the logo comes down
    hit = bar(34); t = T(hit - 69.75); u = t / t[-1]; S.put(69.75, engine(1500 + 4600 * u ** 1.4, 8, 500 + 0) * u ** 2.4, .30, 0, .3); S.put(69.75, engine(1500 + 4600 * u ** 1.4, 8, 3200) * u ** 5, .62, 0, .2)
    t = T(1.6); S.put(hit, engine(5400 * np.exp(-t * .42), 8, 1500) * np.exp(-t * 2.2), .42, .5, .6)
    S.put(hit, boom(3.6, 30), 1.0, 0, .3); S.put(hit, clank(77, 1.6), .42, 0, .9); S.put(hit, CRASH, .40, 0, .5); S.put(hit, chug(E1, 3.0, True), .34, -.4, .5); S.put(hit + .012, chug(E1 + 12, 3.0, True), .26, .4, .5)
    S.put(hit + .1, pad([E2, B1 + 12, E2 + 12, E2 + 15, E2 + 19], 77 - hit - .1, 1300, .9), .22, 0, .4)
    dry = S.x.copy(); S.x[:] = 0; S.room(3.0); S.x += dry
    return S.x

# ================================================================ the title screen: the film's key, at rest. Sixteen bars that go round
def title():
    """One pulse for all: kick and bass strike together, the arpeggio goes up and down its chord every two beats and starts on the root with every bar, and
    nothing changes its pattern but the fills at the end of each half. The tune comes in with the second half and lands on the beats."""
    global T0
    keep, T0 = T0, 0.0; S = Song(16 * BAR); L = dict(loop=True); minor, major = (0, 7, 12, 15, 19), (0, 7, 12, 16, 19)
    chords = [(0, minor), (0, minor), (-4, major), (-2, major)] * 4
    for b, (r, ch) in enumerate(chords):
        if b in (0, 8): S.put(bar(b), CRASH, .16, .2, .3, **L)
        if b % 4 != 1:                      # the first chord is held for two bars
            n = 2 if b % 4 == 0 else 1; S.put(bar(b), pad([E2 + r + k for k in ch], n * BAR + .12, 1000, .12), .25, 0, .35, **L)
        fill = b % 8 == 7; beat(S, b, "x.......x.x....." if not fill else "x.......x.x.x...", "....x.......x..." if not fill else "....x.......x.xx", "", "x.x.x.x.x.x.x.x.", "..............x." if not fill else "", .52, True)
        for q in range(0, 16, 2): S.put(bar(b, q), bass(E1 + 12 + r + (12 if q == 14 else 0), .2, 1.0, 560), .34 if q in (0, 8, 10) else .21, **L)
        for q in range(16):
            n = ch[(0, 1, 2, 3, 4, 3, 2, 1)[q % 8]]; S.put(bar(b, q), stab([E2 + 12 + r + n], .20, 1500 + 700 * np.sin(np.pi * (b + q / 16) / 8) ** 2, 11), (.125, .07, .09, .07)[q % 4], .22 if q % 8 > 3 else -.22, .30, **L)
    # the tune: step, midi over E2, length in steps
    for b, notes in {8: ((0, 19, 6), (8, 24, 4), (12, 22, 4)), 9: ((0, 19, 12),), 10: ((0, 20, 6), (8, 24, 4), (12, 27, 4)), 11: ((0, 26, 8), (8, 22, 8)),
                     12: ((0, 19, 6), (8, 24, 4), (12, 26, 4)), 13: ((0, 27, 12),), 14: ((0, 27, 4), (4, 26, 4), (8, 24, 8)), 15: ((0, 22, 8), (8, 26, 8))}.items():
        for q, n, d in notes: S.put(bar(b, q), lead(E2 + n, round(d * STEP * .97, 3)), .10, 0, .45, **L)
    S.room(1.6, True); T0 = keep; return S.x

# at the rate the game mixes at, played one to one: any other rate is resampled, which folds the cymbals down into a hiss
def save(name, x, sr=26000, gain=1.0, air=.6):
    shelf = lambda f: .50 + .50 / (1 + (170 / np.maximum(f, 1e-3)) ** 2) + .75 / (1 + (1100 / np.maximum(f, 1e-3)) ** 2) + air / (1 + (4500 / np.maximum(f, 1e-3)) ** 2)      # leaves the drums' weight, brings out what is above it
    x = np.stack([filt(x[:, c], shelf) for c in (0, 1)], 1); x = np.tanh(x * gain); n = len(x); m = int(round(n * sr / SR)); out = np.stack([np.fft.irfft(np.fft.rfft(x[:, c])[:m // 2 + 1], m) * m / n for c in (0, 1)], 1); out = out / max(1, np.abs(out).max() / .97)
    w = wave.open(os.path.join(OUT, name + ".wav"), "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(sr); w.writeframes((out * 32767).astype("<i2").tobytes()); print(name, "%.2f s" % (m / sr), "rms %.3f" % np.sqrt((out ** 2).mean()))

if __name__ == "__main__":
    if "title" not in sys.argv[1:]: save("film", film(), gain=.72)              # "title" alone leaves the film's as it is: its noise falls differently on every machine
    save("title", title(), gain=.8, air=.3)
