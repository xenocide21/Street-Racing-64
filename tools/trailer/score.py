#!/usr/bin/env python3
"""The trailer's score: 52 bars at 128 a minute, 97.5 s, in E minor, on the instruments of tools/gen_music.py.
python3 score.py out.wav"""
import os, sys, wave
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen_music as M
from gen_music import *
M.T0 = 0.0; BARS = 52
S = Song(BARS * BAR + .5); E = E1 + 12
def at(b, q=0): return b * BAR + q * STEP
def hit(b, q=0, g=1.0): S.put(at(b, q), boom(1.4), .62 * g, 0, .1); S.put(at(b, q), CRASH, .42 * g, .2, .25)
def cut(b, seed, g=1.0): S.put(at(b), clank(seed, .9), .26 * g, (-1) ** seed * .35, .8)
def swish(b, g=.15): S.put(at(b) - .30, norm(np.array(whoosh(.62))), g, float(rng.uniform(-.5, .5)))

# ---- 0 to 4, the hook: a low note, a heartbeat, and the pressure rising
S.put(0, pad([E1, E1 + 12, B1 + 12], at(4) - .1, 380, 2.0), .34); S.put(0, pad([E2 + 12, E2 + 19, E2 + 22], at(4) - .1, 700, 3.0), .10, 0, .8)
for b in (0, 1, 1.5, 2, 2.5, 3): S.put(at(b), KICK, .70); S.put(at(b, 3), KICK, .40); S.put(at(b), bass(E1, .85, 1.2, 300), .30)
for k, b in enumerate((0, 1.5, 2.5, 3.25)): cut(b, 60 + k, 1.2); S.put(at(b), boom(1.2, 38), .40)
for k in range(24):
    p = k / 24; S.put(at(2.4 + 1.45 * p), SNARE, .06 + .40 * p * p, 0, .2)
    if p > .6: S.put(at(2.4 + 1.45 * p) + STEP * .5, SNARE, .05 + .30 * p * p, 0, .2)
for q in range(0, 12, 2): S.put(at(3.25, q), chug(E, .14), .14 + .012 * q)
S.put(at(2.4), riser(at(1.45)), .42, 0, .2)

RIFFS = [[(0, 0), (3, 0), (4, 12), (6, 0), (7, 3), (10, 0), (11, 0), (12, 5), (14, 3)], [(0, 0), (3, 0), (4, 12), (6, 0), (7, 3), (10, 7), (12, 6), (14, 5)],
         [(0, 0), (2, 0), (3, 3), (6, 0), (8, 0), (10, 5), (11, 6), (13, 7)], [(0, 0), (3, 0), (4, 10), (6, 7), (8, 5), (10, 3), (12, 0), (14, -2)]]
def riff(b, k, root=0, guitars=1.0, cut_=1500):
    notes = RIFFS[k % 4]
    for i, (q, n) in enumerate(notes):
        end = notes[i + 1][0] if i + 1 < len(notes) else 16; d = (end - q) * STEP; m = E + n + root; S.put(at(b, q), bass(m, round(d * .95, 3), 1.8, cut_), .42)
        if guitars: S.put(at(b, q), chug(m, round(d * .96, 3), end - q > 2), .25 * guitars, -.55); S.put(at(b, q) + .011, chug(m, round(d * .96, 3), end - q > 2), .25 * guitars, .55)
def drums(b, k, ride=False, g=1.0):
    kick, snare, ghost = BREAK[k % 4]; beat(S, b, kick, snare, ghost, "x" * 16 if ride else "x.x.x.x.x.x.x.x.", "......x.......x." if k % 2 else "..............x.", g)
    if ride:
        for q in range(0, 16, 2): S.put(at(b, q), RIDE, .10 * g, -.35)
def chords(b, root, minor=True):
    for g, p in ((0, -.55), (.011, .55)):
        for q, d in ((0, 6), (6, 4), (10, 6)): S.put(at(b, q) + g, chug(E + root, round(STEP * d * .97, 3), True), .27, p)
    for q in range(16): S.put(at(b, q), bass(E + root + (12 if q in (3, 11) else 0), .11, 1.8, 1500), .38)
def tune(b, notes, g=.17, up=0):
    for q, n, d in notes: S.put(at(b, q), lead(E2 + n - 12 + up, round(d * STEP * .98, 3), 1.5), g, .05, .5)

