// CEM3340 voltage-controlled oscillator.
//
// Frequency law and output levels follow the data sheet (f = I_EG / (10 V C_F), a tempco multiplier
// scaled by R_Z / R_T, an exponential converter driven through R_S). The waveforms are exact
// piecewise-linear segments with every edge and corner placed at its own time inside the sample and
// band-limited with a cubic B-spline kernel (BLEP for steps, BLAMP for corners), so hard sync, audio
// rate modulation and extreme pulse widths share one mechanism.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Parts.h"

namespace p5 {

// Residuals of a band-limited unit step and unit ramp, support -2..2 samples.
struct Blep
{
    static double step (double x)
    {
        if (x <= -2 || x >= 2) return 0;
        if (x < -1) { const double u = 2 + x; return u * u * u * u / 24; }
        if (x < 0)  { const double u = -x; return 0.5 - u * (2.0 / 3) + u * u * u * (1.0 / 3 - u / 8); }
        if (x < 1)  { const double u = x;  return -0.5 + u * (2.0 / 3) - u * u * u * (1.0 / 3 - u / 8); }
        const double u = 2 - x; return -u * u * u * u / 24;
    }
    static double ramp (double x)
    {
        x = std::fabs (x);
        if (x >= 2) return 0;
        if (x >= 1) { const double u = 2 - x; return u * u * u * u * u / 120; }
        const double x2 = x * x;
        return 7.0 / 30 - x / 2 + x2 / 3 - x2 * x2 / 12 + x2 * x2 * x / 40;
    }
};

struct Cem3340
{
    // Circuit.
    double cF = 1000 * pF, rR = 2.21 * M, rS = 1.8 * K, rT = 5.62 * K, rZ = 0;
    double iRefScale = 1;
    double delay = 0;  // comparator turn-round time added to every period, seconds
    double base = 0, slope = 0;

    // The SCALE trimmer's perfect setting: V_T drops out of the octave.
    static double rzOptimal (double rt) { return 3 * rt / (22 * kVT); }

    void configure (double cf, double rr, double scaleError)
    {
        cF = cf; rR = rr;
        rZ = rzOptimal (rT) * (1 + scaleError);
        const double iRef = kVplus / rR * iRefScale;
        const double iT = 22 * kVT / rT;
        base = iRef / (10.0 * cF) * std::exp (-iT * rS / kVT);
        slope = iT * rZ / 3 * rS / kVT;
    }
    // Control current into pin 15 to frequency.
    double frequency (double i) const
    {
        const double f = base * fastExp (std::min (slope * i, 30.0));
        return f / (1 + f * delay);
    }

    // State.
    double phase = 0;
    double saw[4] {}, tri[4] {}, pul[4] {};
    bool   high = true;      // pulse comparator
    double syncAt = -1;      // time of this sample's reset (0..1), -1 none

    double holdLen = 0;      // samples the reset transistor keeps the core at its floor
    double held = 0;         // and what is left of it

    enum Sync { none, reverse, reset };

    void edge (double u, double dSaw, double dTriSlope, double dTri, double dPulse, double dSawSlope = 0)
    {
        // u: the event's time after the previous sample; buffer positions are samples n-1..n+2
        for (int i = 0; i < 4; ++i)
        {
            const double x = double (i) - 1 - u;
            if (dSaw != 0 || dPulse != 0 || dTri != 0)
            {
                const double r = Blep::step (x);
                saw[i] += dSaw * r;
                pul[i] += dPulse * r;
                tri[i] += dTri * r;
            }
            if (dTriSlope != 0 || dSawSlope != 0)
            {
                const double r = Blep::ramp (x);
                tri[i] += dTriSlope * r;
                saw[i] += dSawSlope * r;
            }
        }
    }

