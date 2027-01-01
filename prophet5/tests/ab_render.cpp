// For A/B comparisons: plays the same performance on each program from the same initial state and
// writes the output as raw 32-bit floats. ab_render <ROM folder> <out folder> [nudge]
// Needs only Engine, so that it builds against any version. tests/ab_compare.py reads the files.
// SPDX-License-Identifier: AGPL-3.0-only
#include "testing.h"
#include <filesystem>
#include <fstream>
#include <iterator>
using namespace p5;

int main (int argc, char** argv)
{
    if (argc < 3) return 2;
    RomCollection roms;
    for (const auto& f : std::filesystem::directory_iterator (argv[1]))
    {
        std::ifstream in (f.path(), std::ios::binary);
        const std::vector<uint8_t> d ((std::istreambuf_iterator<char> (in)), {});
        roms.offer (d.data(), d.size());
    }
    if (! roms.complete()) { std::printf ("NOT RUN: no ROM files\n"); return 77; }
    std::filesystem::create_directories (argv[2]);
    for (int p = 0; p < 40; ++p)
    {
        Engine e;
        e.setUnit (1, 1);
        e.prepare (48000);
        e.loadRoms (roms.firmware());
        e.board.nvram() = roms.part[3];
        if (! e.powerOn (true)) return 1;
        if (argc > 3) e.analog.voices[0].osc[0].phase += std::atof (argv[3]); // how far does a tiny change carry?
        std::vector<float> y;
        const auto go = [&] (double s) { const size_t n = y.size(), m = size_t (s * 48000); y.resize (n + m); e.process (y.data() + n, int (m)); };
        const auto key = [&] (int n, bool on) { if (on) e.keyOn (n, 100); else e.keyOff (n); };
        e.selectProgram (p);
        go (1.0);
        for (int n : { 48, 55, 64 }) key (n, true);   // 1.0 chord
        go (1.5);
        for (int n : { 48, 55, 64 }) key (n, false);  // 2.5
        go (1.5);
        key (60, true);                               // 4.0 one note out of silence
        go (0.5);
        e.analog.setModWheel (0.6); e.analog.setPitchWheel (0.4);
        go (1.0);
        key (60, false);                              // 5.5
        go (1.0);
        std::ofstream w (std::filesystem::path (argv[2]) / (std::to_string (p / 8 + 1) + "-" + std::to_string (p % 8 + 1) + ".f32"), std::ios::binary);
        w.write (reinterpret_cast<const char*> (y.data()), std::streamsize (y.size() * 4));
    }
    return 0;
}
