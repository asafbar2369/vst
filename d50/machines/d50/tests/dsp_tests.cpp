// d50_dsp_tests: engine-level checks of the D-50 sound engine, without JUCE or a plug-in host.
//
//   d50_dsp_tests [--audit] [BANK.syx ...]
//
// Each check states the law it measures and where that law comes from. Banks given on the
// command line (the user's own factory dumps; never part of the tree) are rendered patch by patch
// for finite, bounded, reproducible output. Exit code 0 when every check passes.

#include "D50Engine.h"
#include "D50SysEx.h"
#include "OutputStage.h"
#include "PcmSpace.h"
#include "TestPatch.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <random>
#include <string>
#include <vector>

// ---- allocation counter: the audio path must not allocate ---------------------------------------
#if defined(__GNUC__) && ! defined(__clang__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static std::atomic<bool> g_countAllocs { false };
static std::atomic<long> g_allocs { 0 };
void* operator new (std::size_t n)
{
    if (g_countAllocs.load (std::memory_order_relaxed)) g_allocs.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
int g_failures = 0, g_checks = 0;
void check (bool ok, const std::string& what)
{
    ++g_checks;
    if (! ok) ++g_failures;
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
}
std::string fmt (const char* f, double a, double b = 0, double c = 0)
{
    char buf[256];
    std::snprintf (buf, sizeof buf, f, a, b, c);
    return buf;
}

constexpr double kPi = 3.14159265358979323846;
double midiHz (double n) { return 440.0 * std::pow (2.0, (n - 69.0) / 12.0); }

// Magnitude of the component at f (Hann-windowed DFT bin at an arbitrary frequency).
double magnitudeAt (const std::vector<float>& x, size_t start, size_t n, double f, double rate)
{
    double re = 0, im = 0, wsum = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) (n - 1));
        const double ph = 2 * kPi * f * (double) i / rate;
        re += w * x[start + i] * std::cos (ph);
        im -= w * x[start + i] * std::sin (ph);
        wsum += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / wsum;
}

// The strongest component between lo and hi Hz, refined to a fraction of a cent.
double peakFrequency (const std::vector<float>& x, size_t start, size_t n, double lo, double hi, double rate)
{
    double best = lo, bestMag = -1;
    for (double f = lo; f <= hi; f += 0.25)
    {
        const double m = magnitudeAt (x, start, n, f, rate);
        if (m > bestMag) { bestMag = m; best = f; }
    }
    for (double step = 0.1; step > 0.0005; step *= 0.2)
    {
        double b = best, bm = bestMag;
        for (double f = best - 3 * step; f <= best + 3 * step; f += step)
        {
            const double m = magnitudeAt (x, start, n, f, rate);
            if (m > bm) { bm = m; b = f; }
        }
        best = b; bestMag = bm;
    }
    return best;
}

double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

struct Render
{
    std::vector<float> l, r;
};

// Renders notes held for `hold` seconds (no release) at `rate`.
Render render (dc::D50Engine& e, const uint8_t* patch, std::vector<int> notes, double seconds, double rate,
               int velocity = 100, int channel = 1)
{
    e.prepare (rate, 512);
    e.setPatch (patch);
    for (int n : notes) e.noteOn (n, float (velocity) / 127.0f, channel);
    Render out;
    const size_t n = size_t (seconds * rate);
    out.l.assign (n, 0.0f);
    out.r.assign (n, 0.0f);
    e.render (out.l.data(), out.r.data(), (int) n);
    return out;
}

bool finiteAndBounded (const Render& x, float bound)
{
    for (size_t i = 0; i < x.l.size(); ++i)
        if (! std::isfinite (x.l[i]) || ! std::isfinite (x.r[i]) || std::fabs (x.l[i]) > bound || std::fabs (x.r[i]) > bound)
            return false;
    return true;
}

std::vector<uint8_t> patchesFromSyx (const std::string& path)
{
    std::ifstream f (path, std::ios::binary);
    std::vector<uint8_t> d ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    std::vector<uint8_t> mem (64 * 448, 0);
    size_t got = 0;
    for (size_t i = 0; i < d.size(); ++i)
    {
        if (d[i] != 0xF0) continue;
        size_t j = i;
        while (j < d.size() && d[j] != 0xF7) ++j;
        if (j >= d.size()) break;
        d50::Message m;
        if (d50::parse (d.data() + i, j - i + 1, m) == d50::ParseResult::Ok && m.command == d50::kDT1
            && m.address >= d50::kPatchMemoryBase)
            for (int k = 0; k < m.dataLength; ++k)
            {
                const size_t at = m.address - d50::kPatchMemoryBase + (size_t) k;
                if (at < mem.size()) { mem[at] = m.data[k]; ++got; }
            }
        i = j;
    }
    if (got < mem.size()) mem.clear();
    return mem;
}

