# Stage 4: Standalone App and VST3 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** "K2000 Reborn" as a Windows x64 standalone app and VST3: the K2000's screen and panel, MIDI in and out, wheels and pedals, and its memory kept in a file (app) or in the project (plugin).

**Architecture:** `src/app` gets a plain C++ engine between `k2::Machine` and an audio callback: host sample rate, MIDI at its exact time, panel events through a lock-free queue, screen pictures through another. `app/` is a thin JUCE 8 layer on top: processor, panel, settings. Structure and resampler come from the user's TS Reborn; its disk, model and media code is left out.

**Tech Stack:** C++17, CMake 3.22+, JUCE 8.0.16-security (only under `app/`), Steinberg ASIO SDK (standalone only). MSVC x64; the engine and its tests also with GCC under WSL.

**Spec:** `docs/2026-12-23-k2000-emulator-design.md` (section 8, stage 4; sections 4, 6, 9, 10). Panel drawing: `docs/2026-12-24-panel.svg`. Evidence: `../decode/NOTES.md`.

## Global Constraints

- The OS and the effects firmware run as they are, from the user's ROM files. No patches, no per-program special cases.
- No allocation, locks or file access of ours on the audio thread. JUCE's own callback lock and the host's MIDI buffer are outside our control.
- No JUCE, OS calls or file access under `src/`.
- The sound is identical at any block size, and on MSVC and GCC at 48 kHz.
- No ROMs, manuals, recordings or ROM-derived listings in git. Hashes are allowed. Nothing in the app shows Kurzweil's logo; artwork is our own.
- The TS Reborn folder is read only. MAME code is never copied.
- No warnings in our code with `/W4` and `-Wall -Wextra`.
- **Fixed for good once a project is saved:** product name `K2000 Reborn`, company `Anthony C. Bartman`, manufacturer code `K2re`, plugin code `K2rb`, bundle ID `com.k2000reborn.k2000reborn`, parameter IDs `volume pitchWheel modWheel dataSlider pressure controlPedal footSwitch1 footSwitch2`.
- Target: at most 25 % of one core of the Ryzen 5 5600X with 24 voices and effects, at 44.1 and 48 kHz.
- Agents never open the app's window; the panel is checked by painting it into an image. The user runs the app.
- Add files to git by name. Work on branch `app-and-vst3`. No attribution lines. Nothing is pushed.

## Facts this plan rests on

Measured or read on 2026-12-24 with OS v1.0C; Task 1 adds them to `NOTES.md`.

| Fact | Value |
|---|---|
| Panel processor to OS, played controls (ROM `$B2E2`, `$D8FC`) | keys `90`/`80`, pitch wheel `E0 lsb msb`, pressure `D0 vv`, `B0 cc vv` with cc 1 mod wheel, 4 control pedal, 6 data slider, `$42` foot switch 1, `$40` foot switch 2. Other controllers are ignored |
| What the OS then sends on MIDI Out | the same, but switch 1 as controller 64 and switch 2 as 66, and pressure through the OS's pressure map (80 becomes 62); running status is used |
| Two buttons pressed together | the panel processor sends one code of its own: up+down `$18`, left+right `$1A`, Chan/Bank pair `$1C`, plus+minus `$1E`, soft 1+2 `$28`, 3+4 `$29`, 5+6 `$2A`. Seen on the program page for `$1C`, `$1E`, `$28`, `$29` and `$2A`, as the manual describes them (3-5); `$18` and `$1A` follow from the row. Two separate presses do nothing special |
| Soft reset (+/-, 0 and CLR together) | three single presses don't restart the OS; how the real one does it is open |
| Volume slider | never reaches the OS; it is analog, for the mix and headphones only (manual 20-1) |
| OS to panel | `91 40`-`91 47` with `7F`/`00`: LEDs. `B1 00 nn`: screen contrast, `$40` normal (`$B3CA`; the meaning is inferred) |
| Start from saved memory | program page after 2.0 s of machine time, about 0.25 s real time |
| First start from blank memory | 47 s of machine time, about 3.6 s real time |
| Programs of all channels after a restart | kept (checked on 1, 2 and 10) |
| Memory copied while notes, program changes and edits run | 24 of 24 copies start again |
| MIDI start, clock and stop on the program page | no sound, no change |
| Level of a 4-note chord at velocity 100, 50 programs | peak 0.15 to 3.16, middle 1.04 |
| 24 voices held / 15 s after release / none | 17-19 % / 15-17 % / 7 %. A finished voice has `$4000` in +0 of both chip 2 rows |

