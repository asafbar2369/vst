#!/usr/bin/env python3
"""Generates core/Generated.cpp from a local checkout of Edisyn
(https://github.com/eclab/edisyn, Apache-2.0, (c) Sean Luke / George Mason University).
Usage: gen_tables.py <edisyn>/edisyn/synth/korgwavestation <core dir>"""
import re, sys, json, os
src, out = sys.argv[1:3]
P = open(os.path.join(src, 'KorgWavestationPerformance.java'), encoding='utf-8').read()
A = open(os.path.join(src, 'KorgWavestationAbstract.java'), encoding='utf-8').read()
C = open(os.path.join(src, 'KorgWavestationPatch.java'), encoding='utf-8').read()

def strip(s):
    # remove comments outside string literals
    return re.sub(r'("(?:\\.|[^"\\])*")|/\*.*?\*/|//[^\n]*', lambda m: m.group(1) or '', s, flags=re.S)

def arr(text, name):
    m = re.search(r'\b' + name + r'\s*(?:\[\])*\s*=\s*new\s+\w+\s*(?:\[\])+', text)
    t = strip(text[m.end():])
    i = t.index('{'); depth = 0
    for j in range(i, len(t)):
        if t[j] == '"':
            pass
        if t[j] == '{': depth += 1
        if t[j] == '}':
            depth -= 1
            if depth == 0: break
    body = t[i:j+1]
    toks = re.findall(r'"(?:\\.|[^"\\])*"|[{}]|-?\w+', body)
    def parse(k):
        r = []; k += 1
        while toks[k] != '}':
            if toks[k] == '{':
                v, k = parse(k); r.append(v)
            else:
                v = toks[k]
                r.append(json.loads(v) if v[0] == '"' else (int(v) if re.match(r'-?\d+$', v) else v)); k += 1
        return r, k + 1
    return parse(0)[0]

FX = arr(A, 'FX'); GROUP = arr(P, 'FX_GROUP'); IDX = arr(P, 'FX_INDICES'); PCL = arr(P, 'FX_PCL_LIST'); PRE = arr(P, 'FX_PRESETS')
# Corrections to the converted storage map. Each closes a gap that a write/read round trip exposed.
def rename(g, byte, bit, new):            # the map names a parameter that the editor's own index list spells differently
    for e in PCL[g]:
        if e[0] == byte and e[1] == bit: e[3] = IDX[g][new]; return
    raise SystemExit('no such field')
rename(5, 4, 0, 7)                        # Stereo / Ping-Pong Delay feedback: the only signed 8-bit field, the only unmapped parameter
rename(17, 6, 7, 7); rename(18, 6, 7, 7)  # Chorus / Flanger - Stereo Delay: the footswitch bit
for e in PCL[11]:
    if e[0] == 2 and e[1] == 0: e[2] = 5  # Enhancer hot spot is 1..20 in Korg's guide, which needs 5 bits
for g in (19, 20):
    for e in PCL[g]:
        if e[0] == 2 and e[1] == 2: e[4] = 8  # high bits, like the delay time's next to them; confirmed: the SR system v1.15 decodes them so
RATE = arr(C, 'RATE_TAB'); WAVES = arr(A, 'WAVES')
FACT = arr(P, 'FACTORS'); CRATE = arr(P, 'CHORUS_LFO_RATE'); SPLIT = arr(P, 'SPLIT_POINTS'); FREQ = arr(P, 'FREQUENCIES')
assert len(FX) == len(GROUP) == len(PRE) == 56, (len(FX), len(GROUP), len(PRE))

