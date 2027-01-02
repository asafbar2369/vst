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
