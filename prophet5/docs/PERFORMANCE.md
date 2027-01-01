# Processor load, before and after

Program: `bench` (`tests/bench.cpp`), the same file built against version 1.1.0 and 1.2.0 with the same compiler flags
(GCC 13, `-O3`, plain SSE2), run alternately on one shared 2.1 GHz Xeon. It calls the plugin's own `processBlock`.
Figures are per cent of one core; each is the lowest of four runs, because other users of that machine only ever add to it.

| Sample rate | Buffer | No notes | Five voices | Five voices, slowest 0.1 % of the blocks |
|---|---|---|---|---|
| 44100 | 64 | 10.7 → 4.2 | 14.7 → 7.8 | 26.1 → 11.2 |
| 44100 | 128 | 11.5 → 4.6 | 14.6 → 7.9 | 20.6 → 13.3 |
| 44100 | 256 | 11.1 → 4.6 | 14.4 → 7.8 | 18.1 → 9.1 |
| 44100 | 512 | 11.1 → 4.6 | 14.4 → 8.0 | 16.1 → 10.4 |
| 48000 | 64 | 11.5 → 5.0 | 15.1 → 8.6 | 26.0 → 24.7 |
| 48000 | 128 | 11.5 → 5.1 | 15.1 → 8.6 | 21.2 → 15.3 |
| 48000 | 256 | 11.8 → 5.1 | 15.1 → 8.7 | 17.3 → 13.7 |
| 48000 | 512 | 11.5 → 5.1 | 15.1 → 8.7 | 17.2 → 12.4 |
| 96000 | 64 | 11.6 → 5.0 | 15.1 → 8.7 | 35.4 → 15.8 |
| 96000 | 128 | 11.8 → 5.0 | 15.2 → 8.7 | 21.6 → 23.3 |
| 96000 | 256 | 11.5 → 5.1 | 15.2 → 8.9 | 21.1 → 20.0 |
| 96000 | 512 | 11.6 → 4.9 | 15.0 → 8.7 | 18.9 → 12.4 |

Four instances with five voices each, 48 kHz, 256 samples: 60.0 → 36.0. The last column mostly shows the shared
machine: at 64 samples it rests on one or two blocks. The load hardly depends on the sample rate, because the internal
rate is 176.4 to 192 kHz in every case. FL Studio 25 was not measured; `FL_STUDIO_TEST.md` step 10 does that.

## What changed

| | |
|---|---|
| Filters | the five are calculated side by side with SSE2. Same equations, same solver: every one of 2 million steps with moving cutoff, resonance, noise and overdrive agrees with the single filter within 5.2e-11 V |
| Resonance loop | its solver starts from the last two samples instead of one, and needs fewer rounds for the same result |
| Oscillators | samples without an edge, corner or reset (most of them) take a short path with identical arithmetic |
| Mixer, decimator | four or two values at a time |
| Nobody playing | once every final VCA is shut, the filters run at a quarter of the rate. They are inaudible then, and a new note still finds them in a live state |
| Noise sources, wheel modulation | not calculated while their level is zero |

In audio: eight programs, the same chord rendered by 1.1.0 and 1.2.0. Every third of an octave keeps its balance within 0.27 dB; the
level is 3.7 dB lower throughout, for the reasons in `CHANGELOG.md`.

Unchanged on purpose: the 4x internal rate, double precision, and every circuit model.

## Real-time safety

- No memory allocation in `processBlock` during 4 s of notes, controllers and program changes (`plugin_tests cost` counts them).
- The audio thread never waits for a lock: it tries one, which only loading a state or a power cycle holds, and is silent for that block.
- Denormals are flushed to zero for the whole call.
- Latency is 18 samples (0.38 ms) at 48 kHz, unchanged.

## The window

The case, wood and lettering are drawn once per window size into a picture. After that only a moving knob, switch or light is
redrawn. An open window at rest costs 2.1 % of a core on that machine, without a graphics card, and nothing when closed.