## My calls, open to correction

- **Panel:** the rack model's layout, the only drawing in our papers, with the keyboard model's sliders, wheels and keys below. See the SVG. I have no photo of the K2000 keyboard; with one, the layout can follow it.
- **Two buttons at once:** a right click on one button of a pair presses both. The soft reset is "Restart machine" on the settings page.
- **Loudness:** volume full up = the machine's level less 12 dB; slider position squared is the gain. A usual chord then peaks near -12 dBFS.
- **Outputs:** `Mix` (all four pairs, after the volume), then `A`, `B`, `C`, `D` (before it). The four extra pairs start switched off.
- **Memory in a project:** the 264 KB, packed, plus the OS version and the parameters. An edit that was never saved inside the K2000 is lost on reload, as when the real one is switched off.
- **DAW tempo:** sent as MIDI clock with start, stop and song position. Only the K2000's own sequencer uses it, when set to external.
- **Not in this stage:** disks, demo songs, OS v3.87C, choice of OS, SysEx messages over 64 KB, a release folder, the Linux app.

## Review Focus

1. A project opened on a computer without the ROMs, or with a memory this version can't read, then saved again: the K2000 memory in the project survives unchanged (Task 5).
2. The host saves while notes play and programs change: no click, and the copy starts again (Tasks 3 and 5).
3. Notes held when the machine is restarted, a new project is loaded, or the sample rate changes: nothing hangs and nothing crashes (Tasks 3 and 5).
4. Fast automation of all wheels and pedals at once: the last position arrives, and panel buttons still work (Task 3).
5. Many instances, block sizes of 1 and 4096, blocks larger than announced, 44.1 to 192 kHz (Tasks 3 and 5).

## Files

| File | What |
|---|---|
| `src/k2/scanner.{h,cpp}`, `src/k2/machine.{h,cpp}`, `src/k2/buttons.h` | played controls, LEDs, contrast, button pairs; MIDI Out, longer MIDI In queue |
| `src/k2/output.h` | highpass for each pair instead of the mix |
| `src/hobbes/hobbes.{h,cpp}`, `src/calvin/calvin.{h,cpp}` | finished voices cost nothing |
| `src/app/spsc_ring.h` | copied from TS Reborn, namespace changed |
| `src/app/resampler.{h,cpp}` | TS Reborn's, 8 channels of double |
| `src/app/midi_split.h` | byte stream to whole MIDI messages |
| `src/app/host_clock.h` | DAW position to MIDI clock |
| `src/app/engine.{h,cpp}` | machine to audio callback |
| `src/app/rom_id.{h,cpp}` | which ROM a file is, by its content |
| `app/CMakeLists.txt`, `app/source/Processor.*`, `Panel.*`, `Settings.*`, `app/resources/icon.png`, `app/tests/app_tests.cpp` | the JUCE part |
| `tests/test_app.cpp`, `tests/rt_main.cpp` | engine checks; the no-allocation check is its own program |

---

### Task 1: Panel controls, LEDs, contrast and MIDI Out

**Files:** Modify `src/k2/scanner.{h,cpp}`, `src/k2/machine.{h,cpp}`, `src/k2/buttons.h`, `tests/test_scanner.cpp`, `tests/test_firmware.cpp`, `../decode/NOTES.md`. Add `docs/2026-12-24-app-and-vst3-plan.md`, `docs/2026-12-24-panel.svg`, both copied from `../docs/`.

**Interfaces, produced:**

```cpp
enum class Control : uint8_t { PitchWheel, ModWheel, DataSlider, Pressure, ControlPedal, FootSwitch1, FootSwitch2 };
constexpr int kControls = 7;
void Scanner::control(Control c, int value);  // pitch wheel 0..16383, centre 8192; the others 0..127; switches send 7F from 64 on, else 00
uint8_t Scanner::leds() const;      // bit n = LED of button $40 + n
uint8_t Scanner::contrast() const;  // 0..127
int Scanner::room() const;          // free bytes in the queue to the OS
bool Machine::midiOut(uint8_t& byte);  // the OS's next MIDI Out byte
static constexpr int Machine::kMidiQueue = 1 << 19;  // MIDI In bytes; a full memory dump fits
```

