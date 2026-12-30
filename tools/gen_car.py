#!/usr/bin/env python3
"""Models the vehicles by lofting body sections. Writes assets/data/cars.bin and carbits.bin.
Metres here, 1/64 m in the file; +z is forward, y up, wheels stand on y = 0."""
from multiprocessing import Pool
import os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh, Packer, MAT
from car_body import BEHIND, HIDDEN, Body, UV, glows, plate_top, lamp, lens, lids, shape, track
import car_parts

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."); SC = 64
from car_parts import TAGS, door
TAG_MIRROR, TAG_EXHAUST, TAG_WING, TAG_HOOD, TAG_TRUNK, TAG_SIDE = range(1, 7); TAG_HEAD, TAG_TAIL = 9, 10        # what the game leaves out when a shop has fitted another, moves or opens

def car(p, hi):
    """p: the shape; hi: seen up close (round arches, window frames) or a cheaper one"""
    b = Body(); F, Rr, ax = p["front"], p["rear"], p["axles"]; wr = p.get("wheel", .31); zs, section = shape(p, hi)
    S = [section(z) for z in zs]
    hood, trunk = lids(p); d0, d1 = door(p, zs) if hi else (-9, 9); within = lambda l, m: l and l[1] < m < l[0]
    kit = car_parts.facts(p) if hi else None
    for s, t in zip(S, S[1:]):              # s is further forward; outside seen from +x: forward is on the right... left = rear
        m = (s[0][2] + t[0][2]) / 2; under = hi and car_parts.covered(kit, s[0][2], t[0][2])          # left out when the wide body's fenders lie over it
        for k in range(4): b.tag = (TAG_HOOD if within(hood, m) else TAG_TRUNK if within(trunk, m) else TAG_SIDE if d1 < m < d0 else 0) if k == 3 else TAG_SIDE if d1 < m < d0 else TAGS[-1] if under else 0; b.quad("paint", s[k], t[k], t[k + 1], s[k + 1], g=0)
    b.tag = 0
    f, e = S[0], S[-1]                      # nose and tail caps
    for k in range(3):
        ft, et = (f[4], e[4]) if k == 2 else ((0, *f[k + 1][1:]), (0, *e[k + 1][1:]))
        b.quad("paint", (0, f[k][1], f[k][2]), f[k], f[k + 1], ft, g=2); b.quad("paint", e[k], (0, e[k][1], e[k][2]), et, e[k + 1], g=3)
    # the underside, black: from sill to sill, up into the arches; between the wheels of an axle a block closes what is above
    for s, t in zip(S, S[1:]): b.quad("parts", (-s[0][0], *s[0][1:]), (-t[0][0], *t[0][1:]), t[0], s[0], UV["dark"], sym=False)
    if not p.get("trike"):
        lo = min(p["sill"], wr * .8); X = .50
        for a in ax:
            h = (wr + .06) / .37 * (.41 if hi else .40); top = max(section(z)[0][1] for z in zs if abs(z - a) < h) + .005
            i = h / .41 * (.17 if hi else .27); mid = min(top - .02, wr + .45 * h)
            b.quad("parts", (X, lo, a + h), (X, lo, a - h), (X, mid, a - h), (X, mid, a + h), UV["dark"]); b.quad("parts", (X, mid, a + h), (X, mid, a - h), (X, top, a - i), (X, top, a + i), UV["dark"])
            b.quad("parts", (-X, lo, a + h), (-X, lo, a - h), (X, lo, a - h), (X, lo, a + h), UV["dark"], sym=False)
            if lo < p["sill"]:              # a high one: the axle hangs below the floor
                y = p["sill"] + .05; b.quad("parts", (-X, lo, a + h), (X, lo, a + h), (X, y, a + h), (-X, y, a + h), UV["dark"], sym=False); b.quad("parts", (X, lo, a - h), (-X, lo, a - h), (-X, y, a - h), (X, y, a - h), UV["dark"], sym=False)
    # cabin: base front, top front, top rear, base rear
    (z0, y0, w0), (z1, y1, w1), (z2, y2, w2), (z3, y3, w3) = p["cabin"]
    A, B, C, D = (w0, y0, z0), (w1, y1, z1), (w2, y2, z2), (w3, y3, z3); m = lambda q: (-q[0], q[1], q[2])
    lerp = lambda a, c, t: tuple(a[k] + (c[k] - a[k]) * t for k in range(3))
    def pane(q, inset, sym, g):               # q counter-clockwise; a window inside a painted frame
        cen = tuple(sum(v[k] for v in q) / 4 for k in range(3))
        if not hi: b.quad("window", *q, sym=sym, g=4); return
        i = [lerp(v, cen, inset) for v in q]; b.quad("window", *i, sym=sym, g=4)
        for k in range(4): b.quad("paint", q[k], q[(k + 1) % 4], i[(k + 1) % 4], i[k], sym=sym, g=g)
    pane((m(A), A, B, m(B)), .09, False, 5); b.tag = TAG_TRUNK if hi and not trunk and "bed" not in p else 0; pane((D, m(D), m(C), C), .13, False, 7)
    b.tag = TAG_SIDE if hi else 0; pane((A, D, C, B), .13, True, 8)
    if hi:                                  # B pillar
        t0, t1 = lerp(A, D, .52), lerp(B, C, .62); o = lambda q, dz: (q[0] + .012, q[1], q[2] + dz); b.quad("parts", o(t0, .04), o(t0, -.04), o(t1, -.04), o(t1, .04), UV["dark"])
    b.tag = 0; rc = lambda q: (0, q[1] + .025, q[2])
    b.quad("paint", B, C, rc(C), rc(B), g=6); b.quad("paint", m(B), B, rc(B), rc(B), g=6, sym=False); b.quad("paint", C, m(C), rc(C), rc(C), g=6, sym=False)
    deck = lambda z, x: float(np.interp(x, [0, section(z)[3][0]], [section(z)[4][1], section(z)[3][1]])); dn = lambda q, d: (q[0] + d * .3, q[1] - d, q[2])
    gap = max(y0 + (y3 - y0) * t - deck(z0 + (z3 - z0) * t, w0 + (w3 - w0) * t) for t in np.linspace(0, 1, 9))     # does the cabin hover?
    if gap > -.01:
        A_, D_ = dn(A, gap + .03), dn(D, gap + .03); b.tag = TAG_SIDE if hi else 0; b.quad("paint", A_, D_, D, A, g=9); b.tag = 0; b.quad("paint", m(A_), A_, A, m(A), g=9, sym=False); b.quad("paint", D_, m(D_), m(D), D, g=9, sym=False)
    # lamps, grille, plates
    e_ = .014; fw, fy, fz = S[0][2][0], S[0][3][1], F + e_; L = p["lamp"]; hx, tx = p.get("headx", .40), p.get("tailx", .42)
    b.tag = TAG_HEAD; lamp(b, p, True, "parts", UV[p.get("head", "head")], fine=hi); b.tag = TAG_TAIL; lamp(b, p, False, "parts", UV[p.get("tail", "tail")], fine=hi); b.tag = 0
    gw, g0, g1 = p.get("grille", (.5, .03, .20)); g0 += p["sill"]; g1 += p["sill"]; low = lens(p, True)[0]
    if fw * gw > fw * hx - .02: g1 = min(g1, low - .015); g0 = min(g0, g1 - .05)          # under the lamps, not across them
    # how wide, from where to where above the sill
    b.quad("parts", (-fw * gw, g0, fz), (fw * gw, g0, fz), (fw * gw * .92, g1, fz), (-fw * gw * .92, g1, fz), UV["grille"], sym=False)
    rw, ry, rz = S[-1][2][0], S[-1][3][1], Rr - e_; T = p.get("tails", (.08, .24))
    pt = plate_top(p, rw)
    b.quad("parts", (.24, ry - pt - .12, rz), (-.24, ry - pt - .12, rz), (-.24, ry - pt, rz), (.24, ry - pt, rz), UV["plate"], sym=False)
    b.quad("parts", (rw * .9, p["sill"], rz), (-rw * .9, p["sill"], rz), (-rw * .9, p["sill"] + .13, rz), (rw * .9, p["sill"] + .13, rz), UV["dark"], sym=False)
    if "bed" in p:                          # a pickup's load bed: a dark floor inside painted walls
        z0b, z1b, wb, yb = p["bed"]; bf = .05 if hi else .02; b.quad("parts", (-wb, yb + bf, z0b), (wb, yb + bf, z0b), (wb, yb + bf, z1b), (-wb, yb + bf, z1b), UV["dark"], sym=False)
        if hi: b.box(wb, wb + .07, yb - .02, yb + .10, z1b, z0b, bottom=False); b.box(-wb, wb, yb - .02, yb + .10, z1b - .06, z1b, sym=False, bottom=False)
    for what, far, sym, *q in p.get("add", ()):        # boxes that make it what it is: racks, bars, wings, stacks
        b.tag = TAG_WING if q[5] < Rr + .62 and q[3] > section(max(q[4], Rr))[4][1] + .03 and what != "grey" and not (what == "dark" and "bed" in p) else 0
        if hi or far: b.box(*q, "paint" if what == "paint" else "parts", sym, UV.get(what))
    b.tag = 0
    if hi:
        ey = p["sill"] + .02; b.tag = TAG_EXHAUST
        for sx in (.30, .40): b.quad("parts", (sx + .06, ey, rz - .03), (sx - .03, ey, rz - .03), (sx - .03, ey + .08, rz - .03), (sx + .06, ey + .08, rz - .03), UV["grey"], sym=False)    # exhausts
        b.tag = TAG_MIRROR; b.box(w0 + .02, w0 + .20, y0 + .03, y0 + .15, z0 - .42, z0 - .30)                                    # mirrors
    return b.meshes()