// ---- the checks -----------------------------------------------------------------------------------
void testPitch()
{
    std::puts ("\nPitch: the WG's law (coarse 36 neutral, IC25 0x0357; f = 440 * 2^((n-69)/12))");
    dc::D50Engine e;
    uint8_t p[448];
    testpatch::singlePartial (p, false);
    for (int note : { 45, 60, 69, 84 })
    {
        const auto x = render (e, p, { note }, 1.2, 32000);
        const double f = peakFrequency (x.l, 3200, 32000, midiHz (note) * 0.97, midiHz (note) * 1.03, 32000);
        check (std::fabs (cents (f, midiHz (note))) < 0.5, fmt ("square, note %.0f: %.3f Hz (%.2f cents)", note, f, cents (f, midiHz (note))));
    }
    // Through the output stage at a host rate the pitch must not move.
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        const auto x = render (e, p, { 69 }, 1.2, rate);
        const double f = peakFrequency (x.l, size_t (rate * 0.1), size_t (rate), 430, 450, rate);
        check (std::fabs (cents (f, 440.0)) < 0.5, fmt ("A4 at a %.0f Hz host: %.3f Hz", rate, f));
    }
    // Pitch bend: the patch's range (2 semitones in the test patch), wheel fully up.
    {
        e.prepare (32000, 512);
        e.setPatch (p);
        e.setPitchBend (1.0f);
        e.noteOn (69, 0.8f);
        std::vector<float> l (40000), r (40000);
        e.render (l.data(), r.data(), 40000);
        const double f = peakFrequency (l, 4000, 32000, 480, 510, 32000);
        check (std::fabs (cents (f, midiHz (71))) < 1.0, fmt ("bend +1 with range 2: %.3f Hz (B4 %.3f)", f, midiHz (71)));
    }
}

void testSawOctave()
{
    std::puts ("\nSawtooth = square x cosine of the fundamental (LA32; munt LA32WaveGenerator), so it sounds an octave up");
    dc::D50Engine e;
    uint8_t sq[448], saw[448];
    testpatch::singlePartial (sq, false);
    testpatch::singlePartial (saw, true);
    const auto a = render (e, sq, { 60 }, 1.2, 32000);
    const auto b = render (e, saw, { 60 }, 1.2, 32000);
    const double f0 = midiHz (60);
    const double sqFund = magnitudeAt (a.l, 3200, 32000, f0, 32000), sqOct = magnitudeAt (a.l, 3200, 32000, 2 * f0, 32000);
    const double sawFund = magnitudeAt (b.l, 3200, 32000, f0, 32000), sawOct = magnitudeAt (b.l, 3200, 32000, 2 * f0, 32000);
    check (sqFund > 10 * sqOct, fmt ("square: fundamental %.4f over 2nd harmonic %.6f (odd harmonics only)", sqFund, sqOct));
    check (sawOct > 10 * sawFund, fmt ("saw: 2f %.4f over f %.6f (the octave-up sawtooth)", sawOct, sawFund));
}

void testPulseWidth()
{
    std::puts ("\nPulse width: the duty halves every 25 panel steps (PicoFaceD5, calibrated on Roland's D-50 VST)");
    dc::D50Engine e;
    uint8_t p[448];
    testpatch::singlePartial (p, false);
    // Duty 25 % at panel 25 nulls every 4th harmonic; duty 12.5 % at panel 50 every 8th.
    for (int pw : { 25, 50 })
    {
        testpatch::partial (p, testpatch::kUpper, 0)[8] = (uint8_t) pw;
        const auto x = render (e, p, { 48 }, 1.2, 32000);
        const double f0 = midiHz (48);
        const int nullH = pw == 25 ? 4 : 8;
        const double h1 = magnitudeAt (x.l, 3200, 32000, f0, 32000);
        const double hn = magnitudeAt (x.l, 3200, 32000, f0 * nullH, 32000);
        check (hn < h1 * 0.02, fmt ("panel %.0f: harmonic %.0f at %.1f dB under the fundamental", pw, nullH, 20 * std::log10 (hn / h1 + 1e-12)));
    }
}

void testRing()
{
    std::puts ("\nStructure 2 (S + ring(S,S)): sum and difference frequencies appear; structure 1 has none");
    dc::D50Engine e;
    uint8_t p[448];
    testpatch::neutral (p);
    for (int i = 0; i < 2; ++i) testpatch::partial (p, testpatch::kUpper, i)[6] = 0;   // squares
    testpatch::partial (p, testpatch::kUpper, 1)[0] = 36 + 7;                          // P2 a fifth up
    const double f1 = midiHz (60), f2 = midiHz (67);
    auto diffLevel = [&] (int structure)
    {
        testpatch::common (p, testpatch::kUpper)[10] = (uint8_t) structure;
        const auto x = render (e, p, { 60 }, 1.2, 32000);
        return magnitudeAt (x.l, 3200, 32000, f2 - f1, 32000) / magnitudeAt (x.l, 3200, 32000, f1, 32000);
    };
    const double mix = diffLevel (0), ring = diffLevel (1);
    check (ring > 0.05 && mix < 0.003, fmt ("difference tone %.1f Hz: ring %.3f, mix %.5f of P1's fundamental", f2 - f1, ring, mix));
}

