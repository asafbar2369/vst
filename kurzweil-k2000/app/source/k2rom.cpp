// k2rom: which K2000 ROMs are among these files, folders and .zip files, whether they are good, and what is missing. With --into it
// copies them under their usual names into a folder; the installer uses that for the one import. Never changes the originals.
#include <cstdio>
#include <cstring>

#include "RomFolder.h"
#include "app/rom_id.h"

int main(int argc, char** argv) {
    const auto here = juce::File::getCurrentWorkingDirectory();
    juce::Array<juce::File> from;
    juce::File into;
    bool wrong = false;
    for (int i = 1; i < argc; ++i) {
        const auto word = juce::String::fromUTF8(argv[i]);
        if (word == "--into") {
            wrong = wrong || i + 1 == argc;
            if (!wrong) into = here.getChildFile(juce::String::fromUTF8(argv[++i]));
        } else {
            from.add(here.getChildFile(word));
            if (!from.getLast().exists()) return std::printf("not there: %s\n", word.toRawUTF8()), 2;
        }
    }
    if (from.isEmpty() || wrong) {
        std::puts("usage: k2rom FILE, FOLDER OR .ZIP ... [--into FOLDER FOR SORTED COPIES]\nThe names of the files don't matter.");
        return 2;
    }
    const auto roms = RomFolder::scan(from);
    for (const char* name : k2::app::kRomNames)
        if (const auto at = roms.found.find(name); at != roms.found.end())
            std::printf("%-10s %7d bytes  good  %s\n", name, int(at->second.size()), roms.from.at(name).toRawUTF8());
    const bool runs = roms.found.count("eng387_hi") && roms.found.count("eng387_lo");
    std::printf("Operating system v3.87C: %s\n", runs ? "there" : "MISSING (eng387_hi, eng387_lo): nothing runs without it");
    bool any = false;
    for (const char* os : {"3.87C-1.2TS", "3.87C-VX", "3.87C-1.0", "3.87C-6.0"}) {
        juce::StringArray missing;
        for (const char* name : k2::app::kRomNames)
            if (k2::app::romNeeded(name, os) && !roms.found.count(name)) missing.add(name);
        any = any || missing.isEmpty();
        std::printf("with setup ROM %-8s %s\n", os + 6, missing.isEmpty() ? "complete" : ("missing: " + missing.joinIntoString(", ")).toRawUTF8());
    }
    if (into != juce::File()) {
        if (!into.createDirectory()) return std::printf("no such folder: %s\n", into.getFullPathName().toRawUTF8()), 2;
        int copied = 0;
        for (const auto& [name, data] : roms.found) {
            const auto to = into.getChildFile(name + ".bin");
            juce::MemoryBlock old;
            if (to.existsAsFile() && to.loadFileAsData(old) && old.getSize() == data.size() && !std::memcmp(old.getData(), data.data(), data.size())) continue;
            if (!to.replaceWithData(data.data(), data.size())) return std::printf("could not write %s\n", to.getFullPathName().toRawUTF8()), 2;
            ++copied;
        }
        std::printf("%d files copied to %s\n", copied, into.getFullPathName().toRawUTF8());
    }
    return any ? 0 : runs ? 3 : 1;  // 3: it runs, but with empty sockets
}
