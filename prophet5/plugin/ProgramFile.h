// The user's own 40 programs on disk, shared by every instance in every program: Programs.bin, the 1024
// bytes of the battery-backed memory, and Programs.tuning, which of them were recorded in corrected pitch.
//
// An instance writes only the slots that were changed in it, into what is on disk at that moment. The two
// files belong together and can't be replaced in one step, so a save first writes both as one file,
// Programs.save. From then on the save has happened: whoever comes next, also after a crash, finishes it.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>
#include <cstdint>
#include <juce_core/juce_core.h>

struct ProgramFile
{
    static constexpr uint64_t kAllSlots = (uint64_t (1) << 40) - 1, kRest = uint64_t (1) << 40; // kRest: the 64 bytes behind the slots
    struct Bank
    {
        std::array<uint8_t, 0x400> data {};
        uint64_t heard = 0;
        void take (const Bank& from, uint64_t slots);
    };
    enum State : int { none, good, unreadable, damaged };

    static State read (Bank&);                  // leaves the bank as it was unless it returns good
    // Returns an error message, empty when the slots are safe on disk. `start` is what an empty disk stands for.
    static juce::String merge (const Bank& mine, uint64_t slots, const Bank& start, int waitMs);
};