# parameter labels and ranges
code = strip(P[P.index('public VBox[] buildFX'):P.index('public JComponent addFX(')])
params = {}
def add(g, i, label, lo, hi, kind): params[(int(g), int(i))] = [label, lo, hi, kind]
choice = None
for line in code.split('\n'):
    m = re.search(r'params = (\w+);', line)
    if m: choice = m.group(1)
    m = re.search(r'"class(\d+)param(\d+)"', line)
    if not m: continue
    g, i = m.groups()
    if 'buildFXDryWetMixSmall(' in line: add(g, i, 'Mix', 1, 11, 'MixSmall')
    elif 'buildFXDryWetMix(' in line: add(g, i, 'Mix', 0, 100, 'Mix100')
    elif 'new Chooser' in line:
        l = re.search(r'Chooser\("([^"]*)"', line).group(1)
        k = {'FX_SOURCES': ('ModSrc', 0, 14), 'FACTORS': ('Factor', 0, 42), 'VOCODER_BUSSES': ('Bus', 0, 3), 'CONTROL_SOURCES': ('Control', 0, 3)}[choice]
        add(g, i, l, k[1], k[2], k[0])
    elif 'new CheckBox' in line: add(g, i, 'Footswitch', 0, 1, 'OnOff')
    elif 'new LabelledDial' in line:
        l = re.search(r'LabelledDial\("([^"]*)"', line).group(1)
        lo, hi = re.search(r'color, (-?\d+), (-?\d+)', line).groups()
        add(g, i, l, int(lo), int(hi), 'Int')
def fix(g, i, **k):
    for a, v in k.items(): params[(g, i)][{'label': 0, 'lo': 1, 'hi': 2, 'kind': 3}[a]] = v
# clearer labels (the originals put half of the caption on a second line) and display kinds
for (g, i), l in {(5,9):'Input Level Mod Amt',(7,7):'Input Level Mod Amt',(5,2):'Mix Mod Amount',(7,2):'Mix Mod Amount',(10,3):'Ramp Speed Mod Amt',
    (12,8):'Out Level Mod Amt',(17,7):'Footswitch Sample',(18,1):'Flanger Delay',(18,2):'Flanger LFO Depth',(18,3):'Flanger LFO Rate',(18,4):'Flanger Feedback',
    (27,6):'Shift Mod Amount',(27,5):'Shift Mod Source',(27,3):'Max Shift',(29,1):'Modulator Sens',(29,3):'Carrier Sens',(30,1):'Modulator Sens',(30,3):'Carrier Sens',
    (6,0):'Mix A',(6,3):'Mix B',(19,3):'Reverb Mix',(20,3):'Reverb Mix',(19,6):'Reverb HF Damp',(20,6):'Reverb HF Damp',(23,6):'Dist Level',(8,7):'Footswitch Enable',(9,9):'Footswitch Enable'}.items(): fix(g, i, label=l)
for g in range(19, 26): fix(g, 0, label='Delay Mix')
for g, i in ((8,1),(9,3),(13,4),(14,2),(14,3),(15,6),(17,3),(18,3),(21,5),(22,5),(24,5),(25,3),(25,4)): fix(g, i, kind='LfoRate', lo=1, hi=100)
fix(8, 4, kind='LfoShape'); fix(9, 6, kind='Split')
for g, i in ((16,0),(16,7)): fix(g, i, kind='Freq')
fix(13, 0, kind='PhaseMix'); fix(10, 6, kind='PhaseMix')
# the storage of both Dual Mono Delay mixes is 4 bits wide: the 1..11 scale applies
fix(6, 0, lo=1, hi=11, kind='MixSmall'); fix(6, 3, lo=1, hi=11, kind='MixSmall')
fix(27, 9, lo=0, hi=100)
# ranges as the SR system v1.15 reads the fields (its decoded parameters compared with ours over all effects)
for g in (1, 2): fix(g, 5, lo=1)
for g in (12, 14): fix(g, 0, hi=10)
for g in (21, 22): fix(g, 3, hi=255)       # one byte is read, whatever the guide's range
fix(26, 2, lo=0)                          # unsigned, limited to 15

