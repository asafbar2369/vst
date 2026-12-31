# Codex continuation of 2.0.0 — 31 December 2026

Base: `979aef5f2346d028700755fac7ffccff5ee11e4c` on `claude/focused-ride-6tsvtn`.
This is a proposed continuation, not a new verified Windows release. The original Claude QA report remains intact.

## Changes

- Calvin: skip four mathematically zero outer taps, and walk adjacent wrapped sample addresses rather than divide at every edge tap. The fixed-point table, interpolation, rounding and filter remain unchanged.
- Hobbes: reuse the sleep decision calculated for the same sample; do not rebuild translated microcode for live pan/gain writes that leave an output enabled. Configuration writes, output-enable transitions and microcode writes still invalidate the translation.
- New deterministic Calvin regression (forward/reverse/bidirectional/noise, tiny loops, ramps, sleeping and past-sample recovery) checks against the unmodified 2.0.0 result.
- New live-routing translation vs. interpreter regression.
- New ROM-free test runner: individual process timeout, actual exit status and exact result marker, fresh private cache. The original shell command remains a wrapper. The VST3 speed test now fails instead of returning a false pass when plugin discovery fails, and handles a failed instance.
- New headless k2bench (firmware, 24 voices, no DAW), partial verified ROM importer, and opt-in Linux sanitizer build configuration.
- Corrected documented k2rom --into syntax. No ROM bytes are included or uploaded.

## Local evidence

The user's two supplied engine ROMs were checked at 524,288 bytes each against the project's existing FNV-1a allowlist. Only those two were installed locally; the Setup, PCM, FX and font sockets were not populated. No original factory bank, original effects or hardware audio comparison was possible.

Build: Linux, GCC 14.2, C++17, -O3, -DNDEBUG, -ffp-contract=off. CMake, JUCE and the required graphical development libraries were not installed here, so the portable engine/tests were compiled directly using the source lists from CMake. The change to the JUCE app test and the CMake/packaging changes require GitHub/desktop verification.

| Check | Result |
|---|---|
| Engine suite after Calvin + sleep optimization (339 named checks) | 319 PASS, 0 FAIL, 2 SKIPPED, 18 BLOCKED |
| All 31 V.A.S.T. algorithm checks in that suite | PASS against existing reference hashes and interpreter |
| Translation checks after the final live-routing optimization | 6 PASS (including new routing regression), 0 FAIL |
| Final audio-thread allocation suite | 4 PASS, 0 FAIL, 0 BLOCKED |
| Calvin complete focused ASan/UBSan suite | 20 PASS, 0 address/UB findings with leak check off |
| LeakSanitizer | BLOCKED in this executor: fatal ptrace limitation; not a pass |
| ROM importer | verified supplied pair, byte-identical local copies; correctly reports 12 missing base ROMs and exit 3 |
| Test-runner fixture | real PASS, BLOCKED, nonzero exit after apparent PASS, timeout, missing marker all classified correctly |
| Windows VST3/EXE/installer and JUCE app/GUI under sanitizer | NOT RUN locally; CI/desktop needed |
| FL Studio 25 | BLOCKED: no FL Studio desktop |
| Hardware null test | BLOCKED: no reference K2000 recordings |

The broad 339-check suite preceded the final pan/gain invalidation optimization. The affected translation and realtime checks were rerun on the final source; the broad suite was not repeated in its entirety after that narrow change. The release gate remains open.

### Audio and timing

Synthetic Calvin regression hash, baseline and optimized: `dda08ef0b781df13`.

A diagnostic headless benchmark using the privately supplied original 3.87C engine and the project's **synthetic test bank** (no factory sample data), 24 sounding voices, 48 kHz, 128 frames (2.667 ms deadline), 1,500 blocks per test program. Effects disabled. Same program sequence and state in both runs.

| Program | Original p50 ms | Final p50 ms | Original late blocks | Final late blocks | Both audio hashes |
|---|---:|---:|---:|---:|---|
| 2 | 0.334 | 0.317 | 51 | 7 | 2399d5c47a972631 |
| 98 | 0.315 | 0.288 | 34 | 1 | 2f61d8ef65f00c7d |
| 24 | 0.334 | 0.315 | 38 | 4 | b4ea446c611efa51 |
| 99 | 0.325 | 0.311 | 9 | 2 | 0d6b810540a9ec69 |

This particular sequential run improved the observed timing but is not a controlled hardware/DAW benchmark. Earlier alternating measurements with the intermediate optimization varied greatly in deadline misses. Final late blocks still occurred both in wall-clock and per-thread CPU measurements. The original hosted `speed` and `app_no_late_blocks` failures remain **OPEN**. Do not relax limits or claim clicks are solved. Try a 256/512-frame DAW buffer pending a real hosted benchmark.

## Next gates (Claude / Codex handoff)

1. Check CI on the exact continuation commit; collect Windows binaries and current checks. Repeat the broad suite locally using the actual ROM set (never on public CI).
2. Import the authorized/private missing ROMs via `tools/import_roms.py` or existing `k2rom`. Base needs setup v1.2TS high/low, eight base sample chips, FX, and LCD font. Expansion ROMs are optional.
3. With full ROM set, verify all 199 original factory programs, factory setups/keymaps, and DigiTech effects against the real hardware. Test optional expansions only if available.
4. Run the JUCE app/GUI sanitizer build and leak check on an environment that supports LSan, and inspect exported window screenshot at 50/100/200% scaling. Run the existing hosted performance tests with ROMs, FL Studio 25 and audio interface on Windows. Fix confirmed issues and retain logs.
5. Compare output with user-provided real K2000 recordings. The analog output stage, unknown hardware rounding and the known Program 194 discrepancy are not resolved by this patch.
6. Only after these checks, label the updated Windows ZIP a validated release. Keep ROMs external and private; include source, notices, setup and QA reports.
