"""The engines (tools/gen_audio.py calls this). Engines as pipes: every cylinder's puff goes down its own header, the headers of a bank meet in a collector, each bank has an exhaust, and the listener stands
nearer to one of them. Everything is circular, so a loop has no seam. numpy only."""
import os
import numpy as np
SR = 44100; OUT_SR = 22050; TAU = 2 * np.pi
# fire: when each cylinder fires, 0..1 of a cycle of `turns` crank turns; bank: which exhaust; head: header length (m) for each; near: how loud each bank is
# blow: ms the first burst takes to die; push: share of the slow push after it; steep: how far loud waves lean over in the pipe (the rasp)
# uneven: fixed difference between cylinders; rough: change from one firing to the next at idle; pipe: exhaust length m; muf: (Hz, q, gain) of silencer and body
# apart: how far apart in time the banks are heard; honk: the intake's own voice (Hz at low and high revs, gain); flip: it pulls while the exhaust pushes;
# brap: how hard each firing hits at idle; knock: a diesel's clatter; hiss: gas noise; cut: low-pass; rpms: the revs of the four loops
def even(n): return [i / n for i in range(n)]
ENGINES = {                       # the order of VOICE_ in src/garage.h
 "four":   dict(fire=even(4), bank=[0]*4, head=[.62,.78,.74,.58], near=[1], pipe=2.6, blow=1.5, push=.45, steep=.9, uneven=.16, rough=.22, muf=[(170,1.2,.9),(420,1.6,.9),(900,1.6,.8),(1900,1.8,.5)], honk=(330,520,.55), hiss=.30, cut=5200, rpms=(950,2200,4100,6700)),
 "boxer":  dict(apart=.5, fire=even(4), bank=[0,1,0,1], head=[.55,1.75,.62,1.95], near=[1,.9], pipe=2.9, blow=2.0, push=.6, steep=.8, uneven=.22, rough=.28, muf=[(115,1.2,1.2),(260,1.4,1.1),(560,1.6,.8),(1300,1.8,.4)], honk=(260,440,.7), hiss=.28, cut=4300, rpms=(850,2100,3900,6300)),
 "rotary": dict(turns=3, fire=even(6), bank=[0]*6, head=[.42,.5]*3, near=[1], pipe=2.2, blow=.75, push=.25, steep=1.6, uneven=.20, rough=.20, brap=[1,.92,.34,.97,.45,.22], muf=[(240,1.3,.7),(620,1.6,1.0),(1250,1.8,1.0),(2500,2,.6)], honk=(420,700,.4), hiss=.26, cut=7000, rpms=(1000,2500,4900,7900)),
 "v8":     dict(apart=.7, fire=even(8), bank=[0,1,1,0,1,0,0,1], head=[.8,.86,.92,.76,.84,.9,.8,.88], near=[1,.66], pipe=3.1, blow=2.3, push=.7, steep=.9, uneven=.16, rough=.30, muf=[(85,1.2,1.5),(170,1.3,1.2),(380,1.5,.9),(850,1.8,.6),(1700,2,.3)], honk=(240,400,.35), hiss=.28, cut=4200, rpms=(750,1900,3500,5900)),
 "six":    dict(fire=even(6), bank=[0,1,0,1,0,1], head=[.5,.56,.62,.52,.6,.55], near=[1,.82], pipe=2.7, blow=1.4, push=.4, steep=1.2, uneven=.15, rough=.18, muf=[(210,1.3,.9),(520,1.6,1.0),(1100,1.7,.9),(2300,2,.5)], honk=(300,560,.6), hiss=.28, cut=6000, rpms=(850,2200,4100,6900)),
 "twelve": dict(apart=.06, fire=even(12), bank=[(0,1)[i%2]+2*((i//2)%2) for i in range(12)], head=[.40+.012*((i*5)%12) for i in range(12)], near=[1,.80,.92,.74], pipe=1.9, blow=.85, push=.28, steep=2.0, uneven=.13, rough=.16, muf=[(260,1.2,.8),(620,1.5,1.0),(1250,1.6,1.1),(2600,1.8,.8)], honk=(330,640,.75), hiss=.26, cut=7800, rpms=(950,2700,5000,8000)),
 "diesel": dict(fire=even(6), bank=[0]*6, head=[.5,.6,.7,.7,.6,.5], near=[1], pipe=3.4, blow=3.0, push=.8, steep=.5, uneven=.17, rough=.12, muf=[(75,1.2,1.4),(150,1.3,1.2),(330,1.5,.7),(800,1.8,.4)], honk=(200,300,.2), hiss=.42, knock=.75, cut=4600, rpms=(700,1700,3000,4800)),
 "ten":    dict(apart=.06, fire=even(10), bank=[i%2 for i in range(10)], head=[.46+.018*((i*3)%10) for i in range(10)], near=[1,.76], pipe=1.75, blow=1.0, push=.32, steep=1.9, flip=-1, uneven=.12, rough=.18, muf=[(230,1.2,.9),(520,1.5,1.0),(1050,1.6,1.1),(2200,1.8,.8)], honk=(300,650,1.4), hiss=.26, cut=7600, rpms=(950,2600,4800,7700)),
 "twin":   dict(apart=1, fire=[0,.4375], bank=[0,1], head=[.95,.7], near=[1,.9], pipe=.9, blow=2.6, push=.6, steep=1.2, uneven=.08, rough=.20, muf=[(95,1.2,1.3),(210,1.3,1.1),(480,1.5,.9),(1150,1.7,.6),(2300,2,.35)], honk=(260,380,.3), hiss=.34, cut=5600, rpms=(900,2300,4400,7800)),
}
def fir(x, g): f = np.fft.rfftfreq(len(x), 1 / SR); return np.fft.irfft(np.fft.rfft(x) * g(f), len(x))
def bp(fc, q): return lambda f: 1 / (1 + 1j * q * (f / fc - fc / np.maximum(f, 1e-3)))
def loss(f, fc): return 1 / np.sqrt(1 + (f / fc) ** 2)
def unit(x): return x / max(1e-9, np.sqrt(np.mean(x ** 2)))
def loop(v, k, secs=1.2, load=1.0, seed=64):
    """loop k of the four; load 1 is an open throttle"""
    e = ENGINES[v]; rpm = e["rpms"][k]; r = np.random.default_rng(seed + k); turns = e.get("turns", 2); per = turns * 60 / rpm
    up = k / 3; cyc = max(2, int(round(secs / per))); n = int(round(cyc * per * OUT_SR / 8)) * 8 * (SR // OUT_SR); T = n / SR; per = T / cyc
    fires, banks = e["fire"], e["bank"]; nb = max(banks) + 1; m = len(fires); rough = e["rough"] * (1, .55, .35, .25)[k]
    fixed = 1 + e["uneven"] * np.random.default_rng(7).uniform(-1, 1, m); shift = np.random.default_rng(9).uniform(-1, 1, m) * .012 / m
    f = np.fft.rfftfreq(n, 1 / SR); w = -1j * TAU * f; t = np.arange(n) / SR; exh = []; flow = np.zeros(n); knock = np.zeros(n); suck = np.zeros(len(f), complex); slow = r.uniform(-1, 1, cyc)
    # one puff: a burst when the valve opens, then the push of the piston
    wide = per / turns * .5; blow = e["blow"] * 1e-3 * (1.25 - .45 * up); rise = 1.6e-4 + 2e-4 * (1 - up)
    puff = np.exp(-t / blow) * (1 - np.exp(-t / rise)) + e["push"] * np.where(t < wide, np.sin(np.pi * np.minimum(t / wide, 1)) ** 2, 0) * .5; P = np.fft.rfft(puff)
    ind = np.where(t < wide, np.sin(np.pi * np.minimum(t / wide, 1)), 0); I = np.fft.rfft(ind); c = 560 + 60 * up        # m/s in hot gas
    for b in range(nb):
        S = np.zeros(len(f), complex)
        for i in range(m):
            if banks[i] != b: continue
            tr = np.zeros(len(f), complex)
            for q in range(cyc):
                a = fixed[i] * (1 + rough * (.75 * r.uniform(-1, 1) + .35 * slow[q]))
                if k == 0 and "brap" in e: a *= e["brap"][i] if r.random() > .12 else .6
                at = (q + fires[i] + shift[i] + rough * .02 * r.uniform(-1, 1) / m) * per; tr += a * np.exp(w * at)
                knock[int(at * SR) % n] += a * r.uniform(.5, 1.4); suck += (.9 if b == 0 else .8) * a * np.exp(w * (at + per / turns))
            d = e["head"][i] / c; back = -.30 * loss(f, 2600) * .82 * np.exp(w * 2 * d); S += tr * np.exp(w * d) * loss(f, 5200) / (1 - back)
        x = np.fft.irfft(S * P, n); x -= x.mean(); x /= np.abs(x).max()
        # loud waves travel faster: their fronts lean over, which is the rasp of an engine that revs
        lean = e["steep"] * (.25 + .75 * up) * load * 1.5e-4; X = np.interp((t + lean * x) % T, np.r_[t, T], np.r_[x, x[0]])
        flow += np.maximum(X, 0) * e["near"][b] * .5; L = e["pipe"] * (1 + .13 * b * e.get('apart', .22)) / 500; back = -.55 * loss(f, 1500) * .62 * np.exp(w * 2 * L)
        exh.append(np.fft.rfft(X) * e["near"][b] * np.exp(w * (L + .0011 * b * e.get('apart', .22))) * loss(f, 6500) / (1 - back))
    Y = sum(exh); body = .32 + sum(g * (1 if fc < 700 else .55 + .75 * up) * bp(fc, q)(f) for fc, q, g in e["muf"])
    air = 1j * f / np.sqrt(f ** 2 + 900 ** 2) + .10            # the open end gives off high notes more easily than low ones
    y = unit(np.fft.irfft(Y * body * air, n))
    lo, hi, g = e["honk"]; fc = lo + (hi - lo) * up; y += e.get('flip', 1) * g * (.35 + .65 * up) * load * unit(np.fft.irfft(suck * I * bp(fc, 2.2)(f) * (1 + .35 * bp(fc * 2.1, 3)(f)), n))
    # gas noise comes in the same puffs, through the same pipes; a little of it never stops
    env = fir(flow, lambda q: loss(q, 1200)); env = np.maximum(env, 0); env /= env.max(); ns = r.standard_normal(n) * (env ** .8 + .10)
    y += e["hiss"] * (1 + .55 * up) * unit(fir(ns, lambda q: (bp(420, .7)(q) + .9 * bp(1500, .7)(q) + .35 * bp(3800, .9)(q)) * (.5 + .6 * body)))
    if "knock" in e:
        K = np.fft.rfft(knock); tk = np.exp(-t * 520) * (r.standard_normal(n) * .7 + np.sin(TAU * 1750 * t) + .8 * np.sin(TAU * 2650 * t) + .5 * np.sin(TAU * 3900 * t))
        y += e["knock"] * (1 - .55 * up) * unit(np.fft.irfft(K * np.fft.rfft(tk), n))
    # the street: the ground sends the sound back a moment later, and walls smear what is left
    ro = np.random.default_rng(3); tail = 1 + .24 * np.exp(w * .0031) * loss(f, 3500) + sum(.13 * ro.choice([-1, 1]) * np.exp(w * ro.uniform(.006, .034)) * loss(f, 2200) for _ in range(9))
    y = np.fft.irfft(np.fft.rfft(y) * tail * loss(f, e["cut"]) ** 2 / (1 + (45 / np.maximum(f, 1)) ** 4) ** .5 * (f < 10800), n)
    y = y / np.sqrt(np.mean(y ** 2)) * (.20, .28, .36, .40)[k]; y = np.tanh(y * (1 + .25 * up))        # a touch of the microphone giving in
    return np.fft.irfft(np.fft.rfft(y)[: n // 2 // (SR // OUT_SR) + 1], n // (SR // OUT_SR)) / (SR // OUT_SR)
def ear(f): return 1 / (1 + (220 / np.maximum(f, 1)) ** 2)
def level(y): f = np.fft.rfftfreq(len(y), 1 / OUT_SR); z = np.fft.irfft(np.fft.rfft(y) * ear(f), len(y)); y = y * .145 / np.sqrt(np.mean(z ** 2)); return np.tanh(y / .9) * .9

def write(path):
    """engines.bin: for each engine and loop its offset and length in samples and its revs, then the samples, all as loud as each other to the ear"""
    head, body, at = [], [], 0
    for v in ENGINES:
        for k in range(4):
            s = (level(loop(v, k)) * 32767).astype(">i2"); head += [at, len(s), ENGINES[v]["rpms"][k]]; body.append(s.tobytes()); at += len(s)
    open(path, "wb").write(np.array(head, ">u4").tobytes() + b"".join(body)); return at * 2
if __name__ == "__main__": print("engines:", write(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "data", "engines.bin")) // 1024, "KB")
