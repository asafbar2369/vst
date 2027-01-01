# Changelog

## 0.2.0

**Corrected**

- **Patches with two waves played only one, patches with four played two.** The stored number of waves was read wrongly in 0.1.0.
- Waves B to D of a patch: modulation polarity; parallel effect routing started silent; Master Volume acts after the converter.
- Pitch shifters shift, flangers and harmonic choruses sweep at full depth, no click when an effect program starts.
- After a program change from the host, the patch pages still showed the previous sound's patch.
- A filter's guard value became one step of noise in the converter model. A reset now restarts the random generator.

**New**

- Plays without any file: 16 demonstration performances and a computed substitute for each of the 484 waves, labelled `SUBSTITUTE PCM`. Strict mode: missing
  waves stay silent. Both are saved with the project.
- SR firmware: its eight ROM banks, its control laws and its own effect programs, run on a model of the effects chip.
- EX and A/D firmware: their preset bank ROM11, for owners without the SR firmware.
- EX expansion ROMs: 119 waves decoded. Wave ROMs 814 to 817 are mapped automatically once they are there.
- Import of whole folders with banks that refer to other banks; SysEx parameter changes.
- Installer; standalone program; `ws_render_check`; `ws_ab` and `ws_ab_record` for comparisons; `ws_library`.

## 0.1.0

- Synthesis core: 32 voices, eight parts per performance, two to four waves per patch, wave sequences, mix envelope and joystick, filter with exciter,
  envelopes, LFOs, effects programs 0 to 55, four buses, multimode, user scales, analog inputs
- SysEx import, export and dump requests; ROM identification; wave map and WAV import
- Front panel after the supplied images, LCD pages, performance selection without ENTER, large display for editing
- Corrected against the first drafts: identical output for every block size, storage positions of several effect parameters
- Firmware check corrected: the H16 reads the stack pointer first, then the start address (found by comparing with MAME)
- `ws_firmware`: checks ROM files, looks for the table of wave names, disassembles the firmware (MAME's H16 disassembler)
- Windows x64 workflow, host test and packaging, adapted from the K2000 project
