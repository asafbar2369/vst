// Prints the engine's filter response for compare.py: gain A, resonance current, input amplitude (A), frequency, seconds.
// SPDX-License-Identifier: AGPL-3.0-only
#include "../../engine/Cem3320.h"
#include <cstdio>
#include <cstdlib>
using namespace p5;

int main (int argc, char** argv)
{
    if (argc < 6) return 2;
    const double A = std::atof (argv[1]), icr = std::atof (argv[2]), amp = std::atof (argv[3]), hz = std::atof (argv[4]), seconds = std::atof (argv[5]);
    constexpr double fs = 192000;
    Cem3320 f;
    f.prepare (fs);
    // The control voltage that gives exactly this gain.
    double lo = -0.2, hi = 0.4;
    for (int i = 0; i < 80; ++i)
    {
        const double m = 0.5 * (lo + hi), g = f.aIO * std::exp (-m / kVT), r = g / f.gMax;
        (g / std::pow (1 + r * r * r * r, 0.25) > A ? lo : hi) = m;
    }
    f.tick (0, 0, lo, icr);
    f.reset();
    for (int i = 0; i < int (seconds * fs); ++i)
    {
        const double t = (i + 1) / fs;
        std::printf ("%.9g %.9g\n", t, f.tick (amp * std::sin (2 * kPi * hz * t), 0, lo, icr));
    }
}
