"""Filter: the engine's model against ngspice on the same network.
   python3 compare.py <filter_trace program> [part/parts]      (needs ngspice and numpy)
This checks the numerical solution (step size, one-sample-old diode voltages, oversampling, a fixed number of
Newton steps) from the lowest to the highest cutoff, quiet to overloaded, with and without resonance, oscillating
and swept. It does not check the component values, which both sides share. SPDX-License-Identifier: AGPL-3.0-only"""
import os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np

source = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'filter.cir.in')).read()
trace = os.path.abspath(sys.argv[1])
VT = float(subprocess.run([trace, 'vt'], capture_output=True, text=True).stdout or 0.0257)
def control(hz): # pin 12 for a pole there
    want, lo, hi = 2 * np.pi * hz * 150e-12 / (1 / 100e3 + 1 / 1e6), -.2, .4
    for _ in range(80):
        m = (lo + hi) / 2; g = .9 * np.exp(-m / VT)
        if g / (1 + (g / 3) ** 4) ** .25 > want: lo = m
        else: hi = m
    return lo

# name, pole Hz, resonance current A, input A, input Hz, seconds, octaves swept, kind
# kind 'same': waveforms compared; a number is the limit in dB. 'free': oscillates, so pitch and height.
cases = []
def add(name, pole, icr, amp, hz, T, kind, octaves=0, depth=0, rate=0): cases.append((name, pole, icr, amp, hz, T, octaves, kind, depth, rate))
for pole, T in (20, .4), (100, .1), (500, .05), (2000, .03), (8000, .01), (16000, .008):
    add(f'cutoff: poles {pole} Hz, {pole} Hz in, no resonance', pole, 0, 10e-6, pole, T, -40 if pole < 10000 else -35) # 12 samples a period there
for icr in 10e-6, 20e-6, 28e-6: add(f'resonance: {icr*1e6:.0f} uA, 1 kHz in, poles 1 kHz', 1000, icr, 5e-6, 1000, .04, -40)
for amp in 1e-6, 20e-6, 40e-6, 60e-6, 120e-6: add(f'drive: {amp*1e6:.0f} uA, 200 Hz in, poles 1 kHz, 15 uA', 1000, 15e-6, amp, 200, .04, -35)
for amp in 40e-6, 120e-6: add(f'drive, wide open: {amp*1e6:.0f} uA, 1 kHz in, poles 16 kHz', 16000, 15e-6, amp, 1000, .01, -30)
for pole, T in (65.4, 4), (261.6, .2), (1046.5, .06), (4186, .02), (10000, .012): add(f'self-oscillation, 45 uA, poles {pole:.0f} Hz', pole, 45e-6, .3e-6, pole, T, 'free')
for icr in 36e-6, 60e-6, 75e-6: add(f'self-oscillation, {icr*1e6:.0f} uA, poles 1 kHz', 1000, icr, .3e-6, 1000, .08 if icr > 40e-6 else .25, 'free')
add('envelope: five octaves up from 200 Hz in 30 ms, 20 uA, 220 Hz in', 200, 20e-6, 20e-6, 220, .03, -35, 5)
add('envelope: five octaves down from 6.4 kHz in 30 ms, 20 uA, 220 Hz in', 6400, 20e-6, 20e-6, 220, .03, -35, -5)
add('envelope: seven octaves up from 100 Hz in 4 ms, overloaded, 330 Hz in', 100, 25e-6, 60e-6, 330, .004, -30, 7)
# Deep modulation leaves bands that are nearly empty and show every rounding: the same equations at 1.5 MHz come to
# 0.3 dB, at the engine's 192 kHz to 2.9. Before the correction of the pole frequency (1.3.0) it was 11.9.
for pole, depth, rate, limit in (500, 1, 330, .5), (2000, 1.5, 440, .5), (2000, 3, 440, 3), (4000, 2, 1300, 3):
    add(f'Poly-Mod on the oscillating filter: poles {pole} Hz, +-{depth} octaves at {rate} Hz', pole, 45e-6, .3e-6, pole, .06, f'{limit}', 0, depth, rate)

def rms(x): return np.sqrt(np.mean(x ** 2))
def harmonics(x, hz, fs): # whole periods, Hann; total harmonic distortion in dB
    n = int(int(len(x) / fs * hz) / hz * fs); x = x[-n:] * np.hanning(n); t = np.arange(n) / fs
    a = [abs(np.sum(x * np.exp(-2j * np.pi * k * hz * t))) for k in range(1, 9) if k * hz < 90e3]
    return a[0] * 4 / n, 20 * np.log10(np.sqrt(sum(y * y for y in a[1:])) / a[0])
