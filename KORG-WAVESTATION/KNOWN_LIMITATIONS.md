# Known limitations (0.1.0)

## Blocked until files arrive

- **No authentic sound yet.** No KORG PCM, bank or firmware was available. The plug-in is silent until you load waves. The tests use generated tones.
- **The PCM ROMs cannot be used without a wave map.** The directory and the coding inside the chips are unknown (ROM_REQUIREMENTS.md).
- **No comparison** with a real WAVESTATION or with KORG's own plug-in was made. No claim about closeness in sound is possible.
- **FL Studio 25 was not used.** The VST3 is checked with pluginval, Steinberg's validator and a JUCE host only.

## Approximations

- Cutoff scale, envelope and LFO times, amplitude curve, modulation depths and the exciter are estimates, all collected in
  `SOURCE/core/Calibration.h`. KORG publishes no figures for them.
- One wave sequence time unit is 24 ms on the internal clock: a third-party figure.
- The effects follow the documented programs, parameters and routing. The algorithms inside are this project's own.
- Which voice is taken when all 32 are in use is a choice of this project.
- The firmware is not executed, so firmware bugs and exact timing are not reproduced.
- The dot layout of the LCD pages is this project's own. Names, soft keys and fields follow KORG's guides.
- Where a few high bits of the parameters of the dual-delay effects (parameter groups 19 to 22) sit in the SysEx data is inferred.

## Missing

- SysEx parameter changes (functions 41h and 42h). Bank and single dumps, and dump requests, do work.
- MIDI transmit from the panel other than dumps; the MIDI pages STATUS, REMAP, RECEIVE and PERFORMANCE MAP.
- The preset choices behind MACROS: EDIT PATCH has MODULE instead, with every parameter those macros set.
- Foot pedal assignment: the pedals have fixed controllers (shown under GLOBAL > FOOT).
- Memory cards as such: the CARD bank is filled by SysEx.
- Portamento: the instrument has none.

## Appearance

- The window follows the supplied mock-up of the keyboard. The A/D and SR do not have their own rack panels.
- A real SR has a display of 2 x 16 characters and 32 multisets. Here every model has the 240 x 64 display and 16 multisets.
- `_ □ ×` of the mock-up are left out: a plug-in cannot minimise or close the window of its host.
- Below about 2000 pixels of width the small text of the LCD is finer than the screen, as in the mock-up. The large display is there for that.
