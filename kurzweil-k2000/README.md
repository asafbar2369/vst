![KURZWEIL K2000: the front panel](docs/panel.png)

# KURZWEIL K2000

**An unofficial emulator. Not made by, affiliated with or endorsed by Kurzweil or Young Chang.** Based on
[K2000 Reborn](https://github.com/rommix0/kurzweil-k2000-reborn) by Anthony C. Bartman and
[K2VAST](https://github.com/leonardolopezchavira/k2vast) by leonardolopezchavira; see [NOTICE.md](NOTICE.md).

An emulator of the Kurzweil K2000's hardware, as a VST3 and an app for 64-bit Windows and Linux, and for macOS on Apple Silicon. It
runs the K2000's original operating system, v3.87C (Calvin), so the pages, the programs and the synthesis are those of the real machine.

**No ROM is included, and without ROMs it is silent.** You need dumps of your K2000's ROMs. The installer, or the plugin, imports them
once; the [guide](docs/guide.md#1-rom-files) lists them. What has been checked against what is in the
[accuracy report](HARDWARE_ACCURACY_REPORT.md) and the [QA report](QA_REPORT.md), and what is missing or not known in
[known limitations](KNOWN_LIMITATIONS.md).

## Features

- 24 voices, all 31 algorithms, the effects unit, the sequencer, and 64 MB of sample RAM.
- The front of a K2000: its live display, every button, the data wheel, the sliders and wheels, and five octaves of keys.
- V.A.S.T. and MOD: the algorithm as a picture, every function and setting, layers, envelopes to draw, LFOs, ASRs, FUNs, undo and redo.
- FX and BROWSE: an effects editor, and a browser with search, favourites and `.krz` import and export.
- Five stereo outputs: the mix, and the pairs A to D, dry as on the K2000's separate jacks.
- Eight macros and all of the panel's controls for automation. MIDI in and out, and the DAW's clock.
- Setup ROMs v1.2TS (the original 199 programs), K2VX v5.00, v1.0 and v6.0. RM-1 Orchestral and RM-2 Contemporary, when you have them.
- A floppy and two SCSI drives for disk images, and loose `.KRZ`, `.K25`, `.K26`, `.MID`, `.WAV` and `.AIF` files.
- A window of any size, sharp on any screen.

## Getting started on Windows

1. Put your ROM files, or their .zip, next to the installer or anywhere else.
2. Run the installer. It asks for the ROM files once, checks them, and stores them for every user of the computer.
3. In FL Studio: Options, Manage plugins, Find installed plugins. Add `KURZWEIL K2000`, choose a program with BROWSE, and play.

Without the installer: copy the folder `KURZWEIL K2000.vst3` to `C:\Program Files\Common Files\VST3` (Linux: `~/.vst3`, macOS:
`~/Library/Audio/Plug-Ins/VST3`), start your DAW, and drop your ROM files on the plugin's window, once.

## Building

You need CMake and a C++17 compiler: Visual Studio 2022 on Windows, GCC and Ninja on Linux. JUCE 8.0.16 is downloaded, or
taken from `-DFETCHCONTENT_SOURCE_DIR_JUCE=<folder>`.

The app and the VST3, on Windows:

    cmake -S . -B build-app -G "Visual Studio 17 2022" -A x64 -DK2_BUILD_APP=ON -DK2_ASIO_SDK_DIR=<ASIO SDK folder>
    cmake --build build-app --config Release

On Linux use `-G Ninja -DCMAKE_BUILD_TYPE=Release` in place of `-G "Visual Studio 17 2022" -A x64`, and leave out the ASIO
SDK. Without it the Windows app has the Windows audio drivers only. Both programs are then in
`build-app/app/K2000Unofficial_artefacts/Release`.

On macOS 11 or later, with the Xcode command line tools:

    cmake -S . -B build-app -DCMAKE_BUILD_TYPE=Release -DK2_BUILD_APP=ON
    cmake --build build-app --parallel

`tools/dist.ps1` (Windows), `tools/dist.sh` (Linux) and `tools/dist-mac.sh` (Apple Silicon) make the release archives.

With NSIS installed, `tools/dist.ps1` makes the Windows installer too. GitHub builds and checks all of it on every push:
`.github/workflows/k2000-unofficial.yml` at the root of the repository.

## Testing

`k2_tests`, `k2_rt_tests` and `k2_app_tests` say PASS, FAIL, SKIPPED or BLOCKED for each check; BLOCKED ones say which ROM they need.
`tools/run_tests.sh PROGRAM OUT [JOBS] [TEXT] [--timeout SECONDS]` (or `python tools/run_tests.py ...` on Windows)
runs each in its own process, with a per-test deadline and fresh RAM cache. A crash/timeout is FAIL even if a PASS marker was printed.
Use authorized local ROM dumps only. `python tools/import_roms.py <local ROM ZIP or folder> --into roms` verifies exact, recognized dumps
and imports partial sets without needing JUCE. Exit 3 means the OS pair is present but the base set is incomplete.
It does not guess unsupported variants or fetch ROMs. The 68000 is compared with the vectors of
[SingleStepTests](https://github.com/SingleStepTests/m68000):

    python tools/m68k_harte/convert_singlestep.py <m68000 checkout>/v1 <folder>
    tools/m68k_harte/check.sh build/m68k_harte <folder>

`python tools/get_roms.py <folder with your ROM dumps>` copies the files the tests need to `roms/`. The engine without the
app needs no JUCE:

    cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64
    cmake --build build-msvc --config Release
    build-msvc\Release\k2_tests.exe
    python tests/check_k2emu.py build-msvc/Release/k2emu.exe roms k2.nv
    python tests/check_programs.py build-msvc/Release/k2emu.exe roms k2.nv

The last two need a saved memory file, `k2.nv`, made below. The last one plays all 199 programs.

The app's tests are `k2_app_tests.exe app_` in the `build-app` folder. `speed` instead of `app_` measures the plugin (a
minute, on a quiet computer).

For a shorter headless measurement with the private 3.87C engine ROM pair, build and run `k2bench 1500`. It reports observed
128-frame render time at 48 kHz (24 voices), peak, late block count and deterministic audio hash. It is not a substitute for the
hosted VST3 speed and disk-load tests (nor does a host scheduling spike establish an emulator bug).

On Linux with GCC or Clang, a separate instrumented app build can check both engine and GUI memory access:

    cmake -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DK2_BUILD_APP=ON -DK2_SANITIZE=ON
    cmake --build build-asan --target k2_tests k2_app_tests --parallel 2
    ASAN_OPTIONS=detect_leaks=1 python3 tools/run_tests.py build-asan/k2_tests qa-asan-engine 1 --timeout 300
    ASAN_OPTIONS=detect_leaks=1 xvfb-run -a python3 tools/run_tests.py "$(find build-asan -name k2_app_tests -type f | head -1)" qa-asan-app 1 --timeout 600

Do not interpret a ROM-blocked sanitizer test or a silent pluginval run as proof of audio or GUI reliability with ROMs.
Timed performance tests are intended for Release, not instrumented builds.

### k2emu, without a window

`k2emu` runs the machine from the command line; alone, it lists its options. This goes from blank memory to the program
page and keeps the memory:

    build-msvc\Release\k2emu.exe --run 48000 --screen --ram-out k2.nv

And this plays the vibes program into a file:

    build-msvc\Release\k2emu.exe --ram-in k2.nv --run 3000 --midi C054 --run 1000 --wav vibes.wav --midi 903C64 --run 2000 --midi 803C40 --run 3000

## Licence

[AGPLv3](LICENSE). See [NOTICE.md](NOTICE.md) for whose work is in here.
