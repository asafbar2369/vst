#!/usr/bin/env python3
"""audit.py <probe> <folder with the ROM files> <out folder> <section ...|all>

Measures the engine, and solves the same circuits in ngspice at transistor level or from the parts on the schematic.
Sections: amplifiers mixer envelope output filter oscillators levels voices. Graphs and a table of every number go to <out folder>.
Needs ngspice, numpy, matplotlib.  SPDX-License-Identifier: AGPL-3.0-only"""
import json, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
PROBE, ROMS, OUT = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]); os.makedirs(OUT, exist_ok=True)
SR, VT = 48000, .0257
BLUE, ORANGE, AQUA, INK, DIM = '#257de0', '#f47230', '#00b894', '#191919', '#666666'
plt.rcParams.update({'font.size': 10, 'axes.edgecolor': '#c8c8c8', 'axes.labelcolor': DIM, 'xtick.color': DIM, 'ytick.color': DIM, 'text.color': INK, 'axes.grid': True, 'grid.color': '#ececec', 'axes.axisbelow': True,
                     'axes.spines.top': False, 'axes.spines.right': False, 'lines.linewidth': 2, 'legend.frameon': False, 'axes.titlelocation': 'left', 'axes.titlesize': 11, 'figure.dpi': 150})
rows = []
def note(section, what, reference, engine, difference, basis): rows.append(dict(section=section, what=what, reference=reference, engine=engine, difference=difference, basis=basis)); print(f'{section:12} {what}: reference {reference} | engine {engine} | {difference} [{basis}]', flush=True)
def probe(*a): return subprocess.run([PROBE, *map(str, a)], capture_output=True, text=True, check=True).stdout
def table(t): return np.array([[float(x) for x in l.split()] for l in t.splitlines() if l and l[0] != '#'])
def spice(net):
    with tempfile.TemporaryDirectory() as d:
        open(d + '/c.cir', 'w').write(net.replace('@OUT@', d + '/o')); r = subprocess.run(['ngspice', '-b', d + '/c.cir'], capture_output=True, text=True)
        if not os.path.exists(d + '/o'): sys.exit('ngspice: ' + (r.stdout + r.stderr)[-800:])
        return np.loadtxt(d + '/o')
def db(x): return 20 * np.log10(np.abs(x) + 1e-30)
def save(fig, name): fig.tight_layout(); fig.savefig(f'{OUT}/{name}.png', facecolor='white'); plt.close(fig)

# ---------------------------------------------------------------------- CA3280 as transistors
NPN = '.model qn npn(is=1e-15 bf=300 vaf=120 rb=60 re=.6)\n.options temp=25.1 reltol=1e-6 abstol=1e-13\nvcc cc 0 15\nvee ee 0 -15\n'
def linearised(rd, rp, rm, iabc, vmax, n, shared=False):
    """Differential pair; the diodes carry the I_D pin's current out of mirrors. shared: one current for both, as the engine had it before 1.2.0."""
    each = (15 - (-15 + 1.2)) / rd / (2 if shared else 1)
    d = spice(f'''ca3280 with its diodes
{NPN}vin s 0 0
rp s p {rp}
rm m 0 {rm}
vcp cc cp 0
vcm cc cm 0
q1 cp p t qn
q2 cm m t qn
it t ee {iabc}
q3 p p k qn
q4 m m k qn
ik k ee {2 * each}
ipa cc p {each}
ima cc m {each}
.dc vin {-vmax} {vmax} {2 * vmax / (n - 1)}
.control
run
wrdata @OUT@ i(vcp)-i(vcm)
.endc
.end
'''); return d[:, 0], d[:, 1]
def sine_thd(v, i, peak): # a sine through a transfer curve
    t = np.arange(4096) / 4096; x = np.interp(peak * np.sin(2 * np.pi * t), v, i); S = np.abs(np.fft.rfft(x)); return db(np.sqrt((S[2:20] ** 2).sum()) / S[1])

