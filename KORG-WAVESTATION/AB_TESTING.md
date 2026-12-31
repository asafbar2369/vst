# Comparing with KORG's plug-in or a real WAVESTATION

The comparison is a black-box test. Both sides play the same MIDI file and the same diagnostic programs, and only the recorded sound is measured.
Nothing is read out of the other product: no samples, no code, no licence data. Record KORG's plug-in only from your own licensed copy, on your own
computer. You run every step; nothing here connects to your computer.

**Which reference?** A real SR is the better one. KORG's software has functions that the instrument lacks, such as a resonant filter, so a difference from it
is not automatically an error here. Where the SR's own firmware gives an answer (see EMULATION_ACCURACY_MATRIX.md), the firmware decides.

## Files (folder `AB-TOOLS` of the package)

| File | Purpose |
|---|---|
| `WS-AB-SUITE.syx` | 41 diagnostic performances for bank RAM1, written for this project. **It replaces the contents of RAM1**: save your own bank first |
| `WS-AB-SUITE.mid` | the MIDI file, 159 seconds, channel 1 |
| `WS-AB-SUITE.csv` | when each test starts |
| `ws_ab_record.exe` | plays the MIDI file through a VST3 and writes a WAV |
| `ws_ab.exe` | renders this engine, measures both sides and writes the report |

The programs use three waves that the EX, the A/D, the SR and KORG's plug-in all have (413 TrashWave, 449 SftKalim1a, 466 Claves). They are in the four EX
expansion ROMs, so the test does not need the missing wave ROMs.

## 1. Record the reference

**KORG's plug-in, with the recorder.** The first run opens the plug-in's window. Import `WS-AB-SUITE.syx` into bank RAM1 there, switch extras such as filter
resonance off, and close the window. The settings are kept in `reference.state`.

```powershell
.\ws_ab_record.exe "C:\Program Files\Common Files\VST3\<name of the plug-in>.vst3" WS-AB-SUITE.mid reference.wav --setup
```

**In a DAW.** Load the bank, put the MIDI file on the track, export 159 seconds as WAV (24 bit or 32 bit float, any rate). No other effect, no normalising.

**A real instrument.** Send the `.syx`, play the MIDI file, record outputs 1 and 2.

Whether a given version of KORG's plug-in imports `.syx` files, and whether it follows program changes, has **not been tested here**. If it does not, use the factory
test below, or record the tests one at a time in a DAW at the times listed in the CSV file.

## 2. Compare

```powershell
.\ws_ab.exe compare reference.wav "$HOME\Documents\KORG WAVESTATION\ROMS" report.md
```

This writes `report.md` and `report.csv`, which has every single value. Constant differences in time and level are found and taken out first.

## Factory performances

With your SR system ROMs in the folder, this makes a MIDI file that plays up to 24 factory performances whose waves are all available here:

```powershell
.\ws_ab.exe suite factory "$HOME\Documents\KORG WAVESTATION\ROMS" --factory
```

```powershell
.\ws_ab.exe compare factory.wav "$HOME\Documents\KORG WAVESTATION\ROMS" factory.md --factory
```

## What is measured

| Area | Measured |
|---|---|
| Level, velocity, stereo | RMS and peak, five velocities, left to right, correlation of the channels |
| Pitch | six octaves and pitch bend, in cents |
| Oscillator | up to 40 harmonics at three pitches, and what lies between them (interpolation, aliasing, noise) |
| Filter | 60 harmonics at five cutoff settings, two exciter settings, envelope on the filter |
| Envelopes | rise from 10 to 90 %, fall to -20 dB, the whole curve, four segments |
| LFO | rate and depth of the four shapes, tremolo |
| Vector synthesis | share of each wave at six joystick positions, and along a mix envelope |
| Wave sequences | time per step, length of the crossfade, loudness |
| Voices | how many of 40 held notes sound |
| Effects | delay time and feedback, reverberation time, spectrum, movement; overdrive harmonics |

## How the tool itself was checked

- Test signals with known differences (level, detuning by 7 cents, harmonics, attack, balance, echo, vibrato, a 123.4 ms delay) are found with their size at 44.1, 48
  and 96 kHz. A silent recording is reported as "nothing in the reference", never as a match.
- This project's own VST3, recorded with the same recorder code, agrees with the bare engine in 115 of 115 measurements.

**No recording of KORG's plug-in or of an instrument has been compared yet.** That needs step 1 from a person who has one.
