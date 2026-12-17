#!/usr/bin/env python3
"""Measured comparison of a render against a reference recording of a real D-50.

    python3 ab_compare.py REFERENCE TEST [--name LABEL] [--json out.json] [--plot out.png]
                          [--f0 HZ] [--release SEC] [--window T0 T1]

REFERENCE is the hardware recording, TEST the engine's render of the same patch, notes,
velocity and controllers (tools/la_render or the plug-in). Any format libsndfile reads (WAV,
FLAC, AIFF, MP3). Both are converted to the reference's rate, aligned on their onsets and
loudness-matched before the timbre metrics, so a level difference is reported once, on its own.

Reported, each with the TEST minus REFERENCE difference:
  level        RMS and K-weighted loudness (ITU-R BS.1770, ungated) of the active region
  spectrum     1/6-octave long-term spectrum after loudness matching: mean and worst band, dB
  tuning       cross-correlation of the two log-frequency spectra: offset in cents (a wrong sample
               rate or pitch law moves the whole spectrum by one factor)
  harmonics    levels of harmonics 1..16 relative to the fundamental, when --f0 is given; over
               the whole note, or only from T0 to T1 seconds after the onset with --window
  envelope     5 ms RMS envelope: time to peak, 10-90 % attack, decay to -10 / -20 dB, and the
               mean absolute dB difference of the aligned envelopes
  centroid     power-weighted spectral centroid over time: mean (weighted by frame energy) and
               the largest difference
  pitch        f0 track (when --f0 is given): median offset and vibrato depth, cents
  stereo       inter-channel correlation and side/mid ratio
  tail         decay rate of the last part (reverb/release), dB per second, and its T60

A recording has a noise floor (hiss, hum, codec noise) where a render is silent. It is measured
on the reference before its onset (at least 25 ms of lead-in are needed; without them nothing is
left out), and everything that would compare that noise with the render's silence is left out:
spectrum bands less than 10 dB above the lead-in's spectrum, envelope frames less than 10 dB
above its level (the test envelope is floored there too), and centroid frames more than 40 dB
under either peak. What was left out is reported (noise_floor_db, bands_dropped).

Nothing here decides "same" or "different": the numbers go into the comparison report, with
the listening result next to them.
"""
import argparse
import json
import math
import sys

import numpy as np
import soundfile as sf
from scipy import signal


