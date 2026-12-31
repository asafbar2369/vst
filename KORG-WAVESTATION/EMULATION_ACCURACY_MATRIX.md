# Emulation accuracy matrix

Classes: **hardware-level**, **firmware-based**, **verified behaviour** (checked on a real instrument), **documented** (follows KORG's documentation, not
checked on an instrument), **approximation**, **unverified assumption**, **not implemented**.

**Nothing is hardware-level, firmware-based or verified behaviour at present.** No instrument, recording, ROM or factory bank has been available.

| Area | Class | Basis | What would settle it |
|---|---|---|---|
| Data layout of performances, patches, wave sequences, multisets, scales | documented | A/D Reference Guide, appendix A4 | a real `.syx` bank |
| SysEx framing, checksum, requests | documented | same | same |
| Storage of effect parameters | documented, a few bits inferred (groups 5, 11, 17 to 22) | guide, Edisyn, round trips | performances with those effects |
| Parameter names, ranges, display | documented | guides, Edisyn | the instrument |
| 32 voices; one per wave; 1, 2 or 4 waves per patch | documented | Player's Guide | |
| Voice stealing order | unverified assumption | | playing 33+ notes on hardware |
| Eight parts, zones, modes, delays, unison, priorities | documented | guides | |
| Wave sequence structure, loops, GATE, start modulation | documented | guides | |
| Duration unit, 24 ms | third-party figure | Music Technology, January 1993 | recording of a sequence |
| Crossfade law (linear) | unverified assumption | | recording |
| Mix of A, B, C, D adds up to 100 % | documented | guide | |
| Exact X/Y mapping of the joystick | unverified assumption | | recording |
| Envelope shape: four segments, rate table in ticks | documented table; tick length 10 ms assumed | guide, RATE_TAB | recording of envelopes |
| LFO shapes and parameters | documented; frequency range assumed | guide | recording |
| Filter: 4 poles, no resonance | documented (the guide also says 12 dB once) | guide | noise sweep |
| Cutoff frequency table | unverified assumption | | noise sweep |
| Exciter | approximation | KORG only describes its purpose | noise with and without |
| PCM interpolation, 8-point windowed sinc | unverified assumption | M1 relative | pitched-up wave |
| Internal rate 31.25 kHz | inferred from the 32 MHz clock; 32 kHz is also quoted | service notes, forum | pitch of an unpitched loop |
| DAC images and output filter | approximation | M1 board values read by Lemus | recording |
| Effects: programs, parameters, series/parallel routing | documented | guide | |
| Effects: algorithms | approximation | see DSP_ARCHITECTURE.md | impulse responses |
| Firmware execution | not implemented | | ROMs, H16 core, chip register maps |
| Factory sounds | not implemented until supplied | | user's SysEx |
