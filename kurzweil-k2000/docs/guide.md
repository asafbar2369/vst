# K2000 Unofficial: guide

![The panel](panel.png)

## 1. ROM files

K2000 Unofficial runs the original software of the Kurzweil K2000. None of it is included: you need dumps of your K2000's
ROMs, in one folder (or one level below it).

The files can have any name: they are known by their content. The first column is what K2000 Unofficial calls each one, for
example when it says what is missing. The last column is a name such dumps often have.

| Name | What it is | Size | Often found as |
|---|---|---|---|
| `eng387_hi` | Engine ROM, OS v3.87C, high half | 512 KB | `Kurzweil-Engine-387C-HI.dat` |
| `eng387_lo` | Engine ROM, OS v3.87C, low half | 512 KB | `Kurzweil-Engine-387C-LO.dat` |
| `su_hi` | Setup ROM v1.2TS, high half | 128 KB | `k2j-k2rj_su_hi__v12ts_5e89….u5` |
| `su_lo` | Setup ROM v1.2TS, low half | 128 KB | `k2j-k2rj_su_lo__v12ts_2f52….u2` |
| `su_hi`, `su_lo` | Setup ROM K2000 + ROM, in place of v1.2TS (see below) | 512 KB each | `K2000+ROM HI.BIN`, `K2000+ROM LO.BIN` |
| `su6_hi`, `su6_lo` | Setup ROM v6.0 | 256 KB each | `K2VPhi,v,6,0.BIN`, `K2VPlo,v,6,0.BIN` |
| `su1_hi`, `su1_lo` | Setup ROM v1.0 | 256 KB each | `ROM 1 - SETUP HI - 241A V1.0.bin`, `ROM 1 - SETUP LO - 6989 V1.0.bin` |
| `suvx_hi`, `suvx_lo` | Setup ROM K2VX v5.00 | 512 KB each | `K2VX SETUP HI V 5.00 676D.BIN`, `K2VX SETUP LO V 5.00 5E13.BIN` |
| `eng_hi` | Engine ROM, OS v1.0C, high half | 512 KB | `V1.0_HI.BIN` |
| `eng_lo` | Engine ROM, OS v1.0C, low half | 512 KB | `V1.0_LO.BIN` |
| `lcd_font` | The display's font | 1 KB | `lm24014w_0101.bin` |
| `fx` | The effects unit's ROM | 64 KB | `K2audio,v,4.BIN` |
| `pcm1h` | Sample ROM 1, high half | 1 MB | `k2m1h_25da__830106-01…u38` |
| `pcm1l` | Sample ROM 1, low half | 1 MB | `k2m1l_20fe__830107-01…u43` |
| `pcm2h` | Sample ROM 2, high half | 1 MB | `k2m2h_de34__830108-01…u39` |
| `pcm2l` | Sample ROM 2, low half | 1 MB | `k2m2l_1bdf__830109-01…u44` |
| `pcm3h` | Sample ROM 3, high half | 1 MB | `k2m3h_0e87__830110-01…u40` |
| `pcm3l` | Sample ROM 3, low half | 1 MB | `k2m3l_3cde__830111-01…u46` |
| `pcm4h` | Sample ROM 4, high half | 1 MB | `k2m4h_3f2d__830112-01…u42` |
| `pcm4l` | Sample ROM 4, low half | 1 MB | `k2m4l_2e6d__830113-01…u47` |
| `rm1_1`–`rm1_4` | Optional RM-1 Orchestral expansion, four 16-bit ROM chips | 2 MB each | `k2xxrom1-1__830114-01n…u1` through `k2xxrom1-4__830117-01n…u4` |
| `rm2_1`–`rm2_4` | Optional RM-2 Contemporary expansion, four 16-bit ROM chips | 2 MB each | `k2xxrom2-1__830146-01n…u1` through `k2xxrom2-4__830134-01n…u4` |

The RM-1 and RM-2 chips are optional. Install all four chips of a module; a partial module is rejected. Without the expansion chips the base 1–199 programs work normally. If a Setup ROM lists programs for a module that is not fitted (for example K2VX v5.00 without RM-1/RM-2), those program numbers still appear, but layers that use the missing module are silent while layers using the base PCM still play. Use v1.2TS for a base-only installation (see below). The chips are recognized by content, not filename. The OS addresses the base PCM ROM in sample slot 0, RM-1 Orchestral in slot 4 and RM-2 Contemporary in slot 5; the OS's bank switch maps these to sample-memory banks 4, 6 and 7 (v1.0C knows the base ROM and slot 4 as bank 6; v3.87C adds slot 5 as bank 7). Each expansion chip is a 16-bit word-mode ROM whose dump holds little-endian words (low byte first).

