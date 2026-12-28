#!/usr/bin/env python3
"""Synthesises every sound (numpy only). Writes assets/audio/*.wav. Loops are seamless."""
import os, wave
import numpy as np
import gen_engines
SR = 22050; OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "audio"); rng = np.random.default_rng(64)

def save(name, x, peak=.85, sr=SR):
    x = x / np.abs(x).max() * peak; w = wave.open(os.path.join(OUT, name + ".wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes((x * 32767).astype("<i2").tobytes()); w.close()
def spec(x, g): f = np.fft.rfftfreq(len(x), 1 / SR); return np.fft.irfft(np.fft.rfft(x) * g(f), len(x))
def lp(fc, n=2): return lambda f: 1 / np.sqrt(1 + (f / fc) ** (2 * n))
def hp(fc, n=2): return lambda f: 1 / np.sqrt(1 + (fc / np.maximum(f, 1e-3)) ** (2 * n))
def res(fc, q, g=1): return lambda f: g / np.sqrt(1 + (q * (f / fc - fc / np.maximum(f, 1e-3))) ** 2)

if __name__ == "__main__": print("engines:", gen_engines.write(os.path.join(OUT, "..", "data", "engines.bin")) // 1024, "KB")

n = SR; t = np.arange(n) / SR; wob = np.cumsum(spec(rng.standard_normal(n), lp(9)) * 1.0); wob -= np.linspace(0, wob[-1], n); wob /= np.abs(wob).max()
sq = sum(a * np.sin(2 * np.pi * round(f) * t + 5 * wob * f / 900) for f, a in ((870, 1), (1130, .6), (1745, .35), (2320, .14)))
save("skid", sq * (.7 + .3 * spec(rng.standard_normal(n), lp(25)) / .05 * .05) + 1.3 * spec(rng.standard_normal(n), lambda f: res(1200, .8)(f) * lp(4200)(f)), .7)
save("wind", spec(rng.standard_normal(SR * 2), lambda f: lp(520, 1)(f) * hp(70)(f)), .7)
n = int(SR * .55); t = np.arange(n) / SR
save("crash", spec(rng.standard_normal(n), lp(3800)) * np.exp(-t * 13) + .9 * np.sin(2 * np.pi * (95 * t - 40 * t * t)) * np.exp(-t * 11) + .35 * sum(np.sin(2 * np.pi * f * t) * np.exp(-t * d) for f, d in ((633, 18), (1270, 24), (2110, 30))))
save("nitro", spec(rng.standard_normal(SR), lambda f: hp(900)(f) * lp(6500)(f)) + .5 * spec(rng.standard_normal(SR), res(240, 1.5)), .7)
# ---- the turbo: its whistle, and what it lets go when the throttle shuts, which depends on its size
TAU = 2 * np.pi
one=lambda x: x/np.abs(x).max()
def moving(x,fc,q):
    """a band-pass whose pitch moves: a state-variable filter"""
    lo=bd=0.; y=np.empty(len(x)); g=2*np.sin(np.pi*np.minimum(fc,SR/6.5)/SR)
    for i in range(len(x)): lo+=g[i]*bd; bd+=g[i]*(x[i]-lo-bd/q); y[i]=bd
    return y
def fade(y,d): t=np.arange(len(y))/SR; return y*np.minimum((d-t)/.04,1)
def spool(seed=1):
    """the compressor: the shaft's whine, never quite steady, in a rush of air. One second, no seam"""
    r=np.random.default_rng(seed); n=SR; t=np.arange(n)/SR; w=spec(r.standard_normal(n),lp(7,2)); w=w/np.abs(w).max()
    ph=TAU*2400*t+1.6*w+.5*np.sin(TAU*11*t); am=1+.25*one(spec(r.standard_normal(n),lp(18)))
    tone=np.sin(ph)+.22*np.sin(2*ph+.4)+.10*np.sin(3*ph)
    side=.16*np.sin(ph*1.0+TAU*83*t)+.16*np.sin(ph-TAU*83*t)
    air=one(spec(r.standard_normal(n),lambda f:res(2600,1.1)(f)+.6*hp(4200)(f)*lp(9000)(f)))
    return one(am*(tone+side)*.55+1.25*air)
def small(seed=2):
    """a small turbo hands its air back to the intake: a short, soft pssh"""
    r=np.random.default_rng(seed); d=.34; t=np.arange(int(SR*d))/SR
    y=moving(r.standard_normal(len(t)),900+2600*np.exp(-t*11),.9)+.35*spec(r.standard_normal(len(t)),hp(3500))*np.exp(-t*24)
    return one(fade(y*np.minimum(t/.012,1)*np.exp(-t*11),d))
def medium(seed=3):
    """a blow-off valve into the open: it cracks open, rushes, and whistles down as the pressure goes"""
    r=np.random.default_rng(seed); d=.70; t=np.arange(int(SR*d))/SR; x=r.standard_normal(len(t)); p=np.exp(-t*5.2)
    y=one(moving(x,1300+3100*p,1.1))*1.0+.55*one(spec(x,lambda f:hp(3800)(f)*lp(9500)(f))*p)+.5*one(moving(r.standard_normal(len(t)),1050+1500*p,14))
    f=1050+1500*p; y+=.10*np.sin(TAU*np.cumsum(f)/SR+.6*np.cumsum(r.standard_normal(len(t)))/12)*p
    pop=np.exp(-t*160)*np.sin(TAU*210*t)*.7
    return one(fade((y*np.minimum(t/.004,1)*np.exp(-t*6.2)+pop*.5),d))
def surge(seed=4):
    """a big turbo: some air leaves with a hiss, the rest beats back through the wheel: stu-tu-tu-tu, slower and duller each time"""
    r=np.random.default_rng(seed); d=1.0; n=int(SR*d); t=np.arange(n)/SR; y=np.zeros(n)
    hiss=one(moving(r.standard_normal(n),1500+3000*np.exp(-t*7),1.0))*np.exp(-t*9)*.42*np.minimum(t/.004,1); at=.022; k=0
    while at<.86:
        gap=1/(25-13.5*min(1,at/.75)); i=int(at*SR); m=min(n-i,int(SR*gap*1.15)); q=np.arange(m)/SR; a=np.exp(-at*2.9)*r.uniform(.86,1.08); hi=np.exp(-at*1.3)
        f=(650+1500*hi*np.exp(-q*42))*r.uniform(.96,1.04)
        chirp=one(moving(r.standard_normal(m),f,3.2))+.42*np.sin(TAU*np.cumsum(f)/SR)*np.exp(-q*30)+.35*hi*one(spec(r.standard_normal(m),hp(3200)))*np.exp(-q*70)
        y[i:i+m]+=a*chirp*np.minimum(q/.0022,1)*np.exp(-q*(38+10*hi)); at+=gap*r.uniform(.97,1.03); k+=1
    return one(fade(y+hiss,d))
save("whistle", spool(), .98); save("pssh", small(), .98); save("blowoff", medium(), .98); save("flutter", surge(), .98)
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
F = np.fft.rfft(np.tanh(song * 1.1)); M = N * 2 // 3; M -= M % 8; x = np.fft.irfft(F[:M // 2 + 1], M); (x / np.abs(x).max() * .8 * 32767).astype(">i2").tofile(os.path.join(OUT, "..", "data", "radio.bin"))        # as the console has it in memory: src/sound.c reads it from the cartridge as it plays
print("sounds:", len(os.listdir(OUT)))
# ---- the pit crew: a wheel gun takes a nut, the hammering slows as it bites. With dice of its own, so that the others stay as they are
def gun(seed=9):
    r=np.random.default_rng(seed); d=.62; t=np.arange(int(SR*d))/SR; f=62-20*np.clip((t-.12)/.4,0,1); hit=np.exp(-np.mod(np.cumsum(f)/SR,1)*7)
    whine=.5*np.sin(TAU*np.cumsum(900+700*np.minimum(t/.08,1)-500*np.clip((t-.15)/.4,0,1))/SR); metal=sum(np.sin(TAU*q*t+q) for q in (1710,2630,3890))/3
    return one(fade((one(spec(r.standard_normal(len(t)),lambda q:res(2100,.9)(q)+.4*hp(4000)(q)))*(.25+hit)+metal*hit*.7+whine)*np.minimum(t/.01,1),d))
save("gun", gun(), .7)
# ---- the police: a siren that wails up and down in one seamless loop, at half the rate to save memory; and the scanner's call, two tones behind a click of static
def siren(d=2.4):
    n = int(round(SR // 2 * d / 16)) * 16; t = np.arange(n) / (SR / 2); u = t / (n / (SR / 2)); f = 640 + 560 * (.5 - .5 * np.cos(TAU * u ** .8)); ph = np.cumsum(f) / (SR / 2); ph *= round(ph[-1]) / ph[-1]
    return sum(g * np.sin(TAU * k * ph) for k, g in ((1, 1), (2, .45), (3, .30), (5, .10)))
save("siren", siren(), .8, SR // 2)
def scan(seed=11):
    r = np.random.default_rng(seed); n = int(SR * .46); t = np.arange(n) / SR; hiss = spec(r.standard_normal(n), lambda f: res(1700, .8)(f)) * (np.exp(-t * 30) + .7 * np.exp(-((t - .40) / .02) ** 2) + .10)
    return hiss / np.abs(hiss).max() * .5 + mix([(.05, note(1150, .13, k=3, h=(1, .5, .3))), (.19, note(860, .18, k=4, h=(1, .5, .3)))], .46)[:n]
save("scan", scan(), .6)
