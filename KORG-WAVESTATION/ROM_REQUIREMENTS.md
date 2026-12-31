# Files that you supply

Nothing here is included, and nothing is downloaded. Use dumps of chips that you own.

## Looking into the ROMs (for development)

`ws_firmware <folder> [set] [address] [lines]`, built with the source, checks the files, looks for a table of the documented wave names and disassembles the
firmware from its start address. It only reads. This is the first step towards the wave directory once the files are there.

## Is a ROM needed?

| Material | Needed for | State |
|---|---|---|
| Wave (PCM) ROMs **and** a wave map, or a set of WAV files | any sound | required |
| SysEx banks (`.syx`) | the factory or your own performances, patches and wave sequences | required for those sounds |
| System (firmware) ROMs | nothing at present: they are identified and checked, not run | optional |
| `m37450m4-233fp.bin` (panel processor) | nothing | no verified dump is known |

## Known ROM files

Sizes, CRC-32 and SHA-1 are the ones MAME's driver `korgws.cpp` lists. Files are recognised by contents; their names do not matter. The plug-in
shows the SHA-256 of what you load; no published SHA-256 is known to compare it with.

| Set | File | Bytes | CRC-32 |
|---|---|---:|---|
| SR firmware | 920305.ic22 | 262144 | 8307a5da |
| SR firmware | 920405.ic23 | 262144 | 2d367253 |
| SR waves | 814.ic1 | 1048576 | b41506f3 |
| SR waves | 815.ic2 | 1048576 | 9acf8ed1 |
| SR waves | 816.ic3 | 1048576 | 6c5987b3 |
| SR waves | 817.ic4 | 1048576 | 78765e22 |

The EX and A/D files are in [ROM_MANIFEST.json](ROM_MANIFEST.json).

## Why a wave map

Where each of the 484 waves starts, how long it is, how it loops and how its samples are coded inside the ROMs is **not publicly documented**.
The plug-in does not guess. It needs a table, `wavemap.csv`, next to the ROMs. Once real ROMs are supplied, finding this table is the first
thing to do; until then no authentic wave can sound.

```
wave,rom,offset,length,loopStart,loopEnd,format,rate,root,hiKey,alternating,gain,name
32,814.ic1,0,4096,0,4096,s16be,31250,60,127,0,1,Example
```

| Column | Meaning |
|---|---|
| wave | wave number, 32 to 515 (32 to 396 on the original model) |
| rom | file name |
| offset | first byte |
| length, loopStart, loopEnd | in samples; leave the loop empty for a one-shot |
| format | `s8`, `u8`, `s16be`, `s16le` or `s12be` (packed) |
| rate, root | sample rate in Hz, MIDI key at which it plays at that rate |
| hiKey | highest key of this zone; several lines with the same wave make a multisample |
| alternating, gain, name | optional |

The line above only shows the layout. It is not real data.

## WAV files instead

A folder of mono WAV files named by wave number: `032 name.wav`, or with several zones `032_k72 name.wav` (highest key 72). Loop and root key are
read from the file's `smpl` chunk.

## SysEx

`.syx` files, also inside a `.zip`: performance, patch, wave sequence, multimode and scale dumps, single or whole banks. Device ID 28h. The
checksum is verified; damaged messages are reported and left out.
