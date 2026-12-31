#include <algorithm>
#include <cstring>
#include <memory>

#include "check.h"
#include "hobbes/hobbes.h"
#include "hobbes_ref.h"

namespace {

// Two chips with the same registers; one of them only interprets.
struct Pair {
    k2::Hobbes fast, slow;
    int64_t a[8], b[8];
    Pair() { slow.translates = false; }
    void write(int chip, uint32_t offset, int v) {
        fast.write(chip, offset, uint16_t(v));
        slow.write(chip, offset, uint16_t(v));
    }
    bool same(const int32_t in[24]) {
        fast.sample(in, a);
        slow.sample(in, b);
        return !std::memcmp(a, b, sizeof a);
    }
};

void load(Pair& p, const std::vector<std::array<uint32_t, 8>>& rom, uint32_t rotate = 0) {
    for (uint32_t i = 0; i < 64; ++i)
        for (uint32_t k = 0; k < 8; ++k) {
            const uint32_t w = rom[(i & 32) | ((i + rotate) & 31)][k];
            p.write(int(i / 32), 0x300, int(w >> 16));
            p.write(int(i / 32), 0x400 + i % 32 * 16 + 2 * k, int(w & 0xFFFF));
        }
}

int random(Draws& d, int below) { return int(uint32_t(d.next()) >> 8) % below; }

void randomVoice(Pair& p, Draws& d, int n) {
    for (int k = 0; k < 4; ++k) {
        const uint32_t row = uint32_t(n * 32 + (k & 1) * 16);
        const int bus = random(d, 3) ? n % 3 * 2 : random(d, 7), to = random(d, 8);
        p.write(k / 2, row + 4, random(d, 32) << 10 | random(d, 4) << 8 | bus << 4 | to << 1);
        p.write(k / 2, row + 6, k == 3 || random(d, 4) == 0 ? random(d, 4) << 7 | random(d, 128) | 8 : 0);
        p.write(k / 2, row + 2, (random(d, 32) - 24) * 2048 + random(d, 2048));
        p.write(k / 2, row, (random(d, 32) - 24) * 2048 + random(d, 2048));
    }
}

}  // namespace

TEST(translate_matches_run_row) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto p = std::make_unique<Pair>();
    load(*p, romMicrocode(roms));
    Draws d;
    int wrong = 0, loud = 0;
    for (int round = 0; round < 84; ++round) {  // 24 voices each
        for (int n = 0; n < 24; ++n) randomVoice(*p, d, n);
        for (int i = 0; i < 200; ++i) {
            int32_t in[24];
            for (int32_t& v : in) v = d.next() >> (round & 3);
            wrong += !p->same(in);
            loud += p->a[0] != 0;
        }
    }
    CHECK_EQ(wrong, 0);
    CHECK(loud > 10000);
    CHECK_EQ(p->fast.interpreted(), 0);  // every setup is short enough
}

TEST(translate_random_microcode) {  // instructions that no routine uses, too
    auto p = std::make_unique<Pair>();
    Draws d;
    int wrong = 0;
    for (int round = 0; round < 40; ++round) {
        for (int chip = 0; chip < 2; ++chip)
            for (uint32_t k = 0; k < 256; ++k) {
                p->write(chip, 0x300, random(d, 64));
                p->write(chip, 0x400 + 2 * k, random(d, 65536));
            }
        for (int n = 0; n < 24; ++n) randomVoice(*p, d, n);
        for (int i = 0; i < 50; ++i) {
            int32_t in[24];
            for (int32_t& v : in) v = d.next();
            wrong += !p->same(in);
        }
    }
    CHECK_EQ(wrong, 0);
}

TEST(translate_random_changes) {  // voices and single instructions change while the others play, at levels from full to nothing
    auto p = std::make_unique<Pair>();
    Draws d;
    int wrong = 0, samples = 0;
    const auto instruction = [&](int chip, int k) {
        p->write(chip, 0x300, random(d, 64));
        p->write(chip, uint32_t(0x400 + 2 * k), random(d, 65536));
    };
    for (int round = 0; round < 30; ++round) {
        for (int chip = 0; chip < 2; ++chip)
            for (int k = 0; k < 256; ++k) instruction(chip, k);
        for (int n = 0; n < 24; ++n) randomVoice(*p, d, n);
        for (int i = 0; i < 120; ++i) {
            if (i % 8 == 7) randomVoice(*p, d, random(d, 24));
            if (i % 40 == 39) instruction(random(d, 2), random(d, 256));
            int32_t in[24];
            for (int32_t& v : in) v = d.next() >> random(d, 32);
            wrong += !p->same(in);
            ++samples;
        }
    }
    CHECK_EQ(wrong, 0);
    std::printf("  %d samples of 24 voices, all the same bits\n", samples);
}

TEST(translate_microcode_changes) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto p = std::make_unique<Pair>();
    const auto rom = romMicrocode(roms);
    load(*p, rom);
    Draws d;
    for (int n = 0; n < 24; ++n) randomVoice(*p, d, n);
    int wrong = 0;
    int64_t before[8];
    for (uint32_t rotate : {0u, 5u, 0u}) {
        load(*p, rom, rotate);
        for (int i = 0; i < 100; ++i) {
            int32_t in[24];
            for (int32_t& v : in) v = d.next();
            wrong += !p->same(in);
        }
        std::memcpy(before, p->a, sizeof before);
    }
    CHECK_EQ(wrong, 0);
}

TEST(snd_translate_factory_programs) {
    int longest = 0;
    for (int program : {98, 84, 1, 13, 30, 60, 89, 126, 161, 186}) {
        auto m = running();
        if (!m) return;
        const uint8_t bytes[] = {0xB0, 0, uint8_t(program / 100), 0xB0, 32, uint8_t(program / 100), 0xC0, uint8_t(program % 100)};
        CHECK(m->midi(bytes, 8));
        m->run(500 * kMs);
        const uint8_t notes[] = {0x90, 48, 100, 0x90, 60, 100, 0x90, 72, 100};
        CHECK(m->midi(notes, 9));
        for (int i = 0; i < 50; ++i) {
            m->run(10 * kMs);
            longest = std::max(longest, m->hobbes.longest());
        }
        CHECK_EQ(m->hobbes.interpreted(), 0);
    }
    std::printf("  longest voice program: %d operations\n", longest);
    CHECK(longest > 10 && longest <= 80);
}

// Live pan/gain changes must not change the translated instruction program.
// Exercise nonzero-to-nonzero writes as well as enable/disable transitions.
TEST(translate_live_routing_changes) {
    k2::Roms roms;
    if (!haveRoms(roms)) return;
    auto p = std::make_unique<Pair>();
    load(*p, romMicrocode(roms));
    Draws d;
    for (int n = 0; n < 24; ++n) randomVoice(*p, d, n);
    int wrong = 0, audible = 0;
    for (int i = 0; i < 3000; ++i) {
        for (int n = 0; n < 24; ++n) {
            const uint16_t gainPan = uint16_t(random(d, 128) | 8);
            p->write(1, uint32_t(n * 32 + 6), i % 41 == 0 ? 0 : gainPan);
            p->write(1, uint32_t(n * 32 + 22), i % 37 == 0 ? 0 : gainPan);
            p->write(0, uint32_t(n * 32 + 6), gainPan); // no chip 0 outputs
        }
        int32_t in[24];
        for (int32_t& v : in) v = d.next() >> 4;
        wrong += !p->same(in);
        for (int64_t x : p->a) audible += x != 0;
    }
    CHECK_EQ(wrong, 0);
    CHECK(audible > 0);
}