`src/k2/buttons.h` gets `constexpr int pairCode(Button b)`: the pair's code from the facts table, for either of its buttons; -1 for a button without a partner.

- [ ] **Step 1: Write the failing tests**
  - `fw_button_pairs`: on channel 5, two octaves up: `pairCode(Soft1)` shows `Xpose:0ST`, `pairCode(Soft6)` shows `Channel:1`, `pairCode(Plus)` on program 1 goes to 100, `pairCode(Soft3)` shows `Select what to display`; `pairCode(Enter) == -1`.
  - `scanner_controls`: pitch wheel 8192 gives `E0 00 40`, 16383 gives `E0 7F 7F`; mod wheel 85 gives `B0 01 55`; pressure 80 gives `D0 50`; pedal, slider use 4 and 6; foot switch 1 at 127 gives `B0 42 7F`, at 0 gives `B0 42 00`; foot switch 2 uses `40`.
  - `scanner_leds_and_contrast`: from the OS `91 40 7F 41 00 46 7F` gives `leds() == 0x41`; then `91 40 00` gives `0x40`; `B1 00 50` gives contrast `0x50`; reset gives LEDs 0 and contrast `0x40`. The dry and effect levels in the same `B1` stream still arrive.
  - `fw_wheels_reach_midi_out` (from `savedRam()`): each control in turn, 200 ms apart, gives exactly the facts table's bytes at `midiOut`, with running status expanded in the test.
  - `fw_leds_follow_mode`: LED bit 0 on the program page; after `press(Setup)` only bit 1.
  - `fw_midi_queue`: 300 000 bytes are taken in one call; one more than the free room is refused whole.
- [ ] **Step 2:** Build and run `k2_tests`. Expected: compile errors for the new names, then, with empty bodies, these six fail.
- [ ] **Step 3: Implement.** LEDs and contrast in `Scanner::fromOs`, which already follows running status. MIDI Out: a 4096-byte ring in `Machine`, filled in `serve()` from channel `kMidiChannel`; when nobody reads it, the oldest bytes are dropped. The MIDI In array moves to a vector of `kMidiQueue`, made in the constructor.
- [ ] **Step 4:** Run all tests on both compilers and `check_k2emu.py`. Expected: 0 failed, no warnings.
- [ ] **Step 5:** Add the facts table to `NOTES.md` as "PANEL CONTROLS AND MIDI OUT", split into proven and inferred. Commit: `feat: wheels, pedals, LEDs, contrast and MIDI out`

### Task 2: Host sample rate

**Files:** Create `src/app/resampler.{h,cpp}`, `tests/test_app.cpp`. Modify `src/k2/output.h`, `tools/k2emu/main.cpp`, `tests/CMakeLists.txt`, `CMakeLists.txt` (library `k2_app`).

**Interfaces, produced** (namespace `k2::app`):

```cpp
class Resampler {                        // 48 kHz in; 8 channels
public:
    explicit Resampler(double outRate);
    int needed(int outFrames) const;     // input frames to push before pull(outFrames)
    void push(const double (*in)[8], int frames);
    void pull(double (*out)[8], int frames);
    double delay() const;                // input frames from input to output: half the kernel; 0 at 48 kHz
};
class k2::PairFilter { void process(double pairs[8]); };  // Output's two highpasses, for each of 8 channels
```

- [ ] **Step 1: Write the failing tests**
  - `resampler_same_rate`: at 48 000 the output equals the input, bit for bit, and `delay() == 0`.
  - `resampler_sine`: 1 kHz and 15 kHz at 44 100, 88 200, 96 000 and 192 000: each within 0.05 dB of its level, everything else at least 80 dB down.
  - `resampler_chunks`: outputs pulled in pieces of 1, 7 and 512 are equal, bit for bit.
  - `resampler_delay`: an impulse peaks at `delay() / (48000 / rate)`, within one frame.
  - `pair_filter_is_output`: the sum of the filtered pairs equals `Output`'s mix within 1e-12.
