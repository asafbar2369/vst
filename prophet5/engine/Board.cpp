// SPDX-License-Identifier: AGPL-3.0-only
#include "Board.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace p5 {

Board::Board()
{
    z80_init (&cpu);
    cpu.userdata = this;
    cpu.read_byte = &Board::readByte;
    cpu.write_byte = &Board::writeByte;
    cpu.port_in = &Board::portIn;
    cpu.port_out = &Board::portOut;
}

void Board::loadRom (const RomSet& r)
{
    romLoaded = r.valid;
    rom = r.data;
}

void Board::powerOn (bool clearNvram)
{
    const State old = s;
    s = State();
    s.nvram = old.nvram;
    if (clearNvram) s.nvram.fill (0);
    s.pots = old.pots;
    s.matrix = old.matrix;
    s.recordEnable = old.recordEnable;
    s.releasePedal = old.releasePedal;
    s.seqCvIn = old.seqCvIn;
    s.testPoints = old.testPoints;
    ctl = AnalogControl();
    evHead = evTail = 0;
    ledTime = ledWindow = 0;
    for (auto& row : ledOn) for (auto& c : row) c = 0;
    reset();
}

void Board::reset()
{
    auto* user = cpu.userdata;
    auto rb = cpu.read_byte; auto wb = cpu.write_byte; auto pi = cpu.port_in; auto po = cpu.port_out;
    z80_init (&cpu);
    cpu.userdata = user; cpu.read_byte = rb; cpu.write_byte = wb; cpu.port_in = pi; cpu.port_out = po;
    cpuCycBase = uint32_t (cpu.cyc);
    writeMisc (0);
    updateDac();
    updateVmux();
}

uint64_t Board::ioTime() const { return s.cycles + uint32_t (uint32_t (cpu.cyc) - cpuCycBase); }

void Board::queueComparator (uint64_t cycle, bool level)
{
    const int next = (evHead + 1) % kMaxEvents;
    if (next == evTail) return;
    events[evHead] = { cycle, level };
    evHead = next;
}

void Board::runUntil (uint64_t target)
{
    if (! romLoaded)
    {
        s.cycles = std::max (s.cycles, target);
        evTail = evHead;
        return;
    }
    while (s.cycles < target)
    {
        while (evTail != evHead && events[evTail].cycle <= s.cycles)
        {
            const auto e = events[evTail];
            evTail = (evTail + 1) % kMaxEvents;
            comparatorEdge (e.cycle, e.level);
        }
        if (s.cycles >= s.gateIrqAt) { s.irq = true; s.gateIrqAt = ~0ull; }
        // /INT is a level: it stays asserted until the firmware clears U330A.
        if (s.irq) { if (! cpu.int_pending) z80_gen_int (&cpu, 0xff); }
        else       cpu.int_pending = 0;

        z80_step (&cpu);
        const uint32_t d = uint32_t (uint32_t (cpu.cyc) - cpuCycBase);
        cpuCycBase = uint32_t (cpu.cyc);
        s.cycles += d ? d : 1;
    }
}

// ---------------------------------------------------------------------------------------- memory

// Where V8.1, the only firmware accepted, copies a program to its edit buffer.
static constexpr uint16_t kRecallCopy = 0x7d7;

uint8_t Board::readByte (void* u, uint16_t addr)
{
    auto& b = *static_cast<Board*> (u);
    const uint16_t a = addr & 0x1fff; // A13 and A14 are not connected, A15 only matters for writes
    if (a < 0x0c00) return b.rom[a];
    if (a < 0x1000)
    {
        if ((b.cpu.pc & 0x1fff) == kRecallCopy)
        {
            const int at = a - 0x0c00, i = at - b.lentSlot * 24;
            if (at % 24 == 0) ++b.recallCount;
            if (b.lentSlot >= 0 && i >= 0 && i < 24) { b.versionSlot = kLent; return b.lent[size_t (i)]; }
            if (b.recallVersion && at < 960 && std::memcmp (&b.s.nvram[size_t (at / 24 * 24)], &b.slotOriginal[size_t (at / 24 * 24)], 24) == 0) { b.versionSlot = at / 24; return b.slotInstead[size_t (at)]; }
            b.versionSlot = -1;
        }
        return b.s.nvram[a - 0x0c00];
    }
    if (a < 0x1400) return b.s.ram[a - 0x1000];
    if (a >= 0x1800 && a < 0x1c00)
    {
        b.syncPit();
        const int r = a & 3;
        return r == 3 ? 0xff : b.s.pit[r].readData();
    }
    return 0xff;
}

