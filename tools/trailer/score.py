#!/usr/bin/env python3
"""The third trailer's score: 61 bars at 140 a minute, 104.6 s, in F minor, on the instruments of tools/gen_music.py.
The tune is a police siren: two notes that lean on each other. python3 score.py out.wav"""
import os, sys
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen_music as M
M.T0 = 0.0; M.BEAT = 60 / 140; M.BAR = 4 * M.BEAT; M.STEP = M.BEAT / 4
from gen_music import *
BARS = 61; E1, E2, B1 = E1 + 1, E2 + 1, B1 + 1           # F minor
S = Song(BARS * BAR + .5); E = E1 + 12
def at(b, q=0): return b * BAR + q * STEP
def hit(b, q=0, g=1.0): S.put(at(b, q), boom(1.4), .62 * g, 0, .1); S.put(at(b, q), CRASH, .42 * g, .2, .25)
def cut(b, seed, g=1.0): S.put(at(b), clank(seed, .9), .26 * g, (-1) ** seed * .35, .8)
def swish(b, g=.15): S.put(at(b) - .30, norm(np.array(whoosh(.62))), g, float(rng.uniform(-.5, .5)))
def roll(b, d=1.0, g=.36):
    n = int(16 * d)
    for k in range(n): p = k / n; S.put(at(b, k), SNARE, .07 + g * p * p, 0, .2)
def siren(t0, d, g, pan0=0.0, pan1=0.0, near=.2, drop=1.0):
    """a wail far off or going by: dull and full of echo, or close; drop: the pitch at the end, for one that has passed"""
    t = T(d); f = (640 + 520 * np.abs(((t / 2.3) % 1) * 2 - 1) ** .8) * np.interp(t, [0, d * .45, d * .6, d], [1, 1, drop, drop])
    x = filt(np.tanh(2 * saw(f, t, 0, 5000)), lambda q: bp(1100, .7)(q) * lp(900 + 3500 * near, 1)(q)); x = norm(x) * np.interp(t, [0, d * .3, d * .5, d * .75, d], [0, .5, 1, .5, 0]); pan = np.linspace(pan0, pan1, len(t)); i = int(t0 * SR); n = min(len(x), len(S.x) - i)
    for c, k in ((0, np.minimum(1, 1 - pan)), (1, np.minimum(1, 1 + pan))): S.x[i:i + n, c] += (x * k * g)[:n]; S.wet[i:i + n, c] += (x * k * g * (1.1 - near))[:n]

RIFFS = [[(0, 0), (3, 0), (4, 0), (6, 1), (8, 0), (11, 0), (12, 3), (14, 1)], [(0, 0), (3, 0), (4, 0), (6, 1), (8, 0), (10, 7), (12, 6), (14, 3)],
         [(0, 0), (2, 0), (3, 12), (6, 8), (8, 7), (11, 3), (14, 1)], [(0, 0), (3, 0), (4, 0), (6, 3), (8, 6), (10, 7), (12, 10), (14, 11)]]
def riff(b, k, root=0, guitars=1.0, cut_=1500):
    notes = RIFFS[k % 4]
    for i, (q, n) in enumerate(notes):
        end = notes[i + 1][0] if i + 1 < len(notes) else 16; d = (end - q) * STEP; m = E + n + root; S.put(at(b, q), bass(m, round(d * .95, 3), 1.8, cut_), .42)
        if guitars: S.put(at(b, q), chug(m, round(d * .96, 3), end - q > 2), .26 * guitars, -.55); S.put(at(b, q) + .011, chug(m, round(d * .96, 3), end - q > 2), .26 * guitars, .55)
def drums(b, k, ride=False, g=1.0):
    kick, snare, ghost = BREAK[k % 4]; beat(S, b, kick, snare, ghost, "x" * 16 if ride else "x.x.x.x.x.x.x.x.", "......x.......x." if k % 2 else "..............x.", g)
    if ride:
        for q in range(0, 16, 2): S.put(at(b, q), RIDE, .10 * g, -.35)
def chords(b, root):
    for g, p in ((0, -.55), (.011, .55)):
        for q, d in ((0, 6), (6, 4), (10, 6)): S.put(at(b, q) + g, chug(E + root, round(STEP * d * .97, 3), True), .27, p)
    for q in range(16): S.put(at(b, q), bass(E + root + (12 if q in (3, 11) else 0), .11, 1.8, 1500), .38)
def tune(b, notes, g=.17, up=0):
    for q, n, d in notes: S.put(at(b, q), lead(E2 + n - 12 + up, round(d * STEP * .98, 3), 1.5), g, .05, .5)
