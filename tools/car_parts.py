"""What the shops bolt on, for any vehicle of tools/gen_car.py: every part is worked out from the vehicle's own outline, so it fits all of them.
The numbers of the parts are those of src/car_parts.h, which gen_car.py writes. The first style of either kit is the one the game began with."""
import numpy as np
from types import SimpleNamespace as NS
from car_body import Body, UV, plate_top, lamp, lens, lids, shape, track

GROUPS = [("FRONT", 10), ("REAR", 10), ("SKIRT", 10), ("FLARE", 5), ("WING", 9), ("HOOD", 7), ("SCOOP", 1), ("TRUNK", 1), ("ROOF", 6), ("MIRROR", 3), ("HEAD", 4), ("TAIL", 4), ("EXHAUST", 6), ("VISOR", 2), ("DECAL", 13), ("SHOW", 9), ("GRAPHIC", 12), ("FLAREFAR", 5), ("GRAPHICFAR", 6)]
TAGS = MIRROR, EXHAUST, WING, HOOD, TRUNK, SIDE, LEFT, RIGHT, HEAD, TAIL, UNDER = range(1, 12)
STREET, WIDE = .06, .12             # how far the two tiers stick out

LAMP = [(x, y, x + 32, y + 16) for y in range(0, 64, 16) for x in (0, 32)]          # the pictures of lamps.ci4.png: four heads, then four tails


def facts(p):
    zs, at = shape(p, True); q = NS(p=p, zs=zs, at=at, F=p["front"], R=p["rear"], ax=p["axles"], sill=p["sill"], wr=p.get("wheel", .31), trike=p.get("trike"), cabin=p["cabin"])
    q.r = q.wr + .06; q.fw = at(q.F)[1][0]; q.rw = at(q.R)[1][0]; q.tall = q.cabin[3][1] > .97 and q.cabin[2][0] < -1.2; q.bed = p.get("bed")
    q.fy = at(q.F)[3][1]; q.ry = at(q.R)[3][1]; q.rear_engine = p["scoop"][0] < 0
    return q


# ---------------------------------------------------------------- bumpers: a profile led round the nose or the tail
def path(q, front):
    """from the middle out and back to the wheel arch: x, z and which way is out"""
    if front: E, s, end = q.F, 1, q.ax[0] + q.r + .05 if not q.trike else q.F - .5; w0 = q.fw
    else: E, s, end = q.R, -1, q.ax[1] - q.r - .05 if not q.trike else q.R + .10; w0 = q.rw
    out = [(0, E, 0, 1), (w0 * .55, E, 0, 1), (w0 * .93, E, .25, 1), (w0, E, .8, .7)]; c = E - s * .16
    if (c - end) * s > .06: out.append((q.at(c)[1][0], c, .95, .3))
    out.append((q.at(end)[1][0] + .012, end, 1, 0)); return out, s


def bumper(b, q, front, prof, mat="paint", uv=None, g=1, caps=True):
    """prof: (height, how far out) from the bottom up"""
    P, s = path(q, front); at = lambda n, k: (P[n][0] + P[n][2] * prof[k][1], prof[k][0], P[n][1] + s * P[n][3] * prof[k][1])
    for n in range(len(P) - 1):
        for k in range(len(prof) - 1):
            a, c = (n, n + 1) if front else (n + 1, n); b.quad(mat, at(a, k), at(c, k), at(c, k + 1), at(a, k + 1), uv, g=g * 10 + (k if g else 0))
    low = lambda n: (P[n][0] - P[n][2] * .06, prof[0][0] + .055, P[n][1] - s * P[n][3] * .06)           # its underside, up to the body
    for n in range(len(P) - 1): a, c = (n, n + 1) if front else (n + 1, n); b.quad(mat, low(a), low(c), at(c, 0), at(a, 0), uv, g=79)
    if caps:
        x, z = P[-1][0] - .05, P[-1][1]; m = max(range(1, len(prof)), key=lambda k: prof[k][1]); i, o, o1, i1 = (x, prof[0][0], z), at(-1, 0), at(-1, m), (x, prof[-1][0], z); b.quad(mat, *((o, i, i1, o1) if front else (i, o, o1, i1)), uv, g=77)


def out_at(prof, y): return float(np.interp(y, [a for a, _ in prof], [o for _, o in prof]))


def mouth(b, q, front, prof, pts, sym, uv=UV["grille"], rim=.024, proud=.020, mat="paint"):
    """an opening with a rim that stands proud: pts are its corners (x, y) anticlockwise as seen from in front of it, from the lower one nearest x = 0 or, across the middle, from the left"""
    E, s = (q.F, 1) if front else (q.R, -1); w0 = q.fw if front else q.rw
    def z(x, y, more): o = out_at(prof, y); k = float(np.interp(abs(x), [w0 * .93, w0], [1, .7])); return E + s * (o * k + more)
    c = np.mean(pts, 0)
    def grown(v, d): t = np.array(v) - c; return tuple(c + t + np.sign(t) * d)
    ring = lambda d, more: [(x, y, z(x, y, more)) for x, y in (grown(v, d) for v in pts)]
    O, I = ring(rim, -.004), ring(0, proud if rim else .006)
    if not front: O, I = [[v[1], v[0], v[3], v[2]] for v in (O, I)]
    if rim: [b.quad(mat, O[k], O[(k + 1) % 4], I[(k + 1) % 4], I[k], g=30 + k, sym=sym) for k in range(4)]
    b.quad("parts", *I, uv, sym=sym)


def rect(x0, x1, y0, y1, slant=0, taper=0): return [(x0 + taper, y0), (x1 - slant, y0), (x1, y1), (x0, y1)]
def wide(x, y0, y1, taper=0): return [(-x + taper, y0), (x - taper, y0), (x, y1), (-x, y1)]


def old_lower(b, q, d, which):
    """the first two kits: splitter, skirts, diffuser"""
    sill = q.sill
    if which == 0: b.box(-q.fw - d * .6, q.fw + d * .6, sill - .05, sill + .02, q.F - .12, q.F + .05 + d, sym=False)
    if which == 1: b.box(-q.rw * .8, q.rw * .8, sill - .06, sill + .06, q.R - .03 - d, q.R + .1, "parts", False, UV["dark"])
    if which == 2: a, c = skirt_ends(q); w = (q.at(a)[1][0] + q.at(c)[1][0]) / 2; b.box(w - .10, w + .01 + d, sill - .05, sill + .07, c, a)


def skirt_ends(q): return (q.ax[0] - q.r - .06, q.ax[1] + q.r + .06) if not q.trike else (.9, -.6)


def front(q, k):
    b = Body(); d = STREET if k < 5 else WIDE; sill = q.sill
    if k in (0, 5): old_lower(b, q, .05 + .06 * (k > 4), 0); return b
    lo = sill - (.055 if k < 5 else .075); lo = max(lo, .055); hi = lens(q.p, True, True)[0] - .002; h = hi - lo; w = q.fw; Y = lambda t: lo + h * t
    prof = [(lo, d * .85), (Y(.14), d + .012), (Y(.80), d * .85), (hi, .018)]
    if k in (3, 8): prof = [(lo, d + .03), (Y(.22), d + .02), (Y(.80), d * .75), (hi, .018)]          # a jutting jaw
    bumper(b, q, True, prof); M = lambda pts, sym, **kw: mouth(b, q, True, prof, pts, sym, **kw); dark = UV["dark"]
    if k == 1:   M(wide(w * .50, Y(.16), Y(.70), w * .08), False); M(rect(w * .64, w * .88, Y(.20), Y(.58), w * .06), True, uv=dark, rim=0)                                        # APEX
    elif k == 2: M(wide(w * .74, Y(.10), Y(.76), -w * .06), False); [b.box(w * x, w * x + .018, Y(.08), Y(.80), q.F + d, q.F + d + .05, bottom=False) for x in (.27, .52)]           # NOMAD: one wide mouth behind struts
    elif k == 3: M(wide(w * .80, Y(.60), Y(.82)), False, rim=.014, proud=.016); M(wide(w * .56, Y(.22), Y(.48), w * .06), False); M(rect(w * .68, w * .86, Y(.22), Y(.48)), True, uv=UV["amber"], rim=0)       # CLUBMAN
    elif k == 4: M(rect(w * .07, w * .50, Y(.16), Y(.74), w * .10, .0), True); M(rect(w * .62, w * .90, Y(.10), Y(.80), w * .10), True, uv=dark, rim=0)                             # RAZOR: a split mouth
    elif k == 6:                            # TITAN: an intercooler behind a huge mouth, and a splitter
        M(wide(w * .60, Y(.10), Y(.84), w * .05), False); b.quad("parts", (-w * .42, Y(.22), q.F + d + .034), (w * .42, Y(.22), q.F + d + .034), (w * .42, Y(.66), q.F + d + .024), (-w * .42, Y(.66), q.F + d + .024), UV["grey"], sym=False)
        M(rect(w * .70, w * .92, Y(.14), Y(.72)), True, uv=dark, rim=0); bumper(b, q, True, [(lo - .022, d + .075), (lo, d + .075), (lo, -.02)], "parts", dark, g=0)
    elif k == 7:                            # SHOGUN: tall ducts and two fins at each corner
        M(wide(w * .44, Y(.12), Y(.78), w * .04), False); M(rect(w * .55, w * .72, Y(.12), Y(.78)), True, uv=dark, rim=0); M(rect(w * .79, w * .92, Y(.12), Y(.78)), True, uv=dark, rim=0)
        x = q.at(q.F - .16)[1][0] + d * .9; [b.box(x - .05, x + .055, Y(t), Y(t) + .016, q.F - .30, q.F - .04, "parts", True, dark) for t in (.32, .62)]
    elif k == 8:                            # LEVIATHAN: a full-width jaw
        M(wide(w * .88, Y(.24), Y(.56), w * .04), False); M(wide(w * .60, Y(.66), Y(.84)), False, rim=0); bumper(b, q, True, [(lo - .022, d + .10), (lo, d + .10), (lo, -.02)], "parts", dark, g=0)
        [b.box(w * .5, w * .5 + .014, lo, Y(.24), q.F + d + .03, q.F + d + .09, "parts", True, UV["grey"])]
    elif k == 9:                            # HYDRA: fangs
        M(wide(w * .30, Y(.34), Y(.80), -w * .06), False); M([(w * .46, Y(.10)), (w * .82, Y(.10)), (w * .92, Y(.84)), (w * .62, Y(.62))], True, uv=dark, rim=0)
        x = q.at(q.F - .16)[1][0] + d * .9; b.box(x - .05, x + .05, Y(.44), Y(.44) + .016, q.F - .28, q.F - .06, sym=True); bumper(b, q, True, [(lo - .02, d + .05), (lo, d + .05), (lo, -.02)], "parts", dark, g=0)
    return b


