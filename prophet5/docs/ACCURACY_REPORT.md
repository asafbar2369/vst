# Technical accuracy and test report

Every figure below was produced by the programs in `tests/`. **No Prophet-5 was measured for this work.** The comparison is
with the original firmware, the schematics, the factory's service limits, circuit theory, ngspice and MAME. It supports "built like a
Rev 3.0 and within its service limits". It does not support "identical to" any particular instrument, nor any ranking
against commercial products.

## 1. Factory service limits

The strongest independent evidence: the manual's own "normal indications" (TM1000D.2, section 4), run on the emulation.

| Procedure | Factory limit | Measured |
|---|---|---|
| 4-20 filter tuning | A3 = 440 Hz, A4 = 880 Hz at FILT CV 2.000 V | 439.6, 878.7 Hz (offset set by this procedure; the octave is a result) |
| 4-4.2 OSC FREQ at 4 | two octaves above 0 | 1.999 |
| 4-4.7 pitch wheel | at least a fifth | +7.07 / -7.07 semitones |
| 4-4.12 GLIDE 10 | at least 5 s for five octaves | 35.3 s |
| 4-5, 4-6 envelope knobs at 6 | about 1 s | attack 0.57 s, decay 1.19 s, release 1.20 s (to 5 %) |
| 4-6.9 RELEASE 10 | more than 20 s | 3.1 of 5 V left after 20 s |
| 4-2 OSC B LO FREQ | 0.1 to 40 Hz | 0.08 to 41.3 Hz |
| 4-5.8 filters start oscillating | RESONANCE 7 to 9-1/2, voices within 1-1/2 | 7.2 to 7.6 in three units, within 0.4 |
| start-up | program 1-1 after ten seconds | 7.6 s of machine time |

## 2. Firmware

| Test | Result |
|---|---|
| ROM files | CRC32 and SHA-1 of all four match |
| Boot, Auto-Tune, main loop | reached; real-time and fast start give the same tuning table within 6 DAC steps |
| Keyboard | all 61 keys; slowest of 40 presses 20.1 ms |
| Voices | assigned 1-2-3-4-5; sixth key takes the oldest; a repeated key returns to its voice |
| UNISON, GLIDE | five voices on the lowest key; correct |
| Programs | 40 of 40 recall 21 control voltages, show their number and sound |
| RECORD, write protection | correct |
| Cassette | 49.1 s written, verified, loaded back: 0 of 960 bytes differ |

## 3. Tuning

| Test | Result |
|---|---|
| A-440 reference | 439.984 Hz: 2.5 MHz divided by 5682, as the hardware |
| 61 keys x 10 oscillators, three units | worst 4.5 cents, rms 1.0 to 1.4 cents |
| 1 V per octave | scale error at most 0.32 cent per octave |
| Five voices at A = 440 Hz | 439.76 to 440.24 Hz (within 0.93 cent) |
| MASTER TUNE | -274 to +332 cents |
| TUNE button | an oscillator 51 cents off returns to -0.17 cents in 7.1 s |

The few cents left are the resolution of the firmware's own tuning, and are kept.

## 4. Circuits

| Test | Result |
|---|---|
| Oscillator law | exact over ten octaves; saw, triangle and pulse harmonics within 0.01 dB |
| Aliasing, saws up to 8.4 kHz | strongest alias below 20 kHz -110 dB |
| Sync | -115 dB off the pattern |
| Filter | 17.81 mV per octave; within 0.49 dB of four ideal poles |
| Self-oscillation | starts at 36.5 uA; sine, 7 to 18 cents below the pole frequency |
| Envelope times | within 0.07 % of theory |
| Filter against ngspice, same network | -47.8, -52.7 and -56.4 dB difference; self-oscillating amplitude within 0.6 % |
| Whole instrument, 7.9 kHz saw | strongest non-harmonic component -74 dB |
| Noise floor | -103.9 dBFS rms |
| Filter keyboard tracking | worst octave 28 cents; the manual says filters are never as exact as the oscillators |

## 5. Against MAME, same ROM files, 32 programs

Level agrees within about 1 dB on most programs, after a constant 1.6 dB for the output coupling network that MAME leaves
out. Large differences (4-4: 14 dB, 2-3: 9 dB, 4-1: 7 dB, 4-3: 6 dB) are on programs with RESONANCE above 5, where MAME's filter
already oscillates. The service manual supports this project's behaviour there. Programs with noise or free-running
modulation differ from one run to the next and are not compared in detail. MAME is another model, not the hardware.

## 6. Plugin and Windows

| Test | Where | Result |
|---|---|---|
| Build, VST3 and EXE | Windows Server, GitHub Actions | succeeded |
| `dsp_tests`, 48 checks | Windows; Linux | all pass |
| `firmware_tests`, 83 checks, with the ROM files | Linux; the Windows programs under Wine 9 | all pass |
| `plugin_tests`, 19 checks, with the ROM files | Linux; the Windows programs under Wine 9 | all pass |
| pluginval 1.0.4, strictness 10 | Windows, without ROM files | success, 25 of 25 groups |
| pluginval 1.0.4, strictness 10, firmware running | Linux, 3 seeds, 3 times each | success, 25 of 25 groups |
| pluginval 1.0.4, strictness 10, firmware running | Windows VST3 under Wine | 21 groups succeed. The window groups time out under Wine, with and without ROM files |
| Installer: files in place, `ROMs` folder copied, application starts | Windows, with a stand-in for the ROM files | succeeded |
| AddressSanitizer and UBSan, five firmware groups | Linux | no reports |
| Sample rates 44.1, 48, 96, 192 kHz | Linux | pitch within 0.1 cent, level equal |
| CPU, five voices at 48 kHz | 2.1 GHz Xeon, Linux | 15 to 29 % of one core; Windows build under Wine 18 to 31 % |
| Latency | | 0.38 ms at 48 kHz, reported to the host |
| State | both | program, knobs, tuning table and program memory restored; output independent of block size to the bit |

Wine is not Windows. The GitHub machines are real Windows but never had the ROM files, so on real Windows the sounding
instrument has not been run by the developer.

## 7. Not done

- **FL Studio 25**: not tested. `FL_STUDIO_TEST.md` is the list to go through.
- **Comparison with a real Prophet-5 or recordings of one**: none was available.
- **Comparison with commercial emulations**: no licensed copies were available.
- ASIO with a real interface, and hours of continuous running.

## 8. Known uncertainties

| Point | State |
|---|---|
| Resonance above the point of oscillation | the starting point is confirmed; amplitude (3.6 V peak) rests on data-sheet values |
| Envelope attack at 6 | 0.57 s against "about 1 s": the shape follows the data sheet, the manual is vague |
| Glide at 10 | 35 s; the manual gives only a minimum |
| Mod wheel's largest depth (267 cents p-p on oscillator A) | the wheel's mechanical travel is not documented; MAME's estimate is used |
| Pitch wheel range | set to the owner's manual's fifth |
| Drift, and what the trimmers leave | estimates |
| MM5837 clock, hold droop, op-amp slew and offset, crosstalk, mains hum | typical value, or left out |
| Sync reset time | treated as instantaneous |
| Sequencer, CV and cassette jacks | not connected in the plugin (cassette is tested in the engine) |
| The firmware's scale mode | not tested |
| nvram.bin | a dump marked bad in MAME; not proved to be the factory set |
