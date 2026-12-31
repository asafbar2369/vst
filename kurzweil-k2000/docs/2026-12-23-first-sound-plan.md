# First Sound (stage 2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** OS v1.0C plays one stereo and one filtered factory program from MIDI, through an emulated sample chip and the two DSP chips, into a WAV file.

**Architecture:** `Calvin` (sample chip) and `Hobbes` (both DSP chips) replace the store-only sound registers in `Machine`. One 48 kHz sample is made every 1000/3 CPU clocks: Calvin gives 24 voice samples, Hobbes runs the OS's own microcode on them and adds the results into four stereo pairs. No code is specific to a program or an algorithm.

**Tech Stack:** C++17, CMake, no libraries. Python (`decode/`) only as the reference.

**Spec:** `docs/2026-12-23-k2000-emulator-design.md`, stage 2. Evidence: `decode/NOTES.md`.

## Global Constraints

- The OS runs as it is, from the user's ROM files. No patches.
- No per-program or per-algorithm special cases in the sound chips.
- No allocation, locks or file access while the machine runs.
- One clock: everything advances from the CPU's cycle count. A render is identical at any block size, and on MSVC and GCC.
- **Two replaceable spots**, each in one function: how levels move between OS writes, and the sample chip's interpolation filter.
- No ROMs, manuals, recordings or ROM-derived listings in git. Checksums and hashes of results are allowed.
- MAME code is never copied. The TS Reborn folder is read only.
- C++17, no compiler extensions, no warnings with `/W4` and `-Wall -Wextra`. Must build with MSVC x64 and with GCC under WSL.
- Where the OS and Python disagree, the OS's numbers win and `NOTES.md` is corrected. Notes keep the split: proven, inferred, open.
- Work on branch `first-sound`. Commit messages carry no attribution lines. Nothing is pushed.

## Review Focus

1. More than 24 notes held at once: the OS takes voices away; after all keys are up, the machine falls silent (Task 5).
2. Broken MIDI input, such as stray data bytes, half a message, or more than the queue holds: no crash, and the next good note plays (Task 4).
3. A missing or wrong sample ROM: the error names the file (Task 4).
4. Power-cycling while notes sound: silence, then the same boot as always (Task 4).
5. Sample addresses outside the ROM, or a loop that ends before it starts: silence, no crash (Task 3).

## Known facts the tasks rely on

Seen on 2026-12-23 in the OS's own writes, unless a source is named. Voice `n` is 0 to 23.

**Sample chip**, `$5F0000 + $20 n`:

| Offset | Meaning |
|---|---|
| +0, +4, +8 | start, end, loop (corrected while building; planned the other way round): 32-bit word addresses, high word first. End is included in the loop |
| +$12 | playback rate, 1.15 fixed point (`$8000` = 1.0). Slo Solo Strings, key 60: `$4D0A`, Python 19721.75 |
| +$16 | bit 0 = run; bits 2-1 = mode: normal, reverse, bidirectional, noise (NOTES, playback modes); bit 5 = half of a stereo pair |

- Start of a note: `+$16 = 0`, rate, start, end, loop, the DSP rows, then `+$16 = 1`.
- The start may lie outside the loop on either side: an alternate start, or a short waveform that begins inside its loop. That explains the "loop below start" left open in stage 1.
- **The chip reports no voice end.** The OS counts envelopes itself, then writes `$4000` to word 0 of the voice's chip 2 rows. Run stays set.
- Address = index into the four 1M-word ROM pairs in order (`k2m1h`:`k2m1l` first), the same as in `voice.py`.
- `$5F0800`-`$5F0E03` is only cleared at boot. It holds no filter, so the interpolation filter stays unknown.

**DSP chips**, `$600000` (chip 1) and `$680000` (chip 2), 48 rows of `$10` bytes; voice `n` has rows `2n` and `2n+1` on both:

| Offset | Meaning |
|---|---|
| +0 | target coefficient |
| +2 | coefficient at key-down |
| +4 | config: bits 14-10 routine, 9-8 pad (0/6/12/18 dB on the main input), 6-4 main input bus (6 = previous row's output), 3-1 output bus |
| +6 | output word: bits 8-7 pair A to D, 6-4 gain code, 3-0 pan code. **0 = not connected**: the OS's pan table (`$5BA4`) never gives code 0 |

- Bus pair of voice `n`: buses `2(n%3)` and `2(n%3)+1`. The sample arrives on the even one.
- Microcode: `+$300` latches the high bits, then `+$400 + $10 routine + 2 step` writes the low 16 bits. The program is in the engine ROM at `$43716` (`hobbes.py`, `microcode()`).
- Gain is `2^(4 - gain code)`. Pan: bits 2-0 = steps of 6 dB less on one side, on the right if bit 3 is set, else on the left.
- **Every 20 ms the OS writes the average of the old and the new value, and 10 ms later the new one.** The same holds for the rate. The average is taken on the raw 16-bit code.
- For Slo Solo Strings (98) and Stereo Vibes (84), key 60, velocity 100, the first ticks of all rows equal `voice.py`'s to the last bit.

**MIDI:** bytes on serial channel 0, 5,120 clocks apart, play notes and change programs with nothing else set up. Programs 100-199 are bank 1: controllers 0 and 32 = 1, then a program change.

**Programs for this stage:** 98 Slo Solo Strings (4-pole lowpass, one layer; the same name has a recording in `demos/`) and 84 Stereo Vibes (two layers; two amps panned apart, with a moving level).

**My calls (inferred, not decoded):**

- Writing word +2 sets the coefficient at once; writing word 0 starts a straight line to the new value over 480 samples, in the code domain. The OS averages codes, so the chip probably does too.
- The rate moves the same way while a voice runs, and at once while it is stopped.
- Writing the config word clears the row's state memory. Recordings show that SINE starts at phase 0 with the note, and nothing else the OS writes could do it.
- The sample enters the DSP at -6 dB (`LEVEL` in `voice.py`, chosen by recordings and ear).
- The filter is `voice.py`'s 16-point windowed sinc.
- Reverse, bidirectional and noise modes are silent in this stage and counted. Stage 3 needs them, stage 2's programs don't.

## File structure

| File | What |
|---|---|
| `src/hobbes/microcode.h`, `.cpp` | one decoded instruction, one 8-step row |
| `src/hobbes/hobbes.h`, `.cpp` | registers of both chips, ramps, pads, buses, output pairs |
| `src/calvin/calvin.h`, `.cpp` | sample chip: registers, playback, filter |
| `src/k2/machine.*` | sample ROMs, MIDI in, 48 kHz clock, `render` |
| `src/k2/output.h` | mix of the four pairs and the 2.3 Hz output stage |
| `tools/k2emu/main.cpp` | `--midi`, `--wav` |
| `tools/get_roms.py` | also the eight sample ROMs |
| `tests/test_microcode.cpp`, `test_hobbes.cpp`, `test_calvin.cpp`, `test_sound.cpp` | one check file per module; `test_sound.cpp` runs the real OS |
| `decode/hobbes_ref.py` | writes `tests/data/hobbes_ref.txt` |
| `decode/compare_os.py` | the OS's writes and the C++ sound against `voice.py` |

Commands used in every task, from `reborn/` (GCC: the same two under WSL, with `-B build-gcc -DCMAKE_BUILD_TYPE=Release`):

```
cmake --build build-msvc --config Release
build-msvc/k2_tests.exe [name filter]      (or build-msvc/Release/k2_tests.exe)
```

---

### Task 1: Microcode rows, bit for bit

**Files:** Create `src/hobbes/microcode.h`, `src/hobbes/microcode.cpp`, `tests/test_microcode.cpp`, `tests/data/hobbes_ref.txt`, `../decode/hobbes_ref.py`. Modify `CMakeLists.txt` (new library `k2_sound`, linked by `k2_core`), `tests/CMakeLists.txt`.

**Interfaces:**
- Consumes: `readFile` from `tests/k2_firmware.h`.
- Produces, in namespace `k2`:

```cpp
struct Step { uint8_t alu, mem, y, x, c, b, a, scale, src; bool other, doubles; };  // the fields of one instruction
Step decodeStep(uint32_t word);                       // 22 bits
struct RowRegs { int64_t a = 0, b = 0, r = 0, md = 0, x = 0, y = 0, pipe[2] = {0, 0}, pending = 0;
                 bool hasPending = false, yIsCoef = false; };
int64_t coefficient(int32_t code, int64_t x);         // x times the coefficient, not saturated
bool runRow(const Step prog[8], RowRegs& regs, int64_t in0, int64_t in1, int64_t& own, int64_t& partner,
            int32_t code, int64_t& out);              // false: this routine writes nothing, out unchanged
```

  Full scale is `1 << 31`; saturation is to `[-2^31, 2^31 - 1]`. `code` is the unwrapped value, `-49152..16383` (`hobbes.unwrap`: 0x4000 and above are negative).
- In `tests/k2_firmware.h`: `std::vector<std::array<uint32_t, 8>> romMicrocode(const k2::Roms&)`, 64 entries, `[chip * 32 + routine]`, read from the interleaved engine ROM at `$43716`: records of 36 bytes (chip 1 or 2, routine, 8 longs), ended by `$FFFF`.

- [ ] **Step 1: Write `decode/hobbes_ref.py`.** For every chip and routine, and for codes `0x0000, 0xF123, 0x0A14, 0x8000`: run `interp.run_row` for 200 samples with one `RowRegs` and one state pair kept across all of them, `own` and `partner` swapped on every odd sample. Inputs from the generator `s = (s * 1103515245 + 12345) mod 2^32`, seed 1, one draw for `in0`, one for `in1`, each `(s as signed 32-bit)`. Hash the outputs (0 where the row writes nothing) and both state words after every sample with FNV-1a 64 over 8 little-endian bytes each. One line per case: `chip routine code hash`, all hex. 256 lines.
- [ ] **Step 2: Run it.** `python -P decode/hobbes_ref.py`. Expected: `256 cases` and the file in `reborn/tests/data/`.
- [ ] **Step 3: Write the failing tests** in `tests/test_microcode.cpp`:

```cpp
TEST(coefficient_unity_and_ends) {
    CHECK_EQ(k2::coefficient(0, 1 << 20), int64_t(1) << 20);            // 0 = unity
    CHECK_EQ(k2::coefficient(2048, 1 << 20), int64_t(2) << 20);         // +1 exponent = twice
    CHECK_EQ(k2::coefficient(1024, 1 << 20), int64_t(3) << 19);         // half the fraction = 1.5
    CHECK_EQ(k2::coefficient(-49152, int64_t(1) << 30), int64_t(1) << 6);  // $4000 = 2^-24
}
TEST(microcode_matches_python)   // reads hobbes_ref.txt, repeats the 256 cases with romMicrocode, compares every hash
                                 // and CHECK_EQ(cases, 256). "skip" without ROMs, like firmwareMachine().
```

- [ ] **Step 4: Run.** Filter `micro` and `coefficient`. Expected: build error, `microcode.h` not found.
- [ ] **Step 5: Implement** as a direct translation of `decode/interp.py` `mul_coef` and `run_row`, all rules included (PARA MID's `060f42`, the doubling `000004`, products that stop at full scale). Python's `>>` on negatives rounds down; use arithmetic shifts, never division.
- [ ] **Step 6: Run on both compilers.** Expected: all pass, 256 hashes equal.
- [ ] **Step 7: Commit** `feat: DSP microcode, equal to the Python interpreter bit for bit`, with a copy of this plan in `reborn/docs/`.

### Task 2: The two DSP chips

**Files:** Create `src/hobbes/hobbes.h`, `src/hobbes/hobbes.cpp`, `tests/test_hobbes.cpp`.

**Interfaces:**
- Consumes: Task 1.
- Produces:

```cpp
class Hobbes {
public:
    void reset();                                           // registers, microcode and state all 0
    void write(int chip, uint32_t offset, uint16_t v);      // offset 0..0x5FF, even
    uint16_t read(int chip, uint32_t offset) const;         // what was written
    void sample(const int32_t in[24], int64_t out[8]);      // one 48 kHz sample; out = pairs A..D, left then right, Q31, overwritten
    static constexpr int kRamp = 480;                       // samples from one coefficient to the next
};
```

Rules for `sample`, one voice at a time, from `decode/routing.py` `step_voice` (whose routing matched 63 of the manual's 65 drawn inputs):

- Row order: chip 1 row `2n`, `2n+1`, chip 2 row `2n`, `2n+1`. Each chip starts the voice with a fresh `RowRegs`, kept from its first to its second row.
- Buses start empty each voice, except the even bus of the voice's pair, which holds the sample. Empty = 0.
- A bus write is not visible to the next row of the same chip. Chip 2 sees all of chip 1's writes.
- Main input = the config's bus, or the previous output for 6; then the pad shifts it right by 0 to 3. Second input = the previous row's output, no pad. A row that writes nothing leaves "previous" as it was.
- Row `2n+1` runs with its own state as `own` and row `2n`'s as `partner`, and the other way round.
- Only chip 2 rows with a non-zero output word add to `out`: saturated output, times gain, less 6 dB a step on the panned side.
- A voice whose two chip 2 output words are both 0 is skipped.

- [ ] **Step 1: Write the failing tests.** Each loads `romMicrocode` through `write`, as the OS does. Voice 0 on buses 0 and 1, routine 0 (gain) everywhere, sample `1 << 24`:

```cpp
TEST(hobbes_plain_voice)     // chip 1 rows $0002,$0000, chip 2 rows $0080,$0002 with output word $0048, all coefficients 0:
                             // left == right == 1 << 24 after the first sample, pairs B..D == 0
TEST(hobbes_output_word)     // $00CA -> pair B, left x 1, right / 4;  $0032 -> pair A, left x 2 / 4, right x 2;  $0000 -> silence
TEST(hobbes_pad)             // config bits 9-8 = 3 on the last row -> 1 << 21
TEST(hobbes_every_voice)     // the same patch on voices 0, 1, 2 and 23 with their own bus pairs: each alone gives the same output
TEST(hobbes_ramp)            // +2 = $8000 (2^-16) then word 0 = 0: after 240 samples the gain is 2^-8 within 1 %,
                             // after 480 and later exactly 1; a second write halfway starts from where it is
TEST(hobbes_voice_end)       // word 0 = $4000 on the last row: |output| <= 1 after 480 samples
TEST(hobbes_config_clears_state)  // SINE, routine $13, coefficient $B000: 100 samples, rewrite the config, the next 100 are identical
TEST(hobbes_matches_run_voice)    // see step 2
```

- [ ] **Step 2: Extend `decode/hobbes_ref.py`** with whole voices. For each algorithm 1 to 31 take `routing.algorithms`; take four fixed routine sets, `(09,0A,11,12)`, `(00,00,00,00)`, `(02,10,0B,07)`, `(13,0B,06,08)`, with codes `(F400, F800, FC00, 0000)`; run `routing.run_voice` for 200 samples of the Task 1 generator (`in0` draws, shifted right by 2); hash the integer output of slot 32. Append 124 lines `voice alg set hash`. The wiring itself stays out of git: `hobbes_matches_run_voice` reads the 31 algorithm objects from the ROM, as `routing.algorithms` does (`romAlgorithms(const k2::Roms&)` in `tests/k2_firmware.h`), sets output word `$0048` on the last row, sets word 0 and +2 alike, and compares.
- [ ] **Step 3: Run.** Expected: build error, `hobbes.h` not found.
- [ ] **Step 4: Implement.** Keep the ramp in one function, `static int32_t glide(int32_t from, int32_t to, int step)`, with a comment that the chip's own smoothing is unknown. Decode microcode when it is written, not when it runs.
- [ ] **Step 5: Run on both compilers.** Expected: all pass.
- [ ] **Step 6: Commit** `feat: both DSP chips, routed as the OS sets them up`.

### Task 3: The sample chip

**Files:** Create `src/calvin/calvin.h`, `src/calvin/calvin.cpp`, `tests/test_calvin.cpp`.

**Interfaces:**
- Produces:

```cpp
class Calvin {
public:
    explicit Calvin(std::vector<int16_t> rom);
    void reset();
    void write(uint32_t offset, uint16_t v);      // offset 0..0xFFFF, even
    uint16_t read(uint32_t offset) const;         // what was written; $402 always with bit 6 set
    void sample(int32_t out[24]);                 // Q31, 6 dB below the ROM's level
    uint32_t unsupported() const;                 // voices started in a mode other than normal, since reset
};
```

- [ ] **Step 1: Write the failing tests** with made-up ROM contents:

```cpp
TEST(calvin_constant)        // ROM all 10000, rate $8000: out settles at 10000 * 65536 / 2 within 65536; other voices 0
TEST(calvin_stopped)         // +$16 = 0: silence; registers read back; $402 has bit 6
TEST(calvin_loop_length)     // 100-word loop, one sine period, rate $8000: out[i] == out[i + 100] once inside the loop
TEST(calvin_rate)            // the same loop at $4000 repeats after 200 samples, at $FFFF after 50 within 1 % of the peak
TEST(calvin_clean)           // sine of 1/40 cycle a word at rate $4D0A: against the ideal sine, error below -60 dB
TEST(calvin_start_after_loop_start)  // start before the loop, and start inside it: plays from start to end, then from loop
TEST(calvin_one_shot)        // loop == end: the last word is held
TEST(calvin_restart)         // run 0 then 1 with the same addresses: the same samples again
TEST(calvin_rate_glides)     // rate written while running: reached after 480 samples, half the change after 240; written while stopped: at once
TEST(calvin_bad_addresses)   // end beyond the ROM, loop > end, start > end: silence, no crash (built with ASan under GCC, see step 4)
TEST(calvin_other_modes)     // +$16 = 3, 5, 7: silent, unsupported() counts 3
```

- [ ] **Step 2: Run.** Expected: build error, `calvin.h` not found.
- [ ] **Step 3: Implement.** Position is 32.32 fixed point; the filter is `voice.py`'s `kernel(taps=16, phases=512, beta=8)` and `play()`, with the table rounded once to 24 fraction bits so that both compilers give the same sound, blended between phases, sums in `int64_t`, saturated. Reading before the first word (the lower of start and loop) repeats that word until the loop has been passed once. `std::cyl_bessel_i` gives the window. The filter stays in one function, `int32_t interpolate(const Voice&) const`. Rate ramps as in Task 2, over 480 samples.
- [ ] **Step 4: Run on both compilers, and once under GCC with `-fsanitize=address,undefined`.** Expected: all pass, no sanitizer report.
- [ ] **Step 5: Commit** `feat: sample chip, normal playback`.

### Task 4: Sound and MIDI in the machine

**Files:** Modify `src/k2/machine.h`, `src/k2/machine.cpp`, `tools/get_roms.py`, `tests/k2_firmware.h`, `tests/test_machine.cpp`, `README.md`.

**Interfaces:**
- Consumes: `Hobbes`, `Calvin`.
- Produces:

```cpp
struct Roms { std::vector<uint8_t> engHi, engLo, setupHi, setupLo, font; std::array<std::vector<uint8_t>, 8> pcm; };  // pcm: 1h 1l 2h 2l 3h 3l 4h 4l
// in Machine:
Calvin calvin;  Hobbes hobbes;                         // public, like scanner and lcd
bool midi(const uint8_t* bytes, int count);            // queued whole or not at all; false when it doesn't fit (1,024 bytes)
void render(int64_t (*out)[8], int frames);            // runs until that many samples are made
```

  `run(clocks)` stays and drops its sound. Files are `pcm1h.bin` to `pcm4l.bin`, 1,048,576 bytes each.

- [ ] **Step 1: Extend `get_roms.py`** to copy the eight `k2000/k2m?[hl]_*` files. Check each one: the sum of its bytes, modulo 65536, is the four hex digits in the file's own name (`k2m1h_25da...`); a mismatch stops with the file's name. Run it. Expected: 13 lines, files in `roms/`.
- [ ] **Step 2: Write the failing tests:**

```cpp
TEST(machine_names_missing_pcm)   // pcm[3] empty -> create() is null and err contains "pcm2l.bin"
TEST(machine_sample_clock)        // render(out, 48000) after powerOn(): clocks() is 16,000,000 to 16,000,200
TEST(machine_chip_windows)        // write16($5F0012), ($600302), ($680400): read back through read16, and through calvin / hobbes
TEST(machine_midi_whole_messages) // 341 x 3 bytes accepted, the next 3 refused, 1 byte still accepted
TEST(machine_power_on_clears)     // a voice set up by hand sounds; after powerOn() 100 samples are 0 and the MIDI queue is empty
```

- [ ] **Step 3: Run.** Expected: build errors for the new names, nothing else.
- [ ] **Step 4: Implement.** Samples are due every 1000/3 clocks: count `clock_ * 3` against `made_ * 1000`, in integers. The chip windows are `$5F0000`-`$5FFFFF`, `$600000`-`$6005FF` and `$680000`-`$6805FF`, 8-bit writes merged into the stored word as now. MIDI bytes go to `io_.receive(0, byte)`, at most one per 5,120 clocks, and wait while it returns false.
- [ ] **Step 5: Run the whole suite on both compilers.** Expected: all pass, the stage 1 firmware tests included. Boot time from saved RAM below 0.5 s real (0.09 s before the sound chips).
- [ ] **Step 6: Commit** `feat: sound chips, sample ROMs and MIDI in the machine`.

### Task 5: The OS plays

**Files:** Create `src/k2/output.h`, `tests/test_sound.cpp`. Modify `tools/k2emu/main.cpp`, `README.md`. Move `running()`, `savedRam()` and the helpers they need from `test_firmware.cpp` to `tests/k2_firmware.h`.

**Interfaces:**
- Produces:

```cpp
class Output {                                         // the main mix: pairs A to D added, then two 2.3 Hz highpasses
public:                                                // (voice.py's coupling(); measured in a recording, place unknown)
    void process(const int64_t in[8], float out[2]);   // 1.0 = full scale of one voice; not clipped
};
```

  `k2emu --midi HEX` queues the bytes (pairs of hex digits; anything else is an error, exit 2), then goes on. `k2emu --wav FILE` records everything from there on as 48 kHz stereo 32-bit float, so nothing clips; it prints the peak at the end.

- [ ] **Step 1: Write the failing tests** (real OS; `play(m, program)` sends bank and program change, then runs 1 s):

```cpp
TEST(snd_note_sounds_and_ends)   // 98, key 60, velocity 100, held 1 s: rms of 0.5..1 s above 0.01 on both sides;
                                 // 5 s after key-up below 1e-4
TEST(snd_pitch)                  // 31 ClassicalPiano, key 69: strongest component 435..445 Hz, by Goertzel in 1 Hz steps
TEST(snd_stereo)                 // 84, key 60: left and right rms per 50 ms cross at least twice in 2 s; 98: they stay equal
TEST(snd_block_size)             // the same 1 s render in blocks of 1, 64 and 4,096 frames: identical
TEST(snd_too_many_notes)         // 98, 40 keys down at once, 1 s, all up, 8 s: below 1e-4; a new note sounds
TEST(snd_broken_midi)            // data bytes with no status, half a note-on, 1,024 random bytes from a fixed seed; 5 s; then all
                                 // notes off, reset controllers, volume 127 and program 98: a note sounds
TEST(snd_hash)                   // 98 and 84, key 60, 1 s: FNV-1a 64 of the int64 output equals the stored value, on both compilers
```

- [ ] **Step 2: Run.** Expected: build error for `output.h`, then with an empty `Output` the sound tests fail on silence.
- [ ] **Step 3: Implement `Output` and the two options.** Coefficients: first-order Butterworth highpass, bilinear, 2.3 Hz at 48 kHz, double precision.
- [ ] **Step 4: Run.** If a note stays silent, log the chip writes with `--log` and compare them with "Known facts" before changing any code.
- [ ] **Step 5: Listen in numbers.** `k2emu --ram-in FILE --run 3000 --midi C054 --run 1000 --wav vibes.wav --midi 903C64 --run 2000 --midi 803C40 --run 3000`. Expected: a peak between 0.01 and 4, and no sudden step at the key-up.
- [ ] **Step 6: Store the hashes** printed by the first good run. They must be the same on MSVC and GCC. Run the suite on both. Commit `feat: OS v1.0C plays its factory programs from MIDI`.

### Task 6: Against the Python version

**Files:** Create `../decode/compare_os.py`. Modify `../decode/voice.py` (`setup_rom()` objects replaced by the built-in bank behind an argument: `Synth(bank="v1.0C")`, default as before), `../decode/NOTES.md`.

**Interfaces:**
- Consumes: `k2emu --log`, `--midi`, `--wav`.
- Produces: `python -P decode/compare_os.py PROGRAM KEY VELOCITY`, exit code 1 when something is outside the limits below.

- [ ] **Step 1: Add the bank.** `Synth(bank="v1.0C")` lays the objects at engine ROM `$C608C` over the setup ROM's (same numbers replaced). Check: `python -P decode/voice.py` still passes, and `Synth(bank="v1.0C").obj[36, 1][0] == "Sweeper"`.
- [ ] **Step 2: Write the comparison.** One note of 1 s, released, 1 s more. Then for each layer:
  - addresses, first rate, configs and output words equal to Python's;
  - each 20 ms tick: the last value written to word 0 of each row, and to the rate, against Python's `rows` and `rate`. Print the number equal, the number off by 1, and every larger difference with its time.
- [ ] **Step 3: Add the sound.** Third-octave levels of 0.2 to 0.9 s, C++ render against `Synth.render(..., stereo=True)`, one common gain; bands more than 50 dB below the loudest are left out. Limit: 1 dB in every band, each side.
- [ ] **Step 4: Run** 98 and 84 at keys 48, 60 and 72, velocities 40 and 100, all at the same time. Expected: every tick within 1 of Python's, every band within the limit. Free-running parts, such as an LFO's phase, may differ: name them.
- [ ] **Step 5: Explain every difference** from the OS code or the log. A wrong Python rule is corrected in `voice.py`; a wrong chip rule is corrected in C++, test first. Nothing is tuned to make one program fit.
- [ ] **Step 6: Widen without judging.** The same run for all 199 programs at key 60, in parallel. Print a list only: which ones differ, and `unsupported()`. It is the work list for stage 3.
- [ ] **Step 7: Write `NOTES.md`:** a section "SOUND FROM THE OS" with the facts and the calls above, split into proven, inferred and open. Close stage 1's open points on voice end and "loop below start".

### Task 7: Listening files and report

**Files:** Create `../decode/first_sound.wav` (outside git). Modify the design (both copies), `README.md`.

- [ ] **Step 1: Make the file** with `k2emu` only: a line and a chord on 98, half a second of silence, the start of `demos/093 Slo Solo Strings.mp3`, half a second of silence, then a line and a chord on 84. Same loudness for each part. Say in the message that our side has no effects yet and the recording does.
- [ ] **Step 2: Measure speed:** real time for 10 s with 1 voice and with 24 voices, as a share of one core of the Ryzen 5 5600X. Stage 3's target is 25 % with 24 voices; here it is only reported.
- [ ] **Step 3: Update** the design (stage 2 marked done, the register facts, the closed open points) and the README's example.
- [ ] **Step 4: Run the full suite on both compilers,** commit `docs: stage 2 report`, then the whole-branch review.
- [ ] **Step 5: Stop for the user:** the listening file, the comparison table, the speed, every inferred call, and the stage 3 list. The stage is done only when the user accepts both programs by ear.
