# Development state, 2026-12-31

**Experimental.** The plug-in is complete as software and silent until its owner's sounds are there. Its sound has never been compared with an instrument.

| Part | State |
|---|---|
| Engine, effects, wave sequences, vector | working, tested with synthetic waves |
| Panel, LCD, editing, performance selection | working, tested |
| SysEx, ROM and WAV import | working, tested with synthetic files |
| Windows x64 build | see BUILD_STATUS.md |
| Factory waves and performances | waiting for the files |

## What to do when the files arrive

1. System ROMs and wave ROMs: `ws_firmware <folder>`. Checks them, searches for the wave names and shows the table's record size.
2. Read the table's records (start, loop, end, root key), check the sample coding by looking at the first waves, write the map as CSV and test it.
3. `.syx`: import, look at the report, compare names with the published lists, fill FACTORY_LIBRARY_MANIFEST.json.
4. Recordings: HARDWARE_COMPARISON.md; measured constants go into `SOURCE/core/Calibration.h`.

Tasks: TASKS.json. Obstacles: BLOCKERS.md. Rules: CLAUDE.md.
