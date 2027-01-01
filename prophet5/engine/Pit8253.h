// Intel 8253 programmable interval timer (U315), the modes the Prophet-5 uses it in and the rest
// of the common ones. Counters 1 and 2 are clocked by the 2.5 MHz CPU clock and advanced lazily;
// counter 0 is clocked edge by edge from the tuning flip-flop.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstdint>

namespace p5 {

struct PitCounter
{
    uint8_t  mode = 0;
    uint8_t  rw = 3;          // 1 LSB, 2 MSB, 3 LSB then MSB
    bool     writeHi = false; // next byte written is the MSB
    bool     readHi = false;
    bool     latched = false;
    uint8_t  latchBytesLeft = 0;
    uint16_t latch = 0;
    uint16_t reload = 0;
    uint8_t  pendingLo = 0;
    uint32_t count = 0;       // 0 is 65536 when freshly loaded
    bool     loaded = false;  // a count has been written since the mode
    bool     loadPending = false;
    bool     trigger = false; // gate rose (modes 1, 5); seen at the clock's next rising edge
    bool     running = false;
    bool     gate = true;
    bool     out = true;

    static uint32_t full (uint16_t r) { return r == 0 ? 0x10000u : r; }

    void setMode (uint8_t m, uint8_t rwBits)
    {
        mode = m > 5 ? uint8_t (m - 4) : m;
        rw = rwBits;
        writeHi = rw == 2;
        readHi = rw == 2;
        latched = false;
        loaded = loadPending = trigger = running = false;
        out = mode != 0;
    }

    void writeData (uint8_t d)
    {
        uint16_t v;
        if (rw == 1)            v = d;
        else if (rw == 2)       v = uint16_t (d << 8);
        else if (! writeHi)
        {
            pendingLo = d;
            writeHi = true;
            if (mode == 0) { running = false; out = false; } // first byte stops counting
            return;
        }
        else { v = uint16_t (pendingLo | (d << 8)); writeHi = false; }

        reload = v;
        loaded = true;
        switch (mode)
        {
            case 0: out = false; loadPending = true; break;
            case 2: case 3: if (! running) loadPending = true; break; // else at the next period
            case 4: loadPending = true; break;
            default: break; // 1 and 5 wait for the gate
        }
    }

    uint8_t readData()
    {
        const uint16_t v = latched ? latch : uint16_t (count);
        uint8_t r;
        if (rw == 1)      r = uint8_t (v);
        else if (rw == 2) r = uint8_t (v >> 8);
        else { r = readHi ? uint8_t (v >> 8) : uint8_t (v); readHi = ! readHi; }
        if (latched && --latchBytesLeft == 0) latched = false;
        return r;
    }

    void latchCount()
    {
        if (latched) return;
        latch = uint16_t (count);
        latched = true;
        latchBytesLeft = rw == 3 ? 2 : 1;
    }

    void setGate (bool g)
    {
        if (g == gate) return;
        gate = g;
        if (g)
        {
            if ((mode == 1 || mode == 5) && loaded) trigger = true;
            if ((mode == 2 || mode == 3) && loaded) loadPending = true;
        }
        else if (mode == 2 || mode == 3) { out = true; running = false; }
    }

    // The clock went high: the chip samples its gate trigger. The firmware relies on this: it
    // pulses the tuning flip-flop after raising gate 0, so that the one-shot starts on an edge of
    // the oscillator and not on that pulse.
    void clockRise() { if (trigger) { trigger = false; loadPending = true; } }

    // n clock pulses (falling edges).
    void clock (uint64_t n)
    {
        if (n > 1) clockRise();
        while (n > 0)
        {
            if (loadPending)
            {
                if ((mode == 2 || mode == 3) && ! gate) return;
                loadPending = false;
                running = true;
                count = full (reload);
                if (mode == 1) out = false;
                --n;
                continue;
            }
            if (! running) return;

            switch (mode)
            {
                case 0: case 4:
                {
                    if (! gate) return;
                    if (! out && n >= count && count > 0) { n -= count; count = 0; out = true; }
                    else { count = uint32_t ((uint64_t (count) + 0x10000u - (n & 0xffff)) & 0xffff); n = 0; }
                    break;
                }
                case 1: case 5:
                {
                    if (! out && n >= count && count > 0) { n -= count; count = 0; out = true; }
                    else { count = uint32_t ((uint64_t (count) + 0x10000u - (n & 0xffff)) & 0xffff); n = 0; }
                    break;
                }
                case 2:
                {
                    if (! gate) return;
                    if (n >= count) { n -= count; count = full (reload); out = true; }
                    else { count -= uint32_t (n); n = 0; out = count != 1; }
                    break;
                }
                default: // 3: square wave, `count` holds the clocks left in this half period
                {
                    if (! gate) return;
                    const uint32_t hi = (full (reload) + 1) / 2;
                    if (count > hi) count = hi;
                    if (n >= count) { n -= count; out = ! out; count = out ? hi : full (reload) / 2; if (count == 0) count = 1; }
                    else { count -= uint32_t (n); n = 0; }
                    break;
                }
            }
        }
    }
};

} // namespace p5
