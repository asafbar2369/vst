# Technical accuracy and test report

Every figure below was produced by the programs in `tests/`. **No Prophet-5 was measured directly.** The comparison is
with the original firmware, the schematics, the factory's service limits, circuit theory, ngspice, MAME and MP3 recordings of one real
instrument (`HARDWARE_COMPARISON.md`). It supports "built like a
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
| A = 440 Hz on all five voices, oscillators A and B, three units, measured in the audio | 30 of 30 within 1.33 cents: 439.70 to 440.34 Hz |
| A-440 reference | 439.984 Hz: 2.5 MHz divided by 5682, as the hardware |
| 61 keys x 10 oscillators, three units | worst 4.5 cents, rms 1.0 to 1.4 cents |
| 1 V per octave | scale error at most 0.32 cent per octave |
| Five voices at A = 440 Hz | 439.76 to 440.24 Hz (within 0.93 cent) |
| Every preset with a pitch, 143 of 153, in corrected pitch, 61 keys each | at most 3.8 cents beside the note and the preset's own FINE detuning |
| MASTER TUNE | -274 to +332 cents |
| TUNE button | an oscillator 51 cents off returns to -0.17 cents in 7.1 s |

The few cents left are the resolution of the firmware's own tuning, and are kept.

## 4. Circuits

| Test | Result |
|---|---|
| Oscillator law | exact over ten octaves; saw, triangle and pulse harmonics within 0.01 dB |
| Aliasing, saws up to 8.4 kHz | strongest alias below 20 kHz -110 dB |
| Sync, with the 2.6 us hold | -117 dB off the pattern |
| Filter | 17.81 mV per octave; within 0.49 dB of four ideal poles |
| Self-oscillation | starts at 36.5 uA; a sine, 7 to 15 cents below the pole frequency, as ngspice has it (within 8.4 cents and 0.1 dB from 65 Hz to 10 kHz) |
| Envelope times | within 0.07 % of theory |
| Filter against ngspice, same network, 31 cases (1.3.1) | all within their limits: waveforms differ by -40 to -63 dB, level by at most 0.05 dB, from 20 Hz to 16 kHz, overloaded and swept; audio-rate modulation of the oscillating filter 0.1 to 2.9 dB rms in thirds of an octave. The arithmetic of 1.3.0 fails 5 of them |
| Whole instrument, 7.9 kHz saw | strongest non-harmonic component -74 dB |
| Noise floor | -103.9 dBFS rms (0 dBFS is 10 V) |
| Filter temperature drift | 21 cents per kelvin at 250 Hz; the oscillators 0.4. The manual: "There is also no temperature compensation" |
| Filters side by side against the single filter | equal within 5.2e-11 V in every step; optimised against plain engine on 40 programs: -239 dB (`PERFORMANCE.md`) |
| Filter keyboard tracking | worst octave 29 cents; the manual says filters are never as exact as the oscillators |

### Output level

The gain from the voices to the jack is the circuit's, resistor by resistor, and the last step is a division by 10: **0 dBFS is 10 V** at the AUDIO OUT jack. That is the only figure that isn't the instrument's,
because a digital file has no volts. Two things set it:

- The loudest the instrument can do is 9.5 V (VOLUME 10, every source full, five voices), so nothing can ever reach full scale, and no limiter is needed.
- 10 V peak is a sine of +19.2 dBu. Converters in studios are aligned to +18 dBu (EBU R68) up to +24 dBu (SMPTE RP 155): a Prophet recorded straight into one would read about the same.

**Against 1.1.0** everything is 12 dB quieter. All of it is one corrected error: each diode of a CA3280 carries the whole bias current, which halves the gain of both amplifiers between a voice and the jack.

| Amplifier | Parts | Gain in 1.1.0 | since 1.2.0 | |
|---|---|---|---|---|
| Voice VCA U477, mA per V at 1 mA | 68 K, 20 K, 20 K | 0.0968 | 0.0484 | -6.02 dB |
| Master VCA U477, the same | 68 K, 15 K, 15 K | 0.1291 | 0.0645 | -6.02 dB |
| Both | | | | **-12.04 dB** |