void Board::writeByte (void* u, uint16_t addr, uint8_t v)
{
    auto& b = *static_cast<Board*> (u);
    const uint16_t a = addr & 0x1fff;
    if (a >= 0x0c00 && a < 0x1000)
    {
        // U320C passes /WR to the program memory only with A15 high and RECORD enabled.
        if ((addr & 0x8000) && b.s.recordEnable && ! b.guarded) b.s.nvram[a - 0x0c00] = v;
    }
    else if (a >= 0x1000 && a < 0x1400) b.s.ram[a - 0x1000] = v;
    else if (a >= 0x1800 && a < 0x1c00) b.pitWrite (a & 3, v);
}

// ------------------------------------------------------------------------------------------- I/O

uint8_t Board::portIn (z80* z, uint8_t port)
{
    auto& b = *static_cast<Board*> (z->userdata);
    auto& s = b.s;
    uint8_t r = 0xff;
    // Input decoding is one address line per port (U310).
    if (port & 1) r &= s.matrix[s.switchRow];
    if (port & 2)
    {
        b.syncPit();
        uint8_t m = 0;
        m |= s.cassIn ? 1 : 0;
        m |= s.releasePedal ? 0 : 2;   // the footswitch shorts a pulled-up line
        m |= s.tuneNq ? 4 : 0;
        m |= s.gateInConnected ? 8 : 0;
        m |= s.recordEnable ? 16 : 0;
        m |= s.pit[0].out ? 32 : 0;
        r &= m;
    }
    if (port & 4)
    {
        // Window comparator U365C/D: the reference +/- 34 mV.
        uint8_t a = 0;
        if (s.vmux < s.vref - 0.034) a |= 1;
        if (s.vmux > s.vref + 0.034) a |= 2;
        if (s.testPoints & 0x02) a |= 4;  // TP301, VCO scale trim
        if (s.testPoints & 0x10) a |= 8;  // TP304
        if (s.testPoints & 0x40) a |= 32; // TP306
        r &= a;
    }
    if (b.trace) b.trace (b.traceUser, b.ioTime(), port, r, false);
    return r;
}

void Board::portOut (z80* z, uint8_t port, uint8_t v)
{
    auto& b = *static_cast<Board*> (z->userdata);
    auto& s = b.s;
    ++b.ioWrites;
    if (b.trace) b.trace (b.traceUser, b.ioTime(), port, v, true);
    const uint8_t p = port & 0x3f;
    if (p < 0x30)
    {
        switch (p >> 3)
        {
            case 0: b.accountLeds(); s.ledRows = v; break;
            case 1: b.accountLeds(); s.ledCols = v & 0x7f; break;
            case 2: s.switchRow = v & 15; break;
            case 3: s.potAbc = v & 7; s.potInh = (v >> 3) & 7; b.updateVmux(); break;
            case 4: b.writeMisc (v); break;
            case 5: // CLEAR INT: resets U330A, sets U330B (voice 5's external gate)
                s.irq = false;
                s.extGate5 = s.gateIn;
                b.updateGates();
                break;
        }
        return;
    }
    switch (((p >> 1) & 4) | (p & 3)) // A3, A1, A0
    {
        case 0: b.ctl.prog0 = v & 0x7f; ++b.ctl.revision; break;
        case 1: b.ctl.prog1 = v & 0x7f; ++b.ctl.revision; break;
        case 2: b.ctl.prog2 = v & 0x3f; ++b.ctl.revision; break;
        case 3: s.muxAbc = v & 7; b.updateSh(); b.tuneControl (v); break;
        case 4: s.shInh = v & 0x1f; s.seqCvEnabled = (v & 0x20) != 0; b.updateSh(); b.updateVmux(); break;
        case 5: b.ctl.gates = uint8_t ((b.ctl.gates & 0x10) | (v & 0x2f)); s.bits = uint8_t ((s.bits & 0x7f) | ((v & 0x10) ? 0x80 : 0)); b.updateGates(); break;
        case 6: s.dacLatch = uint16_t ((s.dacLatch & 0x3f80) | (v & 0x7f)); b.updateDac(); break;
        case 7: s.dacLatch = uint16_t (((v & 0x7f) << 7) | (s.dacLatch & 0x7f)); b.updateDac(); break;
    }
}

void Board::updateGates()
{
    const bool latch5 = (s.bits & 0x80) != 0;
    ctl.gates = uint8_t ((ctl.gates & 0x2f) | ((latch5 || s.extGate5) ? 0x10 : 0));
}

void Board::setGateInput (bool connected, bool high)
{
    s.gateInConnected = connected;
    high = high && connected;
    if (high == s.gateIn) return;
    s.gateIn = high;
    if (high)
        // R311 100K into C316 .02 uF, tripping the 4049 at half the supply.
        s.gateIrqAt = s.cycles + uint64_t (100e3 * 0.02e-6 * 0.693147 * kCpuClock);
    else { s.gateIrqAt = ~0ull; s.extGate5 = false; updateGates(); }
}

