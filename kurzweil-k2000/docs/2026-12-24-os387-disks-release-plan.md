# Stage 5: OS v3.87C, Disks, User Sounds and Release Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** K2000 Reborn runs OS v3.87C, loads K2000 files, floppy images, hard disk images and CD-ROMs, plays the user's own samples, and comes as a release folder for Windows and Linux.

**Architecture:** The machine gets the memory v3.87C expects (setup ROM mirror, P/RAM, 64 MB sample RAM), a uPD72064 floppy controller and a 5380 SCSI chip. All three drives read and write sectors through one lock-free port; a worker thread outside `src/` owns the files. Loose `.KRZ` files become a DOS disk made in memory.

**Tech Stack:** as stage 4: C++17, CMake 3.22+, JUCE 8.0.16-security under `app/` only, MSVC x64 and GCC (WSL).

**Spec:** `docs/2026-12-23-k2000-emulator-design.md` (section 8, stage 5; sections 3, 4, 7, 9, 10). Evidence: `../decode/NOTES.md`.

## Global Constraints

- The OS and the effects firmware run as they are, from the user's ROM files. No patches, no special cases per program or per OS version: v1.0C and v3.87C run on the same machine code.
- No allocation, locks or file access of ours on the audio thread. No JUCE, OS calls or file access under `src/`.
- With no disk activity the sound is identical at any block size, and on MSVC and GCC at 48 kHz.
- No ROMs, manuals, recordings, sound files or ROM-derived listings in git or in the release. Hashes are allowed.
- The TS Reborn folder is read only. MAME code is never copied.
- No warnings with `/W4` and `-Wall -Wextra`. At most 25 % of one core of the Ryzen 5 5600X with 24 voices and effects.
- Fixed for good: product name, company, plugin codes, bundle ID and the eight parameter IDs of stage 4. **Projects and memory saved by stage 4 must open unchanged.**
- A disk image is never changed unless the OS writes to it, and never when it is marked read only.
- Agents never open the app's window. Add files to git by name. Work on branch `os387-and-disks`. No attribution lines. Nothing is pushed.

## Facts this plan rests on

Tried on 2026-12-24 in a scratch copy, not in the project. "Seen" = the unmodified OS did it. Task 1 adds them to `NOTES.md`.

| Fact | Evidence |
|---|---|
| **v3.87C reaches its program page and plays**, with 1 3rd World Order, 2 Stereo Grand and so on: the bank of the recordings in `demos/` | seen; WAV peak 0.70 |
| Bit 4 of `$7E0001` only *sets* the swap; writing 0 does not undo it, only a reset of the board does. Before this, v3.87C crashed at its own restart (`jsr $100228`) during the first start | start-up code of both versions fits only this; seen |
| Whether the CPU's RESET instruction also clears it is open: v3.87C is written to survive that, v1.0C is not | code |
| The setup ROM repeats through `$200000`-`$2FFFFF`. v1.0C reads it at `$280000`, v3.87C at `$200000` | seen |
| With both changes, v1.0C's battery memory after a hard reset is the same, byte for byte | compared |
| P/RAM option: 768 KB at `$400000`. v3.87C then shows `Memory:761K` instead of `121K`. v1.0C keeps CPU registers there and doesn't see it | seen |
| Sample RAM: word addresses `$2000000`-`$3FFFFFF` (64 MB), seen by the CPU at `$800000`-`$FFFFFF`, 4M words at a time; the low 4 latch bits are address bits 25-22 (8-15 = RAM). v3.87C then shows `Samples:65536K` | code `$7FD2`-`$81BA`; seen |
| The low half of that window (banks 4, 6, 7) reads the sample ROMs | code `$8024`; not tried |
| `$7C0000`-`$7C0003` is the sampling option; `$FF` at `$7C0003` = not fitted | code `$2E346`; not tried |
| First start of v3.87C: 48 to 68 s of machine time (v1.0C: 47 s); it loads far more effects | seen |
| Floppy: uPD765 commands (03, 04, 0F, 07, 08, ...), every byte polled at `$720001`, interrupt = CPU external 0. Drive control `$760001`, disk change probably `$740001` | seen up to the first seek; the rest is code |
| SCSI: 5380 registers at `$780001`-`$78000F`, pseudo-DMA at `$7A000D` (read) and `$7A0001` (write), blocks of 512 bytes, DRQ polled in bit 6 of `$78000B` | code `$6F1E`-`$7000`; not tried |
| K2000 disks are DOS: 720K and 1.44M floppies, FAT16 hard disks. The Gigapack CD is one FAT16 volume without a partition table, OEM name `KMSI`, 512-byte sectors, 32 sectors a cluster | manual 13-65; first sector of the image |
| Samples are lost when the real K2000 is switched off, but the programs that use them stay | manual 27-1 |

