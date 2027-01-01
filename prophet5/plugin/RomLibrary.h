// Finds the original firmware by itself: looks through a few folders, and ZIP files in them, for
// files whose size, CRC32 and SHA-1 match the manifest. Names don't matter.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../engine/Roms.h"
#include <juce_core/juce_core.h>

struct RomLibrary
{
    static juce::File userFolder();                    // programs and settings; also searched for ROMs
    static juce::Array<juce::File> searchFolders();
    static p5::RomCollection find (juce::String* log = nullptr);
    static void scanFolder (const juce::File&, p5::RomCollection&);
};
