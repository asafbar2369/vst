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

## 6. Plugin and Windows (version 1.1.0)

"Firmware" says whether the original ROM files were running during the test. Wine runs the same Windows programs on
Linux. It is not Windows.

| Test | Where | Firmware | Result |
|---|---|---|---|
| Build of VST3, EXE and setup program | Windows Server 2025 (GitHub) | - | succeeded |
| `dsp_tests`, 48 checks | Windows Server 2025; Wine; Linux | not needed | pass |
| `firmware_tests`, 83 checks: boot, Auto-Tune, tuning, voices, UNISON, GLIDE, programs, modulation, envelopes, cassette | Windows programs under Wine; Linux | yes | pass |
| `plugin_tests`, 19 checks: MIDI, wheels, MIDI learn, every knob and switch, state, threads | Windows program under Wine; Linux | yes | pass |
| `plugin_tests presets`: 40 of 40 programs recalled, sounding, all gates closing | Windows program under Wine; Linux | yes | pass |
| `plugin_tests soak`: random playing with everything moving | Linux, 20 minutes; Windows program under Wine, 5 minutes | yes | pass: every sample finite, silent after the last key-up. 3 of 225000 blocks late on a shared test machine |
| `plugin_tests keys`: preset navigation, 12 checks | Linux | yes | pass |
| the same, 9 checks that need no firmware | Windows Server 2025 | no | pass |
| `vst3_host`, 14 checks: the finished VST3 loaded as a host does, four sample rates, presets, program change, projects | installed Windows VST3 under Wine; Linux | yes, embedded | pass |
| pluginval 1.0.4, strictness 10, 25 groups | Windows Server 2025 | no | success |
| the same | Linux, 3 seeds | yes | success |
| the same without the window groups, 21 groups | installed Windows VST3 under Wine | yes, embedded | success |
| Setup program of the private build, alone in an empty folder | Wine, clean system | yes, embedded | VST3 and EXE installed, identical to the staged files, no ROM folder needed |
| Setup program, application start and close, uninstaller | Windows Server 2025 | no | pass |
| Application driven with real key presses and a mouse-played note, sound recorded | Linux build | yes, embedded | presets select and load; the note is a G5 at 784.0 Hz; preset is back after closing and reopening |
| Latency | all | | reported: 18 samples (0.38 ms) at 48 kHz. A key then waits up to 20 ms for the firmware's scan, as on the hardware |
| CPU, five voices at 48 kHz | 2.1 GHz Xeon | yes | 15 to 31 % of one core |

### Correction to version 1.0.0

Its manual said that MIDI program change selects programs. In the VST3 it did not, because the plugin offered the host no preset
list. Version 1.1.0 does, and `vst3_host` tests it.

Full chords with VOLUME at 8 can pass 0 dBFS slightly (peak +1.4 dBFS in the endurance run). Inside a DAW that is harmless; in the
application or a 16/24-bit file it clips. Turn VOLUME or the channel down.

## 7. Not done, and why

- **The firmware running on real Windows.** The only real Windows available is GitHub's. Giving it the ROM files needs a
  repository secret, which the development environment is not permitted to set. Everything that needs no firmware was
  run there; everything that does was run with the Windows programs under Wine. `selftest/RUN_TESTS.cmd` closes this gap
  on any Windows PC in about ten minutes.
- **The window on Windows with the firmware running**, and pluginval's window groups with it. Wine doesn't show JUCE's Direct2D window, and the
  programs that open it hang there. The window was seen on Windows Server 2025 without the firmware and on Linux with it.
- **FL Studio 25.** `FL_STUDIO_TEST.md` is the list to go through.
- **A real Prophet-5 or recordings of one, and commercial emulations**: none was available.
- ASIO with a real interface.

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
| RELEASE 10 | rings for well over 20 s, which the service manual asks for. Presets that use it (4-7, 5-1, 5-5 and others) go on sounding after key-up; RELEASE off stops them |
| nvram.bin | a dump marked bad in MAME; not proved to be the factory set |