def amplifiers():
    stages = [('Filter envelope, U422', 121e3, 47.5e3, 47.5e3, 100e-6, 5), ('Poly-Mod envelope, U422', 120e3, 22e3, 22e3, 100e-6, 5), ('Voice VCA, U477A', 68e3, 20e3, 20e3, 1e-3, 12), ('Master VCA, U477B', 68e3, 15e3, 15e3, .9e-3, 6)]
    fig, ax = plt.subplots(1, 2, figsize=(11, 4.3))
    for name, rd, rp, rm, i, vm in stages:
        v, s = linearised(rd, rp, rm, i, vm, 401); e = table(probe('vca', rd, rp, rm, i, vm, 401)); k = 200; g = lambda a: (a[k + 4] - a[k - 4]) / (v[k + 4] - v[k - 4]); vs, sh = linearised(rd, rp, rm, i, vm, 401, True)
        note('amplifiers', name + ', gain per mA of I_ABC', f'{g(s) / i:.3f} /V', f'{g(e[:, 1]) / i:.3f} /V', f'{db(g(e[:, 1]) / g(s)):+.2f} dB; with one current shared by both diodes (1.1.0, MAME) {db(g(sh) / g(s)):+.2f} dB', 'ngspice, transistors')
        if name.startswith('Voice'):
            a = ax[0]; a.plot(v, sh * 1e3, color=AQUA, label='diodes share I_D (engine before 1.2.0)', lw=1.6); a.plot(v, s * 1e3, color=BLUE, label='transistor circuit, each diode I_D', lw=5, alpha=.45); a.plot(v, e[:, 1] * 1e3, color=ORANGE, label='engine', lw=1.6)
            a.set(title='Voice VCA: output current against the filter\'s voltage', xlabel='input, V', ylabel='mA at I_ABC = 1 mA'); a.legend(loc='upper left')
            p = np.array([.25, .5, 1, 1.5, 2, 3, 4, 5, 6, 7, 8]); ts, te = [[sine_thd(v, c, x) for x in p] for c in (s, e[:, 1])]; b = ax[1]; b.plot(p, np.maximum(ts, -130), color=BLUE, marker='o', label='transistor circuit'); b.plot(p, np.maximum(te, -130), color=ORANGE, marker='o', label='engine')
            b.set(title='The same: distortion of a sine', xlabel='peak at the input, V', ylabel='THD, dB'); b.legend(loc='upper left')
            for x in (1, 2, 4, 6): note('amplifiers', f'Voice VCA, THD at {x} V peak', f'{sine_thd(v, s, x):.0f} dB', f'{max(-130, sine_thd(v, e[:, 1], x)):.0f} dB', 'both far below hearing' if sine_thd(v, s, x) < -60 and sine_thd(v, e[:, 1], x) < -60 else f'{sine_thd(v, e[:, 1], x) - sine_thd(v, s, x):+.0f} dB', 'ngspice, transistors')
    save(fig, '1-amplifiers')
    i = np.array([1e-4]); d = spice(f'''impedance between the inputs at I_D 100 uA
{NPN}q3 p p k qn
q4 0 0 k qn
ik k ee 200u
ipa cc p 100u
ima cc 0 100u
it 0 p dc 0
.dc it -1u 1u 1u
.control
run
wrdata @OUT@ v(p)
.endc
.end
'''); note('amplifiers', 'CA3280 impedance between the inputs, I_D 100 uA', '700 ohm typical (data sheet of the AS3280, second source)', f'{2 * VT / 1e-4:.0f} ohm by the engine\'s law', f'transistor circuit {(d[2, 1] - d[0, 1]) / 2e-6:.0f} ohm; with a shared current it would be at least {4 * VT / 1e-4:.0f}', 'data sheet, ngspice')

