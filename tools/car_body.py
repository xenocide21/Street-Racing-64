"""What tools/gen_car.py and tools/car_parts.py share: a body made of quads, and the outline of a vehicle from its shape.
Metres; +z is forward, y up, wheels stand on y = 0."""
import numpy as np
from mesh import Mesh

UV = dict(head=(0, 0, 32, 16), tail=(32, 0, 64, 16), grille=(0, 16, 32, 32), plate=(32, 16, 64, 32), wheel=(0, 32, 32, 64),
          dark=(34, 34, 46, 46), grey=(50, 34, 62, 46), amber=(34, 50, 46, 62), white=(50, 50, 62, 62),
          head1=(2, 1, 16, 15), headbar=(52, 52, 60, 60), tail1=(33, 1, 47, 15), tailbar=(33, 2, 35, 13))

PLAIN = [UV[k] for k in ("dark", "grey", "amber", "white")]           # one colour: corners can be shared


class Body:
    weave = 0                               # texels a metre for a skin without a picture of its own: carbon fibre
    """faces per material and tag; paint and glass get smooth normals over shared corners. A tag marks what the game can leave out or move on its own"""
    def __init__(self): self.f = {"paint": [], "window": [], "parts": []}; self.tag = 0; self.fixed = {}; self.sides = None      # sides: tags for the left half (+x) and the right one

    def quad(self, mat, a, b, c, d, uv=None, g=0, sym=True):
        name = mat; mat = (name, self.sides[0]) if self.sides else (name, self.tag) if self.tag else name
        self.f.setdefault(mat, []).append(([a, b, c, d], uv, g, 0)); mat = (name, self.sides[1]) if self.sides else mat; self.f.setdefault(mat, [])
        if sym:
            m = lambda p: (-p[0], p[1], p[2]); u = uv and (uv[2], uv[1], uv[0], uv[3])
            self.f[mat].append(([m(b), m(a), m(d), m(c)], u, g, 1))

    def box(self, x0, x1, y0, y1, z0, z1, mat="paint", sym=True, uv=None, bottom=True):
        P = lambda x, y, z: (x, y, z)
        for q in ((P(x0, y0, z1), P(x1, y0, z1), P(x1, y1, z1), P(x0, y1, z1)), (P(x1, y0, z0), P(x0, y0, z0), P(x0, y1, z0), P(x1, y1, z0)), (P(x1, y0, z1), P(x1, y0, z0), P(x1, y1, z0), P(x1, y1, z1)), (P(x0, y0, z0), P(x0, y0, z1), P(x0, y1, z1), P(x0, y1, z0)), (P(x0, y1, z1), P(x1, y1, z1), P(x1, y1, z0), P(x0, y1, z0))): self.quad(mat, *q, uv, g=20, sym=sym)
        if bottom: self.quad(mat, P(x0, y0, z0), P(x1, y0, z0), P(x1, y0, z1), P(x0, y0, z1), uv, g=20, sym=sym)

    def meshes(self):
        out = {}; key = lambda p, g: (round(p[0], 3), round(p[1], 3), round(p[2], 3), g); sums = {}
        name = lambda mat: mat[0] if isinstance(mat, tuple) else mat
        for mat, faces in self.f.items():       # over the seams between tags, too
            acc = sums.setdefault(name(mat), {})
            for q, uv, g, _ in faces:
                P = np.array(q, float); n = np.cross(P[2] - P[0], P[3] - P[1])
                for p in q: acc[key(p, g)] = acc.get(key(p, g), 0) + n
        for (p, g), n in self.fixed.items():    # faces that say themselves how the light falls on them
            for acc in sums.values():
                for s in (1, -1):
                    if key((s * p[0], p[1], p[2]), g) in acc: acc[key((s * p[0], p[1], p[2]), g)] = np.array((s * n[0], n[1], n[2]))
        for mat, faces in self.f.items():
            if not faces: continue
            faces = [f[:3] for f in sorted(faces, key=lambda f: f[3])]         # one side, then the other: neighbours share corners
            acc = sums[name(mat)]; painted = name(mat) in ("paint", "stripe")
            m = Mesh(); shared, strips = {}, []; vs = []
            def flush():
                nonlocal shared, strips, vs
                if vs: m.add(vs, strips)
                shared, strips, vs = {}, [], []
            for q, uv, g in faces:
                if len(vs) + 4 > 60 or sum(map(len, strips)) + 4 > 150: flush()
                idx = []
                for k, p in enumerate(q):
                    flat = uv in PLAIN; kk = (key(p, g), uv, k if uv and not flat else 0)
                    if kk not in shared:
                        n = acc[key(p, g)]; ao = np.interp(p[1], [.1, .45, .8], [.42, .8, 1]) if painted else 1
                        u = (uv[0] + 6 if flat else uv[0] if k in (0, 3) else uv[2]) if uv else self.weave * (p[0] + p[1]); v = (uv[1] + 6 if flat else uv[3] if k in (0, 1) else uv[1]) if uv else self.weave * (p[2] + p[1])
                        shared[kk] = len(vs); vs.append([*p, u, v, (int(255 * ao),) * 3 + (255,), n])
                    idx.append(shared[kk])
                if strips and strips[-1][-2:] == idx[:2]: strips[-1] += [idx[3], idx[2]]
                else: strips.append([idx[0], idx[1], idx[3], idx[2]])
            flush(); out[mat] = m
        return out


