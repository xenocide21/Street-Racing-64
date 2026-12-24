"""Downtown as it looks from afar: towers drawn from the back to the front, a set for each direction one can look from. For the highway round
it and for the airport north of it; draw_downtown() in src/render.c shows it."""
import numpy as np
SECTORS = 16; CITY = np.array([20.0, -40.0])        # the middle, on the city's own map
def towers():
    r = np.random.default_rng(99); T = []
    for x in np.arange(-370, 371, 46.0):
        for z in np.arange(-310, 321, 46.0):
            d = np.hypot(x - 110, (z + 90) * 1.1); p = (x + r.uniform(-9, 9), z + r.uniform(-9, 9)); h = r.uniform(70, 150) * np.exp(-(d / 210) ** 2) + r.uniform(16, 34)
            if r.random() < (.85 if d < 200 else .5): T.append((p, r.uniform(9, 15), r.uniform(9, 15), h, r.integers(2), (60, 66, 104) if r.random() < .5 else (84, 74, 104)))
    return T
def skyline(sky, V, south=0.0, only=range(SECTORS)):
    """fills this chunk; the city lies so many metres further south than on its own map, and is only looked at from these directions"""
    TOWERS = [((p[0], p[1] + south), *r) for p, *r in towers()]
    for s in only:
        t = (s + .5) * 2 * np.pi / SECTORS; look = np.array([np.sin(t), np.cos(t)]); eye = CITY + (0, south) + look * 640
        for p, w, d, h, odd, c in sorted(TOWERS, key=lambda q: -np.hypot(*(np.array(q[0]) - eye))):
            k = [(p[0] - w, p[1] + d), (p[0] + w, p[1] + d), (p[0] + w, p[1] - d), (p[0] - w, p[1] - d)]; g = 10.0
            for i, n_ in enumerate(((0, 1), (1, 0), (0, -1), (-1, 0))):
                if np.dot(n_, look) < -.42: continue
                a, b = k[i], k[(i + 1) % 4]; L = np.hypot(b[0] - a[0], b[1] - a[1]); f = (1.5 if n_[0] == 0 else 1.05); cc = tuple(min(255, int(v * f * 1.5)) for v in c); u = 16 * odd
                sky.mesh("office", s).quad(V(a[0], g - 14, a[1], u, h * 4 + 56, cc, 0), V(b[0], g - 14, b[1], u + round(L / 4) * 16, h * 4 + 56, cc, 0), V(b[0], g + h, b[1], u + round(L / 4) * 16, 0, cc, 0), V(a[0], g + h, a[1], u, 0, cc, 0))
    for p, w, d, h, odd, c in TOWERS:
        if h > 84: sky.glows.append((p[0], 11 + h, p[1], (255, 50, 50), 7, 2))
    return sky
