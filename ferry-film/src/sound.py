#!/usr/bin/env python3
"""Soundtrack for The Last Ferry, synthesised from the same clock as the picture.
Writes a 48 kHz stereo WAV: python3 sound.py out.wav"""
import sys, wave
import numpy as np

SR = 48000
DUR = 12.0
n = int(SR * DUR)
t = np.arange(n) / SR
rng = np.random.default_rng(503)

def smooth(a, b, x):
    u = np.clip((x - a) / (b - a), 0, 1)
    return u * u * (3 - 2 * u)

def onepole(x, fc):
    """Low-pass; fc may be a scalar or a per-sample array."""
    fc = np.broadcast_to(np.asarray(fc, dtype=float), x.shape)
    a = np.exp(-2 * np.pi * fc / SR)
    y = np.empty_like(x); s = 0.0
    for i in range(len(x)):
        s = a[i] * s + (1 - a[i]) * x[i]; y[i] = s
    return y

def lp(x, fc):  # vectorised fixed-cutoff low-pass via FFT
    X = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR)
    return np.fft.irfft(X / np.sqrt(1 + (f / fc) ** 4), len(x))

def bp(x, lo, hi):
    X = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR)
    g = 1 / np.sqrt(1 + (lo / np.maximum(f, 1)) ** 4) / np.sqrt(1 + (f / hi) ** 4)
    return np.fft.irfft(X * g, len(x))

def pan(x, p):  # p: 0 left .. 1 right, equal power
    p = np.broadcast_to(p, x.shape)
    return np.stack([x * np.cos(p * np.pi / 2), x * np.sin(p * np.pi / 2)])

def reverb(st, seconds=2.2, wet=.35):
    m = int(SR * seconds); k = np.arange(m) / SR
    out = []
    for ch in range(2):
        ir = rng.standard_normal(m) * np.exp(-k * 6.9 / seconds)
        ir = lp(ir, 3500); ir /= np.sqrt(np.sum(ir ** 2))
        out.append(np.fft.irfft(np.fft.rfft(st[ch], n + m) * np.fft.rfft(ir, n + m), n + m)[:n])
    return st * (1 - wet) + np.array(out) * wet

mix = np.zeros((2, n))

# --- Harbour bed: slow swell, water lapping at the pier, faint drizzle -------
swell = lp(rng.standard_normal(n), 180) * (0.6 + 0.4 * np.sin(2 * np.pi * t / 5.3))
mix += pan(swell * 0.10, 0.5)
lap = np.zeros(n); s0 = 0.3
while s0 < DUR:
    d = rng.uniform(.35, .7); i0 = int(s0 * SR); i1 = min(n, i0 + int(d * SR))
    k = np.arange(i1 - i0) / SR
    env = np.sin(np.pi * k / d) ** 2 * rng.uniform(.5, 1)
    lap[i0:i1] += env * rng.standard_normal(i1 - i0)
    s0 += rng.uniform(1.1, 2.4)
lap = bp(lap, 150, 1400)
mix += pan(lap * 0.07, 0.42)
ticks = np.zeros(n)
for i in rng.integers(0, n, 260):
    m = min(400, n - i); ticks[i:i + m] += rng.uniform(.2, 1) * np.exp(-np.arange(m) / 40) * rng.standard_normal(m)
ticks = bp(ticks, 2500, 9000)
mix += np.stack([ticks * .025, np.roll(ticks, 2311) * .025])

# --- Departing ferry engine: matches z = 50 + 14t + 2.3t^2, behind the breakwater from ~5.6 s
z = 50 + 14 * t + 2.3 * t * t
occl = 1 - 0.8 * smooth(5.2, 6.4, t)
g_out = (30 / z) * occl * (1 - smooth(6.6, 7.4, t))
f0 = 28.5
phase = 2 * np.pi * f0 * t
eng = sum(np.sin(h * phase + h * 0.7) / h ** 0.8 for h in range(1, 9))
eng *= 0.65 + 0.35 * np.sin(2 * np.pi * 6.1 * t) ** 2
eng += 0.25 * lp(rng.standard_normal(n), 300)
eng = onepole(eng, 900 * (50 / z) + 120)
panx = 0.6 + 0.3 * smooth(0, 6.5, t)
mix += pan(eng * g_out * 0.30, panx)

