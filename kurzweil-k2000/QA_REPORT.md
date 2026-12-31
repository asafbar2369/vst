# QA report, version 1.4.0

A skipped check did not run and says nothing. Every skip is for a missing ROM.

Windows Server 2022 (Visual Studio 2022) and Ubuntu 24.04 (GCC), on GitHub, run
[52932481956](https://github.com/asafbar2369/vst/actions/runs/52932481956) of commit d091612. After it only this report and a few
sentences in the documents changed; every push runs all of it again.

| Checks | Windows | Linux |
|---|---|---|
| Engine, `k2_tests` | 192 passed, 91 skipped, 0 failed | 192 passed, 91 skipped, 0 failed |
| No memory allocated on the audio thread, `k2_rt_tests` | 2 passed, 2 skipped, 0 failed | 2 passed, 2 skipped, 0 failed |
| App and VST3, `k2_app_tests` | 22 passed, 41 skipped, 0 failed | 22 passed, 39 skipped, 0 failed |
| pluginval 1.0.4, level 10 of 10, no ROMs | passed | not run |
| Installer: silent install, load the VST3, start the app, uninstall | passed | none |
| 68000 vectors | not run | 260,032 of 261,894, the rest known (see the accuracy report) |

pluginval passed over Steinberg's own validator, because that program was not there; it did not run.

Also run once on Linux, not on GitHub: all engine checks with the address and undefined-behaviour sanitizers, and loading the VST3
under valgrind. Neither found anything.

## What was not tested

- Anything with a Kurzweil or DigiTech ROM: starting the operating systems, factory programs, all 31 algorithms with the real microcode,
  effects presets, disks, sequencer, saving of a real memory. With no ROM the plugin is silent, so pluginval saw a silent plugin.
- FL Studio, or any other DAW. To check in FL Studio 25: Options, Manage plugins, Find installed plugins, then add
  `K2000 Unofficial` as a generator.
- Sound cards, ASIO drivers and MIDI keyboards, and Windows 10 or 11 on a real computer.
- A K2000. There is no comparison with hardware.

## Bugs with a check of their own

| Bug | Check |
|---|---|
| Glides that change the sample play out of tune (fixed in 1.3.0) | `calvin_portamento_changes_sample` |
| One side of stereo samples missing (fixed in 1.3.0) | `calvin_stereo` |
| Effects on separate output A | `own_rom_separate_output_a_is_dry` |
| Clicks from the level boost | `mix_stage_attack_keeps_the_wave`, `mix_stage_boost_changes_do_not_click` |
| Audio thread waits while saving | `ram_copy_does_not_grow` |
| Effects memory not in 20-bit words | `fx_words_*` |
| 68000: shifts, division, ADDQ and SUBQ | `m68k_*`, and the vectors |
| Skipped checks counted as passed | the count itself |

From issue #8, "program changes keep the program before" and "sounds stay on channels 1 to 3" have no check: neither could be
reproduced without ROMs, and neither is claimed to be fixed.

## Run it again

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DK2_BUILD_APP=ON
    cmake --build build --config Release --parallel

Then start `k2_tests`, `k2_rt_tests` and `k2_app_tests`. Put your ROM dumps in `roms/` first to run the skipped ones.
