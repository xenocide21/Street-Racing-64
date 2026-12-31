#!/usr/bin/env python3
"""The finale's score: 78 bars at 150 a minute, 124.8 s, on the instruments of tools/gen_music.py. A beat is twelve pictures of the film, so every cut
falls on one. E minor, and in the end E major. It brings back what was heard before: the first trailer's tune, the siren of the third, and
the song of the title screen. python3 score.py out.wav"""
import os, sys
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen_music as M
M.T0 = 0.0; M.BEAT = .4; M.BAR = 1.6; M.STEP = .1
from gen_music import *
BARS = 78
S = Song(BARS * BAR + .5); E = E1 + 12
def at(b, q=0): return b * BAR + q * STEP
def hit(b, q=0, g=1.0): S.put(at(b, q), boom(1.4), .62 * g, 0, .1); S.put(at(b, q), CRASH, .42 * g, .2, .25)
def cut(b, seed, g=1.0): S.put(at(b), clank(seed, .9), .26 * g, (-1) ** seed * .35, .8)
def swish(b, g=.15): S.put(max(0, at(b) - .30), norm(np.array(whoosh(.62))), g, float(rng.uniform(-.5, .5)))
def roll(b, d=1.0, g=.36):
    n = int(16 * d)
    for k in range(n): p = k / n; S.put(at(b, k), SNARE, .07 + g * p * p, 0, .2)
def hole(a, b, wet=.2):
    i, j = int(at(a) * SR), int(at(b) * SR); S.x[i:i + 300] *= np.linspace(1, 0, 300)[:, None]; S.x[i + 300:j] = 0; S.wet[i:j] *= wet
def siren(t0, d, g, pan0=0.0, pan1=0.0, near=.2, drop=1.0):
    t = T(d); f = (640 + 520 * np.abs(((t / 2.3) % 1) * 2 - 1) ** .8) * np.interp(t, [0, d * .45, d * .6, d], [1, 1, drop, drop])
    x = filt(np.tanh(2 * saw(f, t, 0, 5000)), lambda q: bp(1100, .7)(q) * lp(900 + 3500 * near, 1)(q)); x = norm(x) * np.interp(t, [0, d * .3, d * .5, d * .75, d], [0, .5, 1, .5, 0]); pan = np.linspace(pan0, pan1, len(t)); i = int(t0 * SR); n = min(len(x), len(S.x) - i)
    for c, k in ((0, np.minimum(1, 1 - pan)), (1, np.minimum(1, 1 + pan))): S.x[i:i + n, c] += (x * k * g)[:n]; S.wet[i:i + n, c] += (x * k * g * (1.1 - near))[:n]
RIFFS = [[(0, 0), (3, 0), (4, 0), (6, 3), (8, 0), (11, 0), (12, 5), (14, 6)], [(0, 0), (3, 0), (4, 0), (6, 3), (8, 7), (10, 5), (12, 3), (14, -2)],
         [(0, 0), (2, 0), (3, 12), (6, 10), (8, 7), (11, 5), (14, 3)], [(0, 0), (3, 0), (4, 0), (6, 3), (8, 5), (10, 7), (12, 10), (14, 12)]]
def riff(b, k, root=0, guitars=1.0, cut_=1500):
    notes = RIFFS[k % 4]
    for i, (q, n) in enumerate(notes):
        end = notes[i + 1][0] if i + 1 < len(notes) else 16; d = (end - q) * STEP; m = E + n + root; S.put(at(b, q), bass(m, round(d * .95, 3), 1.8, cut_), .42)
        if guitars: S.put(at(b, q), chug(m, round(d * .96, 3), end - q > 2), .26 * guitars, -.55); S.put(at(b, q) + .011, chug(m, round(d * .96, 3), end - q > 2), .26 * guitars, .55)
def drums(b, k, ride=False, g=1.0):
    kick, snare, ghost = BREAK[k % 4]; beat(S, b, kick, snare, ghost, "x" * 16 if ride else "x.x.x.x.x.x.x.x.", "......x.......x." if k % 2 else "..............x.", g)
    if ride:
        for q in range(0, 16, 2): S.put(at(b, q), RIDE, .10 * g, -.35)
