# Changes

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