def rear(q, k):
    b = Body(); d = STREET if k < 5 else WIDE; sill = q.sill; w = q.rw
    if k in (0, 5): old_lower(b, q, .05 + .06 * (k > 4), 1); return b
    lo = max(sill - (.03 if k < 5 else .05), .06); hi = min(q.ry - max(q.p.get("tails", (.08, .24))[1] + .015, plate_top(q.p, q.rw) + .14), sill + .42); hi = max(hi, sill + .17); h = hi - lo; Y = lambda t: lo + h * t; dark = UV["dark"]
    prof = [(lo, d * .6), (Y(.30), d * .95), (Y(.80), d), (hi, -.015)]; bumper(b, q, False, prof); z = q.R - d
    M = lambda pts, sym, **kw: mouth(b, q, False, prof, pts, sym, **kw)
    def fins(xs, y, deep):
        for x in xs:
            v = ((x + .008, lo - .03, z + .05), (x + .008, lo - .03, z - deep), (x + .008, y, z - deep), (x + .008, y, z + .05)); u = [(a - .016, c, e) for a, c, e in v]; b.quad("parts", *v, dark, sym=x > 0); b.quad("parts", u[1], u[0], u[3], u[2], dark, sym=x > 0); b.quad("parts", u[1], v[1], v[2], u[2], UV["grey"], sym=x > 0)
    if k == 1:   M(wide(w * .62, Y(.02), Y(.36), w * .05), False, uv=dark, rim=.014, proud=.014)
    elif k == 2: M(wide(w * .50, Y(.02), Y(.44), w * .10), False, uv=dark, rim=.014, proud=.014); fins((0, w * .17, w * .34), Y(.34), .03); M(rect(w * .66, w * .90, Y(.34), Y(.70)), True, rim=.014, proud=.016)
    elif k == 3: M(rect(w * .20, w * .58, Y(.02), Y(.42), w * .05), True, uv=dark, rim=.016, proud=.016); M(rect(w * .72, w * .90, Y(.50), Y(.66)), True, uv=UV["amber"], rim=.01, proud=.012)
    elif k == 4: M([(w * .52, Y(.12)), (w * .86, Y(.12)), (w * .92, Y(.78)), (w * .70, Y(.56))], True, uv=dark, rim=0); M(wide(w * .36, Y(.02), Y(.30)), False, uv=dark, rim=.012, proud=.012)
    elif k == 6: M(wide(w * .72, Y(.0), Y(.52), w * .08), False, uv=dark, rim=.016, proud=.016); fins((0, w * .15, w * .30, w * .45), Y(.44), .07)
    elif k == 7: M(rect(w * .62, w * .74, Y(.14), Y(.80)), True, uv=dark, rim=0); M(rect(w * .80, w * .92, Y(.14), Y(.80)), True, uv=dark, rim=0); M(wide(w * .48, Y(.0), Y(.40)), False, uv=dark, rim=.014, proud=.014); fins((w * .12, w * .30), Y(.34), .05)
    elif k == 8: M(wide(w * .88, Y(.30), Y(.62)), False, rim=.014, proud=.016); fins((0, w * .2, w * .4, w * .6), Y(.22), .08); b.box(-w * .72, w * .72, lo - .045, lo - .03, z - .09, z + .1, "parts", False, dark)
    elif k == 9: M([(w * .40, Y(.02)), (w * .84, Y(.02)), (w * .92, Y(.84)), (w * .58, Y(.50))], True, uv=dark, rim=0); fins((0, w * .16), Y(.40), .06)
    return b


def skirt(q, k):
    b = Body(); d = STREET if k < 5 else WIDE; dark = UV["dark"]
    if k in (0, 5): old_lower(b, q, .05 + .06 * (k > 4), 2); return b
    a, c = skirt_ends(q); lo = max(q.sill - (.05 if k < 5 else .07), .05); up = q.sill + (.09 if k < 5 else .12); L = a - c; W = lambda z: q.at(z)[1][0]
    def run(prof, stations=(0, 1), mat="paint", uv=None, scale=None, g=1):
        """prof as for a bumper, from front to back; scale: how much of it there is at each station"""
        scale = scale or [1] * len(stations); Z = [a - L * t for t in stations]; pt = lambda n, j: (W(Z[n]) - .012 + prof[j][1] * scale[n], prof[j][0], Z[n])
        for n in range(len(Z) - 1):
            for j in range(len(prof) - 1): b.quad(mat, pt(n, j), pt(n + 1, j), pt(n + 1, j + 1), pt(n, j + 1), uv, g=g * 10 + j if g else 0)
            u = [(W(Z[m]) - .07, prof[0][0] + .055, Z[m]) for m in (n, n + 1)]; b.quad(mat, u[0], u[1], pt(n + 1, 0), pt(n, 0), uv, g=79)          # its underside
        for n, s in ((0, 1), (len(Z) - 1, -1)):
            m = max(range(1, len(prof)), key=lambda j: prof[j][1]); i, o, o1, i1 = (W(Z[n]) - .05, prof[0][0], Z[n]), pt(n, 0), pt(n, m), (W(Z[n]) - .05, prof[-1][0], Z[n]); b.quad(mat, *((i, o, o1, i1) if s > 0 else (o, i, i1, o1)), uv, g=78)
    def duct(t0, t1, y0, y1, out):          # a dark opening in the side
        z0, z1 = a - L * t0, a - L * t1; b.quad("parts", (W(z0) + out, y0, z0), (W(z1) + out, y0, z1), (W(z1) + out, y1, z1), (W(z0) + out, y1, z0), dark)
    if k == 1:   run([(lo, d), (lo + .03, d + .012), (up, -.004)])
    elif k == 2: run([(lo, d), (up - .03, d * .8), (up, -.004)]); duct(.80, .96, lo + .025, up - .035, d * .92)
    elif k == 3: run([(lo, d * .7), (up, d * .5), (up + .012, -.004)]); run([(lo - .016, d + .03), (lo, d + .03), (lo, 0)], mat="parts", uv=dark, g=0)
    elif k == 4: run([(lo, d), (up + .05, d * .9), (up + .075, -.004)], (0, .60, .78, 1), scale=[.45, .55, 1.1, 1.25]); duct(.80, .97, lo + .03, up + .02, d * 1.14)
    elif k == 6: run([(lo, d), (lo + .05, d + .02), (up, d * .55), (up + .02, -.004)]); run([(lo - .018, d + .06), (lo, d + .06), (lo, 0)], mat="parts", uv=dark, g=0)
    elif k == 7: run([(lo, d), (up, d * .8), (up + .02, -.004)]); [duct(t, t + .10, lo + .035, up - .01, d * .97) for t in (.52, .68, .84)]
    elif k == 8: run([(lo, d + .02), (lo + .045, d + .02), (lo + .06, d * .4), (up, d * .35), (up + .02, -.004)]); [b.box(W(a - L * t) + d * .5, W(a - L * t) + d + .01, lo + .045, up + .02, a - L * t - .012, a - L * t + .012, "parts", True, UV["grey"]) for t in (.2, .5, .8)]
    elif k == 9: run([(lo, d), (up + .10, d * .95), (up + .15, -.004)], (0, .55, .78, 1), scale=[.5, .6, 1.05, 1.15]); duct(.80, .97, lo + .03, up + .07, d * 1.13); run([(lo - .016, d + .035), (lo, d + .035), (lo, 0)], mat="parts", uv=dark, g=0)
    return b


FENDER = [NS(out=.125, side=(1, .97, .50), lift=.022, ahead=.56, behind=.58),                     # round
          NS(out=.135, side=(1, 1.0, .34), lift=.016, ahead=.46, behind=.50, crease=True),       # a flat face under a sharp line
          NS(out=.125, side=(1, .95, .55), lift=.026, ahead=.78, behind=.95),                    # drawn out long, over the doors
          NS(out=.145, side=(1, 1.0, .74), lift=.045, ahead=.54, behind=.56, slots=True),        # square shoulders, slots over the wheels
          NS(out=.130, side=(1, .72, .30), lift=.010, ahead=.60, behind=.70)]                    # low, widest at the edge


