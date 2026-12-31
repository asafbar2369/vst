// SYNTHETIC TEST DATA. Plain mathematical signals and generated programs for engineering checks only.
// Nothing here is Korg data, nothing here is linked into the plug-in.
#pragma once
#include "../SOURCE/core/FrontPanel.h"
#include <cmath>
#include <random>
namespace fixture {
inline std::shared_ptr<const ws::WaveSet> waves() {
    auto s = std::make_shared<ws::WaveSet>(); s->label = "TEST FIXTURE"; s->testFixture = true; s->waves.resize(ws::kInput2Wave + 1);
    auto add = [&](std::vector<float> d, bool loop, double root) { ws::Sample x; x.root = root; const int n = int(d.size()); x.d = std::move(d); x.finish(loop ? 0 : -1, loop ? n : -1, loop); s->samples.push_back(std::move(x)); return int(s->samples.size()) - 1; };
    const double root = 69 + 12 * std::log2(ws::kEngineRate / 64 / 440); std::vector<float> d(64);
    for (int i = 0; i < 64; ++i) d[size_t(i)] = float(std::sin(6.283185307179586 * i / 64)); const int sine = add(d, true, root);
    for (int i = 0; i < 64; ++i) { double y = 0; for (int h = 1; h < 24; ++h) y += std::sin(6.283185307179586 * h * i / 64) / h; d[size_t(i)] = float(y * 0.5); } const int saw = add(d, true, root);
    std::mt19937 r(1); std::vector<float> n(8000); for (size_t i = 0; i < n.size(); ++i) n[i] = float(int(r() % 65536) - 32768) / 32768 * float(std::exp(-double(i) / 2000)); const int hit = add(n, false, 60);
    for (int w = ws::kFirstWave; w < ws::kInput1Wave; ++w) { s->waves[size_t(w)].zones.push_back({ 127, w % 3 == 0 ? saw : w % 3 == 1 ? hit : sine }); ++s->loaded; }   // 32 = sine, 33 = saw, 34 = one-shot
    return s;
}
// Every byte that Korg documents as a parameter gets a random legal value.
inline void randomPatch(std::mt19937& r, uint8_t* p) {
    ws::initPatch(p); ws::setName(p, "TEST PATCH"); auto pick = [&](const ws::Field& f) { return f.lo + int(r() % unsigned(f.hi - f.lo + 1)); };
    for (auto& f : ws::kPatchFields) ws::setRaw(p, f, pick(f));
    static const int n[3] = { 1, 2, 4 }; ws::setRaw(p, ws::kPatchFields[ws::pf::NumWaves], n[r() % 3]);
    for (int w = 0; w < 4; ++w) { for (auto& f : ws::kWaveFields) ws::setRaw(ws::waveBlock(p, w), f, pick(f)); ws::setPatchWaveBank(p, w, int(r() % 11)); ws::setPatchWaveNumber(p, w, int(r() % 518)); }
    ws::refreshDerived(p);
}
inline ws::FxSlot randomFx(std::mt19937& r, int type) { ws::FxSlot s; ws::setFxType(s, type); const auto& g = ws::kFxGroups[size_t(ws::kFxTypes[size_t(type)].group)]; for (int i = 0; i < g.numParams; ++i) s.p[size_t(i)] = g.params[i].lo + int(r() % unsigned(g.params[i].hi - g.params[i].lo + 1)); return s; }
inline void randomPerformance(std::mt19937& r, uint8_t* p) {
    ws::initPerformance(p); ws::setName(p, "TEST PERF");
    for (int k = 0; k < 8; ++k) { auto* b = ws::partBlock(p, k); if (r() % 3 == 0) { ws::setPartPatch(b, 0, -1); continue; } ws::setPartPatch(b, int(r() % 11), int(r() % 35)); for (auto& f : ws::kPartFields) ws::setRaw(b, f, f.lo + int(r() % unsigned(f.hi - f.lo + 1))); }
    ws::FxConfig c; c.series = r() & 1; c.mix3 = int(r() % 12); c.mix4 = int(r() % 12); c.fx[0] = randomFx(r, int(r() % 56)); c.fx[1] = randomFx(r, int(r() % 56)); ws::encodeFx(c, p + ws::kFxOffset);
}
inline ws::Sequence randomSequence(std::mt19937& r, int steps) {
    ws::Sequence s; s.name = "TESTSEQ"; for (int i = 0; i < steps; ++i) s.steps.push_back({ 32 + int(r() % 484), int(r() % 49) - 24, int(r() % 199) - 99, int(r() % 100), 1 + int(r() % 499), int(r() % 500) });
    s.loopEnd = steps - 1; s.loopStart = int(r() % unsigned(steps)); s.loopCount = int(r() % 128); s.backForth = r() & 1; return s;
}
inline void randomBank(std::mt19937& r, ws::Library& l, int b) {
    auto& k = l.bank[b]; k.present = true; for (auto& p : k.perf) randomPerformance(r, p); for (auto& p : k.patch) randomPatch(r, p); for (int s = 0; s < ws::kSeqs; ++s) ws::writeSequence(k.ws, s, randomSequence(r, 1 + int(r() % 14))); k.index.rebuild(k.ws);
}
}