Test material on this computer: `bin/K2FACT.zip` (the factory demo songs), `bin/K2KFARM.zip` (programs), `discs/moog1.kr1/*.krz` (49 files, most with samples, up to 1.46 MB), the two Gigapack CDs.

## My calls, open to correction

- **OS:** v3.87C is the default for a new instance and for the standalone app, when its two ROM files are in the ROM folder. v1.0C stays selectable in Settings. Each has its own memory. Projects saved with v1.0C stay on v1.0C. Your standalone memory from v1.0C is kept, and comes back when you select v1.0C.
- **Options fitted:** P/RAM (761 KB) and 64 MB of sample RAM, always. No sampling option.
- **Drives:** one floppy, and two SCSI drives, IDs 0 and 1. Each SCSI drive takes a hard disk image, a CD (`.iso`, or `.cue` with `.bin`), or loose K2000 files.
- **Loose files:** drop `.KRZ` files or a folder on the window and they appear in the K2000 as a read-only disk, SCSI 1. You load them on the K2000's own Disk page, as on the real one.
- **Saving:** what the OS writes goes straight into the image file. "New floppy" and "New hard disk" (32 MB) make empty formatted images. A project remembers which disks were in, not their contents.
- **Your samples are saved with the project,** and with the standalone's memory, unlike the real K2000. If Task 5 shows that the OS doesn't take them back, I stop and tell you before going on.
- **Release:** version 1.0.0, one zip for Windows and one archive for Linux, without ROMs. Your TS Reborn releases contain the ROMs; the approved design for this one says nothing is bundled.
- **Not in this stage:** K2500 files' own features, sampling input, Macintosh disks, writing CDs, the diagnostics' checksum test, macOS.

## Review Focus

1. A project from stage 4 opened in this version, with and without the v3.87C ROMs in the folder: same OS, same memory, same sound (Task 6).
2. A disk image that is missing, moved, read only, cut short or in use when a project opens or the OS writes: the K2000 shows its own disk error, nothing hangs, and the file is not damaged (Tasks 3, 4, 6).
3. A disk taken out or exchanged in the middle of a load or save (Tasks 3, 4).
4. Loading while notes play, at small block sizes and in an offline render: no late blocks and no lost notes beyond what the OS itself does (Tasks 4, 6).
5. File names that DOS can't hold (long, accented, or equal after shortening), more files than fit, and a folder of other things (Task 3).

## Files

| File | What |
|---|---|
| `src/k2/machine.{h,cpp}` | latch, setup mirror, P/RAM, sample RAM, wiring of both controllers |
| `src/calvin/calvin.{h,cpp}` | reads sample RAM |
| `src/k2/sector_port.h` | lock-free exchange of sectors, from TS Reborn's, with writing added |
| `src/k2/fdc.{h,cpp}` | floppy controller, from TS Reborn's |
| `src/k2/scsi.{h,cpp}` | 5380 chip and the disk behind it |
| `src/app/image.{h,cpp}` | what an image is (sizes, `.cue`), and DOS disks made from files; no file access |
| `src/app/rom_id.{h,cpp}`, `tools/get_roms.py` | the v3.87C ROM pair |
| `app/source/Drives.{h,cpp}` | the worker thread and the files |
| `app/source/Processor.*`, `Panel.*`, `Settings.*` | OS choice, drives, drag and drop, samples in the project |
| `tests/disk_host.h`, `tests/test_disk.cpp`, `tests/test_scsi.cpp` | the same port served from memory |
| `tools/k2emu/main.cpp` | `--floppy`, `--scsi0`, `--scsi1`, `--os` |
| `tools/dist.ps1`, `tools/dist.sh` | release folders |

---

### Task 1: The machine that v3.87C expects

**Files:** Modify `src/k2/machine.{h,cpp}`, `src/calvin/calvin.{h,cpp}`, `src/app/rom_id.{h,cpp}`, `tools/get_roms.py`, `tools/k2emu/main.cpp`, `tests/k2_firmware.h`, `tests/test_machine.cpp`, `tests/test_firmware.cpp`, `tests/test_calvin.cpp`, `../decode/NOTES.md`. Add this plan as `docs/2026-12-24-os387-disks-release-plan.md`.

