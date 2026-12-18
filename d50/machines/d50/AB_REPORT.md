# Comparison with a real D-50

What has been compared against recordings of real hardware, how, and what came out. This is
a measurement report: it does not claim the engine sounds the same as a D-50, and nothing here
shows a bit-exact match.

## The recordings

Synthmania's Roland D-50 page (`https://www.synthmania.com/d-50.htm`) has recordings of a real
D-50, as MP3 at 44.1 kHz. Synthmania owns them: they were downloaded for analysis, are not
in this repository and must not be added to it.

Used here: the page's analysis of factory patch **37 Soundtrack**. It is played as single notes
C3, C4, C5 and C6, each first dry and then with reverb. There are separate takes of the
full patch ("Soundtrack-no-rvb"), the Upper tone alone ("U-MelloTones"), the Lower tone alone
("L-BriteFifth"), and each of the four partials alone ("UpperTone1/2", "LowerTone1/2"). Only
the dry notes are compared: the reverb here is a stand-in (see `ENGINE.md`).

Soundtrack is the best test this page offers without a PCM ROM: both tones are structure 1,
four synth partials, all square/pulse waves, no PCM. The patch compared is number 23 of the
user's own bank A, named Soundtrack with tones MelloTones and BriteFifth. Its key mode
(DUAL), tone balance (50), partial balance (70) and waveforms agree with Synthmania's
description. Measured detuning agrees with the patch's fine tune: the Upper C3 sits about
−3.4 cents flat and the Lower G3 about +4.3 cents sharp, for −3 and +4 in the patch.

## Method