def covered(q, z1, z0):
    """whether every style of the wide body lies over the body's sides from z0 to z1: those need not be drawn then"""
    if q.trike: return False
    return all(any(skin[-1][0][0][2] - .001 < z0 and z1 < skin[0][0][0][2] + .001 for skin in fenders(q, k)) for k in range(len(FENDER)))


def fenders(q, k):
    """The skin of the wide body, a fender for each axle: ribs from front to back, each four corners from the edge of the arch to the shoulder, (where, which way it faces).
    It has a rib wherever the body has one and the same rows, pushed outwards and back to nothing at its ends and along the shoulder: so it lies over the body everywhere and there is no edge to be seen"""
    f = FENDER[k]; zs = q.zs; S = [np.array(q.at(z), float) for z in zs]; N = [np.zeros((5, 3)) for _ in zs]; h = .41 * q.r / .37
    for i in range(len(zs) - 1):            # which way the body itself faces at its corners, as its own smooth shading has it
        for j in range(4):
            a, b, c, d = S[i][j], S[i + 1][j], S[i + 1][j + 1], S[i][j + 1]; m = np.cross(c - a, d - b); N[i][j] += m; N[i + 1][j] += m; N[i + 1][j + 1] += m; N[i][j + 1] += m
    def rib(z): i = min(max(next((i for i, v in enumerate(zs) if v <= z + 1e-6), len(zs) - 1), 1), len(zs) - 1); t = (zs[i - 1] - z) / (zs[i - 1] - zs[i]); return S[i - 1] + (S[i] - S[i - 1]) * t, N[i - 1] + (N[i] - N[i - 1]) * t
    out = []
    for a in q.ax:
        fore, aft = min(a + h + f.ahead, q.F - .16), max(a - h - f.behind, q.R + .14); other = q.ax[1] if a == q.ax[0] else q.ax[0]; mid = (a + other) / 2
        if a > other: aft = max(aft, mid)
        else: fore = min(fore, mid)
        def width(z): t = (z - a - h) / (fore - a - h) if z > a + h else (a - h - z) / (a - h - aft) if z < a - h else 0; t = min(1, max(0, t)); return (1 - t) ** 2 * (1 + 2 * t)
        Z = [z for z in zs if aft - .001 < z < fore + .001]
        for z in [fore, aft, a, *[e + (g - e) * t for e, g in ((a + h, fore), (a - h, aft)) for t in (.30, .64)], *[z for i in intakes(q) for z in i[2:4]]]:
            if all(abs(z - o) > (.07 if z not in (fore, aft) else .001) for o in Z): Z.append(z)
        Z.sort(reverse=True); w = max(q.at(z)[1][0] for z in (a, a - q.r, a + q.r)) + f.out; ribs = []
        for z in Z:
            s, m = rib(z); s = s[:4].copy(); g = width(z)
            if abs(z - a) < q.r * .97: s[0][1] = q.wr + np.sqrt(q.r ** 2 - (z - a) ** 2); s[1][1] = max(s[1][1], s[0][1] + .03)
            for j in range(3): s[j] += (max(0, w - s[1][0]) * f.side[j] * g + (s[1][0] - s[0][0]) * (j == 0) * g, f.lift * g * (0, .3, 1)[j], 0)
            ribs.append([s, m[:4].copy()])
        F = [[[np.zeros(3) for _ in range(4)] for _ in Z] for _ in range(2)]            # the second: above a crease
        for i in range(len(Z) - 1):
            for j in range(3):
                A, B, C, D = ribs[i][0][j], ribs[i + 1][0][j], ribs[i + 1][0][j + 1], ribs[i][0][j + 1]; m = np.cross(C - A, D - B); part = int(j > 0 and hasattr(f, "crease"))
                for x, y in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)): F[part][x][y] = F[part][x][y] + m
        unit = lambda v: v / max(1e-9, np.linalg.norm(v)); L = len(Z) - 1
        for part in F:                      # reflections that run on smoothly from rib to rib
            for j in range(3):
                row = [unit(ribs[i][1][j]) if i in (0, L) else unit(part[i][j]) for i in range(L + 1)]
                for _ in range(4): row = [row[0], *[unit(row[i - 1] + 2 * row[i] + row[i + 1]) for i in range(1, L)], row[L]]
                for i in range(L + 1): part[i][j] = row[i]
        out.append([(ribs[i][0], [[unit(ribs[i][1][j] if i in (0, L) or j == 3 else F[p][i][j]) for j in range(4)] for p in range(2)]) for i in range(L + 1)])
    return out


def intakes(q):
    """the openings some have in their sides: heights and lengths"""
    return [(*v[5:9], v[4]) for v in q.p.get("add", ()) if v[0] == "dark" and v[2] and v[8] < 0 and v[4] > q.at(v[7])[1][0] - .08 and v[6] < q.at(v[7])[2][1] and v[8] - v[7] < .6]


def patch(b, skin, z0, z1, u0, u1, off, uv, height=False, least=0):
    """something dark let into the skin, from z0 forward to z1 and from row to row, or from height to height"""
    Z = [s[0][2] for s, _ in skin]; Z = sorted({z0, z1, *[z for z in Z if z0 < z < z1]}, reverse=True)
    def at(z, which):
        i = min(max(next((i for i, (s, _) in enumerate(skin) if s[0][2] <= z), len(skin) - 1), 1), len(skin) - 1); (s, n), (t, m) = skin[i - 1], skin[i]; f = (s[0][2] - z) / (s[0][2] - t[0][2]); S = s + (t - s) * f
        if height: u, v = [float(np.interp(v, S[:3, 1], (0, 1, 2))) for v in (u0, u1)]; u = (u, min(v, max(u, 1)), v)[which]          # bent where the skin is
        else: u = (u0, u0, u1)[which]
        j = min(2, int(u)); v = u - j; o = n[0][j] * (1 - f) + m[0][j] * f; o = S[j] * (1 - v) + S[j + 1] * v + o / np.linalg.norm(o) * off; return max(o[0], least), o[1], o[2]
    for a, c in zip(Z, Z[1:]):
        for lo in ((0, 1) if height else (1,)): b.quad("parts", at(a, lo), at(c, lo), at(c, lo + 1), at(a, lo + 1), uv)


def band(b, q, k, skin, rows, off=0, mat="paint", uv=None):
    """that skin, or a sheet just over it: strips from lo to hi, both counted in rows and given for each z"""
    z1, z0 = door(q.p, q.zs); crease = hasattr(FENDER[k], "crease")
    for (s, n), (t, m) in zip(skin, skin[1:]):          # rib by rib and upwards: the strips run on and share their corners
        z = (s[0][2] + t[0][2]) / 2; b.sides = (LEFT, RIGHT) if z0 < z < z1 else None         # what lies on a door goes with it
        for lo, hi in rows:
            part = int(crease and lo(z) >= 1); g = 1 + part
            def at(s, n, u): j = min(2, int(u)); u -= j; v = n[part][j] * (1 - u) + n[part][j + 1] * u; v = v / np.linalg.norm(v); p = tuple(s[j] * (1 - u) + s[j + 1] * u + v * off); b.fixed[(p, g)] = v; return p
            P = at(s, n, lo(s[0][2])), at(t, m, lo(t[0][2])), at(t, m, hi(t[0][2])), at(s, n, hi(s[0][2])); b.quad(mat, *P, uv and tuple(uv(p) for p in P), g=g)
    b.sides = None


def flare(q, k):
    """the wide body: fenders that swell out of the car's own sides, for wheels that stand further out"""
    b = Body()
    if q.trike: return b
    for a, skin in zip(q.ax, fenders(q, k)):
        band(b, q, k, skin, [(lambda z, j=j: j, lambda z, j=j: j + 1) for j in range(3)])
        inner = lambda p: (p[0] - .16, p[1], p[2])          # the edge turns in around the wheel and under the ends
        E = [tuple(s[0]) for s, _ in skin if abs(s[0][2] - a) < .415 * q.r / .37 or s[0][0] > q.at(s[0][2])[0][0] + .035]
        for u, v in zip(E, E[1:]): b.quad("paint", v, u, inner(u), inner(v), g=3)
        for y0, y1, z0, z1, x in intakes(q):
            if skin[-1][0][0][2] < z1 and z0 < skin[0][0][0][2]: patch(b, skin, max(z0, skin[-1][0][0][2]), min(z1, skin[0][0][0][2]), y0, y1, .028, UV["dark"], True, x + .006)          # over the box that is there
        if hasattr(FENDER[k], "slots"): [patch(b, skin, a + z - .03, a + z + .03, 1.35, 1.95, .010, UV["dark"]) for z in (-.13, 0, .13)]
    return b


def far(q):
    """the same vehicle as its far model has it, with fewer ribs"""
    f = NS(**vars(q)); f.near = q; f.zs, f.at = shape(q.p, False); return f


def coarse(q, k):
    """those fenders with six ribs each, for a car some way off"""
    h = .41 * q.r / .37; out = []
    for a, skin in zip(q.ax, fenders(q, k)):
        keep = {0, len(skin) - 1} | {min(range(len(skin)), key=lambda i: abs(skin[i][0][0][2] - z)) for z in (a + h, a + h * .62, a, a - h * .62, a - h)}; out.append([skin[i] for i in sorted(keep)])
    return out


def flare_far(q, k):
    b = Body()
    if q.trike: return b
    for skin in coarse(q, k): band(b, q, k, skin, [(lambda z, j=j: j, lambda z, j=j: j + 1) for j in range(3)])
    b.sides = None; return b


