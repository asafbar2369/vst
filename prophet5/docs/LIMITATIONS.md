# Remaining limitations

**Not tested**

- FL Studio 25: `FL_STUDIO_TEST.md` is the list to go through.
- The firmware on a real Windows PC. The Windows programs ran with the firmware under Wine, and without it on Windows Server 2025, because the
  ROM files must not leave this project. `selftest\RUN_TESTS.cmd` runs everything on your PC in about 15 minutes.
- The plugin's window on Windows with the firmware running; it was seen there without it, and on Linux with it.
- ASIO with a real interface.

**Presets and pitch**

- The supplied program memory was typed in from the Owner's Manual's drawings, not read from an instrument. In FACTORY twelve programs, 2-8 and 4-3 among them, have other oscillator intervals than the manual prints. The data was
  not changed; PATCH SHEETS has the twelve with the printed pitches (`PRESETS.md`). The other knobs are right within about a third of a mark, not better.
- Seven programs have an ambiguous root; `PRESETS.md` lists the choice made.
- In corrected pitch the GLIDE that UNISON leaves behind is ended when another program is chosen. The instrument, and original tuning, let it run out.
- With PRESET off the panel's knobs are the sound, so nothing is corrected. Automation of the FREQUENCY knobs plays what it says.
- Presets of other makers' instruments are not read.

**Sound: not proved to be 1:1**

- No Prophet-5 was measured directly. The comparison used MP3 recordings of one Rev 3.2/3.3 (`HARDWARE_COMPARISON.md`).
- Programs 2-6, 2-7 and 3-4 fit those recordings a little worse than before the envelope correction of 1.2.0, 1-2 and 2-2 as badly as before. 2-7 and 2-2 are partly explained by wrong
  pitches in the program memory; the others are not. Twenty programs had too few isolated notes to compare.
- Poly-Mod from oscillator B may be too strong, by as much as a factor of three. One recording (5-6) says so; neither schematic nor data sheet does, and three possible causes were ruled out. It was left as the circuit says (`HARDWARE_COMPARISON.md`).
- The filter swept over several octaves at audio rate while it oscillates by itself is within 1.9 to 2.9 dB rms of ngspice in thirds of an octave (up to 8 dB in a nearly empty one), not closer: the step size. Before 1.3.1 it was 3.1 to 11.9.
- Softube Model 80, u-he Repro-5 and Arturia Prophet-5 V were not compared: no licensed installation here.
- Drift, voice differences, hum and crosstalk are estimates or left out. `ACCURACY_REPORT.md`, section 8, lists every uncertain point.

**Use**

- About 12 dB quieter than 1.1.0 at the same VOLUME, because 1.1.0 was too loud: two amplifiers in a row had twice their real gain (`ACCURACY_REPORT.md`, "Output level"). Raise the channel. No gain and no limiter was added, on purpose.
- Programs with a filter envelope sound darker than in 1.1.0. Programs of your own may need FILTER ENVELOPE AMOUNT or CUTOFF raised.
- Programs with RELEASE near 10 ring for over 20 s, as on the instrument; the RELEASE switch stops them.
- A key waits up to 20 ms for the original firmware to scan the keyboard, as on the instrument.
- The sequencer, CV and cassette jacks are not connected in the plugin.
- The setup program is not code-signed: Windows may warn.
