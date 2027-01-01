# Processor load, before and after

Program: `bench` (`tests/bench.cpp`), the same file built against version 1.1.0 and 1.2.0 with the same compiler flags
(GCC 13, `-O3`, plain SSE2), run alternately on one shared 2.1 GHz Xeon. It calls the plugin's own `processBlock`.
Figures are per cent of one core; each is the lowest of four runs (1.1.0) or three (1.2.0), because other users of that machine only ever add to it.

| Sample rate | Buffer | No notes | Five voices | Five voices, slowest 0.1 % of the blocks |
|---|---|---|---|---|
| 44100 | 64 | 10.7 → 7.1 | 14.7 → 8.2 | 26.1 → 12.8 |
| 44100 | 128 | 11.5 → 7.5 | 14.6 → 8.1 | 20.6 → 9.8 |
| 44100 | 256 | 11.1 → 7.4 | 14.4 → 8.1 | 18.1 → 9.2 |
| 44100 | 512 | 11.1 → 7.4 | 14.4 → 8.2 | 16.1 → 8.6 |
| 48000 | 64 | 11.5 → 7.9 | 15.1 → 8.8 | 26.0 → 13.2 |
| 48000 | 128 | 11.5 → 8.0 | 15.1 → 8.8 | 21.2 → 10.7 |
| 48000 | 256 | 11.8 → 8.1 | 15.1 → 8.9 | 17.3 → 10.2 |
| 48000 | 512 | 11.5 → 8.0 | 15.1 → 8.8 | 17.2 → 9.8 |
| 96000 | 64 | 11.6 → 8.1 | 15.1 → 8.9 | 35.4 → 15.5 |
| 96000 | 128 | 11.8 → 8.1 | 15.2 → 8.9 | 21.6 → 13.5 |
| 96000 | 256 | 11.5 → 8.1 | 15.2 → 9.0 | 21.1 → 11.0 |
| 96000 | 512 | 11.6 → 8.1 | 15.0 → 8.9 | 18.9 → 10.7 |

Four instances with five voices each, 48 kHz, 256 samples: 60.0 → 34.8. The last column mostly shows the shared
machine. The load hardly depends on the sample rate, because the internal
rate is 176.4 to 192 kHz in every case. FL Studio 25 was not measured; `FL_STUDIO_TEST.md` step 10 does that.

## What changed, and how each change was checked

Every optimisation can be taken out again with the compiler switch `P5_REFERENCE`. `ab_render` plays the same notes, wheel
movements and initial state on all 40 programs with the plain and with the optimised engine; the two recordings are subtracted.

| Optimisation | Against the plain calculation | Kept? |
|---|---|---|
| The five filters side by side with SSE2, same equations and solver; mixer and decimator likewise | all 40 programs equal to the last digits of 32-bit audio (median difference -239 dB, none above -100 dB) | yes |
| Resonance loop: the solver starts from the last two samples | no difference | yes |
| Oscillators: a short path for samples without an edge, corner or reset | no difference | yes |
| Filters at a quarter of the rate while every voice is shut | up to -60 dB in 32 programs, more at the start of some notes | **no, taken out** |
| Noise sources stopped while unused | another stretch of noise in 5-2 | **no, taken out** |

Taking the two out costs 3 % of a core while nobody plays and nothing while notes sound. Unchanged throughout: the 4x internal
rate, double precision, and every circuit model.

## 1.2.0 against 1.1.0, level matched

`tests/ab_compare.py` on all 40 programs; the complete table is in the test logs. These differences come from the circuits added
in 1.2.0, not from the optimisations.

| | Largest difference |
|---|---|
| Level | -5.0 dB in all programs (-5.1 in 4-7): see `CHANGELOG.md` |
| Any third of an octave within 50 dB of the loudest | 0.44 dB; 1.8 and 1.6 dB in 5-1 and 5-6, where the filter oscillates at a slightly different pitch |
| Any harmonic of one note | 0.74 dB (5-2, which contains noise), otherwise 0.4 dB |
| Attack, key to half level | 0 ms |
| Release, key-up to half level | 10 ms of 890 (4-7), 5 ms of 415 (1-4), otherwise 0 |
| Pitch | 0.07 cents; 2.4 and 0.9 cents in 5-1 and 5-6, the filter's temperature drift |

## Real-time safety

- No memory allocation in `processBlock` during 4 s of notes, controllers and program changes (`plugin_tests cost` counts them).
- The audio thread never waits for a lock: it tries one, which only loading a state or a power cycle holds, and is silent for that block.
- Denormals are flushed to zero for the whole call.
- Latency is 18 samples (0.38 ms) at 48 kHz, unchanged.

## The window

The case, wood and lettering are drawn once per window size into a picture. After that only a moving knob, switch or light is
redrawn. An open window at rest costs 2.1 % of a core on that machine, without a graphics card, and nothing when closed.