def stripes(q, k, which):
    """the decals along the sides, on that skin"""
    b = Body(); t = lambda z: min(1, max(0, (q.ax[0] + .55 - z) / (q.ax[0] - q.ax[1] + 1.45)))
    if q.trike: return b
    for skin in fenders(q, k): band(b, q, k, skin, [(lambda z: 0, lambda z: 1) if which else (lambda z: 1.30 + .18 * t(z), lambda z: 1.42 + .50 * t(z))], .012)
    return b


# ---------------------------------------------------------------- wings
def wing(q, k):
    b = Body(); w2, y2, z2 = q.cabin[2][2], q.cabin[2][1], q.cabin[2][0]; rw = q.rw; ys = q.at(q.R + .14)[4][1]; R = q.R; dark = UV["dark"]; grey = UV["grey"]; tall = q.tall
    if q.bed: ys = max(ys, q.bed[3] + .10)
    def blade(x, y, z0, z1, thick=.035, rise=.0, mat="paint", uv=None):      # nose at z1; the tail end stands higher
        P = lambda s, z, up: (s * x, y + up + (rise if z == z0 else 0), z); T = thick
        for v in ((P(-1, z1, 0), P(1, z1, 0), P(1, z1, T * .6), P(-1, z1, T * .6)), (P(1, z0, 0), P(-1, z0, 0), P(-1, z0, T), P(1, z0, T)), (P(-1, z1, T * .6), P(1, z1, T * .6), P(1, z0, T), P(-1, z0, T)), (P(-1, z0, 0), P(1, z0, 0), P(1, z1, 0), P(-1, z1, 0))): b.quad(mat, *v, uv, g=60, sym=False)
        b.quad(mat, P(1, z1, 0), P(1, z0, 0), P(1, z0, T), P(1, z1, T * .6), uv, g=61)
    plate_ = lambda x, y0, y1, z0, z1, mat="paint": b.box(x - .012, x + .012, y0, y1, z0, z1, mat, True, None if mat == "paint" else dark)
    def legs(x, y0, y1, z0, z1, lean=0, mat="parts"):
        P = lambda e, y, z, l: (x + e, y, z + l)
        for e, s in ((.016, 1), (-.016, -1)): v = (P(e, y0, z1, 0), P(e, y0, z0, 0), P(e, y1, z0, lean), P(e, y1, z1, lean)); b.quad(mat, *(v if s > 0 else (v[1], v[0], v[3], v[2])), dark if mat == "parts" else None, g=62)
        b.quad(mat, P(-.016, y0, z1, 0), P(.016, y0, z1, 0), P(.016, y1, z1, lean), P(-.016, y1, z1, lean), dark if mat == "parts" else None, g=63); b.quad(mat, P(.016, y0, z0, 0), P(-.016, y0, z0, 0), P(-.016, y1, z0, lean), P(.016, y1, z0, lean), dark if mat == "parts" else None, g=63)
    # 0 and 1 are the lip and the wing the game began with
    if tall:                                # wagons and the like carry them on the roof
        x, y, z = w2, y2, z2
        if k == 0: b.box(-x, x, y - .02, y + .045, z - .24, z + .05, sym=False)
        elif k == 1: b.box(-x - .08, x + .08, y + .15, y + .19, z - .30, z + .02, sym=False); b.box(x - .16, x - .12, y - .03, y + .15, z - .16, z - .02)
        elif k == 2: blade(x, y - .03, z - .34, z + .10, .05, .05)
        elif k == 3: blade(x, y + .06, z - .30, z - .02, .03, .03); legs(x * .7, y - .03, y + .07, z - .16, z - .06)
        elif k == 4: blade(x + .04, y + .02, z - .52, z + .02, .03, .10); plate_(x + .05, y - .04, y + .18, z - .54, z + .02)
        elif k == 5: blade(x + .06, y + .12, z - .30, z, .03, .03); blade(x + .06, y + .26, z - .36, z - .12, .03, .05); plate_(x + .06, y + .06, y + .36, z - .38, z + .02); legs(x * .6, y - .03, y + .13, z - .20, z - .06)
        elif k == 6: blade(x + .10, y + .30, z - .36, z - .02, .035, .04, "parts", dark); plate_(x + .10, y + .20, y + .42, z - .40, z + .02); legs(x * .5, y - .03, y + .31, z - .10, z + .02, -.10)
        elif k == 7: blade(x * .98, y - .02, z - .20, z + .16, .06, .02, "parts", dark)
        elif k == 8: [b.box(o - .012, o + .012, y - .02, y + .12, z - .22, z + .02, sym=o > 0) for o in (0, x * .35, x * .7)]; blade(x, y - .02, z - .10, z + .02, .02, .01)
        return b
    x, y, z = rw, ys, R
    if k == 0: b.box(-x * .86, x * .86, y - .02, y + .075, z + .01, z + .15, sym=False)
    elif k == 1:
        o = x + .03; b.box(-o, o, y + .27, y + .31, z - .04, z + .24, sym=False); b.box(o - .02, o + .02, y + .19, y + .38, z - .06, z + .26); b.box(o * .52, o * .52 + .04, y - .04, y + .27, z + .05, z + .18)
    elif k == 2: blade(x * .92, y - .03, z - .03, z + .30, .045, .095)                                     # DUCKTAIL
    elif k == 3: blade(x * .90, y + .15, z - .02, z + .20, .03, .03); [legs(x * f, y - .04, y + .16, z + .05, z + .15) for f in (.72,)]; blade(x * .24, y + .185, z + .0, z + .05, .02, 0, "parts", UV["amber"])       # STREET
    elif k == 4: blade(x * .84, y + .10, z - .28, z + .22, .03, .10); plate_(x * .85, y + .02, y + .24, z - .30, z + .22); [legs(x * f, y - .04, y + .13, z + .06, z + .2) for f in (.5,)]                       # DRAG
    elif k == 5: o = x + .02; blade(o, y + .20, z - .02, z + .22, .03, .03); blade(o, y + .36, z - .10, z + .10, .03, .05); plate_(o, y + .12, y + .46, z - .12, z + .24); legs(o * .5, y - .04, y + .21, z + .06, z + .18)       # DOUBLE DECK
    elif k == 6: o = x + .06; blade(o, y + .40, z - .12, z + .20, .035, .04, "parts", dark); plate_(o, y + .26, y + .52, z - .16, z + .24); legs(o * .46, y - .04, y + .41, z + .14, z + .27, -.12)                    # GT PRO
    elif k == 7:                            # on the edge of the roof
        blade(w2 * .98, y2 - .02, z2 - .26, z2 + .10, .04, .02)
    elif k == 8:                            # SHARK FINS
        blade(x * .9, y - .02, z, z + .14, .02, .02); [b.box(o - .012, o + .012, y - .02, y + .16, z - .02, z + .30, sym=o > 0) for o in (0, x * .32, x * .64)]
    return b


# ---------------------------------------------------------------- sheets over the body: hood, trunk
def surface(q, z, f):
    """a point on top of the body, f of the way out to its shoulder"""
    s = q.at(z); return s[4][0] + (s[3][0] - s[4][0]) * f, s[4][1] + (s[3][1] - s[4][1]) * f


def sheet(b, q, span, F, height=lambda f, v: 0):
    """takes the place of the body's own faces there. The racing stripes are strips of it, which the game paints in their colour or in the car's"""
    z1, z0 = span; Z = [z for z in q.zs if z0 - .001 < z < z1 + .001]; V = lambda z: (z1 - z) / (z1 - z0); W = q.at((z1 + z0) / 2)[3][0]; S = (.07 / W, min(.25, q.cabin[1][2] * .5) / W)
    if height(.0, .5) + height(.5, .5) > 0: Z = sorted(set(Z) | {z1 + (z0 - z1) * t for t in (.25, .5, .75) if min(abs(z1 + (z0 - z1) * t - o) for o in Z) > .08}, reverse=True)
    F = sorted({f for f in F if min(abs(f - s) for s in S) > .015} | set(S))
    def pt(z, f): x, y = surface(q, z, f); return (x, y + height(f, V(z)), z)
    for a, c in zip(Z, Z[1:]):
        for f, n in zip(F, F[1:]): b.quad("stripe" if S[0] - .001 < (f + n) / 2 < S[1] else "paint", pt(a, n), pt(c, n), pt(c, f), pt(a, f), g=1)
    def on(z, f):                           # a point on the sheet as it is drawn, flat between its corners
        i = min(max(1, sum(o > z + 1e-6 for o in Z)), len(Z) - 1); j = min(max(1, sum(o < f - 1e-6 for o in F)), len(F) - 1); t = (Z[i - 1] - z) / (Z[i - 1] - Z[i]); u = (f - F[j - 1]) / (F[j] - F[j - 1])
        A, B, C, D = [np.array(pt(Z[m], F[n])) for m in (i - 1, i) for n in (j - 1, j)]; return tuple((A * (1 - u) + B * u) * (1 - t) + (C * (1 - u) + D * u) * t)
    return pt, on, Z, F


