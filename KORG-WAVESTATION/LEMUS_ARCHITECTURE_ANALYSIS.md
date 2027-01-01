# Lemus

<https://github.com/lemus-dev/lemus>, commit a4ebe752, AGPL-3.0. Lemus emulates the KORG M1 and other machines at chip level. It has no WAVESTATION. Its
model of the MDE effects chip (MB87405) was **copied and adapted** for 0.2.0: `SOURCE/third_party/lemus/mde.*`, with the changes listed at the top of the file.
The rest was read only. The Lemus repository was not changed.

| Finding | Use here |
|---|---|
| Machine core, host shell and tools are separate | same split: `core` without JUCE, `plugin` on top |
| Exact fixed-rate engine with a resampler at the end | same |
| Hall program of the MDE chip in the M1: delay lengths and gain formula | taken as facts for the WAVESTATION's halls, since it has the same chip. The WAVESTATION's own program is **not** known to be the same |
| Filter section of the M1: `y = k (x + x1) - p y1`, `k = (1 + p) / 2` | same form; the cutoff table of the DF88 is unknown |
| DAC and output filter of the M1 board | same values, as an assumption |
| ROMs are user-supplied and identified by checksum | same |

Since 0.2.0 an H16 core (`core/H16`) runs the parts of the user's SR firmware that load and modulate the effect programs. The tone generator (TG88) and
filter (DF88) are not emulated at register level: their register maps are not published.
