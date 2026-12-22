"""Figures for Docs/Analog/JD-800-jack-board.md.

python Tools/jackboard_plots.py OUT_DIR   (needs matplotlib)
"""
import sys
from pathlib import Path

import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

sys.path.insert(0, str(Path(__file__).resolve().parent))
import jackboard as jb

INK, INK2, GRID = "#191919", "#666666", "#e4e4e4"
BLUE, ORANGE, AQUA = "#257de0", "#f47230", "#00b894"


def axes(ax, ylabel):
    ax.set_xscale("log")
    ax.set_xlim(10, 22050)
    ax.grid(True, which="major", color=GRID, linewidth=0.8)
    ax.grid(True, which="minor", color=GRID, linewidth=0.4)
    for s in ("top", "right"):
        ax.spines[s].set_visible(False)
    for s in ("left", "bottom"):
        ax.spines[s].set_color(INK2)
    ax.tick_params(colors=INK2, labelsize=9)
    ax.set_xlabel("Frequency (Hz)", color=INK2, fontsize=9)
    ax.set_ylabel(ylabel, color=INK2, fontsize=9)
    ax.set_xticks([10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000])
    ax.set_xticklabels(["10", "20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k"])


def label(ax, x, y, text, color):
    ax.annotate(text, (x, y), xytext=(6, 0), textcoords="offset points", va="center", fontsize=9, color=INK)
    ax.plot([x], [y], "o", ms=5, color=color, mec="white", mew=1.5, zorder=5)


def main():
    out = Path(sys.argv[1])
    f = np.geomspace(10, 22050, 800)

    # Figure 1: analog paths from the hold-capacitor buffer to each jack.
    fig, ax = plt.subplots(figsize=(8, 4.2), dpi=150)
    m = jb.db(jb.mix_path(f) / abs(jb.mix_path(1000.0)))
    d = jb.db(jb.direct_path(f) / abs(jb.direct_path(1000.0)))
    p = jb.db(jb.phones_path(f) / abs(jb.phones_path(1000.0)))
    ax.plot(f, m, color=BLUE, lw=2, label="MIX OUT (10 kΩ load)")
    ax.plot(f, d, color=ORANGE, lw=2, label="DIRECT OUT (10 kΩ load)")
    ax.plot(f, p, color=AQUA, lw=2, label="PHONES (32 Ω load)")
    axes(ax, "dB re 1 kHz")
    ax.set_ylim(-18, 8)
    label(ax, 20000, m[np.argmin(abs(f - 20000))], "Mix", BLUE)
    label(ax, 20000, d[np.argmin(abs(f - 20000))], "Direct", ORANGE)
    label(ax, 20000, p[np.argmin(abs(f - 20000))], "Phones", AQUA)
    ax.legend(loc="lower center", frameon=False, fontsize=9, ncol=3, labelcolor=INK)
    ax.set_title("Jack board, buffer to jack (LC module shorted, ideal op-amps)", fontsize=10, color=INK, loc="left")
    fig.tight_layout()
    fig.savefig(out / "fig1-paths.png")
    plt.close(fig)

    # Figure 2: DAC word to MIX OUT, two acquisition windows, and the JD-990 model it replaces.
    fig, ax = plt.subplots(figsize=(8, 4.2), dpi=150)
    base = jb.mix_path(f) / abs(jb.mix_path(1000.0))
    q = jb.db(base * jb.sample_hold(f, 22.6757e-6 / 4) / abs(jb.sample_hold(1000.0, 22.6757e-6 / 4)))
    w = jb.db(base * jb.sample_hold(f, 2.49e-6) / abs(jb.sample_hold(1000.0, 2.49e-6)))
    # Gearmulator analog_path.h 0.5.4-0.5.7: MFB 22.664 kHz Q 1.554, sinc, 8.6 % S/H, shelf 43.8/87.7 Hz.
    z = np.pi * f / 44100
    mfb = (2 * np.pi * 22664) ** 2 / np.abs((2 * np.pi * 22664) ** 2 - (2 * np.pi * f) ** 2 + 1j * 2 * np.pi * f * 2 * np.pi * 22664 / 1.554)
    sh = np.abs(0.914 + 0.086 * np.exp(2j * z))
    shelf = np.abs((87.7 + 1j * f) / (43.8 + 1j * f))
    old = mfb * np.sinc(f / 44100) * sh * shelf
    old1k = np.interp(1000, f, old)
    o = 20 * np.log10(old / old1k)
    ax.plot(f, q, color=BLUE, lw=2, label="JD-800 model, quarter-frame window (default)")
    ax.plot(f, w, color=ORANGE, lw=2, label="JD-800 model, 2.49 µs window")
    ax.plot(f, o, color=AQUA, lw=2, label="JD-990 model target used in 0.5.4-0.5.7 (analog_path.h)")
    axes(ax, "dB re 1 kHz")
    ax.set_ylim(-6, 8)
    ax.legend(loc="lower left", frameon=False, fontsize=9, labelcolor=INK)
    ax.set_title("DAC word to MIX OUT, LC module unknown (shorted)", fontsize=10, color=INK, loc="left")
    fig.tight_layout()
    fig.savefig(out / "fig2-dac-to-mix.png")
    plt.close(fig)

    # Figure 3: SPICE transient, hold capacitor C43 on a 0 -> 1 -> -1 step sequence.
    path = Path(__file__).resolve().parent / "spice" / "sh_tran.txt"
    if path.exists():
        dd = np.loadtxt(path)
        t, v, g = dd[:, 0] * 1e6, dd[:, 1], dd[:, 3]
        fig, ax = plt.subplots(figsize=(8, 3.4), dpi=150)
        ax.fill_between(t, -1.15, 1.15, where=g > 0.5, color="#eef4fc", step="mid", linewidth=0)
        ax.plot(t, v, color=BLUE, lw=2)
        for s in ("top", "right"):
            ax.spines[s].set_visible(False)
        ax.tick_params(colors=INK2, labelsize=9)
        ax.grid(True, color=GRID, linewidth=0.8)
        ax.set_xlim(0, 120)
        ax.set_ylim(-1.15, 1.15)
        ax.set_xlabel("Time (µs); shaded: X4 switch closed, 2.49 µs per 22.68 µs frame", color=INK2, fontsize=9)
        ax.set_ylabel("C43 voltage (V)", color=INK2, fontsize=9)
        ax.set_title("ngspice: hold capacitor reaches 92.6 % of a step per 2.49 µs window (τ = 0.956 µs)", fontsize=10, color=INK, loc="left")
        fig.tight_layout()
        fig.savefig(out / "fig3-sample-hold.png")
        plt.close(fig)


if __name__ == "__main__":
    main()