def pitch(x, fs):
    x = x - x.mean(); i = np.nonzero((x[:-1] < 0) & (x[1:] >= 0))[0]; c = i - x[i] / (x[i + 1] - x[i])
    return fs * (len(c) - 1) / (c[-1] - c[0]) if len(c) > 2 else 0

def run(k, folder):
    name, pole, icr, amp, hz, T, octaves, kind, depth, rate = cases[k]
    vc, sweep, depth = control(pole), octaves * np.log(2) * VT, depth * np.log(2) * VT
    s, out = source, os.path.join(folder, f'c{k}')
    step = min(5e-6 if T > 1 else 2e-6, 1 / pole / 2 ** (max(octaves, 0) + cases[k][8]) / 150)
    for a, b in dict(VC=vc, VT=VT, SWEEP=sweep, ICR=icr, AMP=amp, HZ=hz, T=T, DEPTH=depth, RATE=rate, OUT=out, STEP=step).items(): s = s.replace(f'@{a}@', repr(float(b)) if a != 'OUT' else b)
    open(out + '.cir', 'w').write(s)
    log = subprocess.run(['ngspice', '-b', out + '.cir'], capture_output=True, text=True)
    if not os.path.exists(out): return False, f'  FAIL  {name}: ngspice gave nothing. ' + (log.stdout + log.stderr)[-400:]
    d = np.loadtxt(out)
    m = np.array([[float(x) for x in l.split()] for l in subprocess.run([trace, *map(str, (vc, icr, amp, hz, T, sweep, depth, rate))], capture_output=True, text=True).stdout.splitlines()])
    if d[-1, 0] < .99 * T: return False, f'  FAIL  {name}: ngspice stopped at {d[-1, 0]:.4f} s'
    y, e, fs = np.interp(m[:, 0], d[:, 0], d[:, 1]), m[:, 1], 192000
    a = len(y) // 4 if not octaves else len(y) // 20
    if kind == 'free':
        a = len(y) * 2 // 3; y, e = y[a:], e[a:]; py, pe = pitch(y, fs), pitch(e, fs)
        cents, level = 1200 * np.log2(pe / py), 20 * np.log10(np.ptp(e) / np.ptp(y))
        ok = abs(cents) < 10 and abs(level) < .2
        return ok, f"  {'PASS' if ok else 'FAIL'}  {name}: ngspice {py:.1f} Hz {np.ptp(y)/2:.2f} V, engine {cents:+.1f} cents {level:+.2f} dB"
    if isinstance(kind, str): # the phase is free: third-octave bands within 30 dB of the strongest
        a = len(y) // 3; w = np.hanning(len(y) - a); f = np.fft.rfftfreq(len(w), 1 / fs)
        Y, E = (np.abs(np.fft.rfft((x[a:] - x[a:].mean()) * w)) ** 2 for x in (y, e))
        o = 3 * np.log2(np.maximum(f, 1) / 1000) # bands with soft edges: a thin line near a hard one would jump between two
        by, be = (np.array([(S[g] * (.5 + .5 * np.cos(np.pi * (o[g] - q)))).sum() + 1e-30 for q in range(-14, 14) if (g := np.abs(o - q) < 1).any()]) for S in (Y, E))
        on = by > by.max() * 1e-3; diff = 10 * np.log10(be[on] / by[on]); level = 10 * np.log10(E.sum() / Y.sum())
        ok = np.sqrt(np.mean(diff ** 2)) < float(kind) and abs(level) < .3
        return ok, f"  {'PASS' if ok else 'FAIL'}  {name}: engine {level:+.2f} dB, thirds of an octave {np.sqrt(np.mean(diff ** 2)):.2f} dB rms, {np.abs(diff).max():.2f} at most"
    y, e = y[a:], e[a:]
    err, level = 20 * np.log10(rms(e - y) / np.std(y)), 20 * np.log10(np.std(e) / np.std(y))
    ok, more = err < kind and abs(level) < .15, ''
    if not octaves:
        (_, ty), (_, te) = harmonics(y, hz, fs), harmonics(e, hz, fs); more = f', harmonics {ty:.1f} / {te:.1f} dB'
        ok = ok and (abs(te - ty) < (.5 if ty > -50 else 3) or max(te, ty) < -75) # under -75 dB it is enough that both are
    return ok, f"  {'PASS' if ok else 'FAIL'}  {name}: ngspice {np.ptp(y)/2:.3f} V, engine {level:+.3f} dB, difference {err:.1f} dB{more}"

part, parts = map(int, sys.argv[2].split('/')) if len(sys.argv) > 2 else (0, 1)
with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(4) as pool:
    results = list(pool.map(lambda k: run(k, folder), range(part, len(cases), parts)))
for _, text in results: print(text)
print(f'{sum(ok for ok, _ in results)} passed, {sum(not ok for ok, _ in results)} failed')
sys.exit(0 if all(ok for ok, _ in results) else 1)
