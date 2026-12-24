"""Smooth lines for roads; shared by hill_plan.py and highway_plan.py."""
import numpy as np

def smooth(a, b, v): t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def unit(a): return np.array([np.sin(np.radians(a)), np.cos(np.radians(a))])       # headings: 0 is +z, 90 is +x
def curve(pts, h0, h1, step=1.0):
    """a smooth line through the points, leaving with heading h0 and arriving with h1 (degrees)"""
    P = np.array(pts, float); n = len(P); d = np.linalg.norm(np.diff(P, axis=0), axis=1); T = np.zeros_like(P); T[0], T[-1] = unit(h0), unit(h1)
    for k in range(1, n - 1): v = (P[k] - P[k - 1]) / d[k - 1] ** 2 + (P[k + 1] - P[k]) / d[k] ** 2; T[k] = v / np.linalg.norm(v)
    out = []
    for k in range(n - 1):
        t = np.linspace(0, 1, max(2, int(d[k])) + 1)[:-1, None]; m = d[k]; a, b = P[k], P[k + 1]
        out.append((2 * t**3 - 3 * t**2 + 1) * a + (t**3 - 2 * t**2 + t) * m * T[k] + (-2 * t**3 + 3 * t**2) * b + (t**3 - t**2) * m * T[k + 1])
    L = np.concatenate(out + [P[-1:]]); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]); u = np.linspace(0, s[-1], int(round(s[-1] / step)) + 1)
    return np.stack([np.interp(u, s, L[:, 0]), np.interp(u, s, L[:, 1])], 1)
