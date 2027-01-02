// A program in the instrument's own format: 24 bytes, one knob in 120 steps (0-10 on the panel) in the
// low seven bits of each and one switch in the top bit. This is what the original firmware writes when
// RECORD stores the panel; tests/firmware_tests.cpp compares the two.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Board.h"
#include <algorithm>
#include <cmath>

struct Patch
{
    enum Knob : int { filtA, filtD, filtS, filtR, ampA, ampD, ampS, ampR, cutoff, envAmt, mixB, pwB, mixA, pwA, noise, resonance,
                      glide, lfoFreq, wheelMix, pmodB, pmodEnv, freqA, freqB, fineB, kKnobs };
    enum Switch : int { aPulse, aSaw, aSync, bSaw, bTri, bPulse, bKbd, unison, pmodFreqA, pmodPwA, pmodFilt, lfoSaw, lfoTri, lfoPulse, filtKbd, release,
                        wheelFreqA, wheelFreqB, wheelPwA, wheelPwB, wheelFilt, bLow, kSwitches };
    static constexpr int kSteps = 120;

    int  step[kKnobs] {};
    bool on[kSwitches] {};

    void set (int knob, double zeroToOne) { step[knob] = std::clamp (int (std::lround (zeroToOne * kSteps)), 0, kSteps); }
    double get (int knob) const { return step[knob] / double (kSteps); }

    p5::Board::Program bytes() const
    {
        p5::Board::Program p {};
        for (int i = 0; i < kKnobs; ++i) p[size_t (i)] = uint8_t (step[i] | (i < kSwitches && on[i] ? 0x80 : 0));
        return p;
    }
    static Patch from (const p5::Board::Program& p)
    {
        Patch x;
        for (int i = 0; i < kKnobs; ++i) { x.step[i] = std::min (p[size_t (i)] & 0x7f, kSteps); if (i < kSwitches) x.on[i] = (p[size_t (i)] & 0x80) != 0; }
        return x;
    }
};

// The panel control behind each knob and switch.
constexpr int kPatchPots[Patch::kKnobs] = { p5::potFiltAttack, p5::potFiltDecay, p5::potFiltSustain, p5::potFiltRelease, p5::potAmpAttack, p5::potAmpDecay, p5::potAmpSustain, p5::potAmpRelease,
    p5::potFiltCutoff, p5::potFiltEnvAmt, p5::potMixOscB, p5::potOscBPw, p5::potMixOscA, p5::potOscAPw, p5::potMixNoise, p5::potFiltResonance,
    p5::potGlide, p5::potLfoFreq, p5::potWmodSrcMix, p5::potPmodOscB, p5::potPmodFiltEnv, p5::potOscAFreq, p5::potOscBFreq, p5::potOscBFine };
constexpr int kPatchSwitches[Patch::kSwitches] = { p5::swOscASqr, p5::swOscASaw, p5::swOscASync, p5::swOscBSaw, p5::swOscBTri, p5::swOscBSqr, p5::swOscBKbd, p5::swUnison,
    p5::swPmodFreqA, p5::swPmodPwA, p5::swPmodFilt, p5::swLfoSaw, p5::swLfoTri, p5::swLfoSqr, p5::swFiltKbd, p5::swRelease,
    p5::swWmodFreqA, p5::swWmodFreqB, p5::swWmodPwA, p5::swWmodPwB, p5::swWmodFilt, p5::swOscBLo };
