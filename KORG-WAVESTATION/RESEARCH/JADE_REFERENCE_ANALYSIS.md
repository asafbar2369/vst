# JADE reference analysis

Retrieved: 2026-12-31

## Identity and limits

JADE is a Roland **JD-990** emulator by **The Usual Suspects**, part of the open-source `gearmulator` project. It is a benchmark for method only. It contains no WAVESTATION code or data.

- Read directly: the project's [README][readme], [CMakeLists.txt][cmake] and [changelog][log] on GitHub (version 2.2.33).
- Not read: the JADE source code itself. The GitHub API refused this session, and the source was not cloned.
- Chip-level details below marked **Reported** come from search summaries of press coverage and trace back to developer statements.
- JADE was not run, and no comparison was made.

## Verified facts

| Topic | Fact | Source |
|---|---|---|
| Project aim | "emulates the used ICs of various musical devices to run the original firmware - aka ROM - as audio plugins" | [README][readme] |
| Licence | GPLv3 | [README][readme] |
| Build | CMake, C++20-capable compiler, JUCE plug-ins; `gearmulator_SYNTH_JADE` option | [README][readme] |
| Formats | FST (VST2-compatible), VST3, AU, CLAP, LV2 | [README][readme] |
| Platforms | 64-bit x86 and ARM; Windows 7+, macOS 10.13+, Linux | [README][readme] |
| Release | Alpha first shipped as 2.2.10; public coverage in early December 2026 | [changelog][log], [BPB][bpb] |
| Companion | Jade FX runs external audio through the JD-990 effects | [changelog][log] |
| Stack Mode | Up to 8 emulated units share notes, up to 192 voices | [changelog][log] |

## Architecture

| Block | Description | Status |
|---|---|---|
| Main CPU | H8/500-family core, later rewritten "for performance and accuracy" | Confirmed ([changelog][log]) |
| CPU part number | Hitachi H8/570, with an undocumented microcoded ISP engine that had to be recovered | Reported ([Lockergnome][lg]) |
| Sample player | "EP chip" with DPCM decoding | Confirmed ([changelog][log]); part MB87731A Reported |
| Filter and amp | TVF with band-pass and low-pass state registers in a voice register file | Confirmed ([changelog][log]); part MB87424A, 14x18-bit multiplier and 28-bit accumulator Reported |
| Effects | Two CSP chips (TC6088AF) running their original code through a JIT recompiler | Reported |
| Output | 24 voices at 44.1 kHz; optional analog output emulation | Voices and rate Reported; analog option Confirmed ([changelog][log]) |

The firmware therefore handles voice allocation, envelopes and LFOs. The plug-in does not re-create them by ear.

## ROM handling

- The user supplies firmware **version 1.05** (512 KiB) and **three 2 MiB wave ROMs** ([Jade page][jade]).
- ROMs are not distributed and the Plugin Manager does not download them ([installation guide][inst]).
- Wave ROMs are identified by **content hash, not filename**. Truncated or corrupt files are rejected at load ([changelog][log]).
- Firmware other than the validated version is rejected, because it booted and then misbehaved "in ways that look like emulation bugs" ([changelog][log]).
- SR-JV80 boards and PCM cards are optional ([Jade page][jade]).
- Waveform names are read from the wave ROMs ([changelog][log]).

## GUI approach

- Skinned editor with an emulated 320x80-dot LCD. The LCD is drawn once at a fixed multiple of its real resolution, then scaled, so dots stay even ([changelog][log]).
- The LCD is interactive: soft-key labels highlight the matching panel button, right-click acts as EXIT, and values can be dragged ([changelog][log]).
- A separate patch editor and a patch browser with categories sit alongside the panel ([changelog][log]).

## Bugs worth learning from

All from the [changelog][log].

| JADE issue | Lesson for WAVESTATION |
|---|---|
| Wrong saturation limit in DPCM decoding caused distortion and DC offset | Regression-test decoding and check DC on every wave |
| TVF state registers swapped, multiplier shift wrong | Test the filter alone, before patches |
| Firmware bug slowed envelopes by about 2.1x after SysEx receive | Test envelope timing after a dump as well as before |
| Dense controller data delayed notes, because MIDI input ran at 31.25 kbaud | Coalesce host automation; keep notes ahead of controllers |
| Notes hung on host stop | Test transport stop with sustain held |
| Offline bounce ran slowly on macOS | Test offline render separately |

## Principles to adopt

1. **State the method honestly.** JADE runs original firmware on emulated chips. If ours re-implements behaviour from documentation, call it a reconstruction and do not claim the same accuracy.
2. **Never bundle ROMs.** Identify them by hash, check size, reject unknown versions with a clear message.
3. **Work at the native sample rate** and resample once at the output.
4. **Keep integer precision explicit** in filter, envelope and mix code.
5. **Separate the engine from the plug-in**, so it can be tested without a host.
6. **Render the 64x240 LCD once** at an integer multiple, then scale. (Size from the WAVESTATION specifications.)
7. **Keep a changelog** that records accuracy fixes with their cause.

## Is the same approach open to WAVESTATION?

A low-level emulation would need the parts listed in the local service notes: HD641016 (H16) CPU, MB87726 (TG88) tone generator, MB87727 (DF88) filter and mixer DSP, MB87405 (MDE) effects, and the MB622472 gate array. The original firmware and wave ROM dumps would also be required.

The service notes give pin functions and block descriptions, **not** the internal algorithms of the three custom chips. JADE is reported to have needed silicon analysis for its equivalents. Without that, the chips' internal behaviour remains **unknown**, and a documentation-based reconstruction is the realistic route.

**Licence caution:** gearmulator is GPLv3. Copying its code would place GPLv3 obligations on the combined work. This document uses ideas only.

[readme]: https://github.com/dsp56300/gearmulator/blob/main/README.md
[cmake]: https://github.com/dsp56300/gearmulator/blob/main/CMakeLists.txt
[log]: https://github.com/dsp56300/gearmulator/blob/main/doc/changelog.txt
[jade]: https://theusualsuspects.io/downloads/jade
[inst]: https://theusualsuspects.io/docs/installation-guide
[bpb]: https://bedroomproducersblog.com/2026/12/04/the-usual-suspects-jade-2/
[lg]: https://lockergnome.com/jade-roland-jd-990-decapped-synth-emulator/
