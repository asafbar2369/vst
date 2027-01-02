// Tests that run the original firmware. Usage: firmware_tests <folder with the four ROM files>
// Without the ROM files they are skipped (exit code 77), never replaced by something else.
// SPDX-License-Identifier: AGPL-3.0-only
#include "testing.h"
#include "../plugin/Tuning.h"
#include "../plugin/VintageBank.h"
#include "../plugin/InitPrograms.h"
#include "../plugin/PatchSheets.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
using namespace t;

static RomCollection roms;
static double SR = 48000;

static Buf play (Engine& e, double seconds, int block = 64)
{
    std::vector<float> o (size_t (seconds * SR));
    for (size_t i = 0; i < o.size(); i += size_t (block)) e.process (&o[i], int (std::min (size_t (block), o.size() - i)));
    return Buf (o.begin(), o.end());
}
static std::unique_ptr<Engine> boot (uint32_t seed = 1, double spread = 1, double drift = 0)
{
    auto e = std::make_unique<Engine>();
    e->setUnit (seed, spread);
    e->prepare (SR);
    e->analog.setDriftAmount (drift);
    e->loadRoms (roms.firmware());
    e->board.nvram() = roms.part[3];
    if (! e->powerOn (true)) check (false, "power on");
    return e;
}
static void press (Engine& e, int sw) { e.board.setSwitch (sw, true); play (e, 0.05); e.board.setSwitch (sw, false); play (e, 0.05); }
static const AnalogControl& ctl (Engine& e) { return e.board.control(); }

// Leaves PRESET, sets every knob and brings the switches to the given latches.
static void panel (Engine& e, std::initializer_list<std::pair<int, double>> knobs, int p0, int p1, int p2, bool unison = false)
{
    for (int i = 0; i < potCount; ++i) e.board.setPot (i, 0);
    for (int i : { potFiltSustain, potAmpSustain, potFiltCutoff }) e.board.setPot (i, 1);
    for (auto [k, v] : knobs) e.board.setPot (k, v);
    if (e.board.ram()[0x84] & 0x80) press (e, swPreset);
    play (e, 0.1);
    const struct { int latch, mask, sw; } map[] = {
        { 0, 1, swOscASqr }, { 0, 2, swOscASaw }, { 0, 4, swOscASync }, { 0, 8, swOscBSaw }, { 0, 16, swOscBTri }, { 0, 32, swOscBSqr }, { 0, 64, swOscBKbd },
        { 1, 1, swPmodFreqA }, { 1, 2, swPmodPwA }, { 1, 4, swPmodFilt }, { 1, 8, swLfoSaw }, { 1, 16, swLfoTri }, { 1, 32, swLfoSqr }, { 1, 64, swFiltKbd },
        { 2, 1, swWmodFreqA }, { 2, 2, swWmodFreqB }, { 2, 4, swWmodPwA }, { 2, 8, swWmodPwB }, { 2, 16, swWmodFilt }, { 2, 32, swOscBLo } };
    for (const auto& m : map)
    {
        const int want[3] = { p0, p1, p2 }, have[3] = { ctl (e).prog0, ctl (e).prog1, ctl (e).prog2 };
        if ((want[m.latch] ^ have[m.latch]) & m.mask) press (e, m.sw);
    }
    if (bool (e.board.ram()[0x80] & 0x80) != unison) press (e, swUnison);
    play (e, 0.05);
}
static double audioHz (Engine& e, double expect, double seconds = 0.75)
{
    const Buf y = play (e, seconds);
    Spectrum S (y.data(), y.size(), SR);
    return S.peakHz (expect, expect * 0.06);
}
static int newVoice (uint8_t before, uint8_t after) { for (int i = 0; i < 5; ++i) if (((after & ~before) >> i) & 1) return i; return -1; }

static void romsAndBoot()
{
    section ("ROM validation, boot and Auto-Tune");
    for (size_t i = 0; i < 4; ++i)
        check (roms.have[i], "%-12s CRC32 %08x, SHA-1 %s", kRomManifest[i].name, crc32 (roms.part[i].data(), 1024), sha1 (roms.part[i].data(), 1024).c_str());
    const auto nv = inspectNvram (roms.part[3]);
    check (nv.used == 40 && nv.trailerClear, "program memory: %d programs of 24 bytes in use, %d blank, unused tail clear", nv.used, nv.blank);

    auto e = std::make_unique<Engine>();
    e->prepare (SR); e->loadRoms (roms.firmware()); e->board.nvram() = roms.part[3];
    const auto t0 = std::chrono::steady_clock::now();
    const bool ok = e->powerOn (true);
    const double host = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    check (ok, "firmware boots, tunes and reaches its main loop after %.2f s of machine time (%.2f s here)", double (e->board.now()) / kCpuClock, host);
    check (! e->board.halted() && e->board.pc() < 0x0c00, "CPU runs from ROM (PC %04xh)", e->board.pc());

    auto r = std::make_unique<Engine>();
    r->prepare (SR); r->loadRoms (roms.firmware()); r->board.nvram() = roms.part[3];
    r->powerOn (false);
    play (*r, 0.3);
    const bool started = r->tuning();
    double tm = 0.3; while (r->tuning() && tm < 20) { play (*r, 0.1); tm += 0.1; }
    check (started && tm < 20, "the same in real time: Auto-Tune ends after %.1f s", tm);
    bool same = true;
    for (size_t i = 0x100; i < 0x1c8; ++i) { const size_t w = i & ~size_t (1); const int a = e->board.ram()[w] | e->board.ram()[w + 1] << 8, b = r->board.ram()[w] | r->board.ram()[w + 1] << 8; same &= std::abs (a - b) <= 24; }
    check (same, "both starts find the same tuning table, within 6 DAC steps");
}

static void tuning (uint32_t seed)
{
    char title[80]; std::snprintf (title, sizeof title, "Tuning, all ten oscillators on all 61 keys: unit %u", seed);
    section (title);
    auto e = boot (seed, 1);
    panel (*e, { { potMixOscA, 0.6 } }, 2 | 64, 0, 0);
    double worst = 0, sum = 0, sumsq = 0, perVoice[5][2] {}; int n = 0, seen[5] {};
    double slope = 0, sx = 0, sy = 0, sxx = 0;
    for (int k = 0; k < kKeys; ++k)
        for (int j = 0; j < 5; ++j)
        {
            // a different key each time takes the next voice; then bring it back to key k
            const uint8_t g0 = ctl (*e).gates;
            const int other = (k + 1 + j) % kKeys;
            e->keyOn (kLowestNote + other, 100); play (*e, 0.02); e->keyOff (kLowestNote + other); play (*e, 0.02);
            e->keyOn (kLowestNote + k, 100); play (*e, 0.03);
            int v = newVoice (g0 & 0, ctl (*e).gates & 0x1f);
            if (v < 0) { check (false, "key %d opened no voice", k); continue; }
            ++seen[v];
            for (int o = 0; o < 2; ++o)
            {
                const double c = cents (e->analog.oscFrequency (v, o), 110 * std::pow (2, (kLowestNote + k - 69) / 12.0));
                worst = std::max (worst, std::fabs (c)); sum += c; sumsq += c * c; ++n;
                perVoice[v][o] = std::max (perVoice[v][o], std::fabs (c));
                sx += k; sy += c; sxx += double (k) * k; slope += k * c;
            }
            e->keyOff (kLowestNote + k); play (*e, 0.01);
        }
    slope = (n * slope - sx * sy) / (n * sxx - sx * sx) * 12;
    check (seen[0] && seen[1] && seen[2] && seen[3] && seen[4], "every voice measured (%d %d %d %d %d times)", seen[0], seen[1], seen[2], seen[3], seen[4]);
    check (worst < 5, "worst %.2f cents, rms %.2f, mean %+.2f", worst, std::sqrt (sumsq / n), sum / n);
    check (std::fabs (slope) < 0.6, "1 V/octave: scale error %+.3f cents per octave", slope);
    for (int v = 0; v < 5; ++v) note ("voice %d: oscillator A within %.2f cents, B within %.2f", v + 1, perVoice[v][0], perVoice[v][1]);
}

