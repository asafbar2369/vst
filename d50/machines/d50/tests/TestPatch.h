#pragma once
// A neutral D-50 temporary area for engine tests (448 bytes, MIDI Implementation *4-4..*4-6): one
// open, steady synth partial per slot, no modulation, no effects, every scaling at its neutral value.
// Not a Roland sound. Plain C++.

#include <cstdint>
#include <cstring>

namespace testpatch
{
constexpr int kUpper = 0, kLower = 192, kPatch = 384;
inline uint8_t* partial (uint8_t* p, int tone, int index) { return p + tone + index * 64; }
inline uint8_t* common (uint8_t* p, int tone) { return p + tone + 128; }

inline void neutral (uint8_t* p)
{
    std::memset (p, 0, 448);
    for (int tone : { kUpper, kLower })
    {
        for (int i = 0; i < 2; ++i)
        {
            uint8_t* b = partial (p, tone, i);
            b[0] = 36; b[1] = 50; b[2] = 11;   // coarse C4 (neutral), fine 0, pitch keyfollow 1
            b[5] = 2;                          // bend mode NORMAL
            b[6] = 1;                          // sawtooth
            b[9] = 7; b[12] = 7;               // PW velocity / aftertouch ranges neutral
            b[13] = 100; b[15] = 11;           // cutoff fully open, TVF keyfollow = pitch keyfollow
            b[17] = 7;                         // TVF bias level neutral
            b[34] = 7;                         // TVF aftertouch neutral
            b[35] = 100; b[36] = 50;           // TVA level, no velocity response
            b[38] = 12;                        // TVA bias level 0 dB
            b[43] = 20;                        // TVA release time
            b[44] = 100; b[45] = 100; b[46] = 100; b[47] = 100; b[48] = 0;
            b[53] = 7;                         // TVA aftertouch neutral
        }
        uint8_t* c = common (p, tone);
        for (int k = 0; k < 10; ++k) c[k] = 0;
        c[10] = 0;                             // structure 1: S + S
        for (int k = 17; k <= 21; ++k) c[k] = 50;   // pitch envelope levels at zero
        for (int l = 0; l < 3; ++l) c[26 + l * 4] = 50;
        c[38] = 12; c[41] = 12;                // EQ gains 0 dB
        c[43] = 50; c[44] = 0; c[45] = 0;      // chorus dry
        c[46] = 3; c[47] = 50;                 // both partials on, even balance
    }
    uint8_t* pb = p + kPatch;
    pb[18] = 0; pb[19] = 24; pb[20] = 2; pb[21] = 2;
    pb[22] = 24; pb[23] = 24; pb[24] = 50; pb[25] = 50;
    pb[26] = 2; pb[27] = 12; pb[28] = 0; pb[29] = 0;
    pb[30] = 0; pb[31] = 0; pb[32] = 100; pb[33] = 50;
}

// Only partial 1 of the upper tone sounds (partial 2 muted), structure 1.
inline void singlePartial (uint8_t* p, bool saw)
{
    neutral (p);
    partial (p, kUpper, 0)[6] = saw ? 1 : 0;
    common (p, kUpper)[46] = 1;
}
} // namespace testpatch
