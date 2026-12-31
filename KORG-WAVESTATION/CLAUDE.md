# Working on KORG WAVESTATION

- Build only the WAVESTATION. Do not touch the RMX16 plug-in at the root of the repository or other branches.
- **Never** commit ROMs, samples, SysEx, manuals or the supplied pictures: the repository is public. `.gitignore` covers their folders.
- **Never** let the plug-in make a substitute sound. Without waves it is silent. Synthetic data lives in `TESTS/` only.
- Never access the owner's computer or FL Studio.
- No claim of accuracy without a comparison with an instrument. Constants without a source go into `SOURCE/core/Calibration.h`.
- `core/` stays free of JUCE. No allocation or lock in `Engine::render`, `Synth::process`, `Link::apply` or `processBlock`.
- Start with DEVELOPMENT_STATE.md, then TASKS.json. Results go into QA_REPORT.md and BUILD_STATUS.md, with the commit.
- At most three materially different attempts at one failure; then BLOCKERS.md.
- `SOURCE/third_party/mame/h16dasm.*` stay unmodified. Tools in `SOURCE/tools/` never go into the plug-in.
- Generated: `SOURCE/core/Generated.cpp`, PARAMETER_MAP.json, EFFECTS_SPECIFICATION.md. Change their generators in `SOURCE/tools/`.
- Check with clang as well as GCC before pushing; Visual Studio is stricter than GCC. Build: BUILD_INSTRUCTIONS.md.
