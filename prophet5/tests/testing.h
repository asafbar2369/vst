// Small helpers shared by the test programs: every check prints what it measured.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Engine.h"
#include <chrono>
#include <complex>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace t {

using namespace p5;
inline int passed = 0, failed = 0;

inline void section (const char* s) { std::printf ("\n%s\n", s); }
inline bool check (bool ok, const char* fmt, ...)
{
    std::printf ("  %s  ", ok ? "PASS" : "FAIL");
    va_list a; va_start (a, fmt); std::vprintf (fmt, a); va_end (a);
    std::printf ("\n");
    std::fflush (stdout);
    ok ? ++passed : ++failed;
    return ok;
}
inline void note (const char* fmt, ...)
{
    std::printf ("        ");
    va_list a; va_start (a, fmt); std::vprintf (fmt, a); va_end (a);
    std::printf ("\n");
}
inline int finish()
{
    std::printf ("\n%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}

using Buf = std::vector<double>;

// Windowed magnitude spectrum (4-term Blackman-Harris), 0 dB = a sine of amplitude 1.
struct Spectrum
{
    std::vector<double> m; double rate; size_t n;
    Spectrum (const double* x, size_t size, double sr) : rate (sr), n (1)
    {
        while (n * 2 <= size) n *= 2;
        std::vector<std::complex<double>> a (n);
        for (size_t i = 0; i < n; ++i)
        {
            const double p = 2 * kPi * double (i) / double (n);
            a[i] = x[i] * (0.35875 - 0.48829 * std::cos (p) + 0.14128 * std::cos (2 * p) - 0.01168 * std::cos (3 * p));
        }
        for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            std::vector<std::complex<double>> w (len / 2);
            for (size_t k = 0; k < len / 2; ++k) w[k] = std::polar (1.0, -2 * kPi * double (k) / double (len));
            for (size_t i = 0; i < n; i += len)
                for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * w[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
        }
        m.resize (n / 2);
        for (size_t i = 0; i < n / 2; ++i) m[i] = std::abs (a[i]) * 2 / (0.35875 * double (n));
    }
    double binHz() const { return rate / double (n); }
    // strongest component within +/- width Hz of f, interpolated
    double peakHz (double f, double width) const
    {
        size_t best = 1;
        for (size_t i = size_t (std::max (1.0, (f - width) / binHz())); i < std::min (m.size() - 1, size_t ((f + width) / binHz()) + 1); ++i) if (m[i] > m[best] || best == 1) best = i;
        const double a = std::log (m[best - 1] + 1e-30), b = std::log (m[best] + 1e-30), c = std::log (m[best + 1] + 1e-30);
        return (double (best) + 0.5 * (a - c) / (a - 2 * b + c)) * binHz();
    }
    double at (double f) const // amplitude near f
    {
        double r = 0;
        const long c = long (f / binHz() + 0.5);
        for (long i = std::max (0L, c - 4); i <= std::min (long (m.size()) - 1, c + 4); ++i) r = std::max (r, m[size_t (i)]);
        return r;
    }
    double dbAt (double f) const { return 20 * std::log10 (at (f) + 1e-30); }
    // largest component up to fMax that isn't within `guard` bins of a multiple of f0
    double worstOff (double f0, double fMin, double fMax, int guard = 8) const
    {
        double r = 0;
        for (size_t i = size_t (fMin / binHz()); i < std::min (m.size(), size_t (fMax / binHz())); ++i)
        {
            const double f = double (i) * binHz(), d = std::fabs (f - f0 * std::round (f / f0));
            if (d > guard * binHz()) r = std::max (r, m[i]);
        }
        return r;
    }
};

inline double db (double x) { return 20 * std::log10 (std::fabs (x) + 1e-30); }
inline double cents (double f, double ref) { return 1200 * std::log2 (f / ref); }
inline double rmsOf (const double* x, size_t n) { double a = 0, m = 0; for (size_t i = 0; i < n; ++i) m += x[i]; m /= double (n); for (size_t i = 0; i < n; ++i) a += (x[i] - m) * (x[i] - m); return std::sqrt (a / double (n)); }
inline double rmsOf (const Buf& b) { return rmsOf (b.data(), b.size()); }

} // namespace t
