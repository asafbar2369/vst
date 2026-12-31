# Technical audit, version 2.0.0

31 December 2026. Nothing that was called finished before was taken for granted: each area was held against the source, Kurzweil's service
manual (K2000/K2000R, read in the [Internet Archive](https://archive.org/details/kurzweil_K2000_K2000R_SERVICE_MANUAL)), the code of the
original OS v3.87C, and checks that ran.

- **PASS**: ran, and gave what it should. **FAIL**: ran, and did not. **SKIPPED**: not run, no file missing. **BLOCKED**: could not run, because
  a file or device is missing.
- A PASS is about what the line says and no more. None says that the sound is that of a real K2000: there was none to compare with.

## In short

| | |
|---|---|
| Defects found by this audit and corrected | 8 |
| Checks that fail now | 0 |
| Blocked without files | the K2000's own samples (8 sample ROMs), the display's own letters (1 font ROM) |
| Blocked without devices | comparison with a K2000, FL Studio 25 |

**It is not a finished replacement for a K2000.** It is a K2000 with its OS, its V.A.S.T. synthesis, its factory programs and its effects, and
with empty sockets where the sample ROMs belong. Most factory programs play those samples, and are silent or incomplete until they are there.

Setup ROMs and the effects ROM came in during the audit. All of them were recognised by checksum and imported from the owner's ZIP files as
they were: setup v1.2TS (from chips marked V1.30), v1.0, v6.0 and K2VX v5.00, and `K2audio v4`. The v3.54 (Janis) engine in one of the ZIP
files is not used: this emulator is locked to v3.87C.

## Kurzweil's own verdict on this hardware

The engine ROM of v3.87C holds the factory diagnostic, version 2.1.15 (service manual, 4.11 to 4.14). It now runs on the emulated K2000, by the
wheel turned at power-on, as in the manual. It is the nearest thing to a judge from outside that was to be had.

| Its item | It says | Result |
|---|---|---|
| LCD | Success | PASS, after a correction |
| Boot EPROM | Success | PASS |
| PSRAM, program memory | Success | PASS |
| I/O port, interrupts | Success | PASS |
| MIDI UART, with a cable from Out to In | Success | PASS |
| Floppy, with a blank disk of 1.44 MB | Success | PASS |
| SCSI, a disk with number 0 | Direct, PASS | PASS |
| 1st and 2nd NVRAM, with the power switched off between | Complete, Success | PASS |
| Sound RAM | Ok, 8 MB in each of 4 sockets of both banks | PASS |
| Calvin and Hobbes, steps 1 and 2: the chip's number, the memory of all three chips | PASS | PASS, after a correction |
| Calvin and Hobbes, steps 3 to A: sums over what the chips make of the sample ROM | FAIL | **BLOCKED**: needs the sample ROMs. Some steps also read registers inside the chip that are not emulated, so they may fail even then |
| Setup EPROM, sound ROM | Not Found, without those ROMs | the setup ROM's own check: PASS (`machine_setup_rom`); sound ROM **BLOCKED** |
| Sampling option | Not Found | not emulated |

The check `fw_kurzweils_diagnostic` runs these again, all but the sound RAM, which takes several minutes and was run by hand. The manual's "Calvin test" (2.17.4: 24
layers, the pitch wheel slowly over 2400 cents, "smooth with no glitches") is `vast_calvin_test`: PASS.

## Area by area

### 1. CPU and the OS v3.87C

| Item | Result | Evidence |
|---|---|---|
| 68000 instructions | PASS, with known differences | 260,032 of 261,894 vectors; the 1,862 others are in CHK, LINK A7 and STOP (accuracy report) |
| The OS starts, by its original ROMs, known by checksum | PASS | `fw_*`, `fw387_*` |
| Every page of the OS that a button leads to | PASS: 240 pages opened, 58 titles, no fault of the CPU, and it still plays | `fw_every_menu` |
| Thirty minutes of random music | PASS: no bad sample, no fault, silent at the end, all 24 voices as before | `vast_long_play` with `K2_LONG_PLAY=30` |

### 2. ROMs, memory map, hardware

| Item | Result | Evidence |
|---|---|---|
| Files known by content, damaged or foreign ones refused, imported once | PASS | `rom_id*`, `app_*roms*` |
| Memory map, timers, interrupts, serial, floppy, SCSI, battery memory | PASS | Kurzweil's diagnostic, above |
| All four setup ROMs: chosen, each with a memory of its own | PASS | `app_setup_roms`, `machine_setup_rom`, `fw387_setup_6` |
| Full set of ROMs | **BLOCKED** | 8 sample ROMs and the display font are missing |

### 3. V.A.S.T.

| Item | Result | Evidence |
|---|---|---|
| All 31 algorithms, each block with every function that the OS offers there | PASS: 2,196 programs, the fast DSP and the exact one bit for bit the same | `vast_algorithm_1` to `_31` |
| Filters, resonance, oscillators | PASS: 0.4 dB off the ideal curves at most | `vast_filters`, `vast_resonance`, `vast_oscillators` |
| Rounding and word lengths inside the chips | not shown | needs a K2000 |

### 4. Envelopes, LFOs, FUNs, modulation, layers, voices

| Item | Result | Evidence |
|---|---|---|
| Envelopes, ASRs | PASS: on the page's times and levels, in the OS's 20 ms steps | `vast_envelopes`, `vast_asr` |
| 26 LFO shapes, 36 FUN formulas | PASS | `vast_lfos`, `vast_funs` |
| 32 layers, 24 voices, stealing, mono, legato, portamento | PASS | `vast_layers`, `vast_polyphony`, `vast_stealing_storm`, `vast_mono_legato_portamento` |

### 5. Samples, interpolation, filters, pitch

| Item | Result | Evidence |
|---|---|---|
| Pitch | PASS: 1.0 cent off at most; the OS counts in cents | `vast_pitch` |
| Loops, stereo, reverse, to and fro, one shot, changes of the sample in a glide | PASS | `calvin_*`, `vast_loop_and_stereo` |
| The faster interpolator is the old one, bit for bit | PASS: 21,600,000 outputs | compared by hand |
| Samples in the K2000's ROM | **BLOCKED** | 8 files |

### 6. Effects, fixed point, converters, analog

| Item | Result | Evidence |
|---|---|---|
| Effects DSP: 20-bit memory, 16-bit converters, limits | PASS, with test programs | `fx_words_*`; service manual |
| The DigiTech firmware: 47 effects loaded, their parameters, impulse responses, chorus, headroom, loading without noise | PASS: responses within 0.52 dB of an independent calculation, chorus ±12.4 cents of 12.2 | `fx_*` |
| Every effect ends in silence | PASS: all 47, after a correction | `fx_dies_away` |
| The OS chooses the effect of each program, and how much of it | PASS: all 37 of the setup ROM, dry, half and wet | `vast_effects_through_the_os` |
| Effects against a real DSP-256XL | not shown | needs recordings |
| 18-bit converters | PASS: noise 110.0 dB below a sine, ideal 110.1. Off at first | `own_rom_converters` |
| Separate outputs dry, effects in MIX only, both sides mixed before the effects | PASS | `own_rom_*`; service manual 2.10, 2.11 |
| A cable in a separate output takes it out of MIX | not emulated | known limitation |
| Analog filter at 25 kHz, noise, distortion | not emulated: the manual gives no values that could be used, and none were made up | |

### 7. MIDI

| Item | Result | Evidence |
|---|---|---|
| Velocity | PASS: within 0.15 dB of the page's line | `vast_amp_and_velocity` |
| Pitch and modulation wheel, channel and key pressure, foot, breath, data, sustain, sostenuto, volume | PASS: 1199.0 of 1200 cents, pedals hold what they should | `vast_playing_aids` |
| 16 channels, a full line for 4 s, clock, broken messages, no stuck notes | PASS | `vast_multitimbral`, `vast_midi_line_full`, `vast_clock`, `snd_broken_midi` |

### 8. Programs

| Item | Result | Evidence |
|---|---|---|
| Reading and writing `.krz`, disks, banks; save, rename, delete, search, favourites | PASS | `app_browser`, `app_two_disks_at_once`, `fw387_floppy_*`, `fw387_scsi_*` |
| Program changes 30 ms apart, with notes held | PASS | `vast_rapid_presets` |
| Factory programs: the OS lists, chooses and shows each by its name | PASS: 199 (v1.2TS), 599 (K2VX v5.00), 299 (v1.0), 199 (v6.0) | `fw_factory_programs` |
| How factory programs sound | **BLOCKED** | sample ROMs |

### 9. The window

| Item | Result | Evidence |
|---|---|---|
| Like the design picture | PASS: @GUI@ | `app_panel_like_the_design`, `tools/gui/compare.py` |
| Sharp at any size | PASS: lettering is drawn as vectors, 50 to 200 % | `app_panel_*` |

The display shows the real OS, so its text is not that of the picture. "32-Voice" and "Arpeggiator" are printed as drawn; a K2000 has 24 voices and
no arpeggiator.

### 10. Every control

| Item | Result | Evidence |
|---|---|---|
| Buttons, sliders, wheels, alpha wheel, 61 keys | PASS: each one was worked with the mouse, and the machine or the OS answered | `app_panel_buttons`, `app_panel_controls`, `app_panel_keys`, `app_panel_wheel`, `app_panel_window_buttons` |
| Editors for V.A.S.T., modulation and effects, and the browser | PASS: they change the program in the K2000's memory | `app_vast_editor`, `app_effects_editor`, `app_browser` |

### 11. Sound quality, delay, load

| Item | Result | Evidence |
|---|---|---|
| Clicks, dropouts, clipping | PASS | `mix_stage_*`, `calvin_clean`, `vast_calvin_test`, `app_no_late_blocks` |
| Delay from MIDI to sound | PASS: 2.00 to 3.92 ms in the machine; the rest is told to the DAW | `vast_note_timing`, `engine_latency` |
| Load with 24 voices | PASS: @SPEED@ of one core at 2.8 GHz | `speed` |

### 12. Memory, crashes, threads, instances

| Item | Result | Evidence |
|---|---|---|
| Memory errors, undefined behaviour | PASS: 215 engine checks | AddressSanitizer, UndefinedBehaviorSanitizer |
| Leaks | PASS: none in 9 checks of the window and the projects | valgrind. In two of them it also reports undefined values while a picture is written as PNG; the pictures are byte for byte the same whatever the memory was filled with, so nothing is wrong with them |
| Races between threads | PASS in six checks, after a correction | ThreadSanitizer |
| No memory allocated on the audio thread | PASS | `k2_rt_tests` |
| Several instances | PASS: four for a minute sound as each does alone | `app_together` |

Not run under valgrind: the V.A.S.T. editor and the browser, whose checks have time limits that it can't keep, and the V.A.S.T. checks of the
engine. They pass without it.

### 13. Sample rates, blocks, automation, projects

| Item | Result | Evidence |
|---|---|---|
| 44.1, 48, 88.2, 96, 192 kHz, each with blocks of 64 to 2048 | PASS: the same pitch to 0.001 cent, level to 0.009 dB | `app_vst3_rates_and_blocks` |
| Automation | PASS | `app_macros`, `engine_controls` |
| Projects: saved, opened, damaged, while playing | PASS | `app_state_*` |

### 14. Windows

| Item | Result | Evidence |
|---|---|---|
| VST3, app and installer for x64 | PASS: built, installed, loaded, started, uninstalled | GitHub, Windows Server 2022 |
| The Windows build with ROMs | **BLOCKED** | GitHub is no place for your ROMs. The same source ran with them on Linux |

### 15. Hosts

| Item | Result | Evidence |
|---|---|---|
| pluginval 1.0.4, strictness 10 of 10 | PASS, without ROMs | GitHub, Windows |
| FL Studio 25 | **BLOCKED** | needs a Windows computer with it |

## Found and corrected

| Defect | Found by |
|---|---|
| Blocks came too late with 24 voices, which clicks: twice as fast now | `app_no_late_blocks`, `speed` |
| The app showed an empty display without a sound card, and did not say why | a picture of the app on Windows |
| Effects: what was cut off made values always lower, so echoes and reverbs left a constant behind, up to 16 % of full scale (Swimming Delay), and a click at the next program | the effects ROM, `fx_dies_away` |
| With a setup ROM but no sample ROMs, the plugin opened on a silent program and did not say why. Now it says so, and starts on a program that sounds | the owner's set of ROMs, `app_setup_roms` |
| Display chip: it never said that a byte of an automatic read is ready, and Kurzweil's test waited for ever | Kurzweil's diagnostic |
| Sample chip: its number could not be read | Kurzweil's diagnostic |
| Sample chip: its memory could not be read back | Kurzweil's diagnostic |
| The sample rate changed without the audio thread's lock: a wrong clock or meter for a block, in hosts that play on meanwhile | ThreadSanitizer |

The three in the display and sample chip change nothing that is heard: the OS does not use them while it plays, and the checks of the sound give the same bits as before.