static void concertPitch()
{
    section ("Concert pitch and every voice, measured in the audio");
    auto e = boot (1, 1);
    press (*e, swA440);
    const double tone = audioHz (*e, 440, 1.5);
    check (std::fabs (cents (tone, 440)) < 0.2, "A-440 reference tone: %.3f Hz (%+.2f cents)", tone, cents (tone, 440));
    press (*e, swA440); play (*e, 2); // C4189 settles
    check (rmsOf (play (*e, 0.3)) < 1e-3, "the tone switches off again");
    // FREQ two octaves up puts the A above middle C at 440 Hz.
    panel (*e, { { potMixOscA, 0.6 }, { potOscAFreq, 48 / 120.0 * 1.0 } }, 2 | 64, 0, 0);
    const int semis = int (std::lround (cents (e->analog.oscFrequency (0, 0), 110 * std::pow (2, (36 - 69) / 12.0)) / 100));
    note ("FREQUENCY A at 4.0 raises the oscillator by %d semitones or so", semis);
    for (int i = 0; i < 5; ++i)
    {
        const uint8_t g0 = ctl (*e).gates & 0x1f;
        e->keyOn (69, 100); play (*e, 0.05);
        const int v = newVoice (0, ctl (*e).gates & 0x1f); (void) g0;
        const double want = e->analog.oscFrequency (v, 0);
        const double f = audioHz (*e, want);
        const double oct = 440 * std::pow (2, std::round (std::log2 (f / 440) * 12) / 12);
        const double level = rmsOf (play (*e, 0.2));
        check (std::fabs (cents (f, oct)) < 5 && level > 0.005, "voice %d: %.2f Hz, %+.2f cents from the scale, level %.1f dBFS", v + 1, f, cents (f, oct), db (level));
        e->keyOff (69); play (*e, 0.05);
        e->keyOn (40, 100); play (*e, 0.03); e->keyOff (40); play (*e, 0.03);
        e->keyOn (69, 100); play (*e, 0.01); // the same key keeps its voice: give it away
        e->keyOff (69); play (*e, 0.02);
        for (int k = 0; k < 4; ++k) { e->keyOn (41 + k, 100); play (*e, 0.03); e->keyOff (41 + k); play (*e, 0.03); }
    }
}

static void masterTuneAndWheel()
{
    section ("MASTER TUNE, pitch wheel, TUNE button");
    auto e = boot (1, 0);
    panel (*e, { { potMixOscA, 0.6 } }, 2 | 64, 0, 0);
    e->keyOn (69, 100); play (*e, 0.1);
    const int v = newVoice (0, ctl (*e).gates & 0x1f);
    const auto f = [&] { play (*e, 0.3); return e->analog.oscFrequency (v, 0); };
    const double f0 = f();
    e->analog.setMasterTune (0); const double lo = cents (f(), f0);
    e->analog.setMasterTune (1); const double hi = cents (f(), f0);
    e->analog.setMasterTune (Analog::a440TunePosition());
    check (lo < -150 && hi > 150, "MASTER TUNE covers %+.0f to %+.0f cents", lo, hi);
    note ("the panel is at A = 440 Hz with MASTER TUNE at %.3f of its travel", Analog::a440TunePosition());
    e->analog.setPitchWheel (1); const double up = cents (f(), f0);
    e->analog.setPitchWheel (-1); const double dn = cents (f(), f0);
    e->analog.setPitchWheel (0.03); const double dead = cents (f(), f0);
    e->analog.setPitchWheel (0);
    check (std::fabs (up - 700) < 15 && std::fabs (dn + 700) < 15, "pitch wheel: %+.0f / %+.0f cents (owner's manual: a fifth)", up, dn);
    check (std::fabs (dead) < 2, "the wheel's dead band holds the centre (3 %% travel: %+.2f cents)", dead);
    e->keyOff (69);
    // Upset the tuning, then press TUNE.
    auto& o = e->analog.voices[2].osc[1];
    const double good = e->analog.oscFrequency (2, 1);
    o.configure (1030 * pF, 2.21 * M, 0); e->analog.voices[2].lastI[1] = 1e9; play (*e, 0.05);
    const double bad = cents (e->analog.oscFrequency (2, 1), good);
    press (*e, swTune);
    const bool began = e->tuning();
    double s = 0; while (e->tuning() && s < 20) { play (*e, 0.1); s += 0.1; }
    play (*e, 0.3);
    const double after = cents (e->analog.oscFrequency (2, 1), good);
    check (began && std::fabs (bad) > 30 && std::fabs (after) < 2, "TUNE button: an oscillator %+.0f cents off comes back to %+.2f (%.1f s)", bad, after, s);
}

static void voices()
{
    section ("Voice allocation");
    auto e = boot (1, 0);
    panel (*e, { { potMixOscA, 0.6 } }, 2 | 64, 0, 0);
    std::string order; int first[6];
    const int keys[6] = { 48, 52, 55, 60, 64, 67 };
    uint8_t g = 0;
    for (int i = 0; i < 5; ++i) { e->keyOn (keys[i], 100); play (*e, 0.05); first[i] = newVoice (g, ctl (*e).gates & 0x1f); g = ctl (*e).gates & 0x1f; order += char ('1' + first[i]); order += ' '; }
    check (g == 0x1f, "five held keys sound five voices, in the order %s", order.c_str());
    const double f0 = e->analog.oscFrequency (first[0], 0);
    e->keyOn (keys[5], 100); play (*e, 0.05);
    const double f1 = e->analog.oscFrequency (first[0], 0);
    check (std::fabs (cents (f1, f0) - 1900) < 5 && (ctl (*e).gates & 0x1f) == 0x1f, "a sixth key takes the oldest voice (voice %d: %+.0f cents)", first[0] + 1, cents (f1, f0));
    e->allKeysUp(); play (*e, 0.1);
    check ((ctl (*e).gates & 0x1f) == 0, "all keys up closes every gate");
    e->keyOn (50, 100); play (*e, 0.05); const int a = newVoice (0, ctl (*e).gates & 0x1f); e->keyOff (50); play (*e, 0.05);
    e->keyOn (50, 100); play (*e, 0.05); const int b = newVoice (0, ctl (*e).gates & 0x1f); e->keyOff (50); play (*e, 0.05);
    e->keyOn (51, 100); play (*e, 0.05); const int c = newVoice (0, ctl (*e).gates & 0x1f); e->keyOff (51); play (*e, 0.05);
    check (a == b && c == (a + 1) % 5, "a repeated key returns to its voice (%d, %d), another key moves on (%d)", a + 1, b + 1, c + 1);

    bool all = true;
    for (int k = 0; k < kKeys; ++k) { e->keyOn (36 + k, 100); play (*e, 0.04); all &= (ctl (*e).gates & 0x1f) != 0; e->keyOff (36 + k); play (*e, 0.04); all &= (ctl (*e).gates & 0x1f) == 0; }
    check (all, "the scanner sees each of the 61 keys go down and up");
    int worst = 0;
    for (int i = 0; i < 40; ++i)
    {
        play (*e, 0.0101 + i * 0.00037, 16);
        e->keyOn (60, 100); int n = 0; while (! (ctl (*e).gates & 0x1f) && n < 4800) { float x; e->process (&x, 1); ++n; }
        worst = std::max (worst, n); e->keyOff (60); play (*e, 0.03);
    }
    check (worst / SR < 0.03, "slowest of 40 key presses reaches its gate in %.1f ms", worst / SR * 1000);

    press (*e, swUnison); play (*e, 0.1);
    e->keyOn (60, 100); play (*e, 0.1);
    const uint8_t gu = ctl (*e).gates & 0x1f; const double f = e->analog.oscFrequency (0, 0); bool same = true;
    for (int i = 1; i < 5; ++i) same &= std::fabs (cents (e->analog.oscFrequency (i, 0), f)) < 3;
    check (gu == 0x1f && same, "UNISON: one key plays all five voices on one pitch");
    e->keyOn (48, 100); play (*e, 0.1);
    check (std::fabs (cents (e->analog.oscFrequency (0, 0), f) + 1200) < 5, "and the lowest key has priority");
    e->keyOff (48); play (*e, 0.1);
    check (std::fabs (cents (e->analog.oscFrequency (0, 0), f)) < 5, "and returns to the held key");
    e->board.setPot (potGlide, 0.7); play (*e, 0.2);
    e->keyOn (48, 100); play (*e, 0.05); const double mid = cents (e->analog.oscFrequency (0, 0), f);
    play (*e, 3); const double end = cents (e->analog.oscFrequency (0, 0), f);
    check (mid < -2 && mid > -1100 && std::fabs (end + 1200) < 5, "GLIDE 7 in unison: %+.0f cents after 50 ms, %+.0f at the end", mid, end);
}