# The vehicles, in the order of src/garage.c. A cabin is four (z, y, half width): base and top of the windscreen, top and base of the rear window.
CROWN = [(2.2, .02), (-2.2, .03)]
VEHICLES = dict(
    TENSHI=dict(front=2.18, rear=-2.14, axles=(1.30, -1.24), sill=.17, scoop=(1.55, 1.15),
        width=[(2.18, 1.42), (2.02, 1.62), (1.7, 1.72), (.6, 1.70), (-.6, 1.71), (-1.2, 1.76), (-1.9, 1.68), (-2.14, 1.54)],
        deck=[(2.18, .58), (2.02, .66), (1.3, .775), (.8, .86), (0, .885), (-1.2, .93), (-2.0, .945), (-2.14, .90)], crown=[(2.18, .01), (1.3, .05), (-2.0, .03)],
        cabin=[(.98, .87, .69), (.16, 1.245, .53), (-.62, 1.23, .52), (-1.52, .955, .64)], lamp=(.05, .15)),
    NORDEN=dict(front=2.22, rear=-2.28, axles=(1.34, -1.32), sill=.19, scoop=(1.65, 1.25),
        width=[(2.22, 1.5), (2.06, 1.68), (0, 1.74), (-2.1, 1.70), (-2.28, 1.58)],
        deck=[(2.22, .66), (2.0, .75), (.9, .90), (0, .93), (-1.4, .98), (-2.28, .96)], crown=CROWN,
        cabin=[(1.02, .91, .72), (.30, 1.42, .57), (-.92, 1.41, .56), (-1.55, .99, .68)], lamp=(.06, .15)),
    ESTATE=dict(front=2.22, rear=-2.34, axles=(1.34, -1.34), sill=.19, scoop=(1.65, 1.25),
        width=[(2.22, 1.5), (2.06, 1.68), (0, 1.74), (-2.1, 1.72), (-2.34, 1.62)],
        deck=[(2.22, .66), (2.0, .75), (.9, .90), (0, .93), (-2.34, .97)], crown=CROWN,
        cabin=[(1.02, .91, .72), (.30, 1.42, .57), (-1.72, 1.43, .58), (-2.18, .99, .70)], lamp=(.06, .15)),
    RANCHER=dict(front=2.30, rear=-2.45, axles=(1.45, -1.42), sill=.27, wheel=.34, scoop=(1.75, 1.35), bed=(-.68, -2.32, .66, 1.00),
        width=[(2.30, 1.56), (2.1, 1.72), (0, 1.76), (-2.2, 1.74), (-2.45, 1.70)],
        deck=[(2.30, .84), (2.1, .90), (.9, .97), (0, 1.0), (-2.45, 1.0)], crown=[(2.3, .02), (-.4, .02), (-.7, 0), (-2.45, 0)],
        cabin=[(.98, .98, .73), (.42, 1.53, .60), (-.36, 1.53, .60), (-.60, 1.02, .72)], lamp=(.08, .17)),
    OUTLAW=dict(front=2.42, rear=-2.30, axles=(1.48, -1.30), sill=.19, wheel=.33, scoop=(1.80, 1.25),
        width=[(2.42, 1.62), (2.2, 1.78), (1.2, 1.80), (0, 1.76), (-1.2, 1.88), (-2.0, 1.82), (-2.30, 1.66)],
        deck=[(2.42, .74), (2.2, .81), (1.4, .89), (.7, .93), (0, .94), (-1.2, 1.01), (-2.0, .99), (-2.30, .94)], crown=[(2.42, .02), (1.3, .06), (-2.2, .02)],
        cabin=[(.78, .94, .72), (.12, 1.29, .56), (-.52, 1.28, .55), (-1.92, 1.01, .62)], lamp=(.05, .17)),
    RONIN=dict(front=2.22, rear=-2.12, axles=(1.30, -1.26), sill=.13, wheel=.33, scoop=(1.45, 1.10),
        width=[(2.22, 1.40), (2.0, 1.68), (1.3, 1.84), (0, 1.74), (-1.25, 1.90), (-1.9, 1.84), (-2.12, 1.66)],
        deck=[(2.22, .48), (1.95, .62), (1.68, .76), (1.3, .81), (.8, .82), (0, .85), (-1.25, .92), (-2.0, .93), (-2.12, .88)], crown=[(2.2, .01), (1.2, .02), (-2.1, .02)],
        cabin=[(1.04, .82, .72), (.06, 1.17, .53), (-.46, 1.16, .52), (-1.78, .94, .56)], lamp=(.03, .12)),
    TERRANE=dict(front=2.22, rear=-2.28, axles=(1.36, -1.34), sill=.38, wheel=.39, scoop=(1.75, 1.35),
        width=[(2.22, 1.66), (2.05, 1.84), (0, 1.86), (-2.1, 1.84), (-2.28, 1.74)],
        deck=[(2.22, 1.0), (2.05, 1.06), (.9, 1.13), (0, 1.15), (-2.28, 1.16)], crown=CROWN,
        cabin=[(1.02, 1.14, .78), (.50, 1.74, .66), (-1.90, 1.75, .66), (-2.18, 1.17, .77)], lamp=(.09, .20)),
    HAULMASTER=dict(front=2.72, rear=-2.86, axles=(1.80, -1.66), sill=.46, wheel=.44, scoop=(2.15, 1.70), bed=(-.88, -2.72, .78, 1.32),
        width=[(2.72, 1.86), (2.5, 2.02), (0, 2.02), (-1.2, 2.06), (-2.6, 2.06), (-2.86, 2.0)],
        deck=[(2.72, 1.18), (2.5, 1.25), (1.3, 1.30), (0, 1.32), (-2.86, 1.32)], crown=[(2.7, .02), (-.6, .02), (-.9, 0), (-2.86, 0)],
        cabin=[(1.30, 1.31, .86), (.80, 2.02, .72), (-.56, 2.02, .72), (-.80, 1.34, .84)], lamp=(.12, .22)),
    PARCEL=dict(front=2.05, rear=-2.15, axles=(1.34, -1.30), sill=.26, wheel=.34, scoop=(.95, .55),
        width=[(2.05, 1.62), (1.85, 1.78), (-1.95, 1.78), (-2.15, 1.70)],
        deck=[(2.05, 1.00), (1.8, 1.12), (0, 1.16), (-2.15, 1.16)], crown=[(2.05, .02), (-2.15, .02)],
        cabin=[(1.90, 1.12, .80), (1.22, 1.98, .73), (-2.0, 2.0, .74), (-2.13, 1.17, .82)], lamp=(.16, .20)),
    WASP=dict(front=1.86, rear=-1.70, axles=(1.22, -1.36), sill=.17, trike=True, track=.80, scoop=(-.98, -1.25),
        width=[(1.86, .80), (1.65, 1.04), (.9, 1.12), (0, 1.22), (-.7, 1.00), (-1.70, .46)],
        deck=[(1.86, .40), (1.5, .52), (.8, .70), (0, .74), (-.8, .84), (-1.70, .78)], crown=[(1.86, .01), (.8, .04), (-1.7, .02)],
        cabin=[(.86, .71, .46), (.34, 1.10, .34), (-.30, 1.12, .33), (-.98, .86, .34)], lamp=(.02, .13)),
    GRILLO=dict(front=1.92, rear=-1.82, axles=(1.22, -1.20), sill=.18, scoop=(1.45, 1.10), head="head1", headx=.55, tail="tail1", tailx=.66, tails=(.10, .28), grille=(.46, .16, .34),
        width=[(1.92, 1.40), (1.76, 1.58), (0, 1.64), (-1.6, 1.64), (-1.82, 1.52)],
        deck=[(1.92, .68), (1.72, .77), (.9, .90), (0, .93), (-1.82, .97)], crown=CROWN,
        cabin=[(.98, .91, .68), (.36, 1.40, .55), (-1.28, 1.38, .55), (-1.74, .98, .66)], lamp=(.05, .17),
        add=[("paint", True, False, -.55, .55, 1.36, 1.41, -1.62, -1.26), ("dark", False, True, .815, .835, .42, .50, -.80, .80)]),
    ARASHI=dict(front=2.18, rear=-2.20, axles=(1.32, -1.28), sill=.17, scoop=(1.62, 1.18), head="headbar", headx=.52, tail="tail1", tailx=.55, tails=(.08, .22), grille=(.62, .03, .28),
        width=[(2.18, 1.50), (2.0, 1.68), (1.3, 1.78), (.6, 1.70), (-.6, 1.70), (-1.28, 1.80), (-2.0, 1.70), (-2.20, 1.58)],
        deck=[(2.18, .62), (2.0, .71), (.95, .87), (0, .92), (-1.4, .98), (-2.20, .97)], crown=[(2.18, .01), (1.2, .04), (-2.2, .03)],
        cabin=[(1.02, .88, .70), (.28, 1.38, .56), (-.86, 1.37, .55), (-1.48, .99, .66)], lamp=(.06, .11),
        add=[("paint", True, True, .52, .57, .97, 1.24, -2.12, -1.94), ("paint", True, False, -.76, .76, 1.24, 1.28, -2.22, -1.90), ("dark", True, False, -.24, .24, .855, .955, 1.36, 1.62)]),
    N60=dict(front=2.36, rear=-2.46, axles=(1.46, -1.42), sill=.18, wheel=.33, scoop=(1.75, 1.35), headx=.46, tail="tailbar", tailx=.40, tails=(.09, .20), grille=(.30, .18, .40),
        width=[(2.36, 1.58), (2.18, 1.76), (0, 1.82), (-2.2, 1.78), (-2.46, 1.64)],
        deck=[(2.36, .66), (2.15, .76), (1.0, .91), (0, .94), (-1.7, 1.00), (-2.46, .98)], crown=CROWN,
        cabin=[(1.12, .92, .76), (.32, 1.41, .60), (-1.02, 1.40, .59), (-1.80, 1.00, .70)], lamp=(.05, .13),
        add=[("dark", True, False, -.62, .62, .19, .30, 2.30, 2.385), ("paint", False, False, -.66, .66, 1.00, 1.04, -2.46, -2.32)]),
    VIGILANTE=dict(front=2.40, rear=-2.36, axles=(1.46, -1.36), sill=.17, wheel=.36, scoop=(1.75, 1.20), head="headbar", headx=.58, tail="tailbar", tailx=.30, tails=(.07, .20), grille=(.92, .22, .40),
        width=[(2.40, 1.68), (2.2, 1.84), (1.4, 1.92), (.3, 1.80), (-1.3, 1.98), (-2.1, 1.90), (-2.36, 1.74)],
        deck=[(2.40, .74), (2.2, .82), (1.4, .91), (.8, .94), (0, .95), (-1.3, 1.03), (-2.1, 1.02), (-2.36, .99)], crown=[(2.40, .02), (1.4, .07), (-2.3, .02)],
        cabin=[(.88, .95, .74), (.16, 1.32, .58), (-.72, 1.31, .57), (-1.74, 1.03, .62)], lamp=(.06, .10),
        add=[("dark", True, False, -.80, .80, .13, .17, 2.20, 2.46), ("paint", True, False, -.78, .78, 1.01, 1.08, -2.40, -2.22), ("dark", False, True, .20, .42, .96, .985, 1.20, 1.60)]),
    KOMET=dict(front=2.12, rear=-2.22, axles=(1.24, -1.22), sill=.15, wheel=.33, scoop=(-1.62, -1.86), head="head1", headx=.62, tail="tailbar", tailx=.05, tails=(.12, .19), grille=(.70, .04, .15),
        width=[(2.12, 1.34), (1.9, 1.62), (1.2, 1.76), (.2, 1.70), (-1.2, 1.94), (-1.9, 1.80), (-2.22, 1.50)],
        deck=[(2.12, .60), (1.95, .74), (1.2, .84), (.7, .85), (0, .88), (-1.2, .98), (-1.8, .92), (-2.22, .76)], crown=[(2.12, .0), (1.2, -.03), (.6, .02), (-2.2, .04)],
        cabin=[(1.00, .86, .70), (.28, 1.28, .53), (-.42, 1.27, .52), (-1.86, .97, .54)], lamp=(.02, .22)),
    RAIJIN=dict(front=2.36, rear=-2.32, axles=(1.44, -1.36), sill=.12, wheel=.36, scoop=(1.55, 1.15), head="headbar", headx=.55, tail="tail1", tailx=.30, tails=(.07, .24), grille=(.80, .03, .22),
        width=[(2.36, 1.54), (2.1, 1.80), (1.4, 1.96), (.2, 1.80), (-1.35, 2.00), (-2.0, 1.92), (-2.32, 1.76)],
        deck=[(2.36, .50), (2.1, .63), (1.44, .84), (.9, .85), (0, .88), (-1.35, .97), (-2.32, .98)], crown=[(2.3, .01), (1.3, .03), (-2.3, .02)],
        cabin=[(.90, .86, .73), (.0, 1.20, .55), (-.62, 1.19, .54), (-1.90, .99, .58)], lamp=(.02, .09),
        add=[("dark", True, False, -.86, .86, .08, .12, 2.10, 2.44), ("dark", True, True, .40, .45, .97, 1.20, -2.22, -2.02), ("paint", True, False, -.88, .88, 1.20, 1.245, -2.36, -2.02), ("paint", True, True, .86, .90, 1.10, 1.32, -2.38, -2.00), ("dark", False, True, .90, .985, .45, .62, -1.0, -.72)]),
    TANUKI=dict(front=1.98, rear=-2.20, axles=(1.30, -1.32), sill=.25, wheel=.31, scoop=(1.50, 1.15), bed=(-.42, -2.08, .60, .94), head="head1", headx=.60, tail="tail1", tailx=.72, tails=(.06, .28),
        width=[(1.98, 1.42), (1.8, 1.56), (0, 1.58), (-2.0, 1.58), (-2.20, 1.54)],
        deck=[(1.98, .76), (1.8, .82), (.9, .90), (0, .94), (-2.20, .94)], crown=[(1.98, .02), (-.2, .02), (-.44, 0), (-2.20, 0)],
        cabin=[(.94, .92, .65), (.46, 1.44, .54), (-.16, 1.44, .54), (-.36, .96, .64)], lamp=(.06, .17),
        add=[("grey", True, True, .56, .60, .94, 1.42, -.54, -.50), ("grey", True, False, -.60, .60, 1.40, 1.44, -.54, -.50)]),
    RIDGEBACK=dict(front=2.52, rear=-2.66, axles=(1.62, -1.56), sill=.36, wheel=.40, scoop=(2.0, 1.55), bed=(-.86, -2.52, .74, 1.14), headx=.60, tail="tail1", tailx=.80, tails=(.05, .34), grille=(.60, .24, .56),
        width=[(2.52, 1.74), (2.3, 1.90), (0, 1.90), (-2.4, 1.90), (-2.66, 1.84)],
        deck=[(2.52, 1.02), (2.3, 1.08), (1.1, 1.12), (0, 1.14), (-2.66, 1.14)], crown=[(2.5, .03), (-.5, .02), (-.88, 0), (-2.66, 0)],
        cabin=[(1.16, 1.13, .80), (.56, 1.76, .67), (-.58, 1.76, .67), (-.80, 1.16, .79)], lamp=(.10, .20),
        add=[("dark", True, False, -.80, .80, .40, .54, 2.50, 2.62), ("amber", False, True, .12, .20, 1.78, 1.81, .36, .46), ("dark", True, True, .70, .75, 1.14, 1.72, -.98, -.92), ("dark", True, False, -.75, .75, 1.68, 1.74, -.98, -.92)]),
    COPPERHEAD=dict(front=2.42, rear=-2.52, axles=(1.52, -1.46), sill=.20, wheel=.37, scoop=(1.85, 1.35), bed=(-.62, -2.36, .72, 1.01), head="headbar", headx=.62, tail="tail1", tailx=.76, tails=(.05, .26), grille=(.78, .05, .30),
        width=[(2.42, 1.66), (2.2, 1.84), (1.5, 1.92), (.3, 1.82), (-1.46, 1.98), (-2.3, 1.88), (-2.52, 1.80)],
        deck=[(2.42, .82), (2.2, .89), (1.0, .97), (0, 1.0), (-2.52, 1.01)], crown=[(2.4, .02), (1.4, .06), (-.3, .02), (-.64, 0), (-2.52, 0)],
        cabin=[(1.02, .98, .76), (.36, 1.48, .61), (-.34, 1.48, .61), (-.58, 1.02, .74)], lamp=(.06, .12),
        add=[("dark", True, False, -.84, .84, .15, .20, 2.22, 2.48), ("paint", True, False, -.88, .88, 1.10, 1.14, -2.58, -2.30), ("paint", True, True, .84, .88, 1.00, 1.12, -2.52, -2.34)]),
    SANDSTORM=dict(front=2.36, rear=-2.40, axles=(1.62, -1.56), sill=.52, wheel=.46, scoop=(1.95, 1.50), bed=(-.62, -2.28, .66, 1.22), head="head1", headx=.62, tail="tailbar", tailx=.78, tails=(.06, .20), grille=(.55, .20, .46),
        width=[(2.36, 1.46), (2.1, 1.80), (1.6, 2.02), (.5, 1.76), (-1.0, 1.80), (-1.56, 2.04), (-2.2, 1.84), (-2.40, 1.72)],
        deck=[(2.36, 1.02), (2.1, 1.14), (1.6, 1.24), (.9, 1.18), (0, 1.20), (-1.56, 1.24), (-2.40, 1.22)], crown=[(2.36, 0), (1.5, .0), (-.3, .02), (-.64, 0), (-2.4, 0)],
        cabin=[(1.00, 1.19, .72), (.42, 1.74, .58), (-.36, 1.74, .58), (-.58, 1.22, .70)], lamp=(.06, .18),
        add=[("white", True, True, .06, .24, 1.78, 1.90, .30, .38), ("white", True, True, .32, .50, 1.78, 1.90, .30, .38), ("grey", True, True, .56, .62, 1.22, 1.80, -.76, -.70), ("grey", True, False, -.62, .62, 1.76, 1.82, -.76, -.70), ("dark", True, False, -.34, .34, 1.24, 1.62, -1.94, -1.60), ("grey", True, False, -.50, .50, .42, .56, 2.34, 2.50)]),
    KURIER=dict(front=2.40, rear=-2.62, axles=(1.66, -1.52), sill=.24, wheel=.36, scoop=(1.20, .80), headx=.64, head="headbar", tail="tail1", tailx=.80, tails=(-.34, -.04), grille=(.44, .28, .50),
        width=[(2.40, 1.72), (2.2, 1.90), (-2.4, 1.92), (-2.62, 1.86)],
        deck=[(2.40, .96), (2.1, 1.10), (1.5, 1.20), (0, 1.22), (-2.62, 1.22)], crown=[(2.40, .02), (-2.62, .02)],
        cabin=[(1.86, 1.16, .84), (.96, 2.06, .76), (-2.46, 2.10, .78), (-2.60, 1.24, .88)], lamp=(.02, .20),
        add=[("paint", True, False, -.74, .74, 2.08, 2.18, -2.74, -2.40), ("dark", True, False, -.84, .84, .20, .25, 2.20, 2.46), ("paint", True, True, .84, .90, 1.22, 1.98, -2.36, .10)]),
    IRONSIDE=dict(front=2.86, rear=-3.02, axles=(1.90, -1.76), sill=.40, wheel=.50, scoop=(2.35, 1.85), bed=(-.78, -2.86, .82, 1.44), head="head1", headx=.68, tail="tailbar", tailx=.70, tails=(.06, .24), grille=(.62, .30, .86),
        width=[(2.86, 1.84), (2.6, 2.04), (1.9, 2.18), (.6, 2.04), (-1.0, 2.10), (-1.76, 2.26), (-2.7, 2.14), (-3.02, 2.06)],
        deck=[(2.86, 1.32), (2.6, 1.40), (1.4, 1.44), (0, 1.44), (-3.02, 1.44)], crown=[(2.8, .03), (-.5, .02), (-.8, 0), (-3.02, 0)],
        cabin=[(1.36, 1.45, .88), (.90, 2.02, .74), (-.44, 2.02, .74), (-.70, 1.46, .86)], lamp=(.16, .22),
        add=[("grey", True, True, .80, .92, 1.44, 2.36, -.98, -.86), ("grey", True, False, -.92, .92, .44, .66, 2.84, 3.00), ("amber", False, True, .10, .20, 2.05, 2.10, .74, .84), ("amber", False, True, .42, .52, 2.05, 2.10, .74, .84), ("paint", True, False, -1.02, 1.02, 1.74, 1.80, -3.10, -2.72), ("paint", True, True, .96, 1.02, 1.42, 1.76, -3.02, -2.80)]),
    YAMA=dict(front=2.16, rear=-2.26, axles=(1.34, -1.32), sill=.30, wheel=.36, scoop=(1.70, 1.30), head="headbar", headx=.50, tail="tail1", tailx=.74, tails=(-.12, .14), grille=(.60, .10, .30),
        width=[(2.16, 1.58), (1.98, 1.78), (0, 1.82), (-2.0, 1.80), (-2.26, 1.66)],
        deck=[(2.16, .84), (1.96, .94), (1.0, 1.04), (0, 1.07), (-2.26, 1.10)], crown=CROWN,
        cabin=[(1.10, 1.05, .76), (.34, 1.62, .62), (-1.36, 1.60, .60), (-2.12, 1.12, .70)], lamp=(.05, .12),
        add=[("grey", False, True, .50, .54, 1.62, 1.68, -1.30, .20), ("paint", True, False, -.58, .58, 1.58, 1.62, -1.66, -1.34)]),
    SIDEWINDER=dict(front=1.96, rear=-1.86, axles=(1.22, -1.16), sill=.46, wheel=.43, scoop=(1.55, 1.20), head="head1", headx=.62, tail="tailbar", tailx=.80, tails=(.08, .28), grille=(.56, .18, .50),
        width=[(1.96, 1.52), (1.8, 1.66), (1.2, 1.78), (0, 1.66), (-1.2, 1.78), (-1.86, 1.66)],
        deck=[(1.96, 1.08), (1.8, 1.14), (.8, 1.18), (0, 1.20), (-1.86, 1.20)], crown=[(1.96, .02), (-1.86, .02)],
        cabin=[(.82, 1.19, .74), (.56, 1.78, .68), (-1.72, 1.78, .68), (-1.80, 1.22, .74)], lamp=(.06, .22),
        add=[("dark", True, False, -.36, .36, .82, 1.50, -2.06, -1.88), ("grey", True, False, -.72, .72, .50, .64, 1.96, 2.12), ("white", True, True, .10, .28, 1.80, 1.92, .44, .52), ("white", True, True, .36, .54, 1.80, 1.92, .44, .52)]),
    GIPFEL=dict(front=2.30, rear=-2.36, axles=(1.44, -1.42), sill=.28, wheel=.40, scoop=(1.80, 1.35), head="headbar", headx=.58, tail="tailbar", tailx=.06, tails=(-.02, .06), grille=(.40, .22, .50),
        width=[(2.30, 1.70), (2.1, 1.90), (1.44, 1.98), (.2, 1.88), (-1.42, 2.00), (-2.1, 1.92), (-2.36, 1.76)],
        deck=[(2.30, .90), (2.1, 1.00), (1.1, 1.09), (0, 1.12), (-2.36, 1.14)], crown=CROWN,
        cabin=[(1.12, 1.10, .80), (.30, 1.62, .63), (-1.16, 1.60, .61), (-2.16, 1.15, .70)], lamp=(.06, .11),
        add=[("dark", True, False, -.78, .78, .26, .36, 2.22, 2.35), ("paint", True, False, -.64, .64, 1.57, 1.61, -1.54, -1.14)]),
    MASTINO=dict(front=2.34, rear=-2.34, axles=(1.46, -1.44), sill=.24, wheel=.42, scoop=(1.75, 1.35), head="headbar", headx=.56, tail="tailbar", tailx=.50, tails=(.02, .10), grille=(.86, .06, .26),
        width=[(2.34, 1.62), (2.1, 1.90), (1.46, 2.06), (.2, 1.88), (-1.44, 2.10), (-2.1, 1.98), (-2.34, 1.80)],
        deck=[(2.34, .78), (2.1, .90), (1.2, 1.05), (0, 1.10), (-1.44, 1.17), (-2.34, 1.17)], crown=[(2.34, .0), (1.4, .05), (-2.3, .02)],
        cabin=[(1.16, 1.06, .78), (.20, 1.54, .61), (-.90, 1.52, .59), (-2.14, 1.18, .62)], lamp=(.03, .08),
        add=[("dark", True, False, -.92, .92, .18, .24, 2.10, 2.42), ("dark", True, True, .55, .80, .36, .52, 2.28, 2.36), ("paint", True, False, -.72, .72, 1.19, 1.24, -2.44, -2.16), ("dark", False, True, .20, .44, 1.11, 1.135, 1.40, 1.70)]),
    FRECCIA=dict(front=2.00, rear=-1.86, axles=(1.20, -1.12), sill=.14, wheel=.30, scoop=(-1.10, -1.36), head="headbar", headx=.60, tail="tail1", tailx=.58, tails=(.08, .24), grille=(.55, .04, .14),
        width=[(2.00, 1.36), (1.8, 1.54), (1.2, 1.64), (0, 1.60), (-1.12, 1.68), (-1.86, 1.56)],
        deck=[(2.00, .46), (1.8, .53), (1.2, .70), (.7, .78), (0, .82), (-1.0, .87), (-1.86, .86)], crown=[(2.0, .01), (1.0, .02), (-1.86, .02)],
        cabin=[(.94, .75, .66), (.22, 1.14, .52), (-.42, 1.14, .52), (-.72, .87, .64)], lamp=(.02, .07),
        add=[("paint", True, True, .56, .72, .86, 1.10, -1.20, -.60), ("dark", False, False, -.44, .44, .90, .925, -1.50, -.80)]),
    TEMPESTA=dict(front=2.18, rear=-2.10, axles=(1.32, -1.22), sill=.11, wheel=.33, scoop=(-1.16, -1.46), head="headbar", headx=.58, tail="tail1", tailx=.64, tails=(.06, .20), grille=(.88, .03, .15),
        width=[(2.18, 1.46), (1.95, 1.74), (1.32, 1.88), (.2, 1.76), (-1.22, 1.98), (-1.8, 1.92), (-2.10, 1.76)],
        deck=[(2.18, .40), (1.95, .50), (1.5, .72), (1.1, .74), (0, .82), (-1.22, .93), (-2.10, .90)], crown=[(2.18, .0), (1.3, -.02), (.8, .02), (-2.1, .02)],
        cabin=[(1.16, .73, .72), (.18, 1.11, .52), (-.38, 1.11, .51), (-1.50, .92, .52)], lamp=(.0, .08),
        add=[("dark", True, True, .84, .96, .40, .68, -.86, -.50), ("dark", True, False, -.60, .60, .10, .24, -2.18, -2.06), ("dark", False, False, -.40, .40, .955, .975, -1.98, -1.60), ("paint", True, False, -.80, .80, .90, .95, -2.16, -1.98)]),
    COMET=dict(front=2.14, rear=-2.10, axles=(1.24, -1.22), sill=.12, wheel=.35, scoop=(-1.34, -1.60), head="head", headx=.52, tail="tail1", tailx=.70, tails=(.10, .28), grille=(.46, .02, .16),
        width=[(2.14, 1.42), (1.9, 1.72), (1.24, 1.88), (.1, 1.72), (-1.22, 1.94), (-1.8, 1.88), (-2.10, 1.74)],
        deck=[(2.14, .46), (1.9, .62), (1.24, .80), (.8, .74), (0, .80), (-1.22, .92), (-1.8, .88), (-2.10, .80)], crown=[(2.14, .0), (1.2, -.05), (.7, .02), (-1.2, .0), (-2.1, .04)],
        cabin=[(1.00, .74, .70), (.24, 1.05, .52), (-.30, 1.05, .52), (-1.76, .88, .54)], lamp=(.01, .17),
        add=[("white", True, True, .10, .30, .52, .58, 1.98, 2.06), ("dark", True, True, .86, .95, .50, .72, -.84, -.62), ("paint", True, False, -.82, .82, .80, .92, -2.14, -2.02)]),
    IMPERATORE=dict(front=2.34, rear=-2.20, axles=(1.42, -1.28), sill=.09, wheel=.36, scoop=(-1.18, -1.50), head="headbar", headx=.66, tail="tailbar", tailx=.12, tails=(.05, .11), grille=(.94, .02, .13),
        width=[(2.34, 1.30), (2.0, 1.80), (1.42, 2.02), (.3, 1.80), (-.5, 1.84), (-1.28, 2.10), (-1.9, 2.04), (-2.20, 1.86)],
        deck=[(2.34, .30), (2.0, .46), (1.55, .74), (1.42, .76), (1.0, .70), (0, .80), (-1.28, .95), (-2.20, .93)], crown=[(2.34, .02), (1.8, .03), (1.42, -.06), (.9, .02), (-1.28, .0), (-2.2, .02)],
        cabin=[(1.30, .70, .70), (.26, 1.07, .48), (-.34, 1.08, .46), (-1.74, .95, .40)], lamp=(.01, .06),
        add=[("dark", True, False, -.94, .94, .05, .09, 2.02, 2.46), ("dark", True, True, .88, 1.02, .30, .66, -.88, -.42), ("dark", True, True, .52, .57, .92, 1.18, -2.14, -1.96), ("paint", True, False, -.98, .98, 1.17, 1.215, -2.34, -1.92), ("paint", True, True, .95, .99, 1.04, 1.30, -2.36, -1.90), ("paint", True, False, -.02, .02, 1.00, 1.17, -2.10, -.50), ("dark", True, False, -.70, .70, .06, .22, -2.30, -2.10), ("grey", True, True, .06, .18, .56, .68, -2.26, -2.18)]),
)