dc::PcmSpace synthPcm()
{
    dc::PcmSpace pcm;
    pcm.words.assign (dc::PcmSpace::kWords, 0.0f);
    // PCM 50 (Lorgan): a 256-word cycle at word 192512. Fill with one sine cycle per 256 words.
    for (int k = 0; k < 2048; ++k) pcm.words[192512 + (size_t) k] = (float) std::sin (2 * kPi * k / 256.0);
    // PCM 1: a one-shot of 4096 words at word 0, constant level.
    for (int k = 0; k < 4096; ++k) pcm.words[(size_t) k] = 0.5f;
    return pcm;
}

void testPcm()
{
    std::puts ("\nPCM: every wave plays at f/250 words per sample (IC25 0x0F44: PCM pitch word - 4 octaves)");
    const auto pcm = synthPcm();
    dc::D50Engine e;
    uint8_t p[448];
    testpatch::neutral (p);
    testpatch::common (p, testpatch::kUpper)[10] = 5;    // structure 6: P + P
    testpatch::common (p, testpatch::kUpper)[46] = 1;    // partial 1 only
    uint8_t* b = testpatch::partial (p, testpatch::kUpper, 0);
    b[7] = 49;                                           // PCM 50
    e.setPcm (&pcm);
    {
        const auto x = render (e, p, { 60 }, 1.2, 32000);
        const double expect = midiHz (60) / 250.0 * 32000.0 / 256.0;   // 130.81 Hz: a C, by construction
        const double f = peakFrequency (x.l, 3200, 32000, expect * 0.97, expect * 1.03, 32000);
        check (std::fabs (cents (f, expect)) < 0.5, fmt ("256-word loop on C4: %.3f Hz (expected %.3f)", f, expect));
        // The loop is seamless: no sample-to-sample step larger than the sine's own slope allows.
        double maxStep = 0, peak = 0;
        for (size_t i = 3200; i < 35200; ++i)
        {
            maxStep = std::max (maxStep, (double) std::fabs (x.l[i] - x.l[i - 1]));
            peak = std::max (peak, (double) std::fabs (x.l[i]));
        }
        const double slope = peak * 2 * kPi * f / 32000.0;
        check (maxStep < slope * 1.05, fmt ("loop wraps without a click: largest step %.5f, sine slope %.5f", maxStep, slope));
    }
    {
        // A one-shot: PCM 1, 4096 words, plays 4096 / (f/250) samples and stops.
        b[7] = 0;
        const auto x = render (e, p, { 60 }, 0.5, 32000);
        const double step = midiHz (60) / 250.0;
        const size_t expectEnd = size_t (4096.0 / step);
        size_t last = 0;
        for (size_t i = 0; i < x.l.size(); ++i) if (std::fabs (x.l[i]) > 1e-6f) last = i;
        check (std::abs ((long) last - (long) expectEnd) <= 2, fmt ("one-shot ends after %.0f samples (expected %.0f)", (double) last, (double) expectEnd));
    }
    {
        // Without a ROM a PCM partial is silent: nothing is substituted.
        dc::D50Engine silent;
        b[7] = 49;
        const auto x = render (silent, p, { 60 }, 0.3, 32000);
        double peak = 0;
        for (float v : x.l) peak = std::max (peak, (double) std::fabs (v));
        check (peak == 0.0, "no PCM ROM: the PCM partial is silent");
    }
}

// Power-weighted spectral centroid of [t0, t1) seconds of a render, by DFT over a Hann window.
double centroidHz (const std::vector<float>& x, double rate, double t0, double t1)
{
    constexpr double kTwoPi = 6.283185307179586;
    const size_t a = size_t (t0 * rate), n = size_t ((t1 - t0) * rate);
    double num = 0, den = 0;
    for (size_t k = 1; k < n / 2; k += 2)       // every other bin is plenty for a centroid
    {
        double re = 0, im = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (kTwoPi * double (i) / double (n));
            const double ph = kTwoPi * double (k) * double (i) / double (n);
            re += w * x[a + i] * std::cos (ph);
            im -= w * x[a + i] * std::sin (ph);
        }
        const double pw = re * re + im * im, f = double (k) * rate / double (n);
        num += f * pw;
        den += pw;
    }
    return den > 0 ? num / den : 0.0;
}