def hood_sheet(b, q, k):
    L = lids(q.p)[0]; z1, z0 = L; S = lambda v, a, c: float(np.clip((v - a) / (c - a), 0, 1)); bump = lambda v: np.sin(np.pi * np.clip(v, 0, 1)) ** .6 if 0 < v < 1 else 0; n = 1 if z1 - z0 > .7 else .6
    H = [lambda f, v: 0, lambda f, v: 0,
         lambda f, v: n * .065 * S(v, .25, .95) * (f < .45),                                        # COWL
         lambda f, v: n * .050 * bump(v * 1.02) * (1 if f < .28 else 0),                                              # BULGE
         lambda f, v: n * .030 * bump(v * 1.02) * (1 if .2 < f < .62 else 0),                                         # RAM AIR
         lambda f, v: n * .038 * S(v, .50, .72) * (1 - S(v, .74, .98)) * (f < .55),                                    # EXTRACTOR
         lambda f, v: 0][k]
    F = [(0, 1), (0, 1), (0, .40, .50, 1), (0, .22, .42, 1), (0, .14, .30, .55, 1), (0, .48, .60, 1), (0, 1)][k]
    return sheet(b, q, L, F, H)


def hood(q, k):
    b = Body(); L = lids(q.p)[0]
    if not L: return b
    z1, z0 = L; grille = UV["grille"]; dark = UV["dark"]; n = 1 if z1 - z0 > .7 else .6; pt, on, Zs, Fs = hood_sheet(b, q, k); at = lambda v: z1 + (z0 - z1) * v
    def slot(f0, f1, v0, v1, uv=dark, up=.014):    # lies on the sheet, bent wherever that is
        o = lambda z, f: (lambda p: (p[0], p[1] + up, p[2]))(on(z, f)); za, zb = at(v0), at(v1); Z = [za, *[z for z in Zs if zb + .01 < z < za - .01], zb]; F = [f0, *[f for f in Fs if f0 + .015 < f < f1 - .015], f1]
        U = lambda f: uv[0] + (uv[2] - uv[0]) * (f - f0) / (f1 - f0); V = lambda z: uv[3] + (uv[1] - uv[3]) * (za - z) / (za - zb)
        for a, c in zip(Z, Z[1:]):
            for f, n in zip(F, F[1:]): b.quad("parts", o(a, f), o(a, n), o(c, n), o(c, f), uv if uv == dark else (U(f), V(c), U(n), V(a)), g=0)
    if k == 1: [slot(.34, .74, v, v + .055) for v in (.42, .54, .66)]
    if k == 2:                              # its open end, towards the windscreen
        a, c, z = pt(z0, 0), pt(z0, .40), z0 - .004; y = surface(q, z0, 0)[1]; b.quad("parts", (c[0], y - .01, z), (0, y - .01, z), (0, a[1], z), (c[0], c[1], z), dark)
    if k == 3: slot(.55, .85, .60, .66); slot(.55, .85, .72, .78)
    if k == 4:                              # two nostrils at the front of the ridges
        for v0, v1 in ((.10, .20),): slot(.24, .60, v0, v1, dark)
        slot(.30, .56, .70, .76)
    if k == 5: slot(.06, .46, .40, .52, grille); slot(.62, .86, .55, .62); slot(.62, .86, .68, .75)
    if k == 6:                              # SHAKER: a box of its own through the lid
        w = min(.30, surface(q, at(.5), 1)[0] * .45); za, zb = at(.22), at(.80); y0 = min(surface(q, za, .4)[1], surface(q, zb, .4)[1]) - .01; y = max(surface(q, za, 0)[1], surface(q, zb, 0)[1]); t = y + .115 * n; u = y + .085 * n; f = w * .86
        b.quad("parts", (-w, y0, za), (w, y0, za), (f, t, za - .05), (-f, t, za - .05), dark, sym=False); b.quad("paint", (-f, t, za - .05), (f, t, za - .05), (f, u, zb), (-f, u, zb), g=5, sym=False)
        b.quad("paint", (w, y0, za), (w, y0, zb - .05), (f, u, zb), (f, t, za - .05), g=6); b.quad("paint", (w, y0, zb - .05), (-w, y0, zb - .05), (-f, u, zb), (f, u, zb), g=7, sym=False)
    return b


def trunk(q):
    """a skin for the rear lid; a cover over a load bed; the tailgate where there is no lid"""
    b = Body()
    if q.bed:
        z0, z1, w, y = q.bed; b.box(-w - .06, w + .06, y + .085, y + .125, z1 - .06, z0 - .01, sym=False, bottom=False); return b
    L = lids(q.p)[1]
    if L: sheet(b, q, L, (0, 1)); return b
    x = q.rw * min(q.p.get("tailx", .42), .75) * .97; lo, hi = q.sill + .16, q.ry - .02; z = q.R - .007; b.quad("paint", (x, lo, z), (-x, lo, z), (-x, hi, z), (x, hi, z), sym=False); return b


def scoop(q):
    p = q.p; at = q.at; (z0, y0, w0), (z1, y1, w1), (z2, y2, _), (z3, y3, _) = q.cabin; h = Body(); a, c = p["scoop"]; y = max(at(a)[4][1], at(c)[4][1]) if c < q.F and a > z0 else y1; W = min(.27, w0 * .5)
    def base(z):                            # where the scoop meets the body, or the cabin
        d = at(max(z, q.R)); return min(y, max(d[4][1] + (d[3][1] - d[4][1]) * W / d[3][0], float(np.interp(-z, [-z0, -z1, -z2, -z3], [y0, y1, y2, y3])) if z3 < z < z0 else 0)) - .03
    ya, yc = base(a), base(c - .16); f = W * .92; t0, t1 = y + .07, y + .085
    h.quad("parts", (-W, ya, a), (W, ya, a), (f, t0, a - .03), (-f, t0, a - .03), UV["dark"], sym=False); h.quad("paint", (-f, t0, a - .03), (f, t0, a - .03), (f, t1, c), (-f, t1, c), g=1, sym=False)
    h.quad("paint", (-f, t1, c), (f, t1, c), (W, yc, c - .16), (-W, yc, c - .16), g=2, sym=False); h.quad("paint", (W, ya, a), (W, yc, c - .16), (f, t1, c), (f, t0, a - .03), g=3); return h


def roof(q, k):
    """three scoops, a sunroof, a big one, an open one"""
    b = Body(); (z1, y1, w1), (z2, y2, w2) = q.cabin[1:3]; L = z1 - z2; dark = UV["dark"]
    w = lambda z: w1 + (w2 - w1) * (z1 - z) / L; y = lambda x, z: y1 + (y2 - y1) * (z1 - z) / L + .025 * (1 - abs(x) / w(z))
    if k < 3:
        def horn(c, half, high, za, zb):
            lo = lambda x, z: y(x, z) - .012; s = c > 0; f = .84
            for x0, x1 in ((c - half, c + half),):
                m0, m1 = c - half * f, c + half * f; t = max(y(x0, za), y(x1, za)) + high; e = max(y(x0, zb), y(x1, zb)) + .012
                b.quad("parts", (x0, lo(x0, za), za), (x1, lo(x1, za), za), (m1, t, za - .04), (m0, t, za - .04), dark, sym=s); b.quad("paint", (m0, t, za - .04), (m1, t, za - .04), (m1, e, zb), (m0, e, zb), g=1, sym=s)
                b.quad("paint", (x1, lo(x1, za), za), (x1, lo(x1, zb), zb), (m1, e, zb), (m1, t, za - .04), g=2, sym=s); b.quad("paint", (x0, lo(x0, zb), zb), (x0, lo(x0, za), za), (m0, t, za - .04), (m0, e, zb), g=3, sym=s)
        za = z1 - .06; zb = max(z2 + .03, za - .62); [lambda: horn(0, min(.26, w1 * .5), .11, za, zb), lambda: horn(0, min(.34, w1 * .62), .055, za, max(z2 + .03, za - .45)), lambda: horn(w1 * .44, w1 * .24, .08, za, zb)][k](); return b
    za, zb, f = [(z1 - L * .16, z1 - L * .58, .66), (z1 - L * .08, z2 + L * .08, .80), (z1 - L * .16, z1 - L * .62, .68)][k - 3]
    def lay(za, zb, f, e, mat, uv=None): P = lambda s, z: (s * w(z) * f, y(w(z) * f, z) + e, z); M = lambda z: (0, y(0, z) + e, z); b.quad(mat, M(za), P(1, za), P(1, zb), M(zb), uv, g=0)
    lay(za + .02, zb - .02, f + .035, .006, "parts", dark)
    if k < 5: lay(za, zb, f, .010, "window")
    else:                                   # slid back over the roof, with a small deflector in front
        lay(zb + .03, max(zb - .34, z2 + .02), f, .022, "window"); x = w1 * f; Y = y(x, za); b.quad("parts", (-x, Y, za + .05), (x, Y, za + .05), (x, Y + .055, za), (-x, Y + .055, za), UV["grey"], sym=False)
    return b


def mirror(q, k):
    b = Body(); b.sides = LEFT, RIGHT; z0, y0, w0 = q.cabin[0]; z = z0 - .34; x = w0; y = y0 + .02; big = 1.45 if q.wr > .37 else 1
    if k == 0: b.box(x, x + .10, y + .03, y + .055, z - .02, z + .04); b.box(x + .08, x + .08 + .19 * big, y + .02, y + .02 + .115 * big, z - .05, z + .06)                          # SPORT
    elif k == 1: b.box(x, x + .15, y + .055, y + .070, z, z + .025, "parts", True, UV["dark"]); b.box(x + .13, x + .13 + .13 * big, y + .04, y + .04 + .09 * big, z - .03, z + .05)               # RACING
    else: b.box(x, x + .17, y + .055, y + .073, z - .01, z + .05); b.box(x + .15, x + .19, y + .045, y + .085, z - .05, z + .07, "parts", True, UV["dark"])                                  # CAMERA
    return b


