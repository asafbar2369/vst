# Building

Needs CMake 3.22, a C++20 compiler (Visual Studio 2022 on Windows) and internet access for JUCE 9.0.4.

    cmake -S . -B build -A x64
    cmake --build build --config Release --parallel

Results: `build/P5_artefacts/Release/VST3/Prophet-5.vst3` and `.../Standalone/Prophet-5.exe`. ASIO support is
built in; JUCE 9 brings the headers. `-DP5_JUCE_DIR=<path>` uses a local JUCE. `-DP5_BUILD_PLUGIN=OFF` builds
the engine and its tests without JUCE.

Installer: copy the two results, `docs` and `LICENSE` (as `LICENSE.txt`) to `stage/VST3`, `stage/Standalone`,
`stage/docs`, `stage/`, then `ISCC.exe installer\P5.iss`. `.github/workflows/prophet5.yml` does all of this on
GitHub's Windows machines. ROM files never go into the repository or its public builds.

**Private build with your ROM files:** run `tools/embed_roms.py` on the two staged binaries before ISCC (`ROM_MANIFEST.md`).

## Tests

    dsp_tests                              circuit models; no ROMs needed
    firmware_tests <ROM folder> [group]    the whole instrument. Groups: boot tuning tuning2 tuning3 pitch a440 wheel
                                           voices programs state modulation envelopes service cassette sound output drift rates load
                                           format intervals presets1 to presets5 (pitch of every preset on 61 keys)
    plugin_tests                           the plugin; finds the ROMs as the plugin does (ROMs folder beside it)
    plugin_tests presets                   all 153 presets through the plugin, with levels
    plugin_tests sync                      knobs and lights against the sound, for every preset and way of changing it
    plugin_tests programs                  the recorded programs' file: several instances, damage, no rights to write
    plugin_tests keys                      preset navigation in a real window
    plugin_tests gui                       the panel: every control by mouse, lettering that touches nothing, lights
    plugin_tests cost                      allocations on the audio thread, load of the window
    plugin_tests window                    toolbars, menus, browser
    plugin_tests library | import          search, sorting, favorites | reading and writing presets and banks
    plugin_tests saving | slots            saving, INIT, tuning modes | the user's own programs in corrected pitch
    plugin_tests concurrent                several programs saving at once, and ended in the middle of it
    vst3_host <old> write <folder>         lets an older version save 40 projects and play them;
    vst3_host <new> compare <folder>       opens and plays the same with the new one, bit for bit
    vst3_host <new> compare <folder> <out>, passages.py <folder> <out>
                                           for a version whose circuits changed on purpose: compares them as sound.
                                           Built with -DP5_FILTER_1_3_0 the filter calculates as before 1.3.1, to show that nothing else changed
    plugin_tests old <folder>              those projects in corrected pitch
    vst3_host <vst3> windows               opens, resizes and closes the window 40 times
    plugin_tests banks <folder>            writes the built-in libraries as .p5bank files
    plugin_tests shots <folder>            pictures of the window in several sizes
    bench [seconds]                        processor load for every sample rate and buffer size
    ab_render, ab_compare.py               A/B comparison of two engine builds on all 40 programs
    hardware_compare.py, note_render.cpp   comparison with recordings of an instrument
    plugin_tests soak <minutes>            random playing with everything moving
    vst3_host "Prophet-5.vst3"             loads the finished plugin as a host does and plays it
    python3 tests/spice/compare.py <filter_trace> [1/4]     the filter against ngspice, 31 cases, or a part of them
    p5render <ROM folder> 1-1 out.wav 48,55,64        plays a program into a WAV file

Exit code 77 means "not run, no ROM files".

`tests/windows/selftest.ps1` runs all of this on a Windows computer, with the setup program, pluginval and the
application, and writes PASS, FAIL or NOT RUN for each. Every program it
starts keeps its data in a temporary folder (environment variable `P5_DATA_DIR`), and it compares the user's own files before and
after. The GitHub workflow runs it without ROM files.

## Pictures and fonts

Nothing of the panel is a bitmap except the wood. `tools/make_walnut.py` calculates `assets/walnut.jpg`; `tools/make_fonts.py` cuts the two
panel fonts from Saira. Both results are in the repository, so building needs neither script.
