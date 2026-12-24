#!/usr/bin/env python3
"""Builds the inside of the player's garage: a long hall with fifteen bays on each side (tools/world.py packs it).
Writes assets/data/hall.bin. Metres; x runs along the hall, y is up. src/home.c parks the vehicles."""
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh
import world

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
BAYS, BAY = 15, 4.6                     # src/home.c has these too
X1, Z1, H, DEEP = BAYS * BAY / 2 + 3, 13.5, 6.4, 7.5
W3 = (255, 255, 255); chunks, lights = [], []

class Chunk:
    def __init__(self, name): self.name = name; self.m = {}; self.glows = []; chunks.append(self)
    def mesh(self, mat): return self.m.setdefault((mat, False), Mesh())
def V(x, y, z, u=0, v=0, c=(200, 200, 200), lit=1.0): return [float(x), float(y), float(z), u, v, (*c, 255), (0, 1, 0), lit]
def light(x, y, z, c, p, r): lights.append((x, y, z, *c, p, r))
def wall(ch, mat, p, q, y0, y1, uv, c=W3, c1=None, lit=1.0, n=1):
    """from p on the left to q on the right, as seen from the front; uv: left, right, top, bottom"""
    u0, u1, vt, vb = uv; f = lambda t, y, v, k: V(p[0] + (q[0] - p[0]) * t, y, p[1] + (q[1] - p[1]) * t, u0 + (u1 - u0) * t, v, k, lit)
    ch.mesh(mat).grid([[f(t, y0, vb, c) for t in np.linspace(0, 1, n + 1)], [f(t, y1, vt, c1 or c) for t in np.linspace(0, 1, n + 1)]])
def box(ch, x0, x1, z0, z1, y0, y1, c, lit=1.0):
    d = tuple(int(v * .6) for v in c)
    for p, q in (((x0, z1), (x1, z1)), ((x1, z1), (x1, z0)), ((x1, z0), (x0, z0)), ((x0, z0), (x0, z1))): wall(ch, "flat", p, q, y0, y1, (0, 0, 0, 0), d, c, lit)
    ch.mesh("flat").quad(V(x0, y1, z1, c=c, lit=lit), V(x1, y1, z1, c=c, lit=lit), V(x1, y1, z0, c=c, lit=lit), V(x0, y1, z0, c=c, lit=lit))
def floor(ch, mat, x0, z0, x1, z1, uv, c, n):
    ch.mesh(mat).grid([[V(x, 0, z, *uv(x, z), c) for x in np.linspace(x0, x1, n + 1)] for z in (max(z0, z1), min(z0, z1))])

