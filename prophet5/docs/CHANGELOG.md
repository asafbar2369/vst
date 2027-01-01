# Changes

## 1.2.0

- **Name**: Prophet-5, Rev 3.0. Files are `Prophet-5.vst3` and `Prophet-5.exe`. The plugin's identity is the same, so projects
  made with 1.1.0 find it after a rescan. Programs and application settings are taken over; the old ones stay where they are.
- **Window**: the panel after the service manual's drawing, with walnut case, 61 keys and wheels. 50 to 235 %, sharp at any size.
- **Output**: full scale is 15 V, the amplifier's supply. Version 1.1.0 put it at 10 V and could pass 0 dBFS (3.5 dB; the trimmers take 0.2 more). **Everything is therefore
  3.7 dB quieter than in 1.1.0**: raise the channel in old projects.
- **Circuits added**: the output amplifier's own swing (26 V peak to peak); the voice volume trimmers, set by the service
  procedure; the filters' missing temperature compensation; the 2.6 microseconds the sync transistor holds oscillator A down.
- **Load**: about 40 % lower with five voices, 55 % lower when nobody plays (`PERFORMANCE.md`).
- **Self-test**: all data goes to a temporary folder. It compares your own files before and after.

## 1.1.0

Stable checkpoint. ROM files embedded in the private build, preset navigation with the keyboard, MIDI program change in the VST3.

## 1.0.0

First version.
