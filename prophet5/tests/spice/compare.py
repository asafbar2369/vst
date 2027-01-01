"""Filter: the engine's model against ngspice on the same network.
   python3 compare.py <filter_trace program>      (needs ngspice and numpy)
This checks the numerical solution (step size, one-sample-old diode voltages, oversampling), not the
component values, which both sides share. SPDX-License-Identifier: AGPL-3.0-only"""
import os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np

source = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'filter.cir.in')).read()
trace = os.path.abspath(sys.argv[1])
gain = lambda hz: 2 * np.pi * hz * 150e-12 / (1 / 100e3 + 1 / 1e6)
# name, pole Hz, resonance current, input current, input Hz, seconds, limit dB (None: oscillates freely, amplitude only)
cases = [('no resonance, poles 2 kHz, 1 kHz in', 2000, 0, 10e-6, 1000, .03, -40),
         ('resonance 5, poles 500 Hz, 200 Hz in', 500, 25e-6, 20e-6, 200, .05, -40),
         ('resonance 5, poles 4 kHz, 3 kHz in', 4000, 25e-6, 20e-6, 3000, .02, -40),
         ('self-oscillating, poles 1 kHz, 110 Hz in', 1000, 45e-6, 5e-6, 110, .06, None)]

def run(case, folder, k):
    name, pole, icr, amp, hz, T, limit = case
    s = source
    out = os.path.join(folder, f'c{k}')
    for a, b in dict(G=gain(pole), ICR=icr, AMP=amp, HZ=hz, T=T, OUT=out).items(): s = s.replace(f'@{a}@', str(b))
    open(out + '.cir', 'w').write(s)
    subprocess.run(['ngspice', '-b', out + '.cir'], capture_output=True)
    d = np.loadtxt(out)
    text = subprocess.run([trace, *map(str, (gain(pole), icr, amp, hz, T))], capture_output=True, text=True).stdout
    m = np.array([[float(x) for x in l.split()] for l in text.splitlines()])
    y = np.interp(m[:, 0], d[:, 0], d[:, 1])
    s = slice(len(y) // 4, None)
    err = 20 * np.log10(np.sqrt(np.mean((m[s, 1] - y[s]) ** 2)) / np.std(y[s]))
    a, b = np.ptp(y[s]) / 2, np.ptp(m[s, 1]) / 2
    ok = abs(b / a - 1) < 0.02 and (limit is None or err < limit)
    print(f"  {'PASS' if ok else 'FAIL'}  {name}: ngspice {a:.3f} V peak, engine {b:.3f} V peak, difference {err:.1f} dB" + (' (free phase)' if limit is None else ''))
    return ok

with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(4) as pool:
    results = list(pool.map(lambda k: run(cases[k], folder, k), range(len(cases))))
sys.exit(0 if all(results) else 1)
