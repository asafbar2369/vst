"""JD-800 jack board: closed-form transfer functions, SPICE cross-check,
tolerance Monte Carlo and the reference tables used by JackBoard.h.

python Tools/jackboard.py [OUT_DIR]

Component values: Roland JD-800 Service Notes, First Edition Apr. 1991,
page 25 (jack board circuit diagram). The netlists in Tools/spice use the
same values. Run "ngspice -b" on mix.cir, direct.cir and phones.cir in
Tools/spice first; their .txt outputs are read here when present.

Every op-amp below is ideal (infinite gain). The SPICE runs use a finite
gain, 10 MHz behavioural model, so the comparison also bounds the op-amp
error.
"""
import csv
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
FS_DAC = 28.224e6 / 640          # X2 28.224 MHz on IC21/IC22 (p.18) / 640 = 44.1 kHz

# Values from p.25. One EQ stage per channel; LC1..LC4 internals unknown (shorted).
NOM = dict(
    R99=100.0, R90=100.0, C43=3.9e-9, RON=45.0,          # demux sample-and-hold
    R89=3.3e3, R88=4.7e3, R85=15e3, R87=10e3, C41=470e-12,  # LC termination / EQ input
    R84=39e3, C42=0.1e-6, R86=39e3,                       # EQ feedback (low shelf)
    R31=10e3, R29=10e3, C13=470e-12, R30=8.2e3,           # IC3a summing amp
    VR1=10e3, R22=10e3, R21=10e3, C9=470e-12,             # volume slider, IC2a
    R27=3.3e3, R16=6.8e3, R15=33e3, C7=470e-12,           # phones IC1a
    R13=680.0, C54=10e-6, R1=100e3, C2=1e-9, R2=1e3,      # Mix out network
    R66=680.0, C56=10e-6, R5=100e3, C4=1e-9, R6=1e3,      # Direct out network
    C52=10e-6, R9=100e3, R10=100.0,                       # Phones out network
)


def par(*z):
    return 1.0 / sum(1.0 / x for x in z)


def eq_stage(s, c):
    """IC4b: buffer output -> R89 -> [LC shorted] -> EQ -> IC4b output (inverting)."""
    yin = 1 / c["R85"] + s * c["C41"] / (1 + s * c["R87"] * c["C41"])
    zf = c["R86"] + c["R84"] / (1 + s * c["R84"] * c["C42"])
    divider = 1 / (1 + c["R89"] * (1 / c["R88"] + yin))
    return -divider * yin * zf


def summing(s, c):
    """IC3a: EQ output via R31 into the virtual ground; feedback R29 || C13."""
    return -(c["R29"] / (1 + s * c["R29"] * c["C13"])) / c["R31"]


def volume(x, c):
    """Wiper / IC3a output for slider position x (0..1, linear 10k B),
    loaded by R22 and R27+R16 (both into virtual grounds, Q1 off)."""
    load = par(c["R22"], c["R27"] + c["R16"])
    top, bottom = (1 - x) * c["VR1"], max(x * c["VR1"], 1e-12)
    lower = par(bottom, load)
    return lower / (top + lower)


def mix_amp(s, c):
    return -(c["R21"] / (1 + s * c["R21"] * c["C9"])) / c["R22"]


def out_network(s, c, rl, r_a="R13", c_a="C54", r_b="R1", c_b="C2", r_c="R2"):
    """op-amp -> R13 -> C54 -> node (R1, C2 to ground) -> R2 -> load."""
    z_node = 1 / (1 / c[r_b] + s * c[c_b] + 1 / (c[r_c] + rl))
    v_node = z_node / (c[r_a] + 1 / (s * c[c_a]) + z_node)
    return v_node * rl / (c[r_c] + rl)


def mix_path(f, c=NOM, rl=10e3, x=1.0):
    s = 2j * np.pi * np.asarray(f, float)
    return eq_stage(s, c) * summing(s, c) * volume(x, c) * mix_amp(s, c) * out_network(s, c, rl)


def direct_path(f, c=NOM, rl=10e3):
    s = 2j * np.pi * np.asarray(f, float)
    return eq_stage(s, c) * out_network(s, c, rl, "R66", "C56", "R5", "C4", "R6")


def phones_path(f, c=NOM, rl=32.0, x=1.0):
    """Buffer -> EQ -> IC3a -> volume -> IC1a (BA15218) -> C52 -> R10 -> phones."""
    s = 2j * np.pi * np.asarray(f, float)
    ic1 = -(c["R15"] / (1 + s * c["R15"] * c["C7"])) / (c["R27"] + c["R16"])
    z = par(c["R9"], c["R10"] + rl)
    net = z / (1 / (s * c["C52"]) + z) * rl / (c["R10"] + rl)
    return eq_stage(s, c) * summing(s, c) * volume(x, c) * ic1 * net


