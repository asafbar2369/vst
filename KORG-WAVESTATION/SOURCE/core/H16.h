// Interpreter for the Hitachi H16 (HD641016), the Wavestation's main processor. It runs firmware that you supply: as an analysis tool, to see which
// chip registers it writes and with what, and in the plug-in as the controller of the effects chip (ChipEffects). It has no model of other chips.
// Written from Hitachi's HD641016 user's manual (1989); the instruction encodings agree with MAME's disassembler. No timing: one step is one
// instruction. Not covered: ring banks, the bit field moves and decimal arithmetic, which stop the run with a message.
#pragma once
#include "Roms.h"
#include <map>
namespace ws {
class H16 {
public:
    enum class Stop : uint8_t { None, Steps, Sleep, Illegal, Unsupported, Loop };
    struct Access { uint32_t reads = 0, writes = 0, firstPc = 0, last = 0; int size = 0; };       // per address outside the ROM
    struct Write { uint64_t step; uint32_t pc, address, value; int size; };
    explicit H16(const MemoryRegion& rom);
    void reset();                                                                                // takes SSP and PC from the vectors at 0 and 4 of the ROM image
    Stop run(uint64_t steps);                                                                    // Loop: a branch to itself with interrupts off
    void interrupt(int vector, int level);                                                       // taken before the next step if the level is above the mask
    uint32_t reg(int n) const, read(uint32_t a, int size) const; void setReg(int n, uint32_t v), write(uint32_t a, uint32_t v, int size); void patchRom(uint32_t offset, uint8_t v) { mem[(romBase + offset) & 0xFFFFFF] = v; }
    std::map<uint32_t, uint32_t> force;                                                          // byte address -> value that reads always give (status bits of missing chips)
    std::map<uint32_t, Access> io; std::vector<Write> log; uint32_t logFrom = 1, logTo = 0; bool trace = true;  // trace: fill io, which allocates
       // log: every write inside logFrom..logTo
    uint32_t pc = 0, lastPc = 0, cbnr = 0, ebr = 0, rbr = 0xFFF800, ibr = 0xFF0000, bsp = 0; uint16_t sr = 0x2700; uint8_t gbnr = 0, bmr = 0xA4, vbnr = 0; uint64_t steps = 0; std::string message;
private:
    struct Ea { int kind = 0, n = 0; uint32_t a = 0; };                                          // 0 memory, 1 register, 2 immediate (value in a), 3 invalid
    uint32_t fetch(int size); uint32_t load(uint32_t a, int size); void store(uint32_t a, uint32_t v, int size); uint32_t regAddress(int n) const;
    Ea ea(uint8_t byte, int size); uint32_t get(const Ea&, int size); void put(const Ea&, uint32_t v, int size); bool cond(int c) const;
    uint32_t alu(int op, uint32_t d, uint32_t s, int size, bool x = false); void nz(uint32_t v, int size); uint32_t shift(int type, uint32_t v, int count, int size);
    void push(uint32_t v, int size), trap(int vector); uint32_t pop(int size); Stop step(); Stop fail(Stop, const std::string&); uint32_t branch(int size);
    std::vector<uint8_t> mem; uint32_t romBase = 0, romEnd = 0, ssp = 0, instruction = 0; int pending = -1, pendingLevel = 0;
};
}
