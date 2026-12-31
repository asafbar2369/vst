// Development aid for the day the ROMs arrive: disassembly and searches. Reads only; nothing is executed and nothing goes into the plug-in.
#pragma once
#include "Roms.h"
#include <map>
namespace ws {
struct AsmLine { uint32_t address = 0; int length = 0; std::string text; };
std::vector<AsmLine> disassemble(const MemoryRegion&, uint32_t from, int lines);
// Addresses above the vectors and outside the ROM that occur as operands, with their number of uses: RAM and the registers of the chips.
std::map<uint32_t, int> outsideReferences(const MemoryRegion&, const std::vector<AsmLine>&);
struct NameHit { int wave = 0; size_t offset = 0; };
// Looks for the documented wave names. If they stand in a table, `stride` is the size of its records and `votes` the number of pairs that agree.
struct NameTable { std::vector<NameHit> hits; int stride = 0, votes = 0; };
NameTable findWaveNames(const std::vector<uint8_t>&);
}
