// The factory programs with the oscillator pitches of Sequential's patch sheets. SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Board.h"

namespace library {
// The program memory in use was read by eye from the patch diagrams in the Owner's Manual (CM1000D, 2/82, section 8),
// to half a mark of each knob. For the oscillators that is three semitones, while the sheets also give their pitches
// in words. Where the two differ and no recording of a real instrument speaks for the stored one, the program is
// offered a second time with the pitches of its sheet. Only the pitches are kept here: the rest comes from the slot.
struct Sheet { int slot; int a, b; int shift; }; // semitones above the key played; what makes it a C in corrected pitch
constexpr Sheet kSheetPrograms[] = {
    {  5,   0,  12, 0 }, {  7,  19, -12, 0 }, {  8,   0, -12, 0 }, {  9,   0,   0, 0 }, { 14,  16,   0, 0 }, { 15, -12,  -5, 0 },
    { 22,  24, -12, 0 }, { 26,   0,  -5, 0 }, { 28,   0, -24, 0 }, { 31,   6,  -1, 1 }, { 34, -12, -12, 0 }, { 36, -24,  -8, 0 } };

// The slot's factory program with both oscillators where its sheet says; FREQUENCY has two steps to the semitone.
inline p5::Board::Program fromSheet (const Sheet& s, p5::Board::Program p)
{
    p[21] = uint8_t ((p[21] & 0x80) | 2 * (s.a + 24));
    p[22] = uint8_t ((p[22] & 0x80) | 2 * (s.b + 24));
    return p;
}
}
