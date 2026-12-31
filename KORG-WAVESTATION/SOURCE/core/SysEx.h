// Korg Wavestation SysEx (device ID 28h): bulk dumps, requests and replies. Layout from the A/D Reference Guide, appendix A4.
#pragma once
#include "Model.h"
#include <span>
namespace ws {
struct SysexReport {
    int messages = 0, patches = 0, performances = 0, seqBlocks = 0, multisets = 0, scales = 0, ignored = 0, badChecksum = 0, malformed = 0;
    int lastBank = -1; std::vector<std::string> log;
    bool changed() const { return patches + performances + seqBlocks + multisets + scales > 0; }
};
int wireBankToSlot(int wire); int slotToWireBank(int slot);
std::vector<uint8_t> nibblise(std::span<const uint8_t>); std::vector<uint8_t> denibblise(std::span<const uint8_t>);
uint8_t sysexChecksum(std::span<const uint8_t> nibbles);
// Applies one complete message (F0..F7). targetBank >= 0 redirects bank data to another slot.
void applySysex(Library&, std::span<const uint8_t> msg, SysexReport&, int targetBank = -1);
// Applies every message of a .syx file (or a stream with other data between messages).
SysexReport importSysex(Library&, std::span<const uint8_t> file, int targetBank = -1);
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
