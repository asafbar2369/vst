// SYNTHETIC TEST DATA. Plain mathematical signals and generated programs for engineering checks only.
// Nothing here is Korg data, nothing here is linked into the plug-in.
#pragma once
#include "../SOURCE/core/FrontPanel.h"
#include "../SOURCE/core/SrFirmware.h"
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
    ws::setRaw(p, ws::kPatchFields[ws::pf::NumWaves], int(r() % 3));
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
// Invented ROMs for the wave directory search: mathematical tones in four chips and a firmware image of random bytes that holds tables in one of
// several layouts. The real layout is unknown; the point is that the search finds each of these without being told which one it is.
struct RomFixture { ws::MemoryRegion fw; std::vector<ws::RomFile> chips; std::vector<ws::MapEntry> truth; };
inline RomFixture rom(int layout, unsigned seed = 7, bool damaged = false) {
    std::mt19937 r(seed); RomFixture f; const int chip = 0x20000, total = layout == 2 ? 4 * chip : 2 * chip; std::vector<int> pcm; struct S { int s, l, e; double root; }; std::vector<S> smp;
    while (true) {
        const int cyc = 24 + int(r() % 120), kind = int(r() % 5), att = kind == 0 ? 0 : 60 + int(r() % 300), loops = kind == 4 ? 0 : 1 + int(r() % 3), tail = kind == 4 ? 200 + int(r() % 500) : 0; S q{ int(pcm.size()), 0, 0, 69 + 12 * std::log2(ws::kEngineRate / cyc / 440) };
        if (q.s + att + loops * cyc + tail + 8 > total) break;
        double a[7], ph[7]; for (int h = 0; h < 7; ++h) { a[h] = double(r() % 1000) / 1000 / (h + 1); ph[h] = double(r() % 628) / 100; }
        for (int i = 0; i < att + loops * cyc + tail; ++i) { double y = 0; if (tail) { static double z = 0; z = 0.7 * z + 0.3 * (double(r() % 2001) / 1000 - 1); y = z * std::exp(-i / 300.0); } else { for (int h = 0; h < 7; ++h) y += a[h] * std::sin(6.283185307179586 * (h + 1) * i / cyc + ph[h]) * (1 + 0.6 * std::exp(-i / 60.0) * (i < att)); y *= 0.33; } pcm.push_back(int(std::lround(std::max(-1.0, std::min(1.0, y)) * 32000))); }
        q.e = int(pcm.size()); q.l = tail ? q.e : q.s + att; smp.push_back(q); for (int k = 0; k < 4; ++k) pcm.push_back(tail ? 0 : pcm[size_t(q.l + k)]);
    }
    pcm.resize(size_t(total)); const int n = int(smp.size());
    std::vector<uint8_t> c[4]; for (auto& v : c) v.resize(size_t(chip));
    for (int i = 0; i < total; ++i) { const int v = pcm[size_t(i)]; if (layout == 2) c[i / chip][size_t(i % chip)] = uint8_t(v >> 8); else if (layout == 1) { const int b = 2 * i; c[b / chip][size_t(b % chip)] = uint8_t(v >> 8); c[b / chip][size_t(b % chip + 1)] = uint8_t(v); } else { c[layout == 3 ? 2 * (i / chip) : i / chip][size_t(i % chip)] = uint8_t(v >> 8); c[layout == 3 ? 2 * (i / chip) + 1 : 2 + i / chip][size_t(i % chip)] = uint8_t(v); } }
    for (int i = 0; i < 4; ++i) f.chips.push_back(ws::identifyRom("w" + std::to_string(i) + ".bin", c[i]));
    // zones: every sample at least once, 484 waves
    const int waves = ws::kInput1Wave - ws::kFirstWave; std::vector<std::vector<std::pair<int, int>>> zone(static_cast<size_t>(waves)); int next = 0;
    for (int w = 0; w < waves; ++w) { const int left = n - next, count = layout == 0 ? std::max(1, (left + (waves - w) / 2) / (waves - w) + int(r() % 3) - 1) : 1 + (left > waves - w && r() % 2) + (r() % 6 == 0); for (int k = 0; k < count; ++k) { const int s = next < n ? next++ : layout == 0 ? -1 : int(r() % unsigned(n)); if (s < 0) break; zone[size_t(w)].push_back({ 127 - 12 * (count - 1 - k), s }); } }
    auto& d = f.fw.data; f.fw.name = "fixture"; f.fw.base = 0xC00000; d.resize(0x40000); for (auto& b : d) b = uint8_t(r()); auto put = [&](size_t at, uint32_t v, int w) { for (int k = 0; k < w; ++k) d[at + size_t(k)] = uint8_t(v >> 8 * (w - 1 - k)); };
    const size_t T = 0x10236, Z = 0x1C004, W = 0x24010; int zn = 0; std::vector<int> firstZone; auto rootOf = [&](int s) { return smp[size_t(s)].root; };
    auto sample = [&](size_t at, const S& q) {
        const int semis = int(std::lround(q.root)); const double cents = q.root - semis; (void) cents;
        if (layout == 0) { put(at, uint32_t(q.s), 4); put(at + 4, uint32_t(q.l), 4); put(at + 8, uint32_t(q.e), 4); put(at + 13, uint32_t(std::lround(q.root * 256)), 2); }
        else if (layout == 1) { put(at, uint32_t(int(std::lround(-q.root * 4096 / 12))) & 0xFFFF, 2); put(at + 2, uint32_t(q.e * 2 - 2), 3); put(at + 5, uint32_t(q.s * 2), 3); put(at + 8, uint32_t(q.l * 2), 3); }
        else if (layout == 2) { put(at, uint32_t(q.s), 3); put(at + 3, uint32_t(q.e - q.s), 3); put(at + 6, uint32_t(q.e - q.l), 2); put(at + 8, uint32_t(semis), 1); }
        else { put(at, uint32_t(q.s) * 16, 4); put(at + 4, uint32_t(q.l), 3); put(at + 7, uint32_t(q.e), 3); put(at + 10, uint32_t(std::lround(q.root * 256)), 2); } };
    const int st[4] = { 16, 11, 9, 12 };
    if (layout != 0) for (int k = 0; k < n; ++k) sample(T + size_t(k * st[layout]), smp[size_t(k)]);
    for (int w = 0; w < waves; ++w) { firstZone.push_back(zn); for (auto [key, s] : zone[size_t(w)]) {
        if (layout == 0) { sample(T + size_t(zn * 16), smp[size_t(s)]); d[T + size_t(zn * 16 + 12)] = uint8_t(key); d[T + size_t(zn * 16 + 15)] = 0; } else if (layout == 2) { put(Z + size_t(zn * 4), uint32_t(s), 2); d[Z + size_t(zn * 4 + 2)] = uint8_t(key); d[Z + size_t(zn * 4 + 3)] = 100; } else { d[Z + size_t(zn * 3)] = uint8_t(key); put(Z + size_t(zn * 3 + 1), uint32_t(s), 2); }
        ++zn; ws::MapEntry e; e.wave = ws::kFirstWave + w; e.hiKey = key; const S& q = smp[size_t(s)]; e.offset = q.s * (layout == 2 ? 1 : 2); e.length = q.e - q.s; e.loopStart = q.l == q.e ? -1 : q.l - q.s; e.loopEnd = q.l == q.e ? -1 : e.length; e.root = layout == 2 ? std::round(rootOf(s)) : rootOf(s); f.truth.push_back(e); } }
    for (int w = 0; w < waves; ++w) { const std::string name = ws::waveName(ws::kFirstWave + w); const size_t at = W + size_t(w) * 20; for (size_t k = 0; k < 14; ++k) d[at + k] = k < name.size() ? uint8_t(name[k]) : uint8_t(' ');
        if (layout == 0) put(at + 16, 0xC00000 + uint32_t(T) + uint32_t(firstZone[size_t(w)] * 16), 4); else if (layout == 1) put(at + 16, uint32_t(firstZone[size_t(w)]), 2); else if (layout == 2) put(at + 17, 0xC00000 + uint32_t(Z) + uint32_t(firstZone[size_t(w)] * 4), 3); else put(at + 14, uint32_t(firstZone[size_t(w)] * 3), 2); }
    if (damaged) for (size_t i = T; i < T + size_t(n * st[layout]); i += 1 + r() % 40) d[i] ^= uint8_t(1 + r() % 255);
    return f;
}

