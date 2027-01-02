// Tests of the circuit models and the timer that need no ROM files.
// SPDX-License-Identifier: AGPL-3.0-only
#include "testing.h"
using namespace t;

static void math()
{
    section ("Elementary functions against the C library");
    double e1 = 0, e2 = 0, e3 = 0;
    for (double x = -40; x < 40; x += 0.00371) { e1 = std::max (e1, std::fabs (fastExp (x) / std::exp (x) - 1)); e3 = std::max (e3, std::fabs (fastTanh (x) - std::tanh (x))); }
    for (double x = -20; x < 20; x += 0.00171) { const double v = std::exp (x); e2 = std::max (e2, std::fabs (fastLog (v) - x)); }
    check (e1 < 1e-9, "exp, relative error %.1e", e1);
    check (e2 < 1e-9, "log, absolute error %.1e", e2);
    check (e3 < 1e-9, "tanh, absolute error %.1e", e3);
    const PnpTable tab (3.3 * K, 5.2);
    double e4 = 0;
    for (double v = 0.3; v < 5.2; v += 0.00037) e4 = std::max (e4, std::fabs (tab (v) - pnpCurrent (v, 3.3 * K)));
    check (e4 < 2e-9, "VCA current table, worst error %.1e A of 1.4e-3 A", e4);
}

static void roms()
{
    section ("ROM identification");
    const auto* abc = reinterpret_cast<const uint8_t*> ("abc");
    check (crc32 (abc, 3) == 0x352441c2, "CRC32 of \"abc\"");
    check (sha1 (abc, 3) == "a9993e364706816aba3e25717850c26c9cd0d89d", "SHA-1 of \"abc\"");
    RomCollection c;
    std::vector<uint8_t> junk (1024, 0xff);
    check (! c.offer (junk.data(), junk.size()) && ! c.complete(), "an unknown 1 KB file is refused");
    Engine e;
    e.prepare (48000);
    e.loadRoms (c.firmware());
    check (! e.powerOn (true) && ! e.ready(), "without ROMs the instrument does not start");
    std::vector<float> o (4800);
    e.keyOn (60, 100);
    e.process (o.data(), 4800);
    float pk = 0; for (float x : o) pk = std::max (pk, std::fabs (x));
    check (pk < 1e-3f, "and makes no sound (peak %.1e)", double (pk));
}

static void timer()
{
    section ("8253 timer");
    PitCounter a;
    a.setMode (3, 3); a.writeData (0x32); a.writeData (0x16);
    int edges = 0; bool was = a.out; long first = -1, lastE = 0;
    for (long i = 0; i < 2500000; ++i) { a.clock (1); if (a.out && ! was) { if (first < 0) first = i; lastE = i; ++edges; } was = a.out; }
    const double f = (edges - 1) * 2.5e6 / double (lastE - first);
    check (std::fabs (f - 2.5e6 / 5682) < 0.001, "mode 3, the firmware's divisor 5682: %.3f Hz", f);
    PitCounter lazy; lazy.setMode (3, 3); lazy.writeData (0x32); lazy.writeData (0x16);
    PitCounter step = lazy;
    bool same = true; uint32_t r = 7;
    for (int i = 0; i < 20000; ++i) { r = r * 1103515245u + 12345u; const auto n = (r >> 16) % 900 + 1; lazy.clock (n); for (uint32_t k = 0; k < n; ++k) step.clock (1); same &= lazy.out == step.out && lazy.count == step.count; }
    check (same, "counting in blocks equals counting clock by clock");
    PitCounter g; g.setMode (1, 1); g.writeData (2); g.setGate (false); g.setGate (true);
    g.clock (1); const bool early = ! g.out;
    g.clockRise(); g.clock (1); const bool low = ! g.out;
    g.clock (1); const bool still = ! g.out; g.clock (1);
    check (! early && low && still && g.out, "mode 1: a trigger needs a rising clock edge, then N clocks low");
}