# ---------------------------------------------------------------------- mixer
def mixer():
    R = np.array([1]); v, i = None, 2e-5
    def stage(n=801, vmax=.1):
        d = spice(f'''mixer ota, open loop
{NPN}vin p 0 0
vcp cc cp 0
vcm cc cm 0
q1 cp p t qn
q2 cm 0 t qn
it t ee {i}
.dc vin {-vmax} {vmax} {2 * vmax / (n - 1)}
.control
run
wrdata @OUT@ i(vcp)-i(vcm)
.endc
.end
'''); return d[:, 0], d[:, 1]
    v, s = stage(); e = table(probe('ota', i, .1, 801))[:, 1]; worst = np.abs(s - e).max() / np.abs(s).max(); note('mixer', 'Transfer of an open OTA (U464), worst deviation over +-100 mV', 'transistor pair', 'tanh(v / 2 V_T)', f'{100 * worst:.2f} % of full output, {db(worst):.0f} dB', 'ngspice, transistors')
    n = 1 << 15; t = np.arange(n) / n; saw = lambda f: 2 * ((f * t) % 1) - 1
    # one sawtooth of 10 V through 150 K and 330 ohm: the whole of it, and two partials for distortion
    peak = 5 * 330 / (150e3 + 330); rowsx = []
    for name, x in (('one sawtooth, AC part', peak * saw(53)), ('saw and pulse of one oscillator, AC part', peak * saw(53) + 6.75 * 330 / 200330 * np.sign(saw(53)))):
        a, b = np.interp(x, v, s), np.interp(x, v, e); S, E = np.abs(np.fft.rfft(a * np.hanning(n))), np.abs(np.fft.rfft(b * np.hanning(n))); k = np.arange(1, 17) * 53; note('mixer', f'Harmonics 1-16 of {name}', 'transistor pair', 'engine', f'largest difference {np.abs(db(E[k] / S[k])).max():.3f} dB', 'ngspice, transistors')
    x = 2 * peak * .5 * (np.sin(2 * np.pi * 200 * t) + np.sin(2 * np.pi * 310 * t)); a, b = np.interp(x, v, s), np.interp(x, v, e); im = lambda y: db(np.abs(np.fft.rfft(y))[90] / np.abs(np.fft.rfft(y))[200]); note('mixer', 'Intermodulation 2 f1 - f2 of two sines in one OTA', f'{im(a):.1f} dB', f'{im(b):.1f} dB', f'{im(b) - im(a):+.2f} dB', 'ngspice, transistors')
    fig, ax = plt.subplots(figsize=(6.4, 4.2)); ax.plot(v * 1e3, s * 1e6, color=BLUE, lw=5, alpha=.45, label='transistor circuit'); ax.plot(v * 1e3, e * 1e6, color=ORANGE, lw=1.6, label='engine'); ax.axvspan(-peak * 1e3, peak * 1e3, color='#f2f2f2', zorder=0); ax.text(0, -18, 'one sawtooth', ha='center', color=DIM); ax.set(title='Mixer amplifier: output against input', xlabel='input, mV', ylabel='uA at I_ABC = 20 uA'); ax.legend(loc='upper left'); save(fig, '2-mixer')

# ---------------------------------------------------------------------- envelope
def envelope():
    """The data sheet's law, solved by hand: R_X C_X exp(-V_C / V_T) towards 6.5 V until 5 V, towards sustain, towards 0."""
    fig, ax = plt.subplots(figsize=(7.4, 4.3)); worst = 0
    for n, (a, d, s, r) in enumerate(((-.060, -.030, 2.5, -.030), (-.090, -.010, 3.5, -.060), (0., -.060, 1., 0.))):
        ta, td, tr = (24.3e3 * .039e-6 * np.exp(-x / .026) for x in (a, d, r)); off, end = .25, .6; e = table(probe('eg', a, d, s, r, off, end)); t = e[:, 0]; peak = ta * np.log(6.5 / 1.5)
        on = lambda t: np.where(t < peak, 6.5 * (1 - np.exp(-t / ta)), s + (5 - s) * np.exp(-np.maximum(t - peak, 0) / td)); y = np.where(t < off, on(t), on(np.array(off)) * np.exp(-np.maximum(t - off, 0) / tr)); worst = max(worst, np.abs(y - e[:, 1]).max())
        ax.plot(t * 1e3, y, color=BLUE, lw=5, alpha=.4, label='data sheet, exact solution' if n == 0 else None); ax.plot(t * 1e3, e[:, 1], color=ORANGE, lw=1.5, label='engine' if n == 0 else None)
    note('envelope', 'Three envelopes, attack to release, largest deviation', 'CEM3310 law with 24.3 K and .039 uF', 'engine', f'{worst * 1e3:.1f} mV of 5 V', 'theory, data sheet')
    ax.set(title='Envelope generator', xlabel='ms, key released at 250 ms', ylabel='V'); ax.legend(loc='upper right'); save(fig, '3-envelope')