def head(q, k): b = Body(); lamp(b, q.p, True, "lamps", LAMP[k], True); return b


def tail(q, k): b = Body(); lamp(b, q.p, False, "lamps", LAMP[4 + k]); return b


def exhaust(q, k):
    """0: plain ones that reach out from behind a bumper"""
    b = Body(); y = q.sill + .055; w = q.rw
    def pipe(x, y, r, z0, z1, n=6, side=False):
        t = np.linspace(0, 2 * np.pi, n + 1); s = x > 0
        for u, v in zip(t, t[1:]):
            P = lambda a, R, z: (x + np.cos(a) * R, y + np.sin(a) * R, z) if not side else (z, y + np.sin(a) * R, x + np.cos(a) * R)
            if not side: b.quad("parts", P(v, r, z1), P(u, r, z1), P(u, r, z0), P(v, r, z0), UV["grey"], sym=s)
            else: b.quad("parts", P(u, r, z1), P(v, r, z1), P(v, r, z0), P(u, r, z0), UV["grey"])
        R = r * .78
        for a in range(0, n, 2):            # the dark inside
            u, v, m = t[a], t[a + 1], t[(a + 2)]; C = (x, y, z0 - .002) if not side else (z1 + .002, y, x); P = lambda a, R: (x + np.cos(a) * R, y + np.sin(a) * R, z0 - .002) if not side else (z1 + .002, y + np.sin(a) * R, x + np.cos(a) * R)
            o = [C, P(m, r), P(v, r), P(u, r)]; b.quad("parts", *(o if not side else (o[0], o[1], o[2], o[3])), UV["dark"], sym=s if not side else True)
    z0, z1 = q.R - .15, q.R + .10; f = 1.3 if q.wr > .37 else 1
    if k == 0: pipe(w * .52, y, .034 * f, z0 + .02, z1)
    elif k == 1: pipe(w * .56, y + .015, .068 * f, z0 - .05, z1, 8)
    elif k == 2: pipe(w * .46, y, .042 * f, z0, z1); pipe(w * .46 + .10 * f, y, .042 * f, z0, z1)
    elif k == 3: [pipe(w * .40 + .095 * f * i, y, .036 * f, z0, z1) for i in range(3)]
    elif k == 4: pipe(.055 * f, y + .02, .048 * f, z0 - .02, z1)
    elif k == 5:                            # out at the side, before the rear wheel
        a, c = skirt_ends(q); z = c + .16; x = q.at(z)[1][0]
        for o in (0, .13 * f): pipe(z + o, max(q.sill + .01, .10), .042 * f, x - .10, x + .15, 6, True)
    return b


def visor(q, k):
    b = Body(); A, B, C, D = [(w, y, z) for z, y, w in q.cabin]; uv = UV["dark" if k == 0 else "grey"]; lerp = lambda a, c, t: np.array(a) + (np.array(c) - np.array(a)) * t; o = np.array((.03, 0, 0))
    f, r = lerp(B, C, .03), lerp(B, C, .97); fd, rd = lerp(f, A, .16) + o, lerp(r, D, .16) + o; md, m = (fd + rd) / 2, (f + r) / 2
    fd[2] = f[2] + .02; b.quad("parts", fd, md, m + o * .1, f + o * .1, uv); b.quad("parts", md, rd, r + o * .1, m + o * .1, uv); return b


def decals(q):
    """thin sheets just over the paint"""
    zs, at, p = q.zs, q.at, q.p; (z0, y0, w0), (z1, y1, w1), (z2, y2, w2), (z3, y3, w3) = q.cabin; ax = q.ax
    e = .012; d1, d2, d3 = Body(), Body(), Body()
    def top(z, x): s = at(z); return (x, s[4][1] + (s[3][1] - s[4][1]) * x / s[3][0] + e, z)
    x0, x1 = .07, min(.25, w1 * .5)
    for a, c in zip(zs, zs[1:]):
        if a <= z0 + .3 and c >= z3 - .3 and not (a <= z3 + .01): a_, c_ = max(a, z0), max(c, z0)
        else: a_, c_ = a, c
        if a_ - c_ < .02 or (a_ <= z0 and c_ >= z3): continue
        if "bed" in p and c_ < p["bed"][0]: continue
        if c_ < z0 < a_: c_ = z0
        if a_ > z3 > c_: a_ = z3
        m = (a_ + c_) / 2; hood, lid = lids(p); d1.tag = HOOD if hood and hood[1] < m < hood[0] else TRUNK if lid and lid[1] < m < lid[0] else 0; d1.quad("paint", top(a_, x0), top(a_, x1), top(c_, x1), top(c_, x0))
    d1.tag = 0; rf = lambda q_, x: (x, q_[1] + .025 * (1 - x / q_[0]) + e, q_[2]); B, C = (w1, y1, z1), (w2, y2, z2); d1.quad("paint", rf(B, x0), rf(B, x1), rf(C, x1), rf(C, x0))
    n = [z for z in zs if ax[1] - .9 < z < ax[0] + .55]; tq = lambda z: (ax[0] + .55 - z) / (ax[0] - ax[1] + 1.45)
    side = lambda z, k: (lambda s, u: (s[1][0] + (s[2][0] - s[1][0]) * u + e, s[1][1] + (s[2][1] - s[1][1]) * u, z))(at(z), k)
    z1_, z0_ = door(p, zs)
    def swings(b, a, c): b.sides = (LEFT, RIGHT) if z0_ < (a + c) / 2 < z1_ else None          # what lies on a door goes with it
    for a, c in zip(n, n[1:]): swings(d2, a, c); d2.quad("paint", side(a, .30 + .18 * tq(a)), side(c, .30 + .18 * tq(c)), side(c, .42 + .50 * tq(c)), side(a, .42 + .50 * tq(a)))
    for a, c in zip(zs, zs[1:]):
        s, t = at(a), at(c); o = lambda q_: (q_[0] + e, q_[1], q_[2]); swings(d3, a, c); d3.quad("paint", o(s[0]), o(t[0]), o(t[1]), o(s[1]))
    return [d1, d2, d3, *[stripes(q, k, w) for k in range(5) for w in (0, 1)]]            # and the two on the sides for each wide body


def graphic(q, k, few=False):
    """where the pictures of tools/gen_decals.py go: 0 the body as sold, 1 to 5 the fenders of the wide bodies, 6 to 11 the hoods. All are laid on straight from the side or from above, so
    that a picture runs on from one of them to the next. few: all in one piece for the far model, as sold or with the fenders of wide body k"""
    b = Body(); e = .008; ribs = [q.at(z) for z in q.zs]; lo, hi = min(s[0][1] for s in ribs), max(s[2][1] for s in ribs); inside = lambda t: .6 + 30.8 * float(np.clip(t, 0, 1))
    aside = lambda p: (.5 + 127 * float(np.clip((q.F - p[2]) / (q.F - q.R), 0, 1)), inside((hi - p[1]) / (hi - lo)))
    def lay(P, uv, **kw): b.quad("graphic", *P, tuple(uv(p) for p in P), **kw)
    hood, lid = lids(q.p); z0 = q.cabin[0][0]; W = max([s[3][0] for s, z in zip(ribs, q.zs) if z >= z0 - .001] or [1]); ahead = lambda p: (.6 + 62.8 * float(np.clip((q.F - p[2]) / (q.F - z0), 0, 1)), 32 + inside(p[0] / W))
    if 1 <= k <= 5 and not (few and q.trike):
        if q.trike: return b
        for skin in coarse(q.near, k - 1) if few else fenders(q, k - 1): band(b, q, k - 1, skin, [(lambda z, j=j: j, lambda z, j=j: j + 1) for j in (0, 1)], e, "graphic", aside)
        if not few: return b
    if k > 5:
        if not hood or q.F - z0 < .3: return b
        s = Body(); pt, on, Z, F = hood_sheet(s, q, k - 5); up = lambda p: (p[0], p[1] + e, p[2])
        for a, c in zip(Z, Z[1:]):
            for f, n in zip(F, F[1:]): lay([up(p) for p in (pt(a, n), pt(c, n), pt(c, f), pt(a, f))], ahead, g=1)
        return b
    zd1, zd0 = door(q.p, q.zs) if not few else (-9, 9); skins = coarse(q.near, k - 1) if few and k and not q.trike else []
    for s, t in zip(ribs, ribs[1:]):
        if any(skin[-1][0][0][2] - .02 < t[0][2] and s[0][2] < skin[0][0][0][2] + .02 for skin in skins): continue
        z = (s[0][2] + t[0][2]) / 2; is_door = zd0 < z < zd1; b.sides = (LEFT, RIGHT) if is_door else None; b.tag = UNDER if not few and not is_door and covered(q, s[0][2], t[0][2]) else 0; o = lambda p: (p[0] + e, p[1], p[2])
        for j in (0, 1): lay([o(s[j]), o(t[j]), o(t[j + 1]), o(s[j + 1])], aside, g=2)
    b.sides = None; up = lambda p: (p[0], p[1] + e, p[2]); top = lambda z0, z1, w: (lambda p: (64.6 + 62.8 * float(np.clip((z1 - p[2]) / (z1 - z0), 0, 1)), 32 + inside(p[0] / w)))
    if q.F - z0 >= .3:
        for s, t in zip(ribs, ribs[1:]):
            if t[0][2] > z0 - .001: b.tag = HOOD if hood and hood[1] < (s[0][2] + t[0][2]) / 2 < hood[0] else 0; lay([up(p) for p in (s[3], t[3], t[4], s[4])], ahead, g=1)
    if lid:
        b.tag = TRUNK; w = max(s[3][0] for s, z in zip(ribs, q.zs) if z <= lid[0] + .001)
        for s, t in zip(ribs, ribs[1:]):
            if s[0][2] < lid[0] + .001: lay([up(p) for p in (s[3], t[3], t[4], s[4])], top(q.R, lid[0], w), g=1)
    b.tag = 0; (_, _, _), (z1, y1, w1), (z2, y2, w2), _ = q.cabin; rf = lambda x, y, z, w: (x, y + .025 * (1 - x / w) + e, z); lay([rf(w1, y1, z1, w1), rf(w2, y2, z2, w2), rf(0, y2, z2, w2), rf(0, y1, z1, w1)], top(z2, z1, max(w1, w2)), g=3)
    return b


