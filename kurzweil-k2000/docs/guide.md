# KURZWEIL K2000: guide

![The panel](panel.png)

## 1. ROM files

KURZWEIL K2000 runs the original software of the Kurzweil K2000. None of it is included: you need dumps of your K2000's
ROMs, in one folder (or one level below it).

The files can have any name: they are known by their content. The first column is what KURZWEIL K2000 calls each one, for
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
- **K2000 + ROM** (512 KB each): v1.2TS unchanged, plus the programs and setups 600–999 of K2VX v5.00. No such chip was ever made; you build the two files from your own dumps of v1.2TS and K2VX v5.00, with Python: `python tools/build_k2000_plus_rom.py SU_HI SU_LO K2VX_HI K2VX_LO OUTFOLDER`, from the source code of KURZWEIL K2000. Then put them into the ROM folder. It takes the place of v1.2TS, with the same button and the same memory; with both in the folder, K2000 + ROM is used.
- **v6.0** (256 KB each): 199 other base programs, from Acoustic Piano on.
- **v1.0** (256 KB each): the base 199 programs plus the Orchestral 900–999 that use RM-1. Program 800 reads `Not Found`.
- **K2VX v5.00** (512 KB each): the base programs plus 600–799, Contemporary 800–899 (needs RM-2) and Orchestral 900–999 (needs RM-1).

With more than one complete pair, the setup page (the gear) has a button for each. Each Setup ROM has a memory of its own, so switching does not mix programs or samples. At the very first start v1.2TS is used when it is there (the original programs 1–199), then K2VX v5.00, v1.0, v6.0.

What is missing changes this:

| Missing | Then |
|---|---|
| Engine ROM v3.87C | Nothing runs. No other version can be used. |
| Setup ROM | No factory programs. Three programs called Init, made of the K2000's own oscillators, are there to start from. |
| Sample ROMs | Programs whose keymaps play the ROM's samples are silent. Oscillators, and samples that you load, sound. |
| Effects ROM | No effects: the mix is dry. |
| Display font | The display has plain letters of this program's own. |

Nothing is put in the place of what is missing. The setup page lists it.

Kurzweil does not offer the ROMs for download. Read them from the chips of your own K2000; Kurzweil says that authorized service
centers can order the chips' contents.

A dump that was read as a larger chip, and so holds the ROM several times or behind empty space, works too.

Files may stay in .zip files, and may have their bytes swapped or both halves in one file. `k2rom <folder>` lists what is there and
what is missing, and `k2rom <folder> --into <empty folder>` also copies the good ones there under their usual names.

## 2. Installing

**Windows, with the installer.** Put your ROM files, or their .zip, beside the installer, in a folder `ROMs` there, or anywhere else. The
installer's ROM page finds the first two by itself; for another place, press Browse. It checks each file and stores the good ones in
`C:\ProgramData\KURZWEIL K2000\ROMs`. From then on every instance, in every DAW and for every user of the computer, finds them. You can
leave the page empty and add ROMs later. Uninstalling leaves them there. Silent: `setup.exe /S /ROMS=<file or folder>`.

**By hand.** Copy the folder `KURZWEIL K2000.vst3` to `C:\Program Files\Common Files\VST3` (Linux: `~/.vst3`, macOS:
`~/Library/Audio/Plug-Ins/VST3`) and let your DAW scan for plugins. On macOS, for DAWs without VST3, copy `KURZWEIL K2000.component` to
`~/Library/Audio/Plug-Ins/Components`. Then drop your ROM files, folders or .zip files on the window, or press the **gear**, then **Add ROM
files**. They are copied, so you need them only once.

The very first start sets up the K2000's memory, which takes some seconds. After that the program list is filled by itself.

In the app, choose your sound card and MIDI inputs with the gear, then **Audio and MIDI**.

On macOS a downloaded copy is blocked at first, because it is not signed with an Apple developer ID. To allow it, open Terminal, type
`xattr -dr com.apple.quarantine ` with a space at the end, drag the unpacked folder onto the Terminal window and press Return, before
you copy the VST3 or the Audio Unit.

## 3. The window

The window is the front of a K2000. Drag a corner to change its size; everything stays sharp, also on screens with a high resolution.

**The title bar**

- The arrow at the left goes back to the front panel.
- The program: the arrows go to the one before and after, a click on its name opens the list, as **BROWSE** does.
- **SAVE** keeps the program under a name and number. **LOAD** takes `.krz` programs into the memory, opens K2000 files as a disk, and
  holds the menus of the three drives.
- The **gear** opens the setup page.
- Minimise, maximise, close: in the app they work the window, and the title bar moves it. In a DAW the first leaves only the title bar, the second
  makes the window as large as the screen allows, and closing is left to the DAW.

**The front** works like the real one, and everything the K2000 can do can be done here.

- Keys play louder toward their lower end. Drag a held key downward to press it harder.
- A right click presses a button together with its neighbour, as two fingers do: arrows, Chan/Bank, plus and minus, soft buttons 1+2,
  3+4, 5+6.
- Volume is the plugin's own volume, Controller the K2000's data slider. A double click puts a slider back.
- The mouse wheel over the display or the data wheel turns the data wheel.
- The two buttons without a name below the data wheel are the K2000's minus and plus. The key with the dot is its Clear key, which makes a
  space in names.