def sample_hold(f, window, c=NOM, fs=FS_DAC):
    """Acquisition IIR (discrete, 44.1 kHz) times the zero-order hold."""
    a = np.exp(-window / ((c["R99"] + c["RON"] + c["R90"]) * c["C43"]))
    w = 2 * np.pi * np.asarray(f, float) / fs
    z = (1 - a) / (1 - a * np.exp(-1j * w))
    zoh = np.sinc(np.asarray(f, float) / fs) * np.exp(-0.5j * w)
    return z * zoh


def db(h):
    return 20 * np.log10(np.abs(h))


def spice(name):
    path = HERE / "spice" / f"{name}_ac.txt"
    if not path.exists():
        return None
    d = np.loadtxt(path)
    return d[:, 0], d[:, 1], d[:, 3]


def montecarlo(n=4000, seed=800):
    """Assumed tolerances (the parts list gives none for ordinary R/C):
    resistors +/-5 %, film and ceramic capacitors +/-10 %, electrolytics +/-20 %,
    all uniform. Returns deviations from nominal in dB."""
    rng = np.random.default_rng(seed)
    freqs = np.array([20.0, 40.0, 100.0, 1000.0, 10000.0, 20000.0])
    nominal = db(mix_path(freqs))
    out = []
    for _ in range(n):
        c = {}
        for k, v in NOM.items():
            tol = 0.0 if k in ("RON",) else 0.2 if k in ("C54", "C56", "C52") else 0.1 if k.startswith("C") else 0.05
            c[k] = v * (1 + rng.uniform(-tol, tol))
        out.append(db(mix_path(freqs, c)) - nominal)
    return freqs, np.array(out)