static void programs()
{
    section ("Program recall");
    auto e = boot (1, 0);
    const auto nv = roms.part[3];
    int good = 0, disp = 0, sound = 0;
    static const int seg[9] = { 0, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7c, 0x07, 0x7f };
    std::string silent;
    for (int p = 0; p < 40; ++p)
    {
        e->selectProgram (p); play (*e, 0.9);
        const uint8_t* b = &nv[size_t (p) * 24];
        bool ok = e->currentProgram() == p;
        // Programs are stored in the order of the sample-and-holds, 12 steps to the volt. The
        // firmware turns the six times of each envelope pair into rates: 122 minus the knob.
        for (int i = 0; i < 21; ++i)
        {
            const int v = b[i] & 0x7f;
            const bool time = i < 8 && i != cvFiltSustain && i != cvAmpSustain;
            const bool shortRelease = (i == cvFiltRelease || i == cvAmpRelease) && ! (e->board.ram()[0x81] & 0x80); // RELEASE off
            if (std::fabs (ctl (*e).cv[size_t (i)] - (shortRelease ? 100 : time ? 122 - v : v) / 12.0) > 0.01) ok = false;
        }
        good += ok;
        float d[8][7]; e->board.readLeds (d); play (*e, 0.05); e->board.readLeds (d);
        int s1 = 0, s2 = 0; for (int s = 0; s < 7; ++s) { s1 |= (d[s][5] > 0.01f) << s; s2 |= (d[s][6] > 0.01f) << s; }
        disp += s1 == seg[p / 8 + 1] && s2 == seg[p % 8 + 1];
        e->keyOn (48, 100); e->keyOn (60, 100);
        const double l = rmsOf (play (*e, 1.0)); e->allKeysUp(); play (*e, 0.2);
        if (l > 1e-3) ++sound; else { silent += std::to_string (p / 8 + 1) + "-" + std::to_string (p % 8 + 1) + " "; }
    }
    check (good == 40, "%d of 40 programs put all 21 stored control voltages on the analog boards", good);
    check (disp == 40, "%d of 40 show their number on the display", disp);
    check (sound == 40, "%d of 40 sound %s", sound, silent.c_str());

    section ("Recording programs");
    panel (*e, { { potMixOscA, 0.5 }, { potFiltCutoff, 0.25 }, { potFiltResonance, 0.75 } }, 2 | 64, 4, 0);
    const auto before = e->board.nvram();
    press (*e, swRecord); press (*e, swPs1 + 2); play (*e, 0.2);
    int changed = 0; for (size_t i = 0; i < 1024; ++i) changed += before[i] != e->board.nvram()[i];
    const int cur = e->currentProgram();
    const double cut = (e->board.nvram()[size_t (cur) * 24 + size_t (cvFiltCutoff)] & 0x7f) / 120.0;
    check (changed > 3 && changed <= 24 && std::fabs (cut - 0.25) < 0.01, "RECORD then 3 stores the panel in program %d-%d (%d bytes, cutoff %.2f)", cur / 8 + 1, cur % 8 + 1, changed, cut);
    e->selectProgram (0); play (*e, 0.6); e->selectProgram (cur); play (*e, 0.9);
    check (std::fabs (ctl (*e).cv[cvFiltCutoff] - 2.5) < 0.1 && std::fabs (ctl (*e).cv[cvFiltResonance] - 7.5) < 0.1, "and it comes back: cutoff %.2f V, resonance %.2f V", ctl (*e).cv[cvFiltCutoff], ctl (*e).cv[cvFiltResonance]);
    const auto kept = e->board.nvram();
    e->board.setRecordEnable (false); e->board.setPot (potFiltCutoff, 0.9); play (*e, 0.2);
    press (*e, swRecord); press (*e, swPs1 + 5); play (*e, 0.2);
    check (kept == e->board.nvram(), "with the rear RECORD switch at DISABLE nothing is written");
}

static void state()
{
    section ("State");
    auto e = boot (3, 1);
    e->selectProgram (12); play (*e, 0.9);
    const auto s = e->save();
    auto r = std::make_unique<Engine>();
    r->setUnit (3, 1); r->prepare (SR); r->analog.setDriftAmount (0); r->loadRoms (roms.firmware());
    r->restore (s); play (*r, 0.5); play (*e, 0.5);
    bool cv = true; for (size_t i = 0; i < cvCount; ++i) cv &= std::fabs (ctl (*e).cv[i] - ctl (*r).cv[i]) < 1e-9;
    bool tab = true; for (size_t i = 0x100; i < 0x1c8; ++i) tab &= e->board.ram()[i] == r->board.ram()[i];
    check (cv && r->currentProgram() == 12 && ctl (*e).prog0 == ctl (*r).prog0 && ! r->tuning(), "a restored instrument holds the same program and control voltages, without tuning again");
    check (tab && e->board.nvram() == r->board.nvram(), "tuning table and program memory are identical");
    e->keyOn (57, 100); r->keyOn (57, 100); play (*e, 0.1); play (*r, 0.1);
    const int a = newVoice (0, ctl (*e).gates & 0x1f), b = newVoice (0, ctl (*r).gates & 0x1f);
    check (a == b && std::fabs (cents (e->analog.oscFrequency (a, 0), r->analog.oscFrequency (b, 0))) < 0.01, "and plays the same note at the same pitch");

    section ("Block size and repeatability");
    Buf o[3]; const int sizes[3] = { 1, 64, 1023 };
    for (int i = 0; i < 3; ++i)
    {
        auto x = boot (2, 1, 1); x->analog.setNoiseSeed (5); x->keyOn (50, 100); o[i] = play (*x, 0.25, sizes[i]); x->keyOn (57, 90); const Buf more = play (*x, 0.25, sizes[i]); o[i].insert (o[i].end(), more.begin(), more.end());
    }
    check (o[0] == o[1] && o[1] == o[2], "blocks of 1, 64 and 1023 samples give the same output to the bit");
}

