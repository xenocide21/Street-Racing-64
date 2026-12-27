"""Cars that have had their day, for the derby's scrapyard and for its gate in the city."""
import math
RUST = [(150, 74, 44), (120, 82, 64), (96, 92, 98), (134, 44, 40), (58, 82, 110), (160, 128, 60), (84, 104, 78), (52, 50, 56)]
dim = lambda c, f: tuple(min(255, int(v * f)) for v in c)
def wreck(m, V, bend, x, z, h, tint, y=0.0, squash=1.0, tilt=0.0):
    """into the mesh m: no wheels, no glass, bent in the middle. V makes a corner; bend: six heights it is out of shape by"""
    s, k = math.sin(h), math.cos(h); c = RUST[tint % len(RUST)]; D = (18, 16, 20)
    P = lambda a, b, d, col, f=1.0, lit=.8: V(x + a * k + d * s, y + max(.02, b * squash + tilt * a), z - a * s + d * k, c=dim(col, f), lit=lit)
    def across(*rows): m.grid([[P(a * w, b, d, col, f) for a in (-1, 1)] for w, b, d, col, f in rows])
    across((.84, .06, 2.04, c, .5), (.84, .56 + bend[0], 2.1, c, .8), (.80, .80 + bend[1], 1.0, c, 1.1)); across((.78, .80 + bend[1], 1.0, D, 1), (.62, 1.2 + bend[2], .3, D, 1.8)); across((.64, 1.2 + bend[2], .3, c, .9), (.64, 1.18 + bend[3], -1.0, c, 1.1))
    across((.62, 1.18 + bend[3], -1.0, D, 1.8), (.78, .84 + bend[4], -1.7, D, 1)); across((.80, .84 + bend[4], -1.7, c, 1), (.84, .78 + bend[5], -2.1, c, .8), (.84, .08, -2.04, c, .5))
    for a in (1, -1):
        g = lambda *r: m.grid([q[::-1] for q in r] if a > 0 else r)
        g([P(a * .86, .05, -2.02, c, .4), P(a * .86, .05, 2.05, c, .4)], [P(a * .82, .80 + bend[5], -2.02, c, .8), P(a * .82, .68 + bend[0], 2.05, c, .8)]); g([P(a * .78, .8, -1.7, D, 1), P(a * .78, .8, 1.0, D, 1)], [P(a * .62, 1.18 + bend[3], -1.0, D, 1.7), P(a * .62, 1.2 + bend[2], .3, D, 1.7)])