def arp(b, root, g=.05, cut_=3000, ns=(0, 7, 12, 15)):
    for q in range(16): S.put(at(b, q), stab([E2 + 24 + root + ns[q % 4]], .12, cut_, 18), g, (-1) ** q * .6, .4)

# ---- 0 to 4, the hook: the city, quiet; an engine starts to run; and somewhere a siren
S.put(0, pad([E1, E1 + 12, B1 + 12], at(3.45), 380, 1.6), .32); S.put(0, pad([E2 + 12, E2 + 19, E2 + 20], at(2), 900, 1.2), .10, 0, .8)
for b in (0, 1, 2, 3): S.put(at(b), boom(1.6, 36), .5 + .08 * b, 0, .3); S.put(at(b, 3), KICK, .35)
for b in range(4):
    for q in range(0, 16 if b < 3 else 7, 2): S.put(at(b, q), bass(E1 + (1 if b == 3 and q > 3 else 0), .18, 1.0, 320 + 160 * b), .16 + .05 * b)
    if b:
        for q in range(16 if b < 3 else 7): S.put(at(b, q), HAT, .04 + .03 * b, .3 if q % 2 else -.3)
siren(at(.9), 4.6, .16, -.7, .4, .05); S.put(at(2), riser(at(1.45)), .36, 0, .2)
n0 = int(at(3.47) * SR); S.x[n0:] = 0; S.wet[n0:] *= .25                      # a hole before the blow, with two dry notes of a siren in it
for k, n in enumerate((24, 25)): S.put(at(3.5, 4 * k), lead(E2 + n, round(BEAT * .9, 3), 1), .13, 0, .9)

# ---- 4 to 12, the chase through the city
hit(4, g=1.4)
WAIL = [(0, 24, 4), (4, 25, 4), (8, 24, 4), (12, 25, 4)]
for k in range(8):
    b = 4 + k; riff(b, k, (0, 0, 0, 0, 3, 3, -2, -2)[k]); drums(b, k, k >= 4)
    if k in (2, 3): tune(b, WAIL, .13)
    if k >= 4: tune(b, [(q, n + (3, 3, -2, -2)[k - 4], d) for q, n, d in (WAIL if k % 2 == 0 else [(0, 31, 4), (4, 32, 4), (8, 31, 3), (11, 27, 5)])], .15)
for k, b in enumerate((5, 6, 7, 8, 9, 10, 11)): cut(b, 60 + k, .7); swish(b, .11)
hit(8, g=.9); S.put(at(11), riser(BAR), .32, 0, .2); roll(11.5, .5)
# ---- 12 to 16, the highway: everything opens
R1 = (0, -4, 3, -2)
T1 = [[(0, 36, 6), (6, 37, 2), (8, 36, 4), (12, 31, 4)], [(0, 32, 6), (6, 36, 2), (8, 39, 8)], [(0, 39, 6), (6, 41, 2), (8, 39, 4), (12, 34, 4)], [(0, 37, 6), (6, 36, 2), (8, 34, 8)]]
for k in range(4): b = 12 + k; chords(b, R1[k]); drums(b, k + 1, True); tune(b, T1[k], .19); arp(b, R1[k], ns=(0, 12, 7, 15 if R1[k] == 0 else 16))
hit(12, g=1.2); hit(14, g=.6)
for b in (13, 14, 15): swish(b, .14)
S.put(at(15.25), riser(BAR * .75), .32, 0, .2)
# ---- 16 to 20, fighting back: the beat at half its speed, and blows
for k in range(4):
    b = 16 + k; beat(S, b, "x..x......x..x..", "........x.......", "", "x.x.x.x.x.x.x.x.", "..............x.", 1.12); m = E + (0, 0, 3, 1)[k]
    for q, n, d in ((0, 0, 3), (3, 0, 5), (10, 1, 3), (13, 0, 3)): S.put(at(b, q), bass(m + n, round(d * STEP * .95, 3), 2.0, 1300), .46); S.put(at(b, q), chug(m + n, round(d * STEP * .97, 3), True), .30, -.55); S.put(at(b, q) + .011, chug(m + n, round(d * STEP * .97, 3), True), .30, .55)
    S.put(at(b), boom(1.2, 40), .5); S.put(at(b), clank(30 + k, 1.2), .34, (-1) ** k * .4, .8); S.put(at(b, 8), clank(35 + k, .8), .24, (-1) ** k * -.4, .8); tune(b, [(0, 24 + (0, 0, 3, 1)[k], 8), (8, 25 + (0, 0, 3, 1)[k], 8)], .13)
