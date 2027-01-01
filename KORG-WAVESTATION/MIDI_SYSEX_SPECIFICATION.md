# MIDI and SysEx

## MIDI in

| Message | Effect |
|---|---|
| Note on / off, velocity | plays; keys and zones as set in the parts |
| Program Change 0 to 99 | performance: 0 to 49 in the first bank of the pair, 50 to 99 in the second |
| CC 32 before it | pair of banks: 0 RAM1/RAM2, 1 ROM11/CARD, 2 RAM3/ROM4, 3 ROM5/6, 4 ROM7/8, 5 ROM9/10. The values above 2 are an assumption |
| CC 1, 4, 7, 64 | modulation, pedal, volume, damper |
| CC 12 | effects footswitch |
| CC 16, 17 | joystick X, Y |
| CC of MIDI 1 and MIDI 2 | set on the MIDI page |
| CC 120, 121, 123 | sound off, reset, notes off |
| Channel and polyphonic pressure, pitch bend | modulation sources |
| Tempo | with WavSeq Sync = MIDI, steps follow the tempo of the host. MIDI Clock messages (F8) themselves are not read |

Modes: OMNI, POLY, MULTI, MONO. In MULTI each channel plays the performance of the multiset, and a program change on it chooses from RAM1/RAM2.

## SysEx: `F0 42 3n 28 <function> … F7`

| Function | Content | In | Out |
|---|---|---|---|
| 40 | one patch | yes | on request 10 |
| 49 | one performance | yes | on request 19 |
| 4C | all patches of a bank | yes | on request 1C, export |
| 4D | all performances of a bank | yes | on request 1D, export |
| 54 | wave sequences of a bank | yes | on request 0C, export |
| 55, 5E | multisets | yes | on request 06 |
| 5A | scales | yes | on request 08 |
| 50 | all data | yes | no |
| 41, 42, 43 | parameter change | yes | no |

Data is nibble-coded with a 7-bit checksum. A message with a wrong length or checksum changes nothing and is reported. Unknown and reserved bytes of a program
are kept, so an imported bank is exported bit for bit.

Whether a DAW passes SysEx to a VST3 depends on the DAW. Importing the file with LOAD always works.
