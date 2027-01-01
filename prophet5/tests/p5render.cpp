// Plays one program of the instrument into a WAV file: p5render <ROM folder> <bank-program> <out.wav> [notes, comma separated] [seconds] [rate]
// SPDX-License-Identifier: AGPL-3.0-only
#include "testing.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
using namespace p5;

int main (int argc, char** argv)
{
    if (argc < 4) { std::printf ("p5render <ROM folder> <bank-program, e.g. 1-1> <out.wav> [48,55,64] [seconds] [rate]\n"); return 2; }
    RomCollection roms;
    for (const auto& f : std::filesystem::directory_iterator (argv[1]))
        if (f.is_regular_file() && f.file_size() <= 4096)
        {
            std::ifstream in (f.path(), std::ios::binary);
            const std::vector<uint8_t> d ((std::istreambuf_iterator<char> (in)), {});
            roms.offer (d.data(), d.size());
        }
    if (! roms.complete()) { std::printf ("%s", roms.report().c_str()); return 1; }
    const double seconds = argc > 5 ? std::atof (argv[5]) : 4, rate = argc > 6 ? std::atof (argv[6]) : 48000;
    Engine e;
    e.setUnit (1, 1);
    e.prepare (rate);
    e.loadRoms (roms.firmware());
    if (roms.have[3]) e.board.nvram() = roms.part[3];
    if (! e.powerOn (true)) return 1;
    std::vector<float> skip (size_t (rate * 0.8)), out (size_t (rate * seconds));
    e.selectProgram ((argv[2][0] - '1') * 8 + argv[2][2] - '1');
    e.process (skip.data(), int (skip.size()));
    std::stringstream notes (argc > 4 ? argv[4] : "48,55,64");
    std::vector<int> held;
    for (std::string n; std::getline (notes, n, ',');) { held.push_back (std::atoi (n.c_str())); e.keyOn (held.back(), 100); }
    const size_t off = size_t (double (out.size()) * 0.65);
    e.process (out.data(), int (off));
    for (int n : held) e.keyOff (n);
    e.process (out.data() + off, int (out.size() - off));
    std::ofstream w (argv[3], std::ios::binary);
    const auto put = [&] (uint32_t v, int b) { w.write (reinterpret_cast<const char*> (&v), b); };
    const uint32_t bytes = uint32_t (out.size() * 4), sr = uint32_t (rate);
    w << "RIFF"; put (36 + bytes, 4); w << "WAVEfmt "; put (16, 4); put (3, 2); put (1, 2); put (sr, 4); put (sr * 4, 4); put (4, 2); put (32, 2); w << "data"; put (bytes, 4);
    w.write (reinterpret_cast<const char*> (out.data()), std::streamsize (bytes));
    return 0;
}
