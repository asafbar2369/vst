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

## B. The list of 2 January 2027
| | Requirement | State | 1.3.0 |
|---|---|---|---|
| 1 | Analog circuit accuracy and sound quality | [x] 1.2.0, compared with recordings | [~] null test against 1.2.0 |
| 2 | ROM decoding and firmware verification | [x] 1.2.0 | [~] trace of 2-8 and 4-3, see C |
| 3 | Oscillator calibration, A = 440 Hz | [x] 1.2.0 | [~] repeat with the new build |
| 4 | Default audition at C5 in FL Studio (MIDI 60) | | [~] in the code, test missing |
| 5 | 40 factory programs with names, each checked against the program memory | | [~] names in, check table in docs/PRESETS.md missing |
| 6 | 100 VINTAGE 70s-80s presets | | [~] converted, not yet auditioned |
| 7 | INIT button, outside the folders, edit buffer only | | [~] in the code |
| 8 | Arturia and Analog Lab import | | [~] importer written, not yet compiled |
| 9 | Preset browser, menus, toolbars | | [ ] |
| 10 | Search, categories, favorites, playlists | | [~] the store, not the window |
| 11 | Hardware-style panel unchanged | [x] 1.2.0 | [~] picture comparison |
| 12 | CPU | [x] 1.2.0: five voices 15.1 to 8.8 % | [~] benchmark |
| 13 | Windows VST3, EXE, installer | [x] 1.2.0 | [ ] |
| 14 | Regression tests; FL Studio 25 | [x] 1.2.0 tests | [ ] tests; [!] FL Studio can't run here: docs/FL_STUDIO_TEST.md |

## C. Tuning of 2-8 and 4-3
- [~] ROM decoding, [~] firmware quantization, [~] DAC voltages, [~] rendered frequencies, [~] origin of the mismatch
- [x] ROM data not modified

## D. Import, in detail
- [ ] IMPORT button: single preset, whole bank, several files, folders, drag and drop, format and version detection
- [ ] Oscillators, filter, envelopes, modulation, tuning, unison, glide translated; names, categories and metadata kept
- [ ] Source instrument identified; approximations labelled; unsupported parameters and effects reported
- [ ] Protected files left alone; result stored in the native format
- [ ] Every readable format tested
- [!] Comparison with reference renders of Arturia's products: none are available here, and their products can't be run here

## E. Browser and menus, in detail
- [ ] Top: main menu, browser, preset name, previous/next, search, INIT, Save, Save As, Import, Export, MIDI Learn, scaling
- [ ] Browser: banks and folders, search, categories and characteristics, favorites, playlists, information, designer, sorting and filtering, keyboard and mouse
- [ ] Libraries: FACTORY, VINTAGE 70s-80s, ARTURIA IMPORTED, ANALOG LAB IMPORTED, USER, FAVORITES
- [ ] File menu: New, Save, Save As, Import Preset, Import Bank, Export Preset, Export Bank, Settings, Resize Window
- [ ] Bottom: CPU, MIDI channel, current parameter value, active voices, Panic
- [ ] High DPI and 4K, nothing overlapping or clipped, every item works, fast with thousands of presets, own visual identity
- [ ] No added latency, no change to the signal path

## F. Delivery
- [ ] One ZIP: VST3, EXE, installer, source, preset libraries with the recipe manifest and the factory mapping, test reports
