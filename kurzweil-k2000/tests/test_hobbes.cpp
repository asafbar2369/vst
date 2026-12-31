#include <algorithm>
#include <cmath>
#include <memory>

#include "check.h"
#include "hobbes/hobbes.h"
#include "hobbes_ref.h"

namespace {

constexpr int64_t kIn = 1 << 24;

struct Chips {
    k2::Hobbes h;
    int64_t out[8];

    explicit Chips(const k2::Roms& roms) {  // loads the microcode the way the OS does
        const auto rom = romMicrocode(roms);
        for (uint32_t i = 0; i < 64; ++i)
            for (uint32_t k = 0; k < 8; ++k) {
                h.write(int(i / 32), 0x300, uint16_t(rom[i][k] >> 16));
                h.write(int(i / 32), 0x400 + i % 32 * 16 + 2 * k, uint16_t(rom[i][k]));
            }
    }
    void row(int voice, int r, int config, int code, int output = 0) {  // r 0..3: chip 1, 1, 2, 2
        const uint32_t a = uint32_t(voice * 32 + (r & 1) * 16);
        h.write(r / 2, a + 6, uint16_t(output));
        h.write(r / 2, a + 4, uint16_t(config));
        h.write(r / 2, a + 2, uint16_t(code));
        h.write(r / 2, a, uint16_t(code));
    }
    void plain(int voice, int output) {  // four gains of 1 in a row
        const int bus = voice % 3 * 0x24, in = voice % 3 * 0x20, configs[4] = {bus + 2, bus, in | 0x80 | voice % 3 * 4, bus + 2};
        for (int r = 0; r < 4; ++r) row(voice, r, configs[r], 0, r == 3 ? output : 0);
    }
    void run(int voice, int64_t x) {
        int32_t in[24] = {};
        in[voice] = int32_t(x);
        h.sample(in, out);
    }
};

}  // namespace

TEST(hobbes_plain_voice) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto c = std::make_unique<Chips>(roms);
    c->plain(0, 0x48);
    c->run(0, kIn);
    CHECK_EQ(c->out[0], kIn);
    CHECK_EQ(c->out[1], kIn);
    for (int i = 2; i < 8; ++i) CHECK_EQ(c->out[i], 0);
}

TEST(hobbes_output_word) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto c = std::make_unique<Chips>(roms);
    c->plain(0, 0xCA);
    c->run(0, kIn);
    CHECK_EQ(c->out[2], kIn);
    CHECK_EQ(c->out[3], kIn / 4);
    CHECK_EQ(c->out[0], 0);
    c->plain(0, 0x32);
    c->run(0, kIn);
    CHECK_EQ(c->out[0], kIn / 2);
    CHECK_EQ(c->out[1], kIn * 2);
    c->plain(0, 0);
    c->run(0, kIn);
    for (int64_t v : c->out) CHECK_EQ(v, 0);
}

TEST(hobbes_pad) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto c = std::make_unique<Chips>(roms);
    c->plain(0, 0x48);
    c->row(0, 3, 0x0302, 0, 0x48);
    c->run(0, kIn);
    CHECK_EQ(c->out[0], kIn / 8);
}

TEST(hobbes_every_voice) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    for (int n : {0, 1, 2, 23}) {
        auto c = std::make_unique<Chips>(roms);
        c->plain(n, 0x48);
        c->run(n, kIn);
        CHECK_EQ(c->out[0], kIn);
        c->run((n + 1) % 24, kIn);
        CHECK_EQ(c->out[0], 0);
    }
}

TEST(hobbes_ramp) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto c = std::make_unique<Chips>(roms);
    c->plain(0, 0x48);
    c->h.write(1, 0x12, 0x8000);  // 2^-16, at once
    c->run(0, kIn);
    CHECK_EQ(c->out[0], kIn >> 16);
    c->h.write(1, 0x10, 0);  // to 1, in a ramp
    for (int i = 0; i < 240; ++i) c->run(0, kIn);
    CHECK(std::abs(double(c->out[0]) / double(kIn >> 8) - 1) < .01);
    c->h.write(1, 0x10, 0);  // written again halfway: goes on from where it is
    c->run(0, kIn);
    CHECK(std::abs(double(c->out[0]) / double(kIn >> 8) - 1) < .05);
    for (int i = 0; i < 479; ++i) c->run(0, kIn);
    CHECK_EQ(c->out[0], kIn);
    c->run(0, kIn);
    CHECK_EQ(c->out[0], kIn);
}

TEST(hobbes_voice_end) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto c = std::make_unique<Chips>(roms);
    c->plain(0, 0x48);
    c->h.write(1, 0x10, 0x4000);
    for (int i = 0; i < 480; ++i) c->run(0, kIn);
    CHECK(c->out[0] >= -1 && c->out[0] <= 1);
}

TEST(hobbes_config_clears_state) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto c = std::make_unique<Chips>(roms);
    c->plain(0, 0x48);
    uint64_t seen[2];
    for (uint64_t& s : seen) {
        c->row(0, 0, 0x13 << 10 | 2, 0xB000);  // SINE
        c->row(0, 1, 0x60, 0);                 // from the row before
        Fnv f;
        int64_t top = 0;
        for (int i = 0; i < 100; ++i) {
            c->run(0, 0);
            f.add(c->out[0]);
            top = std::max(top, c->out[0]);
        }
        CHECK(top > (int64_t(1) << 29));
        s = f.h;
    }
    CHECK(seen[0] == seen[1]);
}

TEST(hobbes_matches_run_voice) {
    static const int kSets[4][4] = {{0x09, 0x0A, 0x11, 0x12}, {0, 0, 0, 0}, {0x02, 0x10, 0x0B, 0x07}, {0x13, 0x0B, 0x06, 0x08}};
    static const int kCodes[4] = {0xF400, 0xF800, 0xFC00, 0};
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    const auto algorithms = romAlgorithms(roms);
    auto cases = refCases("voice");
    CHECK_EQ(cases.size(), 124);
    const auto programs = refCases("program");  // 89, 125, 167, 186, 197: b has the four routines, 5 bits each
    CHECK_EQ(programs.size(), 9);
    cases.insert(cases.end(), programs.begin(), programs.end());
    for (const RefCase& k : cases) {
        // The numbers are from the tables in v1.0C. v3.87C has the same table but for entry 30, which it wires in another way.
        if (testOs() == "3.87C" && k.a == 30) {
            const int now[4][2] = {{0, 0}, {0, 1}, {1, 0}, {0, 1}};
            for (int r = 0; r < 4; ++r) CHECK(algorithms[30][size_t(r)][0] == now[r][0] && algorithms[30][size_t(r)][1] == now[r][1]);
            continue;
        }
        auto c = std::make_unique<Chips>(roms);
        for (int r = 0; r < 4; ++r) {
            const auto& wire = algorithms[k.a][size_t(r)];
            c->row(0, r, (k.kind == "voice" ? kSets[k.b][r] : int(k.b >> 5 * r & 31)) << 10 | wire[0] << 4 | wire[1] << 1, kCodes[r], r == 3 ? 0x48 : 0);
        }
        Draws draw;
        Fnv hash;
        for (int i = 0; i < 200; ++i) {
            c->run(0, draw.next() >> 2);
            hash.add(c->out[0]);
        }
        if (hash.h != k.hash) std::printf("  routine set %u, algorithm %u\n", k.b, k.a);
        CHECK(hash.h == k.hash);
    }
}