static void oscillator()
{
    section ("CEM3340 oscillator");
    Cem3340 o; o.configure (1000 * pF, 2.21 * M, 0);
    double worst = 0;
    const double f0 = o.frequency (20e-6);
    for (int i = 1; i <= 10; ++i) worst = std::max (worst, std::fabs (cents (o.frequency (20e-6 + i * 10e-6 * std::log (2.0) * kVT / (1.8 * K) / 10e-6), f0) - 1200 * i));
    check (worst < 0.01, "exponential law over ten octaves, error %.1e cents", worst);

    constexpr double fs = 192000;
    const size_t n = 1 << 17;
    Buf s (n), tr (n), p (n);
    const auto render = [&] (double f, double pw) { Cem3340 c; for (size_t i = 0; i < n; ++i) c.tick (f / fs, pw, -1, Cem3340::none, s[i], tr[i], p[i]); };
    const double bin = fs / double (n / 2);
    const auto onBin = [&] (double f) { return std::round (f / bin) * bin; };
    const double f4 = onBin (440);
    render (f4, 0.25);
    Spectrum S (s.data() + 1000, n - 1000, fs), T (tr.data() + 1000, n - 1000, fs), P (p.data() + 1000, n - 1000, fs);
    double es = 0, et = 0, ep = 0;
    // the B-spline kernel's own droop, which the engine's decimator takes out again
    const auto droop = [&] (double f) { const double x = kPi * f / fs; return db (std::pow (std::sin (x) / x, 4)); };
    for (int h = 1; h <= 45; ++h)
    {
        es = std::max (es, std::fabs (S.dbAt (f4 * h) - droop (f4 * h) - db (1 / (kPi * h))));
        if (h % 2) et = std::max (et, std::fabs (T.dbAt (f4 * h) - droop (f4 * h) - db (4 / (kPi * kPi * h * h))));
        if (h % 4) ep = std::max (ep, std::fabs (P.dbAt (f4 * h) - droop (f4 * h) - db (2 / (kPi * h) * std::sin (kPi * h * 0.25))));
    }
    check (es < 0.1, "saw: 45 harmonics within %.3f dB of 1/n", es);
    check (et < 0.1, "triangle: odd harmonics within %.3f dB of 1/n^2", et);
    check (ep < 0.1, "25 %% pulse: harmonics within %.3f dB of theory", ep);
    for (double note : { 1244.5, 4186.0, 8372.0 })
    {
        const double f = onBin (note);
        render (f, 0.5);
        Spectrum A (s.data() + 1000, n - 1000, fs);
        const double a = db (A.worstOff (f, 30, 20000) / A.at (f));
        check (a < -100, "saw at %.0f Hz: strongest alias below 20 kHz %.0f dB", f, a);
    }
    // Sync: the slave's spectrum sits on the master's harmonics.
    const double fm = onBin (523.25);
    for (const auto [type, hold] : { std::pair { Cem3340::reset, 0.0 }, { Cem3340::reset, 2.6e-6 }, { Cem3340::reverse, 0.0 } })
    {
        Cem3340 m, sl; Buf y (n); double d, worst = 0;
        sl.holdLen = hold * fs;
        for (size_t i = 0; i < n; ++i)
        {
            m.tick (fm / fs, 0.5, -1, Cem3340::none, d, d, d); sl.tick (1377.0 / fs, 0.5, m.syncAt, type, y[i], d, d);
            if (i > 100 && type == Cem3340::reset && m.syncAt >= 0) worst = std::max (worst, std::fabs (sl.phase - std::max (0.0, m.phase / fm - hold) * 1377));
        }
        Spectrum Y (y.data() + 4000, n - 4000, fs);
        double peak = 0; for (int h = 1; h < 20; ++h) peak = std::max (peak, Y.at (fm * h));
        // reversing repeats only every other master cycle
        const double a = db (Y.worstOff (type == Cem3340::reset ? fm : fm / 2, 30, 20000) / peak);
        check (a < -80 && worst < 1e-9, "sync 523 Hz / 1377 Hz, %s: strongest component off the pattern %.0f dB", type == Cem3340::reverse ? "pin 6 reversal (not used)" : hold > 0 ? "triangle held down for 2.6 us through pin 10 (the Rev 3.0 circuit)" : "instant reset", a);
    }
}

// Small-signal response of the modelled filter, from its parts.
static double filterTheory (double f, double pole, double k)
{
    const std::complex<double> s (0, f / pole);
    const auto one = 1.0 / (1.0 + s);
    const auto h = one * one * one * one;
    return std::abs (h / (1.0 + k * h));
}

static double vcFor (const Cem3320& f, double hz) { double lo = -0.1, hi = 0.4; for (int i = 0; i < 60; ++i) { const double m = 0.5 * (lo + hi); (f.poleHz (m) > hz ? lo : hi) = m; } return 0.5 * (lo + hi); }