# ---------------------------------------------------------------------- from the voices to the jack
def output():
    txt = probe('chain', ROMS); e = table(txt); im = float(txt.split('master current ')[1].split(',')[0]); gm = None
    v, s = linearised(68e3, 15e3, 15e3, im, .2, 101); gm = (s[54] - s[46]) / (v[54] - v[46]) * .82
    others = '\n'.join(f'Rv{k} n x{k} 39k\nRt{k} x{k} 0 25k' for k in range(5))
    d = spice(f'''one voice's current through the volume network, buffer, master VCA and output coupling
I1 0 x0 dc 0 ac 1
{others}
R4519 n j 20k
R4498 j 0 10k
C4183 j 0 .1u
Ebuf b 0 n 0 1
Gvca 0 o b 0 {gm}
R4562 o 0 20k
C4189 o q 2.2u
R4543 q 0 100k
.ac dec 10 1 21000
.control
run
wrdata @OUT@ vm(q)
.endc
.end
'''); y = np.interp(np.log(e[:, 0]), np.log(d[:, 0]), db(d[:, 1])); x = db(e[:, 1]); m = (e[:, 0] > 20)
    note('output', 'Voice current to the jack at 1 kHz, VOLUME 10', f'{10 ** (np.interp(np.log(1000), np.log(e[:, 0]), y) / 20):.0f} V/A', f'{10 ** (np.interp(np.log(1000), np.log(e[:, 0]), x) / 20):.0f} V/A', f'{np.interp(np.log(1000), np.log(e[:, 0]), x - y):+.2f} dB', 'ngspice, parts of SD431'); note('output', 'Frequency response 20 Hz to 20 kHz', 'network', 'engine', f'within {np.abs((x - y)[m] - np.median((x - y)[m])).max():.2f} dB beside that', 'ngspice, parts of SD431')
    fig, ax = plt.subplots(figsize=(7.4, 4.3)); ref = np.interp(np.log(1000), np.log(e[:, 0]), y); ax.semilogx(e[:, 0], y - ref, color=BLUE, lw=5, alpha=.45, label='network in ngspice'); ax.semilogx(e[:, 0], x - ref, color=ORANGE, lw=1.6, label='engine'); ax.set(title='From a voice\'s output to the jack', xlabel='Hz', ylabel='dB, 1 kHz = 0'); ax.legend(loc='lower right'); save(fig, '4-output')

