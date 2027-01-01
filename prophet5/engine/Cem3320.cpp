// SPDX-License-Identifier: AGPL-3.0-only
#include "Cem3320.h"

namespace p5 {

namespace {

// Linear inside lo+k..hi-k, bending exponentially onto lo and hi.
inline double knee (double x, double lo, double hi, double k, double& slope)
{
    if (x > hi - k) { const double e = fastExp (-(x - (hi - k)) / k); slope = e; return hi - k * e; }
    if (x < lo + k) { const double e = fastExp ((x - (lo + k)) / k); slope = e; return lo + k * e; }
    slope = 1;
    return x;
}

} // namespace

void Cem3320::prepare (double rate)
{
    dt = 1 / rate;
    h = dt / cP;
    gF = 1 / rF + 1 / rOut;
    kHp = dt / (rHp * cHp);
    const double rp = par (rRiGnd, rPin8);
    resDiv = rp / (rRi + rp) / vLin;
    lastVc = 1e9;
}

void Cem3320::reset()
{
    // Quiescent point: every cell input at I_REF.
    double prev = 0;
    for (int k = 0; k < 4; ++k)
    {
        double s = iRef + vDiode / rF + vQ / rOut;
        if (k > 0) s -= (prev - vDiode) / rC + (kVminus - vDiode) / rB;
        v[k] = prev = s / gF;
        f[k] = 0;
        lnI[k] = 0;
    }
    hp = v[3];
    iRes = out = 0;
}

double Cem3320::poleHz (double vc) const
{
    const double g = aIO * std::exp (-vc / kVT), r = g / gMax;
    return g / std::sqrt (std::sqrt (1 + r * r * r * r)) * (1 / rF + 1 / rOut) / (2 * kPi * cP);
}

double Cem3320::tick (double sIn, double gIn, double vC, double iCr)
{
    if (vC != lastVc)
    {
        lastVc = vC;
        const double g = aIO * fastExp (std::clamp (-vC / kVT, -40.0, 15.0));
        const double r = g / gMax, r2 = r * r;
        G = g / std::sqrt (std::sqrt (1 + r2 * r2));
        d = 1 / (1 + h * G * gF * 0.5);
    }

    // Trapezoidal rule, every stage linear for last sample's diode voltages:
    // v[k] = alpha[k] + beta[k] u, u the resonance current (k = 0) or the stage before.
    const double hh = h * 0.5;
    double alpha[4], beta[4], vn[4];
    const double kQ = iRef + vQ / rOut;
    for (int k = 0; k < 4; ++k)
    {
        vn[k] = vDiode + kVT * lnI[k];
        double c = kQ + vn[k] / rF;
        c += k == 0 ? gIn * vn[0] - sIn : vn[k] / rC - (kVminus - vn[k]) / rB;
        alpha[k] = (v[k] + hh * (f[k] + G * c)) * d;
        beta[k] = -hh * G * d * (k == 0 ? 1.0 : 1 / rC);
    }
    double A = alpha[0], B = beta[0];
    for (int k = 1; k < 4; ++k) { A = alpha[k] + beta[k] * A; B *= beta[k]; }

    // The resonance loop, one scalar equation in the OTA's output current.
    double I = 0;
    if (iCr > 0)
    {
        I = iRes;
        for (int it = 0; it < 8; ++it)
        {
            double slope;
            const double u = knee (gainOut * (A + B * I - hp), -satOut, satOut, 0.5, slope);
            const double t = fastTanh (resDiv * u);
            const double g = I + iCr * t;
            const double dg = 1 + iCr * (1 - t * t) * resDiv * slope * gainOut * B;
            const double s = g / dg;
            I -= s;
            if (std::fabs (s) < 1e-10) break;
        }
    }
    iRes = I;

    double u = I;
    for (int k = 0; k < 4; ++k)
    {
        const double v0 = v[k];
        double x = alpha[k] + beta[k] * u;
        double iIn = (x - vn[k]) / rF + (x - vQ) / rOut;
        iIn += k == 0 ? sIn - gIn * vn[0] + u : (u - vn[k]) / rC + (kVminus - vn[k]) / rB;
        double cell = G * (iRef - iIn);
        if (iIn < 0)
        {
            iIn = 0;
            cell = G * iRef;
            x = v0 + hh * (f[k] + cell);
        }
        double slope;
        x = knee (x, vLo, vHi, 0.3, slope);
        v[k] = x;
        f[k] = cell * slope;
        lnI[k] = fastLog (std::max (iIn, 1e-10) / iRef);
        u = x;
    }

    hp += kHp * (v[3] - hp);
    double slope;
    out = knee (gainOut * (v[3] - hp), -satOut, satOut, 0.5, slope);
    return out;
}

} // namespace p5
