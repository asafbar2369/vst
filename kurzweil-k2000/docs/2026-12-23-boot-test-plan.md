# K2000 Boot Test Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** OS v1.0C boots headless on emulated hardware to its program page and answers a button press.

**Architecture:** The 68000 core from TS Reborn runs the unmodified OS. A `Machine` joins it to small device classes: 68301 peripherals, LCD controller, scanner imitation, and sound chips that only store and log. A command-line tool, `k2emu`, runs it, presses buttons and prints the screen.

**Tech Stack:** C++17, CMake, no libraries. MSVC x64 and GCC x64 under WSL. JUCE is not used in this stage.

**Spec:** `docs/2026-12-23-k2000-emulator-design.md`, stage 1

## Global Constraints

- Repository: `kurzweil-k2000-reborn`, AGPLv3. Nothing is pushed anywhere.
- The TS Reborn project folder is read only.
- The OS runs unmodified, from ROM files the user has. No patched bytes, no skipped code, no forced PC.
- ROMs, manuals, disassembly listings and recordings never enter git.
- `src/` has no file access, no OS calls and no JUCE. Files are read by `tools/` and `tests/`.
- After construction, `Machine::run` allocates nothing.
- Builds with MSVC x64 and with GCC under WSL.
- MAME is never copied from.
- No attribution lines in commit messages.
- Each finding goes in `decode/NOTES.md` as proven, inferred or open, with its ROM offset.
- Ask the user before downloading anything.

## Review Focus

1. ROM files missing or the wrong size: a message naming the file, no crash. (Task 5)
2. A battery RAM file of the wrong size: refused with a message, never loaded in part. (Task 7)
3. A button pressed before the OS is listening: later presses still work. (Task 7)
4. The screen address set past the end of display memory: it wraps, no out-of-range access. (Task 3)
5. The same run in small or large time slices: identical result. (Task 5)

## Known facts the tasks rely on

ROM offsets are in the interleaved v1.0C engine image (HI file = even bytes). OS address = offset + `$100000`.
The disassembly is `dis_1.0C.txt` in the session scratchpad; `tools/m68k_dis` (Task 1) can make it again.

| Fact | Evidence |
|---|---|
| CPU clock 16 MHz: count 1000 on a clock/16 timer is the OS's 1 ms tick; 20 of them make the 20 ms tick | `$1236`, `$3A02`, `$3A20` |
| Start: `$7E0001` = `$20`; reads `$120000`; if that is not `PRAM`, jumps to the HARD RESET menu at `$76000`; copies code to `$100000`; writes `$30` = swap; jumps to `$1002B0` | `$0`-`$C6` |
| Bit 4 of `$7E0001` is the swap bit. The other bits switch banks for the SCSI and floppy code and are only logged for now | `$18`, `$B8`, `$5D8E` |
| 68301 registers start at `$FFFC00`. A word written to offset `$0C` moves them: base = word << 8 | `$6C`-`$74` |
| Interrupt vector base `$40` (offset `$9B`). Timers 0-2 -> vectors `$44`-`$46`. Serial 0 -> `$48` error, `$49` receive, `$4A` transmit. Serial 1 -> `$4C`, `$4D`, `$4E`. External 0-2 -> `$40`-`$42` | `$11E0`, `$121A`-`$13B0` |
| Level = low 3 bits of a byte: external 0-2 at `$81/$83/$85`, serial 0-2 at `$87/$89/$8B`, parallel `$8D`, timers 0-2 at `$8F/$91/$93` | `$11B0`-`$11D8` |
| Mask word at `$94`, 1 = masked: bits 0-2 external, 4-6 serial, 7 parallel, 8-10 timers. The OS writes `$FCCB` and never writes the pending or in-service registers | `$11E8` |
| Timer n at `$200 + $20*n`: control at +0 (bits 13-10 = prescaler as a power of two; bit 2 = interrupt enable), limit at +4 | `$1226`, `$1246`, `$78948` |
| Serial n at `$180 + $10*n`: mode +1, command +3, baud +5, status +7 (bit 0 transmit ready, 1 received, 2 transmitter empty), data +9. Command `$14` = receive only, `$15` = also transmit interrupts. Prescaler at `$18D` | `$76FDC`, `$1324`, `$2118` |
| Serial 0 = MIDI. Serial 1 = scanner; its output also carries the effects unit's SysEx | `$1E9E`, `$2F472`, `$1562` |
| 31,250 baud = 512 CPU clocks per bit, 5,120 per byte | 16 MHz / 16 / 4 / 8 |
| Scanner to OS: `91 bb 7F` button down, `81 bb 00` up, `D1 nn 7F` / `D1 nn 00` wheel up / down, `90/80` keys, `D0` pressure, `B1 14 vv` battery, `B1 15 vv` scanner version | `$B2E2`-`$B332`, `$77026` |
| The OS prints "Waiting for keyscanner..." and waits for a version other than 0. Above `$11` it is accepted as current. Real units report `$14` | `$1CF66`-`$1CF9A`, manual 4.16.2 |
| Battery byte: volts in the high digit, tenths in the low one. Below `$35` gives a warning; `$45` is a healthy value | `$1CFBC`, manual 4.16.1 |
| OS to scanner at start: `D2 00`, `B1 03 00`, `B1 03 7F` | `$155C`-`$1584` |
| Sound chips: the OS first waits until bit 6 of the word at `$5F0402` is 1 | `$435AC` |
| LCD: 240x64, text home `$1000`, 40 columns, graphics home `$0000`, 40 bytes per row. Character code = ASCII - `$20` | `$23E6`, `$7652C`, `$76490` |
| Button code `$0D` selects in the HARD RESET menu, where the first item is HARD RESET | `$7718C` |

