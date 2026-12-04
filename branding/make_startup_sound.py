#!/usr/bin/env python3
"""
Ethereal startup sound - fully synthesized, reproducible, no samples.

Timeline (synced to the splash animation in Source/App/UI/SplashScreen.cpp):
  0.00-0.80 s  aura ring draws in   -> airy breath swell + soft Emaj9 pad fading in
  ~0.80 s      voice line completes -> glassy two-note chime ("bloom") + warm low body
  0.90-3.20 s  wordmark / rest      -> pad + chime decay through a stereo reverb tail

Output: branding/ethereal_startup.wav (48 kHz, 16-bit, stereo, peak -9 dBFS)
Usage:  python3 branding/make_startup_sound.py
"""
import os
import numpy as np
from scipy import signal
import soundfile as sf

SR = 48000
DUR = 3.2
BLOOM = 0.80                      # moment the logo "blooms"
N = int(SR * DUR)
t = np.arange(N) / SR
rng = np.random.default_rng(20261204)   # fixed seed -> identical file every run


def smoothstep(x):
    x = np.clip(x, 0.0, 1.0)
    return x * x * (3 - 2 * x)


def pan(mono, p):
    """Equal-power pan, p in [-1, 1]."""
    a = (p + 1) * np.pi / 4
    return np.stack([mono * np.cos(a), mono * np.sin(a)], axis=1)


def butter(x, kind, freq, order=2):
    sos = signal.butter(order, freq, btype=kind, fs=SR, output="sos")
    return signal.sosfiltfilt(sos, x, axis=0)


out = np.zeros((N, 2))

# ---------------------------------------------------------------- pad (Emaj9)
pad_env = smoothstep((t - 0.02) / (BLOOM + 0.1))                 # slow rise into the bloom
pad_env *= np.where(t < BLOOM + 0.1, 1.0, np.exp(-(t - BLOOM - 0.1) / 1.05))
notes = [(164.81, -0.45), (246.94, 0.35), (329.63, -0.15), (369.99, 0.55), (415.30, -0.6), (493.88, 0.2)]
pad = np.zeros((N, 2))
for i, (f, p) in enumerate(notes):
    voice = np.zeros(N)
    for cents in (-4.0, 3.5):                                     # gentle chorus detune
        fd = f * 2 ** (cents / 1200)
        ph = rng.uniform(0, 2 * np.pi)
        voice += np.sin(2 * np.pi * fd * t + ph) + 0.12 * np.sin(4 * np.pi * fd * t + ph)
    voice *= 1.0 / (1 + 0.35 * i)                                 # upper notes softer
    pad += pan(voice, p)
pad = butter(pad, "lowpass", 2400) * pad_env[:, None]
out += 0.055 * pad

# ---------------------------------------------------------------- air / breath swell
noise = rng.standard_normal((N, 2))
air = butter(noise, "bandpass", [1800, 9000])
air_env = np.where(t < BLOOM, ((t / BLOOM) ** 2.2), np.exp(-(t - BLOOM) / 0.22))
out += 0.030 * air * air_env[:, None]

# ---------------------------------------------------------------- glass chime at the bloom
def bell(f0, start, amp, p):
    tt = t - start
    on = tt >= 0
    tt = np.where(on, tt, 0.0)
    ratios = [1.0, 2.76, 5.40, 8.93]
    amps = [1.0, 0.32, 0.12, 0.05]
    decays = [1.5, 0.75, 0.36, 0.2]
    s = np.zeros(N)
    for r, a, d in zip(ratios, amps, decays):
        s += a * np.sin(2 * np.pi * f0 * r * tt) * np.exp(-tt / d)
    s *= smoothstep(tt / 0.004) * on                               # 4 ms soft attack, no click
    return pan(s * amp, p)

out += bell(987.77, BLOOM, 0.060, -0.25)                          # B5
out += bell(1318.51, BLOOM + 0.035, 0.040, 0.30)                  # E6, slight strum

# warm low body under the bloom (felt more than heard)
tt = np.clip(t - BLOOM, 0, None)
body = np.sin(2 * np.pi * 82.41 * tt) * smoothstep(tt / 0.03) * np.exp(-tt / 0.55) * (t >= BLOOM)
out += 0.07 * pan(body, 0.0)

# ---------------------------------------------------------------- stereo reverb (synthetic IR)
ir_len = int(SR * 2.6)
ti = np.arange(ir_len) / SR
ir = np.zeros((ir_len, 2))
for ch in range(2):
    n = rng.standard_normal(ir_len)
    lo = butter(n, "lowpass", 3500) * np.exp(-ti * 6.9 / 2.4)    # RT60 ~2.4 s
    hi = butter(n, "highpass", 3500) * np.exp(-ti * 6.9 / 1.1)   # highs die faster
    ir[:, ch] = lo + 0.5 * hi
predelay = int(0.022 * SR)
ir = np.vstack([np.zeros((predelay, 2)), ir])[:ir_len]
ir /= np.sqrt(np.sum(ir ** 2, axis=0, keepdims=True))
wet = np.stack([signal.fftconvolve(out[:, c], ir[:, c])[:N] for c in range(2)], axis=1)
mix = 0.70 * out + 0.55 * wet

# ---------------------------------------------------------------- master
mix = butter(mix, "highpass", 55)
mix = butter(mix, "lowpass", 15000)
fade = smoothstep((DUR - t) / 0.6)                                # gentle tail fade to silence
mix *= fade[:, None]
mix *= smoothstep(t / 0.01)[:, None]
peak = np.max(np.abs(mix))
mix *= (10 ** (-9 / 20)) / peak                                   # peak -9 dBFS: subtle, never startling

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "ethereal_startup.wav")
sf.write(path, mix.astype(np.float32), SR, subtype="PCM_16")
rms = 20 * np.log10(np.sqrt(np.mean(mix ** 2)))
print(f"wrote {path}: {DUR:.1f}s, peak -9.0 dBFS, RMS {rms:.1f} dBFS, {os.path.getsize(path)/1024:.0f} KB")
