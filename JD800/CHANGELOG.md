# 0.5.9 from 0.5.8

- Headphone path added to the jack board model (JackBoard.h): R27 and R16 into IC1a (R15 with C7), then C52, R9 and R10 into the headphones. Its response depends on the headphone impedance: -3 dB at 120.6 Hz into 32 ohm, 22.7 Hz into 600 ohm, with a 10.3 kHz pole. The C++ model agrees with Tools/spice/phones.cir within 0.023 dB; the real-time filter agrees with the equations within 0.01 dB at 44.1 kHz. JDCheck analog now asserts both. The plug-in has no headphone output, so this path is not routed and the sound is unchanged.
- Power supply documented from the power-supply board diagram (Service Notes p.29): AN78M15F and AN79M15F regulators after 1000 uF reservoirs on a centre-tapped winding, a separate 5 V supply, and analog and digital grounds that join chassis at one point. Docs/Analog section 11.1 estimates the ripple at 0.42 V or more at the reservoirs. It shows that hum stays below the analog noise floor if the regulators reject more than 33 dB. Their datasheets were not obtained, so this is not verified.
- The LC filter module 4502-069 is also used in the Roland DJ-70 (same Roland part 12449369) with the same 3.3 kohm source and termination. That corroborates the termination, but neither service manual gives the module's internal values. Sumida's PFB-2 datasheet and the Sweetwater specification page could not be read (bot challenge), so the module stays unmodelled and no new hardware figures were found.
- Name, panel and editor files are unchanged.

# 0.5.8 from 0.5.7

- Analog output stage rebuilt from the JD-800 jack board itself. Before, it used Gearmulator's JD-990 model. The source is the JD-800 Service Notes (Apr. 1991): circuit diagram p.25, parts list p.14-15, block diagram p.16, clocks p.18. Docs/Analog/JD-800-jack-board.md documents every stage, equation and source, and marks each value as schematic, datasheet, calculated, simulated, assumed or unknown.
- Path: PCM61 DAC, IC12a I/V converter, 74HC4051 sample-and-hold into 3900 pF, follower, LC module, equaliser (+6 dB shelf at 40.8/81.6 Hz, HF shelf 13.5/33.9 kHz), summing and output amplifiers, then the output network. The DAC runs at 28.224 MHz / 640 = 44.1 kHz with no oversampling.
- The DAC-to-jack response is +5.3 dB at 20 Hz, -0.13 dB at 10 kHz and -2.5 dB at 20 kHz, relative to 1 kHz. Direct out has its own model and is 2.6 dB brighter at 20 kHz than Mix, because it skips two stages.
- ngspice netlists (Tools/spice) agree with the closed form within 0.023 dB and 0.96 degrees. The C++ filter agrees with the closed form within 0.038 dB and 0.26 degrees, 5 Hz-20 kHz. JDCheck analog asserts both.
- Not modelled, because the values are not published: the LC filter modules, the EMI filters and the demultiplexer timing. The acquisition window is a parameter; the default is a quarter frame. No hardware measurement or recording was available, so nothing was validated against a real unit.
- Latency while the stage is on: 12 samples at 44.1/48 kHz, 8 at 88.2-200 kHz. The stage stays off by default. With it off, all 64 factory auditions and the demo phrase are byte-identical to 0.5.7. QA/Analog.csv has the new band changes: +3.1 dB at 20-60 Hz, -0.55 dB at 10-20 kHz.
- Gearmulator's analog_path.h and firMagnitudeFit.h were removed. Name, panel and editor files are unchanged.

# 0.5.7 from 0.5.6

- Effect parameter values decoded from the IC31 program ROM, the H8/500 code that drives the effects processor. The processor runs at 44.1 kHz. Each formula below reproduces every entry of its firmware table exactly. The tables are read at the addresses noted in Effects.h; no firmware data is copied into the source.
- Phaser: eight first-order allpass stages, not four. The Manual frequency is the first notch: 0x350F0 holds the stage coefficient for that notch, with no error over all 100 values. Before, the notch sat about 2.4 times lower than the panel value. Resonance is 0.9 x (2^(v/100) - 1) (0x351B8), was 0.008 x v.
- Phaser and chorus depth follow 2^(v/100) - 1 (0x35026). The modulation range at 100 is unchanged. Mid settings now modulate less, for example 0.41 instead of 0.5 of the range at 50.
- Reverb HF Damp: the loop low-pass has its exact -3 dB point at 500 Hz to 16 kHz, or none at Bypass (0x3550C). juce::Reverb could not go below about 7 kHz, so the reverb now uses the same comb and allpass layout with that damping. Reverb time, room types and early reflections are unchanged.
- Confirmed unchanged against the firmware: delay taps (0x35282) and chorus delay (0x35444) in samples at 44.1 kHz, pre-delay 0-100 ms (0x35550), chorus and phaser rate (v + 1) x 0.1 Hz (0x34F5E), delay feedback steps of 2 percent (0x3537E), and the linear effect levels (0x34E94).
- With the user's archive, 63 of 64 factory auditions change, mostly by the depth curve. Name, panel and editor files are unchanged. QA/Effects.csv reports the new chorus sweep.

# 0.5.6 from 0.5.5

