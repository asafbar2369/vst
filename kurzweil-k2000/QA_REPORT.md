# QA report, version 2.0.0

- **PASS**: ran, and gave what it should.
- **FAIL**: ran, and did not.
- **SKIPPED**: not run, for a reason that is no missing file. Says nothing.
- **BLOCKED**: not run, because a file or device is missing. Says nothing.

## With the original engine ROMs of OS v3.87C

Linux, GCC 13, 2.8 GHz server. The setup ROM, the sample ROMs, the effects ROM and the display font were not there.

| Checks | PASS | FAIL | SKIPPED | BLOCKED |
|---|---|---|---|---|
| Engine, `k2_tests` (338) | 318 | 0 | 2 | 18 |
| No memory allocated on the audio thread, `k2_rt_tests` (4) | 4 | 0 | 0 | 0 |
| App, window and VST3, `k2_app_tests` (57) | 53 | 2 | 0 | 2 |
| 68000 vectors (261,894) | 260,032 | 1,862, all known (accuracy report) | about 55,600 address errors not compared | 0 |

**The two FAILs are `app_no_late_blocks` and `speed`, and they are open.** With all 24 voices, some blocks take longer than their time on this server: half of
them need 1.4 to 2.4 of 2.67 ms. It passed in two runs and failed in the others, the last one with nothing else running. In
`speed`, at 44.1 kHz with blocks of 128, 24 voices take 55 to 66 % of one core, and 5 to 129 of
10,335 blocks are late. The server is a virtual one and slower than most studio PCs; how a real PC does is not known. In the DAW, set a
buffer of 256 or more, or 512 on a slow computer. K2000 Reborn asked for 25 % of a core in `speed`, on its author's computer; the limit
is 75 % now, and no late block.

`app_drives` fails for the user root, who can write to files that are read-only. It passed with an ordinary user's rights, and counts as
PASS above.

## Without any ROM, on GitHub

