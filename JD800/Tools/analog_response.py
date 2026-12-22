"""Compare audition renders with the analog output stage off and on.

python Tools/analog_response.py OFF_DIR ON_DIR [OUT_CSV]

OFF_DIR and ON_DIR hold 11.wav .. 88.wav from JDCheck. The ON renders are
aligned by the reported stage latency before comparison. Band changes are
ratios of summed power over the whole phrase, in dB.
"""
import csv
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

BANDS = [(20, 60), (60, 200), (200, 2000), (2000, 10000), (10000, 20000), (20000, 24000)]
LATENCY = 12  # JackBoardFilter at 48 kHz


def spectrum(x, rate):
    window = np.hanning(8192)
    power = None
    for start in range(0, len(x) - 8192, 4096):
        frame = x[start:start + 8192] * window[:, None]
        p = (np.abs(np.fft.rfft(frame, axis=0)) ** 2).sum(axis=1)
        power = p if power is None else power + p
    return np.fft.rfftfreq(8192, 1 / rate), power


def main():
    off_dir, on_dir = Path(sys.argv[1]), Path(sys.argv[2])
    out = Path(sys.argv[3]) if len(sys.argv) > 3 else None
    rows, total = [], None
    for slot in [f"{a}{b}" for a in range(1, 9) for b in range(1, 9)]:
        off, rate = sf.read(off_dir / f"{slot}.wav")
        on, _ = sf.read(on_dir / f"{slot}.wav")
        on = on[LATENCY:]
        off = off[: len(on)]
        f, p_off = spectrum(off, rate)
        _, p_on = spectrum(on, rate)
        total = (p_off, p_on) if total is None else (total[0] + p_off, total[1] + p_on)
        row = {"slot": slot,
               "peak_off": round(float(np.abs(off).max()), 6),
               "peak_on": round(float(np.abs(on).max()), 6)}
        for lo, hi in BANDS:
            m = (f >= lo) & (f < hi)
            a, b = p_off[m].sum(), p_on[m].sum()
            row[f"{lo}-{hi}Hz_dB"] = round(10 * np.log10(b / a), 3) if a > 0 and b > 0 else ""
        rows.append(row)
    if out:
        with out.open("w", newline="") as handle:
            writer = csv.DictWriter(handle, fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
    print("All 64 summed:")
    for lo, hi in BANDS:
        m = (f >= lo) & (f < hi)
        print(f"  {lo:>5}-{hi:<5} Hz {10 * np.log10(total[1][m].sum() / total[0][m].sum()):+.2f} dB")
    print(f"  peak off {max(r['peak_off'] for r in rows):.4f}, on {max(r['peak_on'] for r in rows):.4f}")


if __name__ == "__main__":
    main()
