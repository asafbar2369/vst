// Everything the preset list holds: the 40 slots of the instrument's program memory (the FACTORY folder),
// the built-in VINTAGE 70s-80s presets, INIT, and the patch sheet versions. One number for each, in the host's list as well.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Board.h"
#include "InitPrograms.h"
#include "PatchSheets.h"
#include "VintageBank.h"
#include <juce_core/juce_core.h>

namespace library {
constexpr int kSlots = 40, kVintage = int (std::size (kVintagePresets)) - 1; // the table ends with an empty entry
constexpr int kInit = kSlots + kVintage;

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
}
