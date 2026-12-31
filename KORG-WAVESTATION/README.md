# KORG WAVESTATION (unofficial emulation, VST3)

A software instrument for Windows x64 that rebuilds the synthesis structure of the KORG WAVESTATION, EX, A/D and SR: wave sequencing, vector
synthesis, 32 voices, the effects programs, the SysEx formats and the front panel with its LCD menus.

**Status: early version (0.1.0). It is not a finished 1:1 emulation.**

- It contains **no KORG sounds, samples or firmware**. Until you load your own wave data it is **silent**. It never plays a substitute.
- The architecture, parameters, ranges and data formats follow KORG's documentation. The exact sound of the filter, envelopes and effects has
  **not been compared with a real instrument**. Values nobody has published are marked as such in [EMULATION_ACCURACY_MATRIX.md](EMULATION_ACCURACY_MATRIX.md).
- It emulates behaviour. It does not run KORG's firmware.

Independent software, not affiliated with or endorsed by KORG Inc. KORG and WAVESTATION are trademarks of KORG Inc.

| Topic | File |
|---|---|
| Install and first steps | [INSTALL.md](INSTALL.md) |
| Which ROMs and files to supply, and the wave map | [ROM_REQUIREMENTS.md](ROM_REQUIREMENTS.md) |
| What does not work or is unproven | [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md) |
| Test results | [QA_REPORT.md](QA_REPORT.md) |
| Building it yourself | [BUILD_INSTRUCTIONS.md](BUILD_INSTRUCTIONS.md) |
| Licences | [LICENSES.md](LICENSES.md) |
