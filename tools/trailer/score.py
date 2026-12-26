#!/usr/bin/env python3
"""The second trailer's score: 58 bars at 128 a minute, 108.75 s, in D minor, on the instruments of tools/gen_music.py.
python3 score.py out.wav"""
import os, sys, wave
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen_music as M
from gen_music import *
M.T0 = 0.0; BARS = 58
E1, E2, B1 = E1 - 2, E2 - 2, B1 - 2           # a tone below the first one
CRASH_AT = 1.07         # seconds into bar 22 that they hit, see edit.py
S = Song(BARS * BAR + .5); E = E1 + 12
def at(b, q=0): return b * BAR + q * STEP
def hit(b, q=0, g=1.0): S.put(at(b, q), boom(1.4), .62 * g, 0, .1); S.put(at(b, q), CRASH, .42 * g, .2, .25)
def cut(b, seed, g=1.0): S.put(at(b), clank(seed, .9), .26 * g, (-1) ** seed * .35, .8)
def swish(b, g=.15): S.put(at(b) - .30, norm(np.array(whoosh(.62))), g, float(rng.uniform(-.5, .5)))

# ---- 0 to 4, the hook: the city from above, then a dark garage where three cars wake up one after the other, and roar
S.put(0, pad([E1, E1 + 12, B1 + 12], at(4) - .1, 360, 2.0), .32); S.put(0, pad([E2 + 12, E2 + 19, E2 + 22], at(1.25), 900, 1.2), .12, 0, .8)
for b in (0, 1.25): S.put(at(b), boom(1.8, 36), .6, 0, .3); cut(b, 60 + int(b), 1.2)
for t in (2.54, 3.49, 4.39): S.put(t, KICK, .75); S.put(t, clank(66, .8), .30, 0, .8); S.put(t, bass(E1, .7, 1.2, 300), .30)       # the lights go on, see take 85
for k in range(20): p = k / 20; S.put(5.64 + 1.8 * p, SNARE, .05 + .34 * p * p, 0, .2)
S.put(5.0, riser(2.45), .34, 0, .2)

RIFFS = [[(0, 0), (2, 0), (3, 0), (6, 7), (8, 5), (10, 0), (11, 0), (14, 3)], [(0, 0), (2, 0), (3, 0), (6, 8), (8, 7), (10, 3), (12, 5), (14, 2)],
         [(0, 0), (2, 0), (3, 12), (6, 10), (8, 7), (11, 5), (14, 3)], [(0, 0), (2, 0), (3, 0), (6, 3), (8, 5), (10, 6), (12, 7), (14, 10)]]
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

# ---- 4 to 12, nine engines: a groove that leaves them room, and a blow for every one
CUTS = (4, 4.75, 5.5, 6.25, 7, 7.75, 8.5, 9.5, 10.75)
for k in range(8):
    b = 4 + k; r = (0, 0, 3, -2, 0, 0, -4, -2)[k]
    beat(S, b, ("x.......x.x.....", "x.....x...x....." if k < 5 else "x..x..x...x..x..")[k > 1], "....x.......x...", "" if k < 3 else ".......x.x....x.", "x.x.x.x.x.x.x.x." if k > 1 else "x...x...x...x...", "..............x.", .50 + .03 * k)
    for q, n in ((0, 0), (3, 0), (6, 12), (8, 3), (10, 5), (11, 0), (14, 10)): S.put(at(b, q), bass(E + n + r, .2, 1.2, 600 + 90 * k), .30)
for k, b in enumerate(CUTS): cut(b, 70 + k, 1.1); S.put(at(b), boom(1.0, 42), .38); S.put(at(b), stab([E2 + 12, E2 + 19, E2 + 24 + (0, 3)[k & 1]], .4, 2000 + 200 * k, 6), .13, (-1) ** k * .3, .7)
hit(4, g=.9); S.put(at(10.75), riser(BAR * 1.22), .40, 0, .2)
for k in range(12): p = k / 12; S.put(at(11.25, k), SNARE, .08 + .32 * p * p, 0, .2)
# ---- 12 to 16, the drop: the city
for k in range(4):
    b = 12 + k; riff(b, k); drums(b, k, k >= 2)
    for q, n in ((2, 19), (4, 24), (7, 22), (10, 19), (12, 17), (15, 15)): S.put(at(b, q), stab([E2 + n, E2 + n + 7, E2 + n + 12], .2, 3400, 14), .12, (-1) ** q * .4, .5)
