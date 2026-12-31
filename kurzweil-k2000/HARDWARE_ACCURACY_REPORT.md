# Hardware accuracy report, version 2.0.0

**This emulator is not shown to be 1:1 with a K2000.** No K2000 and no recording of one was available to this project. Of the ROMs, only
the two engine ROMs of OS v3.87C (Calvin) were there. The real operating system ran in these checks, with programs made for them. The 199
factory programs, the ROM's samples and the DigiTech firmware did not: they are **blocked** until the missing ROMs are there.

So the measurements below show that the sound does what the K2000's own pages and manual say. They don't show that it is, bit for bit,
what comes out of the hardware.

How sure each statement is:

- **Checked**: a check in this repository ran and passed for 2.0.0, against what the table says.
- **Documented**: from Kurzweil's manuals or website, and built that way.
- **Reported**: measured on a K2000 by others (the fork by leonardolopezchavira, taken over in K2000 Reborn 1.3.0). Not repeated here.
- **Inferred**: a reasoned guess. Could be wrong.
- **Blocked**: can't be checked without a file or a device that is missing.

## Summary

| Part | State | Against what |
|---|---|---|
| Firmware v3.87C | Checked: starts, runs, answers, takes programs | the original engine ROMs, by checksum |
| 68000 instructions | Checked | 260,032 of 261,894 vectors made with MAME pass |
| TMP68301 timers, interrupts, serial | Checked for logic only | the OS running on it, and the project's own expectations |
| Sample chip (Calvin) | Reported, and checked for logic | the fork's measurements |
| DSP chips (Hobbes), 31 algorithms | Fast version checked against the exact one, with the OS's own microcode | not against hardware |
| Oscillators, filters, envelopes, LFOs, FUNs | Checked | the values on the K2000's pages and the manual's formulas |
| Factory programs, setups and keymaps | **Blocked** | setup ROM, sample ROMs |
| RM-1 and RM-2 | **Blocked** | expansion ROMs |
| Effects unit's CPU (HD6303) | Checked | a second model in Python |
| Effects unit's DSP: 20-bit words, 16-bit converters | Documented, checked with test programs | service manual |
| Effects unit's register width and rounding | Inferred | effect of the guess measured |
| Reverb, chorus and delay of the DigiTech firmware | Reported; **blocked** here | effects ROM |
| Output routing, dry A to D | Documented, checked | service manual |
| Output converters: 18 bits | Documented, off by default | service manual |
| Analog filters, amplifiers, noise, distortion | Not modelled | no usable values |

## V.A.S.T. under the real OS

Programs were written into the running OS over SysEx, as an editor would, played over MIDI, and measured at the outputs.

| What | Result |
|---|---|
| All 31 algorithms with every function that the OS offers in each block | 2,196 programs. The fast DSP version gave the same bits as the exact one in all of them |
| Pitch: coarse, fine, Hz, keys, wheel | 1.0 cent off at most; the OS itself counts in whole cents |
| Filters: frequency response | 0.4 dB off the ideal curve at most |
| Resonance set to 6, 12, 18, 24 dB | 6.3, 12.1, 18.1, 24.0 dB |
| LFO: 26 shapes | each has its shape; a turn at 2 Hz takes 0.5000 s |
| FUN: 36 formulas | each gives its formula's value |
| AMPENV, ENV2, ASR | on the page's times and levels, in the OS's steps of 20 ms: 46 cents off the lines at most where they move the pitch by 1200 |
| Amplitude −6, −24, −48 dB | −6.02, −24.08, −48.16 dB |
| Velocity | within 0.15 dB of the page's line |
| Pan | steps of 6 dB, from 42 dB more on the left to 42 dB more on the right |
| Outputs A to D | a program sent to one is not on the others at all |
| Portamento | 11 cents off a straight glide at most, exact at the end |
| Stereo samples | the sides stay in step to 0.013 radians at every key tried |
| Loops | 75.8 dB between the tone and all else, 3 s into a loop |
| Voices | 24; the 25th note takes the place of one, and the other 23 sound on |
| Layers and channels | 32 layers in a drum program, 16 channels at once, each with its program |
| From MIDI to sound | 2.00 to 3.92 ms, half of the notes within 3.02 |

