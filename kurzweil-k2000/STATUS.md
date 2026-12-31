# Where this project stands, and how to go on

Version 2.0.0, 31 December 2026.

## Works

- The original OS v3.87C runs on the emulated K2000, with V.A.S.T.: 31 algorithms, 24 voices, 16 channels.
- VST3, app and installer for Windows x64 are built, installed, loaded, started and uninstalled on GitHub. pluginval passes at level 10.
- The window after the design picture, at 50 to 200 %. Every control works the machine. Pages for V.A.S.T., modulation, effects, programs
  and setup.
- 24 voices take 27 to 46 % of one core at 2.8 GHz, with blocks of 128.
- The factory programs of four setup ROMs, by name, and the DigiTech unit with its own firmware: reverb, chorus, delay.
- The installer and the setup page take your ROM files once, by content, whatever their names are.

## Unfinished

| What | What it needs |
|---|---|
| The sound of the factory programs | sample ROMs (8 files of 1 MB) |
| The display's own letters | display font (1 file) |
| RM-1 and RM-2 | their ROMs (4 files each), optional |
| Proof against hardware | recordings of a K2000, with program, note and velocity |
| A try in FL Studio 25 | a Windows computer with it |

Until the sample ROMs are there, factory programs that play them are silent or incomplete. Init Saw, Init Square and Init Sine (200 to
202) sound.

## Known errors

- Program 194, layers 15 and 16, sounds steadier than on a K2000 (reported by K2VAST's author; cause unknown).
- What else differs: [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md).

## Go on

1. Build: `tools\dist.ps1` on Windows, `tools/dist.sh` on Linux. CMake gets JUCE 8.0.16 by itself; with a copy at hand, add
   `-DFETCHCONTENT_SOURCE_DIR_JUCE=path`.
2. Put the ROM files into `roms/` and run `tools/run_tests.sh`: the blocked checks start by themselves.
3. The window's pictures come from `tools/gui/make_art.py`, its lettering from `tools/gui/fit_lettering.py`.

Where things are: engine in `src/`, window and plugin in `app/`, pictures and fonts in `app/resources/`, checks in `tests/` and `app/tests/`,
what was measured in [QA_REPORT.md](QA_REPORT.md) and [HARDWARE_ACCURACY_REPORT.md](HARDWARE_ACCURACY_REPORT.md).
