// Everything the preset list holds: the 40 slots of the instrument's program memory (the FACTORY folder),
// the built-in VINTAGE 70s-80s presets, INIT, and the patch sheet versions. One number for each, in the host's list as well.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Board.h"
#include "InitPrograms.h"
#include "VintageBank.h"
#include <juce_core/juce_core.h>

namespace library {
constexpr int kSlots = 40, kVintage = int (std::size (kVintagePresets)) - 1; // the table ends with an empty entry
constexpr int kInit = kSlots + kVintage;

// The program memory in use was read by eye from the patch diagrams in the Owner's Manual (CM1000D, 2/82, section 8),
// to half a mark of each knob. For the oscillators that is three semitones, while the sheets also give their pitches
// in words. Where the two differ and no recording of a real instrument speaks for the stored one, the program is
// offered a second time with the pitches of its sheet. Only the pitches are kept here: the rest comes from the slot.
struct Sheet { int slot; int a, b; int shift; }; // semitones above the key played; what makes it a C in corrected pitch
constexpr Sheet kSheetPrograms[] = {
    {  5,   0,  12, 0 }, {  7,  19, -12, 0 }, {  8,   0, -12, 0 }, {  9,   0,   0, 0 }, { 14,  16,   0, 0 }, { 15, -12,  -5, 0 },
    { 22,  24, -12, 0 }, { 26,   0,  -5, 0 }, { 28,   0, -24, 0 }, { 31,   6,  -1, 1 }, { 34, -12, -12, 0 }, { 36, -24,  -8, 0 } };
constexpr int kSheets = int (std::size (kSheetPrograms)), kFirstSheet = kInit + 1, kItems = kFirstSheet + kSheets;

// Names of the original programs, and how far the program memory's contents bear them out.
struct FactoryInfo
{
    enum Check { agrees, differs };
    const char* name; const char* category; Check check; const char* why;
};
extern const FactoryInfo kFactory[kSlots];

inline bool isSlot (int i)    { return i >= 0 && i < kSlots; }
inline bool isVintage (int i) { return i >= kSlots && i < kInit; }
inline bool isSheet (int i)   { return i >= kFirstSheet && i < kItems; }

inline juce::String number (int i)
{
    if (isSlot (i)) return juce::String (i / 8 + 1) + "-" + juce::String (i % 8 + 1);
    if (isVintage (i)) return juce::String (i - kSlots + 1).paddedLeft ('0', 3);
    if (isSheet (i)) return number (kSheetPrograms[i - kFirstSheet].slot) + " S";
    return "INIT";
}
inline p5::Board::Program program (int i) // not for slots and sheets: those are in the instrument
{
    p5::Board::Program p {};
    if (isVintage (i)) std::copy_n (kVintagePresets[i - kSlots].data, 24, p.begin());
    else { const auto m = initPrograms(); std::copy_n (m.begin(), 24, p.begin()); }
    return p;
}
// The slot's factory program with both oscillators where its sheet says; FREQUENCY has two steps to the semitone.
inline p5::Board::Program fromSheet (const Sheet& s, p5::Board::Program p)
{
    p[21] = uint8_t ((p[21] & 0x80) | 2 * (s.a + 24));
    p[22] = uint8_t ((p[22] & 0x80) | 2 * (s.b + 24));
    return p;
}
}
