// Processor time of the whole plugin: bench [seconds]. Prints the share of one core that real time
// takes, for every sample rate and buffer size, silent and with five voices, and with more than
// one instance; and the slowest single block against the time it may take. Uses only Processor, so
// that the same file measures any version. SPDX-License-Identifier: AGPL-3.0-only
#include "../plugin/Processor.h"
#include <chrono>
#include <cstdio>
#include <thread>

using Clock = std::chrono::steady_clock;
using M = juce::MidiMessage;

struct Load { double average, worst; };
static Load run (std::vector<std::unique_ptr<Processor>>& ps, double rate, int block, double seconds, bool play)
{
    juce::AudioBuffer<float> b (2, block);
    const auto go = [&] (Processor& p, std::initializer_list<M> ms) { juce::MidiBuffer m; for (const auto& x : ms) m.addEvent (x, 0); b.clear(); p.processBlock (b, m); };
    for (auto& p : ps)
    {
        p->setPlayConfigDetails (0, 2, rate, block); p->prepareToPlay (rate, block);
        for (int i = 0; i < int (rate / block); ++i) go (*p, {});
        if (play) go (*p, { M::noteOn (1, 36, 1.0f), M::noteOn (1, 43, 1.0f), M::noteOn (1, 52, 1.0f), M::noteOn (1, 60, 1.0f), M::noteOn (1, 67, 1.0f) });
        for (int i = 0; i < int (0.3 * rate / block); ++i) go (*p, {});
    }
    const int n = int (seconds * rate / block);
    std::vector<double> t; t.reserve (size_t (n));
    for (int i = 0; i < n; ++i)
    {
        const auto t0 = Clock::now();
        for (auto& p : ps) go (*p, {});
        t.push_back (std::chrono::duration<double> (Clock::now() - t0).count());
    }
    double sum = 0; for (double x : t) sum += x;
    std::sort (t.begin(), t.end());
    for (auto& p : ps) go (*p, { M::allNotesOff (1) });
    return { 100 * sum * rate / (double (n) * block), 100 * t[size_t (double (n) * 0.999)] * rate / block };
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double seconds = argc > 1 ? std::atof (argv[1]) : 3;
    std::vector<std::unique_ptr<Processor>> one; one.push_back (std::make_unique<Processor>());
    if (! one[0]->running()) { std::printf ("NOT RUN: no ROM files\n"); return 77; }
    std::printf ("percent of one core: average (99.9th percentile of the blocks)\n  rate   buffer   no notes          five voices\n");
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 64, 128, 256, 512 })
        {
            const auto q = run (one, rate, block, seconds, false), v = run (one, rate, block, seconds, true);
            std::printf ("  %5.0f  %4d   %6.1f (%5.1f)   %6.1f (%5.1f)\n", rate, block, q.average, q.worst, v.average, v.worst); std::fflush (stdout);
        }
    std::vector<std::unique_ptr<Processor>> four; for (int i = 0; i < 4; ++i) four.push_back (std::make_unique<Processor>());
    const auto f = run (four, 48000, 256, seconds, true);
    std::printf ("  48000   256   four instances, five voices each: %.1f (%.1f)\n", f.average, f.worst);
}