static void modulation()
{
    section ("LFO, Wheel-Mod and Poly-Mod");
    auto e = boot (1, 0);
    std::string line; double f0 = 0, f1 = 0;
    panel (*e, { { potMixOscA, 0.6 } }, 2 | 64, 16, 1);
    for (double k : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        e->board.setPot (potLfoFreq, k); play (*e, 0.15);
        const double f = e->analog.lfoFrequency(); if (k == 0) f0 = f; f1 = f;
        char b[40]; std::snprintf (b, sizeof b, "%.2f ", f); line += b;
    }
    check (f0 < 0.1 && f1 > 15, "LFO at 0, 2.5, 5, 7.5, 10: %sHz", line.c_str());

    const auto swing = [&] (std::function<double()> f, double seconds = 0.6) { double lo = 1e18, hi = -1e18; for (int i = 0; i < int (seconds * SR / 8); ++i) { float x[8]; e->process (x, 8); const double v = f(); lo = std::min (lo, v); hi = std::max (hi, v); } return std::pair { lo, hi }; };
    e->board.setPot (potLfoFreq, 0.75); e->keyOn (69, 100); play (*e, 0.2);
    const int v = newVoice (0, ctl (*e).gates & 0x1f);
    const auto oscA = [&] { return e->analog.oscFrequency (v, 0); };
    const auto oscB = [&] { return e->analog.oscFrequency (v, 1); };
    auto [l0, h0] = swing (oscA);
    e->analog.setModWheel (1); play (*e, 0.1);
    auto [l1, h1] = swing (oscA); auto [l2, h2] = swing (oscB);
    check (cents (h0, l0) < 0.5 && cents (h1, l1) > 50 && cents (h2, l2) < 0.5, "wheel down: %.1f cents; wheel up, FREQ A: %.0f cents p-p; oscillator B untouched", cents (h0, l0), cents (h1, l1));
    e->analog.setModWheel (0.1); play (*e, 0.1);
    auto [l3, h3] = swing (oscA);
    note ("wheel at a tenth: %.0f cents p-p", cents (h3, l3));
    e->analog.setModWheel (0);

    const auto routed = [&] (int p1, double envAmt, double oscBAmt, double& pitch, double& cutoff)
    {
        panel (*e, { { potMixOscA, 0.6 }, { potPmodFiltEnv, envAmt }, { potPmodOscB, oscBAmt }, { potFiltCutoff, 0.5 } }, 2 | 8 | 64, p1, 0);
        play (*e, 0.3);
        auto [a, b] = swing (oscA, 0.2); pitch = cents (b, a);
        auto [c, d] = swing ([&] { return -e->analog.voice (v).pin12; }, 0.2); cutoff = (d - c) / 0.0178;
    };
    double p, c;
    routed (0, 0.5, 0.5, p, c); check (p < 1 && c < 0.05, "no destination: pitch %.1f cents, cutoff %.2f octaves", p, c);
    routed (1, 0, 0.5, p, c);   check (p > 100 && c < 0.05, "OSC B to FREQ A: pitch moves %.0f cents, cutoff %.2f octaves", p, c);
    routed (4, 0, 0.5, p, c);   check (p < 1 && c > 0.3, "OSC B to FILTER: pitch %.1f cents, cutoff moves %.1f octaves", p, c);
    panel (*e, { { potMixOscA, 0.6 }, { potPmodFiltEnv, 0.5 } }, 2 | 64, 1, 0); play (*e, 0.3);
    const double high = oscA(); e->board.setPot (potPmodFiltEnv, 0); play (*e, 0.3);
    check (cents (high, oscA()) > 200, "FILT ENV at 5 to FREQ A: a sustaining envelope raises it %.0f cents", cents (high, oscA()));
    panel (*e, { { potMixOscA, 0.6 } }, 2 | 64, 0, 32);
    const double ratio = e->analog.oscFrequency (v, 0) / e->analog.oscFrequency (v, 1);
    check (ratio > 50, "OSC B LO FREQ: %.2f Hz beside oscillator A's %.1f Hz", e->analog.oscFrequency (v, 1), oscA());
}

static void envelopes()
{
    section ("Envelope knobs through the firmware");
    auto e = boot (1, 0);
    std::string line; double prev = 0; bool rising = true;
    for (double k : { 0.0, 0.25, 0.5, 0.75 })
    {
        panel (*e, { { potMixOscA, 0.6 }, { potAmpAttack, k } }, 2 | 64, 0, 0);
        e->keyOn (60, 100); int n = 0; int v = -1;
        while (n < SR * 12) { float x; e->process (&x, 1); ++n; if (v < 0) { v = newVoice (0, ctl (*e).gates & 0x1f); if (v >= 0) n = 0; } else if (e->analog.voice (v).ampEnv >= 4.95) break; }
        e->keyOff (60); play (*e, 0.3);
        const double ms = n / SR * 1000; rising &= ms > prev; prev = ms;
        char b[40]; std::snprintf (b, sizeof b, "%.4g ", ms); line += b;
    }
    check (rising, "ATTACK at 0, 2.5, 5, 7.5: %sms", line.c_str());
    const auto fall = [&] { e->keyOn (60, 100); play (*e, 0.2); const int v = newVoice (0, ctl (*e).gates & 0x1f); e->keyOff (60); play (*e, 0.25); return e->analog.voice (v).ampEnv; };
    panel (*e, { { potMixOscA, 0.6 }, { potAmpRelease, 0.6 } }, 2 | 64, 0, 0);
    const double a = fall(); press (*e, swRelease); const double b = fall();
    check ((a > 1) != (b > 1), "RELEASE switch: %.2f V left after 250 ms one way, %.2f V the other", a, b);
    if (b > 1) press (*e, swRelease); // off
    e->board.setReleaseFootswitch (true); play (*e, 0.1); const double d = fall(); e->board.setReleaseFootswitch (false); play (*e, 0.1); const double g = fall();
    check (std::fabs (d - g) > 1, "release footswitch: %.2f V pressed, %.2f V released", d, g);
}

