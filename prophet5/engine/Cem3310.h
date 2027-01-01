// CEM3310 envelope generator, in the data sheet's standard circuit: R_X 24.3K, C_X .039 uF.
// Each segment is an RC curve with tau = R_X C_X exp(-V_C / V_T); the attack heads for 6.5 V and is
// ended by a comparator at 5 V. TRIG is tied to GATE through a capacitor.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Parts.h"

namespace p5 {

struct Cem3310
{
    static constexpr double vPeak = 5.0, vAsymptote = 6.5, vt = 0.026;
    enum Phase { attack, decay, release };

    double tau0 = 24.3 * K * 0.039 * uF;
    double rateA = 0, rateD = 0, rateR = 0; // control voltages at pins 15, 12, 13
    double vS = 0;
    double v = 0;
    Phase  phase = release;
    bool   gate = false;
    double kA = 0, kD = 0, kR = 0;

    double tau (double vc) const { return tau0 * std::exp (-vc / vt); }
    void   rates (double rate, double a, double d, double s, double r)
    {
        vS = s;
        rateA = a; rateD = d; rateR = r;
        kA = 1 - std::exp (-1 / (rate * tau (a)));
        kD = 1 - std::exp (-1 / (rate * tau (d)));
        kR = 1 - std::exp (-1 / (rate * tau (r)));
    }
    void setGate (bool g)
    {
        if (g == gate) return;
        gate = g;
        phase = g ? attack : release;
    }
    double tick()
    {
        switch (phase)
        {
            case attack:
            {
                const double was = v;
                v += (vAsymptote - v) * kA;
                if (v >= vPeak)
                {
                    // the rest of the sample belongs to the decay
                    const double u = v > was ? (v - vPeak) / (v - was) : 0;
                    v = vPeak + (vS - vPeak) * kD * u;
                    phase = decay;
                }
                break;
            }
            case decay:   v += (vS - v) * kD; break;
            case release: v -= v * kR; if (v < 1e-9) v = 0; break;
        }
        return v;
    }
};

} // namespace p5
