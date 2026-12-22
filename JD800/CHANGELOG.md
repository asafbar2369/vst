# 0.5.3 from 0.5.2

- Restored per-strike pitch variation below one cent, modeled directional TVA bias with a finite crossfade, and limited the aftertouch response. Intermediate slopes remain estimates.
- Added 64 extended hold tests, seven long-note recordings, a verified split utility and more blind comparisons. No edits to the photographic panel, controls or Roland source data.
- Updated manual, reference window measurements and x64 binaries. Known gaps remain in high-frequency balance, stereo response and hardware validation.

# 0.5.2 from 0.5.1

- Moved EQ ahead of Group A. Changed FAT DIST to a four-step nonlinear stage with low and presence shaping. Reworked Group B dry balance, mono sends, serial returns and stereo chorus.
- Revised the four velocity curves, time sensitivity, long envelopes, LPF response, triangle phase, LFO fade and offset handling. Retained existing GUI files and patch data.
- Added response and impulse tests. Repeated factory, Multi, Special, WAV, SysEx, tuning, validation, clean build, independent render and offline stress checks.
- Regenerated all 64 auditions. See QA/Comparison.csv for before/after measurements and QA/Results.md for regressions and remaining limitations. Both blind-test builds are plug-in renders.

# 0.5.1 from the existing 0.5.0 project

- Built separate x64 VST3 and standalone targets with the requested product filenames and static MSVC runtime. Preserved the panel artwork and existing plug-in identifiers.
- Separated the independent playable bank from private startup resources. Restore slot uses the startup bank. Added optional recognition of a matching Internal.syx beside jd800.zip.
- Added 24-bit WAV export through an offline instance, an atomic output file and a fixed eight-second C4 phrase. Retested mono sample assignment, project recall and conversion.
- Corrected Hold on Special note-off and All Notes Off. The mapped patch now determines the sounding Tone's pedal behavior. Added group, one-shot, pan, expression and pressure tests.
- Added a 5 Hz DC blocker and stereo-linked soft peak protection on Mix and Direct after measuring bias and full-scale events. The peak stage is linear through 0.85. The change is an engineering safeguard, not a claim about the original output circuit.
- Added 24-bit full-bank renders, two-version listening comparisons, MIDI, four-rate QA, an extended host workload, a hardware reference comparison and English documentation.
- Earlier provisional results are superseded by the current QA logs. Before-headroom-fix and Before-DC-filter are retained as regression evidence.