# ---- 4 to 12, the city
for k in range(8):
    b = 4 + k; riff(b, k); drums(b, k, k >= 4)
    if k >= 2:
        for q, n in ((2, 19), (5, 19), (8, 22), (11, 17), (14, 15)): S.put(at(b, q), stab([E2 + n, E2 + n + 7, E2 + n + 12], .2, 3200, 14), .12, (-1) ** q * .4, .5)
hit(4, g=1.3); hit(8)
for b in (5, 6, 7, 8.5, 9.5, 10.5, 11.25): swish(b)
S.put(at(11), riser(BAR), .30, 0, .2)
# ---- 12 to 20, four more places: the chords open up under the tune
ROOT = (0, 0, -4, -4, 3, 3, -2, -2)
TUNE = [[(0, 31, 6), (6, 34, 2), (8, 36, 8)], [(0, 34, 3), (3, 31, 3), (6, 29, 4), (10, 31, 6)], [(0, 32, 6), (6, 36, 2), (8, 39, 8)], [(0, 36, 3), (3, 34, 3), (6, 32, 4), (10, 31, 6)],
        [(0, 34, 6), (6, 36, 2), (8, 38, 8)], [(0, 41, 3), (3, 38, 3), (6, 34, 4), (10, 36, 6)], [(0, 38, 6), (6, 41, 2), (8, 43, 8)], [(0, 41, 3), (3, 38, 3), (6, 36, 2), (8, 38, 8)]]
for k in range(8):
    b = 12 + k; chords(b, ROOT[k]); drums(b, k + 1, True); tune(b, TUNE[k])
    for q in range(16): S.put(at(b, q), stab([E2 + 24 + ROOT[k] + (0, 7, 12, 15 if ROOT[k] == 0 else 16)[q % 4]], .12, 3000, 18), .05, (-1) ** q * .6, .4)
    if k % 2 == 0: hit(b, g=.9); swish(b, .2)