The expansion chips hold sample data only. The programs and setups that use them come from the Setup ROM, and the K2000 needs the Setup ROM version that matches the installed ROM blocks. These Setup ROMs are recognized; each half must come from the same version:

- **v1.2TS** (128 KB each): the base 199 programs only. With it the OS never reads the expansion chips and the program list stays at 1–199.
- **K2000 + ROM** (512 KB each): v1.2TS unchanged, plus the programs and setups 600–999 of K2VX v5.00. No such chip was ever made; you build the two files from your own dumps of v1.2TS and K2VX v5.00, with Python: `python tools/build_k2000_plus_rom.py SU_HI SU_LO K2VX_HI K2VX_LO OUTFOLDER`, from the source code of K2000 Unofficial. Then put them into the ROM folder. It takes the place of v1.2TS, with the same button and the same memory; with both in the folder, K2000 + ROM is used.
- **v6.0** (256 KB each): 199 other base programs, from Acoustic Piano on.
- **v1.0** (256 KB each): the base 199 programs plus the Orchestral 900–999 that use RM-1. Program 800 reads `Not Found`.
- **K2VX v5.00** (512 KB each): the base programs plus 600–799, Contemporary 800–899 (needs RM-2) and Orchestral 900–999 (needs RM-1).

With more than one complete pair in the folder, **Settings** has a button for each (**K2000 + ROM** is v1.2TS, with or without the added programs, **VP + ROM** is K2VX v5.00); see [OS versions](#4-os-versions). The Setup versions do not share memories: switching Setup mounts that Setup's own memory and factory memory, so switching does not mix presets or samples. At the very first start v1.2TS is used when it is present (the original K2000 base bank, programs 1–199); if it is not there, K2VX v5.00 is used, then v1.0, then v6.0. Other Setup ROM versions are not recognized yet. Programs 800–899 play from sample slot 5 (bank 7), programs 900–999 from sample slot 4 (bank 6).

One OS version is enough; with both you can switch:

- **v3.87C** needs `eng387_hi`, `eng387_lo` and one pair of setup ROMs;
- **v1.0C** needs `eng_hi` and `eng_lo`;
- **both** need the font, the effects ROM and the eight base sample ROMs. RM-1 Orchestral and RM-2 Contemporary are optional expansions.

Other versions of these ROMs, such as v3.54, can't be used. That includes every version with a J, such as v3.87J: Kurzweil made two
engine boards with an operating system each, Calvin and Janis, and the J is for Janis. This emulates Calvin. A folder with
such a ROM gets a message that names it.

Kurzweil does not offer the ROMs for download. Read them from the chips of your own K2000; Kurzweil says that authorized service
centers can order the chips' contents.

A dump that was read as a larger chip, and so holds the ROM several times or behind empty space, works too.

Files may stay in .zip files, and may have their bytes swapped or both halves in one file. `k2rom <folder>` lists what is there and
what is missing, and `k2rom <folder> <empty folder>` also copies the good ones there under their usual names.

## 2. First start

Press **Settings**, then **Choose the ROM folder**. A message names what is missing. The very first start sets up the
memory and takes some seconds.

The VST3: copy the folder `K2000 Unofficial.vst3` to `C:\Program Files\Common Files\VST3` (Linux: `~/.vst3`, macOS:
`~/Library/Audio/Plug-Ins/VST3`) and let your DAW scan for plugins.

The Audio Unit, only on macOS, for DAWs without VST3 such as Logic Pro and GarageBand: copy `K2000 Unofficial.component` to
`~/Library/Audio/Plug-Ins/Components` and start your DAW again. It is in the list of instruments under K2000 Unofficial.

In the standalone app, choose your sound card and MIDI inputs with the **Options** button at the top.

On macOS a downloaded copy is blocked at first, because it is not signed with an Apple developer ID. To allow it, open
Terminal, type `xattr -dr com.apple.quarantine ` with a space at the end, drag the unpacked folder onto the Terminal window
and press Return. Do this before you copy the VST3 or the Audio Unit. If macOS asks whether K2000 Unofficial may read a folder, such as Documents,
allow it: your ROM files or disks are there.

## 3. The panel

- Click buttons, drag sliders and wheels. Keys play louder toward their lower end.
- Drag a held key downward to press it harder (aftertouch), or use the **Pressure** slider. Some programs need it: 129
  PressForThunder! only rumbles when pressed. Your keyboard's aftertouch works too.
- A right click presses a button together with its neighbour, as two fingers do on the real one: arrows, Chan/Bank, plus
  and minus, soft buttons 1+2, 3+4, 5+6. On a foot switch it holds the pedal.
- On a Mac, Control and a click is a right click too.
- The mouse wheel over the display or the big wheel turns the Alpha Wheel: down for the next program, up for the one before.
- **Keyboard** hides the keys, sliders, wheels and pedals, and shows them again. The drives stay, under the buttons.
- Drag a corner to change the size.

**Settings** has these choices:

- **OS** and **Setup**: the machine version, and under OS v3.87C the Setup ROM (see section 4).
- **Display**: light (dark letters on pale blue) or dark (pale letters on blue, as on a K2500 with its light on).
- **Level**: raises the mix by 6, 12 or 18 dB and holds the peaks below full scale. The K2000's programs differ a lot in
  level, by up to 20 dB between two pads; +12 or +18 dB helps with the soft ones. At 0 dB nothing is held: with the volume
  fully up, the loudest passages go over full scale. Projects saved before this choice existed open at 0 dB.
- **Color**: slate with amber, or indigo. The sound and the display stay the same.
- **Output**: Ideal, or 18 bit, which rounds each output to the word length of the K2000's converters and stops it at their full
  scale. The word length is from the service manual; where full scale lies is inferred.

The volume starts at 80 %. The outputs A to D always carry the K2000's own level, and are dry: effects are in the mix only. On a K2000 a cable in a separate output
takes that signal out of MIX. Here the mix always has everything, because DAWs can switch outputs on without being asked.

## 4. OS versions

One version is enough: K2000 Unofficial runs the one whose ROMs are in the folder. With both there it starts with v3.87C, and
Settings switches between them; if one is missing, Settings names the files it needs. Each has its own memory with its own
programs, and both are kept. A DAW project opens with the version it was saved with.

v3.87C has a button for each of its setup ROMs: **K2000 + ROM** (v1.2TS), **v6.0**, **v1.0** and **VP + ROM** (K2VX v5.00).
They count as versions of their own here, each with its own memory. At the very first start v1.2TS is used when it is in the folder (the original K2000
base bank, programs 1–199 including 127 `Touch Down`); if it is not there, K2VX v5.00 is used, then v1.0, then v6.0. The
standalone app then stays with the setup ROM whose memory you have, until you choose another. K2000 Unofficial 1.1.0 and older had
one memory for v3.87C; it goes to the setup ROM those versions used: K2VX v5.00 if it is in the folder, else v1.0, else v1.2TS. In the
standalone app the old files stay as they were.

## 5. Disks and files

The three drives are below the keyboard. Click one to open an image, make an empty one or eject.

- **Floppy**: images of 720K and 1.44M.
- **SCSI 0, SCSI 1**: hard disk images, CDs as `.iso` or as `.cue` with `.bin`.
- **Loose files**: drop `.KRZ`, `.K25`, `.K26`, `.MID`, `.WAV` or `.AIF` files, or a folder of them, on the window. They
  become a read-only disk at SCSI 1. Names are shortened to the 8 letters the K2000 knows.

To load (v3.87C):

1. Press **Disk**.
2. Turn the wheel until **CurrentDisk** shows the drive: Floppy, SCSI 0 or SCSI 1.
3. Press the soft button **Load**, choose a file with the wheel, press **OK**.
4. Choose the bank, for example 200...299, press **OK**, then **Append** or **Fill**.
5. Press **Program** and go to the bank: 2, 0, 0, Enter.

For the K2VP presets, select **VP + ROM** (K2VX v5.00) in Settings first, load `K2VPBASE.KRZ` the same way, and choose bank 200...299
with **Append** or **Fill**. It fills programs 200–398 (200 `Cheeze`, 201 `Acoustic Piano`, … 398 `Default Program`),
stored in v5.00's user memory.

To save, put in a disk of your own (**New floppy** or **New hard disk** make formatted ones) and press **Save**. What the
K2000 writes goes straight into the image file, so keep copies of images you care about. A disk can't be taken out while the K2000 writes on it. An image that is
write-protected, or open in another program or another K2000 Unofficial, is read only.

## 6. What is saved where

- **DAW project**: the K2000's memory, your samples, the panel's controls, and the paths of the disks. If a disk has
  moved, a message names it, and the project remembers it.
- **Standalone app**: the memory and samples in `%APPDATA%\K2000 Unofficial` (Linux: `~/.config/K2000 Unofficial`, macOS:
  `~/Library/Application Support/K2000 Unofficial`), every minute and on closing.

## 7. What differs from a real K2000

- Samples survive switching off. On the real one only the programs do.
- 64 MB of sample RAM and the P/RAM option are always fitted. There is no sampling input.
- Macintosh disks and the K2500's own features are not supported.
- OS v1.0C hangs when a disk is taken out while it loads, or can't be read; this is in the original software. Settings,
  **Restart machine** starts it again. v3.87C shows an error instead.