def main():
    out_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / "QA"
    out_dir.mkdir(parents=True, exist_ok=True)
    f = np.unique(np.round(np.geomspace(1, 100e3, 601), 6))
    ref = abs(mix_path(1000.0))

    # 1. Closed form against SPICE.
    report = []
    for name, fn in (("mix", mix_path), ("direct", direct_path), ("phones", lambda q: phones_path(q) / abs(phones_path(1000.0)) * 1)):
        sp = spice(name)
        if sp is None:
            continue
        fq, mag, ph = sp
        band = (fq >= 10) & (fq <= 20000)
        h = mix_path(fq) if name == "mix" else direct_path(fq) if name == "direct" else phones_path(fq)
        if name == "phones":
            # SPICE phones.cir starts at the IC3a output (wiper); remove EQ and summing amp.
            s = 2j * np.pi * fq
            h = h / (eq_stage(s, NOM) * summing(s, NOM))
        err = db(h)[band] - mag[band]
        perr = (np.angle(h)[band] - ph[band] + np.pi) % (2 * np.pi) - np.pi
        report.append((name, float(np.max(np.abs(err))), float(np.degrees(np.max(np.abs(perr))))))
        print(f"{name}: closed form vs SPICE 10 Hz-20 kHz max |dB| {report[-1][1]:.4f}, max |phase| {report[-1][2]:.3f} deg")

    # 2. Response table relative to 1 kHz (Mix, Direct; 10 kohm load; LC shorted).
    rows = []
    for fr in [10, 20, 30, 40, 50, 60, 80, 100, 150, 200, 500, 1000, 2000, 5000, 8000, 10000, 12000, 15000, 18000, 20000, 22050]:
        m = mix_path(fr) / ref
        d = direct_path(fr) / abs(direct_path(1000.0))
        p32 = phones_path(fr, rl=32.0) / abs(phones_path(1000.0, rl=32.0))
        p600 = phones_path(fr, rl=600.0) / abs(phones_path(1000.0, rl=600.0))
        sh = sample_hold(fr, 22.6757e-6 / 4)
        rows.append([fr, f"{db(m):.3f}", f"{np.degrees(np.angle(-m)):.2f}", f"{db(d):.3f}", f"{db(p32):.3f}", f"{db(p600):.3f}", f"{db(sh):.3f}"])
    with open(out_dir / "Analog-JackBoard.csv", "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["Hz", "mix_dB_re_1k", "mix_phase_deg_noninverted", "direct_dB_re_1k", "phones32_dB_re_1k", "phones600_dB_re_1k", "SH_ZOH_dB_quarter_frame"])
        w.writerows(rows)

    # 3. Absolute gains, output impedance, volume law, tolerance spread.
    with open(out_dir / "Analog-JackBoard-figures.txt", "w") as fh:
        def p(*a):
            print(*a)
            print(*a, file=fh)
        for name, e1, e2 in report:
            p(f"SPICE cross-check {name}: max {e1:.4f} dB, {e2:.3f} deg (10 Hz-20 kHz)")
        s1k = 2j * np.pi * 1000
        p(f"DAC rate: 28.224 MHz / 640 = {FS_DAC:.1f} Hz")
        tau = (NOM['R99'] + NOM['RON'] + NOM['R90']) * NOM['C43']
        p(f"S/H time constant (R99+Ron+R90)*C43 = {tau*1e6:.4f} us")
        for wdw in (2.49e-6, 22.6757e-6 / 4):
            a = np.exp(-wdw / tau)
            p(f"  window {wdw*1e6:.3f} us: residual {a*100:.3f} %, response at 20 kHz {db(sample_hold(20000, wdw) / np.sinc(20000/FS_DAC)):+.3f} dB")
        p(f"ZOH at 20 kHz: {db(np.sinc(20000/FS_DAC)):+.3f} dB, at 10 kHz: {db(np.sinc(10000/FS_DAC)):+.3f} dB")
        p(f"EQ stage gain at DC {abs(eq_stage(1e-9j, NOM)):.4f}, at 1 kHz {abs(eq_stage(s1k, NOM)):.4f}")
        p(f"Buffer->Mix out (10k load) at 1 kHz {db(mix_path(1000.0)):+.3f} dB; Direct {db(direct_path(1000.0)):+.3f} dB")
        for rl in (600.0, 10e3, 47e3, 1e6):
            p(f"  Mix out level at 1 kHz into {rl:>9.0f} ohm: {db(mix_path(1000.0, rl=rl)):+.3f} dB; 20 Hz re 1 kHz {db(mix_path(20.0, rl=rl)/mix_path(1000.0, rl=rl)):+.3f} dB")
        zout = NOM["R2"] + 1 / (1 / (NOM["R13"] + 1 / (s1k * NOM["C54"])) + 1 / NOM["R1"] + s1k * NOM["C2"])
        p(f"Mix out source impedance at 1 kHz: {abs(zout):.1f} ohm")
        shelf_p = 1 / (2 * np.pi * NOM["R84"] * NOM["C42"])
        shelf_z = (NOM["R84"] + NOM["R86"]) / (2 * np.pi * NOM["R84"] * NOM["R86"] * NOM["C42"])
        p(f"Low shelf: pole {shelf_p:.2f} Hz, zero {shelf_z:.2f} Hz, DC/HF ratio {20*np.log10((NOM['R84']+NOM['R86'])/NOM['R86']):.2f} dB")
        hz = 1 / (2 * np.pi * (NOM["R85"] + NOM["R87"]) * NOM["C41"])
        hp = 1 / (2 * np.pi * NOM["R87"] * NOM["C41"])
        p(f"EQ input HF shelf (before divider loading): zero {hz:.0f} Hz, pole {hp:.0f} Hz")
        p(f"IC3a / IC2a feedback poles: {1/(2*np.pi*NOM['R29']*NOM['C13']):.0f} Hz each; IC1a phones pole {1/(2*np.pi*NOM['R15']*NOM['C7']):.0f} Hz")
        p(f"Phones coupling high-pass: 32 ohm {1/(2*np.pi*NOM['C52']*(NOM['R10']+32)):.1f} Hz, 600 ohm {1/(2*np.pi*NOM['C52']*(NOM['R10']+600)):.1f} Hz")
        p("Volume slider law (10k B, loaded by R22 || (R27+R16)):")
        for x in (1.0, 0.9, 0.75, 0.5, 0.25, 0.1):
            p(f"  position {x:4.2f}: {20*np.log10(volume(x, NOM)):+7.2f} dB (unloaded {20*np.log10(x):+7.2f} dB)")
        freqs, dev = montecarlo()
        p("Monte Carlo, Mix path, assumed tolerances R 5 %, C 10 %, electrolytic 20 % (uniform), 4000 runs:")
        for i, fr in enumerate(freqs):
            q = np.percentile(dev[:, i], [0.5, 50, 99.5])
            p(f"  {fr:7.0f} Hz: 99 % of units within {q[0]:+.3f} .. {q[2]:+.3f} dB of nominal")
        rel = dev - dev[:, [3]]
        for i, fr in enumerate(freqs):
            if fr == 1000:
                continue
            q = np.percentile(rel[:, i], [0.5, 99.5])
            p(f"  response shape re 1 kHz at {fr:7.0f} Hz: {q[0]:+.3f} .. {q[1]:+.3f} dB")
        lr = dev[: len(dev) // 2] - dev[len(dev) // 2:]
        p(f"  L/R level mismatch at 1 kHz (two independent channels): 99 % within +/-{np.percentile(np.abs(lr[:, 3]), 99):.3f} dB")


if __name__ == "__main__":
    main()
