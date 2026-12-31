#pragma once
// The ROMs in a folder, whatever the files are called and however they were read: see src/app/rom_scan.h.
#include <juce_core/juce_core.h>

#include <map>
#include <vector>

struct RomFolder {
    using Bytes = std::vector<uint8_t>;
    std::map<juce::String, Bytes> found;  // by the names in src/app/rom_id.h
    std::map<juce::String, juce::String> from;  // the same names: the file, and what had to be done to it
    juce::StringArray others;             // engine ROMs of other OS versions: "v3.87J"

    // Looks into every file of the folder and one level below, and into .zip files there. Changes nothing on the disk.
    static RomFolder scan(const juce::File& folder);
    juce::String hint() const;  // a sentence about others, or nothing
};
