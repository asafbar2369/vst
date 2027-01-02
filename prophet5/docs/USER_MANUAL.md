# User manual

## Install

Run `Prophet-5-Rev-3.0-Setup-x64.exe`. It installs the VST3 to `C:\Program Files\Common Files\VST3` and the application
to `C:\Program Files\Prophet-5 Rev 3.0`. Windows SmartScreen may ask for confirmation, because the programs are not
code-signed. Without the setup program: copy the folder `Prophet-5.vst3` to `C:\Program Files\Common Files\VST3`;
the EXE runs from anywhere.

Coming from version 1.3.0: the setup program replaces it, and everything goes on as before. New: the knobs show the sound that plays, and the folder PATCH SHEETS.

Coming from version 1.2.0: the setup program replaces it, too. Programs, settings, projects, automation and MIDI program changes go on working.
One thing changes on purpose: **every project now opens in corrected pitch**, so a key plays its note as on a piano. 1-1 and many others used to sound
three semitones higher. To hear a project as it was, click *PITCH: CORRECTED* at the bottom, or MENU > Original Tuning, and save it.

Coming from 1.1.0: also rescan plugins in your DAW, because the file has a new name. The output is about 12 dB lower than in 1.1.0.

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
- C5 in FL Studio is MIDI 60, middle C. In corrected pitch every preset with a pitch plays a C there, 261.63 Hz, and A = 440 Hz at MIDI 69.
- Program change 0 to 39 selects 1-1 to 5-8. The host's own preset list and its automation know the same 40 programs as before.
  Bank select CC 0 = 80 before a program change 0 to 99 selects VINTAGE 001 to 100.
- Right-click a knob for MIDI learn, or click MIDI LEARN, touch a knob and move the controller.
- The original scans its keyboard every 6 to 11 ms, so a note starts up to 20 ms after its key. That is the
  firmware's own timing and is kept.

## Choosing presets with the computer keyboard

| Key | |
|---|---|
| Up / Down | previous / next preset; goes on into the neighbouring bank |
| Left / Right | the same preset in the previous / next bank |
| Enter | loads the selected preset |
| Esc | drops a selection that is not loaded yet |

*PRESETS* at the top opens and closes the browser: the **active** preset is red, the **selected** one has an amber frame. Nothing changes in
the sound until Enter. A click selects, a double click loads, *AUDITION C5* plays middle C.

The keys work when the instrument's window has the focus: click into it once. (The application has it from the
start.) The plugin never takes the focus by itself, and it uses only these keys without Ctrl, Shift or Alt. Everything else,
such as the space bar, letters and function keys, goes on to the DAW. If you click the on-screen piano, letter keys play notes until you click elsewhere.

## Toolbars and browser

- **Top**: menu, browser, previous and next, the preset's name, search, INIT, SAVE, SAVE AS, IMPORT, EXPORT, MIDI LEARN, size.
- **Bottom**: load of the audio thread, MIDI channel, pitch mode, the value of the knob you move, sounding voices, PANIC.
- **Libraries**: FACTORY (the 40 programs), VINTAGE 70s-80s (100), PATCH SHEETS (12 factory programs with the pitches of the Owner's Manual), USER (yours), FAVORITES, and playlists. Click a column to sort it. Category, characteristics and designer narrow the list;
  the search looks in names, and in everything else the list shows.
- **INIT** loads a plain sound into the edit buffer. No stored program changes.
- **SAVE** writes your changes into the preset if it is one of yours, else it asks for a name. FACTORY and VINTAGE can't be overwritten.
- **Import**: `.p5preset`, `.p5bank`, 1024-byte program memories, .vstpreset files of this plugin, ZIP files and folders; also by dropping them on the window. **Export**: a preset or a bank.
- Several instances and programs can save at the same time. Every file is replaced in one step, so that a crash leaves the old or the new one.
- What each preset is, and how its pitch is corrected: `PRESETS.md`.

## Programs

- Bank and number: BANK SELECT steps through the five banks, 1 to 8 pick a program. The browser does both.
- With PRESET on, a program plays as stored. Turning a knob or pressing a switch edits it. With PRESET off
  the panel's knob positions are what you hear.
- To store: press RECORD, then a program number. What you record in corrected pitch is stored as you heard it. Programs from older versions are corrected when they are
  recalled, like the factory ones. Programs are kept in `%APPDATA%\Prophet-5 Rev 3.0\Programs.bin`;
  a project also keeps its own copy. Delete that file to return to the supplied set.
- *Load programs* and *Save programs* in the menu read and write the 1024-byte program memory.
- FREQUENCY knobs under automation play the value that is in the automation, in both pitch modes.
- The knobs show the sound that plays, also after a preset change or when a project is opened. In corrected pitch FREQUENCY A, FREQUENCY B and CUTOFF show the corrected values. On the hardware the
  knobs stay where they were left. MASTER TUNE and VOLUME belong to no program and stay where you put them.
- **NOT SAVED YET** at the bottom: a recorded program couldn't be written to the disk, for the reason given there. The plugin goes on trying; the program is also kept in the project.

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
  a right click opens MIDI learn. The value is shown at the bottom.
- **Switches** light as the firmware drives them. **Wheels**: PITCH springs back to the centre, MOD stays.
- **Size**: drag the lower right corner, or pick 50 to 235 % at the top right, or in the menu. The size is kept with the project.
- The keys show every note, from MIDI, the host or the mouse.
- Unit, power, and loading and saving of the program memory are in the menu.

All 26 knobs, 37 switches and 2 wheels are plugin parameters and can be automated.
