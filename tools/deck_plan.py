"""The bridge to the hillside where it leaves the city: the deck comes down from the street along ZS[4], passes over the
next street and the ring road and goes out over the bay; a ramp loops up to it from the ring road. Two strips of road
above the ground: (x, z, height, half width) along their middle. The game drives on them (src/streets.c), gen_city.py builds them."""
import numpy as np

DECK_X, DECK_HALF, DECK_FROM, DECK_TO = 214.0, 8.0, 154.0, 440.0
LOOP_X, LOOP_R, LOOP_TOP = 144.5, 27.0, 297.5              # the ramp goes up along LOOP_X, round north of LOOP_TOP, and down beside the deck
BLOCKS = {(4, 4), (4, 5)}                                  # of the city, that make room for it

def smooth(a, b, v): t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def strips(ground):
    z = np.arange(DECK_FROM, DECK_TO + 1, 6.5); top = float(ground(DECK_X, DECK_FROM))
    def deck_h(q): q = np.asarray(q, float); return top - .6 * smooth(170, 262, q) - 4.2 * smooth(215, 440, q)
    deck = np.stack([np.full(len(z), DECK_X), z, deck_h(z), np.full(len(z), DECK_HALF)], 1)
    a = np.linspace(np.pi, 0, 24); cx = LOOP_X + LOOP_R
    line = np.concatenate([[(LOOP_X, q) for q in np.arange(337, LOOP_TOP, -4.0)], np.stack([cx + LOOP_R * np.cos(a), LOOP_TOP - LOOP_R * np.sin(a)], 1), [(LOOP_X + 2 * LOOP_R + 11.5 * float(smooth(LOOP_TOP + 2, 346, q)), q) for q in np.arange(LOOP_TOP + 4, 353, 4.0)]])
    s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(line, axis=0).T))]); up = float(np.interp(1, [0, 1], [0, 1]))
    join = s[np.flatnonzero((line[:, 0] > cx) & (line[:, 1] >= LOOP_TOP - 2))[0]]              # from here on it runs beside the deck, as high as that
    t = np.clip((s - 3) / (join - 3), 0, 1); e = .1; m = 1 / (1 - e); share = np.where(t < e, m * t * t / (2 * e), np.where(t > 1 - e, 1 - m * (1 - t) ** 2 / (2 * e), m * (t - e / 2)))
    foot = float(ground(*line[0])); h = np.where(s < join, foot + (float(deck_h(LOOP_TOP - 2)) - foot) * share, deck_h(line[:, 1]))
    h = np.maximum(h, ground(line[:, 0], line[:, 1]) + np.minimum(.1, s * .02))
    w = 6.0 + 2.0 * (1 - smooth(0, 14, s))                                                      # wider where it leaves the ring road
    return [deck, np.column_stack([line, h, w])]

def inside(strip, x, z):
    """metres from the nearer side of a strip, negative outside, and how high it is there"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); best = np.full(x.shape, -99.0); high = np.zeros(x.shape)
    for a, b in zip(strip, strip[1:]):
        d = b[:2] - a[:2]; L = d @ d; t = ((x - a[0]) * d[0] + (z - a[1]) * d[1]) / L; on = (t >= -1e-6) & (t <= 1 + 1e-6)
        q = np.where(on, a[3] + (b[3] - a[3]) * t - np.hypot(x - a[0] - d[0] * t, z - a[1] - d[1] * t), -99.0); high = np.where(q > best, a[2] + (b[2] - a[2]) * t, high); best = np.maximum(best, q)
    return best, high