def track(p):
    """how far out the wheels stand"""
    return p.get("track", float(np.interp(-p["axles"][0], [-q[0] for q in p["width"]], [q[1] for q in p["width"]])) / 2 - .225)

def lids(p):
    """where the hood runs and where the trunk's lid does, (front, rear) or None: vans hardly have a hood, and many have a window or a load bed at the back instead"""
    F, R, z0, zc = p["front"], p["rear"], p["cabin"][0][0], p["cabin"][3][0]
    return (F - .16, z0) if F - .16 - z0 > .25 else None, (zc, R) if zc - R > .28 and "bed" not in p and not p.get("trike") else None

def shape(p, hi):
    """the body's outline: the z of every rib, and a function giving the rib's points from sill to centre line"""
    F, Rr, ax = p["front"], p["rear"], p["axles"]; wr = p.get("wheel", .31); r = wr + .06; q = r / .37
    arches = ax if not p.get("trike") else ()
    arch = [-.41, -.35, -.255, -.135, 0, .135, .255, .35, .41] if hi else [-.40, -.27, .27, .40]
    zs = sorted({F, F - .16, *[c + a * q for c in arches for a in arch], 0.0, Rr + .14, Rr, *([.45, -.45] if hi else [])}, reverse=True)
    if hi:                                  # and one where each lid ends
        for z in [l[k] for l, k in zip(lids(p), (1, 0)) if l]: zs = sorted([o for o in zs if abs(o - z) > .05 or o in (F, F - .16, Rr) or any(abs(abs(o - c) - .41 * q) < .001 for c in arches)] + [z], reverse=True)
    I = lambda t, z: float(np.interp(-z, [-q[0] for q in t], [q[1] for q in t])); rise = {a: 0.0 for a in arches}
    def section(z):
        x0, x1, x2, x3, x4 = outline(z); up = sum(h * max(0, np.cos(min(1, abs(z - a) / (.62 * q)) * np.pi / 2)) for a, h in rise.items())        # fenders that stand up over the wheels, most at their outer edge
        return [x0, (x1[0], x1[1] + up * .6, z), (x2[0], x2[1] + up, z), (x3[0], x3[1] + up * .8, z), x4]
    def outline(z):
        yb = p["sill"]
        for a in arches:
            if abs(z - a) < .36 * q: yb = max(yb, wr + np.sqrt(max(0, r * r - (z - a) ** 2)) * (1 if hi else .95))
        w = I(p["width"], z) / 2; yd = I(p["deck"], z); ym = max(p["sill"] + (yd - p["sill"]) * .52, min(yb + .04, yd - .05)); yb = min(yb, ym - .01); fl = .025 if any(abs(z - a) < .45 * q for a in arches) else 0
        return [(w * .965 + fl, yb, z), (w + fl, ym, z), (w * .95, yd - .035, z), (w * .80, yd + .012, z), (0, yd + I(p["crown"], z), z)]
    for a in rise:                          # so high that the widest wheels stay under them when the body dives and leans
        x = track(p) + .19 * (1.25 if wr > .37 else 1)
        def room(z): c = section(z); return float(np.interp(x, [0, c[3][0], c[2][0], c[1][0]], [c[4][1], c[3][1], c[2][1], c[1][1]])) - wr - np.sqrt(wr * wr - (z - a) ** 2)
        for _ in range(12): rise[a] += max(0.0, .085 - min(room(a + d * wr) for d in np.linspace(-.6, .6, 7)))
    return zs, section


