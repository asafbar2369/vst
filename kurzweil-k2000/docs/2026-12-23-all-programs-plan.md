# Stage 3: All Programs and Effects Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** All 199 programs of OS v1.0C play completely, with their effects, on at most 25 % of one core with 24 voices.

**Architecture:** The effects unit is built like the K2000 itself: its original firmware runs on an emulated HD6303 and receives the OS's own bytes; a small DSP runs the microcode the firmware writes. The sample chip gets its three missing playback modes. The DSP chips stop interpreting microcode for every sample: when a voice's setup changes, its four routines are translated once into a short list of operations with identical results.

**Tech Stack:** C++17, CMake, no libraries. MSVC x64, GCC under WSL. Python only for reference data and comparison.

**Spec:** `docs/2026-12-23-k2000-emulator-design.md` (section 8, stage 3; sections 6, 7, 10). Evidence: `../decode/NOTES.md`, sections EFFECTS, SAMPLE PLAYBACK and SOUND FROM THE OS.

## Global Constraints

- The OS and the effects firmware run as they are, from the user's ROM files. No patches, no skipped routines.
- No per-program, per-effect or per-algorithm special cases.
- No allocation, locks or file access while the machine runs.
- One clock: everything advances from the CPU's cycle count. A render is identical at any block size, and on MSVC and GCC.
- Two replaceable spots, each in one function: how levels move between OS writes, and the sample chip's interpolation filter.
- No ROMs, manuals, recordings or ROM-derived listings in git. Hashes of results are allowed. Microcode words never appear in source.
- MAME code is never copied. The TS Reborn folder is read only.
- No warnings with `/W4` and `-Wall -Wextra`.
- Add files to git by name, never with `git add -A`.
- Work on branch `all-programs`. Commit messages carry no attribution lines. Nothing is pushed.
- Target: 25 % of one core of the Ryzen 5 5600X with 24 voices, effects included.

## Review Focus

