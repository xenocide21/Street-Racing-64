#!/usr/bin/env python3
"""The horns, from recordings of real ones: tools/horns/*.mp3, all CC0 (public domain), by Joseph Sardin, https://bigsoundbank.com (the file's
name is the sound's number there). Makes assets/data/horns.bin, which src/sound.c reads, and with a file name as well a .wav of all of them to listen to.
  python3 tools/gen_horns.py [listen.wav]                (needs numpy and ffmpeg)
A car mostly has two horns, a low and a high one, that each go their own way: so do the layers here. Each horn is its start as recorded, then
a loop for as long as the button is held, and the end as recorded, with the echo of the place."""
import os, struct, subprocess, sys, wave
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); SR = 22050
A, N, X, TAIL = int(SR * .13), 9216, int(SR * .045), int(SR * .30)         # start, loop, the fade that closes the loop, end; the loop must not get shorter, see HORN in src/sound.c
# recording: from where to where it sounds, seconds, and its note, Hz
REC = {"0257": (.06, .40, 402.6), "0258": (.24, 1.38, 519.6), "0259": (.02, .20, 522.1), "0260": (.02, .24, 415.6), "0850": (4.40, 6.74, 499.6), "0968": (3.08, 3.44, 370.6),
       "0969": (1.46, 1.86, 392.8), "1828": (.04, .20, 412.5), "1827": (0, .3, 829), "2524": (.16, 6.24, 308.7), "2542": (.12, .84, 533), "2721": (.08, .46, 265.5), "3506": (.10, .78, 393.3), "3594": (.06, .66, 370.5)}
# in the order of src/sound.c: layers of recording, note in Hz, loudness
HORNS = [("KAZE", [("0968", 420, .8), ("0850", 500, 1)]), ("NORDEN", [("3594", 342, 1), ("0257", 428, .9)]), ("BRANNOCK", [("2524", 349, 1), ("3594", 437, .8)]),
         ("ORYX", [("3506", 393, 1), ("0259", 492, .8)]), ("HALCYON", [("2524", 311, 1), ("0968", 370, .9)]), ("WASP", [("0259", 570, 1)]), ("ALBARO", [("0260", 415, 1), ("0260", 498, .8)]),
         ("HOSHU", [("0258", 505, 1)]), ("STRAUBEN", [("3594", 392, 1), ("0969", 494, .55)]), ("GALLUCCI", [("1828", 345, .7), ("1828", 435, 1)]),
         ("TRUCK", [("2721", 265, 1), ("2721", 331, .7)]), ("BIG TRUCK", [("2721", 196, 1), ("2721", 233, .8), ("2721", 294, .6)]), ("AHOOGA", None), ("TRUMPET", [("1828", 392, 1)])]

def load(n): return np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-i", f"{HERE}/horns/{n}.mp3", "-ac", "1", "-ar", "88200", "-f", "f32le", "-"], capture_output=True, check=True).stdout, "<f4").astype(float)
RAW = {n: load(n) for n in REC}; HI = 88200
def spec(x): return np.abs(np.fft.rfft(x * np.hanning(len(x)), 1 << 19)), HI / (1 << 19)
def note(n):
    """the exact note of a recording: where its harmonics agree best"""
    a, b, f = REC[n]; m = RAW[n][int((a + .05) * HI):int((b - .02) * HI)]; F, d = spec(m); c = np.linspace(f * .985, f * 1.015, 1201)
    return c[np.argmax(sum(np.log(F[np.round(c * h / d).astype(int)] + 1e-4 * F.max()) for h in range(1, 11)))]
def at_speed(x, k, n):
    """n samples at SR of a HI recording played k times as fast, from its start; the top cut off first"""
    F = np.fft.rfft(x); fr = np.fft.rfftfreq(len(x), 1 / HI); F *= 1 / (1 + (fr * k / 9800) ** 16); y = np.fft.irfft(F, len(x)); at = np.arange(n) * HI / SR * k
    return np.interp(at, np.arange(len(y)), y, right=0)
