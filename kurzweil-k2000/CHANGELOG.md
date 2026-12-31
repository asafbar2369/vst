# Changelog

Up to 1.3.0 this is the changelog of K2000 Reborn by Anthony C. Bartman. From 1.4.0 on this is K2000 Unofficial, a program of
its own that is based on it: another name, another plugin ID and another settings folder, so both can be installed together. From
2.0.0 on it is called KURZWEIL K2000; it is as unofficial as before.

## 2.0.0

Made and checked with the original operating system v3.87C (Calvin). It is now the only one.

New:

- A new window: the front of a K2000 with its live display, after a design picture, with its lettering drawn as vectors, sharp at any size.
  V.A.S.T. and MOD edit all of a program: the algorithm as a picture to click on, every function, layers, keymap, envelopes to draw,
  LFOs, ASRs, FUNs, outputs, with undo and redo. FX edits the effect. BROWSE lists all programs, with search, banks, favourites, save, rename, delete, and import and export of `.krz` files.
- The editors read and write the memory of the K2000 itself, by its own SysEx, while it plays. The display and the editors always agree.
- Eight macros for the DAW's automation. They are the control sources MIDI22 to MIDI29 of every program.
- ROM files are imported once, by the installer or by dropping them on the window, checked, and kept for every instance.
- It runs with an incomplete set of ROMs, and lists what is missing. An empty socket is an empty socket: nothing takes its place. Without
  a setup ROM, three programs called Init, made of the K2000's own oscillators, are there to start from.
- Projects of 1.4.0 open. The plugin's ID is the same.

Gone: OS v1.0C, everything about v3.87J (Janis), the choice of colours, and the button that hid the keyboard.

Corrected:

- Effects end in silence. In 1.4.0 the 20-bit arithmetic left a constant behind, up to 16 % of full scale.
- With a setup ROM but no sample ROMs it says why factory programs are silent, and starts on one that sounds.
- The K2000's own diagnostic passes: the display chip's status, the sample chip's number and memory.
- Twice as fast with all 24 voices, and the same sound bit for bit: some blocks were late on slower computers, which clicks.
- Without a setup ROM, notes from the DAW came back out of MIDI out.
- The app says so when no sound output is open.
- The K2000's own SCSI number is respected. When it was the number of a drive, the drive answered in the K2000's place.
- `k2_tests` and `k2_app_tests` say PASS, FAIL, SKIPPED or BLOCKED for each check, and what a blocked one needs.

## 1.4.0

Sound and timing:

