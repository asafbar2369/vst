# Reuse of the K2000 project

**Reference:** the session link supplied on 2026-12-31 leads to the session "Kurzweil K2000 VST3 emulator". The shared web page refuses automated access
(HTTP 403). The session belongs to the same account, so its record was read directly. Its code is on the branch `claude/focused-ride-6tsvtn` of this
repository, commit `6d62f24`, and was read in a separate checkout. **Nothing in it was changed.** The owner's K2000 session holds some work that was never
pushed; that part was not available.

**Licence:** AGPL-3.0, the same as here, so code may be taken over with its notice.

| Component (in `kurzweil-k2000/` unless noted) | Class | What was done | Result |
|---|---|---|---|
| `.github/workflows/k2000-unofficial.yml`, Windows part (passed on 2026-12-31) | REUSE WITH ADAPTATION | same runner, generator, checks folder and artifacts; ASIO, installer and app removed; Steinberg's validator and a check for x64 added | see BUILD_STATUS.md |
| pluginval 1.0.4 at strictness 10 | REUSE DIRECTLY | same version and options | see BUILD_STATUS.md |
| `app/tests/app_tests.cpp`: finished VST3 loaded through a plug-in host, all rates and block sizes | REUSE WITH ADAPTATION | rewritten for this plug-in as `TESTS/host_tests.cpp`, with state, automation, program change and eight instances | passed on Linux |
| Building without a C++ redistributable; portable GUI tests without a desktop window | REUSE DIRECTLY | settings and method | passed |
| Visual Studio lessons: `M_PI`, `this` captured in nested lambdas | REUSE DIRECTLY | code checked for both | nothing found |
| `tools/dist.ps1` | REUSE WITH ADAPTATION | packaging steps moved into the workflow | see BUILD_STATUS.md |
| Status classes in reports (passed, blocked …) | REUSE DIRECTLY | used in QA_REPORT.md | |
| `tools/installer.nsi` | REFERENCE ONLY | the installer here is a new Inno Setup script | |
| `app/source/Panel.cpp`, `Art.cpp`, `resources/art` | REFERENCE ONLY | belongs to another front; it is built on an enlarged picture, while this panel is drawn from vectors | |
| `app/source/RomFolder.cpp`, `src/` ROM scan | REFERENCE ONLY | this project already identifies ROMs by CRC-32 and SHA-1 | |
| `app/source/Librarian.cpp`, `src/objects` | INCOMPATIBLE | K2000 object format | |
| `src/`: 68000, HD6303, TMP68301, SCSI, sound chip | INCOMPATIBLE | the WAVESTATION has an H16 and other chips | |
| `src/` effects (DigiTech) | INCOMPATIBLE | another algorithm family; would falsify the sound | |
| `tools/get_roms.py` | INCOMPATIBLE | downloads ROMs; the owner supplies them here | |
| macOS build | UNVERIFIED | not looked at | |

No synthesis, sample or effects code came from there, so the behaviour of the WAVESTATION engine is unchanged; its tests gave the same results before and after.

## MAME

Source: <https://github.com/mamedev/mame>, commit `7a9fbaed`, BSD-3-Clause for these files (AJR). Read only.

| Component | Class | What was done | Result |
|---|---|---|---|
| `korg/korgws.cpp`: ROM names, sizes, CRC-32, SHA-1, interleaving, address of the system ROM | REUSE DIRECTLY | table in `core/Waves.cpp`, images in `core/Roms.cpp`; all 16 entries compared again with the source | passed with synthetic data and with the user's SR and EX firmware and EX wave ROMs |
| `cpu/h16/hd641016.cpp`: reset vectors | REUSE DIRECTLY | the order here was wrong (start address first) and has been corrected to stack pointer, start address | passed |
| `cpu/h16/h16dasm.cpp`, `.h` | REUSE DIRECTLY | unmodified copy in `SOURCE/third_party/mame`; used by `ws_firmware`, not by the plug-in | passed: known opcodes, 128 KB of random bytes |
| `cpu/h16/hd641016.cpp`: execution | INCOMPATIBLE | there is none, it is a stub | |
| `cpu/m6502/m3745x`: panel processor | REFERENCE ONLY | its ROM has no dump; the panel is rebuilt from the manuals | |
| `korg/korgm1.cpp`: port of the MDE chip in the M1 | REFERENCE ONLY | names only, no register description | |

## Lemus

<https://github.com/lemus-dev/lemus>, AGPL-3.0. `mde.cpp` and `mde.h` (effects chip) copied and changed, REUSE WITH ADAPTATION. Details: LEMUS_ARCHITECTURE_ANALYSIS.md.

The older RMX16 plug-in at the root of the repository was not touched either.
