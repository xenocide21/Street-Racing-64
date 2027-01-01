#!/usr/bin/env python3
"""The score of "Now on PC": 31.5 bars at 150 a minute, 50.4 s, on the finale's instruments and tunes (score.py). python3 score_pc.py out.wav"""
import os, sys
here = os.path.dirname(os.path.abspath(__file__)); __file__ = os.path.join(here, "score.py")
exec(open(__file__).read().split("# ---- 0 to 4")[0].replace("BARS = 78", "BARS = 31.5").replace("Song(BARS * BAR + .5)", "Song(BARS * BAR + .5)"))
# ---- 0 to 3: the old console. The first trailer's tune on a small square of sound, no bass
for k in range(3):
    b = k
    for q, n, d in FIRST[(0, 1, 4)[k]]: S.put(at(b, q), stab([E2 + n - 12], d * STEP * .9, 2400, 4), .30, 0, .15)
    for q in range(0, 16, 2): S.put(at(b, q), bass(E1 + 12 + (0, 0, 3)[k] + (7 if q % 8 == 6 else 0), .12, .8, 700), .24)
    for q in range(0, 16, 4): S.put(at(b, q), HAT, .08)
    S.put(at(b), KICK, .32); S.put(at(b, 8), SNARE, .14)
S.put(at(1.6), riser(at(1.35)), .42, 0, .2); roll(2.25, .7, .34); hole(2.94, 3)
# ---- 3 to 11: now on PC
hit(3, g=1.6); S.put(at(3), boom(2.4, 28), .8, 0, .4)
for k in range(4): b = 3 + k; riff(b, k, (0, 0, -4, -2)[k], 1.1); drums(b, k, k > 1, 1.05); (tune(b, FIRST[k], .16) if k > 1 else None)
hit(5, g=.9); S.put(at(6), riser(BAR), .28, 0, .2)
for k in range(4): b = 7 + k; chords(b, FROOT[k]); drums(b, k + 1, True); tune(b, FIRST[k], .19); arp(b, FROOT[k])
hit(7, g=1.1); hit(8, g=.7); hit(9, g=.9); swish(9.5); swish(10.5); S.put(at(10), riser(BAR), .28, 0, .2)
# ---- 11 to 14: the menus, light on their feet
for k in range(3):
    b = 11 + k; r = (0, 0, -4)[k]; beat(S, b, "x..x..x...x.....", "....x.......x...", "", "x.xxx.xxx.xxx.xx", "..x...x...x...x.", .9)
    for q, n in ((0, 0), (3, 0), (6, 12), (8, 0), (10, 7), (11, 0), (14, 10)): S.put(at(b, q), bass(E + n + r, .2, 1.4, 900), .48)
    for q in (2, 5, 10, 13): S.put(at(b, q), stab([E2 + 12 + r + n for n in ((0, 3, 7, 10) if r == 0 else (0, 4, 7, 11))], .16, 2400, 12), .16, (-1) ** q * .3, .35)
hit(11, g=.6); roll(13.5, .5)
# ---- 14 to 18: derby, and somebody's own drive
for k in range(4): b = 14 + k; riff(b, k + 1, (0, 3, -4, -2)[k], 1.1); drums(b, k + 2, k > 1, 1.05)
hit(14, g=1.1); hit(16, g=.9); cut(15, 41); S.put(at(17), riser(BAR), .30, 0, .2)
# ---- 18 to 24: together
GT = [[(0, 36, 3), (3, 36, 1), (4, 39, 4), (8, 43, 8)], [(0, 46, 6), (6, 43, 2), (8, 39, 8)], [(0, 44, 6), (6, 43, 2), (8, 39, 4), (12, 36, 4)], [(0, 38, 6), (6, 41, 2), (8, 46, 8)], [(0, 43, 3), (3, 43, 1), (4, 46, 4), (8, 48, 8)], [(0, 45, 4), (4, 44, 4), (8, 41, 8)]]
for k in range(6): b = 18 + k; r = (0, 3, -4, -2, 0, 5)[k]; chords(b, r); drums(b, k + 1, True); tune(b, GT[k], .19); arp(b, r, .055)
hit(18, g=1.1); hit(20, g=1.0); hit(22, g=.8); S.put(at(23), riser(BAR), .32, 0, .2); roll(23.5, .5)
# ---- 24 to 27: all of it
FT = [[(0, 48, 3), (3, 51, 3), (6, 48, 10)], [(0, 55, 6), (6, 51, 2), (8, 48, 4), (12, 50, 4)], [(0, 55, 4), (4, 53, 4), (8, 50, 8)]]
for k in range(3): b = 24 + k; r = (-4, 0, -2)[k]; chords(b, r, 1.04); drums(b, k + 2, True, 1.08); tune(b, FT[k], .20); hit(b, g=1.2 if not k else .8); arp(b, r, .06, 3600)
S.put(at(25), riser(BAR * 2), .44, 0, .2); roll(26, 1.0, .42); hole(26.95, 27, .5)
S.room()
# ---- 27: the title, in major
h = at(27); S.put(h, boom(3.6, 30), 1.0, 0, .3); S.put(h, clank(77, 1.6), .40, 0, .9); S.put(h, CRASH, .42, 0, .5); S.put(h, chug(E1, 3.0, True), .34, -.4, .5); S.put(h + .012, chug(E, 3.0, True), .26, .4, .5)
for k, (ch, a, d) in enumerate((((-4, 3, 8, 12, 20), 0, 1), ((-2, 5, 10, 14, 22), 1, 1), ((0, 7, 12, 16, 24), 2, 2.4))):
    b = 27 + a; S.put(at(b), pad([E2 + n for n in ch], at(d) + .3, 1500, .15), .24, 0, .45); S.put(at(b), pad([E1 + ch[0], E1 + 12 + ch[0]], at(d) + .2, 500, .1), .30)
    if k: S.put(at(b), boom(1.6, 34), .5, 0, .3); S.put(at(b), CRASH, .12, .2, .4)
for q, n, d in ((0, 32, 6), (6, 36, 2), (8, 39, 8), (16, 34, 6), (22, 38, 2), (24, 41, 8), (32, 36, 4), (36, 40, 24)): S.put(h + q * STEP, lead(E2 + n, round(STEP * d, 3), 1), .11, .1, .9); bell(h + q * STEP, E2 + n + 12, .05)
M.OUT = ""; x = S.x[:int(BARS * BAR * SR)]; n = int(1.0 * SR); x[-n:] *= np.linspace(1, 0, n)[:, None]; save(os.path.abspath(sys.argv[1])[:-4], x, 44100, .70)
