# KORG WAVESTATION (unofficial emulation, VST3)

A software instrument for Windows x64 that rebuilds the KORG WAVESTATION, EX, A/D and SR: wave sequencing, vector synthesis, 32 voices, effects,
SysEx formats and the front panel with its LCD menus.

**Status: 0.2.0. Playable. Not a finished 1:1 emulation.**

- It contains **no KORG sounds, samples or firmware**. Without any files it plays 16 demonstration performances of its own, with computed waves.
- With your own SR firmware and RAM banks it plays the SR's factory performances with their original parameters and original effect programs.
- Waves whose ROM you have not loaded are replaced by **computed substitutes that are not KORG's sounds**. The display then says `SUBSTITUTE PCM`.
  The strict mode (gear, *Missing waves: silent*) leaves them silent instead.
- The sound has **not been compared with a real instrument or with KORG's plug-in**. What is verified and what is assumed:
  [EMULATION_ACCURACY_MATRIX.md](EMULATION_ACCURACY_MATRIX.md).

Independent software, not affiliated with or endorsed by KORG Inc. KORG and WAVESTATION are trademarks of KORG Inc.

| Topic | File |
|---|---|
| Install and first steps | [INSTALL.md](INSTALL.md) |
| Which files to supply | [ROM_REQUIREMENTS.md](ROM_REQUIREMENTS.md) |
| What is missing or unproven | [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md) |
| Test results and measurements | [QA_REPORT.md](QA_REPORT.md), [RENDER_CHECK.md](RENDER_CHECK.md) |
| Comparing it with another WAVESTATION | [AB_TESTING.md](AB_TESTING.md) |
| Building it yourself | [BUILD_INSTRUCTIONS.md](BUILD_INSTRUCTIONS.md) |
| Licences | [LICENSES.md](LICENSES.md) |