# --- Bicycle: tyre hiss through water and the freewheel ticking down to a stop
tIn, tStop, xStop, xStart, R = 3.4, 6.1, -.27, 2.1, .336
p = np.clip((t - tIn) / (tStop - tIn), 0, 1)
x = xStop + (xStart - xStop) * (1 - p) ** 2
v = np.where((t > tIn) & (t < tStop), 2 * (xStart - xStop) * (1 - p) / (tStop - tIn), 0.0)
wpan = np.clip(0.5 + x / 6 * 2.0 * 0.5, 0.05, 0.95)
hiss = bp(rng.standard_normal(n), 900, 6000) * (v / 1.75) ** 1.6
swish = bp(rng.standard_normal(n), 250, 2200) * (v / 1.75) * (0.55 + 0.45 * np.sin(2 * np.pi * np.cumsum(v / (2 * np.pi * R)) / SR * 2) ** 2)
mix += pan(hiss * 0.22 + swish * 0.18, wpan)
# Freewheel: 30 pawl clicks per wheel revolution.
rev = np.cumsum(v / (2 * np.pi * R)) / SR * 30
click_idx = np.nonzero(np.diff(np.floor(rev)) > 0)[0]
fw = np.zeros(n)
for i in click_idx:
    m = min(900, n - i); k = np.arange(m) / SR
    f = rng.uniform(3600, 4300)
    fw[i:i + m] += np.sin(2 * np.pi * f * k) * np.exp(-k * 1400) * rng.uniform(.7, 1.0)
mix += pan(fw * 0.22, wpan)
# Settle: a soft rubber squeak and a little bow wave lapping back.
i0 = int(6.08 * SR); m = int(.5 * SR); k = np.arange(m) / SR
settle = bp(rng.standard_normal(m), 200, 1200) * np.exp(-k * 7) * 0.25
mix[:, i0:i0 + m] += pan(settle, 0.45)

# --- The return: a long horn blast, then the engine growing closer
hz = 98.0; th = 8.75; dh = 2.3
hk = np.clip(t - th, 0, None)
henv = smooth(0, .25, hk) * (1 - smooth(dh - .5, dh, hk))
horn = sum(np.sin(2 * np.pi * hz * h * t + h) * (0.9 ** h) for h in range(1, 14))
horn += 0.6 * sum(np.sin(2 * np.pi * hz * 1.26 * h * t) * (0.85 ** h) for h in range(1, 8))
horn = lp(horn * henv, 1100) * 0.05
echo = np.roll(horn, int(1.35 * SR)) * 0.35
echo[:int(1.35 * SR)] = 0
mix += pan(horn, 0.45) + pan(echo, 0.65)
u = np.clip((t - 8.4) / 3.6, 0, 1)
z2 = 430 - 190 * (1 - (1 - u) ** 2)
g_in = (30 / z2) * smooth(8.6, 10.5, t)
eng2 = sum(np.sin(h * 2 * np.pi * 27.0 * t + h) / h ** 0.8 for h in range(1, 9))
eng2 *= 0.65 + 0.35 * np.sin(2 * np.pi * 5.9 * t) ** 2
eng2 = onepole(eng2 + 0.25 * lp(rng.standard_normal(n), 300), 900 * (50 / z2) + 120)
mix += pan(eng2 * g_in * 0.30, 0.44)

mix = reverb(mix, 2.4, 0.3)
mix *= smooth(0, .5, t) * (1 - smooth(11.55, 12.0, t))
mix = np.tanh(mix * 1.3) / 1.3
mix *= 0.89 / np.max(np.abs(mix))
pcm = (mix.T * 32767).astype('<i2')
with wave.open(sys.argv[1], 'wb') as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())
print(sys.argv[1], f'{DUR}s', 'clicks', len(click_idx))