static void filter()
{
    section ("CEM3320 filter");
    constexpr double fs = 192000;
    Cem3320 f; f.prepare (fs);
    const double oct = (vcFor (f, 200) - vcFor (f, 1600)) / 3;
    check (std::fabs (oct * 1000 - 17.8) < 0.2, "control law %.2f mV per octave (data sheet: 18 mV)", oct * 1000);
    const double vc = vcFor (f, 1000);
    const auto gain = [&] (double hz, double amp, double iCr)
    {
        f.reset();
        const size_t settle = size_t (fs * 1.0), n = size_t (std::round (std::ceil (0.1 * hz) / hz * fs));
        double re = 0, im = 0;
        for (size_t i = 0; i < settle + n; ++i)
        {
            const double p = 2 * kPi * hz / fs * double (i), y = f.tick (amp * std::sin (p), 0, vc, iCr);
            if (i >= settle) { re += y * std::sin (p); im += y * std::cos (p); }
        }
        return 2 * std::hypot (re, im) / double (n) / amp;
    };
    const double dc = gain (50, 1e-7, 0);
    double worst = 0;
    std::string line;
    for (double hz : { 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 })
    {
        const double got = db (gain (hz, 1e-7, 0) / dc), want = db (filterTheory (hz, 1000, 0) / filterTheory (50, 1000, 0));
        worst = std::max (worst, std::fabs (got - want));
        char b[64]; std::snprintf (b, sizeof b, "%.0f Hz %.1f  ", hz, got); line += b;
    }
    check (worst < 0.5, "small-signal response within %.2f dB of four poles at 1 kHz: %sdB", worst, line.c_str());
    check (std::fabs (db (dc) - db (3.4 * 100e3 * 1e6 / 1.1e6 * std::pow (100.0 / 91 / 1.1, 3))) < 0.2, "pass-band gain %.1f dB re 1 ohm (from the resistors: %.1f)", db (dc), db (3.4 * 100e3 * 1e6 / 1.1e6 * std::pow (100.0 / 91 / 1.1, 3)));

    // Onset of oscillation, and its frequency and level at full resonance.
    const auto ring = [&] (double iCr, double hz, double& amp)
    {
        const double v = vcFor (f, hz);
        f.reset(); Buf y; double d = 0;
        for (size_t i = 0; i < size_t (fs * 1.2); ++i) { d = f.tick (i < 20 ? 5e-6 : 0, 0, v, iCr); if (i > size_t (fs * 0.5)) y.push_back (d); }
        amp = rmsOf (y) * std::sqrt (2.0);
        Spectrum S (y.data(), y.size(), fs);
        return S.peakHz (hz, hz * 0.3);
    };
    double lo = 10e-6, hi = 60e-6, amp = 0;
    for (int i = 0; i < 12; ++i) { const double m = 0.5 * (lo + hi); ring (m, 1000, amp); (amp > 0.01 ? hi : lo) = m; }
    check (hi > 30e-6 && hi < 50e-6, "self-oscillation starts at %.1f uA, RESONANCE %.1f of 10", hi * 1e6, hi * 200e3);
    for (double hz : { 100.0, 1000.0, 6000.0 })
    {
        const double got = ring (50e-6, hz, amp);
        check (std::fabs (cents (got, hz)) < 60, "RESONANCE 10, poles at %.0f Hz: a sine at %.1f Hz (%+.0f cents), %.1f V peak", hz, got, cents (got, hz), amp);
    }
    // Distortion, in the pass band and at the corner.
    for (double hz : { 220.0, 2000.0 })
    {
        const double bin = fs / 65536, h0 = std::round (hz / bin) * bin, v = vcFor (f, 2000);
        f.reset(); Buf y;
        for (size_t i = 0; i < 90000; ++i) { const double o = f.tick (15e-6 * std::sin (2 * kPi * h0 * double (i) / fs), 0, v, 0); if (i >= 20000) y.push_back (o); }
        Spectrum S (y.data(), y.size(), fs);
        const double h2 = S.dbAt (2 * h0) - S.dbAt (h0), h3 = S.dbAt (3 * h0) - S.dbAt (h0);
        check (h2 < -20 && h3 < -20, "15 uA at %.0f Hz, poles at 2 kHz: %.2f V peak, 2nd harmonic %.1f dB, 3rd %.1f dB", h0, S.at (h0), h2, h3);
    }
}

