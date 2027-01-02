# Comparison with a real Prophet-5 and other references

January 2027, done beside the 1.2.0 release in a separate working copy. Only what the measurements support went into the engine.

## Result

**One real error was found and corrected: the envelope amount on the filter, and the envelope's share of Poly-Mod, were twice too
strong.** MAME's model has the same error, so agreement with MAME had hidden it. Recordings of a real instrument showed it.

| Program | Notes | Harmonic error before | after |
|---|---|---|---|
| 1-5 Flutes | 24 | 9.8 dB | **1.2 dB** |
| 3-1 Pipe Organ Flutes | 24 | 10.1 dB | **0.8 dB** |
| 2-5 Trumpet-Flute | 24 | 14.0 dB | **2.8 dB** |
| 2-4 Toy Piano | 16 | 21.9 dB | **3.4 dB** |
| 3-3 Electric Piano | 14 | 13.1 dB | **4.2 dB** |
| 1-4 Percussive Electric Piano | 15 | 14.8 dB | **5.8 dB** |
| 3-2 Sync II | 24 | 13.7 dB | **5.9 dB** |
| 3-8 Echo-Repeat | 19 | 16.1 dB | 10.8 dB |
| 1-8 Percussive Organ | 22 | 13.7 dB | 11.1 dB |
| 1-7 Sync I | 24 | 11.1 dB | 9.5 dB |
| 3-6 Release-Repeat | 9 | 13.3 dB | 12.3 dB |
| 3-5 Octave Sawteeth | 24 | 5.8 dB | 5.8 dB (no filter envelope) |
| 1-2, 2-2, 3-7 | 10 to 24 | 16.2, 22.3, 9.9 dB | the same (no filter envelope) |
| 2-6 Filter Mod | 24 | 10.7 dB | 12.1 dB, worse |
| 2-7 Reed Organ | 9 | 13.8 dB | 14.7 dB, worse |
| 3-4 High Strings | 11 | 8.6 dB | 12.5 dB, worse |

Median over the notes of the rms difference of the first 16 harmonics, each relative to the sum, floor -45 dB, no filter trim allowed.
All programs with at least eight usable notes are listed; the other 20 have too few. The programs at the lower end are played mostly in
chords or with the modulation wheel. There a "single note" is often an octave or a chord whose parts can't be told apart, and the
figure says little. The three that got worse are of this kind (16 to 40 % of the sounding time isolated); they remain unexplained.

## Oscillator pitches of the program memory (1.3.1)

Part of the table's large errors come from the program, not from the circuits. `nvram.bin` was read by eye from the patch diagrams in the Owner's Manual (`PRESETS.md`). With
the pitches that the same sheets print in words, same notes, harmonic error in dB:

| Program | As stored | As on the sheet | |
|---|---|---|---|
| 1-8 Percussive Organ | 10.5 | **2.3** | the sheet is right |
| 2-7 Reed Organ | 14.7 | 11.5 | better; something else is still different |
| 2-2 Harmonium | 10.2 | 9.6 | hardly distinguishes |
| 2-1 Unison Glide | 9.0 | 8.6 | hardly distinguishes |
| 3-7 Delayed Harmonic | no match | 10.1 | |
| 1-4 Percussive Electric Piano | 5.8 | 6.3 | the stored one was kept |
| 3-2 Sync II | 5.9 | 12.3 | the stored one is right |

2-8 has a fifth in 65 of 65 places of the recording, 4-3 a fourth in 12 of 12: the sheets again. Figures with the key given by hand (`P5_KEY_OFFSET`), because the script's guess of the octave fails on
such intervals; that is why 1-8 and 2-2 differ from the table above. PATCH SHEETS in the browser has the twelve corrected programs.

## How it was measured

- **Recordings**: the factory program demonstrations at synthmania.com, File 1, 38 programs, downloaded for analysis only. They are not
  part of this project. The instrument is a Rev 3.2 upgraded to 3.3; the files are 128 kbit/s mono MP3.
- **Same programs**: the page lists 5-7 and 5-8 as duplicates of 1-1 and 1-6. In the program memory used here they are that, and
  5-2 "Noise Sweep" is the only program with noise. The memory was typed in from the Owner's Manual's drawings, and the oscillator pitches of a dozen programs are off: next section.
- **Pitch detection without the engine**: McLeod's normalised autocorrelation, then at least 97 % of the energy on harmonics of the pitch.
  About 1,000 notes. The engine then plays the same keys for the same time (`tests/hardware_compare.py`).
- **Recording gain** doesn't matter: harmonics are compared with their own sum.
- **MP3 and method**: the engine itself, with the filter moved 3 semitones, tuned 20 cents sharp and coded the same way, gave back +3
  semitones in 1-4, 1-5, 2-7 and 3-7, and a remaining error of 0.1 to 2.7 dB.
- **Calibration**: an instrument's filter trimmer may be a few semitones off. Results with the trim moved by -3 and -6 semitones are
  printed beside each other. The error before the correction can't be explained by a trimmer: it would need -15 semitones in 1-4,
  -18 in 1-5 and -30 in 3-3, and it has no effect at all on the synced oscillator of 3-2.
