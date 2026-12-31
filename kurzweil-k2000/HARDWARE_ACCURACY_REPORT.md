# Hardware accuracy report, version 2.0.0

**This emulator is not shown to be 1:1 with a K2000.** No K2000 and no recording of one was available to this project. Of the ROMs, the
engine of OS v3.87C (Calvin), four setup ROMs and the effects ROM were there. The real operating system and the DigiTech firmware ran in
these checks, mostly with programs made for them. The eight sample ROMs and the display font were not there: how factory programs sound is
**blocked** until they are.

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
| Factory programs: listed, chosen and named by the OS | Checked | four setup ROMs, by checksum |
| Factory programs: their sound | **Blocked** | sample ROMs |
| The K2000's own diagnostic, v2.1.15 | Checked: display, memories, ports, MIDI, floppy, SCSI, battery memory and chip memories pass | Kurzweil's code in the engine ROM; [audit](AUDIT_REPORT.md) |
| RM-1 and RM-2 | **Blocked** | expansion ROMs |
| Effects unit's CPU (HD6303) | Checked | a second model in Python |
| Effects unit's DSP: 20-bit words, 16-bit converters | Documented, checked with test programs | service manual |
| Effects unit's register width and rounding | Inferred, narrowed down by the firmware | which guesses let its effects end |
| Reverb, chorus and delay of the DigiTech firmware | Checked | an independent calculation in Python, not hardware |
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
and the new way were compared, short loops among them, and are the same. The noise generator's exact sequence is not known to match the chip's.

## DSP chips

There are two implementations: one goes instruction by instruction, the other translates for speed. They give the same bits for random
instructions, random voices and changes while they play, and for the OS's own microcode of all 31 algorithms (above). This shows that the
fast one is right if the slow one is. Whether the slow one has the chip's exact word lengths and rounding is not proven.

## Effects unit

The service manual says that the DSP reads and writes 20-bit words in its memory and passes 16-bit values to its converter. The emulator
calculates that way, with the original firmware `K2audio v4` on its processor. Of its 47 effects:

| What | Result |
|---|---|
| Programs that the firmware loads into the DSP | the same as in the Python model, for the 8 effects with a reference |
| Impulse responses, both sides, 2 s in steps of 50 ms | 0.52 dB off the Python model at most |
| Medium Chorus | moves the pitch by −12.5 to 12.4 cents; its program says 12.2 |
| 12 s after the sound | complete silence, all 47 |
| Chosen by the OS, for a program | all 37 effects of the setup ROM; dry, half and wet do what the page says |

Not documented is how wide the registers of the sum are, and what happens to the bits that a shift drops. The firmware itself narrows
this down:

| Dropped bits | Registers | 12 s after a sound |
|---|---|---|
| always downward, as version 2.0.0 had it at first | 20 to 28 bits | a constant is left, up to 16 % of full scale (Swimming Delay) |
| to the nearest | 20 bits, 24 bits | a constant of up to 18 %, 3.5 % |
| toward zero | 24 bits | up to 0.24 % |
| **toward zero** | **26 bits or more** | **nothing** |

No unit would have been sold with the first two, so the last is what is used, with 28 bits. It remains a conclusion, not a measurement. Against exact
arithmetic, a feedback comb is −93.7 dB off; one 16-bit converter alone is at −101.1 dB.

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

Whether the clicks were the ones reported can't be said without the reporter's setup. With the sound of factory programs, all three are blocked.

## What would settle the rest

1. **The missing ROM dumps**: sample ROMs (8 files), display font (1); RM-1 and RM-2 if wanted. The tests for them are written and start
   by themselves.
2. **Recordings of a K2000's** separate outputs and MIX, with the program, note and velocity of each. Then null tests, spectra, envelopes
   and effect responses can be made against hardware.
