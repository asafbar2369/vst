// Component values of the Prophet-5 Rev 3.0 analog boards, by schematic designator, with the small
// circuit laws shared by several of them.
//
// Designators and values: Rev 3.0 technical manual schematics, as transcribed in MAME's prophet5
// driver (BSD-3-Clause, copyright m1macrophage). docs/ANALOG_RESEARCH.md maps every block to its
// circuit and lists what is read, what comes from a data sheet and what is assumed.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>

// For A/B tests only: builds the engine with single optimisations taken out again, so that each can be
// compared with the plain calculation. 1 filters one by one, 8 no short path in the oscillators,
// 16 solver starts from one sample.
#ifndef P5_REFERENCE
 #define P5_REFERENCE 0
#endif

namespace p5 {

constexpr double kPi = 3.14159265358979323846;
constexpr double K = 1e3, M = 1e6, uF = 1e-6, nF = 1e-9, pF = 1e-12;
constexpr double kVplus = 15.0, kVminus = -15.0, kV5 = 5.0;
constexpr double kVT = 0.0257;          // thermal voltage at 25 C
constexpr double kCa3280Iout = 4.1 / 5; // peak output current over I_ABC, CA3280 data sheet

constexpr double par (double a, double b) { return a * b / (a + b); }
template <typename... T> constexpr double par (double a, double b, T... r) { return par (par (a, b), r...); }
constexpr double divider (double top, double bottom) { return bottom / (top + bottom); }

// Elementary functions for the audio path, table driven, each within about 1e-9 of the library's
// (relative for the exponential, absolute for the other two). tests/dsp_tests.cpp measures them.
struct MathTables
{
    double exp2[128], inv[256], lg[256];
    MathTables()
    {
        for (int i = 0; i < 128; ++i) exp2[i] = std::exp2 (i / 128.0);
        for (int i = 0; i < 256; ++i) { const double c = 1 + (i + 0.5) / 256; inv[i] = 1 / c; lg[i] = std::log (c); }
    }
};
inline const MathTables mathTables;

inline double fastExp (double x)
{
    x = std::min (std::max (x, -700.0), 700.0);
    const double y = x * 184.6649652337873; // 128 / ln 2
    const int64_t k = int64_t (y + (y < 0 ? -0.5 : 0.5));
    const double r = (y - double (k)) * 0.005415212348514945;
    const double p = 1 + r * (1 + r * (0.5 + r * (1.0 / 6)));
    const auto scale = std::bit_cast<uint64_t> (mathTables.exp2[k & 127]) + (uint64_t (k >> 7) << 52);
    return std::bit_cast<double> (scale) * p;
}
inline double fastLog (double x) // x > 0, normal
{
    const uint64_t b = std::bit_cast<uint64_t> (x);
    const auto i = size_t ((b >> 44) & 255);
    const double m = std::bit_cast<double> ((b & 0xfffffffffffffull) | 0x3ff0000000000000ull);
    const double r = m * mathTables.inv[i] - 1;
    return double (int64_t (b >> 52) - 1023) * 0.6931471805599453 + mathTables.lg[i] + r * (1 - r * (0.5 - r * (1.0 / 3)));
}
inline double fastTanh (double x)
{
    return 1 - 2 / (fastExp (2 * x) + 1);
}

// PNP voltage-to-current converter feeding a CA3280's I_ABC pin: CV through R into the emitter, base
// at ground. Solves CV = I R + V_T ln(I / I_S) for the emitter current.
//
// I_S is set by V_EB = 0.6 V at 100 uA, typical for the 2N4250 at room temperature.
inline double pnpCurrent (double cv, double r)
{
    constexpr double vbe = 0.6, iAt = 100e-6;
    if (cv <= 0.05) return 0;
    // Newton on y = ln(I / iAt): cv = iAt r e^y + vbe + V_T y, convex and monotonic.
    double y = cv < vbe + iAt * r ? (cv - vbe) / kVT : std::log ((cv - vbe) / (r * iAt));
    if (cv > vbe - 0.1 && cv < vbe + iAt * r) y = std::min (y, std::log (std::max (cv - vbe + 0.05, 0.02) / (r * iAt)));
    for (int i = 0; i < 40; ++i)
    {
        const double e = iAt * r * std::exp (std::min (y, 30.0));
        const double f = e + vbe + kVT * y - cv;
        const double step = std::clamp (f / (e + kVT), -3.0, 3.0);
        y -= step;
        if (std::fabs (step) < 1e-10) break;
    }
    const double i = iAt * std::exp (y);
    return i < 1e-13 ? 0 : i;
}

// Open-loop CA3280 half without its linearizing diodes: output current for a differential input.
inline double ota (double iabc, double vdiff) { return kCa3280Iout * iabc * fastTanh (vdiff / (2 * kVT)); }

// pnpCurrent for one resistor over 0 V to `top`, tabulated for use at audio rate.
struct PnpTable
{
    std::vector<double> t;
    double scale = 0, top = 0, r = 0;
    PnpTable (double resistor, double topVolts, int n = 4096) : t (size_t (n) + 2), scale (n / topVolts), top (topVolts), r (resistor)
    {
        for (size_t i = 0; i < t.size(); ++i) t[i] = pnpCurrent (double (i) / scale, r);
    }
    double operator() (double cv) const
    {
        if (cv <= 0) return 0;
        if (cv >= top) return pnpCurrent (cv, r);
        const double x = cv * scale;
        const auto i = size_t (x);
        return t[i] + (x - double (i)) * (t[i + 1] - t[i]);
    }
};

// An output that can't go beyond its supply: linear, then bending onto the limits within `knee` volts.
inline double swing (double v, double lo, double hi, double knee = 0.3)
{
    if (v > hi - knee) return hi - knee * std::exp (-(v - (hi - knee)) / knee);
    if (v < lo + knee) return lo + knee * std::exp ((v - (lo + knee)) / knee);
    return v;
}
// Data sheets, typical, +-15 V: CA3280 at 500 uA (RCA/Intersil "peak output voltage"); LM348 into 10K.
constexpr double kOtaHigh = 13.7, kOtaLow = -14.3, kLm348 = 13.0;

// Linearized CA3280 half (diode bias current I_D through R_D from +15 V). Each of the two diodes
// carries I_D; they don't share it. The data sheet's 700 ohms between the inputs at I_D = 100 uA
// allow nothing else (two diodes at 50 uA: at least 1028 ohms; at 100 uA: 514 and their bulk
// resistance), and recordings of a Prophet-5 show it in two stages: docs/HARDWARE_COMPARISON.md.
struct LinOta
{
    double id = 0, k = 0, offset = 0;
    // rp, rm: resistances from the signal and the reference to the two inputs.
    // vRef: voltage behind rm. NaN trims the balance control for zero output at zero input.
    void set (double rd, double rp, double rm, double trimError)
    {
        id = 2 * (kVplus - (kVminus + 1.2)) / rd; // both diodes
        k = 2.0 / (rp + rm);
        offset = trimError * id;
    }
    double operator() (double iabc, double v) const
    {
        // Im - Ip is linear until one diode takes it all.
        double d = (v * k + offset) / id;
        if (d > 0.95)       d = 1.0 - 0.05 * std::exp (-(d - 0.95) / 0.05);
        else if (d < -0.95) d = -1.0 + 0.05 * std::exp ((d + 0.95) / 0.05);
        return kCa3280Iout * iabc * d;
    }
};

// One-pole low-pass, exact for an input held over the sample.
struct Lag
{
    double a = 1, y = 0;
    void set (double rate, double rc) { a = 1 - std::exp (-1 / (rate * rc)); }
    double operator() (double x) { y += (x - y) * a; return y; }
};

} // namespace p5