    // Advances one sample at `step` cycles per sample. Outputs are 0..1, two samples late.
    // syncIn: when the other oscillator reset inside this sample (0..1), or -1.
    void tick (double step, double pw, double syncIn, Sync syncType, double& sawOut, double& triOut, double& pulOut)
    {
        for (double* b : { saw, tri, pul }) { b[0] = b[1]; b[1] = b[2]; b[2] = b[3]; b[3] = 0; }
        syncAt = -1;
        double t = 0;
        bool syncLeft = syncType != none && syncIn >= 0;

        // The comparator follows a pulse width that moves under it.
        {
            const bool now = phase < pw;
            if (now != high) { edge (0, 0, 0, 0, now ? 1 : -1); high = now; }
        }
        // Most samples hold no edge, corner or reset at all.
        const double to = phase + step;
        if (! (P5_REFERENCE & 8) && ! syncLeft && held <= 0 && to < (phase < 0.5 ? 0.5 : 1.0) && (! high || to < pw || pw >= 1))
        {
            phase = to;
            saw[2] += to;
            tri[2] += to < 0.5 ? 2 * to : 2 - 2 * to;
            pul[2] += high ? 1 : 0;
            sawOut = saw[0]; triOut = tri[0]; pulOut = pul[0];
            return;
        }
        for (int guard = 0; guard < 16; ++guard)
        {
            const double inv = held <= 0 && step > 0 ? 1 / step : 1e30;
            double tNext = 1;
            int what = 0;
            const double tWrap = t + (1 - phase) * inv;
            if (tWrap < tNext) { tNext = tWrap; what = 1; }
            if (phase < 0.5)
            {
                const double x = t + (0.5 - phase) * inv;
                if (x < tNext) { tNext = x; what = 2; }
            }
            if (high)
            {
                const double x = t + std::max (pw - phase, 0.0) * inv;
                if (x < tNext && pw < 1) { tNext = x; what = 3; }
            }
            if (held > 0 && t + held < tNext) { tNext = t + held; what = 5; }
            if (syncLeft && syncIn <= tNext) { tNext = std::max (syncIn, t); what = 4; }
            if (what == 0) break;

            if (held > 0) held -= tNext - t; else phase += (tNext - t) * step;
            t = tNext;
            switch (what)
            {
                case 1:
                {
                    phase = 0;
                    const bool h = pw > 0;
                    edge (t, -1, 4 * step, 0, h && ! high ? 1 : 0);
                    high = h;
                    if (syncAt < 0) syncAt = t;
                    break;
                }
                case 2:
                    phase = std::nextafter (0.5, 1.0);
                    edge (t, 0, -4 * step, 0, 0);
                    break;
                case 3:
                    phase = std::max (phase, pw);
                    edge (t, 0, 0, 0, -1);
                    high = false;
                    break;
                case 4:
                {
                    syncLeft = false;
                    const double old = phase;
                    const bool rising = old < 0.5;
                    if (syncType == reverse)
                    {
                        // The triangle core turns round where it is; the saw follows its direction.
                        phase = std::clamp (1 - old, 0.0, std::nextafter (1.0, 0.0));
                        const bool h = phase < pw;
                        edge (t, phase - old, rising ? -4 * step : 4 * step, 0, h == high ? 0 : (h ? 1 : -1));
                        high = h;
                    }
                    else
                    {
                        phase = 0;
                        const double level = rising ? 2 * old : 2 - 2 * old, was = held > 0 ? 0 : step;
                        const double is = holdLen > 0 ? 0 : step;
                        const bool h = pw > 0;
                        held = holdLen;
                        edge (t, -old, 2 * is - (rising ? 2 * was : -2 * was), -level, h == high ? 0 : (h ? 1 : -1), is - was);
                        high = h;
                    }
                    break;
                }
                case 5:
                    held = 0;
                    edge (t, 0, 2 * step, 0, 0, step);
                    break;
            }
        }
        if (held > 0) held -= 1 - t; else phase += (1 - t) * step;
        if (phase >= 1) phase -= std::floor (phase);

        saw[2] += phase;
        tri[2] += phase < 0.5 ? 2 * phase : 2 - 2 * phase;
        pul[2] += high ? 1 : 0;
        sawOut = saw[0];
        triOut = tri[0];
        pulOut = pul[0];
    }
};

} // namespace p5
