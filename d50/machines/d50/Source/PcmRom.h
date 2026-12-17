#pragma once
#include "UserWaves.h"
#include "host/Roms.h"

// Private adaptation of the 0.3.2 region table and logarithmic decoder.
// All tuning, loop points and the unknown root of wave 76 need hardware A/B.
namespace la50pcm {
inline constexpr char image[] = "roland__r15179858_8801ebi__tc534000p-7477.ic30";
inline constexpr char digest[] = "e9f5b38b9b5fce04beb4cf871401e821a42edacb";
struct Region { int start, end; double root; bool loop; };
inline constexpr Region regions[] = {
#include "Waves.inc"
};
static_assert(std::size(regions) == 100);
constexpr bool validRegions() {
    for (auto r : regions)
        if (r.start < 0 || r.end > 262144 || r.end-r.start < 2 || r.root < 0) return false;
    return true;
}
static_assert(validRegions());
inline float decodeWord(unsigned x) noexcept {
    const unsigned n = (x & 0x8000u) | ((x << 8) & 0x4000u) | ((x >> 1) & 0x3f80u)
                     | ((x << 1) & 0x7eu) | ((x >> 7) & 1u);
    const auto level = std::exp2(float(int(n & 32767u)-32767) / 2048.f);
    return (n & 32768u) ? -level : level;
}
inline std::unique_ptr<dc::UserWaveSet> load(const juce::MemoryBlock* block) {
    if (!block || block->getSize() != 524288 ||
        lemus::sha1Hex(block->getData(), block->getSize()) != digest ||
        lemus::crc32Hex(block->getData(), block->getSize()) != "e2aed2d9") return {};
    const auto* bytes = static_cast<const uint8_t*>(block->getData());
    auto bank = std::make_unique<dc::UserWaveSet>();
    for (size_t i = 0; i < std::size(regions); ++i) {
        const auto r = regions[i];
        auto& w = bank->d50[i];
        w.loop = r.loop;
        w.rootHz = r.root > 0 ? float(r.root) : dc::midiToHz(60);
        w.rate = 32000.f;
        w.data.reserve(size_t(r.end-r.start));
        for (int k = r.start; k < r.end; ++k)
            w.data.push_back(decodeWord(unsigned(bytes[k*2])*256u + bytes[k*2+1]));
        w.buildMips();
    }
    return bank;
}
}