// The normal indications of the Rev 3.0 service manual (TM1000D.2, section 4), run on the emulated
// instrument with its nominal parts and with one unit's tolerances.
static void serviceManual()
{
    section ("Service manual, section 4: normal indications");
    const auto voiceOf = [] (Engine& e) { const int v = newVoice (0, ctl (e).gates & 0x1f); return v < 0 ? 0 : v; };
    const auto wait = [] (Engine& e, double limit, auto done) { int n = 0; while (n < SR * limit && ! done()) { float x[8]; e.process (x, 8); n += 8; } return n / SR; };
    {
        auto e = boot (1, 0);
        // 4-20: FILT CV 2.000 V, resonance up, mixer down: A3 oscillates at 440 Hz, A4 at 880 Hz
        panel (*e, { { potFiltResonance, 1 }, { potFiltCutoff, 0.2 } }, 0, 64, 0, true);
        double knob = 0.2, err = 9;
        for (double x = 0.15; x < 0.25; x += 0.0025) { e->board.setPot (potFiltCutoff, x); play (*e, 0.06); const double d = std::fabs (ctl (*e).cv[cvFiltCutoff] - 2); if (d < err) { err = d; knob = x; } }
        e->board.setPot (potFiltCutoff, knob);
        double hz[2];
        for (int i : { 0, 1 }) { e->keyOn (81 + 12 * i, 100); play (*e, 1); hz[i] = audioHz (*e, 440 << i); e->keyOff (81 + 12 * i); play (*e, 0.3); }
        check (std::fabs (1200 * std::log2 (hz[0] / 440)) < 10 && std::fabs (1200 * std::log2 (hz[1] / 880)) < 10, "4-20 FILTER TUNING: FILT CV %.4f V, A3 %.1f Hz, A4 %.1f Hz (440, 880)", ctl (*e).cv[cvFiltCutoff], hz[0], hz[1]);

        // 4-4: both oscillators at FREQ 4 are two octaves up from 0; the wheel moves at least a fifth; glide
        const auto f0 = [&] (int o) { return e->analog.voice (0).freq[o]; };
        panel (*e, { { potMixOscA, 0.6 } }, 2 | 64, 0, 0, true); e->keyOn (60, 100); play (*e, 0.3); const double a0 = f0 (0), b0 = f0 (1);
        e->board.setPot (potOscAFreq, 0.4); e->board.setPot (potOscBFreq, 0.4); play (*e, 0.3);
        check (std::fabs (std::log2 (f0 (0) / a0) - 2) < 0.01 && std::fabs (std::log2 (f0 (1) / b0) - 2) < 0.01, "4-4.2 OSC FREQ 4: A %.3f, B %.3f octaves above 0 (two)", std::log2 (f0 (0) / a0), std::log2 (f0 (1) / b0));
        const double mid = f0 (0); e->analog.setPitchWheel (1); play (*e, 0.1); const double up = f0 (0); e->analog.setPitchWheel (-1); play (*e, 0.1); const double dn = f0 (0); e->analog.setPitchWheel (0);
        check (up / mid > 1.495 && mid / dn > 1.495, "4-4.7 PITCH wheel: +%.2f / -%.2f semitones (at least a fifth)", 12 * std::log2 (up / mid), 12 * std::log2 (mid / dn));
        e->keyOff (60); play (*e, 0.1);
        e->board.setPot (potGlide, 1); play (*e, 0.1); e->keyOn (96, 100);
        const double top = mid * 8, low = mid / 4;
        play (*e, 0.2); wait (*e, 60, [&] { return f0 (0) > top * 0.99; });
        e->keyOn (36, 100); const double slew = wait (*e, 60, [&] { return f0 (0) < low * 1.01; });
        check (slew >= 5 && slew < 60, "4-4.12 GLIDE 10: %.1f s for five octaves (at least 5 s)", slew);
        e->keyOff (96); e->keyOff (36);

        // 4-5, 4-6: envelope times
        const auto env = [&] (int knobId, double x) { panel (*e, { { potMixOscA, 0.6 }, { knobId, x }, { potAmpSustain, knobId == potAmpDecay ? 0.0 : 1.0 } }, 2 | 64, 0, 0); if (! (e->board.ram()[0x81] & 0x80)) press (*e, swRelease); play (*e, 0.5); e->keyOn (60, 100); wait (*e, 1, [&] { return (ctl (*e).gates & 0x1f) != 0; }); return &e->analog.voice (voiceOf (*e)).ampEnv; };
        const double* v = env (potAmpAttack, 0.6); const double atk = wait (*e, 20, [&] { return *v >= 4.95; }); e->keyOff (60); play (*e, 0.3);
        v = env (potAmpDecay, 0.6); wait (*e, 1, [&] { return *v >= 4.9; }); const double dec = wait (*e, 20, [&] { return *v < 0.25; }); e->keyOff (60); play (*e, 0.3);
        v = env (potAmpRelease, 0.6); play (*e, 0.3); e->keyOff (60); const double rel = wait (*e, 20, [&] { return *v < 0.25; });
        check (atk > 0.5 && atk < 2 && dec > 0.5 && dec < 2 && rel > 0.5 && rel < 2, "4-5/4-6 knobs at 6: attack %.2f s, decay %.2f s, release %.2f s (to 5 %%; about 1 s)", atk, dec, rel);
        v = env (potAmpRelease, 1); play (*e, 0.3); e->keyOff (60); play (*e, 20, 512);
        check (*v > 0.005, "4-6.9 RELEASE 10: %.2f V of 5 V left after 20 s (more than 20 s)", *v);
        press (*e, swRelease);

        // 4-2: OSC B in LO FREQ
        panel (*e, {}, 64, 0, 32, true); e->keyOn (60, 100); play (*e, 0.3); const double lo = f0 (1); e->keyOff (60); play (*e, 0.1);
        panel (*e, { { potOscBFreq, 1 } }, 0, 0, 32, true); play (*e, 0.3); const double fixedHi = f0 (1); e->board.setPot (potOscBFreq, 0); play (*e, 0.3);
        check (f0 (1) < 0.2 && fixedHi > 30 && fixedHi < 80, "4-2 OSC B LO FREQ, KBD off: %.2f - %.1f Hz (.1 - 40 Hz)", f0 (1), fixedHi); (void) lo;
    }
    // 4-5.8: where each filter starts to oscillate
    for (uint32_t u : { 1u, 2u, 3u })
    {
        auto e = boot (u);
        panel (*e, { { potFiltResonance, 1 }, { potFiltCutoff, 0.6 } }, 0, 0, 0);
        for (int n : { 48, 52, 55, 60, 64 }) e->keyOn (n, 100);
        play (*e, 0.3);
        double on[5] { 10, 10, 10, 10, 10 };
        for (double x = 1; x > 0.55; x -= 0.02)
        {
            e->board.setPot (potFiltResonance, x); play (*e, 0.5);
            double pk[5] {};
            for (int i = 0; i < 960; ++i) { float y; e->process (&y, 1); for (int k = 0; k < 5; ++k) pk[k] = std::max (pk[k], std::fabs (e->analog.voice (k).vcf.out)); }
            for (int k = 0; k < 5; ++k) if (pk[k] > 0.05) on[k] = x * 10;
        }
        const double mn = *std::min_element (on, on + 5), mx = *std::max_element (on, on + 5);
        check (mn >= 6.9 && mx <= 9.5 && mx - mn <= 1.5, "4-5.8 unit %u: filters oscillate from RESONANCE %.1f %.1f %.1f %.1f %.1f (7 to 9-1/2, within 1-1/2)", u, on[0], on[1], on[2], on[3], on[4]);
    }
}

static void cassette()
{
    section ("Cassette interface");
    auto e = boot (1, 0);
    const auto original = e->board.nvram();
    std::vector<float> tape (size_t (SR * 60));
    e->startCassetteRecord (tape.data(), tape.size());
    e->board.setSwitch (swRecord, true); play (*e, 0.05); press (*e, swToCass); e->board.setSwitch (swRecord, false); // RECORD held, as the manual says
    // The dump ends when the firmware goes back to its main loop: watch the line go quiet.
    double s = 0; size_t lastEdge = 0;
    while (s < 58) { play (*e, 0.25); s += 0.25; const size_t n = e->cassetteRecorded(); for (size_t i = n - size_t (SR / 4) + 1; i < n; ++i) if (tape[i] != tape[i - 1]) lastEdge = i; if (lastEdge && n - lastEdge > size_t (SR)) break; }
    e->startCassetteRecord (nullptr, 0);
    const size_t len = std::min (tape.size(), lastEdge + size_t (SR / 2));
    check (lastEdge > size_t (SR), "TO CASSETTE writes %.1f s of data", double (lastEdge) / SR);
    // The firmware stays in its tape routine. FROM CASSETTE now verifies the tape against memory and
    // restarts the instrument if they match; after that it loads.
    const auto fromTape = [&] (bool byRecord)
    {
        if (byRecord) { e->board.setSwitch (swRecord, true); play (*e, 0.05); }
        press (*e, swFromCass); e->board.setSwitch (swRecord, false);
        e->playCassette (tape.data(), len, SR);
        bool restarted = false; double w = 0;
        while (w < double (len) / SR + 1 && ! restarted) { play (*e, 0.1); w += 0.1; restarted = e->tuning(); }
        while (e->tuning() || e->cassettePlaying()) play (*e, 0.1);
        play (*e, 0.5);
        return restarted;
    };
    check (fromTape (true), "FROM CASSETTE right after that verifies the tape, and the instrument restarts");
    for (size_t i = 0; i < 960; ++i) e->board.nvram()[i] = 0x15;
    const bool done = fromTape (true);
    int diff = 0; for (size_t i = 0; i < 960; ++i) diff += original[i] != e->board.nvram()[i];
    check (done && diff == 0, "FROM CASSETTE loads all 40 programs back (%d of 960 bytes differ)", diff);
}

