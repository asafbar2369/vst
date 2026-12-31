#pragma once
// A machine that needs no Kurzweil ROM: images written for these tests. The 68000 waits in a loop, the test sets the registers
// that the OS would set, and the microcode is one routine of our own that passes its input on.
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "k2/machine.h"

struct TestRom {
    static constexpr int kPeriod = 48;  // words of the sine in the sample ROM: 1 kHz at the rate 1.0

    static k2::Roms roms() {
        k2::Roms r{std::vector<uint8_t>(0x80000), std::vector<uint8_t>(0x80000), std::vector<uint8_t>(0x20000),
                   std::vector<uint8_t>(0x20000), std::vector<uint8_t>(1024), {}, std::vector<uint8_t>(0x10000), {}, {}};
        for (auto& v : r.pcm) v.resize(0x100000);
        const auto word = [&](size_t a, int v) { r.engHi[a / 2] = uint8_t(v >> 8), r.engLo[a / 2] = uint8_t(v); };
        word(0, 0x0014), word(2, 0x0000);  // the stack
        word(4, 0x0000), word(6, 0x0400);  // the program: BRA.S to itself
        word(0x400, 0x60FE);
        r.fx[0xFFFE] = 0xE0;                    // the effects unit's: BRA to itself at $E000
        r.fx[0xE000] = 0x20, r.fx[0xE001] = 0xFE;
        return r;
    }
    static std::vector<uint8_t> ram() { return std::vector<uint8_t>(0x42000); }

    // Routine 1 of both chips: out = in. The others write nothing.
    static void microcode(k2::Machine& m) {
        for (uint32_t base : {0x600000u, 0x680000u}) {
            m.write16(base + 0x300, 0);
            m.write16(base + 0x410, 1 << 6 | 2 << 8);  // a = in, b = 0
            m.write16(base + 0x412, 3 << 6);           // out = a + b
        }
    }
    // Voice n plays the words `at` to `at + length - 1` of the sample RAM over and over, into a pair (0 to 3) at half scale.
    static void start(k2::Machine& m, int n, uint32_t at, uint32_t length, int pair, int rate = 0x8000) {
        const uint32_t row = uint32_t(n) * 32, in = uint32_t(n) % 3 * 2;
        // Rows: through chip 1 twice, then chip 2 twice, each on the bus that the one before wrote; heard from the last.
        const auto config = [](uint32_t from, uint32_t to) { return uint16_t(1 << 10 | from << 4 | to << 1); };
        m.write16(0x600000 + row + 4, config(in, 1));
        m.write16(0x600000 + row + 20, config(in, 1));
        m.write16(0x680000 + row + 4, config(1, 3));
        m.write16(0x680000 + row + 20, config(6, 5));
        m.write16(0x680000 + row + 22, uint16_t(pair << 7 | 0x48));
        const auto address = [&](uint32_t o, uint32_t a) { m.write16(0x5F0000 + row + o, uint16_t(a >> 16)), m.write16(0x5F0000 + row + o + 2, uint16_t(a)); };
        m.write16(0x5F0000 + row + 0x16, 0);
        m.write16(0x5F0000 + row + 0x12, uint16_t(rate));
        address(0, kRam + at);
        address(4, kRam + at + length - 1);
        address(8, kRam + at);
        m.write16(0x5F0000 + row + 0x16, 1);
    }
    static void stop(k2::Machine& m, int n) { m.write16(0x5F0000 + uint32_t(n) * 32 + 0x16, 0); }
    static std::vector<int16_t> sine(double level = 1) {
        std::vector<int16_t> v(kPeriod * 100);
        for (size_t i = 0; i < v.size(); ++i) v[i] = int16_t(std::lround(level * 32000 * std::sin(2 * 3.14159265358979323846 * double(i) / kPeriod)));
        return v;
    }
    static constexpr uint32_t kRam = 0x2000000;
};