The project has no TMP68301 or T6963C datasheet. The table covers what the OS uses. If a gap blocks a task,
ask the user for permission to download that datasheet, naming the source and size.

---

### Task 1: Repository with the tested CPU core

**Files:**
- Create: `reborn/CMakeLists.txt`, `reborn/.gitignore`, `reborn/LICENSE`, `reborn/README.md`, `reborn/tests/main.cpp`, `reborn/tests/CMakeLists.txt`, `reborn/tools/get_roms.py`, `reborn/tools/m68k_dis/main.cpp`
- Copy unchanged from TS Reborn: `src/m68k/`, `src/common/bits.h`, `tests/check.h`, `tests/m68k_test_bus.h`, `tests/test_m68k_*.cpp`, `tests/data/m68k_harte_sample.json`, `tests/data/m68k_harte_sample.m68t`, `tools/m68k_harte/`
- Copy: the design and this plan to `reborn/docs/`

**Interfaces:**
- Produces: libraries `ens_common`, `ens_m68k`; executable `k2_tests [name-filter]` (exit code = failures > 0); `reborn/roms/` holding `eng_hi.bin`, `eng_lo.bin` (512 KB each), `su_hi.bin`, `su_lo.bin` (128 KB each), `lcd_font.bin` (1 KB); CMake variable `K2_ROM_DIR`, default `<source>/roms`.

- [ ] **Step 1:** `git init` in `reborn`. `.gitignore`: `build*/`, `roms/`, `testdata/`, `*.wav`, `*.nv`, `*.log`, `__pycache__/`. License text from TS Reborn. The README says in ten lines what this is, how to build, and that ROMs aren't included.
- [ ] **Step 2:** Copy the listed files. Check with `diff -r` that `src/m68k` is byte-identical.
- [ ] **Step 3:** Write the CMake files after TS Reborn's: C++17, no extensions, `/W4` or `-Wall -Wextra`, `enable_testing()`.
- [ ] **Step 4:** Write `get_roms.py`, standard library only. It takes the research `roms` folder as its argument and writes the five files. Sources: `Kurzweil_K2000_v1.0_Calvin.zip`, `k2000/*su_hi*v12ts*`, `k2000/*su_lo*v12ts*`, `lm24014w_0101.bin`. It asserts that the MD5 of the interleaved engine image starts `a74c772b` and that of the setup image `25c69a33`.
- [ ] **Step 5:** Write `m68k_dis`: `m68k_dis <hi> <lo> <start> <end>`, hex offsets, one line per instruction through `ens::m68k::disassemble`. Check: `m68k_dis roms/eng_hi.bin roms/eng_lo.bin 435ac 435b8` prints a `move.w` from `$5f0402`, a `btst` of bit 6 and a `beq` back to `$435ac`.
- [ ] **Step 6:** Build and test on both compilers, at the same time.

