#pragma once
// Which ROMs are in a file, also when it was read or saved in another form. Every answer is checked by content (rom_id.h), so a
// file is never taken for a ROM that it isn't, and nothing is guessed about one that is not known.
#include <cstdint>
#include <string>
#include <vector>

#include "app/rom_id.h"

namespace k2::app {

struct ScannedRom {
    std::string name;  // as in kRomNames
    std::vector<uint8_t> data;  // as the machine needs it
    std::string how;   // what was done to the file; empty: nothing
};
// Tries, in this order: as it is; a dump of a larger chip; the bytes of each word swapped; both halves of a pair in one file,
// byte by byte in turn or one after the other. A file may hold several ROMs.
using RomNamer = const char* (*)(const std::vector<uint8_t>&);
std::vector<ScannedRom> scanRom(const std::vector<uint8_t>& file, RomNamer namer = romName);

}  // namespace k2::app