hit(12, g=1.3)
for b in (12.5, 13, 13.5, 14, 14.5, 15, 15.5): swish(b, .13)
S.put(at(15), riser(BAR), .30, 0, .2)
# ---- 16 to 22, the drift grounds: the chords open up under the tune
ROOT = (0, 0, -4, -4, 3, -2)
TUNE = [[(0, 36, 6), (6, 34, 2), (8, 31, 4), (12, 34, 4)], [(0, 36, 3), (3, 38, 3), (6, 39, 10)], [(0, 39, 6), (6, 38, 2), (8, 36, 4), (12, 32, 4)], [(0, 36, 3), (3, 34, 3), (6, 32, 10)],
        [(0, 43, 6), (6, 41, 2), (8, 38, 4), (12, 34, 4)], [(0, 38, 3), (3, 41, 3), (6, 45, 10)]]
for k in range(6):
    b = 16 + k; chords(b, ROOT[k]); drums(b, k + 1, True); tune(b, TUNE[k])
    for q in range(16): S.put(at(b, q), stab([E2 + 24 + ROOT[k] + (0, 12, 7, 15 if ROOT[k] == 0 else 16)[q % 4]], .12, 3000, 18), .05, (-1) ** q * .6, .4)
    if k % 2 == 0: hit(b, g=.9); swish(b, .2)
# ---- 22 to 24, a crash: everything hangs in the air
HIT = at(22) + CRASH_AT; riff(22, 0, 0, .6); n0 = int(HIT * SR); S.x[n0:] *= 0; S.put(HIT, boom(3.0, 28), .95, 0, .4); S.put(HIT, clank(31, 1.4), .40, 0, 1.0)
S.put(HIT, pad([E1 + 12, E1 + 13, E1 + 19], at(24) - HIT, 420, .3), .26, 0, .6); S.put(HIT + .1, pad([E2 + 24, E2 + 25], at(24) - HIT - .1, 1400, 1.0), .05, 0, .9)
for k in range(3): S.put(HIT + .75 * (k + 1), KICK, .5 - .1 * k)
S.put(at(23.4), riser(at(.6)), .34, 0, .2)
# ---- 24 to 31, how it plays: room for the engines
hit(24, g=.9)
for k in range(7):
    b = 24 + k; r = (0, 0, 3, -2, 0, -4, -2)[k]; beat(S, b, "x.....x...x.....", "....x.......x...", ".......x.x....x." if k % 2 else "", "x.x.x.x.x.x.x.x.", "..............x.", .74)
    for q, n in ((0, 0), (2, 0), (3, 0), (6, 7), (8, 5), (11, 0), (14, 3)): S.put(at(b, q), bass(E + n + r, .2, 1.2, 800 + 60 * k), .34)
    if k % 2: S.put(at(b, 12), stab([E2 + 12 + r, E2 + 19 + r, E2 + 27 + r], .5, 2200, 6), .12, .3, .7)
for k, b in enumerate((24, 26.5, 28, 29.75)): cut(b, 70 + k)
S.put(at(30), riser(BAR * .97), .34, 0, .2)
# ---- 31 to 37, the places we know, under a tune of long notes
R2 = (0, 3, -4, -2, 0, -2); T2 = [[(0, 31, 10), (10, 34, 6)], [(0, 38, 10), (10, 34, 6)], [(0, 36, 10), (10, 32, 6)], [(0, 34, 8), (8, 33, 8)], [(0, 43, 10), (10, 41, 6)], [(0, 38, 6), (6, 41, 4), (10, 45, 6)]]
for k in range(6):
    b = 31 + k; chords(b, R2[k]); drums(b, k, True); tune(b, T2[k], .18)
    for q in range(16): S.put(at(b, q), stab([E2 + 24 + R2[k] + (0, 7, 12, 7)[q % 4]], .12, 2600, 18), .05, (-1) ** q * .6, .4)
hit(31)
for b in (32.5, 34, 35.5): hit(b, g=.7); swish(b, .2)
# ---- 37 to 41, the garage: a blow for every picture; then one of them is built
for k in range(4):
    b = 37 + k * .5; n = (0, 3, 5, 6)[k]; S.put(at(b), KICK, .95); S.put(at(b), SNARE, .5, 0, .2); S.put(at(b), chug(E + n, .5, True), .32, -.5); S.put(at(b) + .011, chug(E + n, .5, True), .32, .5); S.put(at(b), bass(E + n, .5, 1.8, 1500), .45); cut(b, 80 + k, 1.2)
    for q in (4, 6, 7): S.put(at(b, q), KICK if q != 6 else SNARE, .5); S.put(at(b, q), HAT, .25, .3)
hit(37)
for k in range(2):
    b = 39 + k; beat(S, b, "x..x..x...x.....", "....x.......x..." if k < 1 else "....x...x.x.xxxx", "", "x.xxx.xxx.xxx.xx", "..x...x...x...x.", .82)
    for q, n in ((0, 0), (3, 0), (6, 12), (8, 3), (10, 5), (11, 0), (14, 10)): S.put(at(b, q), bass(E + n, .2, 1.4, 1300), .42)
