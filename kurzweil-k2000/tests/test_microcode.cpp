#include "check.h"
#include "hobbes/microcode.h"
#include "hobbes_ref.h"

TEST(coefficient_unity_and_ends) {
    CHECK_EQ(k2::coefficient(0, 1 << 20), int64_t(1) << 20);
    CHECK_EQ(k2::coefficient(2048, 1 << 20), int64_t(2) << 20);
    CHECK_EQ(k2::coefficient(1024, 1 << 20), int64_t(3) << 19);
    CHECK_EQ(k2::unwrapCode(0x4000), -49152);
    CHECK_EQ(k2::coefficient(-49152, int64_t(1) << 30), int64_t(1) << 6);  // the smallest gain, 2^-24
}

TEST(microcode_matches_python) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    const auto rom = romMicrocode(roms);
    const auto cases = refCases("row");
    CHECK_EQ(cases.size(), 256);
    for (const RefCase& c : cases) {
        k2::Step prog[8];
        for (int i = 0; i < 8; ++i) prog[i] = k2::decodeStep(rom[c.a * 32 + c.b][size_t(i)]);
        Draws draw;
        Fnv hash;
        k2::RowRegs regs;
        int64_t st[2] = {0, 0};
        for (int i = 0; i < 200; ++i) {
            const int64_t in0 = draw.next(), in1 = draw.next();
            int64_t out = 0;
            k2::runRow(prog, regs, in0, in1, st[i & 1], st[~i & 1], k2::unwrapCode(uint16_t(c.code)), out);
            hash.add(out);
            hash.add(st[0]);
            hash.add(st[1]);
        }
        if (hash.h != c.hash) std::printf("  chip %u routine %02x code %04x\n", c.a, c.b, c.code);
        CHECK(hash.h == c.hash);
    }
}
