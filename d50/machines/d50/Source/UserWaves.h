#pragma once
// Waves the user supplies from their own WAV/AIFF files. They replace the generated substitutes
// for individual D-50 PCM numbers (1-100). Nothing is
// bundled: the plug-in only plays what the user loads from their own disk.
//
// Plain C++ (no JUCE) so the engines can use it; the file loader lives in UserWaveLoader.*.

#include <memory>
#include <vector>
#include "DspCommon.h"

namespace dc
{
struct UserWaveSet
{
    static constexpr int kNumD50 = 100;
    SampleWave d50[kNumD50];
    const SampleWave* d50Wave (int index0) const noexcept
    {
        return index0 >= 0 && index0 < kNumD50 && ! d50[index0].empty() ? &d50[index0] : nullptr;
    }
    int countD50() const noexcept { int n = 0; for (auto& w : d50) n += w.empty() ? 0 : 1; return n; }
};
} // namespace dc
