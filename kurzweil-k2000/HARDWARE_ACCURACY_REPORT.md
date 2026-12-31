# Hardware accuracy report, version 1.4.0

**This emulator is not shown to be 1:1 with a K2000.** No Kurzweil ROM, no K2000 and no recording of one was available while 1.4.0 was
made. So nothing here was compared with hardware by this project. The factory programs, the operating systems and the DigiTech
firmware did not run once in this version's checks. What could be checked without them is below, each with what it was checked against.

How sure each statement is:

- **Checked**: a check in this repository ran and passed for 1.4.0.
- **Documented**: from Kurzweil's service manual or website, and built that way.
- **Reported**: measured on a K2000 by others (the fork by leonardolopezchavira, taken over in K2000 Reborn 1.3.0). Not repeated here.
- **Inferred**: a reasoned guess. Could be wrong.

## Summary

| Part | State | Against what |
|---|---|---|
| 68000 instructions | Checked | 260,032 of 261,894 vectors made with MAME pass |
| TMP68301 timers, interrupts, serial | Checked for logic only | the project's own expectations, not a chip |
| Sample chip (Calvin) | Reported, and checked for logic | the fork's measurements |
| DSP chips (Hobbes), 31 algorithms | Translator checked against interpreter | not against hardware |
| Effects unit's CPU (HD6303) | Checked | a second model in Python |
| Effects unit's DSP: 20-bit words, 16-bit converters | Documented, checked | service manual |
| Effects unit's register width and rounding | Inferred | effect of the guess measured |
| Output routing, dry A to D | Documented, checked | service manual |
| Output converters: 18 bits | Documented, off by default | service manual |
| Analog filters, amplifiers, noise, distortion | Not modelled | no usable values |
| OS v1.0C, OS v3.87C | Not run in 1.4.0 | ROMs needed |
| OS v3.87J | Not possible | see KNOWN_LIMITATIONS.md |

## CPU

Every instruction is compared with the vectors of SingleStepTests, made with MAME's microcoded 68000: registers, flags, memory, prefetch
and cycles. That is a very
good model of the chip, but not the chip. 260,032 of 261,894 vectors in 127 files pass; 124 files pass whole.

| File | Passed | What is left |
|---|---|---|
| CHK | 1217 of 1523 | 38 or 40 cycles, and flag N, which Motorola leaves undefined |
| LINK | 2174 of 2500 | LINK A7 only |
| STOP | 1270 of 2500 | how the vectors count the PC |

About 55,600 vectors with an address error are left out of the comparison. K2000 Reborn 1.3.0 failed more: ADD.L 111, SUB.L 106,
ASR 534, 382 and 292 by size, CHK 306, DIVS 976, DIVU 585, LINK 326 and STOP 1230.

## Sample chip

Built into 1.3.0 from the fork's measurements of a K2000 with OS 3.87, and kept as they are: the filter of 12 words between samples,
stereo samples (bit 5 of the run register), and the speed when a glide changes the sample. The project's checks of loops, both
directions of play, addresses, rates, noise and these three pass. They check the emulator against its own description. The noise
generator's exact sequence is not known to match the chip's.

## DSP chips

There are two implementations: one goes instruction by instruction, the other translates for speed. Both give the same bits for
random instructions, random voices and random levels, also while instructions and voices change (`translate_random_microcode`,
`translate_random_changes`: 5,600 samples of 24 voices). This shows that the fast one is right if the slow one is. Whether the slow
one has the chip's exact word lengths and rounding is not proven. The same comparison with the K2000's real microcode, for all
algorithms, needs ROMs and was skipped.

## Effects unit

The service manual says that the DSP reads and writes 20-bit words in its memory and passes 16-bit values to its converter. 1.4.0
calculates that way; before, it used floating point.

Not documented is how wide the registers of the sum are. The effect of that guess was measured with a feedback comb:

| Registers | Error against exact arithmetic | Where the tail ends |
|---|---|---|
| 20 bits | -93.8 dB below full scale | between -1 and 0 steps |
| 24 bits | -93.9 dB | at 0 |
| 28 bits | -93.9 dB | at 0 |

So a wrong guess changes the sound by very little. One 16-bit converter alone is at -101.1 dB. Reverb, chorus and delay with the
DigiTech firmware were reported right by the fork (reverb of program 118, speed and depth of program 88), before this change.
They were not measured again.

## Outputs

With a sample ROM and microcode written for the checks, through the whole engine:

- A 1 kHz sine leaves the separate outputs with everything else 98.5 dB below it.
- Pitch and level are the same at 44.1, 48, 88.2, 96 and 192 kHz, to 0.001 dB.
- Blocks of 1, 333 and 512 frames give the same samples.
- MIX and the separate outputs are in time with each other.
- 24 voices take about a quarter of one core of the build machine; 24 notes at once took 0.4 to 0.7 ms of a block of 1.33 ms.
- With the 18-bit converters, noise is 110.0 dB below a full-scale sine; 18 ideal bits give 110.1.

The K2000's converters are two 18-bit ones for each pair (service manual). The manual also says that each sample goes out twice, as
two "very slightly different" words at 96 kHz, but not how they differ, so this is not modelled. Behind them is a low-pass at about
25 kHz with a lift at 15 to 20 kHz against the 2.8 dB that the converter loses at 20 kHz. The parts' values were not found, so
nothing is modelled: the outputs are flat. No noise, distortion or coloration was made up.

## Clicks (issue #8)

Found and fixed, each with a check: the level boost cut the tops of loud waves and jumped when it was switched, and saving made the
audio thread wait. Whether these were the clicks that were reported can't be said without the reporter's setup.

## What would settle the rest

1. ROM dumps in `roms/`: a third of the engine checks and two thirds of the app checks start to run, with all factory programs, both operating systems and the
   DigiTech firmware.
2. Recordings of a K2000's separate outputs and MIX, with the program, note and velocity of each: then null tests, spectra, envelopes
   and effect responses can be made against hardware.