static void envelope()
{
    section ("CEM3310 envelope");
    constexpr double fs = 192000;
    const auto time = [&] (double a, double d, double s, double r, int what)
    {
        Cem3310 e; e.rates (fs, a, d, s, r); e.setGate (true);
        long i = 0;
        while (e.phase == Cem3310::attack && i < 200 * 192000L) { e.tick(); ++i; }
        if (what == 0) return double (i) / fs;
        const long a0 = i;
        if (what == 1) { while (e.v > s + (5 - s) * std::exp (-1.0)) { e.tick(); ++i; } return double (i - a0) / fs; }
        for (int k = 0; k < 192000; ++k) e.tick();
        e.setGate (false); i = 0; const double v0 = e.v;
        while (e.v > v0 * std::exp (-1.0)) { e.tick(); ++i; }
        return double (i) / fs;
    };
    const Cem3310 ref;
    double worst = 0;
    for (double vc : { 0.0, -0.06, -0.12, -0.18 })
    {
        const double tau = ref.tau (vc), at = time (vc, vc, 2.5, vc, 0), want = tau * std::log (6.5 / 1.5);
        worst = std::max (worst, std::fabs (at / want - 1));
        note ("pin at %4.0f mV: tau %7.2f ms, attack to 5 V %7.2f ms", vc * 1000, tau * 1000, at * 1000);
    }
    check (worst < 0.01, "attack times within %.2f %% of tau ln(6.5 / 1.5)", worst * 100);
    check (std::fabs (time (0, -0.1, 2.5, 0, 1) / ref.tau (-0.1) - 1) < 0.01, "decay falls by 1/e of the way in one time constant");
    check (std::fabs (time (0, 0, 2.5, -0.1, 2) / ref.tau (-0.1) - 1) < 0.01, "release falls by 1/e in one time constant");
    Cem3310 e; e.rates (fs, -0.1, -0.05, 2, -0.1); e.setGate (true); for (int i = 0; i < 400000; ++i) e.tick();
    e.setGate (false); for (int i = 0; i < 5000; ++i) e.tick(); const double v = e.v; e.setGate (true); const double v2 = e.tick();
    check (v > 0.2 && v2 > v && v2 - v < 0.01, "a retriggered envelope attacks from where it is (%.2f V)", v);
}

static void vca()
{
    section ("CA3280 amplifiers and gain staging");
    LinOta l; l.set (68 * K, 20 * K, 20 * K, 0);
    check (std::fabs (l (1e-3, 2) / l (1e-3, 1) - 2) < 1e-6, "the linearised half is linear inside its range");
    check (std::fabs (l (1e-3, 20)) <= 1e-3 * kCa3280Iout * 1.0001, "and limits at the bias current's share");
    // The data sheet's impedance between the inputs, 700 ohms at I_D = 100 uA: the diodes' own plus bulk resistance.
    LinOta m; m.set (28.8 / 100e-6, 20 * K, 20 * K, 0);
    const double rD = m (1e-3, 0.1) / (1e-3 * kCa3280Iout) * 2 * kVT / (0.1 / (40 * K));
    check (rD > 450 && rD < 700, "its diodes are %.0f ohms at 100 uA: below the data sheet's 700, as ideal ones must be", rD);
    const double i1 = ota (100e-6, 1e-4), want = 100e-6 * kCa3280Iout * 1e-4 / (2 * kVT);
    check (std::fabs (i1 / want - 1) < 1e-4, "open loop half: gm = I_ABC k / 2V_T");
    check (std::fabs (pnpCurrent (5, 3.3 * K) * 3.3 * K + 0.6 + kVT * std::log (pnpCurrent (5, 3.3 * K) / 100e-6) - 5) < 1e-9, "the V-to-I converter solves its own loop equation");
}

