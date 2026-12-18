# IA-LA D-50 engine: where each part comes from, how it was checked, what still differs

IA-LA D-50 is an independent, unofficial project. It is not made, endorsed or supported by
Roland Corporation. "D-50", "D-550" and "LA" name the instrument this engine imitates; they
are Roland's trademarks.

This file covers the sound engine of `machines/d50` as rebuilt in December 2026. Every
statement here belongs to one of four kinds, and each one is labelled:

| Label | Meaning |
|---|---|
| **firmware (PicoFaceD5)** | PicoFaceD5's author reports reading it out of the D-50's program EPROM and the internal ROM of its uPD78312. This project has no firmware image, so these claims were **not re-verified here**. |
| **manual** | Stated in Roland's own documentation. The page is given. |
| **calibrated (PicoFaceD5)** | PicoFaceD5 set the value by measuring Roland's D-50 software or recordings. It is close, not exact. |
| **this project** | A choice or estimate made here. Where the documentation is silent, this is a model, not the machine. |
| **hardware-checked** | Compared here with recordings of a real D-50 ([`AB_REPORT.md`](AB_REPORT.md)). Names what was checked and how close it came. |

Only synth partials have been compared with a real D-50 so far, on one factory patch
(Soundtrack, four keys): see [Comparison status](#comparison-status). Nothing here claims an
exact or bit-perfect match.

## Signal path

```
MIDI ─► PluginProcessor (sample-accurate split of each block at every event)
      ─► D50Engine adapter: key mode routing, SEPARATE channels, Chase Play, holds
      ─► PicoFaceD5 engine (third_party/picofaced5, GPL-3.0-or-later), at 32 000 Hz:
           Patch ─► Upper tone, Lower tone (16 voices whole, 8 + 8 dual/split)
                    each voice: 2 partials, structure 1-7, ring modulator
                    partial: WG (synth saw/square + PW, or PCM wave 1-100), TVF, TVA
                    per tone: pitch envelope, 3 LFOs, bender, aftertouch, portamento
                 ─► tone balance, EQ, chorus per tone ─► reverb ─► stereo out
      ─► OutputStage: DAC hold (sinc response) + band-limited resampling to the host rate
```

At a host rate of exactly 32 000 Hz the output stage is bypassed and the host receives the
engine's own samples.

## Provenance, part by part

| Part | Kind | Detail |
|---|---|---|
| Chip sample rate 32 000 Hz | hardware + measurement by others | MAME `roland_d50.cpp`: LA32 clock 32.768 MHz, one stereo sample per 1024 clocks. fm1-d50's RESEARCH.md (section 6) cross-correlated five PCM waves of PicoFaceD5's engine with Synthmania's recordings of the same waves on a real D-50: 32 kHz within about 1 cent. Not re-measured here. |
| Structures 1-7, partial pairs, ring modulator routing | manual + firmware (PicoFaceD5) | Advanced Course structure table; PicoFaceD5 `d5_voice.h`. |
| Synth WG: sawtooth, square, pulse width, PW velocity/aftertouch/LFO modulation | firmware (PicoFaceD5) for the routing; **calibrated (PicoFaceD5)** for the pulse-width law | Measured against Roland's D-50 software. |
| PCM waves 1-100, loops, combination waves 77-100 | firmware (PicoFaceD5) | Sample table reconstructed from decoded audio, then confirmed by the EPROM's bank window (start page and length class per wave; 76 geometries exact, 24 combination waves as loops over larger regions). Generated into `d5_pcm_table.h` by `tools/gen_pcm_table.py` from `d5_sample_table.json`. Contains only word offsets, no PCM data. |
| PCM pitch: every wave at f/250 words per sample, coarse 36 = stored rate on C4 | firmware (PicoFaceD5) | IC25 `0x0F49`. |
| PCM decoding (sign + 15-bit log magnitude, permuted address and data lines) | this project, from the user's existing decoder | Checked by SHA-1 of the user's ROM (see below). |
| TVF cutoff, resonance, key follow | firmware (PicoFaceD5) for tables and routing; **calibrated (PicoFaceD5)** for the filter ceiling | **hardware-checked**: cutoff 49 without envelope, C3-C6, spectral centroid within 1-5 Hz of a real D-50. |
| TVF envelope depth | firmware (PicoFaceD5): the firmware's envelope byte, one cutoff unit per unit | **hardware-checked**, and changed here: PicoFaceD5 doubled the byte to match Roland's D-50 software; a real D-50 follows the byte. Cutoff 37 with depth 100: centroids 2-21 % above the hardware's, against 100-150 % with the doubled byte. |
| WG pitch envelope, TVF envelope, TVA envelope (5 segments, rate index per segment, level-compensated inner segments, rate-constant release) | firmware (PicoFaceD5) | The release distance lookup is computed then overwritten in the ROM: reproduced as the ROM behaves. |
| Absolute envelope clock | **calibrated (PicoFaceD5)** | Every ratio from the ROM, the one scaling constant from four measurements; "good to a few percent". Envelope tick 97.65625 Hz (6 MHz / 6 / 10240). **hardware-checked**: release (T5 67) T60 within 0.1 s at C3-C6 and a rising segment (T2 55) to the peak time; a **falling** inner segment (T3 40, 100 to 0) runs 2 to 4.5 times too fast (0.12 s here, about 0.37 s on the hardware). |
| Key follow, velocity and depth tables | firmware (PicoFaceD5) | |
| LFO rate law and two-phase delay | firmware (PicoFaceD5) | LFO depth constants **calibrated (PicoFaceD5)**. |
| Portamento | firmware (PicoFaceD5) | Rate table at IC25 `0x18E3`, 1.75 × T semitones per second. |
| Bender modes, aftertouch routing | firmware (PicoFaceD5) | |
| Ring modulator gain | **calibrated (PicoFaceD5)** | |
| Voice allocation: one pool of 16, all 16 to Upper in WHOLE, 8 + 8 otherwise, FIFO free list, a new note is dropped when the pool is empty (no stealing) | firmware (PicoFaceD5) | PicoFaceD5's CPU governor (for its microcontroller) is never called in this build: all 16 voices always render. |
| Solo (mono) tones use one voice slot, so portamento glides from the previous note | **this project** | Upstream gave each solo note a fresh slot, which made portamento silent in solo modes. One slot per solo tone is the simplest model that glides; the firmware's own solo logic was not available to check. |
| Key modes WHOLE, DUAL, SPLIT, SEPARATE and their -S solo variants, in that order | manual | Advanced Course p.70. |
| SEPARATE: Lower on the basic channel, Upper on the per-patch Separate Rx channel, or on the global "Receive Channel in Mono Mode" when the patch says OFF | manual | Advanced Course p.53, p.56. The default global channel 2 is **this project**'s choice; the manual gives no default. |
| Hold modes (Upper, Lower, both) | manual + firmware (PicoFaceD5) | |
| Chase Play: modes UL, ULL, ULU; level; time; only in WHOLE and DUAL | manual | Advanced Course p.74; D-550 Owner's Manual p.20, p.47; Roland's D-50 software manual. |
| Chase time law: (Time + 1) envelope ticks, 10.24 ms to 1.034 s | **this project** | No manual gives a time in milliseconds. |
| Chase repeats: each repeat's velocity × Level/100, stop below one velocity step or after 32 repeats; UL plays once | **this project** | The manual says the repeat count depends on Level and velocity, and that repeats don't decay with TVA velocity sensitivity 0. Both hold for this model; the cut-off and the cap are estimates. |
| Tone balance, output level | firmware (PicoFaceD5) | Output summing made linear (see changes below). |
| Equalizer, chorus | stand-in (PicoFaceD5) | "The panel's parameters do what they say, the algorithm is not the chip's." |
| Reverb types 1-32 | stand-in (PicoFaceD5) | A Boss RRV-10 topology (the MT-32's reverb, as modelled by Munt): each of the 32 panel types mapped onto its room, hall or plate core or a tapped delay, decay times and delay taps calibrated by PicoFaceD5 against reference recordings (its comments cite Roland's D-50 software). Not the D-50's impulse responses. |
| Reverb data for types 17-32 in a bulk dump | stored, not played | The D-50 loads types 17-32 from data in the dump. That data is imported, kept and exported unchanged, but the stand-in always plays its model of the factory set for 17-32. |
| DAC hold | this project, from the hardware | A multibit DAC holding each sample: \|H(f)\| = sinc(f / 32 kHz), −1.44 dB at 10 kHz measured here. |
| Analogue anti-imaging filter | stand-in | Not measured on a D-50. A linear-phase low-pass (pass band to about 14.5 kHz, stop band from 16 kHz) replaces it. Images measured below −105 dB. Run the host at 32 kHz to hear the engine without it. |
| Noise, hum, saturation, "vintage" colouring | none | Nothing of the kind is added anywhere. |

Every modern addition that changes the sound is listed above: the output stage's resampling
filter (bypassed at 32 kHz) and the effect stand-ins. There is no other enhancement to switch
off.

## Changes to the vendored PicoFaceD5 engine

`third_party/picofaced5` is PicoFaceD5 at commit `523cf0d3807b00a039381f55cfd3e8a229b8ca28`
(Michi71/PicoVintageSynthCollection, 2026-12-07), committed unmodified in this repository first
so every change is a reviewable diff. Each change is marked `[IA-LA D-50 modification]` in the
source:

| File | Change | Why |
|---|---|---|
| `d5_pcm_voice.h` | PCM words may be `float` (`D5_PCM_WORD`); default stays upstream's `int16_t` | The ROM's log values decode to more than 16 bits; requantising loses detail below 2^-15 of full scale. |
| `d5_pcm_voice.h` | `rate_scale` per sample reference, 1 for the ROM | Only for waves the user loads from their own files. The ROM's f/250 rule is untouched. |
| `d5_patch_map.h` | `int16_t` → `PcmWord` in signatures | Follows the change above. |
| `d5_pcm_table.h` | Generated from `d5_sample_table.json` | Upstream builds it at boot from a flash blob. |
| `d5_lfo.h` | `Lfo::update()`: new rate, wave, delay for a running LFO, phase kept | Upstream applied LFO edits only on the next patch load, so LFO knobs did nothing until then. |
| `d5_patch.h` | `Tone::reconfigure` sends the new LFO values to the shared LFOs | Same fix. |
| `d5_patch.h` | `Tone::silence` returns every voice to its power-on state | A reset left envelopes and pitch state behind. |
| `d5_patch.h` | `apply_voice_limits()`: the key mode's pool split, one slot for a solo tone | Solo portamento (see above). |
| `d5_patch.h` | `note_on_tone`, `note_off_tone`, `tone_voices_sounding`, `spec()` | Lets the adapter play one tone, for SEPARATE and Chase. |
| `d5_patch.h` | Linear output: no output soft bend | Upstream bends the sum for the Pico's fixed-point output; a float host needs no bend, and the D-50 output is not reported to saturate there. |
| `d5_patch.h` | A solo tone cuts the same key struck again | Upstream left the old note sounding under the new one. |
| `d5_synth_voice.h` | `D5_TVF_ENV_SCALE`, default 1: the TVF envelope at the firmware's byte | Upstream's 2 came from Roland's software; recordings of a real D-50 follow the byte (`AB_REPORT.md`). Define it as 2.0f for upstream's reading. |

Not used from upstream: the Pico firmware, its UI, its USB and flash code, the CPU governor,
and its bank files.

## What this project added around the engine

- **Adapter** (`Source/D50Engine.cpp`): patch bytes to engine, all 113 host controls written
  to their patch bytes, live edits without reloading, hold and sustain, SEPARATE routing,
  Chase Play with an allocation-free event queue, reset and all-notes-off.
- **Output stage** (`Source/OutputStage.h`): described above. The resampling kernel is built
  only when the rate or the hold switch changes (129 ms → 0.01 ms per `prepare`).
- **SysEx** (`Source/D50SysEx.cpp`): DT1 import and export with Roland checksums, D-550 bytes
  40-42 (Chase switch, main and separate channel portamento switches) named as in the D-550
  Owner's Manual p.126-128, handshake dumps (WSD, DAT, ACK, EOD) imported like DT1, invalid
  frames reported, nothing applied from a bad file.
- **PCM ROM loading**: the user's own dump is found at run time, as one 512 KiB IC30 image
  (SHA-1 `e9f5b38b9b5fce04beb4cf871401e821a42edacb`, CRC `e2aed2d9`) or as IC30A and IC29B
  halves (CRC `1461c0fb`, `e50599bf`). A file with another checksum is refused. No PCM data
  is in this repository.
- **Global Separate channel**: a host parameter, "D-50 Separate Rx Channel".

## Verification

All results below are from this repository's tests on Linux x86-64, Release build. Build and
run them with `-DLEMUS_MACHINES=d50 -DLEMUS_TOOLS=ON -DBUILD_TESTING=ON`.

`d50_dsp_tests BankA.syx BankB.syx` (59 checks, 0 failed; the two banks are the user's own,
not part of this repository):

| Check | Measured |
|---|---|
| Pitch law, square at notes 45, 60, 69, 84 | 110.000, 261.625, 440.000, 1046.502 Hz: within 0.01 cent of 440 × 2^((n−69)/12) |
| A4 at host rates 44.1, 48, 96 kHz | 440.000 Hz at each |
| Bend +1 with range 2 | 493.883 Hz (B4) |
| Sawtooth = square × cosine of the fundamental (LA32, as in Munt's LA32WaveGenerator) | square: no 2nd harmonic; sawtooth: no component at the fundamental, so it sounds an octave up |
| Pulse width: duty halves every 25 panel steps | panel 25: 4th harmonic −50.4 dB; panel 50: 8th harmonic −45.2 dB under the fundamental |
| Structure 2 ring modulator vs structure 1 | difference tone at 130.4 Hz: 0.165 with ring, 0.00000 without |
| PCM: f/250 words per sample | 256-word loop on C4: 130.812 Hz (expected 130.813); loop wraps without a click; one-shot ends after 3913 samples (expected 3913); silent without a ROM |
| Voices, 40 keys struck | WHOLE 16 notes, DUAL 8 notes (8 + 8 voices), SPLIT 16; the rest dropped, none stolen |
| Hold Mode U; SEPARATE channels | pedal holds Upper only; Lower on the basic channel, Upper on channel 2; with the patch's Rx OFF, Upper on the global channel (9 in the test) |
| Output stage at 44.1, 48, 96 kHz | unity at DC; −0.01 dB at 1 kHz, −1.44 dB at 10 kHz, −2.93 dB at 14 kHz (sample-and-hold exactly); images −105.5 to −117.8 dB; a 32 kHz host gets the samples untouched |
| Real time | the same notes after `prepare()` render identical samples; 0 heap allocations in 200 blocks |
| TVF envelope at the firmware's byte: narrow pulse, cutoff 37, depth 100, G4 | centroid 1827 Hz at 0.05-0.15 s, 1579 Hz at 0.30-0.40 s, falling from the start as on the hardware (2349 and 2351 Hz, held at the ceiling, with the doubled byte: the test fails there) |
| Live LFO edit, rate 40 → 80 mid-note | difference 0.000 before, 2089.1 after (0 with the old code: the test catches the bug) |
| WHOLE-S portamento | 1 voice after a legato pair; 326.1 Hz 20-84 ms after the second key, between C4 and C5; 523.25 Hz after the glide |
| Chase DUAL UL, DUAL ULU, WHOLE ULL, switch off, SPLIT | Lower once one step later; Lower/Upper alternating; at Level 50 and velocity 127, 6 repeats before one velocity step (7 Upper voices); no chase when off or in SPLIT |
| 300 random patches over every value the MIDI Implementation allows | 0 non-finite or runaway outputs |
| Banks A and B | 64 of 64 patches finite and bounded each; loudest peaks 0.601 and 0.542 |

`d50_dsp_tests --audit` (59 checks, 0 failed, 128 s): every one of the 448 bytes of a patch
is changed, one at a time, on 18 base patches (9 random, 9 with fast envelopes and Chase on),
and the render is compared. Result: **0 sound-relevant bytes never reach the sound**. Bytes
excluded by definition: names, the two MIDI transmit bytes (37 channel, 39 program change),
and the reserved extension areas (patch 43-63, common 48-63, partial 54-63).

`lemustest_d50 --d50 BankA.syx D50_ORIG.mid BankB.syx`: all checks passed. 124 host
parameters; 113 knobs write their bytes; mixer and performance controls change the sound;
SysEx receive switch and device ID gate DT1; a handshake capture imports like DT1; 0 of 28 672
patch bytes changed by an import and export round trip; 64 patches complete per bank. The PCM
ROM checks are skipped without a ROM.

The Linux VST3 loaded in `d50host`: finite, audible, unclipped output, silence before the
first note, host parameter round trip, 0 failures. A 5 s render at 96 kHz takes 117 ms; a
10.5 s eight-note chord takes 0.28-0.47 s.

**Windows x64** (GitHub Actions, `.github/workflows/build-d50.yml`, Visual Studio 2026 /
MSVC 14.52, built without the PCM ROM, banks or photo, 18 December 2026): VST3, standalone EXE
and the test tools build; `d50_dsp_tests` 57 checks, 0 failed (the two bank checks need the
banks); `lemustest_d50 --d50` all checks passed, with the photo and embedded-bank checks
skipped; `d50host` loads the VST3 and renders at 44.1, 48 and 96 kHz with 0 failures, peak
0.05017 / 0.05012 / 0.05029 and RMS 0.00845, the same values as a Linux build without the banks;
pluginval 1.0.4 at strictness level 5 reports SUCCESS (scan, cold and warm open, programs,
editor, editor while processing, audio processing, state, automation, parameters, buses).
Its "vst3 validator" group was skipped, because no path to Steinberg's validator was given, so
Steinberg's own validator has not been run on this build.

**Not verified here**: anything that needs the PCM ROM, FL Studio 25, Steinberg's VST3
validator, and any comparison with a real D-50 beyond the synth partials in `AB_REPORT.md`.

## Remaining differences and unknowns

1. **Hardware comparison is partial.** One synth-only patch (Soundtrack) on four keys. PCM
   partials, structures with PCM or ring modulation, LFOs, the pitch envelope and the effects
   have not been compared with a real D-50. Measured differences on Soundtrack, in
   `AB_REPORT.md`: falling envelope segments 2 to 4.5 times too fast; the filter envelope's
   tone 2-21 % bright; 5-15 dB band differences at C6.
2. **Firmware claims are second-hand.** This project has no D-50 firmware and did not
   disassemble one.
3. **Reverb, chorus and EQ are stand-ins**, not the effect chip's algorithms. This is the
   largest audible difference PicoFaceD5 reports.
4. **Reverb data in a dump** (types 17-32) is stored, not played: the factory set's models play.
5. **Calibrated constants** (pulse-width law, TVF ceiling, LFO depth, ring gain) are close to
   Roland's software, not measured on hardware. The envelope clock is checked on the release
   and one rising segment only.
6. **Chase Play** time law, repeat cut-off and the 32-repeat cap are estimates.
7. **Solo voice model** (one slot per solo tone) is this project's model.
8. **Global Separate channel default** (2) is a choice.
9. **Anti-imaging filter** is a stand-in; at 32 kHz host rate it is bypassed.
10. **D-550 Chase on/off by CC 66-95** is not mapped.
11. **The 32 kHz chip rate** rests on MAME and on fm1-d50's measurement (about 1 cent), not on a measurement made here.
12. **The Owner's Manual Basic Course** was not found; only the Advanced Course was read.
13. **Polarity of the two partials of a pair** is unknown. The engine sums them in phase, as
    Munt does for the same chip. Synthmania's single-partial takes hold a same-pitch sound in
    opposite phase that is not explained (`AB_REPORT.md`, item 5).

## Comparison status

[`AB_REPORT.md`](AB_REPORT.md) has the full results. In short: 28 dry notes of Synthmania's
recordings of a real D-50 playing Soundtrack (full patch, each tone, each partial; C3-C6) were
measured against renders. Pitch agrees within ±1 cent on the full patch. The Upper tone's
spectral centroid agrees within 1-5 Hz, and release T60 within 0.1 s on the full patch. One
correction came out of it (the TVF envelope depth, above). The remaining differences are
listed there and above. A blind ABX set was prepared; nobody has listened to it yet.

## Comparing against a real D-50

You need recordings of a real D-50, with patch, notes, velocity and controllers known, and
for PCM patches your own ROM dump.

1. Render the same patch and notes, at the recording's rate:

   ```
   la_render --syx BankA.syx --index 0 --pcm IC30.bin --note 60 --vel 100 --hold 2 --tail 2 \
             --rate 44100 -o render.wav
   ```

   Without `--syx` it plays one neutral synth partial (sawtooth, or `--square`).

2. Measure:

   ```
   python3 tools/ab_compare.py hardware.wav render.wav --name "Fantasia C4" --f0 261.63 \
           --json fantasia.json --plot fantasia.png
   ```

   It reports level, 1/6-octave spectrum, tuning in cents, harmonics, envelope times,
   centroid, pitch and vibrato, stereo and tail decay, each as render minus hardware.

3. Listen blind:

   ```
   python3 tools/abx_prepare.py prepare hardware_dir/ render_dir/ abx/ --trials 16
   python3 tools/abx_prepare.py score abx/ answers.csv
   ```

   Files are onset-aligned, faded and loudness-matched (BS.1770). Each trial gives A, B and a
   random X; the score is the binomial probability of guessing that well.
