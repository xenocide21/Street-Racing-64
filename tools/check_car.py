#!/usr/bin/env python3
"""Looks for holes in the vehicles: places where the nearest surface is seen from behind. The game does not draw
those, so one looks through the vehicle there. Reads what tools/gen_car.py wrote, needs only numpy.
  tools/check_car.py [picture folder] [vehicle numbers...]
Every vehicle is seen from 48 sides, also from below, as sold and with the shops' parts. Prints the share of holes in
percent, and with a folder writes the worst views: the car grey, holes red."""
import os, struct, sys
from multiprocessing import Pool
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
D = open(ROOT + "/assets/data/cars.bin", "rb").read(); BITS = open(ROOT + "/assets/data/carbits.bin", "rb").read()
H = struct.unpack(">12I", D[:48]); NCH = H[1]; OCH, OMR, OBA, OVE, OIX, PIECE = H[6:]
NAMES = [l.split("=")[0].strip() for l in open(ROOT + "/tools/gen_car.py") if l.startswith("    ") and "=dict(front=" in l]
SIZE, SPAN = 200, 6.4
CONFIGS = {"as sold": (0, ()), "far": (1, ()), "street kit": (0, (2, 4)), "wide body": (0, (3, 5, 6))}


def tris(model):
    """triangles in metres, corners anticlockwise from the front"""
    m0, mn = struct.unpack(">HH", D[OCH + model * 60 + 52:OCH + model * 60 + 56]); out = []
    V, X, G = (OVE, OIX, D) if model % 10 == 1 or model >= NCH - 3 else (model // 10 * PIECE, model // 10 * PIECE, BITS)
    for k in range(m0, m0 + mn):
        mat, _, bn, bh, bl = struct.unpack(">BBHHH", D[OMR + k * 8:OMR + k * 8 + 8])
        for b in range(bh << 16 | bl, (bh << 16 | bl) + bn):
            v, i, n, c = struct.unpack(">IIHH", D[OBA + b * 12:OBA + b * 12 + 12])
            P = [struct.unpack(">3h", G[V + (v + (j >> 1)) * 32 + (j & 1) * 8:][:6]) for j in range(n)]
            strip = []
            for x in struct.unpack(">%dH" % c, G[X + i * 2:X + (i + c) * 2]):
                if x & 0x8000: strip = []
                strip.append(x & 0x7fff)
                if len(strip) > 2: t = strip[-3:]; out.append([P[j] for j in (t if len(strip) & 1 else (t[1], t[0], t[2]))])
    return np.array(out, float) / 64


def vehicle(v, config):
    far, more = CONFIGS[config]; c = OCH + v * 10 * 60; T = [tris(v * 10 + far)] + [tris(v * 10 + m) for m in more]
    ax0, ax1, half = struct.unpack(">3f", D[c:c + 12]); rad, trike = struct.unpack(">HH", D[c + 56:c + 60]); rad /= 1000
    W = tris(NCH - 1); wide = 1 + (.25 if rad > .37 else 0); half += .075 if 3 in more else 0
    for w in range(3 if trike else 4):
        s = -1 if w & 1 else 1; o = ax1 if w > 1 else ax0; x = -.1 * wide if trike and w == 2 else half
        T.append(W * [s * wide, rad / .31, s * rad / .31] + [s * x, rad, o])
    return np.concatenate(T)


def look(T, yaw, pitch):
    """how deep each pixel is, and whether its nearest surface faces away"""
    cy, sy, cp, sp = np.cos(yaw), np.sin(yaw), np.cos(pitch), np.sin(pitch)
    R = np.array([[cy, 0, -sy], [-sy * sp, cp, -cy * sp], [sy * cp, sp, cy * cp]])          # right, up, towards the eye
    Q = (T - [0, .6, 0]) @ R.T; S = Q[..., :2] * SIZE / SPAN + SIZE / 2; Z = Q[..., 2]
    area = (S[:, 1, 0] - S[:, 0, 0]) * (S[:, 2, 1] - S[:, 0, 1]) - (S[:, 2, 0] - S[:, 0, 0]) * (S[:, 1, 1] - S[:, 0, 1])
    front, back = np.full((SIZE, SIZE), -99.), np.full((SIZE, SIZE), -99.)
    for t in range(len(T)):
        a = area[t]
        if abs(a) < 1e-6: continue
        lo = np.maximum(np.ceil(S[t].min(0)), 0).astype(int); hi = np.minimum(np.floor(S[t].max(0)), SIZE - 1).astype(int)
        if (hi < lo).any(): continue
        x, y = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1)); A, B, C = S[t]
        w0 = ((B[0] - x) * (C[1] - y) - (C[0] - x) * (B[1] - y)) / a; w1 = ((C[0] - x) * (A[1] - y) - (A[0] - x) * (C[1] - y)) / a; w2 = 1 - w0 - w1
        z = np.where((w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6), w0 * Z[t, 0] + w1 * Z[t, 1] + w2 * Z[t, 2], -99.)
        buf = front if a > 0 else back; s = buf[lo[1]:hi[1] + 1, lo[0]:hi[0] + 1]; np.maximum(s, z, out=s)
    return front, back > front + .035          # thin sheets, like lamps on the nose, lie closer than that


def check(v):
    out = []
    for config in CONFIGS:
        T = vehicle(v, config); worst, total, seen = (0, None, None), 0, 0
        for pitch in (-.9, -.35, -.06, .12, .4, 1.1):
            for k in range(8):
                f, h = look(T, k * np.pi / 4 + .2, pitch); n = int(h.sum()); total += n; seen += int(((f > -90) | h).sum())
                if n > worst[0]: worst = (n, (k, pitch), np.where(h[::-1, :, None], (255, 0, 0), np.where(f[::-1, :, None] > -90, np.clip(150 + f[::-1, :, None] * 40, 40, 255), 20)).astype(np.uint8))
        out.append((config, 100 * total / seen, worst))
    return v, out


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else None; which = [int(a) for a in sys.argv[2:]] or range((NCH - 3) // 10); bad = 0
    with Pool(4) as pool:
        for v, res in pool.imap(check, which):
            print("%2d %-11s" % (v, NAMES[v]), "  ".join("%s %.2f" % (c, p) for c, p, _ in res)); bad = max(bad, *(p for _, p, _ in res))
            for c, p, (n, at, img) in res:
                if out and n: open("%s/%02d-%s.ppm" % (out, v, c.replace(" ", "-")), "wb").write(b"P6 %d %d 255\n" % (SIZE, SIZE) + img.tobytes())
    print("worst: %.2f percent" % bad)