WARM, COOL = (255, 236, 206), (206, 226, 255)
for k in range(5):                      # five lengths of three bays each, and the ends
    a, b = -X1 if k == 0 else -BAYS * BAY / 2 + 3 * BAY * k, X1 if k == 4 else -BAYS * BAY / 2 + 3 * BAY * (k + 1); ch = Chunk(f"hall{k}"); m = -BAYS * BAY / 2 + 3 * BAY * (k + .5)
    floor(ch, "asph", a, Z1 - DEEP, b, 0, lambda x, z: ((x - a) * 4, z * 4), (205, 208, 216), 5); floor(ch, "asph", a, 0, b, DEEP - Z1, lambda x, z: ((x - a) * 4, z * 4), (205, 208, 216), 5)
    ba, bb = m - 1.5 * BAY, m + 1.5 * BAY
    for s in (-1, 1):
        z0, z1 = sorted((s * Z1, s * (Z1 - DEEP))); floor(ch, "bays", ba, z0, bb, z1, lambda x, z: ((x - ba) * 32 / BAY, (z - z0) * 32 / DEEP), (225, 228, 236), 6)
        for x0, x1 in ((a, ba), (bb, b)):
            if x1 - x0 > .1: floor(ch, "asph", x0, z0, x1, z1, lambda x, z: ((x - a) * 4, z * 4), (205, 208, 216), 1)
        p, q = ((a, -Z1), (b, -Z1)) if s < 0 else ((b, Z1), (a, Z1))
        wall(ch, "flat", p, q, 0, 1.1, (0, 0, 0, 0), (96, 30, 34), (150, 40, 44), n=6); wall(ch, "conc", p, q, 1.1, H, (0, round((b - a) / 4) * 16, 30, 62), (190, 194, 210), (150, 154, 176), n=6)
        for y0, y1, c in ((1.1, 1.22, (255, 206, 90)), (5.3, 5.42, (90, 200, 255) if s < 0 else (255, 90, 190))):        # a painted line, and a neon tube
            i = -s * .06; wall(ch, "flat", (p[0], p[1] + i), (q[0], q[1] + i), y0, y1, (0, 0, 0, 0), c, lit=0 if y0 > 2 else 1, n=2)
        for x in (m - 1.5 * BAY, ):                                      # half pillars between the lengths
            box(ch, x - .35, x + .35, *sorted((s * Z1, s * (Z1 - .5))), 0, H, (150, 152, 166)); box(ch, x - .37, x + .37, *sorted((s * Z1, s * (Z1 - .53))), .5, 1.0, (250, 190, 40))
        # cloths on the wall: the cockerel in the middle of each length on one side, the game's own on the other
        u = 0 if (k + (s > 0)) % 2 == 0 else 32; i = -s * .09; r = 1.5
        wall(ch, "banner", (m - r, s * Z1 + i) if s < 0 else (m + r, s * Z1 + i), (m + r, s * Z1 + i) if s < 0 else (m - r, s * Z1 + i), 1.6, 1.6 + 2 * r, (u + .5, u + 31.5, .5, 31.5), W3, lit=.25)
        light(m, 4.2, s * (Z1 - 2.2), WARM, .9, 5)
        # a tool cabinet and tyres against the wall, where two bays meet
        x = m - .5 * BAY; box(ch, x - .55, x + .55, *sorted((s * Z1, s * (Z1 - .6))), 0, 1.5, (200, 34, 32))
        for y in (.35, .7, 1.05): i = -s * .62; wall(ch, "flat", (x - .5, s * Z1 + i) if s < 0 else (x + .5, s * Z1 + i), (x + .5, s * Z1 + i) if s < 0 else (x - .5, s * Z1 + i), y, y + .06, (0, 0, 0, 0), (60, 10, 12))
        x = m + .5 * BAY
        for t in range(4): box(ch, x - .36, x + .36, *sorted((s * (Z1 - .1), s * (Z1 - .8))), t * .27, t * .27 + .23, (44, 44, 52))
        ch.glows.append((m - BAY, 5.36, s * (Z1 - .3), (90, 200, 255) if s < 0 else (255, 90, 190), 1.3, 0)); ch.glows.append((m + BAY, 5.36, s * (Z1 - .3), (90, 200, 255) if s < 0 else (255, 90, 190), 1.3, 0))
    # the ceiling, with a pair of long lamps across each bay and a half
    ch.mesh("flat").grid([[V(x, H, z, c=(74, 78, 98), lit=.6) for x in np.linspace(a, b, 5)] for z in (-Z1, 0, Z1)])
    for x in (m - .75 * BAY, m + .75 * BAY):
        for z in (-6.2, 6.2):
            ch.mesh("flat").quad(*[V(x + i, H - .12, z + j, c=(255, 250, 238), lit=0) for i, j in ((-.16, 2.1), (.16, 2.1), (.16, -2.1), (-.16, -2.1))])
            ch.glows.append((x, H - .2, z, WARM, 2.6, 1)); light(x, 4.6, z, WARM, 1.35, 7)
        light(x, 3.5, 0, COOL, .5, 6)
for s in (-1, 1):                       # the ends: a roller door each
    ch = Chunk("end%d" % (s > 0)); x = s * X1; p, q = ((x, Z1), (x, -Z1)) if s < 0 else ((x, -Z1), (x, Z1))
    wall(ch, "conc", p, q, 0, H, (0, 112, 30, 62), (170, 174, 190), (140, 144, 166), n=6)
    d = lambda i, z: (x - s * i, z if s > 0 else -z)
    wall(ch, "flat", d(.12, -4.4), d(.12, 4.4), 0, 5.0, (0, 0, 0, 0), (250, 190, 40), n=2)
    for k in range(9): wall(ch, "flat", d(.40, -4), d(.40, 4), k * .52, k * .52 + .52, (0, 0, 0, 0), (96, 102, 124), (168, 174, 196), n=3)
    light(x - s * 3, 4, 0, COOL, 1.2, 7)

if __name__ == "__main__":
    X0, Z0 = -48.0, -24.0; GW, GH = 48, 24
    world.write(world.World(chunks=chunks, lights=lights, HM=np.zeros((GH, GW), np.float32), OPEN=np.ones((GH, GW), bool), x0=X0, z0=Z0, xs=[-900, 900], zs=[-900, 900], height=lambda x, z: np.zeros(np.broadcast(x, z).shape),
                            always=tuple(c.name for c in chunks), ambient=(58, 60, 84.0)), ROOT + "/assets/data/hall.bin")