The engines of 1.1.0 and 1.3.1, rendered: programs without an envelope on filter or pitch are 12.2 to 12.3 dB apart. The last 0.2 dB are the voice volume trimmers, which
1.2.0 sets by the service procedure 4-22: louder voices down to the softest. Those with one differ by 7 to 20 dB, because the filter also opens half as far.
0 dBFS was 10 V in both. (Earlier documents said 7.2 dB: measured against a scale of 17.5 V that was in use for a day.) So 1.1.0 was too loud, and there is nothing to make up for. The evidence for the corrected gain is in
`HARDWARE_COMPARISON.md`. No manual gives the level at the jack, so the absolute voltage could not be checked on an instrument.

| Setting | Highest peak |
|---|---|
| VOLUME 8, five keys, each of the 40 programs | -14.7 dBFS (5-3), 1.8 V |
| VOLUME 10, all sources full, 44.1, 48 and 96 kHz | -2.8, -3.4 and -2.3 dBFS; no sample at full scale |

## 5. Against other references

**A real Prophet-5** (Rev 3.2/3.3, factory programs, MP3): found one error, now corrected, and one open question. Harmonic error on isolated
notes: 1-5 9.8 before, 1.2 dB after; 3-1 10.1 and 0.8 dB; 2-5 14.0 and 2.8 dB. All programs, method and limits: `HARDWARE_COMPARISON.md`.

**MAME**: an earlier comparison on 32 programs agreed within about 1 dB on most. MAME shares the error that was corrected, so the
engine now differs from it on every program with a filter envelope. Above RESONANCE 5 it already differed, because MAME's filter
oscillates too early there; the service manual supports this project. MAME is another model, not the hardware.

## 6. Plugin and Windows (version 1.3.0)

"Firmware" says whether the original ROM files were running during the test. **Wine** runs the same Windows programs on
Linux. It is not Windows. The logs of every row are in `test-logs`.

| Test | Where | Firmware | Result |
|---|---|---|---|
| Build of VST3, EXE and setup program | Windows Server 2025 (GitHub) | - | succeeded |
| `dsp_tests`, 51 checks | Windows Server 2025; Wine; Linux | not needed | pass |
| `firmware_tests`, 24 groups: boot, Auto-Tune, tuning, A = 440 Hz, output level, voices, UNISON, GLIDE, programs, modulation, envelopes, cassette, every preset on 61 keys | Windows programs under Wine; Linux | yes | pass |
| `plugin_tests`, 19 checks: MIDI, wheels, MIDI learn, every knob and switch, state, threads | Windows program under Wine; Linux | yes | pass |
| `presets`: 141 of 141 recalled, sounding, below full scale, all gates closing | Windows program under Wine; Linux | yes | pass, 3 checks |
| `library`, `import`, `concurrent`: search, sorting, files, several programs saving at once, 36 programs ended while they save | Windows Server 2025; Wine; Linux | not needed | pass, 14, 4 and 12 checks |
| `saving`, `slots`: saving, INIT, tuning modes, the user's own programs | Windows program under Wine; Linux | yes | pass, 21 and 5 checks |
| `gui`, `window`, `keys`: panel, lettering, toolbars, menus, browser, arrow keys | Linux | yes | pass, 8, 20 and 13 checks |
| `gui` and `keys`, the checks that need no firmware | Windows Server 2025 | no | pass, 7 and 9 checks |
| `cost`: no allocation on the audio thread; load of the window | Linux | yes | pass |
| `soak`: random playing with everything moving | Linux, 10 minutes; Windows program under Wine, 5 minutes | yes | pass: every sample finite, peak -3.3 dBFS, silent after the last key-up; 5 of 112,500 blocks late on the shared Linux machine, with other tests running beside it |
| `vst3_host`, 14 checks: the finished VST3 loaded as a host does, four sample rates, presets, program change, projects | installed Windows VST3 under Wine; Linux | yes, embedded | pass |
| Window opened, closed and resized in a host, 40 times and 200 sizes | Windows Server 2025 (no firmware); Linux (firmware) | both | pass |
| **40 projects saved by 1.2.0**: parameter table, program, knob values, automation, program changes; audio in original tuning | Windows 1.2.0 and 1.3.0 under Wine; Linux | yes | 40 of 40 open with the same program and values; 70 of 70 passages identical bit for bit |
| The same projects in corrected pitch | Windows program under Wine; Linux | yes | 40 of 40 in tune, otherwise the saved sound |
| Engine of 1.2.0 and 1.3.0 in original tuning, 40 programs | Linux | yes | 40 of 40 identical bit for bit |
| pluginval 1.0.4, strictness 10, 25 groups | Windows Server 2025 | no | success |
| the same | Linux, 3 seeds | yes, embedded | success |
| the same without the window groups, 21 groups | installed Windows VST3 under Wine | yes, embedded | success |
| Setup program of the private build, alone in an empty folder: over an installed 1.2.0, and on a clean system | Wine | yes, embedded | pass: installed files identical to the staged ones, a user's programs and settings untouched, no ROM folder needed; they stay after uninstalling |
| Setup program, application start and close, uninstaller, a user's own files untouched by the whole self-test | Windows Server 2025 | no | pass |
| Application driven with real key presses, closed and reopened; settings of 1.2.0 taken over | Linux build | yes, embedded | presets select and load; the key G sounds at 196.08 Hz (196.00); preset is back |
| Latency | all | | reported: 18 samples (0.38 ms) at 48 kHz. A key then waits up to 20 ms for the firmware's scan, as on the hardware |
| Processor load | Linux | yes | `PERFORMANCE.md` |

