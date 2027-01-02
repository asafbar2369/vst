// Prints the engine's filter response for compare.py: control voltage, resonance current, input amplitude (A),
// frequency, seconds, by how much the control voltage falls in that time, and a modulation's depth and rate.
// SPDX-License-Identifier: AGPL-3.0-only
#include "../../engine/Cem3320.h"
#include <cstdio>
#include <cstdlib>
using namespace p5;

int main (int argc, char** argv)
{
    if (argc == 2) { std::printf ("%.9g\n", kVT); return 0; }
    if (argc < 7) return 2;
    const double vc = std::atof (argv[1]), icr = std::atof (argv[2]), amp = std::atof (argv[3]), hz = std::atof (argv[4]), seconds = std::atof (argv[5]), sweep = std::atof (argv[6]),
                 depth = argc > 8 ? std::atof (argv[7]) : 0, rate = argc > 8 ? std::atof (argv[8]) : 0;
    constexpr double fs = 192000;
    Cem3320 f;
    f.prepare (fs);
    f.tick (0, 0, vc, icr);
    f.reset();
    for (int i = 0; i < int (seconds * fs); ++i)
    {
        const double t = (i + 1) / fs;
        std::printf ("%.9g %.9g\n", t, f.tick (amp * std::sin (2 * kPi * hz * t), 0, vc - sweep * t / seconds - depth * std::sin (2 * kPi * rate * t), icr));
    }
}