- `tools/ab_compare.py` measures each hardware note against a render of the same patch and key by `tools/la_render` at 44.1 kHz, through the output stage.
- Dry: the render sets Reverb Balance to 0. Chorus and EQ stay as the patch sets them.
- Solo tones and partials: Partial Mute in the render (bit 0 partial 1, bit 1 partial 2).
- Unknowns on the recordings, and what stands in: **velocity** 100 (from about 61 up the
  pulse width is at its floor, so the spectrum no longer depends on it; the level and partial
  1's attack time still do). **Key-up**: estimated from
  each recording as the last moment its level is within 3 dB of its sustain. **Aftertouch, wheel**: none.
- The recordings have a noise floor, the renders none. `ab_compare` measures the floor on each
  recording's lead-in and leaves out the bands, frames and power that only noise fills.
- Band diff: mean absolute difference of the 1/6-octave long-term spectra after loudness
  matching. Centroid: power-weighted, noise subtracted, weighted by frame energy. Tuning:
  log-spectrum cross-correlation, render minus hardware. Envelope diff: mean absolute difference
  of the 5 ms level envelopes above the noise floor. T60: release decay from the key-up.
- MP3 coding adds its own error. Differences of a few dB in single bands are within what the
  codec, the chorus's moving comb and the unknown velocity can do.

## A correction this comparison made

The TVF envelope depth. The engine took the firmware's envelope byte at **two** cutoff units
per unit, a factor PicoFaceD5 calibrated on Roland's D-50 software. With Soundtrack's Lower
tone (cutoff 37, envelope depth 100) that drives the cutoff from 128 to about 261, far past
the chip's ceiling of 218: the render held at the ceiling for half a second and was two to
three times too bright. The hardware's brightness falls from the first frames: at C4 the
centroid sweeps 1556 Hz at 0.1 s to 952 Hz at 0.5 s. At **one** unit per unit, the
firmware's own byte, the render follows it (1619 Hz at 0.1 s, 1265 Hz at 0.4 s) and the
Lower tone's band difference falls from 13-23 dB to 4-14 dB:

| Recording | Key | Centroid hw | factor 2 (upstream) | factor 1 (now) | Band diff, factor 2 → 1, dB |
|---|---|---|---|---|---|
| Full patch | C3 | 175 | 302 | 192 | 8.9 → 3.2 |
| Full patch | C4 | 392 | 547 | 416 | 8.8 → 3.2 |
| Full patch | C5 | 736 | 1125 | 797 | 12.9 → 4.5 |
| Full patch | C6 | 1260 | 1900 | 1325 | 16.3 → 9.8 |
| Lower tone | C3 | 241 | 597 | 291 | 13.3 → 5.2 |
| Lower tone | C4 | 493 | 1015 | 566 | 13.0 → 3.7 |
| Lower tone | C5 | 918 | 2249 | 1090 | 16.2 → 4.9 |
| Lower tone | C6 | 1848 | 3819 | 1887 | 23.0 → 14.0 |
| Lower partial 1 | C3 | 418 | 1165 | 709 | 14.5 → 7.7 |
| Lower partial 1 | C4 | 784 | 2135 | 1169 | 10.4 → 4.1 |
| Lower partial 1 | C5 | 1292 | 3486 | 1556 | 17.6 → 9.9 |
| Lower partial 1 | C6 | 2103 | 5681 | 2479 | 24.4 → 14.5 |
| Lower partial 2 | C3 | 240 | 573 | 275 | 13.0 → 5.0 |
| Lower partial 2 | C4 | 466 | 868 | 519 | 12.0 → 4.0 |
| Lower partial 2 | C5 | 977 | 2107 | 1049 | 16.3 → 5.6 |
| Lower partial 2 | C6 | 1725 | 3670 | 1854 | 23.3 → 14.8 |

The change is `D5_TVF_ENV_SCALE` (default 1) in
`third_party/picofaced5/d5_engine/d5_synth_voice.h`. `d50_dsp_tests` checks it: a partial
built like this one must lose brightness from the start (it loses 14 %; at factor 2 it holds
still at the ceiling). Every partial with a TVF envelope depth above 0 sounds darker than
before, which is the direction the hardware shows.

## Results, after the correction

| Recording | Key | Band diff, mean dB | Centroid hw / render, Hz | Tuning, cents | Envelope diff, mean dB | Release T60 hw / render, s |
|---|---|---|---|---|---|---|
| Full patch | C3 | 3.2 | 175 / 192 | +0 | 3.2 | 3.43 / 3.35 |
| Full patch | C4 | 3.2 | 392 / 416 | +0 | 2.6 | 3.39 / 3.37 |
| Full patch | C5 | 4.5 | 736 / 797 | -1 | 2.3 | 3.35 / 3.30 |
| Full patch | C6 | 9.8 | 1260 / 1325 | -1 | 3.4 | 3.37 / 3.32 |
| Upper tone | C3 | 2.9 | 147 / 149 | +0 | 2.7 | 3.38 / 3.33 |
| Upper tone | C4 | 2.9 | 355 / 352 | +0 | 3.3 | 3.22 / 3.44 |
| Upper tone | C5 | 3.8 | 684 / 689 | +0 | 2.4 | 3.53 / 3.43 |
| Upper tone | C6 | 5.3 | 1133 / 1136 | -1 | 3.0 | 3.27 / 3.31 |
| Lower tone | C3 | 5.2 | 241 / 291 | +0 | 3.7 | 2.97 / 3.13 |
| Lower tone | C4 | 3.7 | 493 / 566 | +0 | 4.3 | 3.39 / 3.28 |
| Lower tone | C5 | 4.9 | 918 / 1090 | -3 | 3.2 | 3.74 / 3.34 |
| Lower tone | C6 | 14.0 | 1848 / 1887 | -3 | 3.2 | 2.67 / 2.95 |
| Upper partial 1 | C3 | 8.3 | 240 / 296 | +0 | 33.3 | 1.97 / – |
| Upper partial 1 | C4 | 4.3 | 424 / 399 | +6 | 14.6 | 1.46 / – |
| Upper partial 1 | C5 | 3.3 | 705 / 675 | +0 | 11.1 | 1.81 / – |
| Upper partial 1 | C6 | 10.5 | 1146 / 1173 | -4 | 11.2 | 2.04 / – |
| Upper partial 2 | C3 | 4.9 | 146 / 149 | +0 | 2.6 | 3.04 / 3.34 |
| Upper partial 2 | C4 | 4.0 | 356 / 352 | +0 | 3.6 | 3.56 / 3.36 |
| Upper partial 2 | C5 | 4.8 | 689 / 691 | -1 | 2.2 | 3.24 / 3.21 |
| Upper partial 2 | C6 | 5.3 | 1133 / 1136 | +0 | 3.1 | 3.24 / 3.45 |
| Lower partial 1 | C3 | 7.7 | 418 / 709 | +0 | 33.5 | 1.31 / – |
| Lower partial 1 | C4 | 4.1 | 784 / 1169 | +0 | 14.6 | 1.28 / – |
| Lower partial 1 | C5 | 9.9 | 1292 / 1556 | -5 | 13.0 | 1.23 / – |
| Lower partial 1 | C6 | 14.5 | 2103 / 2479 | -2 | 11.2 | 1.44 / – |
| Lower partial 2 | C3 | 5.0 | 240 / 275 | +0 | 3.4 | 2.88 / 3.12 |
| Lower partial 2 | C4 | 4.0 | 466 / 519 | +0 | 4.0 | 3.43 / 3.34 |
| Lower partial 2 | C5 | 5.6 | 977 / 1049 | +0 | 3.4 | 4.17 / 3.34 |
| Lower partial 2 | C6 | 14.8 | 1725 / 1854 | +1 | 3.3 | 4.55 / 3.20 |

**What agrees.** Pitch: within ±1 cent on the full patch and the Upper tone, within ±6 cents
everywhere. The Upper tone (cutoff 49, no filter envelope): centroid within 1-5 Hz on every
note, so the static cutoff law, the key follow and the pulse shape agree. Releases: T60
within 0.1 s on the full patch at all four keys, and within 0.3 s on the solo takes except
the Lower tone at C5 (3.74 / 3.34 s) and Lower partial 2 at C5 and C6 (4.17 / 3.34, 4.55 / 3.20 s). Both
attacks of partial 1 peak at about 0.55 s on the hardware and in the render.

## Remaining measured differences

1. **Falling envelope segments are 2 to 4.5 times too fast.** Partial 1 of both tones falls
   from its peak (T3 40, level 100 to 0). Read off directly, the hardware takes 0.16-0.19 s
   to fall 20 dB and the render 0.07-0.08 s, 2.2 times faster, on all eight notes. That
   reading understates it. A 5 ms envelope of each hardware take shows a notch about 0.25 s
   after the peak, near −45 dB, where partial 1 falls through a second, steady sound of the
   same pitch in opposite phase (item 5), and the cancellation steepens the fall before it.
   Fitted 0.02-0.45 s after the peak as a straight fall in dB plus that sound (rms error
   1.9-2.7 dB), the hardware falls at 72-114 dB/s on seven notes and 224 dB/s on Upper C6;
   the render falls at 257-379 dB/s, 3 to 4.5 times faster (1.7 at Upper C6). So the hardware's
   fall is a straight line in dB like the engine's, once that sound is allowed for; the bend
   reported earlier was the notch. The rising segment of the same envelope (T2 55, 25 to 100)
   and the release (T5 67) both agree, so the error is in the falling inner segment's
   duration: about 0.37 s for this segment on the hardware, 0.12 s in the engine. One segment
   value cannot fix a law, so nothing was changed: dry recordings of falling segments at other
   times and distances are needed. The Synthmania demos of the eight other factory patches
   that use synth partials only were downloaded for this and not used: they are played
   phrases with reverb (balance 22-55) and mostly chorus, with unknown notes and velocities.
2. **The Lower tone is still 2-21 % brighter** (centroid), its partial 2 alone 7-15 % and its
   partial 1 alone 18-70 % (that take is muddied by item 5). At C4, after 0.5 s, the hardware's
   filter closes about 0.1 s earlier than the render's.
3. **C6** shows band differences of 5-15 dB even where the centroid agrees within 0.3-7 %. Not
   yet explained; at 1-1.6 kHz fundamentals few harmonics fall in each band, so single
   harmonics and the codec weigh heavily.
4. **Upper partial 1 at C4**: the hardware's 2nd harmonic is 7.7 dB stronger. Not explained.
5. The **partial 1 takes** contain a second, steady sound at the same pitch, 18-30 dB under
   partial 1's peak (fit in item 1), in opposite phase to it on seven of the eight notes. Its
   level fits partial 2 left at a low setting: in these takes partial 1 also sits 2-3 dB
   above partial 2 at C4-C6, where the engine's renders, muting partial 2 and keeping
   Soundtrack's Partial Balance of 70, put it 3-4 dB under. That suggests Synthmania soloed the
   partials with Partial Balance rather than Partial Mute. It is not proven (the takes' gains
   differ by up to 3 dB), and it does not explain the opposite phase: Munt's model of the same
   chip sums the two partials of a pair in phase, and so does this engine. Whether a real
   D-50 does could not be settled here: its chorus starts at a different phase on each take,
   which moves a full-versus-partial level comparison by up to 11 dB. The sound makes the
   partial 1 takes' envelope differences (11-33 dB) meaningless after the fall.

## Not compared, and why

- **PCM patches** (Fantasia, Digital Native Dance, Staccato Heaven, Pizzagogo and every patch
  with a PCM partial): no PCM ROM in this environment. With your own ROM dump, run the same
  procedure. Synthmania's preset demos are also played phrases with reverb, so the notes,
  velocities and timing would have to be transcribed first.
- **Synthmania's "SQUARE waveform" take** (an initialized partial at cutoff 60, then 100): the
  Owner's Manual does not list the initialized values, so the patch cannot be rebuilt.
  Pitch only: C3-C6 measure within ±0.05 semitone (the measurement's resolution).
- **Waveform demos SAW and SQU**: the square plays at 262.3 Hz and the sawtooth at 524.5 Hz.
  If both were played on the same key, the hardware's sawtooth sounds an octave above its
  square, as the engine's does (square × cosine). The key is not stated, so this is
  consistent, not proof.
- **Reverb**: a stand-in, not compared.

## Blind listening

An ABX set of the twelve dry notes (full patch, Upper and Lower, C3-C6) was prepared with
`tools/abx_prepare.py`: 24 trials, onsets aligned, loudness matched. Nobody has listened to
it yet: this environment has no listener. It holds Synthmania's recordings, so it stays
private. To score your answers: `python3 tools/abx_prepare.py score DIR DIR/answers.csv`.

## Repeating it

```
python3 tools/ab_compare.py HARDWARE.wav RENDER.wav --f0 HZ --window 0.3 1.0 --release KEYUP_S --json out.json
```

Cut each note from the recording with at least 25 ms of lead-in (the noise floor is measured
there). Render with `la_render --patch soundtrack.bin --note N --vel 100 --hold KEYUP_S
--rate 44100`, the patch bytes taken from your bank and Reverb Balance (byte 415) set to 0.