groups = max(GROUP) + 1
assert all((g, i) in params for g in range(1, groups) for i in range(len(IDX[g]))), 'missing param'
defs = []
for f, name in enumerate(FX):
    g = GROUP[f]; vals = {}
    if len(PRE[f]) != len(PCL[g]) and f: print('preset length', name, len(PRE[f]), len(PCL[g]))
    for k, (byte, bit, ln, pn, pb) in enumerate(PCL[g] if f else []):
        if k >= len(PRE[f]) or pn not in IDX[g]: continue
        i = IDX[g].index(pn); v = PRE[f][k]
        if isinstance(v, str): v = 0
        if pb == 0: vals[i] = vals.get(i, 0) | (v if ln < 0 else v & ((1 << ln) - 1))
        elif ln < 0: vals[i] = vals.get(i, 0) | ((-1 << pb) if v else 0) if ln == -1 else vals.get(i, 0) | (v << pb)
        else: vals[i] = vals.get(i, 0) | ((v & ((1 << ln) - 1)) << pb)
    d = []
    for i in range(len(IDX[g])):
        lo, hi = params[(g, i)][1:3]; v = vals.get(i, 0)
        if not lo <= v <= hi: print('clamp', name, params[(g, i)][0], v, (lo, hi)); v = min(hi, max(lo, v))
        d.append(v)
    defs.append(d)

q = lambda s: json.dumps(s, ensure_ascii=True)
hz = lambda s: float(re.sub(r'[Kk][Hh]z|Hz', '', s)) * (1000 if re.search('[Kk][Hh]z', s) else 1)
o = ['// GENERATED by tools/gen_tables.py - do not edit.',
 '// Effect storage map, ranges, presets, wave names and rate table converted from Edisyn (https://github.com/eclab/edisyn),',
 '// Copyright (c) Sean Luke / George Mason University, Apache License 2.0; in turn based on Korg\'s published SysEx documents.',
 '#include "Tables.h"', 'namespace ws {']
o.append('const std::array<int, 100> kRateTab = {{%s}};' % ','.join(map(str, RATE[:100])))
o.append('const std::array<float, 100> kFxLfoHz = {{%s}};' % ','.join(str(float(x)) + 'f' for x in CRATE[:100]))
o.append('const std::array<float, 19> kSplitHz = {{%s}};' % ','.join(str(hz(x)) + 'f' for x in SPLIT))
o.append('const std::array<float, 30> kEqHz = {{%s}};' % ','.join(str(hz(x)) + 'f' for x in FREQ))
o.append('const std::array<const char*, 43> kFactorNames = {{%s}};' % ','.join(map(q, FACT)))
o.append('const std::array<float, 43> kFactors = {{%s}};' % ','.join('%s.0f/%s.0f' % tuple(x.split('/')) for x in FACT))
for g in range(1, groups):
    o.append('static const FxParam p%d[] = {%s};' % (g, ','.join('{%s,%d,%d,FxKind::%s}' % (q(params[(g, i)][0]), *params[(g, i)][1:]) for i in range(len(IDX[g])))))
    o.append('static const FxBits b%d[] = {%s};' % (g, ','.join('{%d,%d,%d,%d,%d}' % (y, b, l, IDX[g].index(n) if n in IDX[g] else -1, pb) for y, b, l, n, pb in PCL[g])))
o.append('const std::array<FxGroup, %d> kFxGroups = {{{nullptr,0,nullptr,0},%s}};' % (groups, ','.join('{p%d,%d,b%d,%d}' % (g, len(IDX[g]), g, len(PCL[g])) for g in range(1, groups))))
o.append('const std::array<FxType, 56> kFxTypes = {{%s}};' % ',\n'.join('{%s,%d,{{%s}}}' % (q(n), GROUP[f], ','.join(map(str, defs[f]))) for f, n in enumerate(FX)))
o.append('const std::array<const char*, %d> kWaveNames = {{%s}};' % (len(WAVES), ','.join(q(w) for w in WAVES)))
o.append('}')
open(os.path.join(out, 'Generated.cpp'), 'w').write('\n'.join(o) + '\n')
