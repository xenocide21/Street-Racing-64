"""What tools/gen_car.py and tools/car_parts.py share: a body made of quads, and the outline of a vehicle from its shape.
Metres; +z is forward, y up, wheels stand on y = 0."""
import numpy as np
from mesh import Mesh

UV = dict(head=(0, 0, 32, 16), tail=(32, 0, 64, 16), grille=(0, 16, 32, 32), plate=(32, 16, 64, 32), wheel=(0, 32, 32, 64),
          dark=(34, 34, 46, 46), grey=(50, 34, 62, 46), amber=(34, 50, 46, 62), white=(50, 50, 62, 62),
          head1=(2, 1, 16, 15), headbar=(0, 0, 32, 16), tail1=(33, 1, 47, 15), tailbar=(33, 2, 35, 13))

PLAIN = [UV[k] for k in ("dark", "grey", "amber", "white")]           # one colour: corners can be shared


# Where the camera is while it follows a car: behind it (z), not far to a side (x), a little higher. A cone that begins at BEHIND[2]; the corners say it all, for a flat
# face hidden from each of them is hidden from all that lies between. src/render.c asks the same with the numbers in car_parts.h
BEHIND = 1.5, .28, -4.0, .6, 3.3                      # half as wide where it begins, how much wider for each metre, where it begins, how low and how high there
def seen_from_behind(q):
    """can this face be seen from any place the camera takes behind the car?"""
    x, more, z, lo, hi = BEHIND; far = -64.0; P = [np.array(v, float) for v in q]
    E = np.array([(s * (x + more * (z - e)), y, e) for e, ys in ((z, (lo, hi)), (far, (lo, hi + .3 * (z - far)))) for s in (1, -1) for y in ys])
    for a, b, c in ((P[0], P[1], P[3]), (P[1], P[2], P[3])):
        n = np.cross(b - a, c - a); l = np.linalg.norm(n)
        if l > 1e-7 and ((E - a) @ (n / l)).max() > -.03: return True
    return False
HIDDEN = 128                                # added to the tag of faces that cannot


class Body:
    weave = 0                               # texels a metre for a skin without a picture of its own: carbon fibre
    """faces per material and tag; paint and glass get smooth normals over shared corners. A tag marks what the game can leave out or move on its own"""
    def __init__(self): self.f = {"paint": [], "window": [], "parts": []}; self.tag = 0; self.fixed = {}; self.sides = None      # sides: tags for the left half (+x) and the right one

    def quad(self, mat, a, b, c, d, uv=None, g=0, sym=True):
        name = mat; mat = (name, self.sides[0]) if self.sides else (name, self.tag) if self.tag else name
        self.f.setdefault(mat, []).append(([a, b, c, d], uv, g, 0)); mat = (name, self.sides[1]) if self.sides else mat; self.f.setdefault(mat, [])
        if sym:
            m = lambda p: (-p[0], p[1], p[2]); u = uv and ((uv[1], uv[0], uv[3], uv[2]) if isinstance(uv[0], tuple) else (uv[2], uv[1], uv[0], uv[3]))          # a texel for each corner, or a rectangle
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
        split = {}
        for mat, faces in self.f.items():       # what the camera behind the car never sees is a mesh of its own, where that is worth one
            hid = [f for f in faces if not seen_from_behind(f[0])]
            if len(hid) == len(faces) >= 4: split[(name(mat), (mat[1] if isinstance(mat, tuple) else 0) + HIDDEN)] = faces
            elif len(hid) < 12: split[mat] = faces
            else: ids = {id(f) for f in hid}; split[mat] = [f for f in faces if id(f) not in ids]; split[(name(mat), (mat[1] if isinstance(mat, tuple) else 0) + HIDDEN)] = hid
        for mat, faces in split.items():
            if not faces: continue
            faces = [f[:3] for f in sorted(faces, key=lambda f: f[3])]         # one side, then the other: neighbours share corners
            acc = sums[name(mat)]; painted = name(mat) in ("paint", "stripe", "graphic")
            m = Mesh(); shared, strips = {}, []; vs = []
            def flush():
                nonlocal shared, strips, vs
                if vs: m.add(vs, strips)
                shared, strips, vs = {}, [], []
            for q, uv, g in faces:
                if len(vs) + 4 > 60 or sum(map(len, strips)) + 4 > 150: flush()
                idx = []
                for k, p in enumerate(q):
                    flat = uv in PLAIN; each = uv and isinstance(uv[0], tuple); kk = (key(p, g), uv[k], 0) if each else (key(p, g), uv, k if uv and not flat else 0)
                    if kk not in shared:
                        n = acc[key(p, g)]; ao = np.interp(p[1], [.1, .45, .8], [.42, .8, 1]) if painted else 1
                        u = (0 if each else uv[0] + 6 if flat else uv[0] if k in (0, 3) else uv[2]) if uv else self.weave * (p[0] + p[1]); v = (0 if each else uv[1] + 6 if flat else uv[3] if k in (0, 1) else uv[1]) if uv else self.weave * (p[2] + p[1])
                        if each: u, v = uv[k]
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