for k in range(3):
    a = at(39 + k * .5); n = (5, 10, 15)[k]; S.put(a - .27, drill(), .20, (-1) ** k * .4, .3); S.put(a, clank(40 + k, .5), .24, (-1) ** k * .3, .5); S.put(a, stab([E2 + 12 + n, E2 + 19 + n, E2 + 24 + n], .5, 3000, 6), .20, 0, .6); S.put(a, boom(.6, 48), .26)
S.put(at(40), riser(BAR * .97), .34, 0, .2)
# ---- 41 to 46, four consoles: it builds
for k in range(5):
    b = 41 + k; r = (0, 0, -4, -4, -2)[k]
    if k >= 2: riff(b, k, r, .6 + .13 * k)
    else:
        for q in range(0, 16, 2): S.put(at(b, q), bass(E + r, .2, 1.0, 500 + 300 * k), .36)
    if k >= 1: drums(b, k, k >= 3, .6 + .1 * k)
    S.put(at(b) - .1, pad([E2 + r + n for n in (0, 7, 12, 15 if r == 0 else 16, 19)], BAR + .3, 900 + 300 * k, .3), .16, 0, .4)
    for q in range(16): S.put(at(b, q), stab([E2 + 12 + r + (0, 7, 12, 19, 15 if r == 0 else 16, 12, 7, 19)[q % 8]], .18, 1200 + 500 * k, 11), .09, (-1) ** q * .5, .5)
hit(41, g=.8); hit(43)
for k in range(16): p = k / 16; S.put(at(45, k), SNARE, .10 + .35 * p * p, 0, .2)
S.put(at(44.5), riser(BAR * 1.45), .42, 0, .2)
# ---- 46 to 53, everything, and it stops dead
FIN = (0, -4, 3, -2, 0, -4, -2)
FTUNE = [[(0, 43, 6), (6, 41, 2), (8, 38, 4), (12, 43, 4)], [(0, 44, 6), (6, 43, 2), (8, 39, 8)], [(0, 46, 6), (6, 43, 2), (8, 41, 4), (12, 46, 4)], [(0, 45, 6), (6, 41, 2), (8, 38, 8)],
         [(0, 50, 3), (3, 48, 3), (6, 46, 10)], [(0, 51, 3), (3, 50, 3), (6, 48, 10)], [(0, 50, 3), (3, 48, 3), (6, 45, 2), (8, 53, 8)]]
for k in range(7):
    b = 46 + k; chords(b, FIN[k]); drums(b, k + 2, True, 1.05); tune(b, FTUNE[k], .20); hit(b, g=.7 if k else 1.2)
    for q in range(16): S.put(at(b, q), stab([E2 + 24 + FIN[k] + (0, 7, 12, 15)[q % 4]], .12, 3600, 18), .06, (-1) ** q * .6, .4)
S.put(at(51), riser(BAR * 2), .42, 0, .2)
S.room()
a = int(at(53) * SR); S.x[a:a + 400] *= np.linspace(1, 0, 400)[:, None]; S.x[a + 400:] = 0; S.wet[:] = 0
# ---- 53.5, the title
h = at(53.5); t = T(h - at(53) - .05); u = t / t[-1]; S.put(at(53) + .05, engine(2200 + 4200 * u ** 1.4, 10, 3400) * u ** 3, .55, 0, .2)
t = T(1.8); S.put(h, engine(6200 * np.exp(-t * .42), 10, 1500) * np.exp(-t * 2.2), .38, .5, .6)
S.put(h, boom(3.6, 30), 1.0, 0, .3); S.put(h, clank(77, 1.6), .42, 0, .9); S.put(h, CRASH, .40, 0, .5); S.put(h, chug(E1, 3.0, True), .34, -.4, .5); S.put(h + .012, chug(E, 3.0, True), .26, .4, .5)
S.put(h + .1, pad([E2, B1 + 12, E2 + 12, E2 + 15, E2 + 19], at(58) - h - .1, 1300, 1.4), .22, 0, .4)
for k, (q, n) in enumerate(((16, 31), (22, 34), (24, 36), (36, 34), (40, 31))): S.put(h + q * STEP, lead(E2 + n - 12, round(STEP * (6, 2, 11, 4, 14)[k], 3), 1), .12, .1, .9)
S.put(at(56), boom(1.6, 34), .5, 0, .3); cut(56, 91)
dry = S.x.copy(); S.x[:] = 0; S.room(3.0); S.x += dry
M.OUT = ""; save(os.path.abspath(sys.argv[1])[:-4], S.x[:int(BARS * BAR * SR)], 44100, .70)