- The sign to the right of Edit turns the display to light letters on dark, and back.
- A click on the floppy slot opens the menu of the drives.

**The tabs**: PROGRAM, MIDI, SEQ, DISK and GLOBAL show the front, and press Program, MIDI, Song, Disk and Master there. V.A.S.T., MOD and FX
open the editors. At the right are the number of sounding voices, of 24, and the level of the mix.

Below an editor page the keys stay in reach, with what a K2000 has at its back, pressure, a pedal and two foot switches (a right click holds
one down), and with the eight macros.

**V.A.S.T.** edits the program that plays. **MOD** opens the same page at the envelopes, LFOs, ASRs and FUNs.

- Click a block of the algorithm to see its settings; click it again to choose another function. **<** and **>** change the algorithm.
- Drag a knob up or down, with Shift for small steps; Ctrl and the mouse wheel move it step by step; a double click lets you type a value, as on the
  K2000's display. A box opens a list.
- **Layer...** adds, copies, moves and deletes layers. The envelopes can be drawn.
- Each change goes into the K2000's memory at once, and is heard from the next note on. **Undo** takes it back.
- A change to a factory program is kept under its number in the K2000's memory. BROWSE, **Delete** brings the original back. To keep
  both, use **SAVE**.

**FX** has this program's effect, its mix and its modulation on the left, and the effect itself on the right. An effect belongs to
every program that uses it. **Copy to a new effect** makes one that you can change.

**BROWSE** lists all programs. A click selects one. A dot marks those in the user's memory, a star your favourites. **Import** and
**Export** use `.krz` files, as the K2000 does.

**The setup page** shows the ROMs, and has these choices:

- **Setup ROM in the machine**: which one, when you have several. Each has a memory of its own.
- **Restart machine** switches it off and on. **Erase memory** goes back to the factory's.
- **Display**: light or dark. **Level**: raises the mix by 6, 12 or 18 dB and holds the peaks below full scale; at 0 dB nothing is held.
- **Converters**: Ideal, or 18 bit, which rounds each output to the word length of the K2000's converters. The word length is from the
  service manual; where full scale lies is inferred.

The outputs A to D always carry the K2000's own level, and are dry: effects are in the mix only. On a K2000 a cable in a separate output
takes that signal out of MIX. Here the mix always has everything, because DAWs can switch outputs on without being asked.

## 4. Automation and MIDI

The panel's sliders, wheels and pedals are parameters of the plugin. Macros 1 to 8 send MIDI controllers 22 to 29 on the K2000's basic
channel. In a program, choose `MIDI22` to `MIDI29` as a control source, and the macro moves what it controls. Controllers, program changes
and SysEx that the DAW sends reach the K2000 as from its MIDI input; all 16 channels are there. Many VST3 hosts keep program changes to
themselves.

## 5. Disks and files

The three drives are behind the floppy slot, and in the menu of LOAD: open an image, make an empty one, or eject.

- **Floppy**: images of 720K and 1.44M.
- **SCSI 0, SCSI 1**: hard disk images, CDs as `.iso` or as `.cue` with `.bin`.
- **Loose files**: drop `.KRZ`, `.K25`, `.K26`, `.MID`, `.WAV` or `.AIF` files, or a folder of them, on the window. They
  become a read-only disk at SCSI 1. Names are shortened to the 8 letters the K2000 knows.

To load:

1. Press **Disk**.
2. Turn the wheel until **CurrentDisk** shows the drive: Floppy, SCSI 0 or SCSI 1.
3. Press the soft button **Load**, choose a file with the wheel, press **OK**.
4. Choose the bank, for example 200...299, press **OK**, then **Append** or **Fill**.
5. Press **Program** and go to the bank: 2, 0, 0, Enter.

For the K2VP presets, choose **K2VX v5.00** on the setup page first, load `K2VPBASE.KRZ` the same way, and choose bank 200...299
with **Append** or **Fill**. It fills programs 200–398 (200 `Cheeze`, 201 `Acoustic Piano`, … 398 `Default Program`),
stored in v5.00's user memory.

To save, put in a disk of your own (**New floppy** or **New hard disk** make formatted ones) and press **Save**. What the
K2000 writes goes straight into the image file, so keep copies of images you care about. A disk can't be taken out while the K2000 writes on it. An image that is
write-protected, or open in another program or another KURZWEIL K2000, is read only.

## 6. What is saved where

- **DAW project**: the K2000's memory, your samples, the panel's controls, and the paths of the disks. If a disk has
  moved, a message names it, and the project remembers it.
- **App**: the memory and samples in `%APPDATA%\KURZWEIL K2000` (Linux: `~/.config/KURZWEIL K2000`, macOS:
  `~/Library/Application Support/KURZWEIL K2000`), every minute and on closing.
- **ROMs**: in `C:\ProgramData\KURZWEIL K2000\ROMs` when the installer stored them, else in the folder `ROMs` beside the memory.

## 7. What differs from a real K2000

- Samples survive switching off. On the real one only the programs do.
- 64 MB of sample RAM and the P/RAM option are always fitted. There is no sampling input.
- Macintosh disks and the K2500's own features are not supported.

More is in [known limitations](../KNOWN_LIMITATIONS.md).