- [ ] **Step 2:** Run. Expected: fails to compile, then fails.
- [ ] **Step 3: Implement.** Take TS Reborn's filter (Kaiser beta 9, cutoff 0.92, 512 phases, 64 taps, wider when going down). A fixed ring buffer replaces its growing vectors. `Output` becomes a user of `PairFilter`, so `k2emu` WAV files stay as they are.
- [ ] **Step 4:** Run everything on both compilers; a `k2emu` WAV made before and after this task is equal. Commit: `feat: host sample rates`

### Task 3: The engine

**Files:** Create `src/app/spsc_ring.h`, `src/app/midi_split.h`, `src/app/engine.{h,cpp}`, `tests/rt_main.cpp`. Modify `tests/test_app.cpp`, `tests/CMakeLists.txt`.

**Interfaces, consumed:** Tasks 1 and 2. **Produced** (namespace `k2::app`):

```cpp
struct PanelEvent { enum Kind : uint8_t { Button, Wheel, Key } kind; uint8_t code; int16_t value; };  // Button: 1 down, 0 up. Wheel: clicks. Key: velocity, 0 = up
struct Picture { std::array<uint8_t, 240 * 64 / 8> pixels; uint8_t leds, contrast; };                 // row by row, bit 7 left

class MidiSplit {  // whole messages from a byte stream; running status expanded; real-time bytes alone, also inside others
public:
    template <class F> void feed(uint8_t byte, F&& message);  // message(const uint8_t*, int); a SysEx over 64 KB is dropped whole
};

class Engine {
public:
    static std::vector<uint8_t> factoryRam(const Roms&, std::string& err);  // hard reset; about 4 s
    // Powers on from ram and runs until the program page shows, at most 10 s of machine time, then 0.5 s more.
    static std::unique_ptr<Engine> create(const Roms&, const std::vector<uint8_t>& ram, std::string& err);
    void prepare(double rate, int maxBlock);  // audio stopped; the machine goes on where it was
    int latency() const;                      // host frames: round((resampler delay + Fx::kDelay) * rate / 48000)
    std::vector<uint8_t> ram() const;         // no render() at the same time
    // Any one thread:
    bool post(const PanelEvent&);             // false when 256 wait
    void set(Control c, int value);           // the last value wins
    bool picture(Picture& p);                 // true when there was a new one; at most 30 a second
    // Audio thread:
    void midi(int frame, const uint8_t* data, int size);  // before render(); frames of the coming block, rising
    void render(float* const out[10], int frames);        // Mix, A, B, C, D; a null pointer is left out
    void setVolume(float position);                       // 0..1
    template <class F> void midiOut(F&& message);         // after render(): (frame, data, size)
};
```

- [ ] **Step 1: Write the failing tests** in `test_app.cpp` (engine tests start from `savedRam()`)
  - `midi_split`: `90 3C 64 3E 64` gives two 3-byte messages; `F0 01 F8 02 F7` gives `F8`, then `F0 01 02 F7`; a stray data byte gives nothing; a 70 000-byte SysEx gives nothing and the next message is whole.
  - `engine_equals_machine`: at 48 kHz, notes at frame 0: pairs A to D equal `Machine::render` through `PairFilter`; Mix equals their sum times the volume gain.
  - `engine_block_sizes`: a 2 s phrase with notes, bends and program changes at odd frames, at 44.1 and 48 kHz, in blocks of 1, 64, 441, 4096 and changing sizes, also larger than `maxBlock`: equal output, bit for bit.
  - `engine_latency`: `Machine` with `effects = false` marks the first non-zero sample of a note; the engine's comes `latency()` frames later, within 2, at 44.1, 48 and 96 kHz.
  - `engine_controls`: 10 000 random `set` calls on all seven controls over 1 s, with a button press in the middle: MIDI Out ends with each control's last value, and the screen shows the button's effect.
  - `engine_picture`: two renders of 1600 machine frames give one new picture each only when 33 ms have passed; its pixels equal `Lcd::pixel`; after 10 s without reading, the next picture read is not older than 100 ms.
  - `engine_ram_any_time`: 12 copies at random moments of random playing, each starts again to the program page with the same program on channel 1.
  - `engine_restart_is_silent`: a new engine from the memory of one with held notes and pedal down: silent for 5 s.
  - `engine_first_start`: `factoryRam` equals `savedRam()` in size and starts to the program page with program 1.
