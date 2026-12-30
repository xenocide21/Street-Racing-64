"""Turns a set of chunks into a world file for the game: bakes the street lighting, lifts everything onto the hills,
works out what can be seen from where, and packs it all. Shared by gen_city.py and gen_track.py.
Generators build on flat ground; HEIGHT(x, z) then says how high the ground is."""
import os, shutil, struct, subprocess, tempfile
import multiprocessing as mp
import numpy as np
from mesh import Packer, MAT

SC = 16; GS = 2.0; CELL = 24.0; FAR = 430.0; QC = 32.0; HC = 8.0       # 1/16 m; squares of ground types, sight, colliders and heights
GROUND = ("road4", "road2", "asph", "xwalk", "bays", "walk", "grass", "track", "kerb", "turf", "apron", "dirt")

class World:
    """chunks: objects with name, m {(material, detail): Mesh}, glows. lights: (x, y, z, r, g, b, power, radius)
    HM: how tall what stands on each 2 m square is; OPEN: squares a player can be on; CM: chunk there, or -1
    tops: a dict from a box of rects to how high its roof is above the sea; as a negative number, above the ground under it. Without it every box is endless"""
    def __init__(self, **k): self.rects, self.circles, self.wall, self.xs, self.zs, self.always, self.shown, self.lift, self.ambient = [], [], None, [], [], (), (), None, (46, 50, 92.0); self.lit = None; self.__dict__.update(k)

def holes(chunks, inside, x0, z0, x1, z1, skip=()):
    """where one can be and there is no floor, in rectangles (x0, z0, x1, z1) of whole metres, a metre wider all round; for the generators, before write()"""
    GX, GZ = int(x1 - x0) + 1, int(z1 - z0) + 1; floor = np.zeros((GZ, GX), bool); out = []
    for c in chunks:
        if c.name in skip: continue
        for (mat, det), m in c.m.items():
            if det == 2: continue
            for vl, st in m.patches:
                for s in st:
                    for w, k in enumerate(zip(s, s[1:], s[2:])):
                        up = (vl[k[1]][2] - vl[k[0]][2]) * (vl[k[2]][0] - vl[k[0]][0]) - (vl[k[1]][0] - vl[k[0]][0]) * (vl[k[2]][2] - vl[k[0]][2])
                        if abs(up) < 1e-3 or mat != "flat" and (up < 0) != (w & 1): continue           # walls, and ceilings
                        T = np.array([[vl[i][0] - x0, vl[i][2] - z0] for i in k]); a = np.maximum(np.floor(T.min(0)).astype(int), 0); b = np.minimum(np.ceil(T.max(0)).astype(int) + 1, (GX, GZ))
                        if (b <= a).any(): continue
                        x, z = np.meshgrid(np.arange(a[0], b[0]), np.arange(a[1], b[1])); e = np.array([(T[(q + 1) % 3][0] - T[q][0]) * (z - T[q][1]) - (T[(q + 1) % 3][1] - T[q][1]) * (x - T[q][0]) for q in range(3)])
                        floor[a[1]:b[1], a[0]:b[0]] |= (e.min(0) >= -1e-3) | (e.max(0) <= 1e-3)
    for j in range(0, GZ, 200):
        z, x = np.nonzero(~floor[j:j + 200])
        if len(x): ok = inside(x + float(x0), z + float(j + z0)); floor[z[~ok] + j, x[~ok]] = True
    todo = ~floor
    for j, i in zip(*np.nonzero(todo)):
        if not todo[j, i]: continue
        e = i
        while e < GX and e - i < 12 and todo[j, e]: e += 1
        k = j
        while k < GZ and k - j < 12 and todo[k, i:e].all(): todo[k, i:e] = False; k += 1
        out.append((i + x0 - 1, j + z0 - 1, e + x0, k + z0))
    print(len(out), "holes in the floor filled"); return out

