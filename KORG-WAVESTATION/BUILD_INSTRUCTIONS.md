# Build

Needed: CMake 3.22+, a C++20 compiler, Git. JUCE 9.0.4 is fetched by CMake.

## Windows x64

```powershell
cmake -S KORG-WAVESTATION/SOURCE -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release -- -m
ctest --test-dir build -C Release -j4 --output-on-failure
```

Result: `build\plugin\KorgWavestation_artefacts\Release\VST3\KORG WAVESTATION.vst3`. The C++ runtime is linked in.

GitHub Actions does the same: workflow **KORG WAVESTATION** in `.github/workflows/korg-wavestation.yml`, on every push that touches this folder, or by hand.
It also makes the ZIP and the installer, installs it silently, measures the installed plug-in, and runs pluginval and Steinberg's validator.

Installer by hand (Inno Setup 6), with the contents of the ZIP in `package`:

```powershell
iscc "/DStage=$PWD\package" "/DOut=$PWD" KORG-WAVESTATION\SOURCE\installer\KORG-WAVESTATION.iss
```

## Tools

| Program | Purpose |
|---|---|
| `ws_render_check <plug-in.vst3> [report.md] [--no-roms] [--all]` | plays a finished VST3 and measures it |
| `ws_ab`, `ws_ab_record` | comparison with another instrument, AB_TESTING.md |
| `ws_firmware <folder>` | checks and analyses ROM files |

## Linux (development and tests)

Packages: `ninja-build xvfb libasound2-dev libfontconfig1-dev libfreetype-dev libgl1-mesa-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev
libxi-dev libxinerama-dev libxrandr-dev`

```bash
cmake -S KORG-WAVESTATION/SOURCE -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
```

```bash
xvfb-run -a ctest --test-dir build -j4 --output-on-failure
```

| Option | Meaning |
|---|---|
| `-DWS_PLUGIN=OFF` | core and its tests only, without JUCE |
| `-DWS_SANITIZE=ON` | address and undefined-behaviour checks |
| `-DFETCHCONTENT_SOURCE_DIR_JUCE=<folder>` | use an existing JUCE checkout |

`WAVESTATION_ASSETS=<folder>` makes the plug-in look there instead of in *Documents\KORG WAVESTATION*. `SOURCE/tools/gen_tables.py` recreates
`Generated.cpp` from an Edisyn checkout; `ws_export_docs <folder>` recreates PARAMETER_MAP.json and EFFECTS_SPECIFICATION.md.
