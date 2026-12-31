// k2rom: which K2000 ROMs are in a folder, whether they are good, and what is missing. Copies them, on request, under their usual
// names into another folder, which K2000 Unofficial and the tests can use. Never changes the originals.
#include <cstdio>

#include "RomFolder.h"
#include "app/rom_id.h"

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) {
        std::puts("usage: k2rom FOLDER [EMPTY FOLDER FOR SORTED COPIES]\nLooks into .zip files too. The names of the files don't matter.");
        return 2;
    }
    const auto here = juce::File::getCurrentWorkingDirectory();
    const auto folder = here.getChildFile(juce::String::fromUTF8(argv[1]));
    if (!folder.isDirectory()) return std::printf("no such folder: %s\n", argv[1]), 2;
    const auto roms = RomFolder::scan(folder);
    for (const char* name : k2::app::kRomNames)
        if (const auto at = roms.found.find(name); at != roms.found.end())
            std::printf("%-10s %7d bytes  good  %s\n", name, int(at->second.size()), roms.from.at(name).toRawUTF8());
    for (const auto& v : roms.others) std::printf("engine ROM of OS %s: not supported\n", v.toRawUTF8());
    bool any = false;
    for (const char* os : {"1.0C", "3.87C-1.2TS", "3.87C-VX", "3.87C-1.0", "3.87C-6.0"}) {
        juce::StringArray missing;
        for (const char* name : k2::app::kRomNames)
            if (k2::app::romNeeded(name, os) && !roms.found.count(name)) missing.add(name);
        any = any || missing.isEmpty();
        std::printf("OS %-12s %s\n", os, missing.isEmpty() ? "complete" : ("missing: " + missing.joinIntoString(", ")).toRawUTF8());
    }
    if (roms.others.size()) std::puts(roms.hint().trimCharactersAtStart(". ").toRawUTF8());
    if (argc == 3) {
        const auto to = here.getChildFile(juce::String::fromUTF8(argv[2]));
        if (!to.createDirectory() || to.getNumberOfChildFiles(juce::File::findFilesAndDirectories)) return std::printf("not an empty folder: %s\n", argv[2]), 2;
        for (const auto& [name, data] : roms.found)
            if (!to.getChildFile(name + ".bin").replaceWithData(data.data(), data.size())) return std::printf("could not write %s\n", name.toRawUTF8()), 2;
        std::printf("%d files copied\n", int(roms.found.size()));
    }
    return any ? 0 : 1;
}
