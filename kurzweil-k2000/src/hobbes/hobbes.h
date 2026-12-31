#pragma once
// The two "Hobbes" DSP chips: 24 voices of two rows on each. They run the microcode that the OS loads.
// Registers and routing: decode/NOTES.md (ROUTING, SOUND FROM THE OS).
#include <cstdint>

#include "hobbes/microcode.h"
#include "hobbes/translate.h"

namespace k2 {

class Hobbes {
public:
    static constexpr int kVoices = 24, kRamp = 480, kSleep = 4800;  // kRamp: samples from one coefficient to the next
    Hobbes() { reset(); }
    void reset();
    void write(int chip, uint32_t offset, uint16_t v);  // offset 0..0x5FF, even
    uint16_t read(int chip, uint32_t offset) const { return words_[chip][offset >> 1]; }  // what was written
    // One 48 kHz sample. out: pairs A to D, left then right; full scale of one voice = 2^31.
    void sample(const int32_t in[kVoices], int64_t out[8]);
    // A finished voice: nothing written to it for 100 ms, both levels at the lowest code. The OS writes to a sounding one,
    // however soft, every few ms. The chip lets it run on at -125 dB or less; here it is silent until the next write.
    // Before that write, catchUp() works out the last kCatchUp samples: the next note starts on what the filters then hold.
    static constexpr int kCatchUp = 960;
    bool asleep(int n) const;
    // A new routing must get its first sample even before voice() translates it.
    bool needsInput(int n) const {
        return connected(n) && (!translates || stale_[n] || !good_[n] || compact_[n].usesInput);
    }
    void catchUp(int n, const int32_t in[kCatchUp]);
    void stayAwake(int n) { idle_[n] = 0; }
    bool sleeps = true;        // false: finished voices are worked out too, to check that nobody hears the difference
    bool translates = true;    // false: only the interpreter, to check the translation against
    int interpreted() const;   // connected voices whose program could not be translated
    uint32_t sounding() const {  // one bit for each voice that the OS is working on
        uint32_t bits = 0;
        for (int n = 0; n < kVoices; ++n) bits |= uint32_t(connected(n) && idle_[n] < kSleep) << n;
        return bits;
    }
    int longest() const;       // operations in the longest program of a connected voice

private:
    struct Row {
        int32_t from, to, code;  // coefficient codes
        int step;
        int64_t state;
    };
    static int32_t glide(int32_t from, int32_t to, int step);
    bool connected(int n) const { return words_[1][n * 16 + 3] | words_[1][n * 16 + 11]; }
    void renew(int n);         // translates a voice again
    void voice(int n, int64_t in, int64_t out[8]);
    void interpret(int n, int64_t in, int64_t y[2], bool valid[2]);

    uint16_t words_[2][0x300];
    Step program_[2][32][8];
    Row rows_[2][2 * kVoices];
    VoiceProgram compact_[kVoices];
    bool stale_[kVoices], good_[kVoices];
    int idle_[kVoices];  // samples since the last write
};

}  // namespace k2
