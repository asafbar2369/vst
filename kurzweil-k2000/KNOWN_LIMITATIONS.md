# Known limitations, version 2.0.0

## Blocked: ROMs that were not there

Of a K2000's ROMs, only the two engine ROMs of OS v3.87C were available while 2.0.0 was made. Without the others, nobody has checked in
this version, and this project does not claim that they work:

| Missing ROM | Blocked |
|---|---|
| Setup ROM v1.2TS (2 files) | the 199 factory programs, factory setups and keymaps, factory memory in the installer and the browser |
| Sample ROMs (8 files) | every factory program that plays the ROM's samples |
| Effects ROM (1 file) | the DigiTech effects under the OS: which preset, reverb, chorus and delay times, wet and dry |
| Display font (1 file) | the display's own letters |
| RM-1 and RM-2 (4 files each, optional) | the expansion programs |

K2000 Reborn 1.3.0, on which this is based, was developed by its author with these ROMs. The tests for them are in the repository and run
as soon as the files are there. No permission to pass on Kurzweil's ROMs is known, so none is in the plugin or the installer.

## Open: speed with all voices

With all 24 voices and blocks of 128 frames, some blocks came too late on the 2.8 GHz server where 2.0.0 was tested. That is heard as a
click. A buffer of 256 or more in the DAW gives more room. Figures: [QA report](QA_REPORT.md).

## Not compared with a real K2000 by this project

No K2000 and no recording of one was available. See the [accuracy report](HARDWARE_ACCURACY_REPORT.md).

## Differs from a K2000

- MIX always has all outputs in it. On a K2000, a cable in a separate output takes that signal out of MIX.
- The analog stage is not modelled: no filter droop or lift, noise, distortion or clipping of the output amplifiers. The service manual
  shows a low-pass at about 25 kHz with a lift at 15 to 20 kHz, but the values of the parts were not found, and none were made up.
- 18-bit output converters are a setting and off at first. Where their full scale lies is inferred.
- Outputs C and D are real jacks on the K2000R rack only; the keyboard has A and B.
- With the level boost, a limiter holds the peaks of the mix. The K2000 has no such thing; at 0 dB it is off.
- All outputs are later by the resampler and by 1 ms for the limiter. The DAW is told and makes up for it.
- Samples survive switching off, and there is no sampling input.

## Not certain

- Rounding inside the DSP chips and the sequence of the noise generator.
- Width and rounding of the effects DSP's inner registers.
- How the DSP chips move from one coefficient to the next between the OS's 20 ms steps: here in a straight line.
- Program 194, `Gremlin Group`, layers 15 and 16 (`NOISE+` before `! AMP`): on keys D#1 to F#1 a K2000 plays a rough tone that moves
  around 2.75 kHz, and this engine a steady one at 2526 Hz. K2VAST's author found it with a recording; the cause is not known.
- Algorithm 19 without a function in block 1 or 2 makes a strange sound. No factory program has it, and nobody compared it.

## Window

- The window follows a design picture, not a photograph of a K2000. Some of what is printed on it is not true of a K2000, and stays as it was
  drawn: a K2000 has 24 voices, not 32, and no arpeggiator. Its display shows what the real OS shows, not the text of the picture.
- The editors cover programs and effects. Setups, keymaps, samples, songs and Quick Access banks are edited on the front panel, with the K2000's own pages.
- Only one instance at a time saves the app's memory. Plugins save theirs in the DAW's project.

## Windows

- Not tried in FL Studio itself. The VST3 is checked on Windows by loading it in a JUCE host and with pluginval.
- The Windows build was not run with ROMs: its tests run on GitHub's computers, where the ROMs must not go. The same source was run
  with them on Linux.
- The installer, the app and the VST3 are not signed. Windows SmartScreen may warn.
- Projects made with K2000 Reborn don't open in this one by themselves: it is another plugin, with an ID of its own.