def load(path, rate=None):
    x, sr = sf.read(path, always_2d=True, dtype="float64")
    if x.shape[1] == 1:
        x = np.repeat(x, 2, axis=1)
    x = x[:, :2]
    if rate and sr != rate:
        g = math.gcd(int(rate), int(sr))
        x = signal.resample_poly(x, int(rate) // g, int(sr) // g, axis=0)
        sr = rate
    return x, sr


def onset(mono, sr, thresh_db=-40.0):
    env = np.abs(mono)
    peak = env.max() if env.size else 0.0
    if peak <= 0:
        return 0
    idx = np.flatnonzero(env > peak * 10 ** (thresh_db / 20))
    return int(idx[0]) if idx.size else 0


def rms_envelope(mono, sr, frame_ms=5.0):
    n = max(1, int(sr * frame_ms / 1000))
    frames = len(mono) // n
    if frames == 0:
        return np.zeros(0)
    e = np.sqrt(np.mean(mono[: frames * n].reshape(frames, n) ** 2, axis=1) + 1e-20)
    return 20 * np.log10(e)


def k_weighted_loudness(x, sr):
    # ITU-R BS.1770 K-weighting (pre-filter shelf + RLB high-pass), ungated mean square.
    def biquad(b, a, y):
        return signal.lfilter(b, a, y, axis=0)
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / sr)
    vh = 10 ** (g / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    b = [(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0]
    a = [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    y = biquad(b, a, x)
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / sr)
    a = [1, 2 * (k * k - 1) / (1 + k / q + k * k), (1 - k / q + k * k) / (1 + k / q + k * k)]
    y = biquad([1, -2, 1], a, y)
    ms = np.mean(y ** 2, axis=0).sum()
    return -0.691 + 10 * math.log10(ms + 1e-20)


def band_spectrum(mono, sr, fmin=40.0, fmax=None, per_octave=6):
    fmax = fmax or sr / 2 * 0.95
    f, p = signal.welch(mono, sr, nperseg=min(len(mono), 8192), scaling="spectrum")
    edges = fmin * 2 ** (np.arange(0, per_octave * math.log2(fmax / fmin) + 1) / per_octave)
    centres, levels = [], []
    for lo, hi in zip(edges[:-1], edges[1:]):
        m = (f >= lo) & (f < hi)
        if m.any():
            centres.append(math.sqrt(lo * hi))
            levels.append(10 * math.log10(p[m].sum() + 1e-30))
    return np.array(centres), np.array(levels)


def log_spectrum(mono, sr, fmin=50.0, fmax=None, cents_step=1.0):
    fmax = fmax or sr / 2 * 0.9
    f, p = signal.welch(mono, sr, nperseg=min(len(mono), 32768))
    grid = fmin * 2 ** (np.arange(0, 1200 * math.log2(fmax / fmin), cents_step) / 1200)
    return np.log10(np.interp(grid, f, p) + 1e-30)


def tuning_offset_cents(a, b, sr, max_cents=200):
    la, lb = log_spectrum(a, sr), log_spectrum(b, sr)
    la, lb = la - la.mean(), lb - lb.mean()
    best, best_c = None, -1e30
    for lag in range(-max_cents, max_cents + 1):
        if lag >= 0:
            c = np.dot(la[lag:], lb[: len(lb) - lag])
        else:
            c = np.dot(la[: lag], lb[-lag:])
        if c > best_c:
            best_c, best = c, lag
    # la[j + lag] lines up with lb[j]: a test spectrum `lag` cents above the reference's.
    return float(best)


def harmonics(mono, sr, f0, count=16, search_cents=40.0):
    """Levels of harmonics 1..count re the fundamental: the spectral peak within +-search_cents
    of each multiple of f0, so a few cents of detune or vibrato do not read as a missing harmonic."""
    n = len(mono)
    if n < 16:
        return np.zeros(1)
    w = np.blackman(n)
    size = 1 << int(math.ceil(math.log2(n * 4)))
    mag = np.abs(np.fft.rfft((mono - mono.mean()) * w, size))
    freqs = np.fft.rfftfreq(size, 1 / sr)
    k = 2 ** (search_cents / 1200)
    out = []
    for h in range(1, count + 1):
        f = f0 * h
        if f * k >= sr / 2:
            break
        band = (freqs >= f / k) & (freqs <= f * k)
        out.append(mag[band].max() if band.any() else 0.0)
    out = np.array(out)
    return 20 * np.log10(out / (out[0] + 1e-30) + 1e-12)


def f0_track(mono, sr, f0, hop_ms=10.0, win_ms=80.0):
    hop, win = int(sr * hop_ms / 1000), int(sr * win_ms / 1000)
    track = []
    grid = f0 * 2 ** (np.linspace(-100, 100, 401) / 1200)
    t = np.arange(win) / sr
    basis = np.exp(-2j * math.pi * np.outer(grid, t)) * np.hanning(win)
    for s in range(0, len(mono) - win, hop):
        seg = mono[s: s + win]
        if np.sqrt(np.mean(seg ** 2)) < 1e-4:
            continue
        mags = np.abs(basis @ seg)
        track.append(grid[int(np.argmax(mags))])
    return np.array(track)


def envelope_times(env_db, frame_ms=5.0):
    if env_db.size == 0:
        return {}
    pk = int(np.argmax(env_db))
    peak = env_db[pk]
    lin = 10 ** (env_db / 20)
    lp = 10 ** (peak / 20)
    def first(cond, start=0):
        idx = np.flatnonzero(cond[start:])
        return (int(idx[0]) + start) if idx.size else None
    a10, a90 = first(lin >= 0.1 * lp), first(lin >= 0.9 * lp)
    d10, d20 = first(env_db <= peak - 10, pk), first(env_db <= peak - 20, pk)
    ms = lambda i: None if i is None else i * frame_ms
    return {
        "time_to_peak_ms": ms(pk),
        "attack_10_90_ms": None if a10 is None or a90 is None else (a90 - a10) * frame_ms,
        "decay_to_-10dB_ms": None if d10 is None else (d10 - pk) * frame_ms,
        "decay_to_-20dB_ms": None if d20 is None else (d20 - pk) * frame_ms,
    }


def centroid_track(mono, sr, noise=None):
    """Per-frame power-weighted spectral centroid and frame energy. With `noise` (a lead-in of the
    same recording), its mean power per bin is subtracted first, so hiss does not lift the centroid."""
    f, t, s = signal.stft(mono, sr, nperseg=2048, noverlap=1536)
    pw = np.abs(s) ** 2
    if noise is not None and noise.size >= 2048:
        _, _, sn = signal.stft(noise, sr, nperseg=2048, noverlap=1536)
        pw = np.maximum(pw - (np.abs(sn) ** 2).mean(axis=1)[:, None], 0.0)
    tot = pw.sum(axis=0)
    c = (f[:, None] * pw).sum(axis=0) / (tot + 1e-30)
    return c, tot


def lead_in(mono, sr, onset_at, guard_ms=5.0, min_ms=25.0):
    """The recording before its onset, less a guard: its noise floor, or nothing if too short."""
    end = onset_at - int(sr * guard_ms / 1000)
    return mono[:end] if end >= int(sr * min_ms / 1000) else mono[:0]


def tail_decay(env_db, frame_ms=5.0, start_frac=0.6):
    n = env_db.size
    s = int(n * start_frac)
    seg = env_db[s:]
    seg = seg[seg > env_db.max() - 80]
    if seg.size < 10:
        return None
    t = np.arange(seg.size) * frame_ms / 1000
    slope = np.polyfit(t, seg, 1)[0]
    return float(slope)


def stereo(x):
    l, r = x[:, 0], x[:, 1]
    corr = float(np.corrcoef(l, r)[0, 1]) if np.std(l) > 0 and np.std(r) > 0 else 1.0
    mid, side = (l + r) / 2, (l - r) / 2
    ratio = 10 * math.log10((np.mean(side ** 2) + 1e-20) / (np.mean(mid ** 2) + 1e-20))
    return corr, ratio


def compare(ref_path, test_path, f0=None, release=None, window=None):
    ref, sr = load(ref_path)
    tst, _ = load(test_path, sr)
    rm, tm = ref.mean(axis=1), tst.mean(axis=1)
    o1, o2 = onset(rm, sr), onset(tm, sr)
    noise = lead_in(rm, sr, o1)
    n = min(len(rm) - o1, len(tm) - o2)
    ref, tst = ref[o1: o1 + n], tst[o2: o2 + n]
    rm, tm = rm[o1: o1 + n], tm[o2: o2 + n]
    out = {"rate": sr, "aligned_seconds": n / sr}

    r_rms, t_rms = math.sqrt(np.mean(rm ** 2)), math.sqrt(np.mean(tm ** 2))
    out["level"] = {
        "rms_diff_db": 20 * math.log10((t_rms + 1e-20) / (r_rms + 1e-20)),
        "loudness_diff_lu": k_weighted_loudness(tst, sr) - k_weighted_loudness(ref, sr),
    }
    g = r_rms / (t_rms + 1e-20)
    tst, tm = tst * g, tm * g

    c, lr = band_spectrum(rm, sr)
    _, lt = band_spectrum(tm, sr)
    d = lt - lr
    keep = lr > lr.max() - 60
    er, et = rms_envelope(rm, sr), rms_envelope(tm, sr)
    floor = -300.0
    if noise.size:
        # The lead-in was measured before loudness matching; so was er.
        floor = float(np.median(rms_envelope(noise, sr)))
    if noise.size >= 512:
        # Average power per band of the lead-in, the same scale as the note's.
        cq, lq = band_spectrum(noise, sr)
        lq = np.interp(c, cq, lq) if cq.size else np.full_like(lr, -300.0)
        above = lr > lq + 10.0
        out["bands_dropped"] = int(np.sum(keep & ~above))
        keep &= above
    if not keep.any():
        keep = lr > lr.max() - 60
    out["spectrum"] = {
        "mean_abs_band_diff_db": float(np.mean(np.abs(d[keep]))),
        "worst_band_hz": float(c[keep][np.argmax(np.abs(d[keep]))]),
        "worst_band_diff_db": float(d[keep][np.argmax(np.abs(d[keep]))]),
        "bands": [[float(a), float(b)] for a, b in zip(c[keep], d[keep])],
    }
    out["tuning_offset_cents"] = tuning_offset_cents(tm, rm, sr)

    m = min(er.size, et.size)
    out["noise_floor_db"] = (floor - float(er.max())) if floor > -300.0 else None
    active = (er[:m] > er.max() - 50) & (er[:m] > floor + 10.0)
    out["envelope"] = {
        "reference": envelope_times(er),
        "test": envelope_times(et),
        "mean_abs_diff_db": float(np.mean(np.abs(np.maximum(et[:m], floor)[active] - er[:m][active]))) if active.any() else None,
    }
    (cr, wr), (ct, wt) = centroid_track(rm, sr, noise), centroid_track(tm, sr)
    k = min(cr.size, ct.size)
    both = (wr[:k] > wr.max() * 1e-4) & (wt[:k] > wt.max() * 1e-4) if k else np.zeros(0, bool)
    wmean = lambda c, w: float(np.sum(c * w) / np.sum(w)) if np.sum(w) > 0 else None
    out["centroid"] = {
        "reference_mean_hz": wmean(cr[:k][both], wr[:k][both]) if both.any() else None,
        "test_mean_hz": wmean(ct[:k][both], wt[:k][both]) if both.any() else None,
        "largest_diff_hz": float(np.max(np.abs(ct[:k][both] - cr[:k][both]))) if both.any() else None,
    }
    if f0:
        if window:
            a0, a1 = int(window[0] * sr), int(window[1] * sr)
            hr, ht = harmonics(rm[a0:a1], sr, f0), harmonics(tm[a0:a1], sr, f0)
            out["harmonics_window_s"] = list(window)
        else:
            hr, ht = harmonics(rm, sr, f0), harmonics(tm, sr, f0)
        h = min(hr.size, ht.size)
        out["harmonics_db_re_fundamental"] = {"reference": hr[:h].round(2).tolist(), "test": ht[:h].round(2).tolist(),
                                              "diff": (ht[:h] - hr[:h]).round(2).tolist()}
        tr, tt = f0_track(rm, sr, f0), f0_track(tm, sr, f0)
        if tr.size and tt.size:
            cents = lambda a: 1200 * np.log2(a / f0)
            out["pitch"] = {"reference_median_cents": float(np.median(cents(tr))), "test_median_cents": float(np.median(cents(tt))),
                            "reference_vibrato_cents_pp": float(np.ptp(cents(tr))), "test_vibrato_cents_pp": float(np.ptp(cents(tt)))}
    sr_corr, sr_side = stereo(ref)
    st_corr, st_side = stereo(tst)
    out["stereo"] = {"reference_correlation": sr_corr, "test_correlation": st_corr,
                     "reference_side_mid_db": sr_side, "test_side_mid_db": st_side}
    start = (release / out["aligned_seconds"]) if release else 0.6
    out["tail"] = {"reference_db_per_s": tail_decay(er, start_frac=start), "test_db_per_s": tail_decay(et, start_frac=start)}
    for key in ("reference_db_per_s", "test_db_per_s"):
        v = out["tail"][key]
        out["tail"][key.replace("db_per_s", "t60_s")] = (-60.0 / v) if v and v < 0 else None
    return out, (rm, tm, sr, er, et, c, lr, lt)


def plot(path, title, data):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("matplotlib not installed: no plot", file=sys.stderr)
        return
    rm, tm, sr, er, et, c, lr, lt = data
    fig, ax = plt.subplots(2, 1, figsize=(9, 7))
    ax[0].semilogx(c, lr, label="reference")
    ax[0].semilogx(c, lt, label="test")
    ax[0].set_xlabel("Hz"); ax[0].set_ylabel("dB (1/6 octave)"); ax[0].legend(); ax[0].set_title(title)
    t = np.arange(er.size) * 0.005
    ax[1].plot(t, er, label="reference")
    ax[1].plot(np.arange(et.size) * 0.005, et, label="test")
    ax[1].set_xlabel("s"); ax[1].set_ylabel("dB RMS (5 ms)"); ax[1].legend()
    fig.tight_layout()
    fig.savefig(path, dpi=110)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("reference")
    ap.add_argument("test")
    ap.add_argument("--name", default="")
    ap.add_argument("--json")
    ap.add_argument("--plot")
    ap.add_argument("--f0", type=float)
    ap.add_argument("--release", type=float, help="seconds from onset where the key was released")
    ap.add_argument("--window", type=float, nargs=2, metavar=("T0", "T1"),
                    help="measure the harmonics only from T0 to T1 seconds after the onset")
    a = ap.parse_args()
    res, data = compare(a.reference, a.test, a.f0, a.release, a.window)
    res["name"] = a.name
    if a.json:
        with open(a.json, "w") as f:
            json.dump(res, f, indent=1)
    if a.plot:
        plot(a.plot, a.name or a.test, data)
    s = res["spectrum"]
    print(f"{a.name or a.test}: level {res['level']['rms_diff_db']:+.2f} dB, loudness {res['level']['loudness_diff_lu']:+.2f} LU, "
          f"spectrum mean |d| {s['mean_abs_band_diff_db']:.2f} dB (worst {s['worst_band_diff_db']:+.1f} dB at {s['worst_band_hz']:.0f} Hz), "
          f"tuning {res['tuning_offset_cents']:+.0f} cents, envelope mean |d| {res['envelope']['mean_abs_diff_db'] or 0:.2f} dB")


if __name__ == "__main__":
    main()