```
cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64 && cmake --build build-msvc --config Release
build-msvc\Release\k2_tests.exe
wsl -d Ubuntu -- bash -c "cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-linux && build-linux/k2_tests"
```

Expected: all copied CPU tests pass on both. The full Tom Harte data is not on this computer, so `m68k_harte` reports a skip. The identical copy carries over TS Reborn's result.
- [ ] **Step 7:** Commit: `feat: repository with the 68000 core`

---

### Task 2: 68301 peripherals

**Files:** Create `src/k2/tmp68301.h`, `src/k2/tmp68301.cpp`, `tests/test_tmp68301.cpp`; modify both CMake files.

**Interfaces:**
- Produces, in namespace `k2`:

```cpp
class Tmp68301 {
public:
    void reset();
    uint32_t base() const;                     // 0xFFFC00 after reset; from the word at offset 0x0C later
    uint8_t read8(uint32_t offset);            // offset 0..0x3FF from base
    void write8(uint32_t offset, uint8_t v);
    uint16_t read16(uint32_t offset);
    void write16(uint32_t offset, uint16_t v);
    void advance(int clocks);                  // timers and serial shifting
    int clocksToEvent() const;                 // clocks until the next timer or serial event
    int ipl() const;                           // highest enabled pending level, 0..7
    int acknowledge(int level);                // vector; clears that source's pending bit
    void setExternal(int n, bool active);      // n 0..2
    bool receive(int channel, uint8_t byte);   // false while the last byte is unread
    bool transmitted(int& channel, uint8_t& byte);  // takes one finished byte
    uint16_t portIn = 0xFFFF;                  // parallel inputs
};
```

- [ ] **Step 1: Write the failing tests.** Each sets registers exactly as the OS does:

```cpp
TEST(t301_base_moves)      // write16(0x0C, 0x4000) -> base() == 0x400000
TEST(t301_timer1_is_1ms)   // vector base 0x40, level 1, mask 0xFCCB, limit 1000, control 0x1095:
                           // after 15999 clocks ipl()==0; after 16000 ipl()==1, acknowledge(1)==0x45, ipl()==0;
                           // fires again 16000 clocks later
TEST(t301_timer_polled)    // control 0x1091: never raises ipl()
TEST(t301_masked_pending)  // masked source: ipl()==0; unmasking raises it, not lost
TEST(t301_priority)        // timer 1 (level 1) and serial 1 receive (level 5) pending: ipl()==5, acknowledge(5)==0x4D, then ipl()==1
TEST(t301_receive)         // channel 1, command 0x14: receive(1,0x91) true, status bit 1 set, second receive() false;
                           // read8(0x199)==0x91 clears bit 1
TEST(t301_transmit)        // channel 1, command 0x15: vector 0x4E while the data register is free;
                           // write 0xD2: transmitted() false before 5120 clocks, then channel 1 and 0xD2
TEST(t301_advance_split)   // one advance(100000) and a hundred advance(1000) leave the same ipl() and timer counters
```

- [ ] **Step 2:** Run `k2_tests t301`. Expected: build failure, class missing.
- [ ] **Step 3:** Implement. Unlisted registers store and return what was written. Transmit has one holding byte plus the shifting one. The transmit interrupt is pending again each time the holding byte becomes free while command bit 0 is set.
- [ ] **Step 4:** Run `k2_tests t301`. Expected: all pass, on both compilers.
- [ ] **Step 5:** Commit: `feat: 68301 timers, interrupts and serial ports`

---

### Task 3: LCD controller

**Files:** Create `src/k2/lcd.h`, `src/k2/lcd.cpp`, `tests/test_lcd.cpp`; modify both CMake files.

