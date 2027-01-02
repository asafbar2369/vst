# Source audit

What was read, what was taken, and what was found wrong.

## External projects

**MAME, `prophet5.cpp`** (BSD-3-Clause). Read completely with its CEM3340, CEM3310, CEM3320, CA3280 and 8253 devices,
built, and run with the same ROM files as the comparison reference. Its memory map, port decoding, latches, sample-and-hold
order and most component values agree with the schematics and are followed here. Differences found:

| Point | MAME | Here | Evidence |
|---|---|---|---|
| Oscillator sync | reverses A's triangle, the action of pin 6 | resets A | SD431: pin 6 is not connected; oscillator B's saw drives Q401, which pulls pin 10 down |
| Resonance | a law fitted by eye; oscillates from about 5 | from 7.3 | Service manual 4-5.8: "between 7 and 9-1/2 on dial" |
| CA3280 with linearising diodes | both diodes share I_D | each carries I_D: half the gain | data sheet's diode impedance; recordings (`HARDWARE_COMPARISON.md`) |
| Output level | - | includes R4543 loading R4562 through C4189 | SD430 |
| Noise floor | silence when closed | shot noise of the output VCA | theory; level not measured on hardware |

**Lemus** (AGPL-3.0-only). Its Pro-One has the same filter chip. The form of the filter equations comes from it.

**VES** (AGPL-3.0-only). A plugin host around MAME. Read for its ROM handling and architecture; no code used.

**Gearmulator** (GPL-3.0). Emulates instruments built on DSP chips. Nothing in it applies to an analog voice; not used.

**JADE, kurzweil-k2000-reborn.** Not examined; nothing was taken from them.

## This project's own code: defects found and corrected

| Defect | Effect | Correction |
|---|---|---|
| 8253 mode 1 trigger acted without waiting for a rising clock edge | Auto-Tune left errors up to 143 cents | trigger sampled on the clock edge; now within 5 cents |
| Sync copied from MAME | wrong sync timbre | reset through pin 10 |
| FILT OFFSET trimmer guessed | filter 106 cents sharp | set by service procedure 4-20 |
| Filter capacitors' tolerance left untrimmed | voices' filters up to 85 cents apart | the trimmer removes it, as on the hardware |
| Load of the output coupling network missing | 1.6 dB too loud, corner 20 % off | included |
| Board restore lost the latches | wrong sound after loading a project | latches are part of the state |
| CPU load | up to 54 % of a core | table-driven functions, work only when a voltage changes |

The repository held no earlier Prophet-5 code or window, on any branch.
