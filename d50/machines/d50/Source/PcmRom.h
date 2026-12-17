#pragma once
#include "PcmSpace.h"
#include "host/Roms.h"

#include <cmath>
#include <memory>

// The D-50 PCM ROM: identification and decoding. The host finds the image by content in the
// user's ROM folder (host/Roms.cpp): the late boards' single 512 KiB IC30, or the early boards'
// IC30 (A) + IC29 (B) pair, which it joins and checks against the combined SHA1. Nothing of the
// ROM is part of this source tree.
namespace la50pcm {
inline constexpr char image[] = "roland__r15179858_8801ebi__tc534000p-7477.ic30";
inline constexpr char digest[] = "e9f5b38b9b5fce04beb4cf871401e821a42edacb";
inline constexpr char crc[] = "e2aed2d9";
inline constexpr size_t kBytes = 524288;

// One ROM word (big-endian, as stored) to its linear value. The board routes the data lines
// permuted; restored, a word is a sign bit and a 15-bit log2 magnitude, 2048 steps per octave,
// full scale at 0x7FFF: value = +-2^((m - 32767) / 2048). The same reading as Nuked-MT32's LA32
// data path and PicoFaceD5's d5_rom.py (both from the VOGONS LA-ROM format description).
inline float decodeWord(unsigned x) noexcept {
    const unsigned n = (x & 0x8000u) | ((x << 8) & 0x4000u) | ((x >> 1) & 0x3f80u)
                     | ((x << 1) & 0x7eu) | ((x >> 7) & 1u);
    const auto level = std::exp2(float(int(n & 32767u)-32767) / 2048.f);
    return (n & 32768u) ? -level : level;
}

// Decodes a verified image into the PCM address space; null for anything else.
inline std::unique_ptr<dc::PcmSpace> decode(const uint8_t* bytes, size_t size) {
    if (bytes == nullptr || size != kBytes) return {};
    auto pcm = std::make_unique<dc::PcmSpace>();
    pcm->words.resize(dc::PcmSpace::kWords);
    for (size_t k = 0; k < dc::PcmSpace::kWords; ++k)
        pcm->words[k] = decodeWord(unsigned(bytes[k * 2]) * 256u + bytes[k * 2 + 1]);
    return pcm;
}

inline std::unique_ptr<dc::PcmSpace> load(const juce::MemoryBlock* block) {
    if (!block || block->getSize() != kBytes ||
        lemus::sha1Hex(block->getData(), block->getSize()) != digest ||
        lemus::crc32Hex(block->getData(), block->getSize()) != crc) return {};
    return decode(static_cast<const uint8_t*>(block->getData()), block->getSize());
}
}
