# Where this project stands, and how to go on

Version 2.0.0, 31 December 2026.

Codex continuation: see [CODEX_QA_REPORT.md](CODEX_QA_REPORT.md) for the post-2.0.0 bit-exact optimizations, focused and broad local results, and remaining release gates. Deadline overruns are still open; no new Windows/FL Studio validation is claimed by that report.

## Works

- The original OS v3.87C runs on the emulated K2000, with V.A.S.T.: 31 algorithms, 24 voices, 16 channels.
- VST3, app and installer for Windows x64 are built, installed, loaded, started and uninstalled on GitHub. pluginval passes at level 10.
- The window after the design picture, at 50 to 200 %. Every control works the machine. Pages for V.A.S.T., modulation, effects, programs
  and setup.
- The installer and the setup page take your ROM files once, by content, whatever their names are.

## Unfinished

| What | What it needs |
|---|---|
| 199 factory programs, factory setups and keymaps | setup ROM v1.2TS (2 files) and sample ROMs (8 files) |
| Effects: reverb, chorus, delay | effects ROM (1 file) |
| The display's own letters | display font (1 file) |
| RM-1 and RM-2 | their ROMs (4 files each), optional |
| Proof against hardware | recordings of a K2000, with program, note and velocity |
| A try in FL Studio 25 | a Windows computer with it |
| Memory check of the window with the sanitizers | about an hour of building; the engine's part is done |

Until the ROMs are there, the only programs are Init Saw, Init Square and Init Sine (200 to 202).

## Known errors

- With all 24 voices and small buffers, some blocks can come too late on a slow computer, which clicks. Use a buffer of 256 or more. Checks:
  `app_no_late_blocks`, `speed`.
- Program 194, layers 15 and 16, sounds steadier than on a K2000 (reported by K2VAST's author; cause unknown).
- What else differs: [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md).

## Go on

1. Build: `tools\dist.ps1` on Windows, `tools/dist.sh` on Linux. CMake gets JUCE 8.0.16 by itself; with a copy at hand, add
   `-DFETCHCONTENT_SOURCE_DIR_JUCE=path`.
2. Put the ROM files into `roms/` and run `tools/run_tests.sh`: the blocked checks start by themselves.
3. Next for speed: the engine's time per voice, in `src/hobbes` and `src/calvin`.
4. The window's pictures come from `tools/gui/make_art.py`, its lettering from `tools/gui/fit_lettering.py`.

Where things are: engine in `src/`, window and plugin in `app/`, pictures and fonts in `app/resources/`, checks in `tests/` and `app/tests/`,
what was measured in [QA_REPORT.md](QA_REPORT.md) and [HARDWARE_ACCURACY_REPORT.md](HARDWARE_ACCURACY_REPORT.md).
