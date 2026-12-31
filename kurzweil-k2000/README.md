![K2000 Unofficial: the front panel, without ROMs](docs/panel.png)

# K2000 Unofficial

**An unofficial emulator. Not made by, affiliated with or endorsed by Kurzweil or Young Chang.** Based on
[K2000 Reborn](https://github.com/rommix0/kurzweil-k2000-reborn) 1.3.0 by Anthony C. Bartman; see [NOTICE.md](NOTICE.md).

What has been checked against what is in the [accuracy report](HARDWARE_ACCURACY_REPORT.md), what differs from a K2000 or is not
known in [known limitations](KNOWN_LIMITATIONS.md).

An emulator of the Kurzweil K2000 synthesizer, as a standalone app and a VST3 for 64-bit Windows and Linux and for macOS on Apple
Silicon. It runs the K2000's original operating system and the original firmware of its effects unit, so the pages, the
programs and the editing are those of the real machine.

**ROMs are not included.** You need dumps of a K2000's ROMs; the [guide](docs/guide.md#1-rom-files) lists which.

## Features

- Runs OS v3.87C or v1.0C. The ROMs of one version are enough; with both, Settings switches between them.
- 24 voices, all 31 algorithms, the effects and the sequencer.
- The whole front panel: display (light or dark), a slate or indigo case, buttons, Alpha Wheel, five octaves of keys, wheels, pressure, pedals.
- MIDI in and out, and the DAW's clock.
- Five stereo outputs: the mix, and the output pairs A to D, dry as on the K2000's separate jacks.
- Base PCM sample ROM plus optional RM-1 Orchestral and RM-2 Contemporary expansion ROMs.
- Recognizes Setup ROM v1.2TS, K2VX v5.00, v1.0 and v6.0. v1.2TS is the original K2000 base bank (programs 1–199,
  including 127 `Touch Down`) and is used by default when present. Settings switches between the Setup ROMs, each with its
  own memory; K2VX v5.00 adds the 600–799 VX programs, Contemporary 800–899 and Orchestral 900–999 (see the
  [guide](docs/guide.md#1-rom-files)).
- With K2VX v5.00 selected, K2VP presets (`K2VPBASE.KRZ`) load through Disk mode into user bank 200–398.
- 64 MB of sample RAM, saved with the DAW's project.
- A floppy and two SCSI drives, for floppy, hard disk and CD images.
- Loads loose `.KRZ`, `.K25`, `.K26`, `.MID`, `.WAV` and `.AIF` files: drop them on the window.

## Getting started

1. On Windows, run the installer, which puts everything in its place. Or unpack the release:
   - **Standalone app**: start `K2000 Unofficial` from the unpacked folder.
   - **VST3**: copy the folder `K2000 Unofficial.vst3` to `C:\Program Files\Common Files\VST3` (needs an administrator) or, on
     Linux, to `~/.vst3`. Then let your DAW scan for plugins.
   - **Audio Unit**, on macOS, for DAWs without VST3 such as Logic Pro: copy `K2000 Unofficial.component` to
     `~/Library/Audio/Plug-Ins/Components`, then start your DAW again.
2. Put your ROM files in one folder. Their names don't matter, and .zip files are fine.
3. Press **Settings**, then **Choose the ROM folder**. A message names what is missing. The very first start sets up the
   memory and takes some seconds.
4. Turn the big wheel to choose a program, and play.

The [guide](docs/guide.md) explains the panel, disks, what is saved where, and what differs from a real K2000. What the
K2000 saves to a disk goes straight into the image file, so keep copies of images you care about.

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

`k2_tests`, `k2_rt_tests` and `k2_app_tests` print how many checks passed, were skipped and failed. Without ROMs a third of the engine checks and two thirds of the app checks
are skipped. The 68000 is compared with the vectors of [SingleStepTests](https://github.com/SingleStepTests/m68000):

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

### k2emu, without a window

`k2emu` runs the machine from the command line; alone, it lists its options. This goes from blank memory to the program
page and keeps the memory:

    build-msvc\Release\k2emu.exe --run 3000 --press enter --run 45000 --screen --ram-out k2.nv

And this plays the vibes program into a file:

    build-msvc\Release\k2emu.exe --ram-in k2.nv --run 3000 --midi C054 --run 1000 --wav vibes.wav --midi 903C64 --run 2000 --midi 803C40 --run 3000

## Licence

[AGPLv3](LICENSE). The panel's lettering is Nimbus Sans Narrow, copyright (URW)++ Design & Development, AGPLv3 with a font
exception.

Not affiliated with Kurzweil or Young Chang. Their names are used only to say what is emulated.
