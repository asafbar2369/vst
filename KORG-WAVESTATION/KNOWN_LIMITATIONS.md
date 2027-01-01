# Known limitations (0.2.0)

## Needs files or people

- **365 of the 484 waves are missing.** The base waves (32 to 396) are in the four SR wave ROMs 814 to 817, which have not been supplied. The 119 expansion
  waves play from the EX wave ROMs. Of the 550 factory performances of the SR, 76 have all their waves, 114 have some and 360 have none.
  What is missing is played with computed substitutes, or stays silent in the strict mode.
- **Substitute waves do not sound like KORG's.** They follow the published name of each wave ("Marimba", "Saw") and nothing else. A factory performance with
  substitutes keeps its original parameters and is still not the original sound.
- **Never compared with an instrument or with KORG's plug-in**, and never listened to: only measured. The tools for a comparison are ready (AB_TESTING.md).
- **FL Studio 25 was not used.** The VST3 is checked with pluginval, Steinberg's validator and a JUCE host only.

## Assumptions in the sound

| Part | State |
|---|---|
| Cutoff frequency of the DF88 filter for each control value | assumed; the chip's law is not published |
| Exciter | approximation |
| Level of one voice, and so how hard distortion and the converter are driven | assumed |
| Crossfade law between waves, interpolation between samples | assumed |
| Joystick to A, B, C, D | assumed |
| Effects chip (MDE) | model from research on the M1 by the Lemus project, with its scaling corrected here so that delays, chorus and pitch shift match their settings |
| Effects without the SR firmware | this project's own approximations |
| Converter and output filter | values of the M1's board |

## Behaviour that differs

- When a performance with other effects is chosen, the new effects fade in over about 0.1 s, as the firmware's program does here. Not checked on hardware.
- The original distortion programs leave a constant offset of -75 dB or less at the output. It is inaudible and is not filtered out.
- The firmware runs only for the effects. Voices, envelopes and sequences are this project's own code, compared with the firmware's arithmetic (QA_REPORT.md).
- MIDI Clock messages are not read; sequences follow the host's tempo.

## Missing functions

- 32 multisets of the SR (16 here), selection of a multiset by MIDI, the performance map, and the MIDI pages STATUS, REMAP and RECEIVE.
- The choices behind MACROS: EDIT PATCH has MODULE instead, with every parameter those macros set.
- Foot pedal assignment: the pedals have fixed controllers (shown under GLOBAL > FOOT).
- Memory cards as such: the CARD bank is filled by SysEx.

## Appearance

- The window follows the supplied mock-up of the keyboard. The A/D and SR have no rack panels of their own. A real SR has a display of 2 x 16 characters.
- `_ □ ×` of the mock-up are left out: a plug-in cannot minimise or close the window of its host.
- Below about 2000 pixels of width the small text of the LCD is finer than the screen. The large display is there for that.
