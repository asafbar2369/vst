# Requirements checklist

Every requirement given for this project, kept up to date with each commit. `[x]` done and tested, with the version or the test;
`[~]` in progress; `[ ]` not started; `[!]` can't be done here, with the reason. Nothing leaves this list without being marked.

## A. Standing rules
- [x] Original firmware only, no invented or dummy ROMs; ROM files never in the repository, its CI or its public builds (build fails if found)
- [x] Supplied ROM data is never altered (CRC32 and SHA-1 checked at every start)
- [x] Private build starts with the embedded ROMs, without importing anything (1.0.0)
- [x] Names: "Prophet-5", "Rev 3.0"; no Rev 1, 2, 3.2 or 4 behaviour
- [x] No limiter, compressor or other processing that isn't in the instrument
- [x] No claim of 1:1 accuracy, no result reported that wasn't measured
- [x] 1.1.0 and 1.2.0 kept as backups
- [x] Self-test uses its own temporary data folder (1.2.0)

- [x] 1.3.0 kept as the reference for 1.3.1
- [x] Corrected pitch is the default for every project and every pitched preset, old or new; original tuning only by hand; MASTER TUNE at A = 440 Hz
- [x] The 40 factory programs, their numbers, the 40-step program parameter and program changes stay as they are
- [x] No import of Arturia or Analog Lab presets (cancelled)
- [x] Tests are never weakened to pass; native Windows, Wine and Linux results are told apart

## C. Release 1.3.1
| | Requirement | State |
|---|---|---|
| 1 | Recording programs: lock, merging slot by slot, atomic replacement, recovery, two instances and two programs | [x] `plugin_tests programs`, 22 checks |
| 2 | Analog accuracy: change only on evidence | [x] filter arithmetic corrected; oscillators, CEM3310, VCA, sync, PWM, unison, glide, drift and saturation unchanged, no new evidence against them |
| | POLY MOD depth | [!] open: one recording speaks for less, no cause in the circuit (`HARDWARE_COMPARISON.md`). Left as the schematic has it |
| 3 | Filter: CEM3320 model kept; cutoff, resonance, self-oscillation, drive, audio-rate modulation against ngspice | [x] 31 of 31 cases |
| 4 | 2-8 and 4-3: source of the discrepancy; ROM data unchanged; corrected versions kept apart | [x] PATCH SHEETS, 12 programs |
| 5 | Piano tuning on all 61 keys, for the new presets as well | [x] 143 of 143 presets, at most 3.8 cents off |
| 6 | Processor load: idle and playing, several instances, rates, buffers; nothing that changes the sound | [x] `PERFORMANCE.md`: where it goes, what was tried and why it was not taken |
| 7 | Output level against 1.1.0 explained, volts to digital documented; no gain, normalisation or limiter added | [x] `ACCURACY_REPORT.md` |
| 8 | Projects of 1.2.0 and 1.3.0, automation, program changes, MIDI learn | [x] 80 of 80 projects; with the old filter arithmetic 140 of 140 passages identical bit for bit, so that correction is the only change |
| 9 | 40 programs against 1.3.0 | [x] level within 0.05 dB, harmonics 0.07 dB, thirds of an octave 1.2 dB (at the top, the filter correction) |
| 10 | Panel in step with the sound: 24 knobs, lights, every way of changing a preset, INIT; no effect on sound or automation | [x] `plugin_tests sync`, 17 checks, 153 presets in both pitch modes |
| 11 | The exact files of the ZIP tested: new installation, upgrade from 1.3.0, pluginval, endurance | `ACCURACY_REPORT.md`, section 6 |
| | FL Studio 25; the firmware on real Windows | [!] can't be done here: `FL_STUDIO_TEST.md`, `selftest\RUN_TESTS.cmd` |

## B. Release 1.3.0
| | Requirement | State |
|---|---|---|
| 1 | Non-regression: 1.2.0 is the reference | [x] tag and backup; original tuning bit-identical: 40 programs in the engine, 70 passages of saved projects in the plugin |
| 2 | Analog engine unchanged: oscillators, filter, VCA, envelopes, POLY MOD, glide, unison, rate, precision | [x] same; no EQ, limiter, clipper or normalisation |
| 3 | Piano pitch: MIDI 60 = 261.63 Hz, MIDI 69 = 440 Hz, all 61 keys, every pitched preset | [x] 133 of 133 presets, at most 3.8 cents off |
| | Corrected pitch for all projects, old ones too; original tuning only by hand | [x] 40 of 40 projects of 1.2.0 |
| | Intervals, octaves, detuning, vibrato, POLY MOD kept; MASTER TUNE at A440; offsets belong to one preset in one instance | [x] |
| | FILTER CV correction checked against the service manual | [x] `PRESETS.md` |
| 4 | FACTORY 40 with names, each checked; VINTAGE 100; USER; INIT button | [x] 141 of 141 recalled, sounding, unclipped |
| | ROM data unchanged; 2-8 and 4-3 traced | [x] `PRESETS.md` |
| | Native import and export of presets and banks | [x] |
| | Arturia and Analog Lab import | cancelled by the owner; its code is removed |
| 5 | Toolbars, menus, browser, search, categories, favorites, playlists, arrows and Enter | [x] `plugin_tests window`, `keys` |
| | High DPI and 4K, nothing overlapping or clipped; panel unchanged | [x] `plugin_tests gui`, `window`; looked at in four sizes |
| | Menu crash; opening, closing, resizing in a VST3 host | [x] fixed; 40 windows, 200 sizes |
| 6 | Saving: lock between programs, merging under the lock, private temporary files, flush, atomic replacement, bounded retries, recovery; an unreadable file is never written over | [x] `plugin_tests concurrent`: 6 programs at once, 36 ended in the middle of saving; one file written without a pause while three threads read it |
| 7 | Identity, parameter IDs, 40-step program parameter, program changes, knob edits, state | [x] compared with 1.2.0 by `vst3_host compare` |
| | Fixed IDs for the other presets | [x] stored in projects, with the preset's data |
| 8 | Load against 1.2.0, several instances; no allocation or lock on the audio thread | [x] `PERFORMANCE.md` |
| 9 | Embedded ROMs verified; none in the repository or its builds | [x] |
| 10 | Windows VST3, EXE, setup program, upgrade from 1.2.0, pluginval, endurance | `ACCURACY_REPORT.md`, section 6, says what ran where |
| | FL Studio 25 | [!] can't run here: `FL_STUDIO_TEST.md` |
| | The firmware on real Windows | [!] the ROM files must not leave this project: `selftest\RUN_TESTS.cmd` |
| 11 | One ZIP with programs, source, preset libraries, manual, licenses, reports, self-test | [x] |