// ------------------------------------------------------------------------------ DAC, ADC and S/H

double Board::dacVolts (uint16_t latch14)
{
    // DAC71-CSB-I: complementary straight binary current output, 2 mA full scale nominal, into its
    // internal 5K plus R330 332 ohm. The latch is inverted by U343-U345, the two LSBs held high.
    constexpr double iFs = 1.99997e-3;
    const unsigned in = (unsigned (~latch14 & 0x3fff) << 2) | 3u;
    return iFs * double (0xffff - in) / 65535.0 * (5000.0 + 332.0);
}

void Board::updateDac()
{
    s.vdac = dacVolts (s.dacLatch);
    // ADC GAIN (R334) is trimmed for exactly half the DAC's voltage: 20K / (18.2K + 1.8K + 20K).
    s.vref = s.vdac * 0.5;
    updateSh();
}

void Board::updateSh()
{
    for (int i = 0; i < 5; ++i)
        if (! ((s.shInh >> i) & 1))
        {
            auto& cv = ctl.cv[size_t (8 * i + s.muxAbc)];
            if (cv != s.vdac) { cv = s.vdac; ++ctl.revision; }
        }
}

void Board::updateVmux()
{
    double sum = 0;
    int n = 0;
    for (int m = 0; m < 3; ++m)
        if (! ((s.potInh >> m) & 1)) { sum += 5.0 * s.pots[size_t (8 * m + s.potAbc)]; ++n; }
    if (s.seqCvEnabled) { sum += s.seqCvIn * 0.5; ++n; } // SEQ SCALE and OFFSET trimmed: half the input
    if (n) s.vmux = sum / n; // 1K protection resistors average them; floating keeps its charge
}

void Board::setPot (int pot, double x)
{
    s.pots[size_t (pot)] = std::clamp (x, 0.0, 1.0);
    updateVmux();
}

void Board::setSwitch (int sw, bool pressed)
{
    auto& row = s.matrix[size_t (sw >> 3)];
    const uint8_t bit = uint8_t (1 << (sw & 7));
    row = uint8_t (pressed ? (row | bit) : (row & ~bit));
}

void Board::setKey (int key, bool pressed)
{
    if (key < 0 || key >= kKeys) return;
    setSwitch (64 + key, pressed);
}

void Board::allKeysUp() { for (size_t i = 8; i < 16; ++i) s.matrix[i] = 0; }

// --------------------------------------------------------------------- tuning counter and A-440

void Board::syncPit()
{
    const uint64_t t = ioTime();
    if (t > s.pitTime)
    {
        s.pit[1].clock (t - s.pitTime);
        s.pit[2].clock (t - s.pitTime);
        s.pitTime = t;
    }
}

void Board::pitWrite (int reg, uint8_t v)
{
    syncPit();
    if (reg == 3)
    {
        const int c = v >> 6;
        if (c == 3) return;
        const int rw = (v >> 4) & 3;
        if (rw == 0) s.pit[c].latchCount();
        else         s.pit[c].setMode ((v >> 1) & 7, uint8_t (rw));
    }
    else s.pit[reg].writeData (v);
    updatePit0Out();
}

void Board::updatePit0Out() { s.pit[2].setGate (! s.pit[0].out); } // inverted into gate 2

void Board::writeMisc (uint8_t v)
{
    syncPit();
    s.miscLatch = v & 0x3f;
    updateTuneFf (false);
    s.pit[0].setGate ((v & 0x10) != 0);
    s.pit[1].setGate ((v & 0x20) != 0);
    ctl.a440 = (v & 0x20) != 0;
    updatePit0Out();
}

void Board::updateTuneFf (bool clockEdge)
{
    // U322A, 7474: D from the latch, clocked by the comparator, asynchronous clear and preset.
    const bool clr = ! (s.miscLatch & 1), pre = ! (s.miscLatch & 2), d = (s.miscLatch & 8) != 0;
    bool q = s.tuneQ, nq = s.tuneNq;
    if (clr && pre)     { q = true;  nq = true; }
    else if (clr)       { q = false; nq = true; }
    else if (pre)       { q = true;  nq = false; }
    else if (clockEdge) { q = d; nq = ! d; }
    else if (q == nq)   { q = true; nq = false; }
    const bool fell = s.tuneNq && ! nq, rose = ! s.tuneNq && nq;
    s.tuneQ = q;
    s.tuneNq = nq;
    if (rose) s.pit[0].clockRise();
    if (fell) { s.pit[0].clock (1); updatePit0Out(); } // the 8253 counts falling edges
}

void Board::tuneControl (uint8_t v)
{
    ctl.tuning = ! (v & 8);
    const int abc = v & 7;
    int osc = -1;
    if (! (v & 0x10))                osc = abc;
    else if (! (v & 0x20) && abc < 2) osc = 8 + abc;
    if (osc == ctl.tuneOsc) return;
    ctl.tuneOsc = osc;
    evTail = evHead;
    syncPit();
    comparatorEdge (ioTime(), osc < 0);
}

