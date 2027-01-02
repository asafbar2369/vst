#!/usr/bin/env python3
"""Turns the panel recipes in presets/ into programs of the instrument: plugin/VintageBank.h and the INIT
program in plugin/InitPrograms.h.

A recipe gives knob positions (0-10), and musical targets for what the panel doesn't print: semitones,
cents and hertz. Those are converted with the engine's own measured laws, below. What can't be reached
exactly is listed on the screen. Changes made after measuring the sounds are in
presets/vintage_refinements.json, each with its reason; the recipes stay as they came.

tests/firmware_tests.cpp sets the same panel in the original firmware, presses RECORD and compares.
SPDX-License-Identifier: AGPL-3.0-only"""
import json, math, pathlib, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
STEPS = 120
# Measured on unit 1 with the firmware running: FREQUENCY knob steps 0-96 are -24 to +24 semitones, two a
# semitone, above that nothing changes; FINE raises B by 0.791 cents a step; the LFO by knob step, in Hz.
FINE = 94.9 / 120
LFO = [0.05215, 0.05502, 0.05804, 0.06124, 0.0646, 0.06816, 0.07191, 0.07586, 0.08003, 0.08444, 0.08908, 0.09398, 0.09915, 0.1046, 0.1104, 0.1164, 0.1228, 0.1296, 0.1367, 0.1442, 0.1522, 0.1605, 0.1694, 0.1787, 0.1885, 0.1989, 0.2098, 0.2214, 0.2335, 0.2464, 0.2599, 0.2742, 0.2893, 0.3052, 0.322, 0.3397, 0.3584, 0.3781, 0.3989, 0.4209, 0.444, 0.4685, 0.4942, 0.5214, 0.5501, 0.5804, 0.6123, 0.6459, 0.6815, 0.719, 0.7585, 0.8002, 0.8443, 0.8907, 0.9397, 0.9914, 1.046, 1.103, 1.164, 1.228, 1.296, 1.367, 1.442, 1.521, 1.605, 1.693, 1.787, 1.885, 1.989, 2.098, 2.213, 2.335, 2.464, 2.599, 2.742, 2.893, 3.052, 3.22, 3.397, 3.584, 3.781, 3.989, 4.208, 4.44, 4.684, 4.942, 5.213, 5.5, 5.803, 6.122, 6.459, 6.814, 7.189, 7.584, 8.001, 8.441, 8.906, 9.396, 9.912, 10.46, 11.03, 11.64, 12.28, 12.96, 13.67, 14.42, 15.21, 16.05, 16.93, 17.86, 18.85, 19.88, 20.98, 22.13, 23.35, 24.63, 25.99, 27.42, 28.92, 30.52, 32.19]

def knob(x): return max(0, min(STEPS, round(x * 12)))
def lfo(hz): return min(range(len(LFO)), key=lambda k: abs(math.log(LFO[k] / hz)))

