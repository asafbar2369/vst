# QA report, version 0.2.0, 2027-01-01

**Nothing here says how close the sound is to a WAVESTATION.** No instrument and no copy of KORG's plug-in was available, and nobody has listened to the result:
it was measured. Windows means Windows Server 2022 on GitHub's runners, without KORG files. Tests with the owner's ROMs ran on Linux only.

## Sound from the finished VST3

`ws_render_check` loads the plug-in as a DAW does. On Windows it was run on the plug-in **that the installer had installed**; all its measurements are in
[RENDER_CHECK.md](RENDER_CHECK.md).

| Check | Windows, installed, no files | Linux, with the owner's SR firmware, EX waves, RAM banks |
|---|---|---|
| A new instance, one chord | -36.8 dB | -23.3 dB |
| Performances | all 16 demonstrations sound, each different | **all 550 factory performances sound**, none overflows |
| The same in strict mode | silent | 181 sound; 190 have at least one loaded wave |
| Vector: joystick from centre to A, B, C, D | the timbre changes at each corner | the same |
| Wave sequences | change within one held note | the same |
| 44.1, 48, 96 kHz with blocks of 32 to 2048 | level within 0.5 dB (21 combinations) | the same |
| 1 to 48 notes | no overflow; 32 voices | the same |
| 24 switches with held notes | no gap, no overflow | the same |
| Save, open in a new instance | state identical when saved again | the same |

## Other checks

| Area | Result | Evidence |
|---|---|---|
| Windows x64 build, VST3 and standalone | passed | BUILD_STATUS.md |
| Installer: silent install, sound, silent removal | passed on Windows | BUILD_STATUS.md |
| Standalone starts and keeps running | passed on Windows | workflow |
| Unit and engine tests | passed, 38 groups; also under address and undefined-behaviour sanitizers (Linux) | `ws_tests`; 4 groups need the owner's files and were skipped on Windows: original-effects, preset-bank, sr-firmware, factory-library |
| pluginval 1.0.4, strictness 10 | passed on Windows | BUILD_STATUS.md |
| Steinberg's VST3 validator | passed on Windows, 47 of 47 | BUILD_STATUS.md |
| Host test: 30 rate and block combinations, automation, program change, state, eight instances, window | passed, 81 checks | `vst3-host` |
| Substitute waves | all 484: present, in range, loops without a step, never used in place of a loaded wave, always labelled | `substitutes`, 6907 checks |
| Performance selection without ENTER | passed | `front-panel`, `plugin` |
| Overlaps, clipped labels, dead controls | none | every label, every LCD page on four models, 60,000 random actions |
| Window at 100, 125, 150, 200 % | looked at on Linux: clean | not looked at on Windows |
| FL Studio 25 | **not tested** | no access |
| Listening beside an original instrument | **not done** | |
| Comparison with KORG's plug-in | **not done** | the tool is ready: AB_TESTING.md |

## With the owner's files

| Check | Result |
|---|---|
| Files | SR, EX and A/D firmware and EX waves equal MAME's checksums (ROM_MANIFEST.json) |
| SR factory library | 550 performances, 385 patches, 352 sequence slots; no checksum error, no value out of range, no bank reference unresolved |
| Names against the independent list at [bobbyblues.recup.ch](https://bobbyblues.recup.ch/korg_ws/ws_soundbanks.html) | RAM1, RAM2, RAM3 (WPC-12) and ROM11: all 200 performances and 140 patches at the same number. Wave sequences: the same in RAM1 (one spelling differs on the page), RAM3 and ROM11. RAM2: the page lists none; the supplied file has a copy of RAM1's names there, which no patch of RAM1 or RAM2 uses |
| Preset bank from the EX and A/D firmware | the same in all three versions; 32,672 of 32,744 bytes as in the SR |
| Waves | 462 in use, 119 loaded: 76 performances complete, 114 in part, 360 without any |
| Exported again | byte for byte the same |
| Parameters as the operating system decodes them | 25,763 of 25,889 equal |
| Pitch, cutoff value, amplitude of 400 performances against the operating system | 98.9 %, 98.8 %, 98.6 % at note 60, velocity 100; 95.3 to 96.5 % at two other points |
| EX waves | 614 of 614 zones equal to the firmware's tables; pitch 0.67 cents off on average, -8.0 at worst (RESEARCH/PCM_ANALYSIS.md) |
| Effects chip | delays within 0.1 ms; chorus 8 ms sweep at depth 100; pitch shifter +12 gives +1210 cents, -5 gives -511 |
| This VST3 against its engine in the comparison tool | 115 of 115 match |

The remaining 126 decoded values and the 1 to 5 % of control values that differ from the operating system are not explained one by one.

## Faults found and corrected in this version

| Fault | Found by |
|---|---|
| Patches with two or four waves played half of them | comparison with the firmware |
| Pitch shifters did not shift, flanger depth 16 times too small | measurement of the original programs |
| Clicks of up to -15 dB when an effect program started | `original-effects` |
| Patch pages kept the previous patch after a program change from the host | `ws_render_check`, state compared byte by byte |
| A filter's guard value of 1e-20 became a whole step in the converter model | strict mode in the host test |
| Test program overflowed the 1 MB stack on Windows | workflow |