Some filters are other than their names suggest, because the OS's microcode is so: the 2-pole highpass is the input minus the 2-pole
lowpass, and so is the 4-pole. TWIN PEAKS and DOUBLE NOTCH are the halves of a sum and a difference with two all-passes. This was read
from the ROM's routines and agrees with the measured curves. It was not compared with hardware.

## CPU

Every instruction is compared with the vectors of SingleStepTests, made with MAME's microcoded 68000: registers, flags, memory, prefetch
and cycles. That is a very good model of the chip, but not the chip. 260,032 of 261,894 vectors in 127 files pass; 124 files pass whole.

| File | Passed | What is left |
|---|---|---|
| CHK | 1217 of 1523 | 38 or 40 cycles, and flag N, which Motorola leaves undefined |
| LINK | 2174 of 2500 | LINK A7 only |
| STOP | 1270 of 2500 | how the vectors count the PC |

About 55,600 vectors with an address error are left out of the comparison.

## Sample chip

Built into K2000 Reborn 1.3.0 from the fork's measurements of a K2000 with OS 3.87, and kept as they are: the filter of 12 words between
samples, stereo samples, and the speed when a glide changes the sample. 2.0.0 calculates the filter faster; 21,600,000 outputs of the old
and the new way were compared and are the same. The noise generator's exact sequence is not known to match the chip's.

## DSP chips

There are two implementations: one goes instruction by instruction, the other translates for speed. They give the same bits for random
instructions, random voices and changes while they play, and for the OS's own microcode of all 31 algorithms (above). This shows that the
fast one is right if the slow one is. Whether the slow one has the chip's exact word lengths and rounding is not proven.

## Effects unit

The service manual says that the DSP reads and writes 20-bit words in its memory and passes 16-bit values to its converter. The emulator
calculates that way. Not documented is how wide the registers of the sum are. The effect of that guess was measured with a feedback comb:

| Registers | Error against exact arithmetic | Where the tail ends |
|---|---|---|
| 20 bits | −93.8 dB below full scale | between −1 and 0 steps |
| 24 bits | −93.9 dB | at 0 |
| 28 bits | −93.9 dB | at 0 |

So a wrong guess changes the sound by very little. One 16-bit converter alone is at −101.1 dB. Reverb, chorus and delay with the DigiTech
firmware were reported right by the fork. They were not measured again: the effects ROM is missing.

## Outputs

- A 1 kHz sine leaves the separate outputs with everything else 98.5 dB below it.
- Through the finished VST3 with the real OS, at 44.1, 48, 88.2, 96 and 192 kHz with blocks of 64 to 2048 frames: the same pitch to
  0.001 cent and the same level to 0.009 dB.
- MIX and the separate outputs are in time with each other.
- With the 18-bit converters, noise is 110.0 dB below a full-scale sine; 18 ideal bits give 110.1.

The K2000's converters are two 18-bit ones for each pair (service manual). The manual also says that each sample goes out twice, as
two "very slightly different" words at 96 kHz, but not how they differ, so this is not modelled. Behind them is a low-pass at about
25 kHz with a lift at 15 to 20 kHz against the 2.8 dB that the converter loses at 20 kHz. The parts' values were not found, so
nothing is modelled: the outputs are flat. No noise, distortion or coloration was made up.

## Issue #8: clicks, program changes, channels

| Reported | Found | Check |
|---|---|---|
| Clicks | the level boost cut the tops of loud waves and jumped when switched; saving made the audio thread wait. Fixed | `mix_stage_*`, `ram_copy_does_not_grow` |
| Program changes keep the program before | not reproduced: 200 changes 30 ms apart, with notes held through them | `vast_rapid_presets` |
| Sounds stay on channels 1 to 3 | not reproduced: 16 channels play 16 programs | `vast_multitimbral` |

Whether the clicks were the ones reported can't be said without the reporter's setup. With factory programs, all three are blocked.

## What would settle the rest

1. **The missing ROM dumps**: setup ROM v1.2TS (2 files), sample ROMs (8), effects ROM (1), display font (1); RM-1 and RM-2 if wanted. The
   tests for them are written and start by themselves.
2. **Recordings of a K2000's** separate outputs and MIX, with the program, note and velocity of each. Then null tests, spectra, envelopes
   and effect responses can be made against hardware.