ROUND = 16, 20                              # corners of a wheel on the move, and of one that stands still to be looked at
def fan(n):
    """a disc of so many corners as one strip"""
    out, lo, hi = [0], 1, n - 1
    while lo <= hi:
        out.append(lo); lo += 1
        if lo <= hi: out.append(hi); hi -= 1
    return out

def wheel(n):
    m = Mesh(); r, w = .31, .20; an = np.linspace(0, 2 * np.pi, n + 1); W = (255, 255, 255, 255); D = (150, 150, 150, 255)
    rows = [[[x, r * np.cos(a), r * np.sin(a), 40, 40, D, (0, np.cos(a), np.sin(a))] for a in an] for x in (0, w)]
    for part in (slice(0, n // 2 + 1), slice(n // 2, n + 1)): m.grid([rows[0][part], rows[1][part]])
    ring = [[w, r * np.cos(a), r * np.sin(a), 16 + 15.4 * np.sin(a), 48 - 15.4 * np.cos(a), W, (1, 0, 0)] for a in an[:-1]]
    order = fan(n)
    m.add(ring, [order]); m.add([[0, *v[1:3], 40, 40, (110, 110, 110, 255), (-1, 0, 0)] for v in reversed(ring[::2])], [fan(n // 2)]); return {"parts": m}      # and the side towards the car

def plate(m, a, b, c, d, col, uv=(40, 40), n=None):
    """a flat piece in one colour, seen from the side it runs anticlockwise on"""
    P = np.array([a, b, c, d], float); n = np.cross(P[1] - P[0], P[3] - P[0]) if n is None else n
    m.quad(*[[*p, *uv, (*col, 255), n] for p in (a, b, c, d)])

def block(m, x0, x1, y0, y1, z0, z1, col, top=None):
    s = tuple(int(v * .62) for v in col); t = top or col
    plate(m, (x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0), t, (56, 56))
    for q in (((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)), ((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)), ((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)), ((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0))): plate(m, *q, s, (56, 56))

def rig():
    """the dyno's frame. Its origin is under the rear axle; the drums turn in the gap there"""
    m = Mesh(); H = .14; W = 1.5; S = (96, 100, 112); Y = (255, 190, 30); K = (30, 30, 36)
    block(m, -W, W, 0, H, .42, 5.0, S); block(m, -W, W, 0, H, -1.1, -.42, S)
    for s in (-1, 1): block(m, *sorted((s * W, s * (W - .16))), 0, H + .02, -.42, .42, Y)
    block(m, -.38, .38, 0, H, -.42, .42, S)
    for z0, z1, y0, y1 in ((5.0, 5.9, H, 0), (-1.1, -2.0, H, 0)):
        q = [(-W, y1, z1), (W, y1, z1), (W, y0, z0), (-W, y0, z0)]; q = q if z1 > z0 else [q[1], q[0], q[3], q[2]]; plate(m, *q, (150, 150, 160), (56, 56))          # ramps
    for z in np.arange(.55, 4.9, .55): plate(m, (-W + .02, H + .012, z + .1), (-W + .14, H + .012, z + .1), (-W + .14, H + .012, z - .12), (-W + .02, H + .012, z - .12), Y, (56, 56)); plate(m, (W - .14, H + .012, z + .1), (W - .02, H + .012, z + .1), (W - .02, H + .012, z - .12), (W - .14, H + .012, z - .12), Y, (56, 56))
    block(m, -2.5, -2.35, 0, 1.15, 1.2, 1.35, K); block(m, -2.95, -1.95, 1.1, 1.75, 1.15, 1.3, K)                      # the operator's screen, turned to the back
    plate(m, (-1.99, 1.15, 1.14), (-2.91, 1.15, 1.14), (-2.91, 1.70, 1.14), (-1.99, 1.70, 1.14), (90, 220, 255), (56, 56))
    for x in (-1.0, 1.0): block(m, x - .06, x + .06, 0, .5, 6.3, 6.5, K)                                                    # a fan in front of the radiator
    block(m, -1.15, 1.15, .45, 1.55, 6.3, 6.6, (214, 60, 40)); a = np.linspace(0, 2 * np.pi, 13)
    for x in (-.55, .55):
        for p, q in zip(a[:-1], a[1:]): m.add([[x, 1.0, 6.29, 40, 40, (20, 20, 26, 255), (0, 0, -1)], [x + .48 * np.cos(q), 1.0 + .48 * np.sin(q), 6.29, 40, 40, (54, 56, 66, 255), (0, 0, -1)], [x + .48 * np.cos(p), 1.0 + .48 * np.sin(p), 6.29, 40, 40, (54, 56, 66, 255), (0, 0, -1)]], [[0, 1, 2]])
    return {"parts": m}

def drum():
    """a roller as wide as the frame, along x, with stripes so that it is seen to turn"""
    m = Mesh(); n = 12; r = .17; an = np.linspace(0, 2 * np.pi, n + 1)
    for side in (-1, 1):
        x0, x1 = sorted((side * .40, side * 1.33))
        for k in range(n):
            c = (240, 190, 60, 255) if k % 6 == 0 else (120, 124, 138, 255)
            m.grid([[[x, r * np.cos(an[j]), r * np.sin(an[j]), 56, 56, c, (0, np.cos(an[j]), np.sin(an[j]))] for j in (k, k + 1)] for x in (x0, x1)])
    return {"parts": m}

def lamps(p):
    """height of the head and tail lamps, how far out each is: for the glows"""
    zs, sec = shape(p, True); f, e = sec(p["front"]), sec(p["rear"]); g = glows(p); return g[1], g[4], g[0], g[3]

def rim(k, n):
    """a wheel with one of the shop's rims: the tyre's side, and the rim set back in it. Four to a picture"""
    m = Mesh(); r, w = .31, .20; an = np.linspace(0, 2 * np.pi, n + 1); mat = "rimsa" if k < 4 else "rimsb"; u0, v0 = 32 * (k & 1), 16 * (k & 2); W = (255, 255, 255, 255); D = (150, 150, 150, 255); T = (u0 + 1, v0 + 1)
    rows = [[[x, r * np.cos(a), r * np.sin(a), *T, D, (0, np.cos(a), np.sin(a))] for a in an] for x in (0, w)]
    for part in (slice(0, n // 2 + 1), slice(n // 2, n + 1)): m.grid([rows[0][part], rows[1][part]])
    R1 = .245; deep = (.030, .055, .020, .040, .070, .030, .050, .015)[k]; pt = lambda R, x, a, c: [x, R * np.cos(a), R * np.sin(a), u0 + 16 + 15.4 * np.sin(a) * R / r, v0 + 16 - 15.4 * np.cos(a) * R / r, c, (1, 0, 0)]
    for part in (an[:n // 2 + 1], an[n // 2:]): m.grid([[pt(R1, w, a, W) for a in part], [pt(r, w, a, W) for a in part]][::-1]); m.grid([[pt(R1, w, a, (170, 170, 170, 255)) for a in part], [pt(R1 * .96, w - deep, a, (110, 110, 110, 255)) for a in part]])
    order = fan(n)
    m.add([pt(R1 * .96, w - deep, a, W) for a in an[:-1]], [order]); m.add([[0, r * np.cos(a), r * np.sin(a), *T, (110, 110, 110, 255), (-1, 0, 0)] for a in an[:-1:2][::-1]], [fan(n // 2)]); return {mat: m}

def tiny(p):
    """the whole vehicle in one go for far down the road, where it is a dozen pixels wide: about sixty triangles, all in paint; glass, wheels and shadows are corners that are black"""
    zs, at = shape(p, False); F, R = p["front"], p["rear"]; (z0, y0, w0), (z1, y1, w1), (z2, y2, w2), (z3, y3, w3) = p["cabin"]
    m = Mesh(); W, G, K = (255, 255, 255, 255), (26, 30, 40, 255), (10, 10, 12, 255)
    def lay(quads):                         # each four corners (point, colour, normal) and roughly the way it faces
        vs, strips, seen = [], [], {}
        for q, out in quads:
            P = np.array([v[0] for v in q], float); q = q if np.dot(np.cross(P[2] - P[0], P[3] - P[1]), out) > 0 else q[::-1]; ix = []
            for a, c, n in q:
                k = (*np.round(a, 3), c, n)
                if k not in seen: seen[k] = len(vs); vs.append([*a, 0, 0, c, n])
                ix.append(seen[k])
            strips.append([ix[0], ix[1], ix[3], ix[2]])
        m.add(vs, strips)
    # the body: four ribs, on each the sill, the shoulder and the edge of the deck
    Z = [F, max(min(z0, F - .5), 0), min(max(z3, R + .5), -.1), R]; ribs = []
    for z in Z:
        c = at(z); e = 1 if z == F else -1 if z == R else 0
        ribs.append([((c[1][0], p["sill"], z), (70, 70, 74, 255), (1, -.3, e)), ((c[1][0], (c[1][1] + c[2][1]) / 2, z), W, (1, .3, e)), ((c[3][0], c[3][1], z), W, (.4, 1, e * .6))])
    flip = lambda v: ((-v[0][0], *v[0][1:]), v[1], (-v[2][0], *v[2][1:])); Q = []
    for a, b in zip(ribs, ribs[1:]):
        for k in range(2): Q += [((a[k], b[k], b[k + 1], a[k + 1]), (1, .2, 0)), (tuple(map(flip, (a[k], b[k], b[k + 1], a[k + 1]))), (-1, .2, 0))]
        Q.append(((a[2], b[2], flip(b[2]), flip(a[2])), (0, 1, 0)))
    for r, s in ((ribs[0], 1), (ribs[-1], -1)): Q += [((r[k], flip(r[k]), flip(r[k + 1]), r[k + 1]), (0, 0, s)) for k in range(2)]
    lay(Q)
    # the cabin, and the wheels as two dark blocks from side to side with the underside between them
    dn = .12; v = lambda x, y, z, c, n: ((x, y, z), c, n); A, D = v(w0, y0 - dn, z0, G, (.7, .4, .6)), v(w3, y3 - dn, z3, G, (.7, .4, -.6)); B, C = v(w1, y1, z1, G, (.6, .6, .5)), v(w2, y2, z2, G, (.6, .6, -.5)); b, c = v(w1, y1, z1, W, (.2, 1, .1)), v(w2, y2, z2, W, (.2, 1, -.1))
    Q = [((A, D, C, B), (1, .3, 0)), (tuple(map(flip, (A, D, C, B))), (-1, .3, 0)), ((A, flip(A), flip(B), B), (0, .3, 1)), ((D, flip(D), flip(C), C), (0, .3, -1)), ((b, flip(b), flip(c), c), (0, 1, 0))]
    r = p.get("wheel", .31); wide = lambda a: track(p) + .1 if p.get("trike") else at(a)[1][0] + .015
    for a in p["axles"]:
        t, h = wide(a), min(r * 1.75, at(a)[2][1] - .06)
        q = [v(x, y, a + z, K, (0, 1, 0)) for x, z in ((t, r * .9), (t, -r * .9), (-t, -r * .9), (-t, r * .9)) for y in (0, h)]
        for k, out in enumerate(((1, 0, 0), (0, 0, -1), (-1, 0, 0), (0, 0, 1))): i, j = 2 * k, 2 * k + 2 & 7; Q.append(((q[i], q[j], q[j + 1], q[i + 1]), out))
    lay(Q); return {"paint": m}

NP = 1 + sum(n for _, n in car_parts.GROUPS)        # pieces a vehicle: the good model, then the parts
Body.weave = 64; near, far_, bolt = [], [], []; about = []
def make(n): p = VEHICLES[n]; return car(p, False), car(p, True), [b.meshes() for _, _, b in car_parts.parts(p)]
with Pool() as pool: made = pool.map(make, VEHICLES, chunksize=1)          # half a minute instead of two
for (n, p), (f, m, b) in zip(VEHICLES.items(), made):
    far_.append(f); near.append(m); bolt.append(b)
    about.append((*p["axles"], track(p), int(p.get("wheel", .31) * 1000), 1 if p.get("trike") else 0, lamps(p)))
STRIPE = 250                                # not a material of the renderer: paint in the decal's colour
GRAPHIC = 251                               # one of the pictures of tools/gen_decals.py
def entries(M, pk): return [(STRIPE if mat == "stripe" else GRAPHIC if mat == "graphic" else MAT[mat], tag, *pk.mesh(M[k], (0, 0, 0), SC)) for k in M for mat, tag in [k if isinstance(k, tuple) else (k, 0)]]
def corners(M): return np.array([v[:3] for m in M.values() for s in m.patches for v in s[0]])
def piece(M):
    """a model on its own: meshes, batches, corners and strips, all counted from its start (piece_t in src/render.c)"""
    pk = Packer(); mr = entries(M, pk); a = 8 + 4 * len(mr); a = (a + 3) & ~3; b = (a + 8 * len(pk.batches) + 15) & ~15; c = b + len(pk.verts)
    h = struct.pack(">HHHH", len(mr), a, b, c // 2) + b"".join(struct.pack(">BBBB", m, t, bn, b0) for m, t, b0, bn in mr); h += bytes(a - len(h)) + b"".join(struct.pack(">HHHH", v, x, n, i) for v, n, x, i in pk.batches)
    d = h + bytes(b - len(h)) + bytes(pk.verts) + pk.idx_bytes(); return d + bytes(-len(d) % 16), pk.nt
data, where, sizes, tris = b"", [], [[], []], []
for v in range(len(VEHICLES)):
    for k, M in enumerate([near[v]] + bolt[v]):
        d, nt = piece(M) if any(m.patches for m in M.values()) else (b"", 0); where.append(len(data)); data += d; sizes[k > 0].append(len(d)); tris.append(nt)
where.append(len(data)); TABLE = len(data); open(ROOT + "/assets/data/carbits.bin", "wb").write(data + struct.pack(">%dI" % len(where), *where))         # where each piece begins comes after them
print("good models: up to", max(sizes[0]), "bytes,", max(tris[::NP]), "triangles; parts: up to", max(sizes[1]), "bytes, on average", sum(sizes[1]) // len(sizes[1]), "; in all", len(data) // 1024, "KB")
if "-v" in sys.argv:
    for g, n0 in zip([g for g, n in car_parts.GROUPS for _ in range(n)], range(1, NP)): print(g, n0, "triangles", [tris[v * NP + n0] for v in (0, 3, 6)], "bytes at most", max(sizes[1][n0 - 1::NP - 1]))
# always in memory, in cars.bin: for each vehicle its measures and the far model, then the dyno's two and the wheels
pk = Packer(); mr, ch = [], []
for v in range(len(VEHICLES)):
    P = corners(near[v]); ch.append((P.min(0), P.max(0), len(mr), 0, about[v])); e = entries(far_[v], pk); ch.append((P.min(0), P.max(0), len(mr), len(e), about[v])); mr += e
for M in [rig(), drum(), *[M for r in ROUND for M in [wheel(r)] + [rim(k, r) for k in range(8)]], wheel(8), *map(tiny, VEHICLES.values())]: P = corners(M); e = entries(M, pk); ch.append((P.min(0), P.max(0), len(mr), len(e), (0, 0, 0, 0, 0, (0, 0, 0, 0)))); mr += e
sec = [b"".join(struct.pack(">3f3f3f4fHHHH", f, r, t, *a, *b, *lit, m0, mn, rad, tri) for a, b, m0, mn, (f, r, t, rad, tri, lit) in ch), b"".join(struct.pack(">BBHHH", m, t, bn, b0 >> 16, b0 & 65535) for m, t, b0, bn in mr),
       b"".join(struct.pack(">IIHH", v, x, n, c) for v, n, x, c in pk.batches), bytes(pk.verts), pk.idx_bytes()]
head = [0x53523144, len(ch), len(mr), len(pk.batches), len(pk.verts) // 32, len(pk.idx)]; off = (4 * (len(head) + 8) + 15) & ~15; offs = []; body = b""
for s in sec: offs.append(off + len(body)); body += s + bytes(-len(s) % 16)
h = struct.pack(">%dI" % (len(head) + 8), *head, *offs, TABLE, max(sizes[0]), max(sizes[1])); open(ROOT + "/assets/data/cars.bin", "wb").write(h + bytes(-len(h) % 16) + body); print(len(h + body) // 1024, "KB in memory")
# how much room each takes on the road: half its width, from the middle to the nose and to the tail, as sold and with each kit; above that nobody is hit
FIRST = {}; k = 1
for g, n in car_parts.GROUPS: FIRST[g] = k; k += n
rows, fits = [], []
for i, (n, p) in enumerate(VEHICLES.items()):
    kit = lambda t: [bolt[i][FIRST[g] - 1 + k] for g in ("FRONT", "REAR", "SKIRT") for k in range(5 * t, 5 * t + 5)] + (bolt[i][FIRST["FLARE"] - 1:][:5] if t else [])
    def reach(M): P = np.array([v[:3] for m in M for l in m.values() for s in l.patches for v in s[0] if v[1] < 1.1]); return np.array([abs(P[:, 0]).max(), P[:, 2].max(), -P[:, 2].min()])
    tyre = about[i][2] + .204 * (1.25 if about[i][3] > 370 else 1); own = reach([near[i]])
    rows.append("    { " + ", ".join("{ %.2ff, %.2ff, %.2ff, %.2ff }" % (*(np.maximum(own, reach(kit(k - 1))) if k else own), tyre + (.075 if k == 2 else 0)) for k in range(3)) + " },    /* %s */" % n)
    fits.append(sum(1 << j for j, (g, m) in enumerate(car_parts.GROUPS) if any(M for M in bolt[i][FIRST[g] - 1:][:m])))
open(ROOT + "/src/car_sizes.h", "w").write("#include <stdint.h>\n/* made by tools/gen_car.py: half the width, nose and tail of every vehicle in metres and how far out its tyres reach, as sold, with a street kit and with a wide body */\nstatic const float __attribute__((unused)) CAR_SIZE[][3][4] = {\n" + "\n".join(rows) + "\n};\n"
    + "/* which kinds of parts (FIT_...) there are for it */\nstatic const uint32_t __attribute__((unused)) CAR_FITS[] = { " + ", ".join("0x%x" % f for f in fits) + " };\n"
    + "/* the middle of a head lamp and of a tail lamp: x, y, z */\nstatic const float __attribute__((unused)) CAR_LAMPS[][2][3] = {\n" + "\n".join("    { { %.3ff, %.3ff, %.3ff }, { %.3ff, %.3ff, %.3ff } }," % tuple(glows(p)) for p in VEHICLES.values()) + "\n};\n"
    + "/* what opens, in metres: the hinges of the doors (x, y, z), of the hood (y, z) and of the trunk's lid (y, z); 1 for doors that go up, 1 for an engine in the back, and what is at the back: 0 a lid, 1 a window, 2 a load bed */\nstatic const struct { float door[3], hood[2], trunk[2]; uint8_t up, rear_engine, back; } __attribute__((unused)) CAR_OPEN[] = {\n" + "\n".join("    { { %.3ff, %.3ff, %.3ff }, { %.3ff, %.3ff }, { %.3ff, %.3ff }, %d, %d, %d }," % car_parts.hinges(p) for p in VEHICLES.values()) + "\n};\n")
open(ROOT + "/src/car_parts.h", "w").write("#ifndef SR_CAR_PARTS_H\n#define SR_CAR_PARTS_H\n/* made by tools/gen_car.py: the pieces of carbits.bin for each vehicle, its good model and then what the shops bolt on, and the kinds of those */\nenum { PIECE_NEAR, "
    + ", ".join("PIECE_%s = %d" % (g, FIRST[g]) for g, _ in car_parts.GROUPS) + ", PIECES = %d };\nenum { " % NP + ", ".join("FIT_" + g for g, _ in car_parts.GROUPS) + " };\nenum { TAG_MIRROR = %d, TAG_EXHAUST, TAG_WING, TAG_HOOD, TAG_TRUNK, TAG_SIDE, TAG_LEFT, TAG_RIGHT, TAG_HEAD, TAG_TAIL, TAG_UNDER };        /* pieces of the good model that make way for others */\nenum { SHOW_CABIN, SHOW_DOORS, SHOW_FRONT, SHOW_REAR, SHOW_LINER, SHOW_ENGINE, SHOW_STEREO };      /* what is seen when something is open: PIECE_SHOW and on; three stereos */\n#define MAT_STRIPE %d                /* in a piece: paint in the decal's colour */\n#define MAT_GRAPHIC 251               /* and the picture that is its decal (tools/gen_decals.py) */\n#define TAG_HIDDEN %d                /* added to the tag of faces that nobody sees from behind: from where |x| < BEHIND_X + BEHIND_MORE * (BEHIND_Z - z), z < BEHIND_Z and BEHIND_LOW < y < BEHIND_HIGH + .3 * (BEHIND_Z - z) */\n#define BEHIND_X %.2ff\n#define BEHIND_MORE %.2ff\n#define BEHIND_Z %.2ff\n#define BEHIND_LOW %.2ff\n#define BEHIND_HIGH %.2ff\n#endif\n" % (TAG_MIRROR, STRIPE, HIDDEN, *BEHIND))
