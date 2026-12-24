#!/usr/bin/env python3
"""Synthesises every sound (numpy only). Writes assets/audio/*.wav. Loops are seamless."""
import os, wave
import numpy as np
SR = 22050; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "audio"); rng = np.random.default_rng(64)

def save(name, x, peak=.85):
    x = x / np.abs(x).max() * peak; w = wave.open(os.path.join(OUT, name + ".wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype("<i2").tobytes()); w.close()
def spec(x, g): f = np.fft.rfftfreq(len(x), 1 / SR); return np.fft.irfft(np.fft.rfft(x) * g(f), len(x))
def lp(fc, n=2): return lambda f: 1 / np.sqrt(1 + (f / fc) ** (2 * n))
def hp(fc, n=2): return lambda f: 1 / np.sqrt(1 + (fc / np.maximum(f, 1e-3)) ** (2 * n))
def res(fc, q, g=1): return lambda f: g / np.sqrt(1 + (q * (f / fc - fc / np.maximum(f, 1e-3))) ** 2)

def engine(rpm, bright, rough):
    """a four-cylinder: one exhaust pulse per cylinder, each a little different, through exhaust and intake resonances"""
    cycles = max(2, int(round(1.1 * rpm / 120))); n = int(round(cycles * 120 / rpm * SR)); n -= n % 16; x = np.zeros(n); amp = np.array([1, .84, .95, .78]); per = n / cycles / 4
    t = np.arange(n)
    for k in range(cycles * 4):
        d = ((t - k * per - per * .03 * (k % 2)) % n) / SR; a = amp[k % 4] * (1 + rough * rng.uniform(-.12, .12))
        x += a * np.exp(-d * (420 + rpm * .10)) * np.minimum(d * 6000, 1)
    x -= x.mean(); nz = rng.standard_normal(n) * np.clip(np.interp(t % per, [0, per * .3, per], [1, .3, .15]), 0, 1); f = rpm / 30
    y = spec(x, lambda q: res(f * 1.0, 1.2, 1.1)(q) + res(190, 1.6, .9)(q) + res(430, 2.2, .55 + bright * .3)(q) + res(980, 2.5, .22 + bright * .35)(q) + res(2300, 2.5, .05 + bright * .16)(q))
    y = np.tanh(y / np.abs(y).max() * (1.7 + bright)); return spec(y + .05 * (1 + bright) * spec(nz, res(1500, 1)), lambda q: lp(5200)(q) * hp(45)(q))
save("engine_lo", engine(1600, .1, 1)); save("engine_mid", engine(3400, .5, .6)); save("engine_hi", engine(6200, 1, .4))

n = SR; t = np.arange(n) / SR; wob = np.cumsum(spec(rng.standard_normal(n), lp(9)) * 1.0); wob -= np.linspace(0, wob[-1], n); wob /= np.abs(wob).max()
sq = sum(a * np.sin(2 * np.pi * round(f) * t + 5 * wob * f / 900) for f, a in ((870, 1), (1130, .6), (1745, .35), (2320, .14)))
save("skid", sq * (.7 + .3 * spec(rng.standard_normal(n), lp(25)) / .05 * .05) + 1.3 * spec(rng.standard_normal(n), lambda f: res(1200, .8)(f) * lp(4200)(f)), .7)
save("wind", spec(rng.standard_normal(SR * 2), lambda f: lp(520, 1)(f) * hp(70)(f)), .7)
n = int(SR * .55); t = np.arange(n) / SR
save("crash", spec(rng.standard_normal(n), lp(3800)) * np.exp(-t * 13) + .9 * np.sin(2 * np.pi * (95 * t - 40 * t * t)) * np.exp(-t * 11) + .35 * sum(np.sin(2 * np.pi * f * t) * np.exp(-t * d) for f, d in ((633, 18), (1270, 24), (2110, 30))))
save("nitro", spec(rng.standard_normal(SR), lambda f: hp(900)(f) * lp(6500)(f)) + .5 * spec(rng.standard_normal(SR), res(240, 1.5)), .7)
n = int(SR * .16); t = np.arange(n) / SR; save("shift", spec(rng.standard_normal(n), lambda f: lp(2600)(f)) * np.exp(-t * 38) + .6 * np.sin(2 * np.pi * 120 * t) * np.exp(-t * 30), .6)
print("sounds:", len(os.listdir(OUT)))