## 7. Not done, and why

- **The firmware running on real Windows.** The only real Windows available is GitHub's, and the ROM files must not go there.
  Everything that needs no firmware was run there; everything that does was run with the Windows programs under Wine.
  `selftest/RUN_TESTS.cmd` closes this gap on any Windows PC in about 15 minutes.
- **The window on Windows with the firmware running**, and pluginval's window groups with it. Wine doesn't show JUCE's Direct2D window, and the
  programs that open it hang there. The window was seen on Windows Server 2025 without the firmware and on Linux with it.
- **FL Studio 25**, its processor load included. `FL_STUDIO_TEST.md` is the list to go through.
- **A real Prophet-5 in hand** (only MP3 recordings of one) **and commercial emulations** (no licensed installation here).
- ASIO with a real interface.

The panel's layout was measured from figure 4-1 of the service manual, case and keyboard from the cover photograph, colours from the
project owner's photograph. Two concept renders guided the finish; where they differ from the manual (doubled or missing program
numbers, some labels and scales) the manual was followed. The walnut is calculated, not photographed.

## 8. Known uncertainties

| Point | State |
|---|---|
| Resonance above the point of oscillation | the starting point is confirmed; amplitude (3.6 V peak) rests on data-sheet values |
| Envelope attack at 6 | 0.57 s against "about 1 s": the shape follows the data sheet, the manual is vague |
| Glide at 10 | 35 s; the manual gives only a minimum |
| Mod wheel's largest depth (267 cents p-p on oscillator A) | the wheel's mechanical travel is not documented; MAME's estimate is used |
| Pitch wheel range | set to the owner's manual's fifth |
| Drift, and what the trimmers leave | estimates |
| MM5837 clock, op-amp slew and offset, crosstalk, mains hum | typical value, or left out |
| Sync hold time | 2.6 us from the parts' values; ngspice, whose transistor is a generic one, gives 3.3 us |
| Filter drift | the law is the chip's; the temperature the board wanders through is an estimate |
| Hold droop | left out: the manual's limit of 1/2 mV in 7 ms allows at most 0.6 cent |
| Sequencer, CV and cassette jacks | not connected in the plugin (cassette is tested in the engine) |
| The firmware's scale mode | not tested |
| RELEASE 10 | rings for well over 20 s, which the service manual asks for. Presets that use it (4-7, 5-1, 5-5 and others) go on sounding after key-up; RELEASE off stops them |
| nvram.bin | typed in from the Owner's Manual's patch diagrams for MAME, not read from an instrument. The same programs as the factory's, knobs to about a third of a mark, and the pitches of twelve programs beside what the manual prints (`PRESETS.md`) |
| Poly-Mod from oscillator B | one recording (5-6) fits about a third of the depth; no cause found in schematic or data sheet, so unchanged |
