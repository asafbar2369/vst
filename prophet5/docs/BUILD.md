# Building

Needs CMake 3.22, a C++20 compiler (Visual Studio 2022 on Windows) and internet access for JUCE 9.0.4.

    cmake -S . -B build -A x64
    cmake --build build --config Release --parallel

Results: `build/P5_artefacts/Release/VST3/P5 Rev 3.vst3` and `.../Standalone/P5 Rev 3.exe`. ASIO support is
built in; JUCE 9 brings the headers. `-DP5_JUCE_DIR=<path>` uses a local JUCE. `-DP5_BUILD_PLUGIN=OFF` builds
the engine and its tests without JUCE.

Installer: copy the two results, `docs` and `LICENSE` (as `LICENSE.txt`) to `stage/VST3`, `stage/Standalone`,
`stage/docs`, `stage/`, then `ISCC.exe installer\P5.iss`. `.github/workflows/prophet5.yml` does all of this on
GitHub's Windows machines. ROM files never go into the repository or the build.

## Tests

    dsp_tests                              circuit models; no ROMs needed
    firmware_tests <ROM folder> [group]    the whole instrument. Groups: boot tuning tuning2 tuning3 pitch wheel
                                           voices programs state modulation envelopes service cassette sound rates load
    plugin_tests                           the plugin; finds the ROMs as the plugin does (ROMs folder beside it)
    python3 tests/spice/compare.py <filter_trace>     the filter against ngspice
    p5render <ROM folder> 1-1 out.wav 48,55,64        plays a program into a WAV file

Exit code 77 means "skipped, no ROM files".
