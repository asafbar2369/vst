// Reads presets of other programs and translates them into the instrument's own 24 bytes.
//
// What is understood: native .p5preset/.p5bank files; 1024-byte program memories; Arturia's preset archives,
// loose or in the ZIP packages that the products export (.prox, .pro5x, .labx and others: the contents
// decide, not the name); and .vstpreset, .fxp and .fxb files that carry either of those.
// Nothing is decrypted or unlocked: what isn't readable as it is, is refused and named.
// docs/PRESET_IMPORT.md lists the sources of the format and every rule of the translation.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PresetStore.h"
#include <atomic>
#include <functional>

namespace importer {

struct Result
{
    std::vector<Preset> presets;        // folder, bank, name and so on filled in; not yet in the library
    juce::StringArray problems;         // one line for every file or entry that gave nothing
    int files = 0;
};

// An Arturia archive as it stands in the file.
struct Archive
{
    juce::String name, bank, designer, category, comment, version;
    juce::StringArray tags;
    int product = -1;
    std::map<std::string, double> values;
};
bool readArchive (const uint8_t* data, size_t size, Archive&);
juce::String productName (int);

// Folders are searched with everything in them. May run on any thread; `progress` gets 0..1, and setting
// `cancel` ends it early with what has been read.
Result read (const juce::Array<juce::File>&, std::function<void (float)> progress = {}, const std::atomic<bool>* cancel = nullptr);
Result readData (const void* data, size_t size, const juce::String& fileName);

extern const char* const kPatterns;     // for the file dialogs
}