**Interfaces, produced:**

```cpp
static constexpr size_t Machine::kSampleWords = 32u << 20;            // 64 MB
std::vector<uint8_t> Machine::ram() const;   // 256 KB + 8 KB as before; then the 768 KB of P/RAM, only if any byte of it is not 0
bool Machine::setRam(const std::vector<uint8_t>&);                    // takes both sizes; the short one clears P/RAM
int16_t* Machine::samples();                                          // sample RAM
uint32_t Machine::sampleWrites() const;                               // counts CPU writes to it; atomic
Calvin(std::vector<int16_t> rom, const int16_t* ram, size_t ramWords);
```

`get_roms.py` also writes `eng387_hi.bin` and `eng387_lo.bin`. `kRomNames` gets `eng387_hi`, `eng387_lo`. `loadRoms(dir, os = "1.0C")` and `k2emu --os 3.87C` choose the pair. In tests, `savedRam()` gets a twin `savedRam387()`.

- [ ] **Step 1: Write the failing tests**
  - `machine_latch_only_sets_swap`: `$30` then `$00` to `$7E0001`: block 0 is still RAM; after `powerOn()` it is ROM.
  - `machine_setup_repeats`: `$200000`, `$240000`, `$280000`, `$2C0000` and `$2FFFFF` read the setup ROM modulo 256 KB.
  - `machine_pram`: bytes at `$400000` and `$4BFFFF` keep what is written while the CPU registers are elsewhere; `$4C0000` doesn't; with the registers at `$400000`, they win. `ram().size()` is 270336 while P/RAM is all 0, else 1056768; both sizes load back.
  - `machine_sample_ram`: latch `$F8`, `$1234` written to `$800000`; seen at `samples()[0]` only; latch `$FF`, `$FFFBFE` is the last address below the CPU registers that reaches it. Byte writes change one byte. Latch `$F4` reads sample ROM word 0; writes there do nothing.
  - `calvin_plays_ram`: a voice with start `$2000000` plays the words put into RAM; a loop across the end of RAM is silent, as one across the end of ROM is now.
  - `fw387_reaches_program_page`: from blank memory, enter, at most 75 s of machine time: screen row 4 contains `1 3rd World Order`; two runs give the same memory.
  - `fw387_options`: Master page shows `Samples:65536K` and `Memory:761K`.
  - `fw387_warm_start`: from saved memory the program page is back within 3 s, and one note has a peak between 0.05 and 2.
  - `rom_id_387`: both new files are named by content; `rom_id` tests of stage 4 stay as they are.
- [ ] **Step 2:** Run. Expected: names missing, then these fail.
- [ ] **Step 3: Implement.** Latch: `latch_ = v | (latch_ & 0x10)`. `$7C0002` and `$7C0003` read `$FF`. Sample RAM is allocated in `create()`, untouched pages cost nothing.
- [ ] **Step 4:** Run everything on both compilers, `check_k2emu.py`, and `cmp` of v1.0C's memory after a hard reset before and after this task. Expected: 0 failed, no warnings, equal memory, and the 196 old tests unchanged.
- [ ] **Step 5:** `NOTES.md`: "OS v3.87C", split into proven, inferred, open. Commit: `feat: OS v3.87C, P/RAM and sample RAM`

### Task 2: Stage 3's checks again, on v3.87C

**Files:** Modify `tests/check_programs.py`, `../decode/compare_os.py`, `../decode/check_sleep.py`, `../decode/NOTES.md`. Fix what they find in `src/`, each with a test that failed first.

**Interfaces, consumed:** Task 1's `--os`.

- [ ] **Step 1:** `check_programs.py --os 3.87C`: all 199 programs sound and fall silent within 20 s after the last key-up.
- [ ] **Step 2:** `compare_os.py all KEY sound --os 3.87C` at keys 48, 60, 72, against Python's v12ts bank. The table addresses it needs in v3.87C are found by searching the v1.0C byte patterns, and are printed. Expected: as for v1.0C, 194 of 199 equal; every other program is explained in `NOTES.md` as a difference of the OS, or fixed.
- [ ] **Step 3:** Speed with 24 voices and effects, with the `speed` check. Expected: at most 25 % of a core. `check_sleep.py` on 20 programs: no note start differs by more than on v1.0C (2.8 dB).
- [ ] **Step 4:** For 12 programs with a recording in `demos/`, write one listening file: recording, then ours, same notes and the same loudness, to `../decode/stage5_recordings.wav`, with a list of times. These are the first direct comparisons of the OS's own playing with a real K2000.
- [ ] **Step 5:** Commit: `test: v3.87C plays all programs`. **Send the user the listening file and go on without waiting.**