- [ ] **Step 2: Write `rt_main.cpp`** (program `k2_rt_tests`, counts every `new` as TS Reborn's does): after `prepare` at 44 100 and 480 frames, 200 blocks with notes, program changes, a 1000-byte SysEx, all controls, buttons, pictures and MIDI Out allocate 0 times.
- [ ] **Step 3:** Build. Expected: missing names, then failures.
- [ ] **Step 4: Implement.**
  - A MIDI event at host frame N (counted since `prepare`) enters before machine frame `floor(N * 48000 / rate)`; the machine renders in pieces between events. This makes the delay the same for every note and block size.
  - Pieces of at most 256 machine frames, with fixed buffers.
  - Controls: seven atomics. Every 480 machine frames each value that changed is sent once, if `Scanner::room()` is over 64. After a start, only values away from rest are sent (rest: pitch wheel 8192, the others 0).
  - Pictures: every 1600 machine frames, if anything changed since the last one sent, into an `SpscRing<Picture, 4>`. When it is full, the picture is kept pending and tried again; `picture()` empties the ring and returns the newest.
  - `MidiSplit` keeps its 64 KB from construction. Mix gain is `0.25 * position * position`, reached in a straight line over 480 frames.
- [ ] **Step 5:** Run on both compilers, and both test programs with the sanitizers. Expected: 0 failed. Commit: `feat: real-time engine`

### Task 4: Finished voices cost nothing

**Files:** Modify `src/hobbes/hobbes.{h,cpp}`, `src/calvin/calvin.{h,cpp}`, `src/k2/machine.cpp`, `tests/test_hobbes.cpp`, `tests/test_sound.cpp`, `tests/check_programs.py`, `tools/k2emu/main.cpp` (`--no-sleep`).

**Interfaces, produced:** `bool Hobbes::sleeps = true;` (false: every connected voice is worked out), `bool Hobbes::asleep(int voice) const;`, `void Calvin::sample(int32_t out[kVoices], const bool asleep[kVoices])`.

A voice sleeps when both chip 2 rows have arrived at code `$4000` and its last two outputs were exactly 0. Any write that changes one of its DSP registers, or its sample chip's +$16, wakes it.

- [ ] **Step 1: Write the failing tests**
  - `hobbes_sleeps`: a voice with a note, then `$4000` written to +0 of both chip 2 rows: asleep 481 samples later; a new value in +0 wakes it.
  - `snd_sleep_changes_nothing`: 24 notes of 8 programs with releases, stolen voices and quick re-use of the same voices, 20 s: output equal, bit for bit, with `sleeps` true and false.
- [ ] **Step 2:** Run. Expected: both fail.
- [ ] **Step 3: Implement.** If the second test shows a difference that comes from a voice being used again without a fresh start, wake-up is wrong: find the write that marks the new note. If equality can't be reached, leave this task out and report it; the target is met without it.
- [ ] **Step 4:** `check_programs.py` compares both ways for every program (split into 4 processes at once). Expected: 199 of 199 equal.
- [ ] **Step 5:** Measure 24 voices held, 15 s after release, and idle, for programs 2, 98, 24, 99. Expected: after release within 2 points of idle. Commit: `perf: finished voices sleep`

### Task 5: The plugin without a panel

**Files:** Create `src/app/rom_id.{h,cpp}`, `src/app/host_clock.h`, `app/CMakeLists.txt`, `app/source/Processor.{h,cpp}`, `app/tests/app_tests.cpp`, `app/resources/icon.png`. Modify `CMakeLists.txt` (`option(K2_BUILD_APP OFF)`), `tests/test_app.cpp`, `README.md`.

**Preparation, no download:** copy `Ensoniq TS\build-app\_deps\juce-src` to `kurzweil\JUCE` and `Ensoniq TS\misc\ASIOSDK` to `kurzweil\ASIOSDK`, both outside the repository. `app/CMakeLists.txt` declares JUCE 8.0.16-security by `FetchContent`; configure with `-DFETCHCONTENT_SOURCE_DIR_JUCE=../JUCE -DK2_ASIO_SDK_DIR=../ASIOSDK`. Without an ASIO folder the app builds without ASIO.

**Interfaces, produced:**

```cpp
const char* k2::app::romName(const std::vector<uint8_t>& file);  // "eng_hi" ... "fx", or null: by size and FNV-1a hash
struct k2::app::HostClock {  // ppq: quarter notes at the block's start
    template <class F> void run(bool playing, double ppq, double ppqPerFrame, int frames, F&& byteAt);  // (frame, data, size)
};
class K2Processor : public juce::AudioProcessor {
public:
    k2::app::Engine* engine();         // message thread; null until ready
    juce::String message() const;      // why there is no engine, or a memory problem; empty when all is well
    bool setRomFolder(const juce::File&, juce::String& err);
    void restartMachine();             // power off and on, memory kept
    void eraseMemory();                // back to factory memory
    juce::AudioProcessorValueTreeState& params();
};
```

- [ ] **Step 1: Write the failing tests** in `test_app.cpp`
  - `rom_id`: each of the 14 files in `roms/` gets its name; one changed byte gives null.
  - `host_clock`: at 120 BPM and 48 kHz from ppq 0, 1 s gives `FA` and 48 `F8`, 1000 frames apart; the same in blocks of 1, 64 and 480; start at ppq 4 gives `F2 10 00`, `FB`; a jump of over 1/24 quarter gives `FC`, `F2`, `FB`; a drift of 0.001 quarter per block does not; stop gives one `FC`.
- [ ] **Step 2: Write the failing checks** in `app_tests.cpp` (a console program; settings in a temporary folder, set by the variable `K2_SETTINGS_DIR`; never the user's)
  - `buses`: Mix on, A to D off; switching A on gives pair A.
  - `parameters`: exactly the eight IDs of the Global Constraints. Defaults: volume 1, pitch wheel 0.5, the rest 0.
  - `state_round_trip`: program 84 on channel 1, 24 on 10, mod wheel 0.5; the state loaded into a new processor shows the same programs and parameter.
  - `state_without_roms`: a state loaded with no ROM folder, then saved: the memory part is unchanged, byte for byte. The same for a state with OS `9.99` and for one with a cut memory part; each gives a message and no crash.
  - `state_while_playing`: 30 saves from another thread during 10 s of playing: the audio equals a run without saves.
  - `state_order`: load before `prepareToPlay`, after it, and twice in a row; rate change 44.1 to 96 kHz with held notes: the notes go on, and stop on key-up.
  - `odd_blocks`: 1, 4096, and 1024 after `prepareToPlay(…, 512)`; mono Mix refused.
  - `first_start`: no memory anywhere: `prepareToPlay` returns within 1 s, the engine is ready within 30 s, and `factory-1.0C.nv` is written; the second start is ready within 2 s.
  - `memory_file` (standalone mode): saved on close; a file of the wrong size is kept as `memory-1.0C.nv.old` with a message.
  - `vst3_loads`: the built VST3 opens through JUCE's host, plays a note, saves and loads.
- [ ] **Step 3: Implement.**
  - ROM folder: every file up to 1 MB in the chosen folder and one level below is identified by content, so names don't matter. The message names what is missing. ROMs are read once per process and shared by all instances.
  - Memory used at a start: the project's; else, standalone, `memory-1.0C.nv`; else `factory-1.0C.nv`; else factory memory is made on a worker thread while `message()` says "First start: setting up the memory". Files live in `%APPDATA%\K2000 Reborn`, are written whole and then renamed. The standalone also saves every 60 s.
  - The constructor starts nothing, so a plugin scan stays quick. The engine is made at the first `prepareToPlay` or state load.
  - State: XML with `version="1"`, `os="1.0C"`, the parameters and the memory (zlib, base64). What can't be read is kept and written back until the user erases the memory.
  - A save copies the memory under `getCallbackLock()` and packs it afterwards. A new engine is made first, then swapped in under the same lock.
  - `setLatencySamples(engine->latency())`. MIDI Out goes to the host; `NEEDS_MIDI_OUTPUT TRUE`. The DAW clock is sent only in the plugin.
  - Icon: our own drawing, a screen with a wheel, no Kurzweil mark.
- [ ] **Step 4:** Build `build-app` (Release, x64) and run `k2_tests` and the app checks side by side. Expected: 0 failed, no warnings from our files. Commit: `feat: standalone app and VST3 without a panel`

### Task 6: The panel

**Files:** Create `app/source/Panel.{h,cpp}`, `app/source/Settings.{h,cpp}`. Modify `app/source/Processor.cpp`, `app/CMakeLists.txt`, `app/tests/app_tests.cpp`.

**Interfaces, consumed:** `Engine::post`, `set`, `picture`; `pairCode`; `K2Processor`. The positions, sizes, colours and labels are those of `docs/2026-12-24-panel.svg`: 1200 x 560, every control's `id` is its name in `src/k2/buttons.h` or its parameter ID.

- [ ] **Step 1: Write the failing checks** (offscreen; mouse events are handed to the component directly)
  - `panel_buttons`: for all 38 buttons a click in the middle of its rectangle posts its code down, then up. No two rectangles overlap.
  - `panel_pairs`: a right click on `soft1` or `soft2` posts `$28` down and up; on `enter` nothing. The button's partner is painted as pressed too.
  - `panel_controls`: dragging a wheel or slider sets its parameter with begin and end of the gesture; the pitch wheel returns to 0.5 on release; one step of the mouse wheel over the alpha wheel posts one click, a drag of 10 degrees posts one.
  - `panel_keys`: the leftmost key posts note 36, the rightmost 96; lower on the key is louder (1 to 127); dragging to the next key releases the first; closing the panel with a key down releases it.
  - `panel_screen`: the painted display equals the picture's pixels; a contrast of `$20` paints them lighter than `$60`.
  - `panel_messages`: without ROMs the display area shows the message and Settings opens the folder page.
  - `panel_sizes`: painted at 60 %, 100 %, 150 % and 200 %, saved as PNG files.
- [ ] **Step 2:** Run. Expected: they fail.
- [ ] **Step 3: Implement.** One component paints the panel and finds the control under the mouse from one table. A 30 Hz timer reads pictures and repaints only what changed. The window keeps its proportions, 60 % to 200 %, and the size is stored in the settings. Alpha wheel: 36 clicks a turn, as on the real one.
  Settings page: ROM folder, "Restart machine", "Erase memory" with a question first, version, licence (AGPLv3, no warranty, "Not affiliated with Kurzweil or Young Chang") and, in the standalone, JUCE's audio and MIDI page.
- [ ] **Step 4:** Look at the four PNG files next to the drawing: nothing cut off, all labels readable, the screen sharp. Run all checks. Commit: `feat: panel`

### Task 7: Whole checks and hand-over

**Files:** Modify `README.md`, `docs/2026-12-23-k2000-emulator-design.md` (both copies), `../decode/NOTES.md`.

- [ ] **Step 1: Speed.** The VST3 through JUCE's host, 24 voices with effects, programs 2, 98, 24, 99, 30 s each, at 44.1 and 48 kHz: percent of a core and the longest block of 128 frames. Expected: at most 25 %, no block over its own 2.7 ms.
- [ ] **Step 2: Together.** Four instances for 60 s with different programs in one process, saves and restarts in between: each equals the same instance played alone.
- [ ] **Step 3:** Run every test once more from a clean build, in parallel: both compilers, sanitizers, `k2_rt_tests`, app checks, `check_k2emu.py`, `check_programs.py`. Expected: 0 failed.
- [ ] **Step 4:** README: how to build, where the ROMs go, how to install. Design: section 8 stage 4 "built, waiting for the user", section 9 the name confirmed on 2026-12-24. Commit: `docs: stage 4 report`
- [ ] **Step 5:** Independent review of the whole branch, one pass of fixes, then stop. The user gets the paths of the app and the VST3, the command that copies the VST3 into place, and this list to try:
  1. Standalone: choose the ROM folder, wait for the first start, play with a MIDI keyboard, turn the wheel, change programs, edit one and save it, close and open again.
  2. FL Studio: load it, play a pattern on several channels, automate the mod wheel, save, close, open again: same programs, same sound.
  3. FL Studio: render to WAV and compare by ear with playing.

**Done means:** the user has played it in the standalone app and in FL Studio and accepts it.
