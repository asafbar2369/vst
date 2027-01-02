// The digital side of a Prophet-5 Rev 3.0 (PCB 2 control panel scanning and PCB 3 computer): the
// Z80 running the original firmware, its memory and I/O decoding, the DAC, the comparator ADC, the
// 8253 used for tuning and A-440, the program latches and the sample-and-hold demultiplexer.
//
// The memory map, I/O map, bit assignments and component values follow MAME's prophet5 driver
// (BSD-3-Clause, copyright m1macrophage), which was written from the Rev 3.0 technical manual.
// See docs/SOURCE_AUDIT.md.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Pit8253.h"
#include <array>
#include <cstddef>
#include <cstdint>

extern "C" {
#include "../third_party/z80/z80.h"
}

namespace p5 {

constexpr double kCpuClock = 2.5e6; // 5 MHz crystal divided by two in U325

enum Cv : int
{
    cvFiltAttack, cvFiltDecay, cvFiltSustain, cvFiltRelease,
    cvAmpAttack, cvAmpDecay, cvAmpSustain, cvAmpRelease,
    cvFiltCutoff, cvFiltEnvAmt, cvMixOscB, cvOscBPw, cvMixOscA, cvOscAPw, cvMixNoise, cvFiltResonance,
    cvGlide, cvLfoFreq, cvWmodSrcMix, cvPmodOscB, cvPmodEnvAmt, cvUnison, cvSeqOut, cvNc1,
    cvOsc1A, cvOsc1B, cvOsc2A, cvOsc2B, cvOsc3A, cvOsc3B, cvOsc4A, cvOsc4B,
    cvOsc5A, cvOsc5B, cvFilt1, cvFilt2, cvFilt3, cvFilt4, cvFilt5, cvNc2,
    cvCount
};

// The 24 scanned potentiometers, in multiplexer order.
enum Pot : int
{
    potGlide, potLfoFreq, potWmodSrcMix, potPmodOscB, potPmodFiltEnv, potOscAFreq, potOscBFreq, potOscBFine,
    potFiltCutoff, potFiltEnvAmt, potMixOscB, potOscBPw, potMixOscA, potOscAPw, potMixNoise, potFiltResonance,
    potFiltAttack, potFiltDecay, potFiltSustain, potFiltRelease, potAmpAttack, potAmpDecay, potAmpSustain, potAmpRelease,
    potCount
};

// Panel switches: row * 8 + bit in the scan matrix.
enum Switch : int
{
    swOscASqr = 0, swOscASaw, swOscASync, swOscBSaw, swOscBTri, swOscBSqr, swOscBKbd, swUnison,
    swPmodFreqA = 8, swPmodPwA, swPmodFilt, swLfoSaw, swLfoTri, swLfoSqr, swFiltKbd, swRelease,
    swWmodFreqA = 16, swWmodFreqB, swWmodPwA, swWmodPwB, swWmodFilt, swOscBLo,
    swPs1 = 24, swPs2, swPs3, swPs4, swPs5, swPs6, swPs7, swPs8,
    swRecord = 32, swBankSelect, swA440, swTune, swToCass, swFromCass, swPreset = 39
};
constexpr int kSwitchBits = 40;
constexpr int kKeys = 61;

// What the analog boards see: latched logic signals and sample-and-hold voltages.
struct AnalogControl
{
    std::array<double, cvCount> cv {};
    uint8_t prog0 = 0, prog1 = 0, prog2 = 0; // U335/U341A, U334/U341B, U333
    uint8_t gates = 0;                       // voices 1-5 in bits 0-4, SEQ TRIG OUT in bit 5
    bool    tuning = false;                  // pitch wheel, master tune and glide disconnected
    int     tuneOsc = -1;                    // oscillator (voice*2 + b) routed to the tuning comparator
    bool    a440 = false;                    // the tone's switch
    uint32_t revision = 0;                   // changes whenever a CV or a program latch does
};

// Which version of the firmware a set of ROM images is.
struct RomSet
{
    std::array<uint8_t, 0xc00> data {};
    bool valid = false;
};

class Board
{
public:
    Board();
    Board (const Board&) = delete;
    Board& operator= (const Board&) = delete;

    void loadRom (const RomSet&);
    bool hasRom() const { return romLoaded; }

    void powerOn (bool clearNvram);  // RAM scrambled state is not modelled: zeroed
    void reset();

    // Runs the CPU until `cycle` (in 2.5 MHz clocks since power-on).
    void runUntil (uint64_t cycle);
    uint64_t now() const { return s.cycles; }

    // The tuning comparator's output changed at `cycle` (must be in time order, for the interval
    // about to be run).
    void queueComparator (uint64_t cycle, bool level);

    // A440 tone: counter 1's output now.
    bool a440Level();

    // Panel and keyboard.
    void setPot (int pot, double normalized);
    void setSwitch (int sw, bool pressed);
    void setKey (int key, bool pressed);
    bool keyDown (int key) const { return (s.matrix[size_t (8 + key / 8)] >> (key % 8)) & 1; }
    void allKeysUp();
    void setRecordEnable (bool e)     { s.recordEnable = e; }
    void setReleaseFootswitch (bool pressed) { s.releasePedal = pressed; }
    void setGateInput (bool connected, bool high);
    void setSeqCvIn (double volts)    { s.seqCvIn = volts; updateVmux(); }
    void setTestPoints (uint8_t bits) { s.testPoints = bits; }
    void setCassetteIn (bool level)   { s.cassIn = level; }
    bool cassetteOut() const          { return (s.miscLatch & 4) != 0; }