def convert(r, say):
    a, b, m, f, p = r["oscillator_a"], r["oscillator_b"], r["mixer_panel"], r["filter_panel"], r["performance"]
    amp, pm, wm = r["amplifier_envelope_panel"], r["poly_mod"], r["wheel_mod"]
    sa, sb, cents = a["coarse_offset_semitones"], b["coarse_offset_semitones"], b["fine_detune_target_cents"]
    if max(sa, sb) > 24:                                  # keep the interval and the note's name
        down = 12 * math.ceil((max(sa, sb) - 24) / 12); say(f"both oscillators {down} semitones lower: {max(sa, sb):+d} is above the knob's range")
        sa -= down; sb -= down
    # FINE only raises, by up to 95 cents. Flat of that range: a semitone down and up again. Closer than 5
    # cents to A: as far above it instead, which beats at the same speed.
    if -5 < cents < 0: say(f"detune {cents:+.1f} cents becomes {-cents:+.1f}"); cents = -cents
    elif cents < 0: sb -= 1; cents += 100
    fine = max(0, min(STEPS, round(cents / FINE)))
    assert abs(fine * FINE - cents) < 0.5
    assert -24 <= sa <= 24 and -24 <= sb <= 24
    e = f["adsr"]
    steps = [knob(x) for x in (e["attack"], e["decay"], e["sustain"], e["release"], amp["attack"], amp["decay"], amp["sustain"], amp["release"],
        f["cutoff"], f["envelope_amount"], m["osc_b"], b["pulse_width_panel"], m["osc_a"], a["pulse_width_panel"], m["noise"], f["resonance"], p["glide_panel"])]
    steps += [lfo(r["lfo"]["rate_target_hz"]), knob(wm["source_mix_panel"]), knob(pm["osc_b_amount_panel"]), knob(pm["filter_envelope_amount_panel"]), 48 + 2 * sa, 48 + 2 * sb, fine]
    wa, wb, wl, pd, wd = a["waveforms"], b["waveforms"], r["lfo"]["waveforms"], pm["destinations"], wm["destinations"]
    on = ["pulse" in wa, "saw" in wa, a["sync_to_b"], "saw" in wb, "triangle" in wb, "pulse" in wb, b["keyboard_tracking"], p["unison"],
          "FA" in pd, "PWA" in pd, "FILTER" in pd, "saw" in wl, "triangle" in wl, "pulse" in wl, f["keyboard_tracking"], p["release_enabled"],
          "FA" in wd, "FB" in wd, "PWA" in wd, "PWB" in wd, "FILTER" in wd, b["low_frequency"], False, False]
    return [s | (0x80 if o else 0) for s, o in zip(steps, on)]

def merge(r, change):
    for k, v in change.items():
        if isinstance(v, dict): merge(r[k], v)
        elif k != "why": assert k in r, k; r[k] = v

def quoted(s): return json.dumps(s, ensure_ascii=True)
def data(d): return "{ " + ", ".join(f"0x{x:02x}" for x in d) + " }"

def main():
    bank = json.loads((ROOT / "presets/vintage_70s_80s.json").read_text())["presets"]
    changes = json.loads((ROOT / "presets/vintage_refinements.json").read_text())
    assert len(bank) == 100 and len({r["name"] for r in bank}) == 100
    lines = []
    for r in bank:
        merge(r, changes.get(r["id"], {}))
        d = convert(r, lambda s: print(f"{r['id']} {r['name']}: {s}"))
        wheel = r["audition"]["mod_wheel_recommended"]
        comment = f"{r['character']}. Inspired by the sound of {r['era_inspiration']}." + (f" Try the mod wheel at {wheel * 10:g}." if wheel else "")
        lines.append(f"    {{ {quoted(r['name'])}, {quoted(r['category'])}, {quoted(r['category'])}, \"Vintage 70s-80s collection\", {quoted(comment)}, {data(d)} }},")
    assert len({l[l.index("{ 0x"):] for l in lines}) == 100
    (ROOT / "plugin/VintageBank.h").write_text("""// The VINTAGE 70s-80s presets in the instrument's own program format. Written by tools/make_vintage.py from
// presets/vintage_70s_80s.json and presets/vintage_refinements.json. Don't edit.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstdint>
#include <iterator>
struct VintagePreset { const char* name; const char* group; const char* category; const char* designer; const char* comment; uint8_t data[24]; };
inline constexpr VintagePreset kVintagePresets[] = {
""" + "\n".join(lines) + """
    { "", "", "", "", "", {} } // the end
};
""")
    init = convert(json.loads((ROOT / "presets/init.json").read_text()), lambda s: print("INIT:", s))
    f = ROOT / "plugin/InitPrograms.h"
    t = f.read_text(); at = t.index("init[24] = {"); end = t.index("};", at)
    f.write_text(t[:at] + "init[24] = " + data(init)[:-2] + " " + t[end:])

main()