def chords(b, root, g=1.0):
    for d_, p in ((0, -.55), (.011, .55)):
        for q, d in ((0, 6), (6, 4), (10, 6)): S.put(at(b, q) + d_, chug(E + root, round(STEP * d * .97, 3), True), .27 * g, p)
    for q in range(16): S.put(at(b, q), bass(E + root + (12 if q in (3, 11) else 0), .11, 1.8, 1500), .38 * g)
def tune(b, notes, g=.17, up=0):
    for q, n, d in notes: S.put(at(b, q), lead(E2 + n - 12 + up, round(d * STEP * .98, 3), 1.5), g, .05, .5)
def arp(b, root, g=.05, cut_=3000, ns=None):
    ns = ns or (0, 7, 12, 15 if root in (0, 5) else 16)
    for q in range(16): S.put(at(b, q), stab([E2 + 24 + root + ns[q % 4]], .12, cut_, 18), g, (-1) ** q * .6, .4)
def bell(t0, n, g=.12, d=1.6): t = T(d); S.put(t0, fade(norm(sum(np.sin(2 * np.pi * hz(n) * r * t) * np.exp(-t * k) * a for r, k, a in ((1, 2.4, 1), (2, 3.6, .45), (3.01, 6, .22), (5.4, 11, .12))))), g, float(rng.uniform(-.3, .3)), .8)
FIRST = [[(0, 31, 6), (6, 34, 2), (8, 36, 8)], [(0, 34, 3), (3, 31, 3), (6, 29, 4), (10, 31, 6)], [(0, 32, 6), (6, 36, 2), (8, 39, 8)], [(0, 36, 3), (3, 34, 3), (6, 32, 4), (10, 31, 6)],
         [(0, 34, 6), (6, 36, 2), (8, 38, 8)], [(0, 41, 3), (3, 38, 3), (6, 34, 4), (10, 36, 6)], [(0, 38, 6), (6, 41, 2), (8, 43, 8)], [(0, 41, 3), (3, 38, 3), (6, 36, 2), (8, 38, 8)]]      # the first trailer's tune
FROOT = (0, 0, -4, -4, 3, 3, -2, -2)
WAIL = [(0, 24, 4), (4, 25, 4), (8, 24, 4), (12, 25, 4)]

