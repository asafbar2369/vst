# Comparison with KORG's plug-in

**Status: not tested.** KORG's plug-in was not installed, run or taken apart. What its public documentation says is in
[RESEARCH/OFFICIAL_KORG_VST_ANALYSIS.md](RESEARCH/OFFICIAL_KORG_VST_ANALYSIS.md). It is not a reference for the hardware: KORG itself lists changes, such as a
resonant filter. 

## What is ready

`ws_ab` writes a test suite (a bank and a MIDI file), `ws_ab_record` plays it through any VST3 and records it, and `ws_ab` compares two recordings in pitch, level,
envelope, spectrum and time. Step by step: [AB_TESTING.md](AB_TESTING.md). It treats the other plug-in as a black box.

| Check of the tool itself | Result |
|---|---|
| This project's VST3 against its own engine | 115 of 115 measurements match, offset 0.54 ms |
| Factory suite against itself | 120 of 120 |
| KORG's plug-in | **not run: no similarity or deviation is known** |