- Only the 64 factory patches. They are read from the IC31 program ROM in jd800.zip, which stores them as 382-byte records without the two unused SysEx bytes. The result is accepted only if it hashes to ddb9602d..., the verified factory bank in QA/Split-validation.txt. With the user's archive, all 64 factory auditions and the demo phrase are byte-identical to 0.5.5 with that bank imported as Internal.syx.
- The independent library (Blue Hour and 63 more) is no longer in the instrument. Without the archive every slot starts as INIT. Docs/Original.syx stays as a fixed test bank: JD800_CHECK_BANK=Docs/Original.syx makes JDCheck and PanelCheck write it into each instance's state. With it the 64 no-ROM auditions and the demo remain byte-identical to 0.5.3.
- Projects keep their saved bank. A slot that still holds an unchanged preset of the retired library recalls as the factory patch of that slot. Edited slots are kept.
- Import: a first jd800.zip import loads the 64 factory patches and selects A-11. Importing again over an edited bank keeps the edits. Picking any one extracted ROM file (IC25, IC26, IC1, or IC31 as .bin or .rom) uses every verified image in its folder and keeps them as one archive. Before, a single chip file was refused for lack of a zone map. A rejected file is never kept.
- An Internal.syx beside the archive still replaces the factory bank. Name, panel and editor files are unchanged.

# 0.5.5 from 0.5.4

- Importing a verified jd800.zip from Presets now keeps a copy at %APPDATA%/Independent Instruments/JD-800/jd800.zip. Every later instance, project and version starts with it, so the archive is imported once. An Internal.syx beside the kept copy loads the factory bank at startup. Archives inside the bundle or beside the EXE still take precedence. Startup only reads. A rejected file is never kept. JD800_IGNORE_USER_PCM=1 ignores the kept copy for checks without the ROM.
- PanelCheck and BankAudit find the JUCE modules wherever the build takes JUCE from. They import QA archives without keeping a copy.
- Without a kept archive the 64 no-ROM auditions and the demo phrase remain byte-identical to 0.5.3. With the user's archive kept, the VST3 started with the three ROM images and tuned INIT to 440.008 Hz, as the 0.5.3 Windows factory check did. Name, panel and editor files are unchanged.

# 0.5.4 from 0.5.3

- Added Gearmulator's JD-990 analog output stage (PCM61P sample-and-hold, reconstruction filter and low shelf) to the Mix and Direct outputs. Source files copied unchanged from Gearmulator ad02e30 under GPLv3. Off by default. Enable it with the new Analog output host parameter. Latency is reported to the host while it is on (6 samples at 44.1 and 48 kHz, 10 at 96 kHz). Switching fades over 5 ms.
- Modeled response at 48 kHz: +5.4 dB at 20 Hz, +1.7 dB at 100 Hz, +0.5 dB at 200 Hz, within 0.1 dB from 1 to 18 kHz, -0.6 dB at 20 kHz. Across the 64 independent auditions: +3.9 dB at 20-60 Hz, +1.2 dB at 60-200 Hz, +0.2 dB at 200 Hz-2 kHz, no change from 2 to 20 kHz, -1.5 dB above 20 kHz. Peak rose from 0.326 to 0.388. The component values come from the JD-990 board and are not verified for the JD-800.
- Projects from 0.5.3 and earlier recall with the stage off. Its switch is stored after the existing state, so the Multi and Special settings read as before. Name, panel, controls and editor files are unchanged. The QA/GUI.txt hashes still match.
- The build uses Source/vendor/JUCE when present, otherwise JD800_JUCE_DIR, otherwise the public JUCE 9.0.5 tag. Builds on Linux as well. Added JDCheck analog mode and Tools/analog_response.py. The repository workflow builds Windows x64 VST3, Standalone and Setup and runs the no-ROM checks and pluginval.
- With the stage off, all 64 no-ROM auditions and the demo phrase are byte-identical to 0.5.3 (Linux GCC build). Factory-bank, hardware and DAW checks were not repeated. Docs/Manual.pdf still describes 0.5.3.

# 0.5.3 from 0.5.2

- Restored per-strike pitch variation below one cent, modeled directional TVA bias with a finite crossfade, and limited the aftertouch response. Intermediate slopes remain estimates.
- Added 64 extended hold tests, seven long-note recordings, a verified split utility and more blind comparisons. No edits to the photographic panel, controls or Roland source data.
- Updated manual, reference window measurements and x64 binaries. Known gaps remain in high-frequency balance, stereo response and hardware validation.

# 0.5.2 from 0.5.1

- Moved EQ ahead of Group A. Changed FAT DIST to a four-step nonlinear stage with low and presence shaping. Reworked Group B dry balance, mono sends, serial returns and stereo chorus.
- Revised the four velocity curves, time sensitivity, long envelopes, LPF response, triangle phase, LFO fade and offset handling. Retained existing GUI files and patch data.
- Added response and impulse tests. Repeated factory, Multi, Special, WAV, SysEx, tuning, validation, clean build, independent render and offline stress checks.
- Regenerated all 64 auditions. See QA/Comparison.csv for before/after measurements and QA/Results.md for regressions and remaining limitations. Both blind-test builds are plug-in renders.

# 0.5.1 from the existing 0.5.0 project

- Built separate x64 VST3 and standalone targets with the requested product filenames and static MSVC runtime. Preserved the panel artwork and existing plug-in identifiers.
- Separated the independent playable bank from private startup resources. Restore slot uses the startup bank. Added optional recognition of a matching Internal.syx beside jd800.zip.
- Added 24-bit WAV export through an offline instance, an atomic output file and a fixed eight-second C4 phrase. Retested mono sample assignment, project recall and conversion.
- Corrected Hold on Special note-off and All Notes Off. The mapped patch now determines the sounding Tone's pedal behavior. Added group, one-shot, pan, expression and pressure tests.
- Added a 5 Hz DC blocker and stereo-linked soft peak protection on Mix and Direct after measuring bias and full-scale events. The peak stage is linear through 0.85. The change is an engineering safeguard, not a claim about the original output circuit.
- Added 24-bit full-bank renders, two-version listening comparisons, MIDI, four-rate QA, an extended host workload, a hardware reference comparison and English documentation.
- Earlier provisional results are superseded by the current QA logs. Before-headroom-fix and Before-DC-filter are retained as regression evidence.