# ---- 0 to 4: what happened so far. The old tune on bells, a siren far away, then nothing
S.put(0, pad([E1, E1 + 12, B1 + 12], at(3.4), 420, 1.2), .30); S.put(0, pad([E2 + 12, E2 + 19, E2 + 22], at(3), 900, .8), .08, 0, .8)
for q, n in ((2, 31), (8, 34), (10, 36), (18, 34), (21, 31), (24, 29)): bell(at(0, q), E2 + n, .13)
for b in (0, 1.5): S.put(at(b), boom(1.8, 34), .75, 0, .3)
siren(at(1.2), 4.0, .22, -.8, .7, .25); siren(at(1.8), 3.0, .12, .7, -.5, .1)
for q in range(24, 48, 2): S.put(at(0, q), bass(E1 + (1 if q % 16 > 7 else 0), .16, 1.0, 420), .26); S.put(at(0, q), HAT, .06, .3 if q % 4 else -.3)
S.put(at(2), riser(BAR), .34, 0, .2); hole(3, 3.02, 1); S.put(at(3), boom(2.6, 28), .95, 0, .5)
# ---- 4 to 8: one car in the rain. Rhythm of a wiper, the tune again, slower; and the engine takes over
S.put(at(4), pad([E1 + 12, E1 + 19, E1 + 24], at(2.1), 620, .5), .24, 0, .5); S.put(at(6), pad([E1 + 8, E1 + 20, E1 + 24], at(2.0), 760, .4), .26, 0, .5)
for q, n in ((0, 24), (4, 31), (12, 30), (16, 27), (20, 24), (28, 22), (32, 20), (36, 27), (44, 24), (48, 26)): bell(at(4, q), E2 + n, .14, 2.2)
for q in range(0, 48, 8): S.put(at(4, q), KICK, .34); S.put(at(4, q + 4), HAT, .07, .4, .5)
for q in range(32, 58, 2): S.put(at(4, q), bass(E1 - 4 if q < 48 else E1 - 2, .17, 1.0, 300 + 14 * (q - 32)), .24)
S.put(at(6.5), riser(at(1.42)), .40, 0, .2); roll(7, .85, .34); hole(7.86, 8)
# ---- 8 to 11: it is being built, a part on every beat, and each one lands like a wrench
hit(8, g=1.5)
for k in range(3):
    b = 8 + k; beat(S, b, "x...x...x...x...", "....x.......x..." if k < 2 else "....x...x.x.xxxx", "", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", 1.05)
    for q in range(16): S.put(at(b, q), bass(E + (0, 3, 5)[k] + (12 if q % 4 == 3 else 0), .11, 1.8, 900 + 300 * k), .40)
    for j in range(4):
        a = at(b, 4 * j); n = (0, 3, 5)[k] + (0, 0, 7, 3)[j]; S.put(a - .16, drill(.15), .11, (-1) ** j * .5, .3); S.put(a, clank(20 + 4 * k + j, .6), .26, (-1) ** j * .4, .5)
        for d_, p in ((0, -.55), (.011, .55)): S.put(a + d_, chug(E + n, .36, True), .30, p)
        S.put(a, stab([E2 + 12 + n, E2 + 19 + n, E2 + 24 + n], .3, 2600 + 300 * k, 9), .12, 0, .5)
S.put(at(10), riser(BAR), .34, 0, .2)
# ---- 11 to 20: thirty vehicles, one a beat
V_ = (0, 0, -4, -2, 0, 3, -4, -2, 5)
VT = [[(0, 36, 4), (4, 36, 4), (8, 39, 4), (12, 38, 4)], [(0, 36, 4), (4, 31, 4), (8, 34, 8)], [(0, 32, 4), (4, 36, 4), (8, 39, 4), (12, 44, 4)], [(0, 43, 4), (4, 38, 4), (8, 41, 8)]]
for k in range(9):
    b = 11 + k; riff(b, k, V_[k], 1.0) if k < 4 else chords(b, V_[k]); drums(b, k, k >= 4)
    if k >= 4 and k < 8: tune(b, VT[k - 4], .18)
    if k >= 2: arp(b, V_[k], .045)
    for j in range(4): S.put(at(b, 4 * j), clank(100 + 4 * k + j, .35), .10, (-1) ** j * .6, .4)
hit(11, g=1.3); hit(15, g=1.0); hit(18, 4, 1.1); S.put(at(19), riser(BAR), .36, 0, .2); roll(19.5, .5)
# ---- 20 to 28: every place there is, under the first trailer's tune
for k in range(8):
    b = 20 + k; chords(b, FROOT[k]); drums(b, k + 1, True); tune(b, FIRST[k], .20); arp(b, FROOT[k]); hit(b, g=.65 if k else 1.3); swish(b, .16)
    S.put(at(b), pad([E2 + FROOT[k] + n for n in (0, 7, 12)], BAR + .1, 1200, .1), .10, 0, .4)
S.put(at(27), riser(BAR), .30, 0, .2)
# ---- 28 to 34: the races
for k in range(6):
    b = 28 + k; r = (0, 0, 3, 3, -4, -2)[k]; riff(b, k + 1, r, 1.1); drums(b, k + 2, k > 3, 1.05)
    for q, n in ((2, 19), (4, 24), (7, 22), (10, 19), (12, 27), (15, 26)): S.put(at(b, q), stab([E2 + n + r, E2 + n + r + 7, E2 + n + r + 12], .2, 3400, 14), .11, (-1) ** q * .4, .5)
    cut(b, 40 + k, .9); cut(b + .5, 50 + k, .7); swish(b + .5, .12)
hit(28, g=1.3); hit(32, g=.8); S.put(at(33), riser(BAR * .95), .36, 0, .2); hole(33.75, 34, .4)
# ---- 34 to 42: the hunt. A held breath, then the siren's two notes over everything
S.put(at(34), boom(2.8, 28), 1.0, 0, .4); S.put(at(34), pad([E1 + 12, E1 + 13, E1 + 19], at(2.0), 560, .2), .24, 0, .5); siren(at(34.0), 3.4, .24, .9, -.6, .4)
for q in range(0, 30, 2): S.put(at(34, q), bass(E1 + (1 if q % 16 > 7 else 0), .16, 1.2, 380 + 16 * q), .32); S.put(at(34, q), HAT, .08 + .004 * q, .3 if q % 4 else -.3)
for q in (0, 6, 8, 14, 16, 22, 24): S.put(at(34, q), KICK, .75)
roll(35.5, .5, .4); siren(at(35.2), 3.0, .16, -.9, .9, .5, .92)
for k in range(6):
    b = 36 + k; r = (0, 0, 3, 1, 0, -2)[k]
    if k in (2, 3):         # they ram: half the speed
        beat(S, b, "x..x......x..x..", "........x.......", "", "x.x.x.x.x.x.x.x.", "..............x.", 1.12)
        for q, n, d in ((0, 0, 3), (3, 0, 5), (10, 1, 3), (13, 0, 3)): S.put(at(b, q), bass(E + r + n, round(d * STEP * .95, 3), 2.0, 1300), .46); S.put(at(b, q), chug(E + r + n, round(d * STEP * .97, 3), True), .30, -.55); S.put(at(b, q) + .011, chug(E + r + n, round(d * STEP * .97, 3), True), .30, .55)
        S.put(at(b), clank(30 + k, 1.2), .34, (-1) ** k * .4, .8)
    else: riff(b, k, r, 1.05); drums(b, k + 1, True, 1.05)
    tune(b, [(q, n + r + (12 if k > 3 else 0), d) for q, n, d in WAIL], .14)
hit(36, g=1.4); hit(38, g=1.2); hit(40, g=1.2); S.put(at(41), riser(BAR * .9), .36, 0, .2); hole(41.75, 42, .4)
# ---- 42 to 50: down low. The car dances, and the title screen's song plays for it
TS = {0: ((0, 19, 6), (8, 24, 4), (12, 22, 4)), 1: ((0, 19, 12),), 2: ((0, 20, 6), (8, 24, 4), (12, 27, 4)), 3: ((0, 26, 8), (8, 22, 8)), 4: ((0, 19, 6), (8, 24, 4), (12, 26, 4)), 5: ((0, 27, 12),), 6: ((0, 27, 4), (4, 26, 4), (8, 24, 8)), 7: ((0, 22, 8), (8, 26, 8))}
for k in range(8):
    b = 42 + k; r = (0, 0, -4, -2)[k % 4]; quiet = k in (4, 5)
    beat(S, b, "x..x..x...x....." if not quiet else "x.......x.......", "....x.......x...", "", "x.xxx.xxx.xxx.xx" if not quiet else "x...x...x...x...", "..x...x...x...x." if not quiet else "", .95 if not quiet else .7)
    for q, n in ((0, 0), (3, 0), (6, 12), (8, 0), (10, 7), (11, 0), (14, 10)): S.put(at(b, q), bass(E + n + r, .2, 1.4, 900), .50)
    for q in (2, 5, 10, 13): S.put(at(b, q), stab([E2 + 12 + r + n for n in ((0, 3, 7, 10) if r == 0 else (0, 4, 7, 11))], .16, 2400, 12), .16, (-1) ** q * .3, .35)
    for q in (0, 4, 8, 12): S.put(at(b, q), clank(200 + q, .18), .08, .5, .3)
    for q, n, d in TS[k]: S.put(at(b, q), lead(E2 + n, round(d * STEP * .97, 3)), .13, 0, .5)
    S.put(at(b), pad([E2 + r + n for n in ((0, 7, 15) if r == 0 else (0, 7, 16))], BAR + .1, 900, .15), .10, 0, .4)
hit(42, g=.9); hit(48, g=.7); S.put(at(49), riser(BAR), .32, 0, .2); roll(49.5, .5)
# ---- 50 to 56: four of you
G_ = (0, 3, -4, -2, 0, 5)
GT = [[(0, 36, 3), (3, 36, 1), (4, 39, 4), (8, 43, 8)], [(0, 46, 6), (6, 43, 2), (8, 39, 8)], [(0, 44, 6), (6, 43, 2), (8, 39, 4), (12, 36, 4)], [(0, 38, 6), (6, 41, 2), (8, 46, 8)], [(0, 43, 3), (3, 43, 1), (4, 46, 4), (8, 48, 8)], [(0, 45, 4), (4, 44, 4), (8, 41, 8)]]
for k in range(6):
    b = 50 + k; chords(b, G_[k]); drums(b, k + 1, True); tune(b, GT[k], .19); arp(b, G_[k], .055)
    if k < 4: cut(50 + k * .25, 70 + k, 1.0)
hit(50, g=1.2); hit(54, g=.8); swish(52, .15); S.put(at(55), riser(BAR), .36, 0, .2); roll(55, 1.0, .40)
# ---- 56 to 66: all of it, faster and faster, and the last race
FIN = (0, -4, 3, -2, 0, -4, 0, 3, -4, -2)
FT = [[(0, 43, 6), (6, 46, 2), (8, 48, 8)], [(0, 48, 3), (3, 46, 3), (6, 44, 2), (8, 43, 8)], [(0, 46, 6), (6, 50, 2), (8, 51, 8)], [(0, 50, 3), (3, 46, 3), (6, 43, 2), (8, 41, 8)],
      [(0, 43, 4), (4, 48, 4), (8, 51, 4), (12, 50, 4)], [(0, 48, 3), (3, 51, 3), (6, 48, 10)], [(0, 55, 6), (6, 51, 2), (8, 48, 4), (12, 50, 4)], [(0, 51, 6), (6, 50, 2), (8, 46, 8)], [(0, 48, 4), (4, 51, 4), (8, 56, 8)], [(0, 55, 4), (4, 53, 4), (8, 50, 8)]]
for k in range(10): b = 56 + k; chords(b, FIN[k], 1.04); drums(b, k + 2, True, 1.08); tune(b, FT[k], .20); hit(b, g=.6 if k else 1.4); arp(b, FIN[k], .06, 3600)
S.put(at(60), riser(BAR * 2), .30, 0, .2); S.put(at(64), riser(BAR * 2), .46, 0, .2); roll(65, 1.0, .42)
S.room()
i = int(at(66) * SR); S.x[i:i + 400] *= np.linspace(1, 0, 400)[:, None]; S.x[i + 400:] = 0; S.wet[:] = 0
# ---- 66: breath; 66.5: the title, and for the first time it is in major
h = at(66.5); t = T(h - at(66) - .05); u = t / t[-1]; S.put(at(66) + .05, engine(2200 + 4200 * u ** 1.4, 10, 3400) * u ** 3, .55, 0, .2)
t = T(1.8); S.put(h, engine(6200 * np.exp(-t * .42), 10, 1500) * np.exp(-t * 2.2), .30, .5, .6)
S.put(h, boom(3.6, 30), 1.0, 0, .3); S.put(h, clank(77, 1.6), .42, 0, .9); S.put(h, CRASH, .42, 0, .5); S.put(h, chug(E1, 3.0, True), .34, -.4, .5); S.put(h + .012, chug(E, 3.0, True), .26, .4, .5)
for k, (ch, d) in enumerate((((0, 7, 12, 16, 19), 3), ((-4, 3, 8, 12, 20), 1.5), ((-2, 5, 10, 14, 22), 1.5), ((0, 7, 12, 16, 24), 3.4))):
    b = 66.5 + (0, 3, 4.5, 6)[k]; S.put(at(b), pad([E2 + n for n in ch], at(d) + .3, 1500, .25), .24, 0, .45); S.put(at(b), pad([E1 + ch[0], E1 + 12 + ch[0]], at(d) + .2, 500, .1), .30)
    if k: S.put(at(b), boom(1.6, 34), .5, 0, .3); S.put(at(b), CRASH, .12, .2, .4)
for q, n, d in ((16, 31, 6), (22, 34, 2), (24, 36, 12), (40, 34, 3), (43, 31, 3), (46, 32, 14), (64, 32, 6), (70, 36, 2), (72, 38, 14), (92, 36, 4), (96, 40, 22)): S.put(h + q * STEP, lead(E2 + n, round(STEP * d, 3), 1), .10, .1, .9); bell(h + q * STEP, E2 + n + 12, .05)
i = int(at(75.6) * SR); j = int(at(76) * SR); S.x[i:j] *= np.linspace(1, 0, j - i)[:, None]; S.x[j:] = 0; S.wet[i:j] *= np.linspace(1, .3, j - i)[:, None]; S.wet[j:] *= .1
# ---- 76.25: one more thing
for q, n in ((0, 0), (3, 0), (6, 3), (8, 0), (10, 5), (12, 6), (14, 7)): S.put(at(76.25, q), bass(E + n, .16, 1.6, 1100), .5); S.put(at(76.25, q), chug(E + n, .15), .22, .3)
S.put(at(77.25), KICK, .9); S.put(at(77.25), clank(5, .8), .3, 0, .6)
dry = S.x.copy(); S.x[:] = 0; S.room(3.0); S.x += dry
M.OUT = ""; save(os.path.abspath(sys.argv[1])[:-4], S.x[:int(BARS * BAR * SR)], 44100, .70)
