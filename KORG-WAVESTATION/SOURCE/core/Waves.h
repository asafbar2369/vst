// PCM wave memory: samples, multisample zones, ROM identification and decoding. Contains no wave data of its own:
// without user-supplied ROMs or a wave set the instrument is silent.
#pragma once
#include "Model.h"
#include <functional>
namespace ws {
constexpr double kEngineRate = 31250.0;              // 32 MHz master clock, 1024 clocks a frame (service notes)

struct Sample {
    std::vector<float> d;                            // with guard points, see finish()
    double loopStart = 0, loopEnd = 0;               // samples, after finish()
    bool loop = false;
    double rate = kEngineRate, root = 60;            // recorded rate and note (fractional: fine tuning)
    // Unrolls short loops and appends the guard so that an 8-point interpolator can wrap without a discontinuity.
    void finish(int start, int end, bool looped, bool alternating = false);
};
struct Zone { int hiKey = 127; int sample = 0; bool fixed = false; float level = 0, cutoff = 0; };   // fixed: the key does not change the pitch; offsets in 1/127 of the amplitude index and 1/32767 of the cutoff
struct Wave { std::vector<Zone> zones; float gain = 1; };
struct WaveSet {
    std::vector<Sample> samples; std::vector<Wave> waves;    // index: wave number (0..31 unused)
    std::string label; bool testFixture = false; int loaded = 0;
    std::shared_ptr<const WaveSet> own, standIn;             // a set can also be made of two others: the second serves the waves that the first lacks
    bool has(int wave) const { return wave >= 0 && wave < int(waves.size()) && !waves[size_t(wave)].zones.empty(); }
    const Zone* find(int wave, int note, float& gain, const Sample*& sample) const {
        if (own) return own->has(wave) || !standIn ? own->find(wave, note, gain, sample) : standIn->find(wave, note, gain, sample);
        const auto* z = find(wave, note, gain); if (z) sample = &samples[size_t(z->sample)]; return z;
    }
    const Zone* find(int wave, int note, float& gain) const {
        if (wave < 0 || wave >= int(waves.size())) return nullptr;
        const auto& w = waves[size_t(wave)]; gain = w.gain;
        for (const auto& z : w.zones) if (note <= z.hiKey) return &z;
        return w.zones.empty() ? nullptr : &w.zones.back();
    }
};
// ---- ROMs. Identification is by content (size, CRC-32, SHA-1), never by file name. Hashes: MAME korgws.cpp (BSD-3-Clause).
enum class RomKind : uint8_t { System, Waves };
struct RomInfo { const char* set; const char* part; RomKind kind; uint32_t size, crc; const char* sha1; int offset, step; };   // step 2: byte interleaved
extern const std::vector<RomInfo> kKnownRoms;
inline constexpr const char* kUndumpedParts[] = { "m37450m4-233fp.bin" };   // panel processor mask ROM: MAME lists it as NO_DUMP, so there is no hash to check against
uint32_t crc32(const uint8_t*, size_t);
std::string sha1Hex(const uint8_t*, size_t);
std::string sha256Hex(const uint8_t*, size_t);
struct RomFile { std::string name, sha1, sha256; uint32_t crc = 0; const RomInfo* info = nullptr; std::vector<uint8_t> data; };
RomFile identifyRom(std::string name, std::vector<uint8_t> data);

// The location of the multisample directory inside the ROMs is not public, so decoding needs a wave map (ROM_REQUIREMENTS.md).
struct MapEntry { int wave = 32; std::string rom; int offset = 0, length = 0, loopStart = -1, loopEnd = -1; std::string format = "s16be"; double rate = kEngineRate, root = 60; int hiKey = 127; bool alternating = false; float gain = 1; bool fixed = false; float level = 0, cutoff = 0; };   // the last three: see Zone
std::vector<float> decodePcm(const std::vector<uint8_t>& rom, const MapEntry&, std::string& error);
std::shared_ptr<const WaveSet> buildFromMap(const std::vector<RomFile>&, const std::vector<MapEntry>&, std::vector<std::string>& errors);
}