void testTvfEnvelope()
{
    std::puts ("\nTVF envelope: the firmware's byte, one cutoff unit per unit (a real D-50: Soundtrack's Lower tone)");
    // Soundtrack's Lower partial in miniature: narrow pulse, cutoff 37, envelope depth 100 falling from
    // L1 100 to 0 over T2 63, no velocity term. On the hardware its brightness falls from the
    // first frames (1556 -> 1197 Hz between 0.1 and 0.4 s at C4); with the envelope at twice the
    // byte, as upstream calibrated on Roland's software, it sits clamped at the ceiling instead.
    uint8_t p[448];
    testpatch::singlePartial (p, false);
    uint8_t* b = testpatch::partial (p, testpatch::kUpper, 0);
    b[8] = 100; b[13] = 37; b[18] = 100; b[19] = 0;   // narrowest pulse, as Soundtrack's PW 82 at velocity
    const uint8_t t[5] = { 0, 63, 0, 0, 69 }, l[5] = { 100, 0, 0, 0, 0 };
    for (int i = 0; i < 5; ++i) { b[22 + i] = t[i]; b[27 + i] = l[i]; }
    dc::D50Engine e;
    const auto r = render (e, p, { 67 }, 0.6, 32000);
    const double early = centroidHz (r.l, 32000, 0.05, 0.15), later = centroidHz (r.l, 32000, 0.30, 0.40);
    check (later < 0.92 * early, fmt ("G4: centroid %.0f Hz at 0.05-0.15 s, %.0f Hz at 0.30-0.40 s: falling from the start (at twice the byte it holds still at the ceiling)", early, later));
}

void testPolyphony()
{
    std::puts ("\nVoices: 16 in WHOLE, 8 per tone otherwise; a full pool drops the new note (IC25 0x2DA1, no stealing)");
    uint8_t p[448];
    testpatch::neutral (p);
    for (int mode : { 0, 1, 2 })
    {
        p[384 + 18] = (uint8_t) mode;
        dc::D50Engine e;
        e.prepare (32000, 512);
        e.setPatch (p);
        for (int i = 0; i < 40; ++i) e.noteOn (36 + i, 0.8f);
        std::vector<float> l (512), r (512);
        e.render (l.data(), r.data(), 512);
        const int expect = mode == 0 ? 16 : (mode == 1 ? 8 : 16);
        check (e.activeVoiceCount() == expect, fmt ("key mode %.0f: %.0f notes sound (expected %.0f)", mode, e.activeVoiceCount(), expect));
    }
}

void testHoldAndSeparate()
{
    std::puts ("\nHold Mode U holds the Upper only; SEPARATE plays Lower on the basic channel, Upper on the Rx channel");
    uint8_t p[448];
    testpatch::neutral (p);
    p[384 + 18] = 1;    // DUAL
    p[384 + 21] = 0;    // hold U
    dc::D50Engine e;
    e.prepare (32000, 512);
    e.setPatch (p);
    std::vector<float> l (32000), r (32000);
    e.setSustain (true);
    e.noteOn (60, 0.8f);
    e.render (l.data(), r.data(), 1000);
    e.noteOff (60);
    e.render (l.data(), r.data(), 32000);
    check (e.activeToneCount (true) == 1 && e.activeToneCount (false) == 0, fmt ("pedal down, key up: upper %.0f, lower %.0f", e.activeToneCount (true), e.activeToneCount (false)));
    e.setSustain (false);
    e.render (l.data(), r.data(), 32000);
    check (e.activeToneCount (true) == 0, "pedal up: the upper releases");

    p[384 + 18] = 3;    // SEPARATE
    p[384 + 38] = 2;    // separate Rx channel 2
    dc::D50Engine s;
    s.prepare (32000, 512);
    s.setBasicReceiveChannel (1);
    s.setPatch (p);
    s.noteOn (60, 0.8f, 1);
    s.render (l.data(), r.data(), 512);
    const bool lowerOnly = s.activeToneCount (false) == 1 && s.activeToneCount (true) == 0;
    s.noteOn (64, 0.8f, 2);
    s.render (l.data(), r.data(), 512);
    const bool both = s.activeToneCount (false) == 1 && s.activeToneCount (true) == 1;
    s.noteOn (67, 0.8f, 5);
    s.render (l.data(), r.data(), 512);
    const bool ignored = s.activeToneCount (false) == 1 && s.activeToneCount (true) == 1;
    check (lowerOnly && both && ignored, "basic channel -> Lower, channel 2 -> Upper, other channels ignored");

    // Factor 38 OFF: the Upper tone takes the global Separate receive channel (Advanced p.56).
    p[384 + 38] = 0;
    dc::D50Engine g;
    g.prepare (32000, 512);
    g.setBasicReceiveChannel (1);
    g.setSeparateReceiveChannel (9);
    g.setPatch (p);
    g.noteOn (64, 0.8f, 9);
    g.render (l.data(), r.data(), 512);
    check (g.activeToneCount (true) == 1 && g.activeToneCount (false) == 0,
           "patch Separate Rx OFF: the Upper tone answers the global Separate channel (here 9)");
}

