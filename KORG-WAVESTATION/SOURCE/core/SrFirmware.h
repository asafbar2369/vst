// Reads what the user's own SR system ROMs (v1.15, ic22 / ic23) contain besides code: the complete wave directory and the factory banks ROM4..ROM11.
// The addresses and record layouts were worked out from the firmware (RESEARCH.md, "SR firmware"). No Korg data is part of this program.
#pragma once
#include "Roms.h"
#include "WaveScan.h"
namespace ws {
struct SrZone {
    int wave = 32, hiKey = 127; bool fixed = false, loop = false;      // fixed: the key does not change the pitch
    double root = 60;                                                    // the key that plays one sample per 31.25 kHz frame (fractional)
    int start = 0, loopStart = 0, end = 0;                               // sample addresses; the loop runs from loopStart up to, not including, end
    float level = 0, cutoff = 0;                                         // offsets: 1/127 of the amplitude index, 1/32767 of the cutoff
    bool cycle = false;                                                  // one of the generated single-cycle waves
};
struct SrDirectory {
    static constexpr int kWaves = 484, kBlock = 0x80000;                 // samples in one PCM block (half a 1 MB chip)
    bool valid = false; std::string error; std::vector<SrZone> zones; std::map<int, std::string> names; std::vector<WaveScan::Check> checks;
};
SrDirectory readSrDirectory(const MemoryRegion& systemRom);

// The addresses span six blocks of 512K samples, three megasamples in four megabytes of ROM, so a sample has 10 2/3 bits on average and the chips
// cannot be read as plain 8, 12 or 16 bit data. Which half of which chip holds what is not known: every arrangement is tried and judged by the known
// loops, and by whether the added low bits make the signal smoother.
WaveScan resolveSrPcm(const SrDirectory&, const std::vector<RomFile>& chips, const std::atomic<bool>* stop = nullptr);
// "blocks 0=814.ic1.lo+817.ic4.lo.h|1=..." -> 16 bit big-endian samples, addressed like the TG88
bool assembleBlocks(const std::vector<RomFile>&, const std::string& spec, std::vector<uint8_t>& out, std::string& error);

// The expansion waves of the EX (ws3p7, ws3p8, ws3p9 / ws4p0: waves 397..515) describe themselves: ws3p7 and ws3p8 are 8 bit blocks, ws4p0 / ws3p9 are
// the high and low bytes of a 16 bit block that begins with a header and ends with the wave, zone and sample tables, the same tables as in the SR
// firmware but in little-endian words. The key zones of the single-cycle waves come from a system ROM (EX v3.19 or SR v1.15). The result is only
// Verified if the loops of the directory close in the samples, and close less well one sample to either side.
WaveScan scanExpansion(const RomManager&);
bool assembleCard(const std::vector<RomFile>&, std::vector<uint8_t>& out, std::string& error);

struct SrBanks { int banks = 0; std::string error; };
// Copies ROM4..ROM11 out of the two verified chips.
SrBanks importSrBanks(Library&, const RomManager&);
bool importPresetBank(Library&, const RomManager&);          // ROM11, the preset bank, from the firmware of an EX or A/D
}