- The separate output A is dry. Before, it carried the effects too, which on a K2000 come out of MIX only (service manual 2.11,
  and Kurzweil's own support page).
- The effects unit calculates with 20-bit words, and its input and output pass 16-bit converters, as in the service manual.
  Before, it calculated with floating point.
- Loud passages with the level boost no longer lose the tops of their first waves, and switching the boost off no longer
  clicks. The limiter now looks 1 ms ahead; all outputs are 1 ms later for it, and the DAW is told.
- Saving no longer makes the audio thread wait while memory is allocated: a possible cause of the clicks in issue #8.
- 68000: shifts to the right by more than the operand's width set carry and extend; the time of a division that overflows;
  the time of ADDQ.L and SUBQ.L to an address register; the flags after an overflow.
- New parameter "Converters": 18 bit gives every output the word length of the K2000's converters. Ideal, as before, is
  the default.

ROMs:

- ROM files are also found inside .zip files, with their bytes swapped, with both halves in one file, or several in one file.
- An engine ROM of another version is named, for example v3.87J, with the reason why it can't be used.
- The new tool `k2rom` lists, checks and sorts ROM dumps.

Also new: a look of its own, a Windows installer, and checks that play through the whole engine without any Kurzweil ROM.
Checks that need ROMs are now counted as skipped and no longer as passed.

## 1.3.0

Three corrections of the sample chip, from the fork by leonardolopezchavira (issue #8):

- Programs with portamento play in tune, for example 99 `Modular Lead` and 70 `Lucky Lead`. When a glide reached another
  sample of the keymap, the old sample went on at the new one's speed, so notes came out at random pitches.
- Stereo samples play on both sides, for example 4 `Preview Drums`. Before, only one of the two was heard.
- The filter between the words of a sample follows the response that the fork's author measured on a K2000. The very highest
  treble is a little softer; most programs change by less than half a dB below 16 kHz.

From the same fork:

- On macOS there is also an Audio Unit, for DAWs that do not load a VST3, such as Logic Pro and GarageBand.

The releases now have an archive for macOS on Apple Silicon too, beside those for Windows and Linux.

## 1.2.1

- Setup ROM v1.2TS (the original K2000 base bank, programs 1–199 including 127 `Touch Down`) is used at the very first start
  when its pair is in the ROM folder. If v1.2TS is not there, K2VX v5.00 is used, then v1.0, then v6.0. Who already has a
  memory from version 1.2.0 stays with the setup ROM it belongs to. Each Setup keeps its own memory and factory memory, so
  switching does not mix presets or samples.
- The setup ROM "K2000 + ROM" is recognized: v1.2TS plus the programs 600–999 of K2VX v5.00, built from your own dumps with
  `tools/build_k2000_plus_rom.py` (see the guide). With v1.2TS in the folder too, K2000 + ROM is used.
- Verified the K2VX v5.00 banks with RM-1 Orchestral and RM-2 Contemporary fitted: base 1–199, VX 600–799, Contemporary
  800–899 and Orchestral 900–999 all sound.
- With K2VX v5.00 selected, K2VP presets (`K2VPBASE.KRZ`) load through Disk mode into user bank 200–398; all 199 VP
  programs were checked and sound.
- Settings has a choice of color: black, as before, or indigo, as on the K2VX. It is remembered, for the app and the plugin
  alike. From the fork by leonardolopezchavira.
- The macOS archive leaves out macOS's own file metadata, which some unzip programs left inside the app and the VST3, breaking
  their signatures. From the same fork.
- The Windows build from GitHub contains the guide.

## 1.2.0

- Settings has a button for each setup ROM of OS v3.87C in the ROM folder: K2VX v5.00, v1.0, v1.2TS and v6.0. Each has its own
  memory. The memory that version 1.1.0 or older saved for v3.87C goes to the setup ROM that version used.

From the fork by leonardolopezchavira:

- It builds on macOS 11 or later: the standalone app and the VST3 (`tools/dist-mac.sh` makes the Apple Silicon archive).
- Setup ROM v6.0 is recognized (Acoustic Piano, Stage Piano, ...).
- Samples played backwards from above their end sound; a few keys of three drum programs of setup ROM v6.0 need it.
- ROM dumps read as a larger chip, with the contents repeated or behind empty space, are recognized.
- A folder dropped on the window may hold the hidden files that macOS leaves in folders; they are passed over.

## 1.1.0

- The panel's **Keyboard** button hides the keys, sliders, wheels and pedals; the choice is remembered.
- The mouse wheel goes the way of the program list: down for the next program, up for the one before.
- Optional RM-1 Orchestral and RM-2 Contemporary sample ROMs: the four 2 MB chips of each module are recognized by
  content and played at the bank positions the OS uses (see the guide). The Setup ROM versions with the Orchestral and
  Contemporary programs (v1.0 and K2VX v5.00) are recognized too. Without the expansion chips, base programs still work
  normally; expanded layers are silent.

## 1.0.0

The first release: a standalone app and a VST3 for Windows and Linux.

- Runs the K2000's own operating system, v3.87C or v1.0C, and the firmware of its effects unit, from your ROM files. One
  version's files are enough; with both, Settings switches.
- 24 voices, all 31 algorithms, effects, sequencer, MIDI in and out, the DAW's clock.
- The front panel with its display, five octaves of keys, wheels, pressure and pedals, lettered
  like the original. The display can be light or dark.
- A level boost for the mix, up to 18 dB, that holds the peaks below full scale.
- A floppy and two SCSI drives: floppy, hard disk and CD images, and loose K2000, MIDI, WAV and AIFF files.
- 64 MB of sample RAM. Samples are saved with the DAW's project.
- Five stereo outputs: the mix, and the output pairs A to D.
