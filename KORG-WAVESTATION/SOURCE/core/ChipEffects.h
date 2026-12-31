// The effects of the instrument as it makes them: the user's own SR operating system (v1.15, both ROMs, identified by checksum) runs on the H16
// interpreter and does what it does in the SR - it builds the program of the effects chip from a performance's effect block, fades it in and
// out, and moves it with the modulation sources - and a model of the chip (MB87405, decoded by Lemus) runs that program sample by sample.
// Without the ROMs the behavioural effects of Effects.h are used. Only the effects are taken from the interpreter: no notes are sent to it.
#pragma once
#include "../third_party/lemus/mde.h"
#include "Effects.h"
#include "H16.h"
namespace ws {
class ChipEffects {
public:
    // Starts the operating system (about 0.3 s) and checks that it answers with a complete program. Null and a reason if not.
    // The started system is kept for later instances.
    static std::unique_ptr<ChipEffects> create(const RomManager&, std::string& why);
    // The rest never allocates.
    void load(const uint8_t* block21);                              // the operating system fades the old effects out, loads, and fades in (about 0.12 s)
    void settle(); void silence() { chip.silence(); quiet = 0; }    // settle: lets a load and the glides of its mix (0.3 s and more) finish at once, before a new start
    void process(const float* const* bus, const FxMods&, float* const* out, int n, bool bypass);
    bool ok() const { return good; } int type(int slot) const { return int(cpu.read(0x37E8 + uint32_t(slot), 1)) - 2; } int programWords() const { return words; }
    const uint8_t* program() const { return &prog[0][0]; }          // 128 words of 6 bytes, as last written by the operating system
private:
    explicit ChipEffects(const MemoryRegion& rom); static std::unique_ptr<ChipEffects> start(const MemoryRegion&, std::string& why); ChipEffects(const ChipEffects&) = default;
    void tick(); void send(); void setSources(const FxMods&);
    H16 cpu; korgm1::Mde chip; std::array<uint8_t, 15> source{}; uint8_t next[kFxBlockSize]{}, current[kFxBlockSize]{}, port[8]{}, prog[128][6]{}, midi[8]{};
    bool good = true, waiting = false; int midiCount = 0, sinceLoad = 1000, half = 0, words = 0, quiet = 0; double clock = 0;
};
}
