# Known limitations, version 1.4.0

## Needs something that was not there

- **ROMs are not included** and can't be downloaded from Kurzweil. Without them the plugin loads and stays silent.
- **Everything that runs on ROMs was not run for 1.4.0**: both operating systems, the factory programs, the sequencer, disks and
  the effects' presets. K2000 Reborn 1.3.0, on which this is based, was developed with ROMs, but the changes since were not tried
  with any.
- **No comparison with a real K2000.** See HARDWARE_ACCURACY_REPORT.md.
- **OS v3.87J does not run.** It is for the K2000's other engine board (Janis), with another sample chip. No description of that chip
  was found, and no v3.87J image was available to study. The ROM is recognized and named, and that is all. OS v3.87C is the
  same version number for the board that is emulated.
- **Not tried in FL Studio itself.** The VST3 is checked on Windows by loading it in a JUCE host and with pluginval.

## Differs from a K2000

- MIX always has all outputs in it. On a K2000, a cable in a separate output takes that signal out of MIX.
- The analog stage is not modelled: no filter droop or lift, noise, distortion or clipping of the output amplifiers.
- 18-bit output converters are a setting and off at first. Where their full scale lies is inferred.
- Outputs C and D are real jacks on the K2000R rack only; the keyboard has A and B.
- With the level boost, a limiter holds the peaks of the mix. The K2000 has no such thing; at 0 dB it is off.
- All outputs are later by the resampler and by 1 ms for the limiter. The DAW is told and makes up for it.

## Not certain

- Width and rounding of the effects DSP's inner registers, and which way its shifts round.
- Exact word lengths and rounding inside the DSP chips, and the sequence of the noise generator.
- Program 194, `Gremlin Group`, layers 15 and 16 (`NOISE+` before `! AMP`): on keys D#1 to F#1 a K2000 plays a rough tone that moves
  around 2.75 kHz, and this engine a steady one at 2526 Hz. The fork reported it; the cause is not known. On G1 to A#1 both agree.
- Algorithm 19 without a function in block 1 or 2 makes a strange sound. No factory program has it, and nobody compared it.
- From issue #8, not reproducible without ROMs: a changed program that keeps the sound of the one before, and sounds that stay on
  channels 1 to 3. VST3 hosts often don't pass program changes on to a plugin; the panel changes the program of the current
  channel only.

## Windows

- The installer, the app and the VST3 are not signed. Windows SmartScreen may warn.
- Projects made with K2000 Reborn don't open in this one by themselves: it is another plugin, with an ID of its own.
