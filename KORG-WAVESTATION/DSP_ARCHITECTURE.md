# DSP architecture

```
MIDI / SysEx ─► Control (edit buffers, library) ─► Link (lock-free queue) ─► Engine ─► four buses A B C D ─► Effects FX1, FX2 ─► outputs 1-4
                    ▲                                                          ▲
              FrontPanel (LCD) ◄─ Gui                                   WaveSet (user's PCM)
```

| File | Role |
|---|---|
| `core/Model` | KORG's own byte layout with typed access; round trips are bit exact |
| `core/SysEx`, `core/Roms`, `core/Waves` | import, identification, wave data |
| `core/Engine` | voices, modulation, wave sequences, buses, resampling |
| `core/Effects` | 55 programs in 30 parameter groups |
| `core/Control` | editing, compare, write, library, project state |
| `core/FrontPanel` | LCD pages and buttons as a state machine without graphics |
| `plugin/` | JUCE: processor, panel, settings |

`core` has no dependency besides the C++ library and is tested without JUCE.

## Timing

The engine runs at 31.25 kHz in fixed ticks of 16 samples, whatever the host does. Events are queued with their time. The output is therefore the
same for every host block size (tested, difference below 0.0001). A windowed-sinc resampler converts to the host's rate.

## Voice

wave or wave sequence (two overlapping players for a crossfade) → 8-point interpolation → four one-pole low-pass sections, exciter → amplitude envelope,
level and mix → pan → bus sends. Modulators: envelope 1, amplitude envelope, mix envelope, pitch ramp, two LFOs, keyboard, velocity, aftertouch, wheel,
pedal, MIDI 1 and 2. The mix is linear: the four shares always add up to one.

## Missing waves

`WaveSet` can be made of two sets: the loaded one and `core/Substitutes`. A wave is taken from the second only if the first lacks it. Everything that reports on waves asks
the first. The substitutes are computed once per process (about 0.25 s, 21 MB, shared by all instances): additive partials, noise and falling tones, chosen by name, with
loops that hold whole periods, at 0.3 RMS like the expansion waves. In the strict mode the second set is absent.

## Constants without a source

They are in one place, `core/Calibration.h`, and nowhere else: envelope tick, cutoff at 0 and 99, amplitude curve, modulation depths, LFO range, voice gain.
Measurements from a real SR can be entered there without touching the engine.

## Effects

With the SR firmware: the firmware's code runs in an H16 core (`core/H16`) and drives a model of the MDE chip (`third_party/lemus/mde`), see
RESEARCH/SR_FIRMWARE.md. Load: about 5 % of one core in real time. Without the firmware, the approximations below are used:

| Kind | Method |
|---|---|
| Halls, rooms, plates | four damped combs into two all-passes a side. The lengths of Hall are those Lemus read from the M1's program for the same MDE chip; the other sizes are scaled from them and are guesses |
| Early reflections, gates | tapped delay lines |
| Delays, multitap | fractional delay lines, one-pole damping |
| Chorus, flanger, pitch shifter | modulated delay lines, two crossfading windows for the shifter |
| Phaser | chain of first-order all-passes |
| Overdrive, distortion, exciter, EQ | wave shaper with filters, shelves and peaks |
| Rotary, tremolo, auto pan | amplitude and delay modulation |
| Compressor, gate, vocoder | envelope followers, filter bank |

## Real-time behaviour

No allocation, lock or file access in `process()`; a test counts allocations. Libraries, waves and edits reach the audio thread through the queue and are
freed on the message thread.

## Not added

No artificial noise, drift or hum. The only colouring is the image spectrum of the 31.25 kHz converter and its output filter, which the Calibration switch
`vintageDac` turns off.