# ---------------------------------------------------------------- what is behind the doors and under the lids: only seen when they are open
def door(p, zs):
    """from which rib to which"""
    front = min(p["axles"][0] - .41 * (p.get("wheel", .31) + .06) / .37 if not p.get("trike") else .45, p["cabin"][0][0] + .05); return min(zs, key=lambda z: abs(z - front)), min(zs, key=lambda z: abs(z + .45))


def hinges(p):
    q = facts(p); a, _ = door(p, q.zs); h, t = lids(p); y = lambda z: q.at(z)[4][1]; (_, _, _), _, (z2, y2, _), (z3, y3, _) = q.cabin; back = 0 if t else 2 if q.bed else 1
    s = q.at(a); return (s[1][0], s[1][1], a, *((y(h[1]), h[1]) if h else (0, 0)), *((y(t[0]), t[0]) if t else (q.bed[3] + .1, q.bed[0]) if q.bed else (y2, z2)), int(bool(q.rear_engine)), int(bool(q.rear_engine)), back)


def show(q, k):
    """0 the cabin, 1 the doors, 2 and 3 what is under the hood and the trunk's lid, 4 the lids from below, 5 the engine, 6 to 8 the stereo"""
    b = Body(); dark, grey, amber, white = (UV[n] for n in ("dark", "grey", "amber", "white")); hood_, lid = lids(q.p); a, c = door(q.p, q.zs); lerp = lambda u, v, t: tuple(np.array(u) + (np.array(v) - np.array(u)) * t)
    (z0, y0, w0), (z1, y1, w1), (z2, y2, w2), (z3, y3, w3) = q.cabin; A, B, C, D = (w0, y0, z0), (w1, y1, z1), (w2, y2, z2), (w3, y3, z3); floor = q.sill + .07
    td = float(np.clip((z0 - c) / (z0 - z3), .1, .95)); tc = float(np.clip((z1 - c) / (z1 - z2), .1, 1)); D_, C_ = lerp(A, D, td), lerp(B, C, tc); Z = [z for z in q.zs if c - .001 < z < a + .001]
    # a window that reaches far ahead of the hinge is parted there: the front of it stays
    foot = lambda z: lerp(A, lerp(A, D, td), float(np.clip((z0 - z) / ((z0 - z3) * td), 0, 1))); part = z0 > a + .15; A_ = foot(a) if part else A; B_ = lerp(B, C, (z1 - a) / (z1 - z2)) if part and z1 > a else B
    def pane(v, inset=.12):
        m = np.mean(v, 0); i = [lerp(p, m, inset) for p in v]; b.quad("window", *i, g=4); [b.quad("paint", v[n], v[(n + 1) % 4], i[(n + 1) % 4], i[n], g=8) for n in range(4)]
    def bay(span):
        z1, z0 = span; zs = [z for z in q.zs if z0 - .001 < z < z1 + .001]; e = [q.at(z)[3] for z in zs]; X = min(.47, min(v[0] for v in e) - .06); y = max(q.sill + .04, min(v[1] for v in e) - .42); t = [(X, v[1] - .05, v[2]) for v in e]; low = [(X, y, v[2]) for v in e]
        for n in range(len(zs) - 1): b.quad("paint", t[n], e[n], e[n + 1], t[n + 1], g=3) if e[n][0] > X else 0; b.quad("parts", low[n], t[n], t[n + 1], low[n + 1], dark)
        for n, w in ((0, 1), (-1, -1)): m = lambda p: (-p[0], p[1], p[2]); f = [m(low[n]), low[n], t[n], m(t[n])]; b.quad("parts", *(f if w < 0 else (f[1], f[0], f[3], f[2])), dark, sym=False); d = q.at(zs[n]); f = [t[n], e[n], (0, d[4][1], zs[n]), (0, t[n][1], zs[n])]; b.quad("paint", *(f if w < 0 else (f[3], f[2], f[1], f[0])), g=4)
        b.quad("parts", m(low[0]), low[0], low[-1], m(low[-1]), grey, sym=False)
    def room(span): e = [q.at(z)[3] for z in q.zs if span[1] - .001 < z < span[0] + .001]; X = min(.47, min(v[0] for v in e) - .06); return X, max(q.sill + .04, min(v[1] for v in e) - .42), min(v[1] for v in e) - .03, span[0], span[1]
    if k == 0:
        s, t = [q.at(z)[0] for z in Z], q.at(c); X = min(v[0] for v in s) - .04; belt = min(y0, D_[1]) - .02
        for u, v in zip(Z, Z[1:]):
            m, n = q.at(u)[0], q.at(v)[0]; b.quad("paint", m, n, (n[0], floor, v), (m[0], floor, u), g=1); b.quad("parts", (0, floor, u), (m[0], floor, u), (n[0], floor, v), (0, floor, v), dark)
        for z, s_ in ((a, -1), (c, 1)):     # the walls in front of the legs and behind the seats, with the ends of the body's sides
            o = q.at(z); f = [(0, floor, z), (o[0][0], floor, z), (o[1][0] - .01, belt - .08, z), (0, belt - .08, z)]; b.quad("parts", *(f if s_ > 0 else (f[1], f[0], f[3], f[2])), grey if s_ > 0 else dark); f = [(0, belt - .08, z), (o[1][0] - .01, belt - .08, z), (o[3][0], o[3][1], z), (0, o[4][1], z)]; b.quad("parts", *(f if s_ > 0 else (f[1], f[0], f[3], f[2])), dark)
        b.box(-X, X, belt - .20, belt + .01, a - .26, a, "parts", False, grey)         # dashboard
        b.quad("parts", (.12, belt - .15, a - .265), (-.12, belt - .15, a - .265), (-.12, belt - .03, a - .265), (.12, belt - .03, a - .265), amber, sym=False)
        x, y, z, r = X * .5, belt - .04, a - .36, .15; n = np.linspace(0, 2 * np.pi, 9); P = lambda t, r: (x + r * np.cos(t), y + r * np.sin(t) * .9, z + r * np.sin(t) * .4)     # the wheel
        for u, v in zip(n, n[1:]): f = (P(v, r), P(u, r), P(u, r * .74), P(v, r * .74)); b.quad("parts", *f, dark, sym=False); b.quad("parts", f[1], f[0], f[3], f[2], dark, sym=False)
        b.quad("parts", (x + .11, y - .025, z), (x - .11, y - .025, z), (x - .11, y + .025, z), (x + .11, y + .025, z), grey, sym=False)
        zs = max(c + .30, (a + c) / 2 - .10); top = min(y1 - .10, floor + .92); i, o = .09, max(X - .05, .40)          # seats: sides in black, the middle in the car's colour
        b.box(i, o, floor, floor + .24, zs - .10, zs + .42, "parts", True, dark, False); b.quad("paint", (i + .07, floor + .25, zs + .40), (o - .07, floor + .25, zs + .40), (o - .07, floor + .25, zs), (i + .07, floor + .25, zs), g=70)
        F = [(i, floor + .2, zs + .02), (o, floor + .2, zs + .02), (o - .04, top, zs - .20), (i + .04, top, zs - .20)]; K = [(p[0], p[1], p[2] - .12) for p in F]
        b.quad("parts", *F, dark); b.quad("parts", K[1], K[0], K[3], K[2], dark); b.quad("parts", F[1], K[1], K[2], F[2], dark); b.quad("parts", K[0], F[0], F[3], K[3], dark); b.quad("parts", F[3], F[2], K[2], K[3], dark); m = np.mean(F, 0); f = [lerp(p, m, .26) for p in F]; b.quad("paint", *[(p[0], p[1], p[2] + .012) for p in f], g=71)
        b.quad("parts", (w1 - .01, y1 - .03, z1), (w2 - .01, y2 - .03, z2), (0, y2 - .02, z2), (0, y1 - .02, z1), grey)          # the roof from below
        if td < .93: pane((D_, D, C, C_))
        if part: pane((A, A_, B_, B)); b.quad("window", A_, A, B, B_, g=44)
    elif k == 1:
        b.sides = LEFT, RIGHT; inn = lambda p: (min(q.at(z)[0][0] for z in Z) - .07, p[1], p[2])
        for u, v in zip(Z, Z[1:]):
            s, t = q.at(u), q.at(v)
            for n in range(3): b.quad("paint", s[n], t[n], t[n + 1], s[n + 1])
        s, t = q.at(a), q.at(c); I = [inn((0, s[0][1] + .05, a)), inn((0, t[0][1] + .05, c)), (min(inn(t[3])[0], t[3][0] - .02), min(t[3][1], foot(c)[1]), c), (min(inn(s[3])[0], s[3][0] - .02), min(s[3][1], foot(a)[1]), a)]; b.quad("parts", I[1], I[0], I[3], I[2], grey)
        for o, i0, i1, w in ((t, I[1], I[2], 1), (s, I[0], I[3], 0)): f = [o[0], i0, i1, o[3]]; f2 = [o[0], o[3], o[2], o[1]]; b.quad("parts", *(f if w else f[::-1]), dark); b.quad("parts", *(f2 if not w else f2[::-1]), dark)
        lip = lambda z: lerp(I[3], I[2], (a - z) / (a - c)); rib = lambda z: q.at(z)[3]; rise = lambda g, r: (min(r[0], g[0] - (w0 - w1) * (r[1] - g[1]) / (y1 - y0)), r[1], g[2]) if g[1] < r[1] else g; up = lambda z: rise(foot(z), rib(z)) if foot(z)[0] < rib(z)[0] + .03 else rib(z)         # the glass stands inside the shoulder: a ledge leads up to it, and down again to the lining
        for u, v in zip(Z, Z[1:]):
            b.quad("paint", rib(u), rib(v), up(v), up(u), g=9); b.quad("parts", up(u), up(v), lip(v), lip(u), dark)
            if up(v) is rib(v) or foot(v)[0] >= rib(v)[0]: low = lambda z: (foot(z)[0], min(foot(z)[1], rib(z)[1]) - .05, foot(z)[2]); b.quad("paint", low(u), low(v), foot(v), foot(u), g=10)          # or it stands on the slope outside, and comes down to that
        for z, w in ((c, 1), (a, 0)): f = [rib(z), lip(z), up(z), up(z)]; b.quad("parts", *(f if w else f[::-1]), dark)
        m = np.mean(I, 0); r = .11; x = min(v[0] + (w[0] - v[0]) * (m[1] + .11 - v[1]) / (w[1] - v[1]) for v, w in ((I[0], I[3]), (I[1], I[2]))) - .015; b.quad("parts", (x, m[1] - r, a - .32), (x, m[1] - r, a - .10), (x, m[1] + r * .8, a - .10), (x, m[1] + r * .8, a - .32), dark); b.quad("parts", (x, m[1] + .05, c + .20), (x, m[1] + .05, a - .42), (x, m[1] + .11, a - .42), (x, m[1] + .11, c + .20), amber)      # a speaker and the armrest
        pane((A_, D_, C_, B_)); b.quad("window", D_, A_, B_, C_, g=44)
    elif k == 2 and hood_: bay(hood_)
    elif k == 3 and lid: bay(lid)
    elif k == 4:
        for L, tag in ((hood_, HOOD), (lid, TRUNK)):
            if not L: continue
            b.tag = tag; zs = [z for z in q.zs if L[1] - .001 < z < L[0] + .001]; zs = [zs[0], zs[len(zs) // 2], zs[-1]] if len(zs) > 3 else zs
            for u, v in zip(zs, zs[1:]): P = lambda z, f: (surface(q, z, f)[0], surface(q, z, f)[1] - .02, z); b.quad("parts", P(v, 1), P(u, 1), P(u, 0), P(v, 0), grey)
        if not lid and not q.bed: b.tag = TRUNK; m = lambda p: (-p[0], p[1], p[2]); b.quad("window", m(D), D, C, m(C), g=45, sym=False)
        b.tag = 0
    elif k == 5 and (lid if q.rear_engine else hood_):
        X, y, top, zf, zr = room(lid if q.rear_engine else hood_); L = zf - zr; m = (zf + zr) / 2; h = top - y; w = min(.17, X * .4); l = min(L * .32, .34); v8 = q.p.get("wheel", .31) >= .36
        b.box(-w, w, y, y + h * .55, m - l, m + l, "parts", False, grey, False)                                 # the block, then what sits on it
        if v8:
            for s in (1,): b.quad("paint", (w * .35, y + h * .86, m + l), (w * 1.35, y + h * .52, m + l), (w * 1.35, y + h * .52, m - l), (w * .35, y + h * .86, m - l), g=80); b.quad("parts", (w * .35, y + h * .5, m + l), (w * 1.35, y + h * .52, m + l), (w * .35, y + h * .86, m + l), (w * .35, y + h * .86, m + l), dark)
            n = np.linspace(0, 2 * np.pi, 9); R = w * .62; P = lambda t, r, up: (r * np.cos(t), y + h * .80 + up, m - r * np.sin(t))
            for u, v in zip(n, n[1:]): b.quad("parts", P(u, R, 0), P(v, R, 0), P(v, R, h * .14), P(u, R, h * .14), dark, sym=False)
            for i in range(0, 8, 2): b.quad("parts", (0, y + h * .96, m), P(n[i], R, h * .14), P(n[i + 1], R, h * .14), P(n[i + 2], R, h * .14), white, sym=False)
        else:
            b.box(-w * .6, w * .6, y + h * .55, y + h * .78, m - l * .95, m + l * .95, "paint", False, None, False); [b.quad("parts", (-w * .2, y + h * .785, m + o + .02), (w * .2, y + h * .785, m + o + .02), (w * .2, y + h * .785, m + o - .02), (-w * .2, y + h * .785, m + o - .02), dark, sym=False) for o in (-l * .6, 0, l * .6)]
            b.box(w * 1.05, min(X - .02, w * 1.9), y + h * .30, y + h * .62, m - l * .8, m + l * .8, "parts", False, white, False)                                     # intake
        if L > .5 and not q.rear_engine: b.box(-X * .8, X * .8, y + h * .1, y + h * .82, zf - .09, zf - .03, "parts", False, UV["grille"], False)                         # radiator
        b.box(-X + .02, -X + .17, y, y + h * .62, zr + .04, zr + min(.24, L * .4), "parts", False, amber, False); b.box(-X - .02, X + .02, y + h * .90, y + h * .97, zr + .10, zr + .15, "parts", False, white)       # battery, and a brace from side to side
    elif k >= 6:
        n = k - 5
        if q.rear_engine and hood_: X, y, top, zf, zr = room(hood_); s = -1
        elif lid and not q.rear_engine: X, y, top, zf, zr = room(lid); s = 1
        elif q.bed: X, y, zf, zr = q.bed[2] - .04, q.bed[3] + .06, q.bed[0] - .04, q.bed[0] - .80; top = y + .42; s = 1
        else: X, y = min(w3, w2) - .08, q.at(z3 + .05)[4][1] + .01; zr = z3 + .04; zf = min(zr + .7, c); top = min(y + .40, y2 - .12); s = 1
        near, far = (zr + .05, zf - .04) if s > 0 else (zf - .05, zr + .04); L = abs(far - near); foot = near + (far - near) * min(.5, .30 / L); hi = min(top, y + .50); P = lambda x, t: (x, y + .02 + (hi - y - .02) * t, foot + (far - foot) * t)          # a board that leans on the far wall
        f = lambda *v: v if s > 0 else (v[1], v[0], v[3], v[2])
        b.quad("parts", *f(P(X, 0), P(-X, 0), P(-X, 1), P(X, 1)), grey, sym=False); [b.quad("parts", *(v if o * s > 0 else v[::-1]), dark, sym=False) for o in (1, -1) for v in [((o * X, y, foot), (o * X, y, far), (o * X, hi, far), (o * X, hi, far))]]
        H = np.linalg.norm(np.array(P(0, 1)) - P(0, 0)); r = min(H * .44, X * (.40, .44, .23)[n - 1]); up = (np.array(P(0, 1)) - P(0, 0)) / H; out = np.array((0, abs(up[2]), -s * up[1])) * .012; t = np.linspace(0, 2 * np.pi, 9)
        for x in ((X * .52,), (X * .50,), (X * .26, X * .75))[n - 1]:
            for R, uv, o in ((r, (dark, white, white)[n - 1], 1), (r * .82, dark, 2), (r * .34, (grey, amber, amber)[n - 1], 3)):
                Q = lambda a: tuple(np.array(P(x, .5)) + np.array((np.cos(a) * R, 0, 0)) + up * np.sin(a) * R + out * o)
                for i in range(0, 8, 2): v = (tuple(np.array(P(x, .5)) + out * o), Q(t[i]), Q(t[i + 1]), Q(t[i + 2])); b.quad("parts", *(v if s < 0 else (v[0], v[3], v[2], v[1])), uv)
        if n > 1: [b.box(-X * w, X * w, y, y + (.07 if w > .5 else .085), *sorted((near, near + (foot - near) * .7)), "parts", False, uv, False) for w, uv in ((.9, grey), (.12, amber))]          # amplifiers
        if n == 3: b.box(-X, X, hi - .03, hi + .015, *sorted((far, far - s * .05)), "parts", False, amber, False)
    return b


def parts(p):
    """all of them, in the order of GROUPS"""
    q = facts(p); d = decals(q); make = dict(FRONT=front, REAR=rear, SKIRT=skirt, FLARE=flare, WING=wing, HOOD=hood, SCOOP=lambda q, k: scoop(q), TRUNK=lambda q, k: trunk(q), ROOF=roof, MIRROR=mirror, HEAD=head, TAIL=tail, EXHAUST=exhaust, VISOR=visor, DECAL=lambda q, k: d[k], SHOW=show, GRAPHIC=graphic, FLAREFAR=flare_far, GRAPHICFAR=lambda q, k: graphic(far(q), k, True))
    return [(name, k, make[name](q, k)) for name, n in GROUPS for k in range(n)]
