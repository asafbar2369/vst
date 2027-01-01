# Emulation accuracy matrix

Classes: **hardware-level**, **firmware-based**, **verified behaviour** (checked on a real instrument), **documented** (follows KORG's documentation, not
checked on an instrument), **approximation**, **unverified assumption**, **not implemented**.

**No row is verified against an instrument.** *Firmware-based* means: worked out from, or run by, the SR's own operating system v1.15.

| Area | Class | Basis | What would settle it |
|---|---|---|---|
| Data layout of performances, patches, wave sequences | firmware-based | guide; the SR's banks decode without an error; 99.5 % of 25,889 values equal to those the operating system computes | |
| SysEx framing, checksum, requests | documented | same | same |
| Storage of effect parameters | documented, a few bits inferred (groups 5, 11, 17 to 22) | guide, Edisyn, round trips | performances with those effects |
| Parameter names, ranges, display | documented | guides, Edisyn | the instrument |
| 32 voices; one per wave; 1, 2 or 4 waves per patch | documented | Player's Guide | |
| Voice allocation | firmware-based | the operating system | |
| Eight parts, zones, modes, delays, unison, priorities | documented | guides | |
| Wave sequence structure, loops, GATE, start modulation | documented | guides | |
| Duration unit, 24 ms | third-party figure | Music Technology, January 1993 | recording of a sequence |
| Crossfade law (linear) | unverified assumption | | recording |
| Mix of A, B, C, D adds up to 100 % | documented | guide | |
| Exact X/Y mapping of the joystick | firmware-based for the mix values; physical travel assumed | the operating system | recording |
| Envelopes, keyboard and velocity curves, modulation depths | firmware-based | control values of 400 performances compared with the operating system: QA_REPORT.md | recording |
| LFO shapes, rates | firmware-based | the operating system | recording |
| Filter: 4 poles, no resonance | documented (the guide also says 12 dB once) | guide | noise sweep |
| Cutoff: control value | firmware-based | the operating system | |
| Cutoff: frequency for that value | unverified assumption | DF88 is not documented | noise sweep |
| Exciter | approximation | KORG only describes its purpose | noise with and without |
| PCM interpolation, 8-point windowed sinc | unverified assumption | M1 relative | pitched-up wave |
| Internal rate 31.25 kHz | inferred from the 32 MHz clock; 32 kHz is also quoted | service notes, forum | pitch of an unpitched loop |
| DAC images and output filter | approximation | M1 board values read by Lemus | recording |
| Effects: programs, parameters, series/parallel routing | documented | guide | |
| Effects with the SR firmware | firmware-based programs on a chip model with assumed details | the operating system, Lemus | impulse responses |
| Effects without it | approximation | DSP_ARCHITECTURE.md | |
| Firmware execution | effects only | H16 core | |
| Waves 397 to 515 | original data from the owner's EX ROMs | RESEARCH/PCM_ANALYSIS.md | the same waves from an SR |
| Waves 32 to 396 | **missing**; computed substitutes, no claim of similarity | | 814 to 817 |
| Factory performances | original parameters from the owner's files | FACTORY_LIBRARY_MANIFEST.json | |