### Task 3: Sector port, images, floppy

**Files:** Create `src/k2/sector_port.h`, `src/k2/fdc.{h,cpp}`, `src/app/image.{h,cpp}`, `tests/disk_host.h`, `tests/test_disk.cpp`. Modify `src/k2/machine.{h,cpp}`, `src/k2/tmp68301.{h,cpp}` (external interrupt 0), `tools/k2emu/main.cpp`, `tests/test_firmware.cpp`, `CMakeLists.txt`.

**Interfaces, produced:**

```cpp
namespace k2 {
class SectorPort {                                   // one a drive; 512-byte sectors, moved in runs of up to 64
public:
    static constexpr int kSector = 512, kRun = 64;
    // Audio thread:
    void read(uint32_t medium, uint32_t sector);     // asks for the run that starts there
    void write(uint32_t medium, uint32_t sector, const uint8_t* data);      // one sector
    enum class State { Waiting, Done, Failed };
    State state() const;                             // of the last request
    const uint8_t* data(uint32_t sector) const;      // null when the run doesn't hold it
    // Worker thread:
    struct Request { bool write; uint32_t medium, sector; const uint8_t* data; };
    bool pending(Request&) const;
    void reply(bool good, const uint8_t* data = nullptr, int sectors = 0);
};
struct Medium { uint32_t id = 0, sectors = 0; bool readOnly = false, cd = false; };  // id 0: empty; a new id for every insert
class Fdc { public: void insert(const Medium&); void write(uint8_t); uint8_t status(); uint8_t read(); bool irq() const; };
enum class Drive { Floppy, Scsi0, Scsi1 };
void Machine::insert(Drive, const Medium&);          // between two render() calls
SectorPort& Machine::port(Drive);
}
namespace k2::app {
struct Layout { uint32_t sectors = 0, stride = 0, skip = 0; };          // where the data is in the file
bool imageLayout(uint64_t bytes, bool cd, Layout&, std::string& err);   // 737280 / 1474560: floppies; raw 2048 or 2352 CD; hard disks: any multiple of 512
struct DosFile { std::string name; std::vector<uint8_t> data; };
std::vector<uint8_t> dosDisk(const std::vector<DosFile>&, uint32_t minSectors, std::string& err);  // 1440 or 2880: FAT12 floppy; else FAT16
}
```

The FAT16 disk has the Gigapack CD's layout: no partition table, OEM name `KMSI`, 512-byte sectors, 512 root entries. Names are shortened to 8.3 capitals; equal names get `~1`, `~2`.

- [ ] **Step 1: Write the failing tests**
  - `port_*`: a stale reply is refused; a reply after an exchange of disks is refused; 1 000 000 requests between two threads arrive right (also under ThreadSanitizer).
  - `dos_disk`: 0, 1 and 300 files, one of 1 455 616 bytes on a 1.44M floppy; a small FAT reader in the test gets every byte back. Too much data gives an error with the size. `Ünïcode long name.krz` and two names equal after shortening.
  - `fdc_*`: specify, recalibrate, seek with interrupt and sense interrupt, read ID, a read over two sectors and to the end of a track, write, format; no disk; write-protected; a disk pulled out during a read ends it with "not ready"; a failed port gives a data error.
  - `fw387_floppy_load`: a 1.44M disk made from three K2FARM-like files that the test makes itself: Disk page, Load shows their names.
  - `fw387_floppy_save`: format an empty image, save a renamed program, power off, erase the memory, load it back: same name and same bytes in the object.
- [ ] **Step 2:** Run. Expected: fail.
- [ ] **Step 3: Implement.** Take the command side of TS Reborn's `fdc.cpp`; its Ensoniq sector numbers become 1 to 9 or 18, and data comes through the port, with status "busy, no byte yet" while it waits. First read how `$1114D0`-`$1114EC` and `$111200`-`$111330` use `$760001`, `$740001` and the interrupt; record it in `NOTES.md`. If the OS expects a terminal count, `$760001` gives it.
- [ ] **Step 4:** Load `K2FACT` `DEMOS1.KRZ` with `k2emu --floppy` on **both** OS versions, start a song, record 20 s: not silent, several channels play.
- [ ] **Step 5:** Everything on both compilers, `test_disk` with the sanitizers. Commit: `feat: floppy drive`

