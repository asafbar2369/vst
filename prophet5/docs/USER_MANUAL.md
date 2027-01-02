# User manual

## Install

Run `Prophet-5-Rev-3.0-Setup-x64.exe`. It installs the VST3 to `C:\Program Files\Common Files\VST3` and the application
to `C:\Program Files\Prophet-5 Rev 3.0`. Windows SmartScreen may ask for confirmation, because the programs are not
code-signed. Without the setup program: copy the folder `Prophet-5.vst3` to `C:\Program Files\Common Files\VST3`;
the EXE runs from anywhere.

Coming from version 1.1.0: the setup program replaces it, and your programs and settings are taken over. Rescan plugins in
your DAW, because the file has a new name; old projects then find the plugin. The output is about 12 dB lower than in 1.1.0.

In the **private build** your ROM files are inside the plugin and the application. There is nothing to load.
The **public build** has none: put them in a `ROMs` folder next to the setup program before you run it (see
`ROM_MANIFEST.md`).

## Start

The instrument boots its firmware, tunes its ten oscillators and shows program 1-1, as the hardware does
after about ten seconds; here that takes a fraction of a second. MASTER TUNE starts at concert pitch
(A = 440 Hz), which is 4.6 on the knob: a little left of centre, as the circuit gives it.

In the application choose the audio device and the MIDI input under *Options*. ASIO is available.

## Playing

- Keys C1 to C6 (MIDI 36 to 96), the original's 61 keys. Velocity has no effect: the original has none.
- Pitch bend moves the pitch wheel, CC 1 the mod wheel, CC 64 is the release footswitch.
- Program change 0 to 39 selects 1-1 to 5-8. The host's own preset list shows the same 40 programs.
- Right-click a knob for MIDI learn.
- The original scans its keyboard every 6 to 11 ms, so a note starts up to 20 ms after its key. That is the
  firmware's own timing and is kept.

## Choosing presets with the computer keyboard

| Key | |
|---|---|
| Up / Down | previous / next preset; goes on into the neighbouring bank |
| Left / Right | the same preset in the previous / next bank |
| Enter | loads the selected preset |
| Esc | drops a selection that is not loaded yet |

*PRESETS* at the top opens and closes the list. It shows all 40: the **active** one on red, the **selected** one in an amber frame. Nothing changes in
the sound until Enter. A click selects, a double click loads.

The keys work when the instrument's window has the focus: click into it once. (The application has it from the
start.) The plugin never takes the focus by itself, and it uses only these keys without Ctrl, Shift or Alt. Everything else,
such as the space bar, letters and function keys, goes on to the DAW. If you click the on-screen piano, letter keys play notes until you click elsewhere.

## Programs

- Bank and number: BANK SELECT steps through the five banks, 1 to 8 pick a program. The list in
  the bar at the top does both.
- With PRESET on, a program plays as stored. Turning a knob or pressing a switch edits it. With PRESET off
  the panel's knob positions are what you hear.
- To store: press RECORD, then a program number. Programs are kept in `%APPDATA%\Prophet-5 Rev 3.0\Programs.bin`;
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
  TO TAPE the keys stay dead until *Power off/on*. To back up programs use *Save programs*.

## Window

- **Knobs**: drag up or down, or use the mouse wheel. Shift is ten times finer. A double click returns to the start position,
  a right click opens MIDI learn. The value is shown in the bar at the top.
- **Switches** light as the firmware drives them. **Wheels**: PITCH springs back to the centre, MOD stays.
- **Size**: drag the lower right corner, or pick 50 to 235 % at the top right. The size is kept with the project.
- The keys show every note, from MIDI, the host or the mouse.
- Unit, power, and loading and saving of programs are beside the preset list.

All 26 knobs, 37 switches and 2 wheels are plugin parameters and can be automated.
