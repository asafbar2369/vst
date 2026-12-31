# Lemus

<https://github.com/lemus-dev/lemus>, commit a4ebe752, AGPL-3.0. Lemus emulates the KORG M1 and other machines at chip level. It has no WAVESTATION. It was
read; no code was copied and nothing in it was changed.

| Finding | Use here |
|---|---|
| Machine core, host shell and tools are separate | same split: `core` without JUCE, `plugin` on top |
| Exact fixed-rate engine with a resampler at the end | same |
| Hall program of the MDE chip in the M1: delay lengths and gain formula | taken as facts for the WAVESTATION's halls, since it has the same chip. The WAVESTATION's own program is **not** known to be the same |
| Filter section of the M1: `y = k (x + x1) - p y1`, `k = (1 + p) / 2` | same form; the cutoff table of the DF88 is unknown |
| DAC and output filter of the M1 board | same values, as an assumption |
| ROMs are user-supplied and identified by checksum | same |

A chip-level WAVESTATION in that style would need the firmware, an H16 processor core and the register maps of TG88, DF88 and MDE. None of the three is
available; the firmware is to be supplied by the owner.