### Task 4: SCSI

**Files:** Create `src/k2/scsi.{h,cpp}`, `tests/test_scsi.cpp`. Modify `src/k2/machine.{h,cpp}`, `tools/k2emu/main.cpp`, `tests/test_firmware.cpp`.

**Interfaces, consumed:** Task 3's port and `Medium`. **Produced:**

```cpp
class Scsi {  // a 5380 with disks at IDs 0 and 1; the K2000 is ID 6
public:
    Scsi(SectorPort& id0, SectorPort& id1);
    void insert(int id, const Medium&);
    uint8_t read(int reg);  void write(int reg, uint8_t v);   // reg 0..7
    uint8_t dmaRead();      void dmaWrite(uint8_t v);
};
```

Commands: TEST UNIT READY, REQUEST SENSE, INQUIRY, READ CAPACITY, READ and WRITE (6 and 10), MODE SENSE and SELECT, START STOP, FORMAT UNIT; others give "illegal request". A CD answers as type 5 with 512-byte blocks. IDs without a disk image don't answer the selection.

- [ ] **Step 1: Write the failing tests**
  - `scsi_*`: arbitration and selection as `$5BE2`-`$5C60` (v1.0C) do them; no answer from an empty ID; each command's bytes and phases; a read over two runs of the port; DRQ stays low while the port waits; a disk changed gives one UNIT ATTENTION; a write to a read-only disk fails with sense 7; bus reset in every phase.
  - `fw387_scsi_load`: a FAT16 disk from `dosDisk` at SCSI 1 shows its files on the Load page.
  - `fw387_scsi_save`: "New hard disk" (32 MB, empty), save, load back.
  - `fw387_scsi_missing_sectors`: an image cut short: the OS shows an error and the program page still works.
- [ ] **Step 2:** Run. Expected: fail.
- [ ] **Step 3: Implement,** from the OS's own code and the 5380's published register set.
- [ ] **Step 4:** By hand with `k2emu`: the Gigapack CD's directory opens at SCSI 0 (unpacked to the scratch folder, 685 MB); one file from it loads. Load times of a 1.4 MB file from floppy and SCSI go in `NOTES.md`.
- [ ] **Step 5:** Both compilers, sanitizers on `test_scsi`. Commit: `feat: SCSI disks and CD-ROMs`

### Task 5: The user's own sounds

**Files:** Modify `src/k2/machine.cpp`, `src/calvin/calvin.cpp`, `src/app/engine.{h,cpp}` where the checks show a need; `tests/test_firmware.cpp`, `tests/test_app.cpp`. Create `tests/check_files.py`.

**Interfaces, produced** (in `Engine`): `static std::unique_ptr<Engine> create(const Roms&, const std::vector<uint8_t>& ram, const std::vector<int16_t>& samples, std::string& err);` The samples go in after the OS has reached its program page; an empty vector leaves the RAM blank.

- [ ] **Step 1:** `check_files.py`: each of the 49 files in `discs/moog1.kr1` and the 19 of `K2KFARM` is loaded into an empty K2000 from a virtual disk, and its first program played for 2 s, four at a time. Expected: every file loads or the OS names a reason; every file with samples sounds. The table goes to `../decode/stage5_files.txt`.
- [ ] **Step 2: Test first:** `fw387_samples_survive`: make a small sample file in the test, load it, play a note; take `ram()` and the used samples; new engine from both; same note. Expected: equal sound, bit for bit. If the OS itself refuses the samples after a start, read why. If the OS can't be made to accept them unpatched, **stop and ask the user**: load them again by hand, or save the whole machine's state instead.
- [ ] **Step 3:** Voices that play from RAM while the OS writes there, and a sample deleted while it plays: no crash, clean under the sanitizers.
- [ ] **Step 4:** Demo songs: play K2FACT songs on v3.87C, 30 s each, to `../decode/stage5_songs.wav`. Where the same song is among the recordings in `demos/` (not checked yet), the recording goes before ours. Four sample files go to `../decode/stage5_user_sounds.wav`.
- [ ] **Step 5:** Commit: `feat: user samples`. **Stop: the user listens to both files before the app work goes on.**

### Task 6: The app