void testOutputStage()
{
    std::puts ("\nOutput stage: 32 kHz chip samples -> host rate, with the DAC's zero-order hold");
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        dc::OutputStage o;
        o.prepare (rate);
        check (std::fabs (o.dcGain() - 1.0) < 1e-6, fmt ("%.0f Hz: unity at DC", rate));
        for (double fin : { 1000.0, 10000.0, 14000.0 })
        {
            o.reset();
            size_t k = 0;
            const size_t n = size_t (rate);
            std::vector<float> l (n), r (n);
            o.process (l.data(), r.data(), (int) n, [&] (float& a, float& b) { a = b = (float) std::sin (2 * kPi * fin * (double) k++ / 32000.0); });
            const double got = 20 * std::log10 (magnitudeAt (l, n / 4, n / 2, fin, rate));
            const double x = kPi * fin / 32000.0;
            const double zoh = 20 * std::log10 (std::sin (x) / x);
            check (std::fabs (got - zoh) < 0.15, fmt ("%.0f Hz in: %.2f dB (sample-and-hold %.2f dB)", fin, got, zoh));
            if (32000.0 - fin < rate / 2)
            {
                const double image = 20 * std::log10 (magnitudeAt (l, n / 4, n / 2, 32000.0 - fin, rate) + 1e-12);
                check (image < -80, fmt ("its image at %.0f Hz: %.1f dB", 32000.0 - fin, image));
            }
        }
    }
    dc::OutputStage o;
    o.prepare (32000.0);
    check (o.isBypassed(), "a 32 kHz host gets the chip's samples untouched");
}

void testDeterminismAndAllocation()
{
    std::puts ("\nReal time: reproducible renders, no heap allocation while playing, editing or switching patches");
    uint8_t p[448];
    testpatch::neutral (p);
    dc::D50Engine e;
    const auto a = render (e, p, { 48, 52, 55 }, 0.5, 48000);
    const auto b = render (e, p, { 48, 52, 55 }, 0.5, 48000);
    check (a.l == b.l && a.r == b.r, "the same notes after prepare() render the same samples");

    e.prepare (48000, 512);
    e.setPatch (p);
    std::vector<float> l (512), r (512);
    g_allocs = 0;
    g_countAllocs = true;
    for (int block = 0; block < 200; ++block)
    {
        if (block % 10 == 0) e.noteOn (40 + block / 10, 0.7f);
        if (block % 10 == 5) e.noteOff (40 + block / 10);
        if (block % 7 == 0) { p[13] = (uint8_t) (block % 100); e.setPatch (p); }               // live edit
        if (block == 100) { p[384 + 30] = 7; p[384 + 18] = 1; e.setPatch (p); }               // reverb type, key mode
        e.setPitchBend (std::sin (block * 0.1f));
        e.setModWheel (0.5f);
        e.render (l.data(), r.data(), 512);
    }
    e.allSoundOff();
    g_countAllocs = false;
    check (g_allocs == 0, fmt ("%.0f allocations in 200 blocks", (double) g_allocs.load()));
}

void testFuzz()
{
    std::puts ("\nEvery value the MIDI Implementation allows: 300 random patches, finite and bounded output");
    std::mt19937 rng (12345);
    int bad = 0;
    for (int t = 0; t < 300; ++t)
    {
        uint8_t p[448];
        for (int o = 0; o < 448; ++o)
            p[o] = (uint8_t) std::uniform_int_distribution<int> (0, d50::maxValueForTempOffset (o)) (rng);
        dc::D50Engine e;
        const auto x = render (e, p, { 36 + t % 48, 60 }, 0.25, 48000, 1 + t % 127, 1);
        if (! finiteAndBounded (x, 16.0f)) ++bad;
    }
    check (bad == 0, fmt ("%.0f of 300 random patches produced non-finite or runaway output", bad));
}

void testBank (const std::string& path)
{
    const auto mem = patchesFromSyx (path);
    std::printf ("\nBank %s\n", path.c_str());
    if (mem.empty()) { check (false, "bank read (64 complete patches)"); return; }
    int finite = 0;
    double maxPeak = 0;
    for (int i = 0; i < 64; ++i)
    {
        dc::D50Engine e;
        e.prepare (48000, 512);
        e.setPatch (mem.data() + i * 448);
        std::vector<float> l (48000 * 3), r (48000 * 3);
        e.noteOn (60, 100 / 127.0f);
        e.noteOn (64, 100 / 127.0f);
        e.render (l.data(), r.data(), 48000 * 2);
        e.noteOff (60);
        e.noteOff (64);
        e.render (l.data() + 96000, r.data() + 96000, 48000);
        Render x { l, r };
        if (finiteAndBounded (x, 8.0f)) ++finite;
        for (size_t k = 0; k < l.size(); ++k) maxPeak = std::max ({ maxPeak, (double) std::fabs (l[k]), (double) std::fabs (r[k]) });
    }
    check (finite == 64, fmt ("%.0f of 64 patches finite and bounded; loudest peak %.3f", finite, maxPeak));
}

