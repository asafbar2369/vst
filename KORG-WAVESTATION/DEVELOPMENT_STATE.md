# Development state, 2027-01-01

**Playable, version 0.2.0.** The sound has never been compared with an instrument.

| Part | State |
|---|---|
| Engine, wave sequences, vector, modulation | working; control values compared with the SR's operating system |
| Effects | the firmware's own programs on a chip model; approximations without the firmware |
| Waves | 119 of 484 from the owner's EX ROMs; the rest computed substitutes or silent |
| Factory library of the SR | complete: 550 performances, 385 patches, 352 sequence slots |
| Panel, LCD, editing, performance selection | working, tested |
| Windows x64: VST3, standalone, installer | see BUILD_STATUS.md |

## When 814 to 817 arrive

Put them in `ROMS` with the SR firmware. `WaveScan` maps them by itself and writes `wavemap-report.txt`. If a check fails, read that report first: the coding of these
four chips is the one thing that could only be tested with generated ROMs.

## When recordings arrive

AB_TESTING.md, HARDWARE_COMPARISON.md. Measured constants go into `SOURCE/core/Calibration.h`.

Tasks: TASKS.json. Obstacles: BLOCKERS.md. Rules: CLAUDE.md.