**Interfaces:**
- Produces:

```cpp
class Lcd {   // T6963C with 240 x 64 pixels; 8 KB of memory, addresses wrap
public:
    explicit Lcd(const std::array<uint8_t, 1024>& font);  // 128 characters x 8 rows, bits 4..0 = pixels
    void reset();
    uint8_t status() const;              // 0x0B: always ready (bits 0, 1, 3)
    void command(uint8_t c);
    void writeData(uint8_t v);
    uint8_t readData();
    std::string line(int row) const;     // text row 0..7 as 40 ASCII characters
    bool pixel(int x, int y) const;      // text and graphics combined as the mode says
};
```

The OS uses commands `$21` cursor, `$24` address, `$40`-`$43` homes and widths, `$80`-`$83` combine mode, `$9x` text/graphics/cursor on, `$A0` cursor shape, `$B0`/`$B1`/`$B2` automatic write/read/off, `$C0`-`$C5` single data write/read (up, down, unchanged address). Operands arrive before the command: low byte, then high byte.

- [ ] **Step 1: Write the failing tests:**

```cpp
TEST(lcd_text)        // homes as the OS sets them, address 0x1000, 0xB0, bytes "HARD" - 0x20, 0xB2 -> line(0) starts "HARD"
TEST(lcd_row_two)     // address 0x1028 writes to line(1)
TEST(lcd_read_back)   // write with 0xC0, set the address again, 0xC1 -> readData() returns the byte
TEST(lcd_graphics)    // graphics home 0, byte 0x20 at address 0 -> pixel(0,0) set, pixel(1,0) clear (6 pixels per byte)
TEST(lcd_mode)        // text on, graphics off (0x94): graphics pixels don't show; 0x9C shows both
TEST(lcd_wraps)       // address 0xFFFF, automatic write of 10,000 bytes: no fault, address wrapped
```

- [ ] **Step 2:** Run `k2_tests lcd`. Expected: build failure.
- [ ] **Step 3:** Implement. Unknown commands go to a counter the machine can log.
- [ ] **Step 4:** Run `k2_tests lcd`. Expected: all pass, both compilers.
- [ ] **Step 5:** Commit: `feat: LCD controller`

---

### Task 4: Scanner imitation

**Files:** Create `src/k2/scanner.h`, `src/k2/scanner.cpp`, `tests/test_scanner.cpp`; modify both CMake files.

**Interfaces:**
- Produces:

```cpp
class Scanner {
public:
    void reset();                        // queues B1 14 45, then B1 15 14
    void button(uint8_t code, bool down);// 91 code 7F / 81 code 00
    void wheel(int clicks);              // per click: D1 00 7F up, D1 00 00 down
    void key(uint8_t note, uint8_t vel); // 90 note vel; velocity 0 sends 80 note 40
    bool next(uint8_t& byte);            // next byte for the OS
    void fromOs(uint8_t byte);           // stored in a 4096-byte ring, SysEx included
    std::vector<uint8_t> heard() const;  // for tests and the tool
};
```

The queue is a fixed 1024-byte ring. A message that doesn't fit is dropped whole, never cut.

- [ ] **Step 1: Write the failing tests:** `scanner_power_up` (the six bytes in that order, then `next` is false), `scanner_button` (`91 0D 7F 81 0D 00`), `scanner_wheel` (`wheel(-2)` gives two down messages), `scanner_full` (400 button messages: every message that comes out is complete).
- [ ] **Step 2:** Run `k2_tests scanner`. Expected: build failure.
- [ ] **Step 3:** Implement.
- [ ] **Step 4:** Run `k2_tests scanner`. Expected: all pass, both compilers.
- [ ] **Step 5:** Commit: `feat: scanner imitation`

---

### Task 5: The machine and `k2emu`

**Files:** Create `src/k2/machine.h`, `src/k2/machine.cpp`, `tools/k2emu/main.cpp`, `tests/k2_firmware.h`, `tests/test_machine.cpp`; modify both CMake files.