S.put(at(19), riser(BAR), .30, 0, .2)
# ---- 20 to 28, how it plays: room for the engines
hit(20, g=.7)
for k in range(8):
    b = 20 + k; r = (0, 0, 3, -2)[k // 2]; beat(S, b, "x.....x...x.....", "....x.......x...", ".......x.x....x." if k % 2 else "", "x.x.x.x.x.x.x.x.", "..............x.", .72)
    for q, n in ((0, 0), (3, 0), (6, 12), (8, 3), (10, 5), (11, 0), (14, 10)): S.put(at(b, q), bass(E + n + r, .2, 1.2, 800 + 60 * k), .34)
    if k % 2: S.put(at(b, 12), stab([E2 + 12 + r, E2 + 19 + r, E2 + 27 + r], .5, 2200, 6), .12, .3, .7)
for k, b in enumerate((20, 22, 24, 25.5, 27)): cut(b, 70 + k)
S.put(at(27), riser(BAR * .97), .34, 0, .2)
# ---- 28 to 31, the garage: a blow for every picture; 31 to 34, one of them is built
for k in range(6):
    b = 28 + k * .5; n = (0, 0, 3, 3, 5, 6)[k]; S.put(at(b), KICK, .95); S.put(at(b), SNARE, .5, 0, .2); S.put(at(b), chug(E + n, .5, True), .32, -.5); S.put(at(b) + .011, chug(E + n, .5, True), .32, .5); S.put(at(b), bass(E + n, .5, 1.8, 1500), .45); cut(b, 80 + k, 1.2)
    for q in (4, 6, 7): S.put(at(b, q), KICK if q != 6 else SNARE, .5); S.put(at(b, q), HAT, .25, .3)
    S.put(at(b, 2), OPEN, .2, -.2)
hit(28)
for k in range(3):
    b = 31 + k; beat(S, b, "x..x..x...x.....", "....x.......x..." if k < 2 else "....x...x.x.xxxx", "", "x.xxx.xxx.xxx.xx", "..x...x...x...x.", .82)
    for q, n in ((0, 0), (3, 0), (6, 12), (8, 3), (10, 5), (11, 0), (14, 10)): S.put(at(b, q), bass(E + n, .2, 1.4, 1300), .42)
for k in range(6):
    a = at(31 + k * .5); n = (5, 7, 10, 12, 15, 19)[k]; S.put(a - .27, drill(), .20, (-1) ** k * .4, .3); S.put(a, clank(40 + k, .5), .24, (-1) ** k * .3, .5); S.put(a, stab([E2 + 12 + n, E2 + 19 + n, E2 + 24 + n], .5, 3000, 6), .20, 0, .6); S.put(a, boom(.6, 48), .26)
S.put(at(33), riser(BAR * .97), .34, 0, .2)
# ---- 34 to 40, four consoles: it builds
for k in range(6):
    b = 34 + k; r = (0, 0, -4, -4, -2, -2)[k]
    if k >= 2: riff(b, k, r, .5 + .12 * k)
    else:
        for q in range(0, 16, 2): S.put(at(b, q), bass(E + r, .2, 1.0, 500 + 300 * k), .36)
    if k >= 1: drums(b, k, k >= 3, .6 + .08 * k)
    S.put(at(b) - .1, pad([E2 + r + n for n in (0, 7, 12, 15 if r == 0 else 16, 19)], BAR + .3, 900 + 300 * k, .3), .16, 0, .4)
    for q in range(16): S.put(at(b, q), stab([E2 + 12 + r + (0, 7, 12, 19, 15 if r == 0 else 16, 12, 7, 19)[q % 8]], .18, 1200 + 500 * k, 11), .09, (-1) ** q * .5, .5)
hit(34, g=.8); hit(37)
for k in range(16): p = k / 16; S.put(at(39, k), SNARE, .10 + .35 * p * p, 0, .2)
S.put(at(38.5), riser(BAR * 1.45), .42, 0, .2)
# ---- 40 to 47, everything, and it stops dead
FIN = (0, 3, -4, -2, 0, 5, -2)
FTUNE = [[(0, 43, 3), (3, 41, 3), (6, 38, 2), (8, 36, 8)], [(0, 38, 3), (3, 41, 3), (6, 43, 2), (8, 46, 8)], [(0, 44, 3), (3, 43, 3), (6, 39, 2), (8, 36, 8)], [(0, 38, 3), (3, 41, 3), (6, 45, 2), (8, 43, 8)],
         [(0, 43, 3), (3, 46, 3), (6, 48, 10)], [(0, 50, 3), (3, 48, 3), (6, 45, 2), (8, 41, 8)], [(0, 46, 3), (3, 45, 3), (6, 41, 2), (8, 45, 8)]]
for k in range(7):
    b = 40 + k; chords(b, FIN[k]); drums(b, k + 2, True, 1.05); tune(b, FTUNE[k], .20); hit(b, g=.7 if k else 1.2)
    for q in range(16): S.put(at(b, q), stab([E2 + 24 + FIN[k] + (0, 7, 12, 15)[q % 4]], .12, 3600, 18), .06, (-1) ** q * .6, .4)
S.put(at(45), riser(BAR * 2), .42, 0, .2)
S.room()
a = int(at(47) * SR); S.x[a:a + 400] *= np.linspace(1, 0, 400)[:, None]; S.x[a + 400:] = 0; S.wet[:] = 0
# ---- 47.5, the title
h = at(47.5); t = T(h - at(47) - .05); u = t / t[-1]; S.put(at(47) + .05, engine(2200 + 4200 * u ** 1.4, 10, 3400) * u ** 3, .55, 0, .2)
t = T(1.8); S.put(h, engine(6200 * np.exp(-t * .42), 10, 1500) * np.exp(-t * 2.2), .38, .5, .6)
S.put(h, boom(3.6, 30), 1.0, 0, .3); S.put(h, clank(77, 1.6), .42, 0, .9); S.put(h, CRASH, .40, 0, .5); S.put(h, chug(E1, 3.0, True), .34, -.4, .5); S.put(h + .012, chug(E, 3.0, True), .26, .4, .5)
S.put(h + .1, pad([E2, B1 + 12, E2 + 12, E2 + 15, E2 + 19], at(52) - h - .1, 1300, 1.4), .22, 0, .4)
for k, (q, n) in enumerate(((16, 31), (22, 34), (24, 36), (36, 34), (40, 31))): S.put(h + q * STEP, lead(E2 + n - 12, round(STEP * (6, 2, 11, 4, 14)[k], 3), 1), .12, .1, .9)
S.put(at(50), boom(1.6, 34), .5, 0, .3); cut(50, 91)
dry = S.x.copy(); S.x[:] = 0; S.room(3.0); S.x += dry
M.OUT = ""; save(os.path.abspath(sys.argv[1])[:-4], S.x[:int(BARS * BAR * SR)], 44100, .70)
