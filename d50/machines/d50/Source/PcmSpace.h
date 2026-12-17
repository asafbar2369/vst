#pragma once
// The decoded D-50 PCM address space: 262 144 words (128 K from IC30, 128 K from IC29, or both
// from the late boards' single 512 KiB IC30), one float per ROM word, in ROM order.
//
// Each ROM word is a sign and a 15-bit log2 magnitude whose bits the board routing permutes
// (see PcmRom.h). Decoding to float keeps every bit of it: the smallest magnitude is 2^-16 of
// full scale, below what a 16-bit linear sample could hold.
//
// The sample table (which word ranges are PCM 1..100) is not in the ROM; it lives in
// third_party/picofaced5/d5_engine/d5_pcm_table.h. Plain C++, no JUCE: the engine uses it.

#include <cstdint>
#include <vector>

namespace dc
{
struct PcmSpace
{
    static constexpr uint32_t kWords = 262144;
    std::vector<float> words;   // kWords entries once loaded
    bool valid() const noexcept { return words.size() == kWords; }
};
} // namespace dc
