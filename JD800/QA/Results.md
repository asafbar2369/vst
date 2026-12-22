# JD-800 0.5.3 | Windows x64 validation

This evaluation build falls short of hardware equivalence. It retains the original front panel. See GUI.txt for five file comparisons and Reproduction.txt for the repeat render hashes. CleanBuild.txt includes a fresh Release build from staged source and a scan without private files.

## Playing and measuring the bank

The same instrument module was copied to an isolated host with external PCM and patch resources. A second process rendered the same 64 files byte for byte. Each 48 kHz stereo PCM24 audition uses 256-frame blocks. At blocks 0, 180 and 390 it triggers MIDI keys 48, 60 and 69 at velocities 64, 96 and 112. A chord on 48, 55, 60 and 64 at velocity 88 lasts from blocks 660 to 1230. See Docs/Audition.mid. The separate 960-trial suite plays notes 36, 60 and 84 at five velocities for 320 or 1280 ms. A passing trial does not establish an authentic timbre.

[Original manual](https://cdn.roland.com/assets/media/pdf/JD-800_OM.pdf) sections I-17, I-23 to I-26, I-30, I-46, I-68 through I-72, I-80, I-88 and I-94 through I-96 inform response tests. FAT DIST shaping, the filter curve, the four velocity curves, chorus stereo crossfeed and envelope times remain approximations. The EQ precedes Group A. The first enabled Group B stage receives a mono send. Later stages use accumulated returns. Tests include timed impulses, dry rejection and a pre-EQ distortion comparison.

[YouTube chapters by SynthMania](https://www.youtube.com/watch?v=yiSmi-84aCg) and [Andy Whitmore](https://www.youtube.com/watch?v=NTVrHbFEpKg) were cross-checked against the 128 timestamps in Docs/Listening.csv. Chapter checks verify navigation only. The two archived Whitmore columns in Comparison.csv come from the project's historical JD800-SYX-comparison.csv. They were neither independently verified nor used as ground truth. No YouTube track was auditioned or decoded in this pass.

The numeric reference columns use the project's 64 local [SynthMania MP3 performances](https://www.synthmania.com/jd-800.htm). The music, velocities, playing style, recording path, level and compression differ. The analyses cannot separate these factors. In particular the 440 Hz measurement only applies to neutral A4. A tuned layer, pitch modulation or a harmonic can dominate a factory patch.

## Differences from the reference performances

Absolute median errors use octaves for centroid, percentage points for energy at or above 4 kHz and dB for stereo side/mid. Counts compare the absolute difference for each of 64 performances. No composite score is used.

| Measure | 0.5.2 | 0.5.3 | Closer | Farther |
|---|---:|---:|---:|---:|
| centroid_Hz | 0.602 | 0.603 | 31 | 32 |
| above4k_pct | 1.454 | 1.451 | 32 | 27 |
| side_mid_dB | 1.269 | 1.337 | 24 | 38 |

No aggregate similarity claim is made. Small floating point differences can count as changes here. Performance, note selection, gain and effects are unmatched. See Ranges.csv for variation within overlapping MP3 windows. All64.csv separates the two source series and the four musical phrases. The archived Whitmore figures are unverified.

## Changes and listening checks

- The neutral pitch remains unchanged. 78 enabled Tones across 38 slots use Pitch Random 1 through 19. A fractional-cent slope restores small repeatable per-note offsets in this range. The spread is modeled. JDTools model export still rounds these values to 20. Keep the SYX for lossless patch storage.
- The direction and cap of TVA Bias follow manual I-68 through I-71. The A3-E4 diagram sets the modeled maximum negative slope. Other slopes are estimates. The test covers 128 keys, three directions and 21 bias levels. Positive pressure at the amplifier is limited before LFO modulation per I-72. None of the five editor assets changed.
- Millennium has 16.02 percent upper-band power against 26.23 percent in the separate recording. Its side/mid measurement is -3.10 versus -3.21 dB. Crystal Rhodes has a local A4 centroid fall from 2152 to 419 Hz. Wailing Guitar still shows 0.70 percent upper-band power against 1.77 percent. Its strongest A4 line is 880 Hz. Hearts of Space reaches 90 percent of local A4 peak in 595 ms.
- Holds.csv uses separate instances at C4 velocity 100, 16 s hold and 8 s release. Attack90 measures first 256-sample RMS block above 90 percent of the maximum sustained-note block RMS. Last above -80 dBFS is right-censored at 8 seconds. Step is the largest adjacent-sample difference, including across block boundaries. Strong high frequencies can also create large steps. LongNotes contains seven matching PCM24 WAVs. LongSpectra.csv compares the first second to the last four seconds before release. Short demos miss the late response of 2-way Slide.
- Factory-split.txt validates 64 temporary dumps re-imported into different slots by the same C++ reader as the instrument. Each 384-byte record matched the loaded bank. The split utility does not export other memory areas.

Audio.csv uses non-overlapping 4096-sample Hann windows with summed channel powers. Spectra omit frames below 1% of peak frame energy. Other metrics cover the complete recording. Focus.csv uses 5 ms RMS windows for first rise to 90%, a 2 to 12 Hz modulation search after 100 ms, 300 ms start and end spectra, and 250 ms windows at both ends of the tail. These are mixed-output observations. They do not identify isolated LFO, filter or reverb coefficients. Effects.csv reports programmed settings. Versions.csv covers eight blind comparison selections.

## Tests and boundaries

- Steinberg passed 47/47. Both pluginval strictness 10 runs passed, including the separate private-desktop editor run. FactoryHost.txt and NoROM.txt record VST3 host behavior. Validation.txt includes automation, file loading, SysEx errors, Multi, Special, state restoration, sustain, allocation and the 20 buffer/rate combinations. JD990-roundtrip.csv records lossy conversions.
- Neutral A4 was 440.008 Hz across all four rates. Bend reached 493.885 and 392.002 Hz and returned to centre. CC1 span changed from 7.543 to 0.039 Hz after reset.
- All 64 WAVs passed the finite sample check. Maximum peak was -8.175 dBFS. Maximum absolute channel mean was 0.00002425. The 1,200 s offline run at 48 kHz / 256 reported zero full-scale samples, peak 0.600629, RMS 0.0294358, CPU 128.453 s, peak working set 78.66 MiB. CPU time is specific to this test.
- Unverified items include end-to-end clean install and uninstall, physical audio and MIDI, standalone operation, real-time dropout behavior, project round trips in FL Studio 25, Cubase, REAPER and Live, exhaustive panel and LED behavior, native Special dumps, and matched hardware recordings. No claim of firmware equivalence or production readiness.

## What the duration tests reveal

| Slot | First second above 4 kHz | Seconds 12 to 16 above 4 kHz | Reading |
|---|---:|---:|---|
| 37 Iceman | 24.85% | 5.47% | A short bright transient makes the phrase and hold very different. |
| 38 Ming Dynasty | 0.83% | ~0% | The played C4 decays to a strong fundamental. It remains darker than the separate reference. |
| 61 2-way Slide | 82.01% | 74.30% | Sustained energy stays high. Peak block RMS reaches 90% late, around 11.7 seconds. |

The raw source review covers the C4 zone of each of the 108 waves. At the nominal 44.1 kHz rate before playback transposition, Strat Sust, Wind Chime and Tabla have extremely different spectra. These are untransposed sample measurements. They cannot determine the output filter or correct hardware gain. No global high shelf or patch-specific normalization was applied. Neither the PCM nor the bank was edited.

Listen to LongNotes/11.wav and LongNotes/15.wav beside the short phrases, then compare the two software builds using Listen-ABX.html. The Wailing Guitar short-phrase change is small, with a difference signal at -73.62 dBFS. This revision does not resolve the guitar timbre or establish a 1:1 match. YouTube chapter start times were rechecked independently against both published lists, 64/64 each. Only the separate MP3 recordings were measured directly.

PCM-Zones.csv covers 669 regions. All 567 forward loops have zero net decoded DPCM delta for one loop. The 52 alternating regions and 50 one-shots are excluded from that criterion. No linear decode exceeded the signed 17-bit accumulator range. This checks arithmetic and addressing. It cannot rule out audible discontinuities, interpolation errors or playback-rate differences.

The final source tree compiled in a second clean directory including the updated JDCheck host. Independent.txt records 64/64 SHA-256 matches for the new VST3 renders. Rebuild.txt records compilation and discovery. The first host run attempted to start during linking and received a Windows file lock. QA was rerun after linking completed. Two early split-test failures were traced to the test harness buffer and file matching. The final test uses a fresh buffer and the slot prefix.