// Solo modes (-S) give a tone one voice: a new note takes the same slot back, so portamento glides
// from the previous note's pitch (the slot's slew, IC25 0x05A7-0x05D1). Warbler Solo and the
// DUAL-S 8va basses of the factory library rely on it.
void testSoloPortamento()
{
    std::puts ("\nSolo: one voice per tone, and portamento glides from the previous note");
    uint8_t p[448];
    testpatch::singlePartial (p, false);
    p[384 + 18] = 4;     // WHOLE-S
    p[384 + 20] = 2;     // portamento mode UL
    p[384 + 28] = 60;    // portamento time
    dc::D50Engine e;
    e.prepare (32000, 256);
    e.setPatch (p);
    e.setPortamento (true);
    std::vector<float> l (96000), r (96000);
    e.noteOn (60, 0.8f);
    e.render (l.data(), r.data(), 16000);
    std::fill (l.begin(), l.end(), 0.0f);   // render() adds into the buffers
    std::fill (r.begin(), r.end(), 0.0f);
    e.noteOn (72, 0.8f);
    e.render (l.data(), r.data(), 96000);
    check (e.activeVoiceCount() == 1, fmt ("WHOLE-S: %.0f voice sounding after a legato pair", e.activeVoiceCount()));
    const double early = peakFrequency (l, 640, 2048, midiHz (59), midiHz (73), 32000);
    const double late = peakFrequency (l, 80000, 8192, midiHz (71), midiHz (73), 32000);
    check (early > midiHz (60) * 1.03 && early < midiHz (72) * 0.97,
           fmt ("20-84 ms after the second key: %.1f Hz, between C4 %.1f and C5 %.1f", early, midiHz (60), midiHz (72)));
    check (std::fabs (cents (late, midiHz (72))) < 2.0, fmt ("after the glide: %.2f Hz (C5 %.2f)", late, midiHz (72)));
}

// Chase Play (D-50 Advanced p.74, D-550 Owner's Manual pp.20, 47): WHOLE and DUAL only; the key
// sounds the Upper tone, the chase follows Time apart at Level/100 per step. The spacing law
// ((Time + 1) ticks of 97.66 Hz) is this engine's estimate, not a documented value.
void testChase()
{
    std::puts ("\nChase Play: Upper first, then the chase steps Time apart (switch at D-550 byte 40)");
    auto voices = [] (int keyMode, int chaseMode, int level, bool switchOn, std::vector<int> at)
    {
        uint8_t p[448];
        testpatch::neutral (p);
        p[384 + 18] = (uint8_t) keyMode;
        p[384 + 34] = (uint8_t) chaseMode;
        p[384 + 35] = (uint8_t) level;
        p[384 + 36] = 50;
        p[384 + 40] = switchOn ? 1 : 0;
        dc::D50Engine e;
        e.prepare (32000, 256);
        e.setPatch (p);
        e.noteOn (60, 1.0f);
        std::vector<float> l (1024), r (1024);
        std::vector<std::pair<int, int>> counts;
        int t = 0;
        for (int stop : at)
        {
            while (t < stop) { const int n = std::min (1024, stop - t); e.render (l.data(), r.data(), n); t += n; }
            counts.push_back ({ e.activeToneCount (true), e.activeToneCount (false) });
        }
        return counts;
    };
    const int step = (int) std::lround (51 * 32000.0 / (6.0e6 / 6.0 / 10240.0));   // Time 50
    const std::vector<int> at { 1000, step + 1000, 3 * step + 1000, 8 * step + 1000 };
    auto ul = voices (1, 0, 100, true, at);
    check (ul[0] == std::make_pair (1, 0) && ul[1] == std::make_pair (1, 1) && ul[2] == std::make_pair (1, 1),
           "DUAL UL: Upper at the key, Lower once one step later, nothing after");
    auto ulu = voices (1, 2, 100, true, at);
    check (ulu[1] == std::make_pair (1, 1) && ulu[2] == std::make_pair (2, 2),
           fmt ("DUAL ULU: Lower, Upper, Lower ... (after 3 steps: upper %.0f, lower %.0f)", ulu[2].first, ulu[2].second));
    auto ull = voices (0, 1, 50, true, at);
    check (ull[0].first == 1 && ull[3].first == 7,
           fmt ("WHOLE ULL at level 50, velocity 127: %.0f Upper voices after 8 steps (6 repeats reach one velocity step)", ull[3].first));
    auto off = voices (1, 0, 100, false, at);
    auto split = voices (2, 0, 100, true, at);
    check (off[0] == std::make_pair (1, 1) && off[1] == std::make_pair (1, 1),
           "switch off: DUAL sounds both tones at the key, no chase");
    check (split[1].first + split[1].second == 1, "SPLIT: no chase (the D-50 refuses it outside WHOLE and DUAL)");
}

