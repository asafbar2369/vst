// CEM3320 four-pole low-pass as the Prophet-5 Rev 3 wires it (U469 and U474B in voice 1).
//
// The cell equations and the structure of the solution come from Lemus' model of the Pro-One's
// filter (machines/proone/core/cem3320.*, AGPL-3.0-only, https://github.com/lemus-dev/lemus). The
// Pro-One took this circuit over from the Prophet-5 Rev 3: the same 150 pF poles, the same x3.4
// output amplifier (240K/100K) behind 2.2 uF into 68K, the same 51K/3K into the resonance input and
// the same 200K into the resonance control. This version is rewritten for five voices at once in
// real time: a fixed number of Newton steps from a predicted start and cheaper elementary functions.
//
// Each cell: I_out = (I_REF - I_in) A_I0 exp(-V_C / V_T) into its capacitor, I_in through a forward
// biased diode (the cell's second harmonic distortion), no negative input current (slewing), the
// buffers' swing of about 12 V p-p.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Simd.h"

namespace p5 {

struct Cem3320
{
    // External parts (voice 1 designators in docs/ANALOG_RESEARCH.md).
    double rF = 100 * K, rC = 91 * K, rB = 240 * K, cP = 150 * pF;
    // Chip, data sheet typical unless noted.
    double iRef = 63e-6, aIO = 0.9, gMax = 3.0, rOut = 1 * M, vDiode = 0.65, vQ = 6.9;
    double vLo = 0.9, vHi = 12.9;
    double vLin = 0.0874;      // resonance OTA: gm 1.14 mS at 100 uA
    double rPin8 = 3.6 * K;
    // Loop.
    double gainOut = 3.4, satOut = 13.5, rRi = 51 * K, rRiGnd = 3 * K;
    double rHp = 68 * K, cHp = 2.2 * uF;

    double dt = 1.0 / 192000;
    double v[4] { 6.9, 6.9, 6.9, 6.9 }, f[4] {}, lnI[4] {};
    double hp = 6.9, iRes = 0, out = 0;
    double lastVc = 1e9, G = 0, d = 0, h = 0, kHp = 0, resDiv = 0, gF = 0;

    void prepare (double rate);
    void reset();
    double poleHz (double vc) const;
    // sIn: mixer current into pin 1. gIn: conductance to ground there. vC: pin 12. iCr: pin 9.
    // Returns U474B's output, which feeds the final VCA.
    double tick (double sIn, double gIn, double vC, double iCr);
};

// The filters of all voices, calculated side by side with exactly the equations of Cem3320::tick.
// Chip and parts are taken from the single filters, which the voices keep for their values.
struct Cem3320Bank
{
    Cem3320Bank()
    {
        for (auto& x : v) for (double& y : x) y = 6.9; // as in a new Cem3320
        for (double& y : hp) y = 6.9;
    }
    void prepare (int lane, const Cem3320&);   // after the filter's own prepare()
    void reset();
    // Arrays of kLanes: mixer current, pin 12, pin 9. gIn is common. out: U474B's outputs.
    void tick (const double* sIn, double gIn, const double* vC, const double* iCr, double* out);
    // One call for n samples' time, for when nobody listens.
    void setStride (int n) { if (double (n) != stride) { stride = n; first = true; } }

    Cem3320 c;                                 // what all have in common
    double hh[kLanes] {}, v[4][kLanes], f[4][kLanes] {}, lnI[4][kLanes] {}, hp[kLanes], iRes[kLanes] {}, iBefore[kLanes] {};
    double vcf[kLanes] {}, G[kLanes] {}, d[kLanes] {};
    double stride = 1;
    bool first = true;
};

} // namespace p5
