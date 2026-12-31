# K2000 emulator, standalone and VST3: design

Date: 2026-12-23
Status: approved by the user, 2026-12-23, with one change: it must also build on Linux, which can come later. Checked by a second reader; its five points are worked in.
Model: the user's TS Reborn project, itself modelled on KS-32 Reborn.

Decided by the user: standalone app **and** VST3; run the **original OS**, starting with a boot test.
Everything marked *my call* is the designer's and open to correction.

## 1. Intent

Run the real Kurzweil K2000 operating system on an emulated K2000 inside a JUCE app and plugin. The
user plays the factory programs from a keyboard or DAW and works the instrument through its own
screen and buttons.

**Why this way.** Notes, envelopes, FUNs, voice stealing, editing, the sequencer and disks all live in
the OS. Running it unmodified gives all of them as Kurzweil wrote them. It worked for TS Reborn and
KS-32 Reborn. The sound chips have no public documentation, but the decoding in `decode/` has
opened them up far enough to play every factory program.

## 2. Goals

1. OS v1.0C boots headless to its program page, the same way every run.
2. The OS plays all 199 factory programs from MIDI, through emulated sound chips and effects.
3. A standalone app and a VST3 for Windows x64, with the K2000's screen and panel, driven by the OS.
   Linux x64 follows (the user's decision), built the way TS Reborn does it.
4. OS v3.87C, floppy images, SCSI, sample RAM and user sounds.

**Passed** means: the user plays it in the standalone app and in FL Studio and accepts the sound by ear.
Tests passing is necessary, not sufficient.

## 3. Non-goals

- The K2500, K2VX, KDFX, the sampling input and the digital output. The code must not block a K2500
  later, but nothing is built for it.
- The "J" OS versions, which are for the later sample chip (Janis).
- Running the scanner's own program: we have no dump of it. Its behaviour is imitated.
- The analog input and exact analog noise of the real unit.
- macOS.

## 4. Failure even if it works

- A changed or patched OS. It runs as it is, from the user's ROM files.
- Per-program or per-algorithm special cases in the sound chips to make one sound match.
- MAME code or behaviour copied. It may be compared with, as in TS Reborn.
- Guesses presented as facts. The project keeps `decode/NOTES.md`'s split: proven, inferred, open.
- Memory allocation, locks or file access on the audio thread.
- ROMs, manuals or recordings in the git repository.

## 5. Approaches considered

| | Approach | Trade-off |
|---|---|---|
| **A (chosen)** | Original OS on an emulated 68301; sound chips, effects and scanner emulated around it | Full behaviour, screen and editing come with the OS. First sound comes later, and undocumented hardware could stall the boot |
| B | Rewrite the Python control code in C++ | Sound sooner, but every feature, screen and disk function has to be written and checked by hand |

B is the fallback if stage 1 fails. The chip work serves both.

## 6. Shape of the system

New git repository `kurzweil-k2000-reborn` (*my call*), so the research files, ROMs
and recordings stay outside it. C++17, CMake, AGPLv3, JUCE 8 only under `app/`.

| Folder | What | Origin |
|---|---|---|
| `src/m68k` | 68000 core | copied from TS Reborn, unchanged |
| `src/tmp68301` | the 68301's extras: address decoders, interrupt controller, parallel port, 3 serial channels, 3 timers | new |
| `src/k2/machine` | memory map, block swap, battery RAM, clocking, wiring | new, `src/ts/machine` as a guide |
| `src/k2/lcd` | T6963C display controller, 240x64 | new |
| `src/k2/scanner` | buttons, LEDs, wheel, keys, pedals, output levels, over the serial link | new, imitation |
| `src/calvin` | sample chip | new, from `voice.py` |
| `src/hobbes` | the two DSP chips, running the OS's own microcode | new, from `interp.py`, `routing.py` |
| `src/fx` | effects unit: 6303 CPU and effects chip | new, from `effects.py` |
| `src/k2/fdc`, `src/k2/scsi` | uPD72064 floppy controller, 5380 SCSI | stage 5; images and DOS disks in `src/app/image`, files in `app/source/Drives` |
| `src/app` | real-time engine, resampler to the host rate | adapted from TS Reborn |
| `app/` | JUCE standalone + VST3 | adapted from TS Reborn |
| `tools/k2emu` | headless: boot, press buttons, dump the screen, log chip writes, render MIDI to WAV | adapted from `tsemu` |
| `tests/` | one small check per module, one firmware test per stage | `check.h` copied |

**Hobbes runs microcode.** The Python player uses one closed formula per algorithm. The C++ chip runs
the microcode instead: 2 chips x 48 rows x 8 steps x 48 kHz = 36.9 million steps a second. No algorithm
then needs its own code, including those the Python player lacks. The closed formulas stay as the check.

**One clock.** Everything advances from the CPU's cycle count. The OS's 20 ms tick comes from its own
timer, never from the host's block size, so a render is identical at any block size.

**Two replaceable spots**, because the evidence is incomplete: how levels move between 20 ms ticks, and
the sample chip's interpolation filter. Each stays in one function.

## 7. Hardware facts

Sources: OS v1.0C code (addresses are ROM offsets), the service manual (`docs/`, diagnostics in 4.14,
theory in section 5), `decode/NOTES.md`. "Inferred" means the OS code fits the named part.

| Address | Part | Evidence |
|---|---|---|
| block 0 / block 1 | ROM and battery RAM, exchanged by the swap bit in `$7E0001`; OS linked at `$100000` | start-up code, manual 4.14.11 |
| `$FFFC00`, moved to `$400000` | 68301 internal registers | start-up code `$00`-`$CC` |
| `$280000` | setup ROM: the 199 factory programs and the setups | OS table at `$3F260`; header `SROM` |
| `$5F0000` | sample chip: `$20` bytes a voice: +0 start, +4 end, +8 loop, +$12 pitch, +$16 go and mode; `$5F0402` bit 6 = ready | proven by comparison, `NOTES.md`; `$435AC` |
| `$600000`, `$600300` | DSP chip 1 window and control | `$789FC`, `$43626` |
| `$680000`, `$680300`-`$680308` | DSP chip 2 window and control | same |
| `$700001` / `$700003` | LCD data / command: **T6963C** (inferred: status bits 0, 1, 3; commands `$24`, `$B0`, `$B2`) | `$237E`-`$24D0` |
| `$720001` / `$720003` | floppy status / data: **uPD72064** (named in manual 4.14.9) | `$ECEA` |
| `$740001`, `$760001` | floppy data rate and disk change; drive control (found in stage 5, see `NOTES.md`) | `$F66E`-`$F6EC` |
| `$780001`-`$78000F` | SCSI: **5380** type (inferred: arbitration bits) | `$5BE2`-`$5C60` |
| `$7A0001`, `$7A000D` | SCSI data by pseudo-DMA (inferred) | `$621A`, `$63FE` |
| `$7C0000` | byte control writes next to a transfer; not identified | `$6A8E` |
| `$7E0000` | control latch (16 bits): the swap bit and sample memory banks | 51 uses; boot test |
| `$800000`-`$FFFFFF` | banked window on sample memory (inferred) | boot test |
| serial 0, 1 | 0 = MIDI; 1 = scanner, whose line also carries the effects unit's SysEx; both 31.25 kbaud. The OS doesn't use the third port | `$1324`, `$136C`, `$2F472` |
| interrupts | vectors `$110`-`$13C`, set up at `$11B0`; floppy on IRQ0 (manual 4.14.6) | |

- The scanner is a Mitsubishi M37450 with internal ROM. It reads keys, 38 buttons, wheels and pedals,
  drives 8 LEDs, screen contrast and output levels. The alpha wheel can also interrupt the CPU directly.
- **Setup ROM.** The boot test showed that v1.0C has its own 199 factory programs in the engine ROM (`$C608C`).
  They replace the setup ROM's programs of the same numbers, so v1.0C never shows the v12ts programs. This
  explains the manual's empty setup sockets. v3.87C uses the setup ROM (stage 5). The Python version
  plays v12ts by default; `Synth(bank="v1.0C")` gives it the built-in bank to compare like with like.
- **Sound-chip self-tests.** They sit in the engine ROM, not the setup ROM. The manual calls version 0.4,
  the one in OS v1.0C, unreliable, and `NOTES.md` has not reproduced its checksums. OS v3.87C has version
  2.1.15. Passing that one is a useful extra check, never a condition for a stage.
- `decode/oracle.py` already runs parts of the OS in an emulator, so its code for envelopes, LFOs and
  FUNs is known to run outside the hardware.

**Voice end:** the sample chip doesn't report it. The OS counts the envelope and mutes the voice itself.
**Not known yet:** what the unidentified ports do. The OS code that writes and reads them is the first source.
The diagnostics in the same ROM and the later OS versions are the second.

## 8. Stages

Each stage gets its own plan, and stops for the user at its end.

1. **Boot test: go or no-go.** The repository, the 68000 core, the 68301, memory, LCD, a scanner that
   answers the power-up exchange, a silent effects unit, "no disk", and sound chips that only store and
   log what is written. **Done:** from blank battery RAM, OS v1.0C reaches its program page; `k2emu`
   prints the screen, showing a factory program's name; a button press changes the program; two runs are
   identical. **No-go:** the OS waits for a hardware answer that its own code, the manual, the diagnostics
   and later OS versions don't explain. The user then decides between more digging and approach B.
2. **One program** (done 2026-12-23, accepted by ear; 6 % of a core with 1 voice, 42 % with 24)**.** MIDI in, sample chip, Hobbes, output. **Done:** one stereo and one filtered factory
   program play from the OS's own writes. The OS's per-tick coefficients match `voice.py`'s, or each
   difference is explained. The user accepts them by ear.
3. **All programs and effects** (done 2026-12-24, accepted by ear; 194 programs equal the Python version at keys 48, 60
   and 72, the other five are checked by their DSP routines only; 19 % of a core with 24 voices and effects)**.** The demo songs need
   disk files and wait for stage 5. **Done:** all 199 render without errors, are compared with the Python
   version, and the user has listened to a selection and to the demo songs. Speed is measured here:
   target 25 % of one core of the user's Ryzen 5 5600X with 24 voices.
4. **App and VST3** (done 2026-12-24, merged at the user's word; the VST3 takes at most 20 % of a core with 24 voices)**.** Screen and panel, MIDI in and out, wheels, pedals, saved battery RAM. **Done:** the
   user has played it in the standalone app and FL Studio.
5. **OS v3.87C, disks, user sounds** (built 2026-12-24, waiting for the user's word; 199 programs pass on both versions, the VST3 takes at most 20 % of a
   core)**.** Floppy images, SCSI, sample RAM, then a release folder. **Done:** a
   user's own K2000 disk loads and plays, and stage 3's checks are repeated on v3.87C.

Where the OS and the Python version disagree, the OS's own numbers win and `NOTES.md` is corrected.

## 9. App behaviour (all *my call*)

- **Name:** "K2000 Reborn", like the user's other two. A plugin's name and ID can't change after it
  ships; the user confirmed it on 2026-12-24.
- **ROMs:** the app asks for a folder on first start and checks the files by checksum. Nothing is bundled.
  Needed: engine ROM pair, setup ROM pair, the four pairs of sample ROMs, the effects EPROM. The LCD font is needed too
  (`lm24014w_0101.bin`) if the OS uses the display's built-in characters.
- **Outputs:** the plugin has the main mix pair plus the separate output pairs, as extra stereo buses. The
  standalone app plays the mix.
- **Memory:** battery RAM and user samples in files (standalone) and inside the DAW project (plugin). Each plugin instance
  has its own.
- **Start-up:** every instance powers on normally with its own battery RAM, run as fast as the computer
  allows, and stays silent until the OS is ready. A new instance gets battery RAM saved right after a hard
  reset, made on the user's machine by their own copy of the OS. No snapshot of the whole machine is
  needed. Stage 1 measures the boot time; if it is too long for a DAW, the user hears about it then.
- **OS version:** v3.87C is the default for new instances, v1.0C stays selectable. Each project stores its OS version and, from
  stage 5 on, the memory of both. Battery RAM is never carried from one
  version to another, because the manual requires a hard reset after an OS change.
- **Disks:** the K2000 writes straight into the image file. A disk can't be taken out while it writes, and one that replaces another
  takes no writes until the OS has read it: the OS would write the first disk's directory on it.
- **Panel:** follows the real layout and labels, own artwork.
- **DAW:** notes and controllers go in as MIDI at their exact time. Tempo sync goes in as MIDI clock.

## 10. Checks

- Linux: the core and its tests build with GCC under WSL from stage 1 on, so nothing Windows-only creeps in.
  The Linux app and VST3 come after the Windows ones, in stage 5's release at the latest.
- 68000 core: copied byte for byte with its unit tests. TS Reborn ran Tom Harte's full suite on it; that data isn't
  on this computer now.
- Each new chip: one small test built from the documented rule or from Python reference output.
- Each stage: one headless firmware run with an expected screen or a stored audio hash.
- Audio thread: TS Reborn's no-allocation test.
- Agents never open the app's window; the user does.

## 11. Left to the builder

The sample chip's register
layout, which ROM pair maps where, and the order of work inside a stage. Every finding
goes in `decode/NOTES.md` with its evidence.