**Files:** Create `app/source/Drives.{h,cpp}`. Modify `app/source/Processor.*`, `Panel.*`, `Settings.*`, `app/CMakeLists.txt` (version 1.0.0), `app/tests/app_tests.cpp`, `README.md`.

**Interfaces, produced:**

```cpp
class Drives : private juce::Thread {                // owns the files; answers the three ports
public:
    bool insert(k2::Drive, const juce::File&, juce::String& err);                 // image, .iso, .cue
    bool insertFiles(const juce::Array<juce::File>&, juce::String& err);          // or folders: a disk at SCSI 1
    bool createEmpty(k2::Drive, const juce::File&, juce::String& err);            // never over an existing file
    void eject(k2::Drive);
    juce::String text(k2::Drive) const;              // file name, "3 files", or empty; with "(read only)"
    juce::var toState() const;  void fromState(const juce::var&);                 // paths
};
```

- [ ] **Step 1: Write the failing tests** (`app_` checks, no window)
  - `app_old_project`: a state saved by the stage 4 build (made in the test from its known fields) opens as v1.0C with its memory, with and without v3.87C ROMs; without v1.0C ROMs its memory survives saving again.
  - `app_os_choice`: new instance with both pairs: v3.87C; with one pair: that one; switching there and back keeps both standalone memories.
  - `app_drives`: insert, load through the OS, eject; missing file named in the message and kept in the project; read-only file; an image open in another program; the same image in two instances: the second gets it read only.
  - `app_drop_files`: three files and a folder; a `.wav` among them is left out and named.
  - `app_samples_in_project`: samples come back after save and reopen; a project without samples grows by under 1 KB; a second save without changes reuses the packed samples.
  - `app_no_late_blocks`: 24 voices and a 1.4 MB load at 128 frames: longest block under the time allowed; the no-allocation check covers all three ports.
  - `app_offline_render_waits`: a load during an offline render ends after the same machine time in two runs, within 100 ms.
  - Panel painted into an image: floppy slot, two SCSI slots, OS name.
- [ ] **Step 2:** Run. Expected: fail.
- [ ] **Step 3: Implement.** The worker looks at the ports every millisecond while a disk is in, and sleeps otherwise. Sample RAM is copied in pieces of 1 MB, each under the engine lock, and again if `sampleWrites()` moved, at most three times. In an offline render, `processBlock` may wait for the worker, up to 1 s for each request. Slots are clicked for a menu: Open, New, Eject. The missing-ROM message names the files for both OS versions (a stage 4 leftover).
- [ ] **Step 4:** All app checks, all tests, both compilers; `speed`. Commit: `feat: OS choice and disk drives in the app`

### Task 7: Release folders, Windows and Linux

**Files:** Create `tools/dist.ps1`, `tools/dist.sh`, `CHANGELOG.md`, `docs/guide.md`. Modify `README.md`, `app/CMakeLists.txt`, `.gitignore` (`dist/`, `build-dist*/`).

- [ ] **Step 1:** `app_tests` build and pass on Linux (WSL). `app_linux_vst3_loads` loads the built VST3 through JUCE's host, as the Windows check does.
- [ ] **Step 2:** Both scripts, after TS Reborn's, without its ROM part. Contents: the app, the VST3, README with the panel picture, guide, changelog, licence, `get_roms.py`. Windows links the C++ runtime statically; Linux links libstdc++ statically.
- [ ] **Step 3: Check each archive, unpacked in an empty folder:** no file has the size and hash of a known ROM; the VST3 loads from there; `ldd` and `dumpbin /dependents` list system libraries only.
- [ ] **Step 4:** Guide: ROM files, first start, OS choice, loading files, saving, what differs from a real K2000. Commit: `feat: release folders`

### Task 8: Review and hand-over

- [ ] **Step 1:** Everything again: both compilers, sanitizers, app checks on Windows and Linux, 199 programs on both OS versions, `check_files.py`, `speed`.
- [ ] **Step 2:** One independent review of the whole branch, with the Review Focus list. Critical and important findings are fixed in one pass, each with a test that failed first.
- [ ] **Step 3:** Update the design doc (both copies), `NOTES.md` and the ledger. Commit: `docs: stage 5 report`
- [ ] **Step 4: Hand over.** The user tries: v3.87C in the standalone and FL Studio; an old project; dropping `.KRZ` files; a demo song; saving to a new floppy; the Gigapack CD; a project with their own samples, closed and reopened. Merge and any publishing only on their word.
