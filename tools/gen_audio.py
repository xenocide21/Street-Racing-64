#!/usr/bin/env python3
"""Synthesises every sound (numpy only). Writes assets/audio/*.wav. Loops are seamless."""
import os, wave
import numpy as np
SR = 22050; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "audio"); rng = np.random.default_rng(64)

def save(name, x, peak=.85, sr=SR):
    x = x / np.abs(x).max() * peak; w = wave.open(os.path.join(OUT, name + ".wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes((x * 32767).astype("<i2").tobytes()); w.close()
def spec(x, g): f = np.fft.rfftfreq(len(x), 1 / SR); return np.fft.irfft(np.fft.rfft(x) * g(f), len(x))
def lp(fc, n=2): return lambda f: 1 / np.sqrt(1 + (f / fc) ** (2 * n))
def hp(fc, n=2): return lambda f: 1 / np.sqrt(1 + (fc / np.maximum(f, 1e-3)) ** (2 * n))
def res(fc, q, g=1): return lambda f: g / np.sqrt(1 + (q * (f / fc - fc / np.maximum(f, 1e-3))) ** 2)

# ---- engines. A voice is how the exhaust pulses of one four-stroke cycle (720 degrees) follow each other, and the pipes they go through.
# pulses: when each comes, 0 to 1, and how strong; late: seconds the marked ones come later, through longer pipes;
# decay: how soon a pulse dies; pipes: resonances (Hz, sharpness, gain, more gain at high revs); cut: low-pass
ENGINE_RPM = (1600, 3400, 6200)
def even(n, amps): return [(k / n, amps[k % len(amps)], False) for k in range(n)]
VOICES = {                              # the order of VOICE_ in src/garage.h
    # a four in a row
    "four": dict(pulses=even(4, (1, .93, .98, .90)), decay=1.0, pipes=((145, 1.6, .7, 0), (390, 2.0, .72, .22), (920, 2.4, .32, .34), (2050, 2.6, .09, .22)), body=1.0, noise=.035, cut=5600),
    # a boxer four with unequal headers: one bank arrives late and weaker, so the pulses come in pairs: the rumble
    "boxer": dict(pulses=[(0, 1, False), (.25, .92, True), (.5, .62, False), (.75, .55, True)], late=.0034, decay=.8, pipes=((95, 1.6, 1.1, 0), (165, 1.8, 1, 0), (340, 2.4, .6, .2), (760, 2.5, .22, .22), (1700, 2.5, .04, .10)), body=.7, noise=.05, cut=4200),
    # a rotary: short hard pulses, two a turn, nothing below them and a buzz above; it stumbles at idle
    "rotary": dict(pulses=[(0, 1, False), (.25, .68, False), (.5, .92, False), (.75, .58, False)], decay=2.6, pipes=((165, 1.7, .55, 0), (520, 2.0, .75, .18), (1150, 2.6, .82, .38), (2100, 3, .52, .42), (3600, 3, .22, .38)), body=.68, noise=.035, cut=7800, brap=.68, drive=1.55),
    # a cross-plane V8: even at the crank, but each side's pipe gets its four pulses unevenly (L R R L R L L R)
    "v8": dict(pulses=[(k / 8, 1 if side == "L" else .36, side == "R") for k, side in enumerate("LRRLRLLR")], late=.0013, decay=.55, pipes=((72, 1.5, 1.5, 0), (128, 1.7, 1.2, 0), (255, 2.2, .7, .15), (560, 2.5, .28, .25), (1350, 2.5, .05, .14)), body=.35, noise=.06, cut=3900, drive=1.25),
    # six in a row, or a flat six: smooth, with a rasp when it revs
    "six": dict(pulses=even(6, (1, .96, .98, .94, .98, .95)), decay=1.15, pipes=((120, 1.6, .72, 0), (245, 1.9, .78, .12), (560, 2.3, .62, .32), (1320, 2.6, .30, .42), (2780, 2.7, .08, .24)), body=1.0, noise=.035, cut=6500),
    # an Italian twelve: a scream
    "twelve": dict(pulses=even(12, (1, .97, .98, .95, .99, .96)), decay=1.35, pipes=((300, 1.7, .42, 0), (650, 2.0, .58, .24), (1320, 2.3, .62, .46), (2680, 2.5, .34, .52), (4150, 2.7, .12, .26)), body=1.05, noise=.03, cut=8400),
    # a big diesel: slow heavy pulses and a clatter
    "diesel": dict(pulses=even(6, (1, .8, .93, .76, .97, .83)), decay=.6, pipes=((68, 1.5, 1.5, 0), (120, 1.7, 1, 0), (300, 2.2, .45, .1), (900, 2.4, .2, .1)), body=.7, noise=.30, cut=4600, drive=1.3),
    # a V10: ten pulses that come in five close pairs, so there is a growl under the howl
    "ten": dict(pulses=even(10, (1, .96, .98, .94, .99, .95)), decay=1.2, pipes=((180, 1.7, .58, 0), (420, 2.0, .72, .30), (980, 2.3, .66, .5), (2260, 2.5, .28, .5), (3700, 2.7, .10, .28)), body=.95, noise=.035, cut=7600, drive=1.15),
    # a motorbike's V-twin: two hard bangs, then a gap
    "twin": dict(pulses=[(0, 1, False), (.375, .86, False)], decay=.9, pipes=((78, 1.6, 1.0, 0), (160, 1.8, 1.15, .05), (330, 2.1, .85, .16), (720, 2.4, .42, .30), (1560, 2.6, .18, .32), (2850, 2.7, .05, .18)), body=.62, noise=.035, cut=5200, drive=1.35)}

def engine(voice, rpm):
    """one seamless loop of a whole number of cycles"""
    v = VOICES[voice]; r = np.random.default_rng(64 + rpm); bright = {1600: .1, 3400: .5, 6200: 1}[rpm]; rough = {1600: 1, 3400: .6, 6200: .4}[rpm]
    cycles = max(2, int(round(.8 * rpm / 120))); n = int(round(cycles * 120 / rpm * SR)); n -= n % 16; x = np.zeros(n); nz = np.zeros(n); per = n / cycles; t = np.arange(n); hiss = r.standard_normal(n)
    for c in range(cycles):
        for p, (at, a, late) in enumerate(v["pulses"]):
            d = ((t - (c + at) * per) / SR - (min(v.get("late", 0), 12 / rpm) if late else 0)) % (n / SR); a *= 1 + rough * r.uniform(-.12, .12)
            if rpm == 1600 and "brap" in v and (c * len(v["pulses"]) + p) % 4 == 3: a *= 1 - v["brap"] * .72
            x += a * np.exp(-d * (420 + rpm * .10) * v["decay"]) * np.minimum(d * 6000, 1); nz += a * hiss * np.exp(-d * 260)
    x -= x.mean(); f = rpm / 120 * len(v["pulses"])
    deep = {1600: .22, 3400: .5, 6200: .8}[rpm]          # little of the lowest note at low revs: small speakers cannot play it, and it would drown the rest
    y = spec(x, lambda q: res(f, 1.2, v["body"] * deep)(q) + sum(res(p, s, g + bright * more)(q) for p, s, g, more in v["pipes"]))
    y = np.tanh(y / np.abs(y).max() * (1.7 + bright) * v.get("drive", 1)); y /= np.abs(y).max()
    nz = spec(nz, res(1900 if voice == "diesel" else 1500, 1)); return spec(y + v["noise"] * (1 + bright) * nz, lambda q: lp(v["cut"])(q) * hp(55 if rpm < 6000 else 70)(q))

def engines():
    """assets/data/engines.bin: for each voice and speed its offset and length in samples, then the samples, all as loud as each other to the ear"""
    ear = lambda f: 1 / (1 + (220 / np.maximum(f, 1)) ** 2); head, body, at = [], [], 0
    for voice in VOICES:
        for rpm in ENGINE_RPM:
            y = engine(voice, rpm); y *= .145 / np.sqrt(np.mean(spec(y, ear) ** 2)); y = np.tanh(y / .9) * .9; s = (y * 32767).astype(">i2")
            head += [at, len(s)]; body.append(s.tobytes()); at += len(s)
    open(os.path.join(OUT, "..", "data", "engines.bin"), "wb").write(np.array(head, ">u4").tobytes() + b"".join(body)); return at * 2
if __name__ == "__main__": print("engines:", engines() // 1024, "KB")

n = SR; t = np.arange(n) / SR; wob = np.cumsum(spec(rng.standard_normal(n), lp(9)) * 1.0); wob -= np.linspace(0, wob[-1], n); wob /= np.abs(wob).max()
sq = sum(a * np.sin(2 * np.pi * round(f) * t + 5 * wob * f / 900) for f, a in ((870, 1), (1130, .6), (1745, .35), (2320, .14)))
save("skid", sq * (.7 + .3 * spec(rng.standard_normal(n), lp(25)) / .05 * .05) + 1.3 * spec(rng.standard_normal(n), lambda f: res(1200, .8)(f) * lp(4200)(f)), .7)
save("wind", spec(rng.standard_normal(SR * 2), lambda f: lp(520, 1)(f) * hp(70)(f)), .7)
n = int(SR * .55); t = np.arange(n) / SR
save("crash", spec(rng.standard_normal(n), lp(3800)) * np.exp(-t * 13) + .9 * np.sin(2 * np.pi * (95 * t - 40 * t * t)) * np.exp(-t * 11) + .35 * sum(np.sin(2 * np.pi * f * t) * np.exp(-t * d) for f, d in ((633, 18), (1270, 24), (2110, 30))))
save("nitro", spec(rng.standard_normal(SR), lambda f: hp(900)(f) * lp(6500)(f)) + .5 * spec(rng.standard_normal(SR), res(240, 1.5)), .7)
# the turbo: its whistle, and what blows off when the throttle shuts; the big one flutters as well
n = SR // 2; t = np.arange(n) / SR; air = spec(rng.standard_normal(n), lambda f: hp(900)(f) * lp(7800)(f)); save("whistle", np.sin(2 * np.pi * 3000 * t + .6 * np.sin(2 * np.pi * 14 * t)) + .35 * np.sin(2 * np.pi * 4500 * t) + .38 * spec(rng.standard_normal(n), res(3000, 9)) + .12 * air, .6)
def blowoff(d, k, flutter):
    t = np.arange(int(SR * d)) / SR; air = rng.standard_normal(len(t)); w = np.exp(-t * 9)
    y = spec(air, lambda f: hp(1500)(f) * lp(8500)(f)) * w + 1.3 * spec(air, res(1300, 1.4)) * (1 - w) * np.exp(-t * 3)
    y *= np.minimum(t / .006, 1) * np.exp(-t * k)
    # A small, falling series of air chirps after the main release: a soft whiffle, not another blast.
    for at, f, amp in ((.11, 2100, .12), (.16, 1770, .095), (.21, 1480, .07), (.26, 1230, .045)):
        q = np.maximum(t - at, 0); env = (t >= at) * np.minimum(q / .003, 1) * np.exp(-q * 32)
        y += amp * np.sin(2 * np.pi * (f * q - 130 * q * q)) * env
    return y * (1 - flutter * (.5 - .5 * np.cos(2 * np.pi * (30 * t - 14 * t * t))) * np.minimum(t / .05, 1)) * np.minimum((d - t) / .03, 1)
save("blowoff", blowoff(.42, 8, 0), .8); save("flutter", blowoff(.62, 5, .92), .8)
n = int(SR * .16); t = np.arange(n) / SR; save("shift", spec(rng.standard_normal(n), lambda f: lp(2600)(f)) * np.exp(-t * 38) + .6 * np.sin(2 * np.pi * 120 * t) * np.exp(-t * 30), .6)
# ---- race and menu sounds
def note(f, d, a=.004, k=5, h=(1, .4, .18)):
    t = np.arange(int(SR * d)) / SR; return sum(g * np.sin(2 * np.pi * f * (i + 1) * t) for i, g in enumerate(h)) * np.minimum(t / a, 1) * np.exp(-t * k) * np.minimum((d - t) / .01, 1)
def mix(parts, d):
    x = np.zeros(int(SR * d))
    for at, y in parts: i = int(SR * at); y = y[:len(x) - i]; x[i:i + len(y)] += y
    return x
save("count", note(520, .30, k=6, h=(1, .5, .3, .15)), .6); save("go", note(1040, .7, k=3.5, h=(1, .5, .3, .15)), .7)
save("check", mix([(0, note(1320, .12, k=12)), (.07, note(1980, .35, k=9))], .42), .5)
save("move", note(880, .06, k=40), .35); save("no", mix([(0, note(196, .12, k=9, h=(1, .7, .5, .4))), (.12, note(165, .2, k=9, h=(1, .7, .5, .4)))], .32), .5)
# a purchase: a ratchet, then coins
rat = mix([(k * .035, spec(rng.standard_normal(500), lambda f: hp(1800)(f)) * np.exp(-np.arange(500) / 60)) for k in range(5)], .2)
save("buy", mix([(0, rat / np.abs(rat).max() * .8), (.17, note(2093, .4, k=9)), (.24, note(2637, .5, k=8))], .75), .6)
saw = (1, .5, .33, .25, .2, .16); save("win", mix([(0, note(523, .16, k=4, h=saw)), (.13, note(659, .16, k=4, h=saw)), (.26, note(784, .16, k=4, h=saw)), (.39, note(1047, .8, k=2.6, h=saw)), (.39, note(784, .8, k=2.6, h=saw)), (.39, note(659, .8, k=2.6, h=saw))], 1.2), .7)
save("lose", mix([(0, note(392, .22, k=4, h=saw)), (.18, note(330, .22, k=4, h=saw)), (.36, note(262, .7, k=3, h=saw))], 1.1), .6)
# ---- the car stereo: eight bars of night-drive house at 122 bpm, one seamless loop, kept at 14.7 kHz to save memory
beat = 60 / 122; step = beat / 4; N = int(round(32 * beat * SR / 12)) * 12; song = np.zeros(N)
def put(at, y, g):
    i = int(at * SR) % N; idx = (i + np.arange(len(y))) % N; np.add.at(song, idx, y * g)
def tone(f, d, cut, k, det=.004):
    t = np.arange(int(SR * d)) / SR; x = sum(((f * m * t + p) % 1) * 2 - 1 for m, p in ((1, 0), (1 + det, .3), (1 - det, .6))); y = np.fft.irfft(np.fft.rfft(x, len(x) * 2) * lp(cut)(np.fft.rfftfreq(len(x) * 2, 1 / SR)))[:len(x)]
    return y * np.minimum(t / .004, 1) * np.exp(-t * k) * np.minimum((d - t) / .01, 1)
hz = lambda n: 440 * 2 ** ((n - 69) / 12); t = np.arange(int(SR * .3)) / SR
kick = np.sin(2 * np.pi * (48 * t + 9 * (1 - np.exp(-t * 28)))) * np.exp(-t * 9); t2 = np.arange(int(SR * .2)) / SR
clap = spec(rng.standard_normal(len(t2)), lambda f: res(1500, 1.2)(f) * hp(700)(f)) * (np.exp(-t2 * 22) + .6 * np.exp(-((t2 - .02) / .004) ** 2)); clap /= np.abs(clap).max()
hat = lambda k: (lambda x: x / np.abs(x).max())(spec(rng.standard_normal(2600), hp(5200)) * np.exp(-np.arange(2600) / SR * k))
CH = [(45, (57, 60, 64, 67)), (41, (57, 60, 65, 69)), (48, (55, 60, 64, 67)), (43, (55, 59, 62, 67))] * 2
for bar, (root, chord) in enumerate(CH):
    b0 = bar * 4 * beat
    for q in range(4): put(b0 + q * beat, kick, 1.0); put(b0 + (q + .5) * beat, hat(26), .20)
    for q in (1, 3): put(b0 + q * beat, clap, .42)
    for q in range(16):
        if q % 4 == 3 or q % 8 == 6: put(b0 + q * step, hat(70), .10)
        if q % 4 != 0: put(b0 + q * step, tone(hz(root - 12 + (12 if q in (7, 14) else 0)), step * .95, 420, 5), .36)
        n = chord[(q * 3 + bar) % 4] + (12 if (q + bar) % 5 == 0 else 0); put(b0 + q * step, tone(hz(n + 12), step * 1.8, 1500 + 160 * bar, 9), .085)
    for n in chord: put(b0 + 1.5 * step, tone(hz(n), step * 5, 1300, 3.2), .10); put(b0 + 9.5 * step, tone(hz(n), step * 5, 1300, 3.2), .10)
F = np.fft.rfft(np.tanh(song * 1.1)); M = N * 2 // 3; M -= M % 2; save("radio", np.fft.irfft(F[:M // 2 + 1], M), .8, SR * 2 // 3)
print("sounds:", len(os.listdir(OUT)))
