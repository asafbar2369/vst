// probe <what> [roms]: prints numbers out of the engine for audit.py. g++ only, not part of the build:
//   g++ -std=c++20 -O3 -I. tests/fidelity/probe.cpp engine/*.cpp <z80.o of third_party> -o probe
// SPDX-License-Identifier: AGPL-3.0-only
#include <bits/stdc++.h>
#define private public
#include "tests/testing.h"
#undef private
#include "engine/Cem3310.h"
#include "engine/Cem3320.h"
using namespace p5;

// A program from nothing: 24 bytes, knob steps 0..120 in bits 0-6, a switch in bit 7. plugin/Patch.h has the order.
static RomCollection collect (const char* folder)
{
    RomCollection r; for (const auto& f : std::filesystem::directory_iterator (folder)) { std::ifstream in (f.path(), std::ios::binary); const std::vector<uint8_t> d ((std::istreambuf_iterator<char> (in)), {}); r.offer (d.data(), d.size()); }
    return r;
}
int main (int c, char** v)
{
    const std::string what = c > 1 ? v[1] : "";
    if (what == "vca") // rd rp rm iabc vmax n : output current of the linearised amplifier, without the chip's 4.1/5
    {
        LinOta o; o.set (atof (v[2]), atof (v[3]), atof (v[4]), 0); const double i = atof (v[5]), m = atof (v[6]); const int n = atoi (v[7]);
        for (int k = 0; k < n; ++k) { const double x = -m + 2 * m * k / (n - 1); std::printf ("%.9g %.12g\n", x, o (i, x) / kCa3280Iout); }
    }
    else if (what == "ota") { const double i = atof (v[2]), m = atof (v[3]); const int n = atoi (v[4]); for (int k = 0; k < n; ++k) { const double x = -m + 2 * m * k / (n - 1); std::printf ("%.9g %.12g\n", x, ota (i, x) / kCa3280Iout); } }
    else if (what == "pnp") { for (double x = 0.3; x <= 10; x += 0.1) std::printf ("%.3f %.9g %.9g %.9g %.9g\n", x, pnpCurrent (x, 3.3e3), pnpCurrent (x, 4.7e3), pnpCurrent (x, 5.6e3), pnpCurrent (x, 33e3)); }
    else if (what == "eg") // control voltages of attack, decay, sustain, release; gate length; seconds
    {
        Cem3310 e; const double fs = 192000; e.rates (fs, atof (v[2]), atof (v[3]), atof (v[4]), atof (v[5])); e.setGate (true); const double off = atof (v[6]), end = atof (v[7]); const int every = std::max (1, int (end * fs / 4000));
        for (int k = 0; k < int (end * fs); ++k) { if (k == int (off * fs)) e.setGate (false); const double y = e.tick(); if (k % every == 0) std::printf ("%.9g %.9g\n", (k + 1) / fs, y); }
    }
    else if (what == "filter") // control voltage, resonance current, input current: small-signal response from an impulse
    {
        const double fs = 192000, vc = atof (v[2]), icr = atof (v[3]), a = atof (v[4]); Cem3320 f; f.prepare (fs); f.tick (0, 0, vc, icr); f.reset();
        for (int k = 0; k < 19200; ++k) f.tick (0, 0, vc, icr);
        const int n = atoi (v[5]); for (int k = 0; k < n; ++k) std::printf ("%.12g\n", f.tick (k == 0 ? a : 0, 0, vc, icr));
    }
    else if (what == "chain") // the voices' node to the jack, small signal: gain at frequencies, VOLUME at 10
    {
        auto r = collect (v[2]); Engine e; e.setUnit (1, 0); e.prepare (48000); e.loadRoms (r.firmware()); e.board.nvram() = r.part[3]; e.powerOn (true); std::vector<float> s (48000); e.analog.setVolume (1); e.process (s.data(), 48000); auto& a = e.analog; const double fs = 1 / a.dtS;
        std::printf ("# internal rate %.0f, master current %.9g, volume trim %.9g\n", fs, a.iMaster, a.voices[0].volumeTrim);
        for (double hz = 1; hz < 21000; hz *= std::pow (10, 0.1))
        {
            a.shelfLag.y = a.outHp.y = 0; const long n = std::max (long (fs * 1.0), long (fs * 12 / hz)), from = n - long (std::floor ((n / fs - 0.5) * hz) * fs / hz); double re = 0, im = 0; const double i0 = 1e-6;
            for (long k = 0; k < n; ++k) { const double w = 2 * kPi * hz * k / fs, vs = i0 * std::sin (w) * a.voiceGain, sum = vs + (vs - a.shelfLag (vs)) * a.shelfGain, o = par (20 * K, 100 * K) * a.masterVca (a.iMaster, sum), y = o - a.outHp (o); if (k >= from) { re += y * std::sin (w); im += y * std::cos (w); } }
            std::printf ("%.6g %.9g\n", hz, 2 * std::hypot (re, im) / double (n - from) / i0);
        }
    }
    else if (what == "play") // roms, 24 bytes as hex, note, seconds held, seconds, volume, unit, voice skip, out.f32 : any sound
    {
        auto r = collect (v[2]); Engine e; e.setUnit (atoi (v[8]), 1); e.prepare (48000); e.loadRoms (r.firmware()); e.board.nvram() = r.part[3];
        for (int k = 0; k < 24; ++k) e.board.nvram()[size_t (k)] = uint8_t (std::stoi (std::string (v[3] + 2 * k, 2), nullptr, 16));
        e.powerOn (true); e.analog.setVolume (atof (v[7])); e.selectProgram (0); std::vector<float> s (48000); e.process (s.data(), 48000);
        for (int k = 0; k < atoi (v[9]); ++k) { e.keyOn (36 + k, 100); e.process (s.data(), 4800); e.keyOff (36 + k); e.process (s.data(), 24000); } // other keys first: the next voices
        std::stringstream notes (v[4]); std::vector<int> held; for (std::string n; std::getline (notes, n, ',');) held.push_back (atoi (n.c_str()));
        const size_t on = size_t (atof (v[5]) * 48000), all = size_t (atof (v[6]) * 48000); std::vector<float> y (all); for (int n : held) if (n > 0) e.keyOn (n, 100);
        e.process (y.data(), int (std::min (on, all))); for (int n : held) if (n > 0) e.keyOff (n); if (all > on) e.process (y.data() + on, int (all - on));
        std::ofstream (v[10], std::ios::binary).write (reinterpret_cast<char*> (y.data()), std::streamsize (all * 4));
    }
    else return 2;
}
