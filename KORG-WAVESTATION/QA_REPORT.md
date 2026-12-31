# QA report, 2026-12-31

Everything marked *passed* ran on Windows Server 2022 (Visual Studio 2022, x64) and on Linux, unless noted. Test data is synthetic. **Nothing here
says how close the sound is to a WAVESTATION.**

| Area | Result | Evidence |
|---|---|---|
| Windows x64 compile | passed | BUILD_STATUS.md |
| Unit and engine tests | passed | 21 groups of `ws_tests`; also without findings under address and undefined-behaviour sanitizers (Linux) |
| pluginval 1.0.4, strictness 10, on the packaged file | passed | Windows only |
| Steinberg's VST3 validator | passed, 47 of 47 | Windows only |
| Host test: 30 combinations of sample rate and block size, automation, program change, state, eight instances, window opened three times | passed | `vst3-host` |
| MIDI, SysEx round trips, damaged data | passed | `sysex`, `robustness`, `control-layer` |
| PCM import: WAV, wave map, five sample formats | passed | `roms` |
| ROM identification | passed for wrong and missing files | not tested with a real ROM |
| Firmware tools | passed | `firmware-tools` |
| Effects 0 to 55 | passed: stable, silent when idle, parameters act | `all-effects` |
| Performance selection without ENTER | passed | `front-panel`, `plugin` |
| Overlaps, clipped labels, dead controls | none | every label, every LCD page on four models, 60,000 random actions |
| Window at 100, 125, 150, 200 % | looked at on Linux: clean | not looked at on Windows |
| Silent without the owner's waves | passed | `silent-without-pcm`, `vst3-host` |
| Load | 32 voices and two reverbs: 3.4 % of one core at 48 kHz (Linux) | `speed` |
| Memory allocation in the audio thread | none | `speed` |
| Reused parts | behaviour of the engine unchanged | REUSE_MANIFEST.md |
| FL Studio 25 | **not tested** | no access |
| Other DAWs, Windows 10 and 11 desktops | **not tested** | |
| Real ROMs, factory banks, all 550 performances | **blocked** | files needed |
| Comparison with an instrument or with KORG's plug-in | **blocked** | HARDWARE_COMPARISON.md |
| Listening | **not done** | cannot be done here |

## Faults found and corrected on the way

| Fault | Found by |
|---|---|
| Output differed with the host's block size | `block-independence` |
| Several effect parameters read from wrong bits | comparison of guide and Edisyn, `effects-codec` |
| LCD columns cut off by one or two characters | `front-panel` |
| Two missing or non-portable C++ details | Visual Studio, clang |
| Stack pointer and start address of the firmware exchanged | comparison with MAME |
