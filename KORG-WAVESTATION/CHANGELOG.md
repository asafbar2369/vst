# Changelog

## 0.1.0 (unreleased)

- Synthesis core: 32 voices, eight parts per performance, two to four waves per patch, wave sequences, mix envelope and joystick, filter with exciter,
  envelopes, LFOs, effects programs 0 to 55, four buses, multimode, user scales, analog inputs
- SysEx import, export and dump requests; ROM identification; wave map and WAV import
- Front panel after the supplied images, LCD pages, performance selection without ENTER, large display for editing
- Corrected against the first drafts: identical output for every block size, storage positions of several effect parameters
- Firmware check corrected: the H16 reads the stack pointer first, then the start address (found by comparing with MAME)
- `ws_firmware`: checks ROM files, looks for the table of wave names, disassembles the firmware (MAME's H16 disassembler)
- Windows x64 workflow, host test and packaging, adapted from the K2000 project
