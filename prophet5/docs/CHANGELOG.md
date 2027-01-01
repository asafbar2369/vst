# Changes

## 1.2.0

- **Name**: Prophet-5, Rev 3.0. Files are `Prophet-5.vst3` and `Prophet-5.exe`. The plugin's identity is the same, so projects
  made with 1.1.0 find it after a rescan. Programs and application settings are taken over; the old ones stay where they are.
- **Window**: the panel after the service manual's drawing, with walnut case, 61 keys and wheels. 50 to 235 %, sharp at any size.
- **Output**: nothing clips at any setting, without a limiter or any other processing: 0 dBFS is now 17.5 V at the output jack, above
  what the instrument's amplifier can deliver. Version 1.1.0 put it at 10 V. **Everything is therefore 5 dB quieter than in
  1.1.0**: raise the channel in old projects.
- **Circuits added**: the output amplifier's own swing (26 V peak to peak); the supply limits of the voice VCAs, the master VCA and the
  Poly-Mod buffer; the voice volume trimmers, set by the service procedure; the filters' missing temperature compensation; the 2.6
  microseconds the sync transistor holds oscillator A down.
- **Load**: about 40 % lower with five voices, 30 % lower when nobody plays, with the sound of the plain calculation (`PERFORMANCE.md`).
- **Self-test**: all data goes to a temporary folder. It compares your own files before and after.

## 1.1.0

Stable checkpoint. ROM files embedded in the private build, preset navigation with the keyboard, MIDI program change in the VST3.

## 1.0.0

First version.
