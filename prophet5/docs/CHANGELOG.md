# Changes

## 1.3.1

- **The panel shows what plays.** After a preset, a program change, INIT, or opening a project, all 24 program knobs and every light stand where the sound has them, in corrected pitch too. In 1.3.0 the knobs kept their last
  positions. Showing them writes nothing: no automation, no change of the sound. A knob you turn takes over at once.
- **Your recorded programs are safe with several instances.** Recording one program used to write all 40 back, and could undo what another instance had just recorded. Now only the recorded ones are written, under a lock, in
  one step, and a damaged file is kept and never written over. If it can't be saved at the moment, the window says NOT SAVED YET and the plugin goes on trying.
- **PATCH SHEETS**: twelve factory programs a second time, with the oscillator pitches printed in Sequential's Owner's Manual: a true fifth in 2-8, a true fourth in 4-3. FACTORY is unchanged, with the same numbers. `PRESETS.md`.
- **Filter**: its cutoff is exact up to the top of its range. The calculation used to fall short there, by 0.45 dB at 16 kHz and 19 cents at 10 kHz. 31 comparisons with a circuit simulation instead of 3. All 40 factory programs keep
  their level within 0.05 dB and their harmonics within 0.07 dB; the largest difference in any third of an octave is 1.2 dB, at the very top. It is the only change to the sound: without it, 140 passages from projects saved with 1.2.0 and 1.3.0 play
  back identical bit for bit.
- **Closing can no longer hang.** The library that draws the window (JUCE 9.0.4) waited for ever when a window was closed while Windows' display call `WaitForVBlank` failed: the
  host stood still, and the application stayed in memory. Nothing was drawn either. Every earlier version has this fault. Corrected when building, `cmake/JuceVBlank.cmake`.
- **Many knobs moved in the same instant**: one that stood at its new place already could keep the program's value. The firmware is now given the time to see it.
- **Found out**: why everything is 12 dB quieter than 1.1.0 (that one was too loud), and where the supplied program memory comes from. `ACCURACY_REPORT.md`, `PRESETS.md`.
- Unchanged: plugin identity, parameters, the 40-step program parameter, program changes, oscillators, envelopes, amplifiers, Poly-Mod, processor load. Projects from 1.2.0 and 1.3.0 open as before.

## 1.3.0

- **Corrected pitch**, on by default for every preset and every project, old ones too: each key plays its note as on a piano, A = 440 Hz. Octaves, intervals, detuning and
  modulation stay. Original tuning is one click away and equals 1.2.0 sample by sample. `PRESETS.md` says what is moved and why.
- **FACTORY** programs have their names, each checked against the stored program. **VINTAGE 70s-80s**: 100 presets. **INIT** button.
- **Browser**: search, categories, characteristics, designers, favorites, playlists, sorting, preset information. Toolbars above and below; menus. The panel is unchanged.
- **Import and export** of presets and banks.
- **Saving** is safe with several instances and programs at once, and when one is ended in the middle of it. A file that can't be read at the moment, or is damaged, is never written over.
- Unchanged: the plugin's identity, parameter IDs, the 40-step program parameter, MIDI program changes, the circuit models and their rate. 40 projects saved with
  1.2.0 open with the same program and the same knob values. The processor load is the same.
- The host's program list shows names behind the numbers.

## 1.2.0

- **Name**: Prophet-5, Rev 3.0. Files are `Prophet-5.vst3` and `Prophet-5.exe`. The plugin's identity is the same, so projects
  made with 1.1.0 find it after a rescan. Programs and application settings are taken over; the old ones stay where they are.
- **Window**: the panel after the service manual's drawing, with walnut case, 61 keys and wheels. 50 to 235 %, sharp at any size.
- **Filter envelope and Poly-Mod envelope corrected**: both were twice too strong. Comparison with recordings of a real Prophet-5
  showed it, and the CA3280's data sheet confirms it. Programs with a filter envelope sound clearly darker and rounder than in 1.1.0,
  as the instrument does: 1-5 was 9.8 dB off in its harmonics and is now 1.2 dB off. See `HARDWARE_COMPARISON.md`.
  A program of your own that you made by ear with 1.1.0 may need more FILTER ENVELOPE AMOUNT or CUTOFF.
- **Output**: nothing clips at any setting, without a limiter or any other processing. **Everything is about 12 dB quieter than in
  1.1.0**: the corrected amplifiers have less gain, and the loudest possible setting needs the headroom. Raise the channel.
- **Circuits added**: the supply limits of the voice VCAs, the master VCA, the Poly-Mod buffer and the output amplifier; the voice volume trimmers, set by the service procedure; the filters' missing temperature compensation; the 2.6
  microseconds the sync transistor holds oscillator A down.
- **Load**: about 40 % lower with five voices, 30 % lower when nobody plays, with the sound of the plain calculation (`PERFORMANCE.md`).
- **Self-test**: all data goes to a temporary folder. It compares your own files before and after.

## 1.1.0

Stable checkpoint. ROM files embedded in the private build, preset navigation with the keyboard, MIDI program change in the VST3.

## 1.0.0

First version.