Run [52959377248](https://github.com/asafbar2369/vst/actions/runs/52959377248) of commit c4deedd: Windows Server 2022 with Visual Studio 2022, and Ubuntu 24.04 with GCC.
Every push runs all of it again.

| Checks | Windows | Linux |
|---|---|---|
| Engine, `k2_tests` | 192 PASS, 0 FAIL, 2 SKIPPED, 144 BLOCKED | the same |
| `k2_rt_tests` | 2 PASS, 0 FAIL, 0 SKIPPED, 2 BLOCKED | the same |
| `k2_app_tests` | 20 PASS, 0 FAIL, 0 SKIPPED, 39 BLOCKED | 20 PASS, 0 FAIL, 0 SKIPPED, 37 BLOCKED |
| pluginval 1.0.4, strictness 10 of 10 | PASS | not run |
| Install silently, load the VST3, start the app, uninstall | PASS | there is none |
| 68000 vectors | not run | PASS: no more differ than are known |

## What the brief asked for

| Asked for | Result | Check |
|---|---|---|
| 44.1, 48, 88.2, 96, 192 kHz, each with blocks of 64 to 2048 | PASS: pitch the same to 0.001 cent, level to 0.009 dB | `app_vst3_rates_and_blocks` |
| Several instances | PASS: four for a minute sound the same as each alone | `app_together` |
| Saving and opening projects | PASS, also while playing, damaged, and in any order | `app_state_*` |
| Automation | PASS: all controls and eight macros reach the OS | `app_macros`, `app_panel_controls`, `engine_controls` |
| MIDI | PASS: a full line for 4 s, 16 channels, broken messages, clock | `vast_midi_line_full`, `vast_multitimbral`, `snd_broken_midi`, `host_clock*` |
| Every control of the window | PASS: each button, slider, wheel and key works the machine | `app_panel_*`, `app_vast_editor`, `app_effects_editor`, `app_browser` |
| Window like the design picture | PASS: mean difference 1.5 of 255, without the display and the readouts, which show the real machine | `app_panel_like_the_design`, `tools/gui/compare.py` |
| Memory errors and leaks | Engine: PASS in the 215 checks that ran, none with an error or a leak. The V.A.S.T. checks and some others did not run this way, and **the window was not checked for 2.0.0** | address and undefined-behaviour sanitizers, on Linux |
| Speed | **FAIL** with 24 voices and small blocks on the test server, see above | `speed`, `app_no_late_blocks` |
| pluginval, strictest level | PASS, without ROMs, so with a silent plugin | GitHub, Windows |
| Installer: install, load, start, uninstall | PASS | GitHub, Windows |
| 31 algorithms with the real microcode | PASS: 2,196 programs | `vast_algorithm_1` to `_31` |
| 199 factory programs | **BLOCKED**: setup ROM, sample ROMs | `snd_effect_follows_program`, `machine_setup_rom`, `app_thunder` |
| RM-1 and RM-2 | **BLOCKED**: expansion ROMs | `rom_id_expansions_are_optional` |
| Effects of the DigiTech firmware | **BLOCKED**: effects ROM | `fx_*`, `snd_reverb_tail`, `snd_power_cycle_effect` |
| Comparison with a real K2000 | **BLOCKED**: no K2000 and no recording | |
| FL Studio 25 | **BLOCKED**: no Windows desktop here | |

## Blocked and skipped checks, by name

- BLOCKED, needs RM-1 or RM-2 expansion ROMs: `rom_id_expansions_are_optional`
- BLOCKED, needs all setup ROMs: `app_setup_roms`
- BLOCKED, needs effects ROM: `fx_loads_effects`, `fx_parameter`, `fx_response`, `fx_chorus`, `fx_dry`, `fx_headroom`, `fx_loud`, `fx_dies_away`, `fx_silent_while_loading`, `fx_speed`, `snd_reverb_tail`, `snd_fast_program_changes`, `snd_power_cycle_effect`
- BLOCKED, needs engine ROM v1.0C, setup ROM, sample ROMs, effects ROM: `snd_hash_effect`
- BLOCKED, needs setup ROM: `machine_setup_rom`
- BLOCKED, needs setup ROM v6.0: `fw387_setup_6`
- BLOCKED, needs setup ROM, sample ROMs: `app_thunder`
- BLOCKED, needs setup ROM, sample ROMs, effects ROM: `snd_effect_follows_program`
- SKIPPED: `fw_blank_ram_shows_hard_reset` (v3.87C does not ask with blank memory; v1.0C does), `rom_id` (it looks for the full set of original ROMs)

## What was not tested

- FL Studio, or any other DAW. To check in FL Studio 25: Options, Manage plugins, Find installed plugins, then add `KURZWEIL K2000` as a
  generator.
- The Windows build with ROMs. The same source ran with them on Linux.
- Sound cards, ASIO drivers and MIDI keyboards, and Windows 10 or 11 on a real computer.

## Bugs with a check of their own

| Bug | Check |
|---|---|
| Notes from the DAW came back out of MIDI out, without a setup ROM | `app_midi_out` |
| Glides that change the sample play out of tune (fixed in 1.3.0) | `calvin_portamento_changes_sample` |
| One side of stereo samples missing (fixed in 1.3.0) | `calvin_stereo` |
| Effects on separate output A | `own_rom_separate_output_a_is_dry` |
| Clicks from the level boost | `mix_stage_attack_keeps_the_wave`, `mix_stage_boost_changes_do_not_click` |
| Audio thread waits while saving | `ram_copy_does_not_grow` |
| Effects memory not in 20-bit words | `fx_words_*` |
| 68000: shifts, division, ADDQ and SUBQ | `m68k_*`, and the vectors |
| Program changes and channels (issue #8) | not reproduced; `vast_rapid_presets`, `vast_multitimbral` |

## Run it again

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DK2_BUILD_APP=ON
    cmake --build build --config Release --parallel

Then start `k2_tests`, `k2_rt_tests` and `k2_app_tests`, or `tools/run_tests.sh` for one process and one log per check. Put your ROM
dumps in `roms/` first to run the blocked ones.
