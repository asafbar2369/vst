// Every constant below is NOT documented by Korg and has NOT been measured on hardware by this project.
// They are collected here so that a hardware owner can correct them (see EMULATION_ACCURACY_MATRIX.md); none is hidden
// inside the DSP. The structure they feed (tables, ranges, routing) comes from the documentation.
#pragma once
namespace ws {
struct Calibration {
    float envTickMs = 10.0f;        // one RATE_TAB tick, for the envelopes, the mix envelope and LFO delay / fade
    float seqTickMs = 24.0f;        // one wave sequence duration unit on the internal clock (third-party figure: 24 ms)
    float cutoffLowHz = 40.0f;      // cutoff 0
    float cutoffHighHz = 15000.0f;  // cutoff 99
    float ampCurve = 2.0f;          // amplitude = level ^ ampCurve
    float pitchModSemis = 12.0f;    // amount 127 with a full-scale source
    float pitchRampSemis = 12.0f;   // ramp amount 127
    float filterModUnits = 99.0f;   // amount 127 moves the cutoff by this many units
    float lfoMinHz = 0.03f, lfoMaxHz = 25.0f;
    float voiceGain = 0.30f;        // headroom of one full-level wave on a bus
    bool  vintageDac = true;        // 31.25 kHz zero-order hold with its images, instead of a clean reconstruction
};
}