void Board::comparatorEdge (uint64_t cycle, bool level)
{
    const bool rising = level && ! s.comparator;
    s.comparator = level;
    if (! rising) return;
    if (cycle > s.pitTime) // bring the counters to the edge's own time
    {
        s.pit[1].clock (cycle - s.pitTime);
        s.pit[2].clock (cycle - s.pitTime);
        s.pitTime = cycle;
    }
    updateTuneFf (true);
}

bool Board::a440Level()
{
    syncPit();
    return s.pit[1].out;
}

// ------------------------------------------------------------------------------------------ LEDs

void Board::accountLeds()
{
    const uint64_t t = ioTime();
    const uint64_t d = t - ledTime;
    if (s.ledRows && s.ledCols)
        for (int r = 0; r < 8; ++r)
            if ((s.ledRows >> r) & 1)
                for (int c = 0; c < 7; ++c)
                    if ((s.ledCols >> c) & 1) ledOn[r][c] += d;
    ledWindow += d;
    ledTime = t;
}

void Board::readLeds (float (&duty)[8][7])
{
    accountLeds();
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 7; ++c)
        {
            duty[r][c] = ledWindow ? float (double (ledOn[r][c]) / double (ledWindow)) : 0.0f;
            ledOn[r][c] = 0;
        }
    ledWindow = 0;
}

// ----------------------------------------------------------------------------------------- state

Board::State Board::save()
{
    syncPit();
    State o = s;
    o.control = ctl;
    o.pc = cpu.pc; o.sp = cpu.sp; o.ix = cpu.ix; o.iy = cpu.iy; o.wz = cpu.mem_ptr;
    const uint8_t m[7] = { cpu.a, cpu.b, cpu.c, cpu.d, cpu.e, cpu.h, cpu.l };
    const uint8_t a[8] = { cpu.a_, cpu.b_, cpu.c_, cpu.d_, cpu.e_, cpu.h_, cpu.l_, cpu.f_ };
    std::copy (m, m + 7, o.main);
    std::copy (a, a + 8, o.alt);
    o.flags = uint8_t ((cpu.sf << 7) | (cpu.zf << 6) | (cpu.yf << 5) | (cpu.hf << 4) | (cpu.xf << 3) | (cpu.pf << 2) | (cpu.nf << 1) | int (cpu.cf));
    o.i = cpu.i; o.r = cpu.r; o.iffDelay = cpu.iff_delay; o.im = cpu.interrupt_mode; o.intData = cpu.int_data;
    // bit 7 is voice 5's gate latch
    o.bits = uint8_t ((s.bits & 0x80) | (cpu.iff1 << 0) | (cpu.iff2 << 1) | (cpu.halted << 2) | (cpu.int_pending << 3));
    return o;
}

void Board::restore (const State& o)
{
    s = o;
    ctl = o.control;
    cpu.pc = o.pc; cpu.sp = o.sp; cpu.ix = o.ix; cpu.iy = o.iy; cpu.mem_ptr = o.wz;
    cpu.a = o.main[0]; cpu.b = o.main[1]; cpu.c = o.main[2]; cpu.d = o.main[3]; cpu.e = o.main[4]; cpu.h = o.main[5]; cpu.l = o.main[6];
    cpu.a_ = o.alt[0]; cpu.b_ = o.alt[1]; cpu.c_ = o.alt[2]; cpu.d_ = o.alt[3]; cpu.e_ = o.alt[4]; cpu.h_ = o.alt[5]; cpu.l_ = o.alt[6]; cpu.f_ = o.alt[7];
    cpu.sf = (o.flags >> 7) & 1; cpu.zf = (o.flags >> 6) & 1; cpu.yf = (o.flags >> 5) & 1; cpu.hf = (o.flags >> 4) & 1;
    cpu.xf = (o.flags >> 3) & 1; cpu.pf = (o.flags >> 2) & 1; cpu.nf = (o.flags >> 1) & 1; cpu.cf = o.flags & 1;
    cpu.i = o.i; cpu.r = o.r; cpu.iff_delay = o.iffDelay; cpu.interrupt_mode = o.im; cpu.int_data = o.intData;
    cpu.iff1 = o.bits & 1; cpu.iff2 = (o.bits >> 1) & 1; cpu.halted = (o.bits >> 2) & 1; cpu.int_pending = (o.bits >> 3) & 1;
    cpuCycBase = uint32_t (cpu.cyc);
    evHead = evTail = 0;
    ledTime = s.cycles;
    ledWindow = 0;
    for (auto& row : ledOn) for (auto& c : row) c = 0;
}

} // namespace p5
