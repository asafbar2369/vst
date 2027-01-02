# Remaining limitations

**Not tested**

- FL Studio 25: `FL_STUDIO_TEST.md` is the list to go through.
- The firmware on a real Windows PC. The Windows programs ran with the firmware under Wine, and without it on Windows Server 2025, because the
  ROM files must not leave this project. `selftest\RUN_TESTS.cmd` runs everything on your PC in about ten minutes.
- The plugin's window on Windows with the firmware running; it was seen there without it, and on Linux with it.
- ASIO with a real interface.

**Presets and pitch**

- 2-8 and 4-3 don't store the intervals that their names and the recordings have. The stored data was not changed; `PRESETS.md` says how to set them by hand.
- Seven programs have an ambiguous root; `PRESETS.md` lists the choice made.
- In corrected pitch the GLIDE that UNISON leaves behind is ended when another program is chosen. The instrument, and original tuning, let it run out.
- With PRESET off the panel's knobs are the sound, so nothing is corrected. Automation of the FREQUENCY knobs plays what it says.
- The names follow a reference list, not Sequential's own sheets.
- Presets of other makers' instruments are not read.

**Sound: not proved to be 1:1**

- No Prophet-5 was measured directly. The comparison used MP3 recordings of one Rev 3.2/3.3 (`HARDWARE_COMPARISON.md`).
- Programs 2-6, 2-7 and 3-4 fit those recordings a little worse than before the correction, 1-2 and 2-2 as badly as before. Few or unclear single
  notes; unexplained. Twenty programs had too few isolated notes to compare.
- Poly-Mod from oscillator B may be too strong. One recording says so; neither schematic nor data sheet does.
- Softube Model 80, u-he Repro-5 and Arturia Prophet-5 V were not compared: no licensed installation here.
- Drift, voice differences, hum and crosstalk are estimates or left out. `ACCURACY_REPORT.md`, section 8, lists every uncertain point.

**Use**

- About 12 dB quieter than 1.1.0 at the same VOLUME: raise the channel. A limiter was not added, on purpose.
- Programs with a filter envelope sound darker than in 1.1.0. Programs of your own may need FILTER ENVELOPE AMOUNT or CUTOFF raised.
- Programs with RELEASE near 10 ring for over 20 s, as on the instrument; the RELEASE switch stops them.
- A key waits up to 20 ms for the original firmware to scan the keyboard, as on the instrument.
- The sequencer, CV and cassette jacks are not connected in the plugin.
- The setup program is not code-signed: Windows may warn.