# ---------------------------------------------------------------------- filter, small signals
def filter():
    source = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'spice', 'filter.cir.in')).read()
    def control(hz):
        want, lo, hi = 2 * np.pi * hz * 150e-12 / (1 / 100e3 + 1 / 1e6), -.2, .4
        for _ in range(80):
            m = (lo + hi) / 2; g = .9 * np.exp(-m / VT); lo, hi = (m, hi) if g / (1 + (g / 3) ** 4) ** .25 > want else (lo, m)
        return lo
    def circuit(vc, icr):
        s = source.replace('.tran @STEP@ @T@ 0 @STEP@', '.ac dec 40 5 40000').replace('linearize v(out)\n', '').replace('wrdata @OUT@ v(out)', 'wrdata @OUT@ vm(out)').replace('dc 0 sin(0 @AMP@ @HZ@)', 'dc 0 ac 1')
        s = s.replace('-(@SWEEP@)*time/@T@-(@DEPTH@)*sin(6.283185307179586*@RATE@*time)', '')
        for a, b in dict(VC=vc, VT=VT, ICR=icr).items(): s = s.replace(f'@{a}@', repr(float(b)))
        return spice(s)
    fig, ax = plt.subplots(1, 2, figsize=(11.5, 4.5)); W = 0
    for k, (pole, icr) in enumerate(((100, 0), (1000, 0), (8000, 0), (1000, 15e-6), (1000, 25e-6), (1000, 32e-6))):
        vc = control(pole); d = circuit(vc, icr); n = 192000; a = 1e-9; h = np.array([float(x) for x in probe('filter', vc, icr, a, n).split()]); h = (h - h[-2000:].mean()) / a; H = np.abs(np.fft.rfft(h)); f = np.fft.rfftfreq(n, 1 / 192000); m = (f > 20) & (f < 20000); y = np.interp(np.log(f[m]), np.log(d[:, 0]), db(d[:, 1])); x = db(H[m]); top = y.max(); ok = y > top - 80; dev = (x - y)[ok]; W = max(W, np.abs(dev).max())
        note('filter', f'Response, poles {pole} Hz, resonance current {icr * 1e6:.0f} uA', 'ngspice', 'engine', f'within {np.abs(dev).max():.2f} dB from 20 Hz to 20 kHz, down to -80 dB', 'ngspice, CEM3320 network')
        p = ax[0 if k < 3 else 1]; c = (BLUE, ORANGE, AQUA)[k % 3]; lab = f'{pole} Hz' if k < 3 else f'{icr * 1e6:.0f} uA'; p.semilogx(f[m][::1], y, color=c, lw=5, alpha=.35); p.semilogx(f[m], x, color=c, lw=1.5, label=lab)
        if k == 1:
            ff, xx = f[m], x; s = lambda u: np.interp(u, ff, xx); note('filter', 'Slope, 4 to 8 kHz with poles at 1 kHz', '-24.1 dB per octave less the corner: -23.4 for four ideal poles', f'{s(8000) - s(4000):.1f} dB per octave', 'four poles', 'theory'); base = s(50)
        if k >= 3: note('filter', f'Level at 50 Hz with {icr * 1e6:.0f} uA resonance against none', f'{np.interp(np.log(50), np.log(d[:, 0]), db(d[:, 1])) - 20 * np.log10(1) - ref0:.2f} dB', f'{np.interp(50, f[m], x) - base:.2f} dB', 'the bass the resonance takes away', 'ngspice')
        elif k == 1: pass
        if k == 1: ref0 = np.interp(np.log(50), np.log(d[:, 0]), db(d[:, 1]))
    ax[0].set(title='Filter without resonance, by pole frequency', xlabel='Hz', ylabel='dB (V per A)', ylim=(20, 130)); ax[1].set(title='Poles at 1 kHz, by resonance current', xlabel='Hz', ylim=(20, 140)); [p.legend(loc='lower left', title='thin: engine, wide: ngspice', title_fontsize=9) for p in ax]; save(fig, '5-filter')

# ---------------------------------------------------------------------- the whole instrument
KNOB = 'filtA filtD filtS filtR ampA ampD ampS ampR cutoff envAmt mixB pwB mixA pwA noise resonance glide lfoFreq wheelMix pmodB pmodEnv freqA freqB fineB'.split()
SWITCH = 'aPulse aSaw aSync bSaw bTri bPulse bKbd unison pmodFreqA pmodPwA pmodFilt lfoSaw lfoTri lfoPulse filtKbd release wheelFreqA wheelFreqB wheelPwA wheelPwB wheelFilt bLow'.split()
def program(on=(), **knobs): # knobs 0..10 as on the panel; the rest: filter open, organ envelope
    k = dict(cutoff=10, ampS=10, filtS=10, ampR=.5, freqA=4, freqB=4, pwA=5, pwB=5); k.update(knobs); on = set(on) | {'bKbd'}; return ''.join('%02x' % (round(k.get(n, 0) * 12) | (0x80 if i < 22 and SWITCH[i] in on else 0)) for i, n in enumerate(KNOB))
def play(p, notes, held, seconds, volume=.8, unit=1, skip=0):
    with tempfile.TemporaryDirectory() as d: probe('play', ROMS, p, notes, held, seconds, volume, unit, skip, d + '/o'); return np.fromfile(d + '/o', '<f4').astype(float)
