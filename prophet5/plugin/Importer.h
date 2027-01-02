// Reads presets and banks back in: .p5preset and .p5bank files, 1024-byte program memories, .vstpreset files
// that a host saved from this plugin, and ZIP files and folders with any of those. Everything goes to USER.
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

// Folders are searched with everything in them. May run on any thread; `progress` gets 0..1, and setting
// `cancel` ends it early with what has been read.
Result read (const juce::Array<juce::File>&, std::function<void (float)> progress = {}, const std::atomic<bool>* cancel = nullptr);
Result readData (const void* data, size_t size, const juce::String& fileName);

extern const char* const kPatterns;     // for the file dialogs
}
