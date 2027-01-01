// Stand-ins for PCM waves that are not loaded, and a few demonstration performances. Both are this project's own work: every wave is computed
// from a short recipe (partials, noise, decay times) that was chosen from nothing but the wave's published name. None of it comes from KORG's
// samples, it does not claim to sound like them, and the interface marks whatever uses it.
#pragma once
#include "Waves.h"
namespace ws {
std::shared_ptr<const WaveSet> substituteWaves();   // all 484, made at the first call and shared by all instances
constexpr int kDemos = 16;
void makeDemoBank(Bank&, int bank);                 // names start with "Demo"; sets Bank::demo, not Bank::present
}
