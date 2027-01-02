# Processor load

## 1.3.1 against 1.3.0

The same `bench`, both built with GCC 13 and `-O3`, run in turns eight times each on the shared 2.1 GHz Xeon; lowest of eight. Per cent of one core, 1.3.0 → 1.3.1:

| Sample rate | Buffer | No notes | Five voices | Five voices, slowest 0.1 % of the blocks |
|---|---|---|---|---|
| 44100 | 64 | 7.8 → 7.7 | 8.8 → 9.3 | 12.5 → 12.1 |
| 44100 | 128 | 8.5 → 8.5 | 8.8 → 9.3 | 10.7 → 10.9 |
| 44100 | 256 | 8.3 → 8.5 | 8.7 → 8.8 | 9.6 → 10.0 |
| 44100 | 512 | 8.3 → 8.2 | 9.0 → 9.2 | 9.6 → 9.9 |
| 48000 | 64 | 9.1 → 9.0 | 9.6 → 10.0 | 12.2 → 12.7 |
| 48000 | 128 | 8.9 → 9.1 | 9.7 → 9.8 | 11.6 → 11.1 |
| 48000 | 256 | 9.0 → 9.1 | 9.7 → 10.0 | 10.6 → 10.8 |
| 48000 | 512 | 9.0 → 9.1 | 9.7 → 10.0 | 10.3 → 10.8 |
| 96000 | 64 | 9.3 → 9.3 | 9.5 → 10.1 | 14.5 → 16.1 |
| 96000 | 128 | 8.7 → 9.3 | 10.0 → 9.9 | 12.6 → 13.1 |
| 96000 | 256 | 8.9 → 9.2 | 9.8 → 9.7 | 11.4 → 11.3 |
| 96000 | 512 | 9.0 → 9.1 | 9.8 → 9.6 | 10.7 → 10.8 |

Four instances with five voices each, 48 kHz, 256 samples: 38.6 → 39.9. **Not faster, and on average 0.1 to 0.2 of a percentage point slower**: the filter's correction costs two multiplications and an addition per step.

### Why it works when nobody plays

Idle costs nearly as much as playing, and that is the instrument. Ten oscillators never stop, five filters follow their control voltages, and capacitors charge; only the last amplifier closes. Where the time goes (instructions, callgrind, no
notes, program 1-1): filters about 34 %, oscillators 20 %, the other circuits of the voices 33 %, modulation common to all voices 5 %, the rest processor, memory, converters and output filter.

Looked at for 1.3.1, and not taken:

| Idea | Result |
|---|---|
| AVX instead of SSE2, chosen when the plugin starts. Output identical bit for bit | 8.20 → 7.96 % idle, 8.62 → 8.11 % playing at best, in some runs nothing. Too little for a second version of the filter that would have to be tested on every kind of processor |
| Filters or oscillators of silent voices stopped, or run more slowly | changes what the next note starts from; measured at up to -60 dB for 1.2.0 and taken out then. Not acceptable |
| Less oversampling, single precision, fused multiply-add | changes the sound or its last digits. Not considered |

The open window's new knob display costs nothing measurable: 1.5 to 1.8 % of a core with it and without it, measured in turns on that day's machine.

## 1.3.0 against 1.2.0

The same `bench`, both built on the same day with the same compiler and flags (GCC 13, `-O3`), run in turns four times each on the shared 2.1 GHz Xeon; lowest of four. Per cent of one core, 1.2.0 → 1.3.0:

| Sample rate | Buffer | No notes | Five voices | Five voices, slowest 0.1 % of the blocks |
|---|---|---|---|---|
| 44100 | 64 | 7.8 → 8.1 | 9.1 → 8.7 | 11.6 → 14.0 |
| 44100 | 128 | 8.2 → 8.2 | 9.0 → 9.0 | 10.8 → 10.9 |
| 44100 | 256 | 8.0 → 8.2 | 9.0 → 8.9 | 10.2 → 9.8 |
| 44100 | 512 | 8.2 → 8.2 | 9.1 → 8.9 | 9.8 → 9.6 |
| 48000 | 64 | 8.7 → 8.9 | 9.6 → 9.7 | 12.0 → 13.4 |
| 48000 | 128 | 8.7 → 8.9 | 9.7 → 9.7 | 11.2 → 11.8 |
| 48000 | 256 | 9.0 → 8.8 | 9.7 → 9.3 | 11.1 → 10.4 |
| 48000 | 512 | 8.8 → 8.7 | 9.3 → 9.6 | 10.5 → 10.4 |
| 96000 | 64 | 8.6 → 8.9 | 9.6 → 9.9 | 15.7 → 13.7 |
| 96000 | 128 | 8.8 → 8.9 | 9.7 → 9.9 | 15.7 → 12.8 |
| 96000 | 256 | 9.0 → 8.9 | 9.6 → 9.6 | 11.4 → 11.8 |
| 96000 | 512 | 8.8 → 9.0 | 9.5 → 9.7 | 11.0 → 10.9 |

Four instances with five voices each, 48 kHz, 256 samples: 38.6 → 38.9.

**The same within the noise of that machine**: every average is within 0.4 of a percentage point, in both directions. The browser, the preset library and corrected pitch run outside the audio calculation, and no circuit model, rate or precision was touched:
in original tuning the output is bit-identical with 1.2.0's. No optimisation was added, and none was needed to make room for the new features.

# 1.2.0 against 1.1.0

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

`tests/ab_compare.py` on all 40 programs; the complete table is in the test logs. The optimisations change nothing (above). The circuit
corrections do, on purpose:

- **Programs without a filter envelope or Poly-Mod envelope** (1-2, 1-6, 2-2, 3-5, 4-1, 4-4, 4-6, 5-5, 5-8): the same sound 12.2 dB lower. Thirds
  of an octave within 0.3 dB, harmonics within 0.3 dB, pitch within 0.1 cent, attack the same, release within 5 ms.
- **The others** are darker, because the envelope opens the filter half as far: `HARDWARE_COMPARISON.md`.

## Real-time safety

- No memory allocation in `processBlock` during 4 s of notes, controllers and program changes (`plugin_tests cost` counts them).
- The audio thread never waits for a lock: it tries one, which only loading a state or a power cycle holds, and is silent for that block.
- Denormals are flushed to zero for the whole call.
- Latency is 18 samples (0.38 ms) at 48 kHz, unchanged.

## The window

The case, wood and lettering are drawn once per window size into a picture. After that only a moving knob, switch or light is
redrawn. An open window at rest costs 0.7 % of a core more than a closed one on that machine (1.3.0; 1.5 to 1.8 % on a slower day, 1.3.1), without a graphics card, and nothing when closed.