static void wholeAnalog()
{
    section ("Analog boards without the computer");
    AnalogControl c;
    const auto setup = [&] (Analog& a, double fs)
    {
        a.setUnit (UnitSpread::make (1, 0)); a.prepare (fs); a.setDriftAmount (0);
        c = AnalogControl();
        for (int i = 0; i < 5; ++i) { c.cv[size_t (cvOsc1A + 2 * i)] = 5.2; c.cv[size_t (cvOsc1B + 2 * i)] = 5.2; }
        c.cv[cvFiltCutoff] = 10; c.cv[cvMixOscA] = 5; c.cv[cvAmpSustain] = 10; c.cv[cvFiltSustain] = 10;
        for (int i : { cvAmpAttack, cvAmpDecay, cvAmpRelease, cvFiltAttack, cvFiltDecay, cvFiltRelease }) c.cv[size_t (i)] = 7; // 10 V is fastest
        c.prog0 = 2; c.gates = 1; c.revision = 1;
    };
    Analog a; setup (a, 192000);
    Buf y;
    for (int i = 0; i < 192000; ++i) { const double v = a.tick (c, false); if (i > 50000) y.push_back (v); }
    Spectrum S (y.data(), y.size(), 192000);
    const double f = S.peakHz (a.oscFrequency (0, 0), 20);
    check (std::fabs (cents (f, a.oscFrequency (0, 0))) < 0.5, "one voice sounds at its oscillator's frequency, %.2f Hz, %.2f V rms", f, rmsOf (y));
    check (rmsOf (y) > 0.1, "output level is in range");
    c.gates = 0; y.clear();
    for (int i = 0; i < 192000 * 2; ++i) { const double v = a.tick (c, false); if (i > 192000) y.push_back (v); }
    check (db (rmsOf (y)) < -60, "released: residual %.0f dBV", db (rmsOf (y)));
    // noise spectrum is flat, a pseudo random sequence of 2^17 - 1 steps
    Mm5837 m; m.prepare (192000, 65800); const uint32_t start = m.reg; long steps = 0;
    do { const uint32_t was = m.reg; m.tick(); if (m.reg != was) ++steps; } while ((steps == 0 || m.reg != start) && steps < 200000);
    check (steps == 131071, "MM5837: sequence length %ld", steps);
}

static void decimator()
{
    section ("Sample rates");
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        Engine e; e.prepare (sr);
        check (e.internalRate() >= 176400 && e.latencySamples() < 40, "%6.0f Hz: runs at %.1f kHz inside, latency %d samples (%.2f ms)", sr, e.internalRate() / 1000, e.latencySamples(), e.latencySamples() / sr * 1000);
    }
}

// The five filters calculated together must be the single filter's equations and nothing else.
// Driven hard at high resonance this circuit is chaotic: even the single filter leaves its own path
// after a change of 1e-12 V. So every step is compared from the same state, 2 million of them.
static void filterBank()
{
    section ("Filters side by side (SIMD) against the single filter");
    const double fs = 192000; Cem3320 one[5]; Cem3320Bank bank;
    for (int i = 0; i < 5; ++i) { one[i].cP = (146 + 2 * i) * pF; one[i].prepare (fs); one[i].reset(); bank.prepare (i, one[i]); }
    bank.reset();
    Cem3320 path = one[3], nudged = path; nudged.v[0] += 1e-12;
    double worst = 0, peak = 0, apart = 0; uint32_t r = 7;
    for (int n = 0; n < 400000; ++n)
    {
        double in[kLanes], vc[kLanes], cr[kLanes], y[kLanes];
        for (int i = 0; i < 5; ++i)
        {
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            const double t = n / fs, level = (n / 40000) % 2 ? 140e-6 : 25e-6; // also far into the limits
            in[i] = level * (std::sin (2 * kPi * (80 + 130 * i) * t) + ((r & 1) ? 0.3 : -0.3));
            vc[i] = 0.10 + 0.14 * std::sin (2 * kPi * (0.7 + i) * t);
            cr[i] = i == 4 ? 0 : 30e-6 * i * (1 + std::sin (2 * kPi * 1.1 * t));
            for (int k = 0; k < 4; ++k) { one[i].v[k] = bank.v[k][i]; one[i].f[k] = bank.f[k][i]; one[i].lnI[k] = bank.lnI[k][i]; }
            one[i].hp = bank.hp[i]; one[i].iRes = bank.iRes[i];
        }
        in[5] = in[4]; vc[5] = vc[4]; cr[5] = cr[4];
        bank.tick (in, 1e-5, vc, cr, y);
        for (int i = 0; i < 5; ++i) { const double w = one[i].tick (in[i], 1e-5, vc[i], cr[i]); worst = std::max (worst, std::fabs (w - y[i])); peak = std::max (peak, std::fabs (w)); }
        apart = std::max (apart, std::fabs (path.tick (in[3], 1e-5, vc[3], cr[3]) - nudged.tick (in[3], 1e-5, vc[3], cr[3])));
    }
    check (std::isfinite (worst) && worst < 1e-5 && peak > 3, "moving cutoff, resonance, noise and overdrive: largest difference in a step %.2g V, peak %.1f V (%.0f dB)", worst, peak, db (worst / peak + 1e-30));
    note ("the single filter against itself nudged by 1e-12 V: up to %.1f V apart", apart);
}

int main()
{
    math(); roms(); timer(); oscillator(); filter(); envelope(); vca(); wholeAnalog(); decimator();
    filterBank();
    return finish();
}
