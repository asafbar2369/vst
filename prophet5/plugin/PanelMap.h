// The physical panel as plugin parameters: 24 scanned knobs, MASTER TUNE, VOLUME, the two wheels
// and the 37 push buttons.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Board.h"

struct KnobInfo { const char* id; const char* name; int pot; float def; };
// Order of the panel's sections. Defaults are a plain sawtooth voice.
constexpr KnobInfo kKnobs[] = {
    { "pmodFilterEnv", "Poly-Mod Filter Env",   p5::potPmodFiltEnv,  0.0f },
    { "pmodOscB",      "Poly-Mod Osc B",        p5::potPmodOscB,     0.0f },
    { "lfoFreq",       "LFO Frequency",         p5::potLfoFreq,      0.6f },
    { "wmodMix",       "Wheel-Mod Source Mix",  p5::potWmodSrcMix,   0.0f },
    { "oscAFreq",      "Osc A Frequency",       p5::potOscAFreq,     0.4f },
    { "oscAPw",        "Osc A Pulse Width",     p5::potOscAPw,       0.5f },
    { "oscBFreq",      "Osc B Frequency",       p5::potOscBFreq,     0.4f },
    { "oscBFine",      "Osc B Fine",            p5::potOscBFine,     0.0f },
    { "oscBPw",        "Osc B Pulse Width",     p5::potOscBPw,       0.5f },
    { "mixOscA",       "Mixer Osc A",           p5::potMixOscA,      0.8f },
    { "mixOscB",       "Mixer Osc B",           p5::potMixOscB,      0.0f },
    { "mixNoise",      "Mixer Noise",           p5::potMixNoise,     0.0f },
    { "filtCutoff",    "Filter Cutoff",         p5::potFiltCutoff,   0.7f },
    { "filtResonance", "Filter Resonance",      p5::potFiltResonance, 0.0f },
    { "filtEnvAmt",    "Filter Envelope Amount", p5::potFiltEnvAmt,  0.0f },
    { "filtAttack",    "Filter Attack",         p5::potFiltAttack,   0.1f },
    { "filtDecay",     "Filter Decay",          p5::potFiltDecay,    0.5f },
    { "filtSustain",   "Filter Sustain",        p5::potFiltSustain,  1.0f },
    { "filtRelease",   "Filter Release",        p5::potFiltRelease,  0.3f },
    { "ampAttack",     "Amplifier Attack",      p5::potAmpAttack,    0.1f },
    { "ampDecay",      "Amplifier Decay",       p5::potAmpDecay,     0.5f },
    { "ampSustain",    "Amplifier Sustain",     p5::potAmpSustain,   1.0f },
    { "ampRelease",    "Amplifier Release",     p5::potAmpRelease,   0.3f },
    { "glide",         "Glide",                 p5::potGlide,        0.0f },
};
constexpr int kNumKnobs = int (sizeof (kKnobs) / sizeof (kKnobs[0]));
static_assert (kNumKnobs == p5::potCount);

// led: row * 8 + column of the button's light in the display matrix, -1 none.
struct ButtonInfo { const char* id; const char* name; const char* group; int sw; int led; };
constexpr int led (int row, int col) { return row * 8 + col; }
constexpr ButtonInfo kButtons[] = {
    { "swPmodFreqA", "Freq A",   "Poly-Mod",   p5::swPmodFreqA, led (0, 1) },
    { "swPmodPwA",   "PW A",     "Poly-Mod",   p5::swPmodPwA,   led (1, 1) },
    { "swPmodFilt",  "Filter",   "Poly-Mod",   p5::swPmodFilt,  led (2, 1) },
    { "swLfoSaw",    "Saw",      "LFO",        p5::swLfoSaw,    led (3, 1) },
    { "swLfoTri",    "Triangle", "LFO",        p5::swLfoTri,    led (4, 1) },
    { "swLfoSqr",    "Square",   "LFO",        p5::swLfoSqr,    led (5, 1) },
    { "swWmodFreqA", "Freq A",   "Wheel-Mod",  p5::swWmodFreqA, led (0, 2) },
    { "swWmodFreqB", "Freq B",   "Wheel-Mod",  p5::swWmodFreqB, led (1, 2) },
    { "swWmodPwA",   "PW A",     "Wheel-Mod",  p5::swWmodPwA,   led (2, 2) },
    { "swWmodPwB",   "PW B",     "Wheel-Mod",  p5::swWmodPwB,   led (3, 2) },
    { "swWmodFilt",  "Filter",   "Wheel-Mod",  p5::swWmodFilt,  led (4, 2) },
    { "swOscASaw",   "Saw",      "Osc A",      p5::swOscASaw,   led (1, 0) },
    { "swOscASqr",   "Pulse",    "Osc A",      p5::swOscASqr,   led (0, 0) },
    { "swOscASync",  "Sync",     "Osc A",      p5::swOscASync,  led (2, 0) },
    { "swOscBSaw",   "Saw",      "Osc B",      p5::swOscBSaw,   led (3, 0) },
    { "swOscBTri",   "Triangle", "Osc B",      p5::swOscBTri,   led (4, 0) },
    { "swOscBSqr",   "Pulse",    "Osc B",      p5::swOscBSqr,   led (5, 0) },
    { "swOscBLo",    "Lo Freq",  "Osc B",      p5::swOscBLo,    led (5, 2) },
    { "swOscBKbd",   "Keyboard", "Osc B",      p5::swOscBKbd,   led (6, 0) },
    { "swFiltKbd",   "Keyboard", "Filter",     p5::swFiltKbd,   led (6, 1) },
    { "swRelease",   "Release",  "Performance", p5::swRelease,  led (7, 1) },
    { "swUnison",    "Unison",   "Performance", p5::swUnison,   led (7, 0) },
    { "swA440",      "A-440",    "Performance", p5::swA440,     led (2, 4) },
    { "swTune",      "Tune",     "Performance", p5::swTune,     led (3, 4) },
    { "swPs1",       "1",        "Programmer", p5::swPs1,       led (0, 3) },
    { "swPs2",       "2",        "Programmer", p5::swPs2,       led (1, 3) },
    { "swPs3",       "3",        "Programmer", p5::swPs3,       led (2, 3) },
    { "swPs4",       "4",        "Programmer", p5::swPs4,       led (3, 3) },
    { "swPs5",       "5",        "Programmer", p5::swPs5,       led (4, 3) },
    { "swPs6",       "6",        "Programmer", p5::swPs6,       led (5, 3) },
    { "swPs7",       "7",        "Programmer", p5::swPs7,       led (6, 3) },
    { "swPs8",       "8",        "Programmer", p5::swPs8,       led (7, 3) },
    { "swBank",      "Bank Select", "Programmer", p5::swBankSelect, -1 },
    { "swPreset",    "Preset",   "Programmer", p5::swPreset,    led (7, 4) },
    { "swRecord",    "Record",   "Programmer", p5::swRecord,    led (0, 4) },
    { "swToCass",    "To Cassette", "Cassette", p5::swToCass,   led (4, 4) },
    { "swFromCass",  "From Cassette", "Cassette", p5::swFromCass, led (5, 4) },
};
constexpr int kNumButtons = int (sizeof (kButtons) / sizeof (kButtons[0]));
static_assert (kNumButtons == 37);
