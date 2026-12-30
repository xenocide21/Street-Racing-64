#!/usr/bin/env python3
"""Looks for holes in the vehicles: places where the nearest surface is seen from behind. The game does not draw
those, so one looks through the vehicle there. Reads what tools/gen_car.py wrote (tools/carfile.py), needs only numpy.
  tools/check_car.py [picture folder] [vehicle numbers...]
Every vehicle is seen from 48 sides, also from below, as sold and with the shops' parts. Prints the share of holes in
percent, and with a folder writes the worst views: the car grey, holes red."""
import os, sys
from multiprocessing import Pool
import numpy as np
import carfile as F
NAMES, SIZE, SPAN = F.names, 200, 6.4
PARTS = F.P; COUNT = lambda g: min([p for p in PARTS.values() if p > PARTS["PIECE_" + g]] or [F.NP]) - PARTS["PIECE_" + g]
CONFIGS = {"as sold": {}, "far": dict(far=True)}
for k in range(10): CONFIGS["kit %d" % k] = dict(front=k, rear=k, skirt=k, flare=k % 5, hood=k % 7, exhaust=k % 6, mirror=k % 3, wide=k // 4, **(dict(trunk=0) if k & 1 else {}), wing=k % 9, **(dict(roof=k) if k < 6 else {}))


def vehicle(v, config): return F.points(F.dressed(v, **CONFIGS[config]))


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
    out = sys.argv[1] if len(sys.argv) > 1 else None; which = [int(a) for a in sys.argv[2:]] or range(F.N); bad = 0
    with Pool(4) as pool:
        for v, res in pool.imap(check, which):
            print("%2d %-11s" % (v, NAMES[v]), "  ".join("%s %.2f" % (c, p) for c, p, _ in res if p > .02 or c == "as sold")); bad = max(bad, *(p for _, p, _ in res))
            for c, p, (n, at, img) in res:
                if out and n: open("%s/%02d-%s.ppm" % (out, v, c.replace(" ", "-")), "wb").write(b"P6 %d %d 255\n" % (SIZE, SIZE) + img.tobytes())
    print("worst: %.2f percent" % bad)