hit(16, g=1.2)
# ---- 20 to 28, out of sight: the music dies away, a heart beats, and the police go by outside
S.put(at(20), boom(3.0, 28), .9, 0, .4); S.put(at(20), CRASH, .25, 0, .6)
S.put(at(20), pad([E1 + 12, E1 + 19, E1 + 24], at(4.2), 520, .4), .24, 0, .5); S.put(at(24), pad([E1 + 8, E1 + 20, E1 + 24], at(3.6), 460, 1.0), .24, 0, .6); S.put(at(22), pad([E2 + 24, E2 + 25], at(4.5), 1500, 2.0), .035, 0, .9)
for k in range(15):
    b = 20.5 + k * .5; g = .62 if k < 11 else .62 - .1 * (k - 10); S.put(at(b), KICK, g); S.put(at(b, 2), KICK, g * .6)
    if k < 12: S.put(at(b), bass(E1, .5, 1.0, 260), .30)
for b in (21, 22, 23, 24, 25, 26):
    for q in (4, 12): S.put(at(b, q), HAT, .07, .4 if q == 4 else -.4, .5)
siren(at(23.0), 6.2, .21, .8, -.8, .55, .90); siren(at(24.0), 5.0, .12, .8, -.6, .3, .92)
for k, (q, n) in enumerate(((0, 24), (4, 27), (8, 31))): S.put(at(26.5, q), stab([E2 + n, E2 + n + 12], .9, 2400, 4), .10, 0, .9)       # they are gone
S.put(at(26.75), riser(BAR * 1.22), .42, 0, .2); roll(27, 1.0, .40)
S.x[int(at(27.94) * SR):int(at(28) * SR)] *= .15
# ---- 28 to 36, the dirt and the bowl
R2 = (0, 0, -4, -2, 0, 0, 1, 3)
for k in range(8):
    b = 28 + k; r = R2[k]
    if k < 4:
        chords(b, r); drums(b, k, True); tune(b, [[(0, 36, 3), (3, 39, 3), (6, 43, 6), (12, 41, 4)], [(0, 39, 6), (6, 37, 2), (8, 36, 8)], [(0, 39, 3), (3, 41, 3), (6, 44, 10)], [(0, 41, 6), (6, 39, 2), (8, 37, 8)]][k], .19); arp(b, r, ns=(0, 7, 12, 15 if r == 0 else 16))
    else:
        riff(b, k + 1, r, 1.1); drums(b, k + 2, False, 1.05); S.put(at(b), clank(50 + k, 1.0), .32, (-1) ** k * .4, .8)
        for q, n in ((2, 19), (4, 24), (7, 22), (10, 19), (12, 25), (15, 24)): S.put(at(b, q), stab([E2 + n + r, E2 + n + r + 7, E2 + n + r + 12], .2, 3400, 14), .11, (-1) ** q * .4, .5)
hit(28, g=1.4); hit(32, g=1.2); hit(34, g=.6)
for b in (29, 30, 31, 33, 35): swish(b, .13)
S.put(at(35.25), riser(BAR * .75), .30, 0, .2)
# ---- 36 to 41, the pit stop: a tight groove, and an air wrench for every wheel
hit(36, g=.9)
for k in range(5):
    b = 36 + k; beat(S, b, "x..x..x...x.....", "....x.......x..." if k < 4 else "....x...x.x.xxxx", "", "x.xxx.xxx.xxx.xx", "..x...x...x...x.", .84); r = (0, 0, 3, 3, 5)[k]
    for q, n in ((0, 0), (3, 0), (6, 12), (8, 3), (10, 5), (11, 0), (14, 10)): S.put(at(b, q), bass(E + n + r, .2, 1.4, 1100), .42)
    if k > 1: S.put(at(b) - .05, pad([E2 + r + n for n in (0, 7, 12, 16, 19)], BAR + .1, 900 + 300 * k, .3), .10, 0, .4)
for k in range(4):
    a = at(38 + k * .5); n = (0, 5, 10, 15)[k]; S.put(a - .27, drill(), .20, (-1) ** k * .5, .3); S.put(a, clank(40 + k, .5), .24, (-1) ** k * .3, .5); S.put(a, stab([E2 + 12 + n, E2 + 19 + n, E2 + 24 + n], .5, 3000, 6), .18, 0, .6); S.put(a, boom(.6, 48), .26)
