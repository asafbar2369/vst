#pragma once
// The "Calvin" sample chip: 24 voices reading 16-bit words from sample ROM or RAM. Registers: decode/NOTES.md (SOUND FROM THE OS).
#include <cstdint>
#include <vector>

namespace k2 {

class Calvin {
public:
    static constexpr int kVoices = 24, kRamp = 480;  // kRamp: samples from one playback rate to the next
    static constexpr uint32_t kRam = 0x2000000;      // the address of sample RAM, in words; ROM is at 0
    explicit Calvin(std::vector<int16_t> rom, const int16_t* ram = nullptr, size_t ramWords = 0);
    void reset();
    void write(uint32_t offset, uint16_t v);  // offset 0..0xFFFF, even
    uint16_t read(uint32_t offset) const;     // what was written, but for the ready bit, the chip's number and its work memory
    uint16_t rom(uint32_t word) const { return word < rom_.size() ? uint16_t(rom_[word]) : 0xFFFF; }
    // One 48 kHz sample, full scale = 2^31, 6 dB below the ROM's level. asleep: voices nobody hears; they only move on.
    void sample(int32_t out[kVoices], const bool asleep[kVoices] = nullptr);
    // What voice n gave in the last count samples, if nothing was written to it for longer. Noise: other noise.
    void past(int n, int32_t* out, int count) const;

private:
    struct Voice {
        bool running, sounding, looped, moved;  // moved: to another sample, and the rate for it comes next
        const int16_t* data;            // ROM or RAM; start, end and loop count from there
        int mode;                       // 0 normal, 1 reverse, 2 bidirectional, 3 noise
        int64_t loop, end, start;       // on the voice's path, which always runs upwards; word() turns it into the ROM's words
        int64_t mirror;                 // reverse: a word's place and its place on the path add up to this. bidirectional: the turn
        uint64_t position;              // on the path, 32.32
        uint32_t random, drawn;         // noise: the generator, and how many words of the path are drawn
        int16_t noise[16];              // the last of them
        int64_t from, to, rate;  // words per sample, 32.32
        int step;
    };
    int word(const Voice& v, int64_t at) const;
    int32_t interpolate(const Voice& v) const;
    static void draw(Voice& v);
    static void advance(Voice& v);
    void begin(Voice& v, const uint16_t* reg);

    std::vector<int16_t> rom_;
    const int16_t* ram_;
    size_t ramWords_;
    std::vector<int32_t> filter_;
    std::vector<uint16_t> words_;
    Voice voices_[kVoices];
};

}  // namespace k2