static void soundQuality()
{
    section ("Audio output");
    auto e = boot (1, 1, 1);
    panel (*e, { { potMixOscA, 0.6 } }, 2 | 64, 0, 0);
    const double quiet = rmsOf (play (*e, 1));
    check (db (quiet) < -70, "idle noise floor %.1f dBFS rms (0 dBFS is %.0f V)", db (quiet), kVoltsFullScale);
    for (int n : { 36, 43, 48, 52, 55 }) e->keyOn (n, 100);
    play (*e, 0.3); const Buf y = play (*e, 1.0); double pk = 0; for (double x : y) pk = std::max (pk, std::fabs (x));
    check (pk < 1, "five voices, volume full, one oscillator: peak %.1f dBFS", db (pk));
    e->allKeysUp(); play (*e, 0.3);
    panel (*e, { { potMixOscA, 0.6 }, { potOscAFreq, 1.0 } }, 2 | 64, 0, 0);
    e->keyOn (96, 100); play (*e, 0.3); const Buf z = play (*e, 1.0);
    const int v = newVoice (0, ctl (*e).gates & 0x1f);
    Spectrum S (z.data(), z.size(), SR);
    const double f = S.peakHz (e->analog.oscFrequency (v, 0), 60), al = db (S.worstOff (f, 30, 20000, 30) / S.at (f));
    check (al < -70, "highest key, FREQ A at 10 (%.0f Hz saw): strongest non-harmonic component %.0f dB", f, al);
    e->allKeysUp();
    panel (*e, { { potFiltResonance, 1 }, { potFiltCutoff, 0.5 } }, 0, 64, 0);
    e->keyOn (60, 100); play (*e, 0.8);
    const int w = newVoice (0, ctl (*e).gates & 0x1f); const double pole = e->analog.voice (w).vcf.poleHz (e->analog.voice (w).pin12);
    const double r = audioHz (*e, pole);
    check (std::fabs (cents (r, pole)) < 80, "self-oscillation through the whole instrument: poles at %.1f Hz, tone at %.1f Hz", pole, r);
    std::string line; double worst = 0, prev = 0;
    for (int n : { 48, 60, 72, 84 })
    {
        e->allKeysUp(); play (*e, 0.05); e->keyOn (n, 100); play (*e, 0.8);
        const int x = newVoice (0, ctl (*e).gates & 0x1f); const double pf = e->analog.voice (x).vcf.poleHz (e->analog.voice (x).pin12), g = audioHz (*e, pf);
        if (prev > 0) worst = std::max (worst, std::fabs (cents (g, prev) - 1200));
        prev = g;
        char b[40]; std::snprintf (b, sizeof b, "%.1f ", g); line += b;
    }
    check (worst < 60, "filter keyboard tracking over three octaves: %sHz, worst octave off by %.0f cents", line.c_str(), worst);
}

static void rates()
{
    section ("Host sample rates");
    std::string ref;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        SR = sr;
        auto e = boot (1, 0);
        panel (*e, { { potMixOscA, 0.6 } }, 2 | 64, 0, 0);
        e->keyOn (69, 100); play (*e, 0.2);
        const double f = audioHz (*e, 110, 1.5), l = db (rmsOf (play (*e, 0.5)));
        check (std::fabs (cents (f, 110)) < 3 && l > -40, "%6.0f Hz: key A4 at %.3f Hz (%+.2f cents), %.2f dBFS", sr, f, cents (f, 110), l);
    }
    SR = 48000;
}

static void load()
{
    section ("Processor load and several instruments");
    auto e = boot (1, 1, 1);
    double worst = 0;
    for (int p : { 0, 24, 39 })
    {
        e->selectProgram (p); play (*e, 0.9); for (int n : { 48, 52, 55, 60, 64 }) e->keyOn (n, 100); play (*e, 0.1);
        const auto t0 = std::chrono::steady_clock::now(); play (*e, 2.0);
        const double x = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 2.0; worst = std::max (worst, x); e->allKeysUp();
        note ("program %d-%d, five voices: %.1f %% of one core at 48 kHz", p / 8 + 1, p % 8 + 1, x * 100);
    }
    check (worst < 0.7, "runs in real time with headroom");
    auto a = boot (1, 1), b = boot (2, 1), solo = boot (1, 1);
    a->keyOn (60, 100); solo->keyOn (60, 100); b->keyOn (43, 100);
    Buf x, y;
    for (int i = 0; i < 50; ++i) { const Buf p = play (*a, 0.01); play (*b, 0.01); x.insert (x.end(), p.begin(), p.end()); }
    for (int i = 0; i < 50; ++i) { const Buf p = play (*solo, 0.01); y.insert (y.end(), p.begin(), p.end()); }
    check (x == y, "two instruments side by side don't affect each other");
}

// Every oscillator of every voice at the A above middle C, heard alone in the audio.
static void allAt440()
{
    section ("A = 440 Hz: five voices, both oscillators, three units, measured in the audio");
    for (uint32_t unit : { 1u, 2u, 77u })
    {
        auto e = boot (unit, 1);
        double worst = 0; int good = 0; std::string line;
        for (int o = 0; o < 2; ++o)
        {
            panel (*e, { { o ? potMixOscB : potMixOscA, 0.6 }, { potOscAFreq, 0.4 }, { potOscBFreq, 0.4 } }, 2 | 8 | 64, 0, 0);
            for (int i = 0, seen = 0; i < 40 && seen != 31; ++i)
            {
                e->allKeysUp(); play (*e, 0.03);
                e->keyOn (40 + i % 7, 100); play (*e, 0.03); e->keyOff (40 + i % 7); play (*e, 0.03); // the next voice's turn
                e->keyOn (69, 100); play (*e, 0.05);
                const int v = newVoice (0, ctl (*e).gates & 0x1f);
                if (v < 0 || (seen >> v) & 1) continue;
                seen |= 1 << v;
                const double f = audioHz (*e, 440), c = cents (f, 440);
                worst = std::max (worst, std::fabs (c)); good += std::fabs (c) < 5;
                char b[40]; std::snprintf (b, sizeof b, " %d%c %.2f", v + 1, 'A' + o, f); line += b;
            }
        }
        note ("unit %u, voice, oscillator, Hz:%s", unit, line.c_str());
        check (good == 10, "unit %u: %d of 10 within 5 cents, worst %.2f", unit, good, worst);
    }
}

// Nothing may pass 0 dBFS, and the amplifier's own limit may only show where the hardware's would.
static void outputStage()
{
    section ("Output level");
    const int chord[] = { 36, 43, 48, 52, 55 };
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        double top = 0, atTop = 0, total = 0; int clipped = 0;
        for (int k = 0; k < 6; ++k) // the loudest settings there are
        {
            auto e = std::make_unique<Engine>();
            e->setUnit (1, 1); e->prepare (rate); e->loadRoms (roms.firmware()); e->board.nvram() = roms.part[3]; e->powerOn (true);
            e->analog.setVolume (1);
            panel (*e, { { potMixOscA, 1 }, { potMixOscB, 1 }, { potMixNoise, k & 1 }, { potFiltResonance, 0.4 * (k / 2) }, { potFiltCutoff, k > 3 ? 0.5 : 1 }, { potFiltEnvAmt, k > 3 ? 1 : 0 } }, 1 | 2 | 8 | 16 | 32 | 64, 0, 0, k == 5);
            for (int n : chord) e->keyOn (n, 100);
            const Buf y = play (*e, 1.5 * rate / SR);
            double pk = 0; for (double x : y) { pk = std::max (pk, std::fabs (x)); atTop += std::fabs (x) >= 1; ++total; }
            top = std::max (top, pk); clipped += pk * kVoltsFullScale > 12.5;
        }
        check (top < 1 && atTop == 0, "%6.0f Hz, VOLUME 10, all sources full: highest peak %.2f dBFS; the amplifier limits in %d of 6 settings, %.0f of %.0f samples at full scale", rate, db (top), clipped, atTop, total);
    }
    double top = 0; int limit = 0, which = 0;
    auto e = boot (1, 1); e->analog.setVolume (0.8);
    for (int p = 0; p < 40; ++p)
    {
        e->selectProgram (p); play (*e, 0.5); for (int n : chord) e->keyOn (n, 100);
        const Buf y = play (*e, 1.5); double pk = 0; for (double x : y) pk = std::max (pk, std::fabs (x));
        if (pk > top) { top = pk; which = p; } limit += pk * kVoltsFullScale > 12.5;
        e->allKeysUp(); play (*e, 0.2);
    }
    check (limit == 0, "VOLUME 8, five keys on each of the 40 programs: loudest %d-%d at %.1f dBFS (%.1f V), below the amplifier's limit in all", which / 8 + 1, which % 8 + 1, db (top), top * kVoltsFullScale);

    // Inside: a voice's VCA and the Poly-Mod buffer end at their own supply, and not before.
    e = boot (1, 1); double node = 0, pm = 0;
    panel (*e, { { potMixOscA, 1 }, { potMixOscB, 1 }, { potFiltCutoff, 1 }, { potPmodFiltEnv, 1 }, { potPmodOscB, 1 } }, 1 | 2 | 8 | 16 | 32 | 64, 0, 0, false);
    for (int n : chord) e->keyOn (n, 100);
    for (int i = 0; i < 48000; ++i)
    {
        float y; e->process (&y, 1);
        for (int k = 0; k < 5; ++k) { node = std::max (node, std::fabs (e->analog.voice (k).vca)); pm = std::max (pm, std::fabs (e->analog.voice (k).pmod)); }
    }
    check (pm <= kLm348 && pm > 9 && node * 15.23e3 < 20, "everything at 10: Poly-Mod buffer up to %.2f V (LM348: 13), a voice's VCA up to %.2f mA", pm, node * 1e3);
}