def side_at(A, B, y, t):
    """how wide the body really is there, t of the way from rib A to rib B: its faces are two triangles each, split one way on the left and the other way on the right, so the wider of both"""
    out = 0
    for k in range(3):
        a, b, c, d = [(v[1], u, v[0]) for v, u in ((A[k], 0), (B[k], 1), (B[k + 1], 1), (A[k + 1], 0))]
        for T in ((a, b, d), (b, c, d), (a, b, c), (a, c, d)):
            M = np.array([[v[0] for v in T], [v[1] for v in T], [1, 1, 1]], float)
            if abs(np.linalg.det(M)) > 1e-9:
                w = np.linalg.solve(M, [y, t, 1])
                if min(w) > -1e-6: out = max(out, float(np.dot(w, [v[2] for v in T])))
    return out

def lamp(b, p, front, mat, uv, shop=False, fine=True):
    """that glass: flat on the nose or the tail, then round the corner and a little way along the side"""
    y0, y1, x0, x, wrap = lens(p, front, shop); wrap = wrap and fine; zs, at = shape(p, True); E, s, near = (p["front"], 1, zs[1]) if front else (p["rear"], -1, zs[-2]); e = .016; Z = E + s * e; m = min(.08, abs(near - E) * .8)
    flat = max(.05, x[0] - x0); o = e if wrap else 0; U = lambda d: uv[0] + (uv[2] - uv[0]) * d / (flat + m * wrap); r3 = (0, .5, 1) if wrap else (0, 1); A, B = at(E), at(near)
    def out(t, r):                          # its corners round the side: on the body, which is not flat there, and as far out as it takes for no paint to come through in between
        y = y0 + (y1 - y0) * r; w = x[0] + (x[1] - x[0]) * r; return (max(w, side_at(A, B, y, .35 * m / abs(near - E))) if wrap else w) + o if t == 0 else side_at(A, B, y, m * t / abs(near - E)) + e
    grow = 0
    if wrap:
        for t in (.25, .5, .75, 1):
            for r in np.linspace(0, 1, 9):
                k = min(1, int(r * 2)); v = r * 2 - k; X = [out(0, r3[k]) * (1 - v) + out(0, r3[k + 1]) * v, out(1, r3[k]) * (1 - v) + out(1, r3[k + 1]) * v]
                grow = max(grow, (side_at(A, B, y0 + (y1 - y0) * r, m * t / abs(near - E)) + .006 - X[0] - (X[1] - X[0]) * t) / t)
    if DEBUG: print(p["front"], front, "grows", round(grow, 3), "from the corner", round(out(1, .5) - out(0, .5), 3))
    for r, q in zip(r3, r3[1:]):
        ya, yb = y0 + (y1 - y0) * r, y0 + (y1 - y0) * q; va, vb = uv[3] + (uv[1] - uv[3]) * r, uv[3] + (uv[1] - uv[3]) * q
        def face(L, R, ua, ub, g):          # each an x and a z at both heights, from the middle of the car outwards
            P = ((L[0], ya, L[2]), (R[0], ya, R[2]), (R[1], yb, R[2]), (L[1], yb, L[2])); b.quad(mat, *(P if front else (P[1], P[0], P[3], P[2])), (ua, vb, ub, va) if front else (uv[0] + uv[2] - ub, vb, uv[0] + uv[2] - ua, va), g=40 if L[2] == Z and R[2] == Z else 41)
        face((x0 + .012 * r, x0 + .012 * q, Z), (out(0, r), out(0, q), Z), U(0), U(flat) if wrap else uv[2], 40)
        if wrap: face((out(0, r), out(0, q), Z), (out(1, r) + grow, out(1, q) + grow, E - s * m), U(flat), uv[2], 41)

DEBUG = False
def glows(p):
    """the middle of a head lamp and of a tail lamp: x, height, z"""
    out = []
    for front in (True, False): y0, y1, x0, x, wrap = lens(p, front); out += [(x0 + sum(x) / 2) / 2, (y0 + y1) / 2, p["front"] + .03 if front else p["rear"] - .03]
    return out

def plate_top(p, rw): T = p.get("tails", (.08, .24)); return T[1] + .02 if T[1] > .14 and T[0] > 0 and rw * p.get("tailx", .42) < .24 else .15         # how far below the deck: under lamps that reach across
