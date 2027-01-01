# What the SR firmware shows

From the owner's v1.15 ROMs (920305.ic22, 920405.ic23), read with a disassembler and run in the H16 core of this project. Formulas only; no listing is published.

| Topic | Finding | Used in |
|---|---|---|
| ROM banks | the eight banks ROM4 to ROM11 are in the firmware and load from there | `SrFirmware` |
| Preset bank of EX v3.19, A/D v1.18 and v1.25 | ROM11 is in each of them, at the same place, with 99.8 % of the bytes of the SR's ROM11 | `SrFirmware` |
| Waves in those firmwares | no wave names or directory: on these models the directory is in the wave ROMs | |
| Number of waves of a patch | stored as 0, 1, 2 for 1, 2, 4 waves. Version 0.1.0 read it wrongly and played half the waves | `Model` |
| Control laws | envelopes, keyboard and velocity curves, modulation depths, mix, pan, detune | `Laws.h` |
| Random pitch | a 16-bit shift register, as in the program | `Engine::nextRandom` |
| Voice allocation | which of the 32 voices is taken next | `Engine` |
| Effects | the operating system loads a program into the MDE chip and sends coefficients while it plays. Both are done by the original code, run in the H16 core | `H16`, `ChipEffects` |

## Effects chip

The model of the chip comes from Lemus (M1). With the WAVESTATION's programs its scaling had to be settled. One scale fits every program that could be checked:
the LFO unit delivers one sixteenth of full scale, every load into the coefficient register multiplies by 16, and delay modulation spans 4096 samples per unit.
With it the delay times are right to 0.1 ms, choruses and flangers sweep 8 ms at depth 100, LFO rates are those on the display, and the pitch shifter gives
+1210 cents for +12 and -511 for -5. Before, pitch shifters did not shift.

The H16 programming manual is at <https://archive.org/details/bitsavers_hitachih16ersManual_22495760>.