def bake(W):
    L = np.array(W.lights); LG = {}
    for k, l in enumerate(L): LG.setdefault((int(l[0] // 30), int(l[2] // 30)), []).append(k)
    AMB = np.array(W.ambient)
    def one(v):
        if v[7] == 0: return v[5]
        gx, gz = int(v[0] // 30), int(v[2] // 30); ids = [k for a in (-1, 0, 1) for b in (-1, 0, 1) for k in LG.get((gx + a, gz + b), ())]; e = AMB.copy()
        if ids and W.lit is not None: ids = [k for k in ids if W.lit(v, L[k])]
        if ids:
            l = L[ids]; d2 = ((l[:, :3] - np.array(v[:3])) ** 2 * (1, .35, 1)).sum(1); e += (l[:, 3:6] * (l[:, 6] / (1 + d2 / l[:, 7] ** 2) ** 1.7)[:, None]).sum(0)
        e = 255 * (1 - np.exp(-e / 190))                       # soft shoulder: pools glow without clipping
        k = v[7]; out = np.array(v[5][:3]) / 255 * (e * k * 1.18 + 255 * (1 - k)); return (*np.clip(out, 0, 255), 255)
    for c in W.chunks:                          # first of all, no vertex may be in two patches: it would be lit and lifted twice
        for m in c.m.values():
            m.patches = [([list(v) for v in vl], st) for vl, st in m.patches]
            for vl, _ in m.patches:
                for v in vl: v[5] = one(v)

def plane_under(P, H):
    """the flat piece of ground nearest to the real one under a chunk, nowhere above it: reflections are flipped about it"""
    x0, x1, z0, z1 = P[:, 0].min(), P[:, 0].max(), P[:, 2].min(), P[:, 2].max(); X, Z = [a.ravel() for a in np.meshgrid(np.linspace(x0, x1, 9), np.linspace(z0, z1, 9))]
    ox, oz = np.round((x0 + x1) / 2), np.round((z0 + z1) / 2); X = np.concatenate([X, P[:, 0]]); Z = np.concatenate([Z, P[:, 2]]); h = H(X, Z)
    s = np.linalg.lstsq(np.stack([np.ones_like(X), X - ox, Z - oz], 1), h, rcond=None)[0]; r = s[0] + s[1] * (X - ox) + s[2] * (Z - oz) - h
    return s[0] - max(0, np.percentile(r, 97)), s[1], s[2], ox, oz

def above(cz):
    """the same from the roofs, and from the air as high above the streets, for squares of 48 m"""
    W = _W; GH, GW = W.HM.shape; res = []; o = np.arange(2, 48, 8.8)
    for cx in range((W.CW + 1) // 2):
        X, Z = [a.ravel() for a in np.meshgrid(W.x0 + 48 * cx + o, W.z0 + 48 * cz + o)]; ok = (X < W.x0 + (GW - 1) * GS) & (Z < W.z0 + (GH - 1) * GS); X, Z = X[ok], Z[ok]; g = W.height(X, Z); y = np.where(W.OPEN[((Z - W.z0) / GS).astype(int), ((X - W.x0) / GS).astype(int)], g + 12, -99.0)
        for (a, b, c, d), t in W.tops.items(): m = (X > a) & (X < c) & (Z > b) & (Z < d); y[m] = np.maximum(y[m], (t if t > 0 else g[m] - t) + 3.6)
        m = y > -99; res.append(look(X[m, None].astype(np.float32), Z[m, None].astype(np.float32), y[m, None].astype(np.float32), 330))
    return np.array(res)

def see(cz):
    W = _W; NC = len(W.chunks); GH, GW = W.HM.shape; res = np.zeros((W.CW, NC), bool)
    for cx in range(W.CW):
        pts = [(W.x0 + (cx + a) * CELL, W.z0 + (cz + b) * CELL) for a in (0, .25, .5, .75, 1) for b in (0, .25, .5, .75, 1)]
        pts = [p for p in pts if 0 <= (p[0] - W.x0) / GS < GW - 1 and 0 <= (p[1] - W.z0) / GS < GH - 1 and W.OPEN[int((p[1] - W.z0) / GS), int((p[0] - W.x0) / GS)]]
        if not pts: continue
        P = np.array(pts, np.float32); X, Z = P[:, :1], P[:, 1:]; eye = W.height(X, Z).astype(np.float32) + 3.6
        if W.lift is not None: eye = eye + W.lift[((Z - W.z0) / GS).astype(np.int32), ((X - W.x0) / GS).astype(np.int32)]          # up on a bridge
        res[cx] = look(X, Z, eye)
    return res

def look(X, Z, eye, far=FAR):
    """the chunks that are seen all round from these eyes"""
    W = _W; NC = len(W.chunks); GH, GW = W.HM.shape; res = np.zeros(NC, bool); A = np.linspace(0, 2 * np.pi, 640, endpoint=False); ca, sa = np.cos(A).astype(np.float32), np.sin(A).astype(np.float32); steps = np.concatenate([np.arange(1, 60, 1.5), np.arange(60, far, 2.0)])
    if not len(X): return res
    top = np.full((len(X), len(A)), -9.0, np.float32)
    for d in steps:
        xi = ((X + ca * d - W.x0) / GS).astype(np.int32); zi = ((Z + sa * d - W.z0) / GS).astype(np.int32); ok = (xi >= 0) & (zi >= 0) & (xi < GW) & (zi < GH)
        xi = np.clip(xi, 0, GW - 1); zi = np.clip(zi, 0, GH - 1); vis = ok & ((W.PA[zi, xi] - eye) / d > top); ids = W.CM[zi, xi][vis]
        if len(ids): res[ids[ids >= 0]] = True
        top = np.where(ok, np.maximum(top, (W.HA[zi, xi] - eye) / d), top)
    return res

def write(W, path):
    global _W
    bake(W); H = W.height; pk = Packer(); chunk_rec, mesh_rec, glow_rec = [], [], []; GH, GW = W.HM.shape
    if not hasattr(W, "CM"): W.CM = np.full((GH, GW), -1, np.int32)
    PH = np.zeros((GH, GW), np.float32); raised = np.zeros((GH, GW), np.uint8) if not hasattr(W, "raised") else W.raised; given = hasattr(W, "raised"); blocks = W.CM.copy()
    for c in W.chunks:
        P = np.array([v[:3] for m in c.m.values() for p in m.patches for v in p[0]]); c.id = len(chunk_rec); a, bx, bz, ox, oz = plane_under(P, H) if c.name not in W.always else (0, 0, 0, *np.round((P.min(0) + P.max(0))[[0, 2]] / 2)); m0 = len(mesh_rec); org = np.array([ox, 0, oz])
        for (mat, det), m in c.m.items():       # which chunk, and what kind of ground, is where
            if mat not in GROUND or c.name in W.always or c.name in W.shown: continue
            if det == 2: continue                   # seen from afar only
            kind = {"walk": 1, "grass": 2}.get(mat, 0); paved = c.name in getattr(W, "paved", ()) and mat == "asph"        # floors as high as a pavement
            for vl, st in m.patches:
                for s in st:
                    for i0, i1, i2 in zip(s, s[1:], s[2:]):
                        T = (np.array([[vl[k][0], vl[k][2]] for k in (i0, i1, i2)]) - (W.x0, W.z0)) / GS; q0 = np.maximum(np.floor(T.min(0)).astype(int), 0); q1 = np.minimum(np.ceil(T.max(0)).astype(int), (GW, GH)); s_ = np.s_[q0[1]:q1[1], q0[0]:q1[0]]
                        if (q1 <= q0).any(): continue
                        W.CM[s_] = np.where(blocks[s_] < 0, c.id, W.CM[s_])
                        if kind == 1: PH[s_] = 9
                        if (kind or paved) and not given:
                            xx, zz = np.meshgrid(np.arange(q0[0], q1[0]) + .5, np.arange(q0[1], q1[1]) + .5); e = [(T[(k + 1) % 3][0] - T[k][0]) * (zz - T[k][1]) - (T[(k + 1) % 3][1] - T[k][1]) * (xx - T[k][0]) for k in range(3)]
                            e = np.array(e); raised[s_][(e.min(0) >= -1e-6) | (e.max(0) <= 1e-6)] = kind or 1
        for m in c.m.values():                  # up onto the hills
            for vl, _ in m.patches:
                hs = H(np.array([v[0] for v in vl]), np.array([v[2] for v in vl])) if c.name not in W.always else np.zeros(len(vl))
                for v, h in zip(vl, hs): v[1] += float(h)
        P = np.array([v[:3] for m in c.m.values() for p in m.patches for v in p[0]]); lo, hi = P.min(0), P.max(0); g = H(P[:, 0], P[:, 2]) if c.name not in W.always else np.zeros(len(P))
        F = 2 * (a + bx * (P[:, 0] - ox) + bz * (P[:, 2] - oz)) - P[:, 1]; flip = (float(F.min()), float(max(g.max(), F.max())))
        c.glows = [(x, y + float(H(x, z)), z, *r) for x, y, z, *r in c.glows]
        if len(c.glows): G = np.array([g[:3] for g in c.glows]); lo, hi = np.minimum(lo, G.min(0) - 1), np.maximum(hi, G.max(0) + 1)
        for (mat, det), m in sorted(c.m.items(), key=lambda t: (MAT[t[0][0]], t[0][1])):
            b0, bn = pk.mesh(m, org, SC); mesh_rec.append((MAT[mat], int(det), b0, bn))
        chunk_rec.append(((ox, a, oz), lo, hi, (bx, bz, *flip), m0, len(mesh_rec) - m0, len(glow_rec), len(c.glows))); glow_rec += c.glows

    # ---- what can be seen from where
    NC = len(W.chunks); NW = (NC + 31) // 32; W.CW, CH_ = int(np.ceil(GW * GS / CELL)), int(np.ceil(GH * GS / CELL))
    GX, GZ = np.meshgrid(W.x0 + (np.arange(GW) + .5) * GS, W.z0 + (np.arange(GH) + .5) * GS); G0 = H(GX, GZ).astype(np.float32)
    W.PA = G0 + np.maximum(PH, W.HM + (W.HM > 0) * 8); W.HA = G0 + np.where(W.HM > 0, W.HM - 4, -.4); _W = W
    with mp.Pool(4) as p: S = np.array(p.map(see, range(CH_), chunksize=1))
    for c in W.chunks:
        if c.name in W.always or c.name in W.shown: S[..., c.id] = True
    cnt = S.sum(2); print("visible chunks: mean %.0f, max %d of %d" % (cnt[cnt > 1].mean(), cnt.max(), NC))
    bits = np.zeros((CH_, W.CW, NW), np.uint32)
    for k in range(NC): bits[..., k // 32] |= S[..., k].astype(np.uint32) << np.uint32(k % 32)

    if hasattr(W, "tops"):
        with mp.Pool(4) as p: S = np.array(p.map(above, range((CH_ + 1) // 2), chunksize=1))
        for c in W.chunks:
            if c.name in W.always or c.name in W.shown or c.name in W.aloft: S[..., c.id] = True
        W.above = np.zeros((*S.shape[:2], NW), np.uint32); cnt = S.sum(2); print("from the roofs: mean %.0f, max %d" % (cnt.mean(), cnt.max()))
        for k in range(NC): W.above[..., k // 32] |= S[..., k].astype(np.uint32) << np.uint32(k % 32)
    pack(W, path, pk, chunk_rec, mesh_rec, glow_rec, bits, raised)

def pack(W, path, pk, chunk_rec, mesh_rec, glow_rec, bits, raised):
    H = W.height; GH, GW = raised.shape; CH_, CW, NW = bits.shape; NC = len(chunk_rec)
    # ---- colliders, in 32 m squares
    QW, QH = int(np.ceil(GW * GS / QC)) * len(getattr(W, "LEVELS", "1")), int(np.ceil(GH * GS / QC)); cells = [[] for _ in range(QW * QH)]; rects, circles = W.rects, W.circles
    def put(x0, z0, x1, z1, k):
        for a in range(max(0, int((z0 - 3 - W.z0) // QC)), min(QH - 1, int((z1 + 3 - W.z0) // QC)) + 1):
            for b in range(max(0, int((x0 - 3 - W.x0) // QC)), min(QW - 1, int((x1 + 3 - W.x0) // QC)) + 1): cells[a * QW + b].append(k)
    for k, r in enumerate(rects): put(*r, k)
    for k, (x, z, r) in enumerate(circles): r = max(0, r - 1); put(x - r, z - r, x + r, z + r, len(rects) + k)          # large ones reach into more squares
    start = np.cumsum([0] + [len(c) for c in cells]); flat = [k for c in cells for k in c]

    # ---- the hills, every 8 m, in 1/128 m; and for a track how far it is to the wall, every 4 m, in 1/4 m
    HW, HH = int(np.ceil(GW * GS / HC)) + 1, int(np.ceil(GH * GS / HC)) + 1; hx, hz = np.meshgrid(W.x0 + np.arange(HW) * HC, W.z0 + np.arange(HH) * HC); hs = np.round(H(hx, hz) * 128).astype(">i2")
    WW = WH = 0; wall = b""
    if W.wall is not None:
        WW, WH = int(np.ceil(GW * GS / 4)) + 1, int(np.ceil(GH * GS / 4)) + 1; hx, hz = np.meshgrid(W.x0 + np.arange(WW) * 4.0, W.z0 + np.arange(WH) * 4.0); wall = np.clip(np.round(W.wall(hx, hz) * 4), -127, 127).astype(np.int8).tobytes()

    sec = []
    sec.append(b"".join(struct.pack(">3f3f3f4fHHHH", *o, *a, *b, *r, m0, mn, g0, gn) for o, a, b, r, m0, mn, g0, gn in chunk_rec))
    sec.append(b"".join(struct.pack(">BBHHH", m, d, bn, b0 >> 16, b0 & 65535) for m, d, b0, bn in mesh_rec))
    sec.append(pk.batch_bytes()); sec.append(bytes(pk.verts)); sec.append(pk.idx_bytes())
    sec.append(b"".join(struct.pack(">4f3BB", x, y, z, s, *c, k) for x, y, z, c, s, k in glow_rec))
    sec.append(bits.astype(">u4").tobytes()); sec.append(b"".join(struct.pack(">4f", *r) for r in rects)); sec.append(b"".join(struct.pack(">3f", *c) for c in circles))
    sec.append(struct.pack(">%dH" % len(start), *start)); sec.append(struct.pack(">%dH" % len(flat), *flat)); sec.append(raised.tobytes() if W.wall is None else np.packbits(raised > 0).tobytes())        # with a wall there is only road and grass: a bit each
    sec.append(struct.pack(">%df" % (len(W.xs) + len(W.zs)), *W.xs, *W.zs)); sec.append(hs.tobytes()); sec.append(wall)
    if hasattr(W, "tops"):                  # 32767: no roof
        t = [W.tops.get(tuple(r)) for r in rects]; sec.append(struct.pack(">%dh" % len(t), *[32767 if v is None else round(v * 128) for v in t])); sec.append(W.above.astype(">u4").tobytes())
    head = [0x53523144, NC, len(mesh_rec), len(pk.batches), len(pk.verts) // 32, len(pk.idx), len(glow_rec), CW, CH_, NW, len(rects), len(circles), QW, QH, GW, GH, len(W.xs), len(W.zs), HW, HH, WW, WH]
    off = 4 * (len(head) + 2 + len(sec)); off = (off + 15) & ~15; offs = []; body = b""
    for s in sec: offs.append(off + len(body)); body += s + bytes(-len(s) % 16)
    h = struct.pack(">%dI2f%dI" % (len(head), len(sec)), *head, W.x0, W.z0, *offs); os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "wb").write(h + bytes(-len(h) % 16) + body)
    print(f"{NC} chunks, {len(mesh_rec)} meshes, {len(pk.batches)} batches, {pk.nv} vertices, {pk.nt} triangles, {len(W.lights)} lights, {len(h + body) // 1024} KB, ground {hs.min() / 128:.0f} to {hs.max() / 128:.0f} m")


def write_levels(W, path):
    """the same for a world on level ground with storeys. Every chunk has its floor (what it mirrors in) at c.floor and nothing is lifted; LEVELS: the height of
    each storey. The table of what can be seen has all storeys one after another, and so have the colliders, as many times farther east as the world is wide.
    EYES(level): the places a camera can be, x, y, z"""
    bake(W); pk = Packer(); chunk_rec, mesh_rec, glow_rec, tris = [], [], [], []; GW, GH = int((W.x1 - W.x0) / GS), int((W.z1 - W.z0) / GS)
    for c in W.chunks:
        c.id = len(chunk_rec); P = np.array([v[:3] for m in c.m.values() for p in m.patches for v in p[0]]); lo, hi = P.min(0), P.max(0); org = np.array([*np.round((lo + hi) / 2)]); org[1] = 0; m0 = len(mesh_rec)
        if len(c.glows): G = np.array([g[:3] for g in c.glows]); lo, hi = np.minimum(lo, G.min(0) - 1), np.maximum(hi, G.max(0) + 1)
        for (mat, det), m in sorted(c.m.items(), key=lambda t: (MAT[t[0][0]], t[0][1])):
            b0, bn = pk.mesh(m, org, SC); mesh_rec.append((MAT[mat], int(det), b0, bn))
            for vl, st in m.patches:
                for s in st if not hasattr(c, "host") else ():
                    for w, k in enumerate(zip(s, s[1:], s[2:])): k = k if not w & 1 else (k[1], k[0], k[2]); tris.append((*vl[k[0]][:3], *vl[k[1]][:3], *vl[k[2]][:3], c.id << 1 | (mat in ("barrier", "flat", "stone", "tiles"))))
        chunk_rec.append(((org[0], c.floor, org[2]), lo, hi, (0, 0, 2 * c.floor - hi[1], 2 * c.floor - lo[1]), m0, len(mesh_rec) - m0, len(glow_rec), len(c.glows))); glow_rec += c.glows

    # ---- what can be seen from where: rays, see tools/see_through.c
    NC = len(W.chunks); NW = (NC + 31) // 32; CW, CH_ = int(np.ceil(GW * GS / CELL)), int(np.ceil(GH * GS / CELL)); eyes = []
    for k in range(len(W.LEVELS)):
        for x, y, z in W.EYES(k):
            for a in {int((x - .5 - W.x0) / CELL), int((x + .5 - W.x0) / CELL)}:       # those on the edge of a square count for both
                for b in {int((z - .5 - W.z0) / CELL), int((z + .5 - W.z0) / CELL)}:
                    if 0 <= a < CW and 0 <= b < CH_: eyes.append((x, y, z, (k * CH_ + b) * CW + a))
    d = tempfile.mkdtemp(); tool = os.path.join(os.path.dirname(os.path.abspath(__file__)), "see_through.c"); subprocess.run(["gcc", "-O3", "-march=native", "-ffast-math", "-fopenmp", "-o", d + "/see", tool, "-lm"], check=True)
    t = np.zeros(len(tris), np.dtype([("v", "<f4", 9), ("f", "<i4")])); t["v"] = [q[:9] for q in tris]; t["f"] = [q[9] for q in tris]; t.tofile(d + "/tris"); e = np.zeros(len(eyes), np.dtype([("v", "<f4", 3), ("c", "<i4")])); e["v"] = [q[:3] for q in eyes]; e["c"] = [q[3] for q in eyes]; e.tofile(d + "/eyes")
    subprocess.run([d + "/see", d + "/tris", d + "/eyes", d + "/out", "700", str(CW * CH_ * len(W.LEVELS)), str(NC)], check=True); S = np.fromfile(d + "/out", np.uint8).reshape(CH_ * len(W.LEVELS), CW, NC) > 0; shutil.rmtree(d)
    cnt = S.sum(2); print("visible chunks: mean %.0f, max %d of %d" % (cnt[cnt > 0].mean(), cnt.max(), NC))
    for c in W.chunks:
        if c.name in W.always: S[..., c.id] = True
        if hasattr(c, "host"): S[..., c.id] = S[..., c.host.id]           # what is not always there hides nothing, and is seen with the square it stands in
    bits = np.zeros((*S.shape[:2], NW), np.uint32)
    for k in range(NC): bits[..., k // 32] |= S[..., k].astype(np.uint32) << np.uint32(k % 32)
    pack(W, path, pk, chunk_rec, mesh_rec, glow_rec, bits, np.zeros((GH, GW), np.uint8))