1. Changing programs quickly while notes and reverb tails sound: no crash, no stuck old effect; the last program's effect is the one loaded (Task 4).
2. Battery RAM saved by an older build (256 KB, without the effects unit's part): a clear error that says what to do, not a machine without effects (Task 4).
3. A missing or wrong effects ROM: the error names the file (Task 4).
4. Loud chords into the effect: the unit's input clips at its own limit and recovers, no wrap-around noise (Task 3).
5. A sample played in reverse or both ways with its start behind its end, or at the ROM's edge: silence, no crash (Task 1).

## Known facts the tasks rely on

Measured on 2026-12-23 unless a source is named.

**The 20 programs that differed from Python.** Eight are settled, none is a fault of the emulator:

| Programs | Cause |
|---|---|
| 14, 72, 75, 105 | v1.0C works out a velocity-controlled layer delay from the *previous* note's velocity (NOTES.md:217). First note after power-on: 148, 60, 42 and 28 ms against Python's 38, 22, 16 and 6 |
| 97, 164, 170 | `compare_os.py` left the layer delay out of its length check |
| 192 | its delay equals the 1 s test note, so the OS drops both layers at key-up |
| 11, 16, 27, 28, 46, 78, 99, 161 | LFO2 (sources 116, 117), and in some also ASR2 (111), are global: they run from program select on, Python starts them with the note (NOTES.md:200). Seen in the OS's voice memory |
| 92 | portamento: with no earlier key the OS glides up from key 17; Python doesn't glide on a first note |
| 91, 161 layer 1, 169 (from key-up on), 194 (one tick) | not explained yet |

- A voice's memory in the OS: `$8098 + $2B2 n`; the offsets of its sources are `OFFSET` in `decode/oracle.py`.

**Playback modes** (`+$16` bits 2-1), registers start / end / loop as the OS sets them:

| Bits | Mode | Registers | Programs |
|---|---|---|---|
| 1 | reverse | end, end, start | none |
| 2 | bidirectional | start, end, start | 126, 145, 192, 195 |
| 3 | noise | 0, 0, 0 | 30, 44, 150, 179 |

- Inferred (`voice.py`, accepted by ear): turning points are not played twice; noise is random words, uniform over +-full scale, read at the playback rate through the same filter.

**Effects unit** (DigiTech DSP-256XL). Firmware: `KurzweilK2000/K2audio,v,4.BIN` in `Kurzweil-K2000-v3.54-_Janis_-OS-Audio-extra.zip`, 64 KB, already in the research `roms/` folder.
- It hears the serial line the OS uses for the scanner (68301 channel 1, 31,250 baud). Hard reset: one 11,496-byte block and 47 effects as SysEx, kept in the unit's own battery RAM. Afterwards `CF nn` selects effect nn+1 and `BF cc vv` moves a parameter.
- **Tried in Python: the unmodified firmware, fed only the OS's recorded hard-reset bytes at their real times, loads Sweet Hall for programs 98 and 84 with 0 of 240 words different from `Effects.load`.** Without skips it reaches its main loop (`$CC78`) after 5.2 M cycles with blank RAM, 3.2 M with kept RAM, at the Python CPU's flat 3 cycles per instruction.
- `B1 02 vv` = dry level, `B1 01 vv` = effect level, for the scanner (program 98, 51 % wet: `78`, `7A`; 84, 48 %: `7B`, `77`; table `$536E`).
- Memory map, register behaviour, interrupts: `class CPU` in `decode/effects.py`. Microcode window `$200`-`$3FF`; RAM `$0`-`$1FFF`; ROM from `$2000`.
- DSP: 120 instructions of two operations at 1 MHz / 30 = 33.3 kHz, 64K delay words, chorus counter that interrupts the CPU (`play` and `sweep` in `effects.py`). Python calls the interrupt routine by hand; here the firmware runs it.
- Analog path: `BEFORE`, `AFTER`, `gains`, `smooth`, and the level factors 6/8, 8/6 and 15/20 in `Effects.mix`. Only pair A goes through the effect; B to D are added dry.

**Speed.** 24 voices of program 98: 42 % of a core. 73 % of that is `runRow`, 8 % `Hobbes::voice`, 6 % the interpolation, the CPU about 4 % of a core.
- Tried, exact but no faster: a branch-free `runRow` (39 %) and running each voice for up to 64 samples between OS writes (39 %).
- Counted over the 388 voices that all 199 programs start at key 60: a voice needs a median of 35 live operations a sample, 58 at most, against some 900 in the interpreter. 306 different voice setups, so nothing can be prepared by hand.

**My calls (inferred, not decoded):**
- Bytes that arrive before the effects firmware listens wait in a queue. The real unit's start-up time isn't known.
- The unit's DSP runs in double precision without 20-bit rounding, as in Python. Results must still be equal on both compilers: only `+ - *`, no `fma`, no library functions in the loop.
- Battery RAM file = 256 KB of the K2000 + 8 KB of the effects unit. Older files are refused.
- The analog filters are fitted once, at start-up, as recursive filters at 48 kHz, within 0.5 dB of `BEFORE` / `AFTER` up to 12 kHz and 1.5 dB up to 16 kHz.
- **No demo songs exist in the ROMs of v1.0C** (object types checked). The design's "demo songs" are therefore the program recordings in `demos/`. The user may correct this.

## File structure

| File | What |
|---|---|
| `src/calvin/calvin.*` | reverse, bidirectional, noise |
| `src/fx/hd6303.h`, `.cpp` | the unit's CPU with its timer and serial port |
| `src/fx/fx_dsp.h`, `.cpp` | the unit's DSP, delay memory and chorus counter |
| `src/fx/fx.h`, `.cpp` | CPU + DSP + analog path + 48 kHz / 33.3 kHz conversion |
| `src/hobbes/translate.h`, `.cpp` | a voice's four routines -> a short operation list, and its loop |
| `src/k2/machine.*`, `scanner.*` | wiring, dry and effect levels, battery RAM |
| `tools/get_roms.py` | also `fx.bin` |
| `../decode/fx_ref.py` | writes `tests/data/fx_ref.txt` (hashes and levels only) |
| `../decode/compare_os.py` | globals, delays, all programs with sound |
| `tests/test_hd6303.cpp`, `test_fx.cpp`, `test_translate.cpp` | one check file per module |

Build and test commands as in the stage 2 plan; run both compilers at the same time, and tests in parallel groups.

---

### Task 1: The three missing playback modes

**Files:** Modify `src/calvin/calvin.h`, `calvin.cpp`, `tests/test_calvin.cpp`.

**Interfaces:**
- Produces: `Calvin` unchanged from outside. `unsupported()` is removed, together with its message in `k2emu` and its check in `tests/check_k2emu.py`.

- [ ] **Step 1: Write the failing tests** on a ROM ramp, rate 1.0, unless stated:
  - `calvin_bidirectional`: start 100, end 109, loop 100, mode 2. Words heard: 100..109, 108..101, 100, 101... Period 18 samples, each turning point once.
  - `calvin_reverse`: start 109, end 109, loop 100, mode 1. Words 109 down to 100, then 109 again.
  - `calvin_noise`: mode 3, registers 0. Mean within 2 % of zero, uniform: rms within 2 % of full scale / sqrt(3) at rate 1.0 before the filter's loss; the energy above 6 kHz at rate 0.25 is at least 20 dB below that at rate 1.0; two chips after `reset()` give the same samples; two voices differ.
  - `calvin_bad_addresses` also for modes 1 and 2: end below start, end past the ROM. Silent, no crash.
- [ ] **Step 2: Run them.** Expected: the first three fail (silence).
- [ ] **Step 3: Implement.** The voice keeps its direction. The interpolation taps follow the path the voice really takes, over the turning points too. Noise: a 32-bit xorshift per voice, seeded from the voice number in `reset()`, and a ring of the last 16 words drawn, advanced with the position.
- [ ] **Step 4: Run everything.** Expected: all pass; `snd_hash` unchanged, since 98 and 84 use neither mode.
- [ ] **Step 5: Commit** `feat: reverse, bidirectional and noise playback`.

### Task 2: The effects unit's CPU

**Files:** Create `src/fx/hd6303.h`, `src/fx/hd6303.cpp`, `tests/test_hd6303.cpp`, `../decode/fx_ref.py`, `tests/data/fx_ref.txt`. Modify `CMakeLists.txt` (library `k2_fx`), `tests/CMakeLists.txt`.

**Interfaces:**
- Produces:
  ```cpp
  class Hd6303 {
  public:
      std::function<uint8_t(uint16_t)> read;          // everything outside its own registers $00-$1F
      std::function<void(uint16_t, uint8_t)> write;
      void reset();
      int step();                                     // one instruction or interrupt entry -> cycles
      void irq(bool level);                           // the chorus counter
      bool receive(uint8_t byte);                     // false while the last byte hasn't been read
      bool listening() const;                         // receiver interrupt enabled
      struct Regs { uint8_t a, b, cc; uint16_t x, sp, pc; } regs;
  };
  ```
- [ ] **Step 1: Cycle counts.** Take them from the Hitachi HD6301/6303 instruction table, not from the Python CPU, which counts a flat 3. Name the source in a comment. If no table can be read without a download, ask the user before downloading.
- [ ] **Step 2: Write the failing tests:**
  - `hd6303_matches_python`: 300 random programs of 64 instructions on random registers and memory; `fx_ref.py` runs the same on `effects.py`'s CPU and stores one hash of registers and memory each. Both sides draw from `Draws` in `tests/hobbes_ref.h`.
  - `hd6303_cycles`: `NOP` 1, `LDAA #` 2, `MUL` 7, `RTI` 10, and the interrupt entry, as the table says.
  - `hd6303_timer`: output compare interrupt once per 65,536 cycles while the compare register stays the same.
  - `hd6303_serial`: a second byte before the first is read is refused; the interrupt goes through `$FFF0`.
- [ ] **Step 3: Run them** (link error), **implement, run again.** Expected: all pass on both compilers.
- [ ] **Step 4: Commit** `feat: HD6303, the effects unit's processor`.

### Task 3: The effects unit

**Files:** Create `src/fx/fx_dsp.*`, `src/fx/fx.*`, `tests/test_fx.cpp`. Modify `../decode/fx_ref.py`, `tools/get_roms.py`, `tests/k2_firmware.h` (loads `fx.bin`).

**Interfaces:**
- Consumes: `Hd6303`.
- Produces:
  ```cpp
  class Fx {
  public:
      explicit Fx(std::vector<uint8_t> rom);          // 65536 bytes
      void reset();                                   // power on; battery RAM stays
      std::array<uint8_t, 0x2000>& ram();
      void hear(uint8_t byte);                        // from the OS's serial line; waits until the firmware listens
      void levels(int dry, int effect);               // 0 to 127, half a dB a step, smoothed as in gains() and smooth()
      void sample(const double pairA[2], double out[2]);  // one 48 kHz sample: dry and effect mixed; 1.0 = 6 V
  };
  ```
- [ ] **Step 1: ROM.** `get_roms.py` also writes `fx.bin` from the zip named above and checks its MD5 (computed once from the file at hand). Run it.
- [ ] **Step 2: Write the reference.** For effects 1, 2, 9, 16, 21, 32 and one chorus and one flange effect (chosen by `on` in `Effects.state`): the hash of the 240 microcode words after a load; the impulse response's level in dB per 50 ms and side for 2 s.
- [ ] **Step 3: Write the failing tests:**
  - `fx_boots`: from blank RAM the firmware reaches its main loop and listens; no write below `$2000`'s ROM is attempted.
  - `fx_loads_effects`: the test runs the OS through a hard reset, records what it sends on channel 1, and feeds that and `CF nn` to a fresh unit: same 240 words as the reference for every listed effect.
  - `fx_parameter`: `BF cc vv` gives the same words as `Effects.control`.
  - `fx_response`: levels per 50 ms within 0.5 dB of the reference while above -60 dB; chorus and flange within 1 dB, because their sweep's phase differs.
  - `fx_dry`: effect level 0, dry 127: output = input, to the last bit.
  - `fx_loud`: input at 4 x full scale for 1 s, then silence: output never above the clip limit times the mixer's gain, and quieter than -60 dB after the effect's own decay time.
  - `fx_analog`: the fitted filters against `BEFORE` and `AFTER` within the limits under "My calls".
- [ ] **Step 4: Run them, implement, run again.** The CPU advances 1,000,000 / 48,000 cycles per sample, counted in whole numbers. Conversion by a 25:36 polyphase filter with fixed tables, made at start-up.
- [ ] **Step 5: Speed.** Print the unit's share of a core for 10 s. Expected: at most 5 %.
- [ ] **Step 6: Commit** `feat: effects unit, running its original firmware`.

### Task 4: Effects in the machine

**Files:** Modify `src/k2/machine.*`, `scanner.*`, `output.h`, `tools/k2emu/main.cpp`, `tests/test_machine.cpp`, `test_sound.cpp`, `tests/check_k2emu.py`, `README.md`.

**Interfaces:**
- Consumes: `Fx`.
- Produces: `Roms::fx`; `Machine::render(double (*out)[8], int frames)`: pair A with effect, pairs B to D dry, 1.0 = one voice at full scale. `bool effects = true;`: false leaves pair A as the DSP chips made it (`k2emu --dry`, also for `compare_os.py`). `ram()` and `setRam()` handle 256 KB + 8 KB. `Scanner::dry()`, `Scanner::effect()`.
- [ ] **Step 1: Write the failing tests:**
  - `machine_fx_rom_missing`: error text contains `fx.bin`.
  - `machine_old_ram`: `setRam` with 262,144 bytes returns false; `k2emu --ram-in` then says the file is from an older version and how to make a new one.
  - `snd_effect_follows_program`: after a hard reset, programs 98 and then one with another effect number: the unit's words equal a direct load of each program's effect.
  - `snd_reverb_tail`: 98, short note: with its effect the level 1 s after key-up is above -50 dB of the note's; with `effects = false` it is below -80.
  - `snd_fast_program_changes`: 40 program changes 30 ms apart with notes held, then 2 s: no crash, effect = the last program's, the next note plays.
  - `snd_power_cycle_effect`: power off and on during a tail: silence, then the same effect after the boot.
- [ ] **Step 2: Run them, implement, run again.** Both the scanner and `Fx` get every byte of channel 1. `snd_block_size` runs with effects.
- [ ] **Step 3: New hashes.** `snd_hash` runs with `effects = false`, so it must not change (the values fit a double exactly). Add `snd_hash_effect` for 98 and 84; both compilers must agree.
- [ ] **Step 4: README** (new `k2.nv`), **full suite, commit** `feat: effects follow the OS`.

### Task 5: Translate voices

**Files:** Create `src/hobbes/translate.*`, `tests/test_translate.cpp`. Modify `src/hobbes/hobbes.*`, `CMakeLists.txt`.

**Interfaces:**
- Consumes: `Step`, `runRow` (stays as the reference), a voice's four configs and output words.
- Produces:
  ```cpp
  struct Op { uint8_t kind, shift; uint8_t to, a, b; };   // value slots; kinds: add, sub, sat, wrap, abs, mul, coef, shl, shr
  struct VoiceProgram { std::array<Op, 256> ops; int count; /* where the outputs and the four state words are */ };
  // false: too long or not translatable; the voice then uses runRow
  bool translate(const Step program[2][32][8], const uint16_t config[4], const bool connected[2], int voice, VoiceProgram&);
  void runVoice(const VoiceProgram&, int64_t in, const int32_t code[4], int64_t state[4], int64_t out[2]);
  ```
- [ ] **Step 1: Write the failing tests:**
  - `translate_matches_run_row`: 2,000 random setups (any routine, bus, pad, connection), 200 samples each with loud input and moving codes: outputs and state equal the interpreter's to the last bit.
  - `translate_factory_programs`: every setup the OS writes for 98, 84 and ten more programs translates; the count is at most 80.
  - `translate_microcode_changes`: after a new microcode upload the voices use it.
- [ ] **Step 2: Implement.** Walk the 32 steps with known control fields, name every value once, drop what neither an output nor a state word needs, and give out slots. Translation happens on the first sample after a config, output word or microcode write. No allocation. `runVoice` is one loop with a `switch`.
- [ ] **Step 3: Run everything.** Expected: `snd_hash` unchanged, all hashes of `hobbes_ref.txt` equal.
- [ ] **Step 4: Measure** 0, 1 and 24 voices with effects, three runs each, best one. Expected: at most 25 % with 24 voices. If it is more: profile, take the largest item once, measure again, and report the number as it is. No second core without the user's word.
- [ ] **Step 5: Commit** `perf: voices run as short operation lists`.

### Task 6: All 199 against the Python version

**Files:** Modify `../decode/compare_os.py`, `../decode/NOTES.md`; `../decode/voice.py` only for a wrong rule. Create `tests/check_programs.py`.

- [ ] **Step 1: Make the comparison fair.** Take each voice's sources at its start from the OS's memory where Python can't know them (global LFO2, ASR2, FUN2, FUN4; random state), the delay from the OS's start time, and the test note 2 s long. Every value taken over this way is printed.
- [ ] **Step 2: Explain what is left,** one cause at a time from the OS's code: 91, 161, 169, 194, and 92's first glide. A wrong Python rule is corrected in `voice.py`, whose own checks must still pass; a fault in the emulator gets a failing test first.
- [ ] **Step 3: Sound for all.** Third octaves as in stage 2, limit 1 dB, for every program at keys 48 and 72, velocity 100, in parallel. Noise programs are compared by level per band over the whole note, limit 2 dB.
- [ ] **Step 4: The five programs Python can't play** (89, 125, 167, 186, 197): their DSP functions run from the OS's microcode, so they are checked against `interp.py` with the OS's writes, bit for bit.
- [ ] **Step 5: `check_programs.py`:** every program, keys 36, 60 and 84, velocities 40 and 120, with effects: no crash, sound within 3 s for at least one key, silent 20 s after key-up unless listed by name with the reason, no value that isn't finite, peak printed. In parallel, about a minute.
- [ ] **Step 6: Write `NOTES.md`** (proven, inferred, open), **commit** the checks `test: all 199 programs`.

### Task 7: Listening files and report

**Files:** Create `../decode/stage3_*.wav` (outside git). Modify the design (both copies), `README.md`.

- [ ] **Step 1: A selection against recordings.** Eight programs whose name has a recording in `demos/` (v1.0C number, recording): 98 Slo Solo Strings (093), 35 Dual Elec Piano with Medium Chorus (052), 15 Alaska with Space Flanger (126), 13 Castle Drums (034), 60 Big Mono Bass (046), 80 Gospel Organ (062), 30 PressForThunder! with noise and pressure (129), 195 Riding The Rails, bidirectional (196). For each: the notes found by `phrase.py`, played through `k2emu`, recording first, then ours, same loudness. Say for each whether its settings in v1.0C equal those of the recorded version.
- [ ] **Step 2: Without a recording:** 126 (bidirectional), 89 and 186 (Python can't play them), one phrase each.
- [ ] **Step 3: Update** the design (stage 3 built, effects facts, speed) and `README.md`. Full suite on both compilers, sanitizer run, commit `docs: stage 3 report`.
- [ ] **Step 4: One independent whole-branch review,** one fix pass, then **stop for the user:** listening files, table over 199 programs, speed, every inferred call, the stage 4 list. The stage is done only when the user accepts the selection by ear.
