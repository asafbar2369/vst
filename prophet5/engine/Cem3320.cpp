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
        const double x = h * G * gF * 0.5;      // see Cem3320Bank::tick
#ifndef P5_FILTER_1_3_0 // only to show that nothing else changed (tests/vst3_host.cpp)
        G *= 1 + x * x * (1.0 / 3);
#endif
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

// --------------------------------------------------------------------------------- all voices at once

static Vec knee (const Vec& x, double lo, double hi, double k, Vec& slope)
{
    const Vec above = Vec (hi - k) < x, below = x < Vec (lo + k);
    slope = Vec (1.0);
    Vec y = x;
    if (any (above)) { const Vec e = vexp ((Vec (hi - k) - x) * Vec (1 / k)); slope = select (above, e, slope); y = select (above, Vec (hi) - Vec (k) * e, y); }
    if (any (below)) { const Vec e = vexp ((x - Vec (lo + k)) * Vec (1 / k)); slope = select (below, e, slope); y = select (below, Vec (lo) + Vec (k) * e, y); }
    return y;
}

void Cem3320Bank::prepare (int lane, const Cem3320& one)
{
    c = one;
    for (int i = lane; i < kLanes; ++i) hh[i] = one.h * 0.5; // the spare lane follows the last voice
    first = true;
}

void Cem3320Bank::reset()
{
    c.reset();
    for (int i = 0; i < kLanes; ++i)
    {
        for (int k = 0; k < 4; ++k) { v[k][i] = c.v[k]; f[k][i] = 0; lnI[k][i] = 0; }
        hp[i] = c.hp; iRes[i] = iBefore[i] = 0;
    }
    first = true;
}

void Cem3320Bank::tick (const double* sInput, double gInput, const double* pin12, const double* pin9, double* output)
{
    const double rF1 = 1 / c.rF, rC1 = 1 / c.rC, rB1 = 1 / c.rB, rOut1 = 1 / c.rOut;
    const Vec HH = Vec::load (hh), zero (0.0), one (1.0);
    bool moved = first;
    for (int i = 0; i < kLanes; ++i) moved |= pin12[i] != vcf[i];
    if (moved)
    {
        first = false;
        std::copy (pin12, pin12 + kLanes, vcf);
        const Vec g = Vec (c.aIO) * vexp (vmin (vmax (Vec::load (pin12) * Vec (-1 / kVT), Vec (-40.0)), Vec (15.0)));
        const Vec r = g * Vec (1 / c.gMax), r2 = r * r;
        Vec gg = g / vsqrt (vsqrt (one + r2 * r2));
        // The trapezoidal rule puts a pole of frequency f at atan(x) instead of x = pi f / rate, 2.2 % low at 16 kHz.
        // x^2/3 more gain, the first term of tan(x)/x, puts it back to within 0.1 % there.
        const Vec x = HH * gg * Vec (c.gF);
#ifndef P5_FILTER_1_3_0 // only to show that nothing else changed (tests/vst3_host.cpp)
        gg = gg * (one + x * x * Vec (1.0 / 3));
#endif
        gg.store (G);
        (one / (one + HH * gg * Vec (c.gF))).store (d);
    }
    const Vec GG = Vec::load (G), D = Vec::load (d), s = Vec::load (sInput), cr = Vec::load (pin9);
    const Vec hG = HH * GG, bC = zero - hG * D * Vec (rC1), kQ (c.iRef + c.vQ * rOut1), HP = Vec::load (hp);

    Vec vn[4], alpha[4], V[4], F[4];
    for (int k = 0; k < 4; ++k)
    {
        V[k] = Vec::load (v[k]); F[k] = Vec::load (f[k]);
        vn[k] = Vec (c.vDiode) + Vec (kVT) * Vec::load (lnI[k]);
        Vec q = kQ + vn[k] * Vec (rF1);
        q = k == 0 ? q + Vec (gInput) * vn[0] - s : q + vn[k] * Vec (rC1 + rB1) - Vec (kVminus * rB1);
        alpha[k] = (V[k] + HH * F[k] + hG * q) * D;
    }
    const Vec b0 = zero - hG * D;
    Vec A = alpha[0], B = b0;
    for (int k = 1; k < 4; ++k) { A = alpha[k] + bC * A; B = B * bC; }

    Vec I = zero;
    const Vec sounding = zero < cr;
    if (any (sounding))
    {
        const Vec gain (c.gainOut), div (c.resDiv);
        // Newton's method from a straight line through the last two samples. Near the solution each
        // step squares the error, so after one of 1e-8 A or less nothing above 1e-13 A is left.
        const Vec last = Vec::load (iRes);
        I = ((P5_REFERENCE & 16) ? last : last + last - Vec::load (iBefore)) & sounding;
        for (int it = 0; it < 8; ++it)
        {
            Vec slope;
            const Vec u = knee (gain * (A + B * I - HP), -c.satOut, c.satOut, 0.5, slope);
            const Vec t = vtanh (div * u);
            const Vec step = (I + cr * t) / (one + cr * (one - t * t) * div * slope * gain * B);
            I = I - step;
            if (! any (Vec ((P5_REFERENCE & 16) ? 1e-10 : 1e-8) < vabs (step))) break;
        }
    }
    std::copy (iRes, iRes + kLanes, iBefore);
    I.store (iRes);

    Vec u = I;
    for (int k = 0; k < 4; ++k)
    {
        const Vec x0 = alpha[k] + (k == 0 ? b0 : bC) * u;
        Vec iIn = (x0 - vn[k]) * Vec (rF1) + (x0 - Vec (c.vQ)) * Vec (rOut1);
        iIn = k == 0 ? iIn + s - Vec (gInput) * vn[0] + u : iIn + (u - vn[k]) * Vec (rC1) + (Vec (kVminus) - vn[k]) * Vec (rB1);
        Vec cell = GG * (Vec (c.iRef) - iIn), x = x0;
        const Vec off = iIn < zero;
        if (any (off))
        {
            const Vec full = GG * Vec (c.iRef);
            cell = select (off, full, cell);
            x = select (off, V[k] + HH * (F[k] + full), x);
            iIn = select (off, zero, iIn);
        }
        Vec slope;
        x = knee (x, c.vLo, c.vHi, 0.3, slope);
        x.store (v[k]);
        (cell * slope).store (f[k]);
        vlog (vmax (iIn, Vec (1e-10)) * Vec (1 / c.iRef)).store (lnI[k]);
        u = x;
    }
    const Vec h2 = HP + Vec (c.kHp) * (u - HP);
    h2.store (hp);
    Vec slope;
    knee (Vec (c.gainOut) * (u - h2), -c.satOut, c.satOut, 0.5, slope).store (output);
}

} // namespace p5