// An invented SR set: an empty firmware image that has tables of the known layout at the known addresses, filled with made-up entries, and four chips
// with mathematical tones, cut into pieces in one of several made-up ways.
struct SrFixture { ws::MemoryRegion fw; std::vector<ws::RomFile> chips; std::vector<int16_t> pcm; std::string spec; };
inline SrFixture sr(int layout, unsigned seed = 11) {
    constexpr int N = 0x80000; std::mt19937 r(seed); SrFixture f; f.fw.name = "SR"; f.fw.base = 0xC00000; auto& d = f.fw.data; d.assign(0x80000, 0); f.pcm.assign(size_t(8 * N), 0);
    auto put = [&](uint32_t a, uint32_t v, int w) { for (int k = 0; k < w; ++k) d[a - 0xC00000 + uint32_t(k)] = uint8_t(v >> 8 * (w - 1 - k)); };
    put(0xC40034, 365, 2); put(0xC40038, 484, 2); put(0xC40036, 131, 2); put(0xC40030, 89, 2); put(0xC40032, 119, 2);
    auto tone = [&](int start, int attack, int cycle, int loops, bool looped) {   // returns the end address; the two samples after it repeat the loop start
        double a[6], ph[6]; for (int h = 0; h < 6; ++h) { a[h] = double(200 + r() % 800) / 1000 / (h * h + 1); ph[h] = double(r() % 628) / 100; } const int end = start + attack + loops * cycle; double z = 0;
        for (int i = 0; i < end - start + 2; ++i) { double y = 0; for (int h = 0; h < 6 && (h + 1) * 3 < cycle; ++h) y += a[h] * std::sin(6.283185307179586 * (h + 1) * i / cycle + ph[h]); y *= 0.35; if (!looped) { z = 0.8 * z + 0.2 * (double(r() % 2001) / 1000 - 1); y = (0.5 * y + z) * std::exp(-i / 900.0); }
            f.pcm[size_t(start + i)] = int16_t(int(std::lround(std::clamp(y, -0.99, 0.99) * 2047)) * 16); }
        return end; };
    struct G { uint32_t w, z, s; int first, count, cycles; uint32_t at; int from, room; }; const G g[2] = { { 0xC007AE, 0xC01BAE, 0xC0366E, 0, 365, 131, 0, 0x8AA6E, 2520 }, { 0xC05BEE, 0xC06270, 0xC06FE0, 365, 119, 89, 0x300000, 0x280000, 5400 } };
    static constexpr int hi[9] = { 49, 54, 61, 66, 73, 78, 87, 99, 113 }, root[9] = { 35, 41, 35, 41, 47, 53, 59, 71, 83 }, at[9] = { 0, 514, 878, 1392, 1756, 2014, 2197, 2327, 2393 }, len[9] = { 512, 362, 512, 362, 256, 181, 128, 64, 32 };
    for (int k = 0; k < 9; ++k) { const uint32_t q = 0xC13A25 + 14 * uint32_t(k); put(q + 2, uint32_t(hi[k]), 1); put(q + 4, 20, 1); put(q + 5, uint32_t(root[k]), 1); put(q + 10, uint32_t(at[k]), 2); put(q + 12, uint32_t(len[k]), 2); }
    for (const auto& q : g) {
        int zone = 0, pos = q.from; for (int w = 0; w < q.count; ++w) {
            const uint32_t rec = q.w + 14 * uint32_t(w); const std::string n = ws::waveName(ws::kFirstWave + q.first + w); for (uint32_t k = 0; k < 10; ++k) put(rec + 4 + k, k < n.size() ? uint8_t(n[k]) : 32u, 1);
            if (w >= q.cycles) { put(rec + 2, 0x100, 2); for (int k = 0; k < 9; ++k) tone(int(q.at) + (w - q.cycles) * 2427 + at[k], 0, len[k], 1, true); continue; }
            put(rec, uint32_t(zone), 2); put(rec + 3, 3, 1);
            for (int k = 0; k < 3; ++k, ++zone) {
                const bool looped = r() % 9 != 0; const int cycle = 40 + int(r() % 200), attack = int(r() % 700), loops = looped ? 1 + int(r() % 3) : 4; int end = pos + attack + loops * cycle; if (pos / N != (end + 2) / N) { pos = (pos / N + 1) * N; if (pos == 0x300000) pos = 0x311C6A; end = pos + attack + loops * cycle; }
                tone(pos, attack, cycle, loops, looped); const double key = 69 + 12 * std::log2(ws::kEngineRate / cycle / 440); const int note = int(std::lround(key)), fine = int(r() % 9) - 4, off = int(std::lround((note - key) * 128)) - int(std::floor(fine * 1.28 + 0.5));
                const uint32_t z = q.z + 10 * uint32_t(zone), s = q.s + 14 * uint32_t(zone); put(z, uint32_t(zone), 2); put(z + 2, k == 2 ? 127u : 40u + uint32_t(k) * 24, 1); put(z + 3, 5, 1); put(z + 4, uint32_t(fine) & 255, 1); put(z + 5, uint32_t(note), 1); put(z + 6, uint32_t(-int(r() % 3)) & 255, 1);
                put(s, uint32_t(off) & 0xFFFF, 2); put(s + 2, uint32_t(pos), 4); put(s + 6, uint32_t(looped ? pos + attack : pos) | (looped ? 0x4000000u : 0u), 4); put(s + 10, uint32_t(end), 4); pos += std::max(end - pos + 2, q.room - 100 + int(r() % 100)); } } }
    std::vector<uint8_t> c[4]; for (auto& v : c) v.assign(size_t(2 * N), 0); static constexpr int blocks[6] = { 0, 1, 2, 5, 6, 7 };
    auto place = [&](int slice, int i, uint8_t v, uint8_t mask) { const int chip = slice / 2, half = slice % 2; auto& t = c[chip][size_t(layout % 2 ? 2 * i + half : half * N + i)]; t = uint8_t((t & ~mask) | (v & mask)); };
    std::vector<int> order{ 0, 1, 2, 3, 4, 5, 6, 7 }; std::shuffle(order.begin(), order.end(), r);
    for (int k = 0; k < 6; ++k) for (int i = 0; i < N; ++i) { const int v = f.pcm[size_t(blocks[k] * N + i)]; place(order[size_t(k)], i, uint8_t((v >> 8) ^ (layout >= 2 ? 0x80 : 0)), 255); if (k < 4) place(order[size_t(6 + k / 2)], i, k % 2 ? uint8_t(v >> 4 & 15) : uint8_t(v & 0xF0), k % 2 ? 15 : 0xF0); }
    static const char* const part[4] = { "814.ic1", "815.ic2", "816.ic3", "817.ic4" }; for (int i = 0; i < 4; ++i) { ws::RomFile x; x.name = part[i]; x.data = std::move(c[i]); f.chips.push_back(std::move(x)); }
    return f;
}
}