S.put(at(40), riser(BAR * .97), .34, 0, .2)
# ---- 41 to 44, the cup: a fanfare
for k in range(3):
    b = 41 + k; r = (-4, -2, 0)[k]; chords(b, r); drums(b, k, True); tune(b, [[(0, 36, 3), (3, 36, 1), (4, 39, 4), (8, 44, 8)], [(0, 41, 3), (3, 41, 1), (4, 46, 4), (8, 41, 8)], [(0, 43, 6), (6, 41, 2), (8, 43, 8)]][k], .20); arp(b, r, ns=(0, 7, 12, 16 if r else 15))
hit(41, g=1.1); swish(42, .15); swish(43, .15)
# ---- 44 to 48, the pink slips: it holds its breath, then runs
n0 = int(at(44) * SR); S.put(at(44), boom(2.6, 30), .9, 0, .4); S.put(at(44), pad([E1 + 12, E1 + 13, E1 + 19], at(2.1), 520, .3), .22, 0, .5)
for q in range(0, 32, 2): S.put(at(44, q), HAT, .10 + .004 * q, .3 if q % 4 else -.3, .4)
for q in (0, 4, 8, 12, 16, 20, 24, 28): S.put(at(44, q), KICK, .7); S.put(at(44, q), bass(E1 + (0 if q < 16 else 1), .3, 1.2, 420), .34)
S.put(at(45), clank(88, 1.4), .36, 0, 1.0); S.put(at(45), boom(1.4, 32), .5); S.put(at(45), riser(BAR * .98), .36, 0, .2)
for k in range(2): b = 46 + k; riff(b, 2 + k); drums(b, 3 + k, True, 1.05); tune(b, WAIL, .15, 12)
hit(46, g=1.2); S.put(at(47), riser(BAR), .40, 0, .2); roll(47.5, .5)
# ---- 48 to 55, everything, and it stops dead
FIN = (0, -4, 3, -2, 0, -4, -2)
FT = [[(0, 43, 6), (6, 44, 2), (8, 43, 4), (12, 39, 4)], [(0, 44, 6), (6, 43, 2), (8, 39, 8)], [(0, 46, 6), (6, 44, 2), (8, 43, 4), (12, 46, 4)], [(0, 44, 6), (6, 41, 2), (8, 37, 8)],
      [(0, 48, 4), (4, 49, 4), (8, 48, 4), (12, 49, 4)], [(0, 51, 3), (3, 49, 3), (6, 48, 10)], [(0, 49, 3), (3, 48, 3), (6, 46, 2), (8, 53, 8)]]
for k in range(7): b = 48 + k; chords(b, FIN[k]); drums(b, k + 2, True, 1.06); tune(b, FT[k], .20); hit(b, g=.65 if k else 1.3); arp(b, FIN[k], .06, 3600)
S.put(at(53), riser(BAR * 2), .42, 0, .2)
S.room()
a = int(at(55) * SR); S.x[a:a + 400] *= np.linspace(1, 0, 400)[:, None]; S.x[a + 400:] = 0; S.wet[:] = 0
# ---- 55.5, the title; and at the very end the siren again, far away
h = at(55.5); t = T(h - at(55) - .05); u = t / t[-1]; S.put(at(55) + .05, engine(2200 + 4200 * u ** 1.4, 10, 3400) * u ** 3, .55, 0, .2)
t = T(1.8); S.put(h, engine(6200 * np.exp(-t * .42), 10, 1500) * np.exp(-t * 2.2), .38, .5, .6)
S.put(h, boom(3.6, 30), 1.0, 0, .3); S.put(h, clank(77, 1.6), .42, 0, .9); S.put(h, CRASH, .40, 0, .5); S.put(h, chug(E1, 3.0, True), .34, -.4, .5); S.put(h + .012, chug(E, 3.0, True), .26, .4, .5)
S.put(h + .1, pad([E2, B1 + 12, E2 + 12, E2 + 15, E2 + 19], at(BARS) - h - .1, 1300, 1.4), .22, 0, .4)
for q, n, d in ((16, 24, 6), (22, 25, 6), (28, 24, 8), (40, 31, 14)): S.put(h + q * STEP, lead(E2 + n, round(STEP * d, 3), 1), .09, .1, .9)
S.put(at(58), boom(1.6, 34), .5, 0, .3); cut(58, 91); siren(at(58.4), 4.2, .07, -.6, .6, .03)
dry = S.x.copy(); S.x[:] = 0; S.room(3.0); S.x += dry
M.OUT = ""; save(os.path.abspath(sys.argv[1])[:-4], S.x[:int(BARS * BAR * SR)], 44100, .70)
