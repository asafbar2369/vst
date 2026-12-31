// What the firmware, the manuals and the related chips do not tell. Each constant is an assumption that has NOT been measured on hardware by this
// project; they are collected here so that a hardware owner can correct them (see docs/EMULATION_ACCURACY_MATRIX.md). The known laws are in Laws.h.
#pragma once
namespace ws {
struct Calibration {
    float cutoffLowHz = 40.0f;      // corner for cutoff value 0; the law between value and coefficient is inside the DF88
    float cutoffHighHz = 15000.0f;  // corner for the full value
    float voiceGain = 0.30f;        // level of one full voice on a bus relative to the converter's full scale
    bool  vintageDac = true;        // 31.25 kHz zero-order hold with its images, instead of a clean reconstruction
};
}
