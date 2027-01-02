#!/usr/bin/env python3
"""ab_compare.py <A> <B>: compares two folders written by ab_render, level matched, program by program.
Spectrum in thirds of an octave, harmonics and THD, envelope timing, pitch, modulation, and the null
(A minus B after level matching). SPDX-License-Identifier: AGPL-3.0-only"""
import sys
import numpy as np
SR = 48000
NAMES = [f"{b}-{p}" for b in range(1, 6) for p in range(1, 9)]
db = lambda x: 20 * np.log10(np.maximum(x, 1e-12))
def spec(x, pad=4):
    return np.abs(np.fft.rfft(x * np.blackman(len(x)), pad * len(x))), SR / (pad * len(x))
def thirds(x):
    # Bands with soft edges (a raised cosine on the octave scale): with hard ones a thin line near a border, 1 Hz off, looks like 30 dB.
    S, d = spec(x, 1); P = S ** 2; o = 3 * np.log2(np.maximum(np.arange(len(S)) * d, 1) / 1000)
    return np.array([10 * np.log10((P[m] * (.5 + .5 * np.cos(np.pi * (o[m] - k)))).sum() + 1e-20) for k in range(-14, 14) if (m := np.abs(o - k) < 1).any()])
def peak(x, near=None):
    S, d = spec(x)
    lo, hi = (int(near / 1.03 / d), int(near * 1.03 / d) + 2) if near else (int(30 / d), int(8000 / d))
    k = lo + int(np.argmax(S[lo:hi])); a, b, c = np.log(S[k - 1:k + 2] + 1e-20)
    return (k + 0.5 * (a - c) / (a - 2 * b + c)) * d, S[k]
def level(x):  # 5 ms rms
    n = len(x) // 240; return np.sqrt((x[:n * 240].reshape(n, 240) ** 2).mean(1))
def rise(x):   # ms from the key to 50 % of the first half second's maximum
    L = level(x[:SR // 2]); return 5.0 * np.argmax(L >= 0.5 * L.max())
def fall(x):   # ms to half the level at key-up
    L = level(x); below = np.nonzero(L < 0.5 * L[:2].mean())[0]; return 5.0 * below[0] if len(below) else np.inf
def wobble(x): # modulation: depth of the level's and of the spectral centre's movement
    L = level(x); F = [np.sum(S := np.abs(np.fft.rfft(x[i:i + 960] * np.hanning(960)))) and np.sum(S * np.arange(481)) / np.sum(S) * 50 for i in range(0, len(x) - 960, 480)]
    return db(L.max() / max(L.min(), 1e-9)), float(np.std(F))
worst = {}
def keep(k, v, n):
    if np.isfinite(v) and abs(v) > abs(worst.get(k, (0, ""))[0]): worst[k] = (v, n)
print("prog  level   null   thirds rms/max   pitch    THD A / B    harmonics max  attack A/B   release A/B   movement")
for n in NAMES:
    a, b = (np.fromfile(f"{d}/{n}.f32", "<f4").astype(float) for d in sys.argv[1:3])
    g = np.std(b[SR:]) / np.std(a[SR:]); b = b / g
    null = db(np.std((a - b)[SR:]) / np.std(a[SR:]))
    A, B = thirds(a[SR:]), thirds(b[SR:]); m = A > A.max() - 50; t = (B - A)[m]
    one = slice(int(4.1 * SR), int(4.5 * SR)); f, _ = peak(a[one]); fb, _ = peak(b[one], f); c = 1200 * np.log2(fb / f)
    ha = np.array([peak(a[one], f * k)[1] for k in range(1, 9) if f * k < 20000]); hb = np.array([peak(b[one], fb * k)[1] for k in range(1, 9) if f * k < 20000])
    ta, tb = (100 * np.sqrt((h[1:] ** 2).sum()) / h[0] for h in (ha, hb)); use = ha > ha[0] * 1e-2; dh = np.abs(db(hb / ha))[use].max()
    ra, rb = rise(a[4 * SR:]), rise(b[4 * SR:]); ua, ub = fall(a[int(5.5 * SR):]), fall(b[int(5.5 * SR):])
    w = slice(int(4.5 * SR), int(5.5 * SR)); wa, wb = wobble(a[w]), wobble(b[w])
    print(f"{n}  {db(g):+6.2f} {null:6.1f}   {np.sqrt((t**2).mean()):5.2f} {np.abs(t).max():5.2f}   {c:+6.2f} c  {ta:6.1f} {tb:6.1f} %   {dh:5.2f} dB   {ra:5.0f} {rb:5.0f}  {ua:6.0f} {ub:6.0f} ms  {wb[0]-wa[0]:+5.2f} dB {wb[1]-wa[1]:+6.1f} Hz")
    for k, v in (("level dB", db(g)), ("third of an octave, dB", np.abs(t).max()), ("pitch, cents", c), ("harmonic, dB", dh), ("attack, ms", rb - ra), ("release, ms", ub - ua if np.isfinite(ua + ub) else 0)): keep(k, v, n)
    keep("null, dB from 0 (least deep)", 0, n); worst["null"] = max(worst.get("null", (-999, "")), (null, n))
print("largest differences:", "; ".join(f"{k} {v:+.2f} ({n})" for k, (v, n) in worst.items() if n))
