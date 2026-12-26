#!/usr/bin/env python3
"""Render a game-mix preview of the revised boxer and rotary loops without compiling the ROM."""
import os
import sys
import wave
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_audio as ga

SR = ga.SR
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "audio-preview")
os.makedirs(OUT, exist_ok=True)

def read_wav(name):
    path = os.path.join(ga.OUT, name + ".wav")
    with wave.open(path, "rb") as f:
        return np.frombuffer(f.readframes(f.getnframes()), dtype="<i2").astype(np.float32) / 32768.0

def render(voice, name):
    duration = 12.5
    n = int(duration * SR)
    t = np.arange(n, dtype=np.float32) / SR
    # A brief dyno idle, a naturally aspirated pull and lift, then a boosted pull and lift.
    x = np.array([0, 1.8, 2.2, 4.4, 4.7, 5.3, 5.7, 6.0, 6.5, 8.5, 8.65, 9.2, 10.1, 12.5], dtype=np.float32)
    revs = np.array([950, 950, 1500, 6800, 6800, 1800, 1000, 950, 1600, 6800, 6800, 1600, 950, 950], dtype=np.float32)
    throttle = np.array([0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0], dtype=np.float32)
    boost = np.array([0, 0, 0, 0, 0, 0, 0, 0, .15, .78, .82, .12, 0, 0], dtype=np.float32)
    rpm = np.interp(t, x, revs)
    pedal = np.interp(t, x, throttle)
    turbo = np.interp(t, x, boost)

    # Match sound_car's three-loop crossfade and pitch tracking.
    bases = ga.ENGINE_RPM
    source = [ga.engine(voice, r).astype(np.float32) for r in bases]
    w0 = np.clip(1 - (rpm - 1900) / 1100, 0, 1)
    w2 = np.clip((rpm - 4300) / 1400, 0, 1)
    weights = (w0, 1 - np.maximum(w0, w2), w2)
    frame_t = np.arange(int(duration * 60) + 2, dtype=np.float32) / 60
    targets = np.interp(frame_t, x, throttle)
    loads = np.zeros_like(frame_t)
    for i in range(1, len(loads)):
        loads[i] = loads[i - 1] + (targets[i] - loads[i - 1]) * .25
    engine_load = np.interp(t, frame_t, loads)

    mix = np.zeros(n, dtype=np.float32)
    for k, loop in enumerate(source):
        phase = np.cumsum(rpm / bases[k], dtype=np.float64) % len(loop)
        sample = np.interp(phase, np.arange(len(loop) + 1), np.r_[loop, loop[0]])
        mix += sample * np.sqrt(weights[k]) * (.20 + .26 * engine_load)

    # The game's whistle sample carries both the tone and a quiet intake-air layer.
    whistle = read_wav("whistle")
    phase = np.cumsum((13000 + 11000 * turbo) / SR, dtype=np.float64) % len(whistle)
    wh_sample = np.interp(phase, np.arange(len(whistle) + 1), np.r_[whistle, whistle[0]])
    wh_level = np.where(turbo > .25, (turbo - .25) * .18 * .9, 0)
    mix += wh_sample * wh_level

    # High-boost lift-off uses the softer flutter take; its tail has four quiet falling whiffle pulses.
    blow = read_wav("flutter")
    at = int(8.65 * SR)
    gain = min(.28, .08 + .20 * .82 * .9)
    end = min(n, at + len(blow))
    mix[at:end] += blow[:end - at] * gain

    mix = np.clip(np.tanh(mix * 1.05), -.92, .92)
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path, "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(SR)
        f.writeframes((mix * 32767).astype("<i2").tobytes())
    print(path)

for voice, name in (
    ("four", "inline-four"),
    ("twin", "v-twin"),
    ("boxer", "boxer-four"),
    ("rotary", "rotary"),
    ("six", "v6"),
    ("v8", "v8"),
    ("ten", "v10"),
    ("twelve", "v12"),
):
    render(voice, name)