// An edit to an LFO byte while notes sound must be heard at once (the GUI and SysEx write single
// bytes into a running patch), not only after the next prepare().
void testLiveLfoEdit()
{
    std::puts ("\nLive edits: an LFO rate change reaches a sounding note");
    uint8_t p[448];
    testpatch::singlePartial (p, false);
    uint8_t* c = testpatch::common (p, testpatch::kUpper);
    c[22] = 60;            // P-Mod LFO depth: vibrato from LFO-1
    c[25] = 0;             // LFO-1 triangle
    c[26] = 40;            // LFO-1 rate
    c[27] = 0;             // no delay
    testpatch::partial (p, testpatch::kUpper, 0)[3] = 1;   // WG LFO mode: +1 (follows LFO-1)
    auto run = [&] (bool edit)
    {
        dc::D50Engine e;
        e.prepare (32000, 256);
        e.setPatch (p);
        e.noteOn (69, 0.8f);
        std::vector<float> l (64000), r (64000);
        e.render (l.data(), r.data(), 32000);
        if (edit)
        {
            uint8_t q[448];
            std::memcpy (q, p, 448);
            testpatch::common (q, testpatch::kUpper)[26] = 80;
            e.setPatch (q);
        }
        e.render (l.data() + 32000, r.data() + 32000, 32000);
        return l;
    };
    const auto a = run (false), b = run (true);
    double first = 0, second = 0;
    for (size_t i = 0; i < 32000; ++i) first += std::fabs (a[i] - b[i]);
    for (size_t i = 32000; i < 64000; ++i) second += std::fabs (a[i] - b[i]);
    check (first == 0.0 && second > 1.0, fmt ("rate 40 -> 80 mid-note: difference before %.3f, after %.1f", first, second));
}

// ---- byte audit: every sound-relevant byte of the temporary area must reach the sound ---------------
// The panel, the GUI and SysEx all edit the same 448 bytes (*4-4..*4-6), so a byte the engine never
// reads is a dead control. Each byte is changed on several random but audible base patches and a
// scene that exercises keys, velocities, both MIDI channels, sustain, wheel, aftertouch, bend and
// portamento is rendered; a byte counts as connected when any change alters any output sample.
// Bytes with no sound by definition: names, "Extension" bytes, MIDI transmit channel and transmit
// program change.
bool inertByDefinition (int offset)
{
    const int local = offset % 64;
    if (offset >= 384) return local <= 17 || local == 37 || local == 39 || local >= 43;
    if ((offset % 192) >= 128) return local <= 9 || local >= 48;
    return local >= 54;
}

dc::PcmSpace auditPcm()
{
    // Not Roland data: a deterministic, region-dependent waveform so that every wave number differs.
    dc::PcmSpace pcm;
    pcm.words.assign (dc::PcmSpace::kWords, 0.0f);
    for (size_t k = 0; k < pcm.words.size(); ++k)
    {
        const double region = double (k >> 11);
        pcm.words[k] = (float) (0.6 * std::sin (2 * kPi * (double) k * (1.0 + std::fmod (region, 7.0)) / 128.0)
                                + 0.3 * std::sin (2 * kPi * (double) k * (2.0 + std::fmod (region * 3.0, 11.0)) / 256.0));
    }
    return pcm;
}

std::vector<float> auditScene (dc::D50Engine& e, const uint8_t* p, const dc::PcmSpace* pcm, bool portaOverride)
{
    constexpr double rate = 32000;
    e.prepare (rate, 256);
    e.setPitchBend (0.0f);   // the scene starts from neutral controllers; the engine keeps the last
    e.setAftertouch (0.0f);  // values the host sent across prepare(), as a MIDI receiver does
    e.setPcm (pcm);
    e.setPatch (p);
    if (portaOverride) e.setPortamento (true);   // CC65 on; otherwise the patch's own switches
    else e.resetPortamento();
    e.setModWheel (0.6f);
    std::vector<float> out;
    out.reserve (2 * 29000);
    float l[256], r[256];
    int t = 0;
    auto run = [&] (double until)
    {
        while (t < int (until * rate))
        {
            std::fill (l, l + 256, 0.0f);
            std::fill (r, r + 256, 0.0f);
            e.render (l, r, 256);
            out.insert (out.end(), l, l + 256);
            out.insert (out.end(), r, r + 256);
            t += 256;
        }
    };
    e.noteOn (48, 0.35f, 1); e.noteOn (72, 0.95f, 1); e.noteOn (60, 0.7f, 2);
    run (0.05); e.setSustain (true);
    run (0.08); e.setAftertouch (0.7f);
    run (0.12); e.noteOff (48, 1);
    run (0.15); e.noteOn (79, 0.6f, 1);
    run (0.20); e.setPitchBend (0.4f);
    run (0.25); e.noteOn (67, 0.8f, 2);
    run (0.45); e.noteOff (72, 1); e.noteOff (79, 1); e.noteOff (60, 2); e.noteOff (67, 2);
    run (0.50); e.setSustain (false);
    run (0.90);
    return out;
}

void randomAudiblePatch (uint8_t* p, std::mt19937& rng, int keyMode, int structure)
{
    for (int o = 0; o < 448; ++o)
    {
        const int m = d50::maxValueForTempOffset (o);
        p[o] = (uint8_t) std::uniform_int_distribution<int> (0, m) (rng);
    }
    for (int tone : { testpatch::kUpper, testpatch::kLower })
    {
        for (int i = 0; i < 2; ++i)
        {
            uint8_t* b = testpatch::partial (p, tone, i);
            b[13] = (uint8_t) std::max<int> (b[13], 45);   // cutoff
            b[35] = (uint8_t) std::max<int> (b[35], 70);   // TVA level
            b[47] = (uint8_t) std::max<int> (b[47], 40);   // TVA sustain
            b[44] = (uint8_t) std::max<int> (b[44], 40);
        }
        uint8_t* c = testpatch::common (p, tone);
        c[10] = (uint8_t) structure;
        c[46] = 3;
    }
    p[384 + 18] = (uint8_t) keyMode;
    p[384 + 32] = (uint8_t) std::max<int> (p[384 + 32], 70);   // total volume
}