// The filters drift with the board's temperature, the oscillators hardly do.
static void filterDrift()
{
    section ("Temperature");
    auto e = boot (1, 1, 1);
    panel (*e, { { potFiltResonance, 1 }, { potFiltCutoff, 0.5 } }, 64, 0, 0);
    e->keyOn (69, 100); play (*e, 0.5);
    const auto pole = [&] (double t) { auto& v = e->analog.voices[0]; return v.vcf.poleHz (v.pin12 * 298.15 / (298.15 + t)); };
    const double c = cents (pole (1), pole (0));
    check (c > 0 && c < 30, "one kelvin moves a filter at %.0f Hz by %.1f cents (an oscillator: 0.4)", pole (0), c);
}

// ------------------------------------------------------------------------------ the preset library

static Board::Program slotOf (const std::array<uint8_t, 0x400>& m, int p) { Board::Program x; std::copy_n (m.begin() + p * 24, 24, x.begin()); return x; }

// plugin/Patch.h against the instrument: the panel is set by hand, RECORD stores it, and the bytes must agree.
static void presetFormat()
{
    section ("The program format: panel, RECORD, memory");
    auto e = boot (1, 0);
    int same = 0, tried = 0; std::string bad;
    for (int n = 0; n < 12; ++n)
    {
        Board::Program want; std::copy_n (kVintagePresets[n * 9].data, 24, want.begin());
        const auto p = Patch::from (want);
        for (int i = 0; i < Patch::kKnobs; ++i) e->board.setPot (kPatchPots[i], p.get (i));
        if (e->board.ram()[0x84] & 0x80) press (*e, swPreset);
        play (*e, 0.15);
        const auto record = [&] { press (*e, swRecord); press (*e, swPs8); play (*e, 0.1); return slotOf (e->board.nvram(), e->currentProgram()); };
        for (int round = 0; round < 2; ++round)
        {
            const auto now = Patch::from (record());
            if (e->board.ram()[0x84] & 0x80) press (*e, swPreset);
            play (*e, 0.1);
            for (int i = 0; i < Patch::kSwitches; ++i) if (now.on[i] != p.on[i]) press (*e, kPatchSwitches[i]);
        }
        const auto got = record();
        ++tried; same += got == want;
        if (got != want) for (size_t i = 0; i < 24; ++i) if (got[i] != want[i]) bad += std::string (kVintagePresets[n * 9].name) + " byte " + std::to_string (i) + "; ";
    }
    check (same == tried, "%d of %d presets set on the panel by hand are recorded by the firmware as the same 24 bytes %s", same, tried, bad.c_str());
}

// Every preset on keys over the whole range, right after it is chosen: does C sound a C?
static void presetPitch (int part, int parts)
{
    section ("Concert pitch of every preset");
    const auto original = roms.part[3];
    auto tuned = original;
    std::vector<double> slotCv (40);
    for (int p = 0; p < 40; ++p) { const auto x = slotOf (original, p); const auto r = pitch::find (Patch::from (x)); slotCv[size_t (p)] = pitch::filterCv (x, r.shift); const auto y = pitch::transposed (x, r.shift); std::copy_n (y.begin(), 24, tuned.begin() + p * 24); }
    const int vintage = int (std::size (kVintagePresets)) - 1;
    const auto init = initPrograms();
    auto e = boot (1, 1);
    e->board.setRecallVersion (original, tuned); e->board.useRecallVersion (true);
    int pitched = 0, right = 0, left = 0, notes = 0; double worst = 0; std::string bad;
    const int firstSheet = 40 + vintage + 1;
    const bool sheets = part == parts; // the last part: the patch sheet versions
    for (int n = sheets ? firstSheet : part; n < (sheets ? firstSheet + int (std::size (library::kSheetPrograms)) : firstSheet); n += sheets ? 1 : parts)
    {
        const auto* sheet = n >= firstSheet ? &library::kSheetPrograms[n - firstSheet] : nullptr;
        Board::Program p = n < 40 ? slotOf (tuned, n) : n < 40 + vintage ? Board::Program {} : slotOf (init, 0);
        if (n >= 40 && n < 40 + vintage) std::copy_n (kVintagePresets[n - 40].data, 24, p.begin());
        if (sheet != nullptr) p = pitch::transposed (library::fromSheet (*sheet, slotOf (original, sheet->slot)), sheet->shift); // as Processor::choose
        const auto x = Patch::from (p); const auto r = pitch::find (x);
        // The lower oscillator is the root, except in a fourth: there it is the upper one.
        const bool fourth = sheet != nullptr && std::abs (sheet->a - sheet->b) == 5;
        // Oscillator B on POLY MOD moves A all the time: the note is then the middle of that movement.
        auto still = x; still.step[Patch::pmodB] = 0;
        const bool moving = x.on[Patch::pmodFreqA] && x.step[Patch::pmodB] > 0;
        if (n < 40 && ! moving) e->selectProgram (n); else e->selectLibrary (1000 + n, moving ? still.bytes() : p);
        play (*e, 0.45);
        if (! x.on[Patch::unison]) e->analog.settleGlide(); // as the plugin does in corrected pitch (Processor.cpp)
        if (r.why != pitch::Root::pitched) { ++left; continue; }
        ++pitched;
        bool ok = r.shift == 0 || fourth;
        const bool aHeard = x.step[Patch::mixA] > 0 && (x.on[Patch::aSaw] || x.on[Patch::aPulse]), sync = aHeard && x.on[Patch::aSync];
        const bool bHeard = x.step[Patch::mixB] > 0 && (x.on[Patch::bSaw] || x.on[Patch::bTri] || x.on[Patch::bPulse]) && x.on[Patch::bKbd] && ! x.on[Patch::bLow];
        for (int key = 36; key <= 96; ++key) // the whole keyboard
        {
            const auto before = ctl (*e).gates;
            e->keyOn (key, 100); play (*e, x.on[Patch::unison] ? 0.05 : 0.04);
            const int v = x.on[Patch::unison] ? 0 : newVoice (before, ctl (*e).gates);
            e->keyOff (key);
            if (v < 0) { ok = false; continue; }
            double hz;
            if (x.on[Patch::unison] && x.step[Patch::glide] > 0) { e->keyOn (key, 100); play (*e, 0.3 + 0.9 * std::pow (2, x.step[Patch::glide] / 24.0) * 0.5); }
            const double a = e->analog.oscFrequency (v, 0), b = e->analog.oscFrequency (v, 1);
            if (x.on[Patch::unison] && x.step[Patch::glide] > 0) e->keyOff (key);
            hz = sync ? b : aHeard && bHeard ? (fourth ? std::max (a, b) : std::min (a, b)) : aHeard ? a : b;
            const double off = cents (hz, 440 * std::pow (2.0, (key - 69) / 12.0)), toNote = off - 1200 * std::round (off / 1200);
            const double detune = sync || (bHeard && (! aHeard || (fourth ? b > a : b < a))) ? x.step[Patch::fineB] * pitch::kFineCents : 0, rest = toNote - (detune > 60 ? detune - 100 : detune);
            ++notes; worst = std::max (worst, std::fabs (rest)); if (std::fabs (rest) >= 6) std::printf ("        preset %d, key %d, voice %d: %+.1f cents\n", n, key, v, rest); ok &= std::fabs (rest) < 6;
        }
        if (moving && r.cents != 0)
        {
            // Modulation by a tone raises the average, as it does in the circuit; the preset's own offset
            // brings it back. Measured as the instrument plays it, POLY MOD at its full recipe depth.
            e->analog.setTuneOffset (r.cents); e->selectLibrary (2000 + n, p); play (*e, 0.45);
            double most = 0, sum2 = 0; int count = 0;
            for (int key = 36; key <= 96; ++key)
            {
                const auto before = ctl (*e).gates; e->keyOn (key, 100); play (*e, 0.04); const int v = newVoice (before, ctl (*e).gates);
                double sum = 0; const int len = key < 60 ? 9600 : 2400; for (int i = 0; i < len; ++i) { play (*e, 1 / 48000.0); sum += e->analog.oscFrequency (std::max (v, 0), 0); }
                e->keyOff (key); play (*e, 0.02);
                const double off = cents (sum / len, 440 * std::pow (2.0, (key - 69) / 12.0)); ++count; sum2 += off; most = std::max (most, std::fabs (off));
            }
            e->analog.setTuneOffset (0);
            std::printf ("        %s: POLY MOD raises oscillator A by %.1f cents, offset %+.1f: %+.1f cents on average over %d keys, at most %.1f\n", n < 40 ? "factory" : kVintagePresets[n - 40].name, r.rise, r.cents, sum2 / count, count, most);
            ok &= most < 6;
        }
        if (n < 40 && r.cents != 0) { ok = false; bad += "a factory program with an offset, "; }
        right += ok;
        if (! ok) bad += (n < 40 ? std::to_string (n / 8 + 1) + "-" + std::to_string (n % 8 + 1) : (sheet != nullptr ? "sheet" + std::to_string (sheet->slot) : n < 40 + vintage ? std::string (kVintagePresets[n - 40].name) : "INIT")) + ", ";
        play (*e, 0.05);
    }
    check (right == pitched, "part %d of %d: %d of %d pitched presets sound the note that is played, on all 61 keys (%d notes, at most %.1f cents beside their own fine detune); %d without a pitch of their own are left alone %s", part + 1, parts + 1, right, pitched, notes, worst, left, bad.c_str());
    check (e->board.nvram() == original, "the program memory is unchanged");
}

