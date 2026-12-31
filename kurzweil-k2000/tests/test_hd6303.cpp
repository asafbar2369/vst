#include "check.h"
#include "fx/hd6303.h"
#include "hobbes_ref.h"

namespace {

struct Bench {
    std::vector<uint8_t> m = std::vector<uint8_t>(0x10000, 1);  // NOPs
    k2::Hd6303 c;
    std::vector<int> log;
    Bench() {
        c.read = [this](uint16_t a) { return m[a]; };
        c.write = [this](uint16_t a, uint8_t v) {
            m[a] = v;
            log.push_back(a);
            log.push_back(v);
        };
        vector(0xFFFE, 0x1000);
        c.reset();
        c.regs.sp = 0x0FF0;
    }
    void vector(int at, int to) {
        m[size_t(at)] = uint8_t(to >> 8);
        m[size_t(at + 1)] = uint8_t(to);
    }
    void code(std::initializer_list<int> bytes, size_t at = 0x1000) {
        for (int b : bytes) m[at++] = uint8_t(b);
    }
    int cycles(std::initializer_list<int> bytes) {
        code(bytes);
        c.regs.pc = 0x1000;
        return c.step();
    }
};

}  // namespace

TEST(hd6303_matches_python) {
    const auto byte = [](Draws& d) { return d.next() >> 16 & 0xFF; };
    std::vector<bool> known(256, true);
    for (int o : {0, 2, 3, 0x12, 0x13, 0x14, 0x15, 0x1A, 0x1C, 0x1D, 0x1E, 0x1F, 0x3E, 0x3F, 0x87, 0x8F, 0xC7, 0xCD, 0xCF, 0x41, 0x42,
                  0x45, 0x4B, 0x4E, 0x51, 0x52, 0x55, 0x5B, 0x5E})
        known[size_t(o)] = false;
    Draws fill;
    std::vector<uint8_t> memory(0x10000);
    for (uint8_t& v : memory) v = uint8_t(byte(fill));
    const auto cases = refCases("cpu", "fx_ref.txt");
    CHECK_EQ(cases.size(), 300);
    for (const RefCase& ref : cases) {
        Bench t;
        t.m = memory;
        Draws d{ref.a};
        const auto word = [&] {
            const int high = byte(d);
            return uint16_t(high << 8 | byte(d));
        };
        auto& r = t.c.regs;
        r.a = uint8_t(byte(d));
        r.b = uint8_t(byte(d));
        r.cc = uint8_t(byte(d) | 0xC0);
        r.x = word();
        r.sp = word();
        r.pc = word();
        for (int i = 0; i < 64; ++i) {
            int o = byte(d);
            while (!known[size_t(o)]) o = byte(d);
            t.m[r.pc] = uint8_t(o);
            t.c.step();
            for (int v : {int(r.a), int(r.b), int(r.cc), int(r.x), int(r.sp), int(r.pc)}) t.log.push_back(v);
        }
        Fnv h;
        for (int v : t.log) h.add(v);
        CHECK_EQ(h.h, ref.hash);
    }
}

TEST(hd6303_cycles) {
    Bench t;
    CHECK_EQ(t.cycles({0x01}), 1);              // NOP
    CHECK_EQ(t.cycles({0x86, 5}), 2);           // LDAA #
    CHECK_EQ(t.cycles({0x3D}), 7);              // MUL
    CHECK_EQ(t.cycles({0x27, 0}), 3);           // BEQ, taken or not
    CHECK_EQ(t.cycles({0x71, 0xFF, 0x80}), 6);  // AIM direct
    CHECK_EQ(t.cycles({0xED, 0}), 5);           // STD indexed
    CHECK_EQ(t.cycles({0xBD, 0x10, 0}), 6);     // JSR extended
    CHECK_EQ(t.cycles({0x3B}), 10);             // RTI
    t.c.regs.cc = 0xC0;
    t.vector(0xFFF8, 0x2000);
    t.c.irq(true);
    CHECK_EQ(t.c.step(), 12);
    CHECK_EQ(t.c.regs.pc, 0x2000);
    CHECK(t.c.regs.cc & 0x10);
    CHECK_EQ(t.c.step(), 1);                    // masked now
}

TEST(hd6303_timer) {
    Bench t;
    t.vector(0xFFF4, 0x2000);
    t.code({0x86, 0x08, 0x97, 0x08, 0xCC, 0x40, 0x00, 0xDD, 0x0B, 0x0E});  // enable, compare at $4000, CLI; then NOPs
    t.code({0x96, 0x08, 0xDC, 0x0B, 0xDD, 0x0B, 0x3B}, 0x2000);            // read the flag, write the same time again, RTI
    std::vector<int64_t> at;
    for (int64_t now = 0; now < 5 * 65536;) {
        const bool inside = t.c.regs.pc >= 0x2000;
        now += t.c.step();
        if (!inside && t.c.regs.pc == 0x2000) at.push_back(now);
        else if (!inside && t.c.regs.pc > 0x1F00) t.c.regs.pc = 0x1010;
    }
    CHECK_EQ(at.size(), 5);
    if (at.size() != 5) return;
    CHECK(at[0] >= 0x4000 && at[0] < 0x4020);
    for (size_t i = 1; i < at.size(); ++i) CHECK(std::abs(at[i] - at[i - 1] - 65536) < 8);
}

TEST(hd6303_serial) {
    Bench t;
    t.vector(0xFFF0, 0x2000);
    CHECK(!t.c.listening());
    t.code({0x86, 0x18, 0x97, 0x11, 0x0E});             // receiver and its interrupt on, CLI
    t.code({0x96, 0x11, 0x96, 0x12, 0x97, 0x80, 0x3B}, 0x2000);
    for (int i = 0; i < 3; ++i) t.c.step();
    CHECK(t.c.listening());
    CHECK(t.c.receive(0x5A));
    CHECK(!t.c.receive(0xA5));
    t.c.step();
    CHECK_EQ(t.c.regs.pc, 0x2000);
    for (int i = 0; i < 3; ++i) t.c.step();
    CHECK_EQ(t.m[0x80], 0x5A);
    CHECK(t.c.receive(0xA5));
}

TEST(hd6303_sleep_and_trap) {
    Bench t;
    t.vector(0xFFF8, 0x2000);
    t.vector(0xFFEE, 0x3000);
    t.code({0x0E, 0x1A, 0x01, 0x00});  // CLI, SLP, NOP, undefined
    t.code({0x3B}, 0x2000);
    for (int i = 0; i < 10; ++i) t.c.step();
    CHECK_EQ(t.c.regs.pc, 0x1002);
    t.c.irq(true);
    t.c.step();
    CHECK_EQ(t.c.regs.pc, 0x2000);
    t.c.irq(false);
    t.c.step();
    t.c.step();
    CHECK_EQ(t.c.regs.pc, 0x1003);
    t.c.step();
    CHECK_EQ(t.c.regs.pc, 0x3000);
}