**Interfaces:**
- Consumes: Tasks 1-4.
- Produces:

```cpp
struct Roms { std::vector<uint8_t> engHi, engLo, setupHi, setupLo, font; };
struct BusEvent { uint64_t cycle; uint32_t pc, addr; uint16_t value; uint8_t size; bool write; };

class Machine : public ens::m68k::Bus {
public:
    static std::unique_ptr<Machine> create(const Roms&, std::string& err);  // names the wrong file
    void powerOn();                       // keeps battery RAM
    void run(uint64_t clocks);            // whole instructions; the overshoot counts toward the next call
    uint64_t clocks() const;
    std::string screen() const;           // 8 lines of 40 characters
    const std::vector<uint8_t>& ram() const;
    bool setRam(const std::vector<uint8_t>&);   // false on a wrong size
    Scanner scanner; Lcd lcd;
    ens::m68k::Cpu cpu;
    std::function<void(const BusEvent&)> onDevice;  // every access outside ROM and RAM
};
```

Memory map: unswapped, engine ROM at `$000000` and RAM at `$100000`; swapped, RAM at `$000000` and engine ROM at `$100000`. Setup ROM at `$280000`. RAM is 256 KB, repeating within its block. This is a starting value; the OS's own size check decides.

Stand-ins: `$5F0402` reads with bit 6 set; the other `$5Fxxxx`, `$600000`-`$6003FF` and `$680000`-`$6803FF` words read back what was written; floppy status reads `$80`; SCSI, `$740001`, `$760001` and `$7C0000` read 0; any other address reads `$FFFF`. All go through `onDevice`.

`k2emu` options, handled in order given: `--roms DIR`, `--ram-in FILE`, `--ram-out FILE`, `--run MS`, `--press HEX` (100 ms down, then 200 ms), `--wheel N`, `--screen`, `--log FILE` (device accesses, one per line), `--where` (the ten most-run PCs of the last second).

- [ ] **Step 1: Write the failing tests:**

```cpp
TEST(machine_rejects_short_rom)   // engLo one byte short: create() is null and err contains "eng_lo"
TEST(machine_map_and_swap)        // read32(0) is 0x00020000 (initial stack); write 0x1234 at 0x100000;
                                  // after write8(0x7E0001, 0x30): 0x1234 at 0 and ROM at 0x100000
TEST(machine_setup_rom)           // read32(0x280000) == 0x53524F4D
TEST(machine_ram_size)            // setRam with one byte less returns false and changes nothing
TEST(machine_same_in_any_slices)  // 2 s of OS in one run() and in pieces of 160 clocks: equal clocks, RAM and screen
```

- [ ] **Step 2:** Run `k2_tests machine`. Expected: build failure.
- [ ] **Step 3:** Implement. After every instruction, advance the 68301 by the clocks used and set the CPU's interrupt level. Offer a scanner byte only when `receive` accepts it and at least 5,120 clocks after the last one.
- [ ] **Step 4:** Run `k2_tests machine`. Expected: all pass, both compilers. Tests that need ROMs print `skip` when `roms/` is missing.
- [ ] **Step 5:** Commit: `feat: machine and k2emu`

---

### Task 6: First sign of life, the HARD RESET menu

**Files:** Create `tests/test_firmware.cpp`; modify whichever device the evidence points to; modify `../decode/NOTES.md`.

- [ ] **Step 1: Write the failing test:**

```cpp
TEST(fw_blank_ram_shows_hard_reset)  // blank RAM, powerOn, 10 s: screen() contains "HARD RESET", "CANCEL" and "DIAGNOSTICS"
```

- [ ] **Step 2:** Run it, then `k2emu --roms roms --run 10000 --screen --where --log boot.log`. The code before the menu is `$0`-`$92` and `$76000`-`$760A4`; it uses only the LCD, serial 1 polling, the timers and a delay loop.
- [ ] **Step 3:** For each stop, find the loop with `--where`, read it with `m68k_dis`, name the condition it waits for, and correct the device. One cause per change. Each correction gets a case in that device's test file and a line in `NOTES.md`.
- [ ] **Step 4:** Run `k2_tests`. Expected: all pass, both compilers.
- [ ] **Step 5:** Send the user the printed screen. Commit: `feat: OS reaches the HARD RESET menu`