def freq(x, lo, hi):
    S = np.abs(np.fft.rfft(x * np.blackman(len(x)), 4 * len(x))); d = SR / 4 / len(x); a, b = int(lo / d), int(hi / d); i = a + S[a:b].argmax(); L = np.log(S[i - 1:i + 2] + 1e-30); return (i + .5 * (L[0] - L[2]) / (L[0] - 2 * L[1] + L[2])) * d
def harmonics(x, f, n): N = len(x); w = np.blackman(N); t = np.arange(N) / SR; return np.array([abs((x * w * np.exp(-2j * np.pi * k * f * t)).sum()) * 2 / w.sum() for k in range(1, n + 1)])

def oscillators():
    # Ideal waveforms, through the filter's and the output's own response: that is taken from the noise-free saw of theory and the four poles at the filter's top.
    fig, ax = plt.subplots(1, 3, figsize=(13, 4.2), sharey=True); L = 1.0
    for k, (name, sw, kn, ideal) in enumerate((('Sawtooth B', ['bSaw'], dict(mixB=3), lambda n: 1 / n), ('Triangle B', ['bTri'], dict(mixB=3), lambda n: np.where(n % 2 == 1, 1 / n ** 2, 0)), ('Pulse B, 25 %', ['bPulse'], dict(mixB=3, pwB=2.5), None))):
        y = play(program(sw, **kn), '48', 3, 3)[SR:SR * 2 + SR // 2]; f = freq(y, 120, 142); n = np.arange(1, 25); h = harmonics(y, f, 24)
        if ideal is None: # the width is fitted, and then every harmonic must follow |sin(pi n w)| / n
            best = min((np.abs(db(h[:16] / h[0]) - db(np.sin(np.pi * n[:16] * w) / n[:16] / np.sin(np.pi * w)))[np.abs(np.sin(np.pi * n[:16] * w)) > .2].max(), w) for w in np.linspace(.05, .5, 901)); w = best[1]; i = np.abs(np.sin(np.pi * n * w)) / n; name += f'; width {100 * w:.1f} %'
        else: i = ideal(n).astype(float)
        strong = i / i.max() > 1e-2; pole = lambda u: -40 * np.log10(1 + (u / 8400) ** 2); i = i * 10 ** ((pole(n * f) - pole(f)) / 20); r = db(h / h[0]) - db(i / i[0]); note('oscillators', f'{name}, C3, harmonics down to -40 dB', 'ideal waveform through four poles at 8.4 kHz (CUTOFF 10)', 'whole instrument, OSC level 3', f'largest difference {np.abs(r[strong]).max():.2f} dB', 'theory; CEM3340 data sheet')
        a = ax[k]; a.vlines(n, -80, np.maximum(db(i / i[0]), -80), color=BLUE, lw=7, alpha=.35, label='ideal, through the open filter' if k == 0 else None); a.plot(n, np.maximum(db(h / h[0]), -80), color=ORANGE, marker='o', lw=0, ms=5, label='engine' if k == 0 else None); a.set(title=name, xlabel='harmonic', ylim=(-80, 5))
    ax[0].set_ylabel('dB, first harmonic = 0'); ax[0].legend(loc='upper right'); save(fig, '6-waveforms')
    # aliasing: everything that is not on a harmonic
    fig, ax = plt.subplots(figsize=(8.4, 4.2)); y = play(program(['aSaw'], mixA=10, freqA=8), '96', 3, 3); y = y[SR:SR + 2 ** 16]; f = freq(y, 1500, 9000); S = db(np.fft.rfft(y * np.blackman(len(y)))); S -= S.max(); q = np.fft.rfftfreq(len(y), 1 / SR); off = np.abs(q - f * np.round(q / f)) > 60; on = (q > 100) & (q < 20000)
    note('oscillators', f'Aliasing, saw at {f:.0f} Hz, OSC level 10: strongest part off the harmonics below 20 kHz', 'none on the instrument', f'{S[on & off].max():.0f} dB', 'inaudible' if S[on & off].max() < -70 else 'AUDIBLE', 'theory')
    ax.plot(q[on] / 1000, np.maximum(S[on], -140), color=BLUE, lw=.9); ax.set(title=f'Sawtooth at {f:.0f} Hz through the whole instrument', xlabel='kHz', ylabel='dB'); save(fig, '7-aliasing')
    # sync: harmonics lie on the master's pitch, and the slave's sweep moves the formant
    y = play(program(['aSaw', 'aSync'], mixA=3, freqA=6.2), '48', 3, 3)[SR:2 * SR + SR // 2]; f = freq(y, 120, 142); N = len(y); S = np.abs(np.fft.rfft(y * np.blackman(N))); q = np.fft.rfftfreq(N, 1 / SR); near = np.abs(q - f * np.round(q / f)) < 4; note('oscillators', 'Sync: energy off the harmonics of oscillator B', 'none for a hard reset', f'{10 * np.log10((S[~near & (q > 60)] ** 2).sum() / (S ** 2).sum()):.0f} dB', f'pitch {f:.2f} Hz, key C3 130.81', 'theory')
    # pulse width modulation by the LFO through the wheel is measured by the firmware tests; here the width by the knob
    w = []
    for k in (1, 3, 5, 7, 9):
        y = play(program(['bPulse'], mixB=3, pwB=k), '48', 2.2, 2.2)[SR:2 * SR]; f = freq(y, 120, 142); h = harmonics(y, f, 12); n = np.arange(1, 13); e = [np.abs(h / np.sqrt((h ** 2).sum()) - (i := np.abs(np.sin(np.pi * n * z)) / n) / np.sqrt((i ** 2).sum())).sum() for z in np.linspace(.005, .5, 991)]; w.append(100 * np.linspace(.005, .5, 991)[int(np.argmin(e))])
    note('oscillators', 'Pulse width at knob 1, 3, 5, 7, 9 (either side of 50 % sounds the same)', 'square near 5: manual', ' '.join(f'{x:.1f} %' for x in w), 'square at 5' if w[2] > 47 else 'NOT square at 5', 'service manual, panel')

def levels():
    fig, ax = plt.subplots(1, 2, figsize=(11.5, 4.3)); lv = (1, 2, 3, 4, 5, 6, 7, 8, 9, 10)
    def both(l): return play(program(['aSaw', 'bSaw'], mixA=l, mixB=l, freqA=4, freqB=5), '48', 2.5, 2.5, 1.0)[SR:SR + 65536]
    with ThreadPoolExecutor(4) as ex: B = list(ex.map(both, lv))
    im, pk = [], []
    for y in B:
        pk.append(db(np.abs(y).max()))
        S = np.abs(np.fft.rfft(y * np.blackman(len(y)))); q = np.fft.rfftfreq(len(y), 1 / SR); fa = freq(y, 120, 142); fb = freq(y, 145, 420); on = np.zeros(len(q), bool)
        for c in (fa, fb): on |= np.abs(q - c * np.maximum(1, np.round(q / c))) < 4 + .004 * q # the oscillators drift
        im.append(10 * np.log10((S[~on & (q > 30) & (q < 4000)] ** 2).sum() / (S[on] ** 2).sum()))
    ax[0].plot(lv, im, color=BLUE, marker='o', label='everything off both oscillators\' harmonics, to 4 kHz'); ax[0].set(title='Two sawtooths: sidebands and noise against the OSC level knobs', xlabel='OSC A and B', ylabel='dB'); ax[0].legend(loc='upper right'); ax[1].plot(lv, pk, color=BLUE, marker='o'); ax[1].set(title='Peak, one voice, VOLUME 10', xlabel='OSC A and B', ylabel='dBFS (0 = 10 V)'); save(fig, '8-levels')
    for l in (3, 5, 10): note('levels', f'Intermodulation of two sawtooths at level {l}', 'forum reports of sidebands above 5, no figures, mostly about the Rev 4', f'{im[l - 1]:.0f} dB', 'no measured reference', 'none')
    y = play(program(mixA=0, mixB=0), '60', 3, 3, 1.0)[SR:2 * SR]; z = play(program(), '0', 1, 3, 1.0)[2 * SR:]; note('levels', 'Noise, VOLUME 10, key held with the mixer closed / no key', 'none found for this instrument', f'{db(y.std()):.1f} / {db(z.std()):.1f} dBFS rms', 'no reference', 'none')
    y = play(program(['bTri', 'filtKbd'], mixB=0, cutoff=5, resonance=10), '60', 3, 3, 1.0)[SR:2 * SR]; f = freq(y, 60, 12000); h = harmonics(y, f, 8); note('levels', 'Self-oscillation alone, RESONANCE 10', 'a sine: manual', f'{f:.0f} Hz, harmonics {db(np.sqrt((h[1:] ** 2).sum()) / h[0]):.0f} dB, {db(np.abs(y).max()):.1f} dBFS', 'sine with a little distortion', 'service manual 4-5')
    for c, kb, k, want in ((2, 1, '81', 440), (2, 1, '93', 880), (5, 0, '60', 440 * 2 ** -.75), (10, 0, '60', 440 * 2 ** 4.25)):
        y = play(program(['bTri'] + ['filtKbd'] * kb, mixB=0, cutoff=c, resonance=10), k, 2, 2, 1.0)[SR:2 * SR]; f = freq(y, 20, 20000); note('levels', f'Filter oscillating, CUTOFF {c}, keyboard {"on, key " + k if kb else "off"}', f'{want:.0f} Hz by procedure 4-20 and 1 octave per volt', f'{f:.0f} Hz', f'{1200 * np.log2(f / want):+.0f} c, the knob being read in 120 steps of 100 c', 'service manual 4-20')

def voices():
    fig, ax = plt.subplots(1, 2, figsize=(11.5, 4.2)); C = []; P = []
    def one(a): u, k = a; y = play(program(['bSaw'], mixB=5), '69', 2, 2, .8, u, k)[SR // 2:]; z = play(program(['filtKbd'], cutoff=4, resonance=10), '69', 2, 2, .8, u, k)[SR // 2:]; return u, k, 1200 * np.log2(freq(y, 400, 480) / 440), db(y.std()), freq(z, 60, 9000)
    with ThreadPoolExecutor(4) as ex: R = list(ex.map(one, [(u, k) for u in (1, 2, 3) for k in range(5)]))
    for u in (1, 2, 3):
        r = [x for x in R if x[0] == u]; f = np.array([x[4] for x in r]); c = 1200 * np.log2(f / np.median(f)); l = np.array([x[3] for x in r]); note('voices', f'Unit {u}: pitch / level / filter between its five voices', 'Auto-Tune: a few cents; level trimmed alike (4-22); filters trimmed by ear, drifting', f'{min(x[2] for x in r):+.1f} to {max(x[2] for x in r):+.1f} c / {np.ptp(l):.2f} dB / {np.ptp(c):.0f} c', 'spread is an estimate from part tolerances', 'no measured reference')
        ax[0].plot(range(1, 6), [x[2] for x in r], marker='o', lw=0, ms=8, color=(BLUE, ORANGE, AQUA)[u - 1], label=f'unit {u}'); ax[1].plot(range(1, 6), c, marker='o', lw=0, ms=8, color=(BLUE, ORANGE, AQUA)[u - 1])
    ax[0].set(title='Oscillator B of each voice, key A4', xlabel='voice', ylabel='cents from 440 Hz', ylim=(-6, 6)); ax[1].set(title='Filter of each voice', xlabel='voice', ylabel='cents from the middle one'); ax[0].legend(loc='upper right', ncol=3); save(fig, '9-voices')

todo = sys.argv[4:] if sys.argv[4:] != ['all'] else 'amplifiers mixer envelope output filter oscillators levels voices'.split()
for name in todo: globals()[name]()
json.dump(rows, open(f'{OUT}/{"-".join(todo) if len(todo) < 8 else "all"}.json', 'w'), indent=1)