def edge(c, y): return float(np.interp(y, [v[1] for v in c[:4]], [v[0] for v in c[:4]]))          # how wide a rib is at that height

def lens(p, front, shop=False):
    """a lamp's glass, on the body's own surface: how high it begins and ends, where it begins and ends on the flat of the nose or tail, and whether it runs on round the corner"""
    zs, at = shape(p, True); c = at(p["front"] if front else p["rear"]); top = c[3][1]
    if front:
        a, h = p["lamp"]; y1 = min(top - a, top - .014); y0 = y1 - h
        if shop: y0 = max(y1 - max(h, .085), min(y0, p["sill"] + .13))       # the shop's are at least this tall, and every bumper ends where they begin
        x0 = c[2][0] * p.get("headx", .40)
    else: T = p.get("tails", (.08, .24)); y0, y1 = top - T[1], top - T[0]; x0 = c[2][0] * p.get("tailx", .42)
    high = y1 > top; x = (c[2][0] * .99,) * 2 if high else (edge(c, y0), edge(c, y1)); return y0, y1, x0, x, not high and p.get("head" if front else "tail") != "head1"

def lamp(b, p, front, mat, uv, shop=False):
    """that glass: flat on the nose or the tail, then round the corner and a little way along the side"""
    y0, y1, x0, x, wrap = lens(p, front, shop); zs, at = shape(p, True); E, s, near = (p["front"], 1, zs[1]) if front else (p["rear"], -1, zs[-2]); e = .016; Z = E + s * e; m = min(.10, abs(near - E) * .8)
    flat = max(.05, x[0] - x0); cut = uv[2] - (uv[2] - uv[0]) * m / (flat + m) if wrap else uv[2]
    if not front: cut = uv[0] + uv[2] - cut
    o = e if wrap else 0; a, c, d, f = (x0, y0, Z), (x[0] + o, y0, Z), (x[1] + o, y1, Z), (x0 + .012, y1, Z)
    b.quad(mat, *((a, c, d, f) if front else (c, a, f, d)), (uv[0], uv[1], cut, uv[3]) if front else (cut, uv[1], uv[2], uv[3]), g=40)
    if wrap:
        A, B = at(E), at(near); z = E - s * m; k = m / abs(near - E); R = [tuple(np.array(v) + (np.array(w) - v) * k) for v, w in zip(A, B)]
        P, Q = (edge(R, y0) + e, y0, z), (edge(R, y1) + e, y1, z); b.quad(mat, *((c, P, Q, d) if front else (P, c, d, Q)), (cut, uv[1], uv[2], uv[3]) if front else (uv[0], uv[1], cut, uv[3]), g=41)

def glows(p):
    """the middle of a head lamp and of a tail lamp: x, height, z"""
    out = []
    for front in (True, False): y0, y1, x0, x, wrap = lens(p, front); out += [(x0 + sum(x) / 2) / 2, (y0 + y1) / 2, p["front"] + .03 if front else p["rear"] - .03]
    return out

def plate_top(p, rw): T = p.get("tails", (.08, .24)); return T[1] + .02 if T[1] > .14 and T[0] > 0 and rw * p.get("tailx", .42) < .24 else .15         # how far below the deck: under lamps that reach across
