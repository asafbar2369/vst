// Korg Wavestation SysEx (device ID 28h): bulk dumps, requests and replies. Layout from the A/D Reference Guide, appendix A4.
#pragma once
#include "Model.h"
#include <span>
namespace ws {
struct SysexReport {
    int messages = 0, patches = 0, performances = 0, seqBlocks = 0, multisets = 0, scales = 0, ignored = 0, badChecksum = 0, malformed = 0;
    int lastBank = -1, rebased = 0; bool skipped = false; std::vector<std::string> log;   // rebased: references of a bank to itself that followed it to another slot
    bool changed() const { return patches + performances + seqBlocks + multisets + scales > 0; }
};
int wireBankToSlot(int wire); int slotToWireBank(int slot);
std::vector<uint8_t> nibblise(std::span<const uint8_t>); std::vector<uint8_t> denibblise(std::span<const uint8_t>);
uint8_t sysexChecksum(std::span<const uint8_t> nibbles);
// Applies one complete message (F0..F7). targetBank >= 0 redirects bank data to another slot.
void applySysex(Library&, std::span<const uint8_t> msg, SysexReport&, int targetBank = -1);
// Applies every message of a .syx file (or a stream with other data between messages).
// A complete bank that goes to another slot than the one it was dumped from takes its references to itself along; all other references stay as they are.
SysexReport importSysex(Library&, std::span<const uint8_t> file, int targetBank = -1);
int completeBank(std::span<const uint8_t> file);              // the slot, if the file holds performances, patches and wave sequences of exactly one bank, else -1
int rebaseBank(Bank&, int from, int to);                     // returns the number of references changed
// A folder of files in one step. A name with "RAM3" sends a bank to RAM3: the old instruments have no such bank, so these files say RAM1. A bank that
// is only another copy of a ROM bank already present is skipped, so that it does not take the place of RAM1.
struct NamedData { std::string name; std::vector<uint8_t> data; };
struct FileReport { std::string name; SysexReport report; };
std::vector<FileReport> importLibrary(Library&, std::vector<NamedData>);
std::vector<uint8_t> dumpPatch(const Library&, int bank, int num, int channel = 0);
std::vector<uint8_t> dumpPerformance(const Library&, int bank, int num, int channel = 0);
std::vector<uint8_t> dumpAllPatches(const Library&, int bank, int channel = 0);
std::vector<uint8_t> dumpAllPerformances(const Library&, int bank, int channel = 0);
std::vector<uint8_t> dumpWaveSequences(const Library&, int bank, int channel = 0);
std::vector<uint8_t> dumpMultisets(const Library&, int channel = 0);
std::vector<uint8_t> dumpScales(const Library&, int channel = 0);
std::vector<uint8_t> dumpBank(const Library&, int bank, int channel = 0);
// The reply of the instrument to a request message, or empty.
std::vector<uint8_t> answerRequest(const Library&, std::span<const uint8_t> msg, int channel = 0);
}
