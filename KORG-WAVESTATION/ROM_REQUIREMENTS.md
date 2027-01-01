# Files that you supply

Nothing here is included, and nothing is downloaded. Use dumps of chips that you own.

Put them in `Documents\KORG WAVESTATION\ROMS` and `SYSEX`, loose or in a ZIP, and open the plug-in again. Files are recognised by their contents; names do not matter.

## What each file gives

| Files | Give | State of this project's tests |
|---|---|---|
| none | demonstration performances with computed waves | tested |
| SR firmware, both files | banks ROM4 to ROM11 (400 performances) and the original effect programs | tested with the owner's files |
| EX firmware v3.19, or A/D v1.18 or v1.25, both files | bank ROM11; not needed beside the SR firmware | tested with the owner's files |
| EX expansion waves, four files | waves 397 to 515 | tested with the owner's files |
| `.syx` of RAM1 to RAM3 | the other 150 performances of the SR | tested with the owner's files |
| SR waves 814 to 817, all four, **and** the SR firmware | all 484 waves, mapped automatically | tested with generated ROMs only |
| `m37450m4-233fp.bin` (panel processor) | nothing; no verified dump is known | |

Missing waves are replaced by substitutes or stay silent, as you choose. To look into ROMs for development: `ws_firmware <folder> [set] [address] [lines]`.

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
| EX expansion waves | ws3p7.bin | 524288 | ac2e21e3 |
| EX expansion waves | ws3p8.bin | 524288 | 7480bacf |
| EX expansion waves | ws3p9.bin | 524288 | 80a23b7b |
| EX expansion waves | ws4p0.bin | 524288 | adf239cf |

The EX and A/D files are in [ROM_MANIFEST.json](ROM_MANIFEST.json).

## Wave map by hand

Not needed for the files above. For other ROMs a table `wavemap.csv` next to them says where each wave is:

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
