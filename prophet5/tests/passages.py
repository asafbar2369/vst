#!/usr/bin/env python3
"""passages.py <saved by the old version> <played by the new one>: the passages of vst3_host write and compare, as sound.
For a version whose circuits changed on purpose. Level, and every third of an octave within 50 dB of the loudest.
SPDX-License-Identifier: AGPL-3.0-only"""
import glob, os, sys
import numpy as np
SR = 48000
def thirds(x):
    # Bands with soft edges (a raised cosine on the octave scale): with hard ones a thin line near a border, 1 Hz off, looks like 30 dB.
    P = np.abs(np.fft.rfft(x * np.blackman(len(x)))) ** 2; o = 3 * np.log2(np.maximum(np.arange(len(P)) * SR / len(x), 1) / 1000)
    return np.array([10 * np.log10((P[m] * (.5 + .5 * np.cos(np.pi * (o[m] - k)))).sum() + 1e-20) for k in range(-14, 14) if (m := np.abs(o - k) < 1).any()])
rows = []
for f in sorted(glob.glob(sys.argv[2] + "/*.f32")):
    n = os.path.basename(f)[:-4]; a, b = (np.fromfile(f"{d}/{n}.f32", "<f4").astype(float) for d in sys.argv[1:3])
    if a.std() < 1e-6 or b.std() < 1e-6: rows.append((n, 0.0 if max(a.std(), b.std()) < 1e-6 else 99.0, 0.0, 0.0, np.array_equal(a, b))); continue
    A, B = thirds(a), thirds(b); m = A > A.max() - 50
    rows.append((n, 20 * np.log10(b.std() / a.std()), np.sqrt(((B - A)[m] ** 2).mean()), np.abs(B - A)[m].max(), np.array_equal(a, b)))
for n, l, r, t, same in sorted(rows, key=lambda r: -r[3]): print(f"{n:13s} level {l:+6.2f} dB   thirds of an octave: rms {r:5.2f}, at most {t:5.2f} dB{'   identical' if same else ''}")
t = np.array([r[3] for r in rows]); l = np.abs([r[1] for r in rows])
print(f"{len(rows)} passages: {sum(r[4] for r in rows)} identical bit for bit; level within {np.median(l):.2f} dB (median), {l.max():.2f} (worst); thirds of an octave within 0.5 dB in {(t <= .5).sum()}, within 1 dB in {(t <= 1).sum()}, worst {t.max():.2f} dB")
