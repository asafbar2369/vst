# Third-party material in the D-50 machine

IA-LA D-50 is an independent, unofficial project, not affiliated with or endorsed by Roland
Corporation or the Lemus maintainers. Roland, D-50 and D-550 are Roland's trademarks, used
only to name the instrument this software imitates.

## Code in this tree or linked into the build

| Component | Where | Licence | Version | Use |
|---|---|---|---|---|
| Lemus | the whole `d50/` tree | AGPL-3.0 (`d50/LICENSE`) | lemus-dev/lemus `60d0c5c8114b4fd6bf36fffa73fc5350adb0fd76` | Plug-in host framework, build system, offline host, test runner. The D-50 machine is this project's work on top of it. |
| PicoFaceD5 engine | `machines/d50/third_party/picofaced5` | GPL-3.0-or-later (`LICENSE.GPL-3.0` there), © Michi71 | Michi71/PicoVintageSynthCollection `523cf0d3807b00a039381f55cfd3e8a229b8ca28` (2026-12-07) | The LA synthesis engine, vendored. First committed unmodified; every change since is marked `[IA-LA D-50 modification]` and listed in `ENGINE.md`. `d5_pcm_table.h` is generated from its `d5_sample_table.json` (word offsets only, no PCM). |
| JUCE | fetched at configure time, not in this repository | AGPL-3.0 or the JUCE commercial licence | 8.0.15, `91ad83ae34a81e0833b1a2b0866f54846370ae53` | Audio plug-in and GUI framework. Used here under AGPL-3.0. |
| VST3 SDK (inside JUCE) | as above | MIT, © 2025 Steinberg Media Technologies GmbH | VST 3.8.0, as shipped with JUCE 8.0.15 | VST3 wrapper. VST is a trademark of Steinberg Media Technologies GmbH. |
| IBM Plex Mono, JetBrains Mono | `d50/third_party/fonts` | SIL Open Font Licence 1.1 | as in the tree | GUI fonts. |
| pluginval | downloaded by the Windows CI workflow only | GPL-3.0 | 1.0.4 | Validation of the built VST3. Not linked or shipped. |

**Licence compatibility.** GPL-3.0-or-later code may be combined with AGPL-3.0 code (GPL-3.0
section 13 and AGPL-3.0 section 13). The combined plug-in is therefore distributable under
AGPL-3.0, with the PicoFaceD5 files keeping their GPL notice. Anyone who receives a binary is
entitled to the corresponding source, and anyone using it over a network to the source as
AGPL-3.0 section 13 describes.

## Consulted, nothing copied

These were read to understand or check the D-50's behaviour. No code or data from them is in
this tree.

| Project | Licence | Revision read | What was looked at |
|---|---|---|---|
| Munt (MT-32 emulator) | LGPL-2.1-or-later | `f5b968c4faf180c7e687346a4e0ad426eee5f2af` | LA32 wave generator (the sawtooth as square × cosine), the reverb chip model that PicoFaceD5's stand-in is based on. |
| Nuked-MT32 | GPL-2.0-or-later | `5b4e239c68526ae9d7f83eb48fa72bde828330a3` | LA32 chip-level structure. |
| dsynkant | GPL-2.0-or-later | `dc1bfa998f7c4532e87763a3a36068a6644e2397` | An unfinished D-50/D-550 emulator (its README: "no sound" yet): its parameter layout. |
| MAME `src/mame/roland/roland_d50.cpp` | BSD-3-Clause | as fetched December 2026 | Clock and memory map: LA32 at 32.768 MHz, PCM ROM layout (IC30, or IC30 + IC29). |
| fm1-d50 | GPL-3.0-only for its app sources, with a linking exception for a proprietary binary SDK (its `LICENSE`) | `d282307433032a691d1be0fd0bee1ad198968e05` | Only its `RESEARCH.md` notes, for the 32 kHz measurement against recordings of a real D-50. Its code and its SDK were not used. |

## Roland documents read

Read for the behaviour they document. None is included in this repository.

- D-50 Owner's Manual, Advanced Course: `https://static.roland.com/assets/media/pdf/D-50_OM.pdf`
- D-550 Owner's Manual: `https://static.roland.com/assets/media/pdf/D-550_OM.pdf`
- Roland D-50 software synthesizer manual: `https://static.roland.com/assets/media/pdf/D-50_Software_Synthesizer_eng03_W.pdf`

## Material that is not and must not be in this repository

The D-50 PCM ROM and program firmware, Roland's factory patch banks and any other bank files,
the panel photograph, and Roland's manuals are not part of this project and are not
redistributed. The plug-in reads the user's own PCM ROM dump at run time and refuses any file
whose checksum is not the D-50's. Without it, PCM partials are silent: no substitute samples
stand in for Roland's PCM.

A private build (`D50_PRIVATE_PCM=ON` with a private input folder) can embed the user's own ROM,
banks and photograph. Such a build contains material no one has licensed for redistribution
and must stay with the person who owns those inputs.