- **Rev 3.0 against 3.2/3.3**: the service manual (section 8) lists changes to the computer, the wheel circuit and the power supply. The
  voice board, which makes the sound, is not among them.

## The correction

The filter's envelope amount, the envelope's Poly-Mod amount, the voice VCAs and the master VCA use CA3280 halves with linearising diodes.
The gain is I_ABC / I over the diode current. The engine, like MAME, took the bias current I_D as shared by both diodes.

1. **Recordings, filter**: with the factor free, seven programs agree on 0.45 to 0.6 (mean error 13.9 dB before, 2.8 dB at 0.5).
2. **Recordings, oscillator A**: in 3-2 another CA3280 half with other resistors sweeps a synced oscillator, and the filter's position plays no
   part. The error has a sharp minimum at 0.50: 4.8 dB, against 9.3 at 0.48 and 7.7 at 0.52.
3. **Data sheet**: 700 ohms between the inputs at I_D = 100 uA. Two ideal diodes sharing it would have 1028, and real ones more. Each
   carrying all of it gives 514 plus bulk resistance.

So each diode carries I_D, and the gain is half. The factor comes from the chip, and was not tuned by ear or fitted. The same formula applies to
the voice VCA and the master VCA. They follow each other, so the output is 2 x 6.02 = 12.04 dB lower, with the same tone (`ACCURACY_REPORT.md`, "Output level").

## What agrees, and what is open

| Subject | Finding |
|---|---|
| Oscillators and mixer | 3-5, filter open: on keys where the two oscillators' phases happen to agree, the first twelve harmonics mostly within 1 to 2 dB |
| Filter slope | 1-5: all harmonics within about 1 dB, down to -45 dB: four poles, as modelled |
| Tuning | the recorded instrument is 9 to 37 cents sharp depending on the program, 23 in the middle (its MASTER TUNE, or the recording). The octaves are stretched by less than 2.5 cents each in 13 of 18 programs. The engine stays at A = 440 Hz |
| Filter trim | the recorded instrument's filters are about 3 to 4 semitones flat in some programs (1-4, 3-3, 5-6), not in others (1-5, 2-5). Not copied: it is one instrument's calibration |
| Poly-Mod from oscillator B | **open, looked at again for 1.3.1.** In 5-6 carrier and four sidebands fit within 1 to 4 dB at 0.35 of the engine's depth; 1-4 and 3-3 prefer 0.4 to 0.5 but hardly distinguish. Ruled out: the filter's step size (corrected in 1.3.1, far too small an effect: 0.05 dB in this program's harmonics); another pulse width (its sidebands would be 15 dB too strong); a misread part (R4251 200 K, R4243 and R4280 150 K, R4105 330, R4108 30 K, R4181 54.9 K, R4187 10 K, all as in the engine). The service manual's tests 4-8 and 4-18 name no depth. All three programs modulate with oscillator B's pulse. No cause found, so nothing was changed: scaling it to one recording would be a guess |
| Envelope timing | decay of held notes: 1-5 -3 against -5 dB/s, 2-4 -9 against -16, 3-3 -13 against -6. Key velocity of the player's fingers, wheel and release are unknown, so this proves little |
| PWM, unison | not separable in these recordings (1-1, 2-1, 4-1: chords and five beating voices) |
| Drift, voice variation | not measurable from short MP3 files |
| Saturation, dynamics | not measurable: the recording's gain is unknown |

## Other references

| Reference | Used for | State |
|---|---|---|
| Service manual TM1000D.2 | every circuit; schematics SD333, SD334, SD430 and SD431 read again for this comparison | used, same manual from another scan: seriescircuits.com is blocked here |
| CA3280 data sheet (Intersil) | diode impedance, peak output current and voltage | quoted from search results; the PDF mirrors are blocked here |
| MAME | topology and values | used. Its model shares the error above; it is no independent proof |
| ngspice | filter network, sync | 1.2.0's tests. A CA3280 model with its diodes isn't available, so it can't settle the gain |
| Softube Model 80 | - | **not compared**: no licensed installation here, and the site is blocked. Reviews: models Rev 3, has an "Aging" control |
| u-he Repro-5 | - | **not compared**: no licensed installation. The page names no revision; effects and "jumpers" would have to be off |
| u-he preset converter | - | not needed: the factory programs are in the program memory itself. It accepts Rev 1 to 3 SysEx and cassette audio |
| Synthtopia, Repro-5 against Rev 3.3 | - | site blocked; according to search results a video of parts played on both, without listed settings |
| Curtis Electromusic | - | site blocked; the chips' data sheets were used before |
| Arturia Prophet-5 V | - | not compared; its page names Rev 2's SSM chips |

Comparing with commercial plug-ins needs them installed with a licence, with effects off and the same notes. `tests/hardware_compare.py` takes
recordings of them as well.

## Recommended next

1. Dry 24-bit recordings of a real Rev 3.0: single held keys, FILT ENV AMT at 0, 5 and 10, and Poly-Mod OSC B into the filter at 0 to 10.
   This would settle the open Poly-Mod question in minutes.
2. The DC voltage at U431 pin 1 with POLY-MOD OSC B at 10, on any working Rev 3.
