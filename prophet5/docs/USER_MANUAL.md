# User manual

## Install

Unpack the ZIP, keep the `ROMs` folder next to `P5-Rev3-Setup-x64.exe`, and run the setup program. It
installs the VST3 to `C:\Program Files\Common Files\VST3`, the application to `C:\Program Files\P5 Rev 3`
and the ROM files to `C:\ProgramData\P5 Rev 3\ROMs`. The programs are not code-signed, so Windows
SmartScreen may ask for confirmation.

By hand: copy `P5 Rev 3.vst3` (the whole folder) to `C:\Program Files\Common Files\VST3`, and the ROM
files to `C:\ProgramData\P5 Rev 3\ROMs`.

## Start

The instrument boots its firmware, tunes its ten oscillators and shows program 1-1, as the hardware does
after about ten seconds; here that takes a fraction of a second. MASTER TUNE starts at concert pitch
(A = 440 Hz), which is 4.6 on the knob: a little left of centre, as the circuit gives it.

In the application choose the audio device and the MIDI input under *Options*. ASIO is available.

## Playing

- Keys C1 to C6 (MIDI 36 to 96), the original's 61 keys. Velocity has no effect: the original has none.
- Pitch bend moves the pitch wheel, CC 1 the mod wheel, CC 64 is the release footswitch.
- Program change 0 to 39 selects 1-1 to 5-8.
- Right-click a knob for MIDI learn.
- The original scans its keyboard every 6 to 11 ms, so a note starts up to 20 ms after its key. That is the
  firmware's own timing and is kept.

## Programs

- Bank and number: BANK SELECT steps through the five banks, 1 to 8 pick a program. The list beside the
  display does both.
- With PRESET on, a program plays as stored. Turning a knob or pressing a switch edits it. With PRESET off
  the panel's knob positions are what you hear.
- To store: press RECORD, then a program number. Programs are kept in `%APPDATA%\P5 Rev 3\Programs.bin`;
  a project also keeps its own copy. Delete that file to return to the supplied set.
- *Load programs* and *Save programs* read and write the 1024-byte program memory.
- After a project is opened, knob pointers show their last positions, which can differ from the stored
  program, as on the hardware.

## Switches worth knowing

- RELEASE off shortens every release, whatever the knobs say. The footswitch (CC 64) overrides it.
- UNISON stacks the five voices on the lowest key; GLIDE works only there.
- A-440 sounds the reference tone. TUNE runs Auto-Tune for 7 seconds; keys are dead meanwhile.
- OSC B LO FREQ with KEYBOARD off makes oscillator B a second LFO.
- *Unit 1 to 16*: sixteen instruments with different parts tolerances. Changing it tunes again.

- The cassette buttons run the firmware's tape routine, but the plugin has no tape connected: after RECORD with
  TO CASSETTE the keys stay dead until *Power off/on*. To back up programs use *Save programs*.

## Window

A plain control window of standard components, without any design work: this release is about the sound. All
functions are ordinary plugin parameters and can be automated.
