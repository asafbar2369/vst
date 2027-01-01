# Comparison with a real WAVESTATION

**Status: not tested. No recording of an instrument is available.** No statement about similarity in sound can be made. What could be compared is the
control arithmetic with the SR's own operating system (QA_REPORT.md). `ws_ab` can evaluate recordings of its test suite (AB_TESTING.md).

## Recordings that would settle most open questions

SR, outputs 1/2, no other processing, 48 kHz / 24 bit or better, effects off unless stated. One file each, named by its number.

| No. | Record | Answers |
|---:|---|---|
| 1 | Any looped wave, C4, C5 and C6, 5 s each | internal rate, interpolation |
| 2 | Noise wave, cutoff 0, 10, 20 … 99 | cutoff table, slope |
| 3 | The same with exciter 0, 25, 50, 75, 99 | exciter |
| 4 | Sine or organ wave, attack times 0, 25, 50, 75, 99, then the same for release | envelope times and curve |
| 5 | LFO 1 on pitch, square, rates 0, 25, 50, 75, 99 | LFO frequencies |
| 6 | Wave sequence of 8 steps of 24 units, crossfade 0 and 12 | duration unit, crossfade law |
| 7 | Four different waves A to D, joystick at the centre and at each corner, centre again | mix law |
| 8 | One short click through each effect program | reverb and delay structure |
| 9 | Hold 32 notes, then play more | voice stealing |
| 10 | Ten factory performances, with the bank's `.syx` | overall result |

Results go into `SOURCE/core/Calibration.h`; this file then gets the differences in level, spectrum and time.
