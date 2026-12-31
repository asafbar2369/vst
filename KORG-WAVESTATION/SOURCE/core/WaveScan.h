// Finds the PCM encoding and the wave directory in user-supplied ROMs and writes the wave map, so that nobody has to build it by hand.
// Neither format is documented anywhere, so nothing is assumed: every hypothesis (encoding, chip pairing, record size, field positions, address
// unit, loop convention, key zones, tuning) is derived from the data and has to pass checks that can fail. Only a map that passes all of them is
// called verified, and only a verified map is used by the instrument.
#pragma once
#include "Roms.h"
#include <atomic>
namespace ws {
struct WaveScan {
    enum class Verdict : uint8_t { NotFound, Partial, Verified };
    struct Check { std::string name; bool ok = false; std::string detail; };
    Verdict verdict = Verdict::NotFound; std::string rom, format;            // as in the wave map: "a+b" one after the other, "a/b" high byte / low byte
    std::vector<MapEntry> map; std::vector<uint8_t> rootSource;              // per entry: 0 unknown, 1 measured from the loop, 2 directory
    std::map<int, std::string> names; std::vector<Check> checks; std::vector<std::string> layout;
    std::string csv() const, report() const;
};
// chips: the wave ROMs in board order. firstWave / waves: the range the directory has to cover (32 and 484 for EX, A/D and SR).
WaveScan scanWaves(const MemoryRegion& firmware, const std::vector<RomFile>& chips, int firstWave = kFirstWave, int waves = kInput1Wave - kFirstWave, const std::atomic<bool>* stop = nullptr);
WaveScan scanWaves(const RomManager&, const std::string& systemSet, const std::string& waveSet, const std::atomic<bool>* stop = nullptr);   // with the sets of kKnownRoms

std::string scanKey(const RomManager&);                                     // identifies the ROMs a result belongs to; empty if the SR sets are not complete

// ---- the building blocks, public for the tests and the command line tool
struct Encoding { std::string rom, format; double noise = 0; };              // noise: median log2 of the third-difference energy relative to white noise; lower is smoother
std::vector<Encoding> rankEncodings(const std::vector<RomFile>& chips);      // best first
bool assembleRom(const std::vector<RomFile>&, const std::string& spec, std::vector<uint8_t>& out, std::string& error);
double measurePeriod(const std::vector<float>& x, int loopStart, int loopEnd);   // samples per cycle, 0 if the loop has no clear pitch
}