    const AnalogControl& control() const { return ctl; }

    // LED duty since the last call, 0..1: [row][column]; column 5 is the bank digit, 6 the program
    // digit (rows 0-6 segments a-g).
    void readLeds (float (&duty)[8][7]);

    std::array<uint8_t, 0x400>& nvram() { return s.nvram; }

    // Presets beyond the 40 slots. The firmware recalls a program by copying its 24 bytes from the program
    // memory to its edit buffer. While a preset is lent to a slot, that copy reads the preset instead. The
    // memory itself is neither changed nor hidden from anything else (RECORD, cassette).
    using Program = std::array<uint8_t, 24>;
    void lend (int slot, const Program& p) { lent = p; lentSlot = slot; }
    void endLoan()                         { lentSlot = -1; }
    const Program& lentProgram() const     { return lent; }
    // The same for the 40 slots: while a slot still holds `original`, the copy reads `instead`.
    void setRecallVersion (const std::array<uint8_t, 0x400>& original, const std::array<uint8_t, 0x400>& instead) { slotOriginal = original; slotInstead = instead; }
    void useRecallVersion (bool on)        { recallVersion = on; }
    int  recalledVersion() const           { return versionSlot; } // the slot whose other version is playing, -1: the memory's own, kLent: what was lent
    static constexpr int kLent = -2;
    uint32_t recalls() const               { return recallCount; } // how often a program was copied to the edit buffer
    void setRecalledVersion (int slot)     { versionSlot = slot; }
    void protectMemory (bool p)            { guarded = p; } // no writes, whatever the firmware is doing
    const std::array<uint8_t, 0x400>& ram() const { return s.ram; }

    struct State
    {
        uint64_t cycles = 0;
        std::array<uint8_t, 0x400> ram {}, nvram {};
        std::array<uint8_t, 16> matrix {};  // switch rows 0-7, keys 8-15
        std::array<double, potCount> pots {};
        uint8_t ledRows = 0, ledCols = 0, switchRow = 0;
        uint8_t muxAbc = 0, shInh = 0x1f, potAbc = 0, potInh = 7, miscLatch = 0;
        bool seqCvEnabled = false, recordEnable = true, releasePedal = false;
        bool gateInConnected = false, gateIn = false, extGate5 = false, cassIn = true;
        uint64_t gateIrqAt = ~0ull;
        uint16_t dacLatch = 0;
        double vdac = 0, vmux = 0, vref = 0, seqCvIn = 0;
        uint8_t testPoints = 0;
        bool comparator = true, tuneQ = false, tuneNq = true;
        PitCounter pit[3];
        uint64_t pitTime = 0;
        bool irq = false;
        // CPU registers, packed (the Z80 struct holds pointers)
        uint16_t pc = 0, sp = 0, ix = 0, iy = 0, wz = 0;
        AnalogControl control;           // latched control lines and sample-and-hold voltages
        uint8_t main[7] {}, alt[8] {}, flags = 0, i = 0, r = 0, iffDelay = 0, im = 0, intData = 0, bits = 0;
    };
    // A plain copy of everything the board holds.
    State  save();
    void   restore (const State&);

    // The DAC and the ADC reference as trimmed by DAC GAIN and ADC GAIN.
    static double dacVolts (uint16_t latch14);

    uint64_t ioWrites = 0; // diagnostics
    uint8_t  halted() const { return cpu.halted; }
    uint16_t pc() const { return cpu.pc; }
    using Trace = void (*) (void* user, uint64_t cycle, uint8_t port, uint8_t value, bool write);
    void setTrace (Trace t, void* user) { trace = t; traceUser = user; }

private:
    static uint8_t readByte (void*, uint16_t);
    static void    writeByte (void*, uint16_t, uint8_t);
    static uint8_t portIn (z80*, uint8_t);
    static void    portOut (z80*, uint8_t, uint8_t);

    uint64_t ioTime() const;
    void syncPit();
    void pitWrite (int reg, uint8_t v);
    void updatePit0Out();
    void updateTuneFf (bool clockEdge);
    void writeMisc (uint8_t v);
    void updateDac();
    void updateSh();
    void updateVmux();
    void tuneControl (uint8_t v);
    void updateGates();
    void accountLeds();
    void comparatorEdge (uint64_t cycle, bool level);

    z80 cpu {};
    uint32_t cpuCycBase = 0;
    bool romLoaded = false, guarded = false;
    Program lent {};
    int  lentSlot = -1;
    std::array<uint8_t, 0x400> slotOriginal {}, slotInstead {};
    bool recallVersion = false;
    int  versionSlot = -1;
    uint32_t recallCount = 0;
    std::array<uint8_t, 0xc00> rom {};
    State s;
    AnalogControl ctl;

    struct CompEvent { uint64_t cycle; bool level; };
    static constexpr int kMaxEvents = 64;
    CompEvent events[kMaxEvents];
    int evHead = 0, evTail = 0;

    uint64_t ledTime = 0, ledWindow = 0;
    uint64_t ledOn[8][7] {};
    Trace trace = nullptr;
    void* traceUser = nullptr;
};

} // namespace p5
