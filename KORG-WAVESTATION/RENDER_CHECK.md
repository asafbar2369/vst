# Render check

Windows, run [53146320941](https://github.com/asafbar2369/vst/actions/runs/53146320941), on the plug-in the installer had installed. No KORG file was present: these are the demonstration
performances with computed waves.

Plug-in: `KORG WAVESTATION` 0.2.0, VST3, on Windows 10. Levels are RMS of the main outputs in dBFS.

## Default sound: a new instance, one chord, nothing else touched

Level -36.8 dB, peak -24.1 dB: ok

## The first 16 performances

| No. | Level, dB | Peak, dB | Differs in colour from the one before | |
|---:|---:|---:|---:|---|
| 0 | -37.7 | -24.7 | - | ok |
| 1 | -29.0 | -14.8 | 67 % | ok |
| 2 | -37.1 | -22.3 | 71 % | ok |
| 3 | -32.4 | -18.4 | 52 % | ok |
| 4 | -25.9 | -11.1 | 26 % | ok |
| 5 | -30.0 | -14.5 | 38 % | ok |
| 6 | -35.3 | -22.3 | 47 % | ok |
| 7 | -31.8 | -21.1 | 21 % | ok |
| 8 | -39.2 | -28.8 | 73 % | ok |
| 9 | -31.3 | -15.6 | 93 % | ok |
| 10 | -29.9 | -17.3 | 74 % | ok |
| 11 | -40.2 | -18.7 | 29 % | ok |
| 12 | -34.2 | -18.8 | 27 % | ok |
| 13 | -26.8 | -18.5 | 25 % | ok |
| 14 | -45.8 | -19.4 | 99 % | ok |
| 15 | -34.0 | -21.3 | 91 % | ok |

## Vector synthesis: performance 0, the joystick moved by the host while a chord is held

| Position | Level, dB | Differs in colour from the centre |
|---|---:|---:|
| centre | -32.9 | 0 % |
| left (A) | -34.4 | 18 % |
| top (B) | -31.5 | 30 % |
| right (C) | -30.4 | 45 % |
| bottom (D) | -32.6 | 50 % |

The joystick changes the sound: ok

## Wave sequencing: performances 1 and 2, one held note

Performance 1: the colour changes in 22 of 23 steps of 0.15 s, by up to 99 %: ok

Performance 2: the colour changes in 22 of 23 steps of 0.15 s, by up to 61 %: ok

## Sample rates and block sizes: performance 4, the same chord

| Rate | Block | Level, dB | |
|---:|---:|---:|---|
| 44100 | 32 | -26.25 | ok |
| 44100 | 64 | -26.25 | ok |
| 44100 | 128 | -26.25 | ok |
| 44100 | 441 | -26.25 | ok |
| 44100 | 512 | -26.25 | ok |
| 44100 | 1024 | -26.25 | ok |
| 44100 | 2048 | -26.25 | ok |
| 48000 | 32 | -26.25 | ok |
| 48000 | 64 | -26.25 | ok |
| 48000 | 128 | -26.25 | ok |
| 48000 | 441 | -26.25 | ok |
| 48000 | 512 | -26.25 | ok |
| 48000 | 1024 | -26.25 | ok |
| 48000 | 2048 | -26.25 | ok |
| 96000 | 32 | -26.25 | ok |
| 96000 | 64 | -26.25 | ok |
| 96000 | 128 | -26.25 | ok |
| 96000 | 441 | -26.25 | ok |
| 96000 | 512 | -26.25 | ok |
| 96000 | 1024 | -26.25 | ok |
| 96000 | 2048 | -26.25 | ok |

## Polyphony: performance 4, more and more notes held

| Notes | Level, dB | Part of real time used |
|---:|---:|---:|
| 1 | -32.7 | 1.4 % |
| 4 | -25.6 | 2.5 % |
| 8 | -23.3 | 3.4 % |
| 16 | -23.3 | 3.2 % |
| 32 | -24.4 | 3.2 % |
| 48 | -25.8 | 3.2 % |

More notes are louder, nothing overflows: ok

## Switching while notes are held, and after

24 switches in 8.4 s without a pause, quietest stretch -53.0 dB: ok

## Save and open again

Another instance with the saved state (896 bytes): its chord at -36.8 dB, the difference between the two instances at -73.8 dB: ok (one instance playing the chord four times: up to -71.3 dB). Its state saved again is identical: ok

## Strict mode: missing waves stay silent

The default sound in strict mode: silent, no wave ROM installed: ok

46 checks, 0 failed
