# Wave ROMs: directory and coding

Worked out from the owner's SR firmware v1.15 and the four EX expansion ROMs. No ROM contents are given here.

## Result

| Question | Answer |
|---|---|
| Where is the directory? | in the SR firmware: a table of waves, of key zones and of sample records (start, loop, end). The EX expansion ROMs carry a directory of their own for their waves |
| WS3P7, WS3P8 | 8-bit signed samples, one block each |
| WS4P0 and WS3P9 | **one** block of 16-bit samples: WS4P0 holds the high bytes, WS3P9 the low bytes. WS3P9 alone is therefore not audio |
| What do they hold? | the 119 expansion waves 397 to 515 |
| Do EX and SR agree? | all 614 key zones of these waves are equal in the SR firmware's tables and in the EX ROMs' own directory |
| Is the SR's PCM identical to the EX's? | **not known**: 814 to 817 are not here. Only the directories were compared |
| Pitch | 465 loops checked against the directory's tuning: within 0.61 cents for the loop length, 0.67 cents on average for the pitch, -8.0 at worst |

## The 15 mismatches of the loop test

A test outside this project compared the two bytes at the loop boundary for 299 sample records: 284 matched, 15 did not. Repeated here at the full 16 bits:
the same 284 match. The 15 are **not coding errors**:

| Records | Reason |
|---|---|
| 36, 39, 42, 45, 48 | the loop is the whole sample, so there is nothing before its start to compare with |
| 118 to 121 | very short noise loops of one sound: noise does not repeat at a boundary |
| 213/214, 229/230, 264/265 | three loops that are listed twice, a few steps apart |

33 records have no loop.

## Automatic use

`core/WaveScan` identifies the files by checksum, reads the directory from the firmware and writes `wavemap.csv` only if every check passes. An incomplete set gives
no map; the EX expansion ROMs are decoded by their own, verified path.