---

### Task 7: Boot to the program page

**Files:** Modify `tests/test_firmware.cpp`, the devices as needed, `tools/k2emu/main.cpp`, `../decode/NOTES.md`.

- [ ] **Step 1: Write the failing tests:**

```cpp
TEST(fw_boots_to_program_page)  // press 0x0D in the menu, run at most 180 s of machine time: screen() holds the name of a
                                // factory program from the setup ROM (search the ROM's names, don't type one in)
TEST(fw_two_boots_identical)    // two such boots: equal clocks, RAM and screen
TEST(fw_second_power_on)        // powerOn again with that RAM: program page without the HARD RESET menu
TEST(fw_early_button)           // a button at 100 ms after power-on, then the normal sequence: still reaches the page
```

- [ ] **Step 2:** Run `k2_tests fw`. Expected: the new ones fail.
- [ ] **Step 3:** Work through the stops as in Task 6, in the order the OS shows its messages: "Initializing all memory", "Initializing effects", "Welcome to the K2000!", "Waiting for keyscanner...", program page. Known waits: `$5F0402` bit 6, the scanner version, the 1 ms timer, serial 1 transmit.
- [ ] **Step 4:** If the screen shows only the default program, look at how `$3F260` is used and whether the setup ROM's header is accepted. If the OS refuses this ROM, try the K2000R setup v1.0 pair (512 KB; `$80000` holds a second header), and tell the user which one works.
- [ ] **Step 5: No-go rule.** If one stop is still unexplained after reading its code, the diagnostics, OS v3.87C's version of the same code and the manual, stop. Write down what is known and what the OS waits for, and take it to the user with the choice between more digging and approach B. Don't force the OS past it.
- [ ] **Step 6:** `--ram-in` with a wrong size prints the expected and actual size and exits with code 1. Check it by hand.
- [ ] **Step 7:** Run `k2_tests`. Expected: all pass, both compilers. Commit: `feat: OS v1.0C boots to the program page`

---

### Task 8: Buttons, wheel, and the report

**Files:** Create `src/k2/buttons.h`; modify `tests/test_firmware.cpp`, `tools/k2emu/main.cpp`, `../decode/NOTES.md`, `docs/2026-12-23-k2000-emulator-design.md`, `README.md`.

**Interfaces:**
- Produces: `enum class Button : uint8_t` with the OS code of every button identified, using the panel's own labels (`Program`, `Setup`, `Edit`, `Exit`, `Enter`, `Plus`, `Minus`, ...). `k2emu --press` accepts the names too.

- [ ] **Step 1:** Find the codes. From the saved program-page RAM, press each code `$00`-`$3F` in a fresh machine and record how the screen changes. The panel has 38 buttons (manual 5.1.1.4). Codes with no visible effect are listed as unknown, not guessed.
- [ ] **Step 2: Write the failing tests:**

```cpp
TEST(fw_plus_changes_program)   // Button::Plus: the current program number goes up by one and its name matches the setup ROM
TEST(fw_wheel_changes_program)  // wheel(1), then wheel(-1): up one, then back to the same screen
TEST(fw_edit_and_exit)          // Edit shows another page; Exit returns to the first screen
```

- [ ] **Step 3:** Make them pass. Run all of `k2_tests` on both compilers.
- [ ] **Step 4:** Measure and record: machine time and real time from blank RAM to the program page, the same from saved RAM, and how fast the machine runs compared with real time.
- [ ] **Step 5:** Log one program change and one key press (`90 3C 64`) and list which sound-chip addresses the OS writes and reads. This is the input for stage 2.
- [ ] **Step 6:** Update `NOTES.md` and the design's hardware table with what was proven or disproven. Commit: `feat: panel buttons and boot report`
- [ ] **Step 7:** Send the user the program-page screen, the boot times and the stage 2 outlook. Ask whether stage 2 should go ahead.