static void storedIntervals()
{
    section ("Stored intervals, and Original Tuning");
    // 2-8 and 4-3 differ from recordings of the real instrument; the cause is the data, not this engine.
    const struct { int slot, semitones; const char* name; } expect[] = { { 15, 6, "2-8 Brass In Fifths" }, { 26, -3, "4-3 Fourths With Resonance" }, { 20, 12, "3-5 Octave Sawteeth" }, { 9, -3, "2-2 Harmonium" } };
    for (const auto& x : expect)
    {
        auto e = boot (1, 0); e->selectProgram (x.slot); play (*e, 0.5); e->keyOn (60, 100); play (*e, 0.2);
        const auto p = Patch::from (slotOf (roms.part[3], x.slot)); int v = 0; for (int i = 0; i < 5; ++i) if (ctl (*e).gates >> i & 1) v = i;
        const double got = cents (e->analog.oscFrequency (v, 1), e->analog.oscFrequency (v, 0)) / 100 - p.step[Patch::fineB] * pitch::kFineCents / 100;
        check (std::fabs (got - x.semitones) < 0.03 && (p.step[Patch::freqB] - p.step[Patch::freqA]) / 2 == x.semitones, "%s: %d semitones in the data, %.2f played", x.name, x.semitones, got);
    }
    for (int base : { 30, 48 })
        for (int n : { 5, 7 })
        {
            auto e = boot (1, 0); Patch p; p.step[Patch::ampS] = 120; p.step[Patch::mixA] = p.step[Patch::mixB] = 72; p.on[Patch::aSaw] = p.on[Patch::bSaw] = p.on[Patch::bKbd] = true; p.step[Patch::freqA] = base; p.step[Patch::freqB] = base + 2 * n;
            e->selectLibrary (1000, p.bytes()); play (*e, 0.4); e->keyOn (60, 100); play (*e, 0.2); int v = 0; for (int i = 0; i < 5; ++i) if (ctl (*e).gates >> i & 1) v = i;
            const double got = cents (e->analog.oscFrequency (v, 1), e->analog.oscFrequency (v, 0)) / 100;
            check (std::fabs (got - n) < 0.03, "a true %s is stored and played as one: %.2f semitones", n == 5 ? "fourth" : "fifth", got);
        }
    // Original Tuning is the build without the correction: the same samples.
    auto tuned = roms.part[3]; { const auto y = pitch::atConcertPitch (slotOf (roms.part[3], 0)); std::copy_n (y.begin(), 24, tuned.begin()); }
    Buf y[3];
    for (int k = 0; k < 3; ++k) { auto e = boot (1, 1, 1); if (k > 0) { e->board.setRecallVersion (roms.part[3], tuned); e->board.useRecallVersion (k == 2); } e->selectProgram (0); play (*e, 0.4); e->keyOn (60, 100); y[k] = play (*e, 0.6); }
    check (y[0] == y[1], "Original Tuning: 1-1 is sample for sample what it is without the correction in the program");
    check (y[0] != y[2], "and corrected pitch does change it");
}

int main (int argc, char** argv)
{
    const char* env = std::getenv ("P5_ROMS");
    const std::string dir = argc > 1 ? argv[1] : env ? env : "";
    if (! dir.empty() && std::filesystem::is_directory (dir))
        for (const auto& f : std::filesystem::directory_iterator (dir))
            if (f.is_regular_file() && f.file_size() <= 4096)
            {
                std::ifstream in (f.path(), std::ios::binary);
                const std::vector<uint8_t> d ((std::istreambuf_iterator<char> (in)), {});
                roms.offer (d.data(), d.size());
            }
    if (! roms.complete() || ! roms.have[3]) { std::printf ("SKIPPED: the four ROM files are needed.\n%s", roms.report().c_str()); return 77; }
    const std::string only = argc > 2 ? argv[2] : "";
    const auto run = [&] (const char* n, std::function<void()> f) { if (only.empty() || only == n) f(); };
    run ("boot", romsAndBoot);
    run ("tuning", [] { tuning (1); });
    run ("tuning2", [] { tuning (2); });
    run ("tuning3", [] { tuning (77); });
    run ("pitch", concertPitch);
    run ("a440", allAt440);
    run ("wheel", masterTuneAndWheel);
    run ("voices", voices);
    run ("programs", programs);
    run ("state", state);
    run ("modulation", modulation);
    run ("envelopes", envelopes);
    run ("service", serviceManual);
    run ("cassette", cassette);
    run ("sound", soundQuality);
    run ("output", outputStage);
    run ("drift", filterDrift);
    run ("rates", rates);
    run ("load", load);
    run ("format", presetFormat);
    run ("intervals", storedIntervals);
    for (int i = 0; i < 5; ++i) run (("presets" + std::to_string (i + 1)).c_str(), [i] { presetPitch (i, 4); });
    return finish();
}