void testByteAudit()
{
    std::puts ("\nByte audit: each sound-relevant byte of the 448-byte temporary area changes the sound");
    const dc::PcmSpace pcm = auditPcm();
    std::mt19937 rng (0xD50);
    // Nine fully random bases (one per key mode), and nine whose envelopes are fast enough that
    // every stage is reached while the keys are down, with the filter in its moving range.
    constexpr int kBases = 18;
    std::vector<std::array<uint8_t, 448>> bases (kBases);
    for (int i = 0; i < kBases; ++i)
    {
        uint8_t* b = bases[(size_t) i].data();
        randomAudiblePatch (b, rng, i % 9, (i * 3) % 7);
        if (i < 9) continue;
        for (int tone : { testpatch::kUpper, testpatch::kLower })
        {
            for (int q = 0; q < 2; ++q)
            {
                uint8_t* pp = testpatch::partial (b, tone, q);
                for (int t : { 22, 23, 24, 25, 26, 39, 40, 41, 42, 43 }) pp[t] = (uint8_t) (pp[t] % 31);
                pp[13] = (uint8_t) (30 + pp[13] % 41);
                pp[18] = (uint8_t) (30 + pp[18] % 51);
            }
            uint8_t* c = testpatch::common (b, tone);
            for (int t : { 13, 14, 15, 16 }) c[t] = (uint8_t) (c[t] % 16);
        }
        b[384 + 36] = (uint8_t) (b[384 + 36] % 20);          // chase steps close enough to hear
        b[384 + 35] = (uint8_t) (60 + b[384 + 35] % 41);      // several of them
        b[384 + 40] = 1;                                       // chase switch on (WHOLE/DUAL bases)
    }
    dc::D50Engine e;
    std::vector<std::vector<float>> ref;
    for (int i = 0; i < kBases; ++i) ref.push_back (auditScene (e, bases[(size_t) i].data(), &pcm, i % 2 == 1));
    {
        // The audit reuses one engine, so a patch loaded after another must render as if fresh.
        dc::D50Engine fresh;
        const auto again = auditScene (fresh, bases[(size_t) kBases - 1].data(), &pcm, (kBases - 1) % 2 == 1);
        check (again == ref.back(), "a patch loaded after prepare() renders exactly as on a fresh engine");
    }
    std::vector<int> dead, inertButLive;
    for (int o = 0; o < 448; ++o)
    {
        const int m = d50::maxValueForTempOffset (o);
        bool live = false;
        for (int i = 0; i < kBases && ! live; ++i)
        {
            for (int step : { m / 2 + 1, 1 })
            {
                auto p = bases[(size_t) i];
                p[(size_t) o] = (uint8_t) ((p[(size_t) o] + step) % (m + 1));
                if (p[(size_t) o] == bases[(size_t) i][(size_t) o]) continue;
                const auto x = auditScene (e, p.data(), &pcm, i % 2 == 1);
                for (size_t k = 0; k < x.size() && ! live; ++k) live = x[k] != ref[(size_t) i][k];
                if (live) break;
            }
        }
        if (! live && ! inertByDefinition (o)) dead.push_back (o);
        if (live && inertByDefinition (o)) inertButLive.push_back (o);
    }
    auto name = [] (int o)
    {
        const int local = o % 64;
        const char* blk = o >= 384 ? "patch" : (o % 192) >= 128 ? (o < 192 ? "upper common" : "lower common")
                                               : o < 192 ? (o < 64 ? "upper P1" : "upper P2") : (o < 256 ? "lower P1" : "lower P2");
        const auto& info = o >= 384 ? d50::patchParam (local) : (o % 192) >= 128 ? d50::commonParam (local) : d50::partialParam (local);
        return std::string (blk) + " " + std::to_string (local) + " " + info.name;
    };
    for (int o : dead) std::printf ("      dead: %s\n", name (o).c_str());
    for (int o : inertButLive) std::printf ("      note: %s changes the sound\n", name (o).c_str());
    check (dead.empty(), fmt ("%.0f sound-relevant bytes never reach the sound", (double) dead.size()));
}
} // namespace

int main (int argc, char** argv)
{
    std::puts ("D-50 engine DSP checks");
    testPitch();
    testSawOctave();
    testPulseWidth();
    testTvfEnvelope();
    testRing();
    testPcm();
    testPolyphony();
    testHoldAndSeparate();
    testOutputStage();
    testDeterminismAndAllocation();
    testLiveLfoEdit();
    testSoloPortamento();
    testChase();
    testFuzz();
    for (int i = 1; i < argc; ++i)
    {
        if (std::string (argv[i]) == "--audit") testByteAudit();
        else testBank (argv[i]);
    }
    std::printf ("\n%d checks, %d failed.\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