def layer(n, f):
    a, b, _ = REC[n]; x = RAW[n]; own = note(n); f = round(f * N / SR) * SR / N; k = f / own            # whole turns in the loop, so that it closes
    i, j = int((a - .012) * HI), int((b - .015) * HI); need = A + N + X; body = x[i:j]; have = int(len(body) / k * SR / HI)
    y = at_speed(np.concatenate([body, np.zeros(2000)]), k, min(have, need))
    period = SR / f
    while len(y) < need:                            # too short: its steady part again and again, each time faded over at the same point of the wave
        lead = int(.085 * SR); r = len(y) - lead - X; r = int(round(int(r / period) * period)); z = np.concatenate([y, np.zeros(r)]); w = np.linspace(0, 1, X); e = len(y)
        z[e - X:e] = y[e - X:e] * np.cos(w * np.pi / 2) ** 2 + y[e - X - r:e - r] * np.sin(w * np.pi / 2) ** 2; z[e:e + r] = y[e - r:e] if r <= e else 0; y = z
    y = y[:need].copy(); w = np.sin(np.linspace(0, 1, X) * np.pi / 2) ** 2; y[A + N - X:A + N] = y[A + N - X:A + N] * (1 - w) + y[A - X:A] * w
    rest = x[j - int(.02 * HI):].copy(); q = int(.06 * HI)
    if n == "1828": rest[q:2 * q] *= np.linspace(1, 0, q); rest[2 * q:] = 0            # the next blast follows at once there
    t = at_speed(np.concatenate([rest, np.zeros(HI)]), k, TAIL); level = np.sqrt((y[A:A + N] ** 2).mean())
    return y[:A + N] / level, t / level
def horn(parts):
    if parts is None:       # it goes up and down by itself
        a, b, _ = REC["2542"]; y = at_speed(RAW["2542"][int((a - .02) * HI):int((b + .55) * HI)], 1, int(SR * 1.05)); return y * np.minimum(1, (len(y) - np.arange(len(y))) / 2500), np.zeros(0)
    L = [(layer(n, f), v) for n, f, v in parts]; y = sum(l[0] * v for l, v in L); t = sum(l[1] * v for l, v in L)
    t *= np.minimum(np.arange(TAIL) / (.008 * SR), 1) * np.minimum(1, (TAIL - np.arange(TAIL)) / (.12 * SR)); y[:60] *= np.arange(60) / 60; return y, t
out = []; head = b""; at = 0
for name, parts in HORNS:
    y, t = horn(parts); p = max(np.abs(y).max(), np.abs(t).max() if len(t) else 0); loud = np.sqrt((y[A:] ** 2).mean()); g = min(.97 / p, .30 / loud); loop = N if parts else 0
    s = (np.concatenate([y, t]) * g * 32767).astype(">i2"); s = np.concatenate([s, np.zeros(-len(s) % 8, ">i2")]); head += struct.pack(">4I", at, len(y), loop, len(s) - len(y)); at += len(s); out.append((name, s, len(y), loop))
    F = np.abs(np.fft.rfft(y[A:])) ** 2; fr = np.fft.rfftfreq(len(y) - A, 1 / SR); print(f"{name:10s} {len(s) * 2 // 1024} KB, peak {p * g:.2f}, loud {loud * g:.2f}, below 800 Hz {F[fr < 800].sum() / F.sum():.2f}, 2 to 5 kHz {F[(fr > 2000) & (fr < 5000)].sum() / F.sum():.2f}, above {F[fr > 5000].sum() / F.sum():.3f}")
open(os.path.join(HERE, "..", "assets", "data", "horns.bin"), "wb").write(head + b"".join(s.astype(">i2").tobytes() for _, s, _, _ in out))
CUCARACHA = [(1, .13), (1, .13), (1, .13), (1.335, .30), (1.682, .22)] ; CUCARACHA = CUCARACHA + CUCARACHA
def play(k, held):
    name, s, n, loop = out[k]; s = s.astype(float) / 32768; m = int(held * SR)
    if name == "TRUMPET":
        y = np.zeros(int(SR * 2.4)); at = 0
        for up, d in CUCARACHA:
            q = int(d * SR) - 500; i = np.arange(q) * up; i = np.where(i >= n, A + (i - A) % N, i); v = np.interp(i, np.arange(len(s)), s); v[-400:] *= np.linspace(1, 0, 400); y[at:at + q] += v; at += int(d * SR)
        return y
    if not loop: return s[:n]
    i = np.arange(m); i = np.where(i >= n, A + (i - A) % N, i); y = np.concatenate([s[i], np.zeros(len(s) - n)]); f = 500; y[m - f:m] *= np.linspace(1, 0, f); y[m - f:m - f + len(s) - n] += s[n:]; return y
if len(sys.argv) > 1:
    x = np.concatenate([np.concatenate(([play(k, .16), np.zeros(1500)] if out[k][3] and out[k][0] != "TRUMPET" else []) + [play(k, 1.0), np.zeros(SR * 2 // 3)]) for k in range(len(out))])
    w = wave.open(sys.argv[1], "wb"); w.setparams((1, 2, SR, 0, "NONE", "")); w.writeframes((x * 28000).astype("<i2").tobytes())
