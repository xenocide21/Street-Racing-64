"""Packs geometry into Tiny3D's vertex format: batches of up to 70 vertices with
their triangle strips, ready to be sent to the RSP. Shared by gen_city and gen_car."""
import struct
import numpy as np

MATS = ["road4", "road2", "asph", "xwalk", "bays", "walk", "grass", "water", "office", "glass", "apt", "brick", "conc",
        "shopa", "shopb", "shopc", "neona", "neonb", "boarda", "boardb", "barrier", "flat", "tree", "garage",
        "dealer", "body", "chroma", "bassline", "track", "kerb", "stand", "spona", "sponb", "sponc", "tuner",
        "paint", "window", "parts", "home", "banner",
        "cottage", "tiles", "stone", "pine", "peak", "vista", "vine", "lacquer", "owl", "barn", "hway", "signs", "ways",
        "apron", "terminal", "hangar", "airsigns", "plane", "park", "crate", "dirt", "rustbowl", "rally", "cuphall", "parking", "lamps", "carbon", "rimsa", "rimsb", "yardsign", "wares"]
MAT = {n: i for i, n in enumerate(MATS)}


def pack_normal(n):
    n = np.asarray(n, float); n = n / max(np.linalg.norm(n), 1e-9)
    x = max(-16, min(15, round(n[0] * 15.5))) & 31; y = max(-32, min(31, round(n[1] * 31.5))) & 63; z = max(-16, min(15, round(n[2] * 15.5))) & 31
    return x << 11 | y << 5 | z


class Mesh:
    """patches of (vertices, strips); vertex = (x, y, z, u, v, (r, g, b, a), normal)"""
    def __init__(self): self.patches = []

    def add(self, verts, strips): self.patches.append((verts, strips))

    def quad(self, a, b, c, d): self.add([a, b, c, d], [[0, 1, 3, 2]])     # counter-clockwise from the front

    def grid(self, rows):
        """rows of vertices; row k+1 lies behind row k as seen from the front, columns run left to right"""
        n = len(rows[0]); step = max(1, 40 // n - 1)
        for r in range(0, len(rows) - 1, step):
            part = rows[r:r + step + 1]; v = [p for row in part for p in row]
            self.add(v, [[k * n + i if s == 0 else (k + 1) * n + i for i in range(n) for s in (1, 0)] for k in range(len(part) - 1)])


class Packer:
    def __init__(self): self.verts = bytearray(); self.idx = []; self.batches = []; self.nv = self.nt = 0

    def mesh(self, m, origin, scale):
        first = len(self.batches); cur_v, cur_i = [], []
        def flush():
            nonlocal cur_v, cur_i
            if not cur_v: return
            if len(cur_v) & 1: cur_v.append(cur_v[-1])
            self.batches.append((len(self.verts) // 32, len(cur_v), len(self.idx), len(cur_i)))
            for a, b in zip(cur_v[::2], cur_v[1::2]):
                P = [[int(round((p[k] - origin[k]) * scale)) for k in range(3)] for p in (a, b)]
                N = [pack_normal(p[6]) if len(p) > 6 else 0 for p in (a, b)]
                T = [[max(-32768, min(32767, int(round(p[k] * 32)))) for k in (3, 4)] for p in (a, b)]
                C = [bytes(int(max(0, min(255, c))) for c in p[5]) for p in (a, b)]
                self.verts += struct.pack(">3hH3hH", *P[0], N[0], *P[1], N[1]) + C[0] + C[1] + struct.pack(">4h", *T[0], *T[1])
            self.idx += cur_i; self.nv += len(cur_v)
            while len(self.idx) & 3: self.idx.append(0)
            cur_v, cur_i = [], []
        for verts, strips in m.patches:
            ni = sum(len(s) for s in strips); nv = len(cur_v) + len(verts)
            if cur_v and (nv > 62 or len(cur_i) + ni > (70 - nv - 1) * 18 - 6): flush()
            b = len(cur_v); cur_v += verts
            assert len(cur_v) <= 62 and len(cur_i) + ni <= (69 - len(cur_v)) * 18 - 4, (len(verts), ni)
            for s in strips:
                cur_i += [b + s[0] | 0x8000] + [b + i for i in s[1:]]; self.nt += len(s) - 2
        flush()
        return first, len(self.batches) - first

    def batch_bytes(self): return b"".join(struct.pack(">IIHH", v, i, n, c) for v, n, i, c in self.batches)
    def idx_bytes(self): return struct.pack(">%dH" % len(self.idx), *self.idx)
