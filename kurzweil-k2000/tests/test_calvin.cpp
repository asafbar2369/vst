#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

#include "calvin/calvin.h"
#include "check.h"

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Player {
    k2::Calvin c;
    int32_t out[24];

    explicit Player(std::vector<int16_t> rom) : c(std::move(rom)) {}
    void address(int voice, int at, uint32_t v) {
        c.write(uint32_t(voice * 32 + at), uint16_t(v >> 16));
        c.write(uint32_t(voice * 32 + at + 2), uint16_t(v));
    }
    void start(int voice, uint32_t start, uint32_t loop, uint32_t end, int rate, int run = 1) {
        c.write(uint32_t(voice * 32 + 0x16), 0);
        c.write(uint32_t(voice * 32 + 0x12), uint16_t(rate));
        address(voice, 0, start);
        address(voice, 4, end);
        address(voice, 8, loop);
        c.write(uint32_t(voice * 32 + 0x16), uint16_t(run));
    }
    std::vector<int32_t> play(int voice, int count) {
        std::vector<int32_t> v;
        for (int i = 0; i < count; ++i) {
            c.sample(out);
            v.push_back(out[voice]);
        }
        return v;
    }
};

std::vector<int16_t> sine(int words, double period) {
    std::vector<int16_t> v;
    for (int i = 0; i < words; ++i) v.push_back(int16_t(std::lround(20000 * std::sin(2 * kPi * i / period))));
    return v;
}

// The largest error of v, from sample `from` on, against `wave` at the level the chip's filter gives it: at most 0.5 dB from its own.
double errorAgainst(const std::vector<int32_t>& v, size_t from, const std::function<double(size_t)>& wave) {
    double both = 0, square = 0, error = 0;
    for (size_t i = from; i < v.size(); ++i) both += v[i] / 32768. * wave(i), square += wave(i) * wave(i);
    const double gain = both / square;
    CHECK(std::abs(20 * std::log10(gain)) < .5);
    for (size_t i = from; i < v.size(); ++i) error = std::max(error, std::abs(v[i] / 32768. - gain * wave(i)));
    return error;
}

int32_t peak(const std::vector<int32_t>& v) {
    int32_t p = 0;
    for (int32_t x : v) p = std::max(p, std::abs(x));
    return p;
}

}  // namespace

TEST(calvin_constant) {
    Player p(std::vector<int16_t>(1000, 10000));
    p.start(5, 0, 0, 999, 0x8000);
    p.play(5, 100);
    CHECK(std::abs(p.out[5] - 10000 * 32768) < 65536);
    for (int n = 0; n < 24; ++n)
        if (n != 5) CHECK_EQ(p.out[n], 0);
}

TEST(calvin_stopped) {
    Player p(std::vector<int16_t>(1000, 10000));
    p.start(0, 0, 0, 999, 0x8000, 0);
    CHECK_EQ(peak(p.play(0, 50)), 0);
    CHECK_EQ(p.c.read(0x12), 0x8000);
    CHECK_EQ(p.c.read(0x06), 999);
    CHECK(p.c.read(0x402) & 0x40);
    p.c.write(0x16, 1);
    CHECK(peak(p.play(0, 50)) > 0);
    p.c.write(0x16, 0);
    CHECK_EQ(peak(p.play(0, 50)), 0);
}

TEST(calvin_loop_length) {
    Player p(sine(100, 100));
    p.start(0, 0, 0, 99, 0x8000);
    const auto v = p.play(0, 500);
    for (size_t i = 150; i < 400; ++i) CHECK_EQ(v[i], v[i + 100]);
}

TEST(calvin_rate) {
    for (const auto& [rate, period] : {std::pair<int, size_t>{0x4000, 200}, {0xFFFF, 50}}) {
        Player p(sine(100, 100));
        p.start(0, 0, 0, 99, rate);
        const auto v = p.play(0, 900);
        for (size_t i = 250; i < 600; ++i) CHECK(std::abs(v[i] - v[i + period]) < peak(v) / 100);
    }
}

TEST(calvin_clean) {
    Player p(sine(40000, 40));
    p.start(0, 0, 0, 39999, 0x4D0A);
    const auto v = p.play(0, 4000);
    CHECK(errorAgainst(v, 100, [](size_t i) { return 20000 * std::sin(2 * kPi * double(i) * 0x4D0A / 32768. / 40); }) < 20000 * .001);  // -60 dB
}

TEST(calvin_start_after_loop_start) {
    std::vector<int16_t> rom(1000);
    for (int i = 0; i < 1000; ++i) rom[size_t(i)] = int16_t(i * 20);
    for (uint32_t start : {100u, 700u}) {  // before the loop, and inside it
        Player p(rom);
        p.start(0, start, 500, 899, 0x8000);
        const auto v = p.play(0, 1500);
        const auto word = [&](size_t i) { return double(v[i]) / 32768 / 20; };
        CHECK(std::abs(word(50) - (start + 50)) < 1);
        const size_t wrap = 900 - start;
        CHECK(std::abs(word(wrap + 50) - 550) < 1);
        CHECK(std::abs(word(wrap + 450) - 550) < 1);
    }
}

TEST(calvin_one_shot) {
    std::vector<int16_t> rom(200, 3000);
    rom.back() = 5000;
    Player p(rom);
    p.start(0, 0, 199, 199, 0x8000);
    p.play(0, 400);
    CHECK(std::abs(p.out[0] - 5000 * 32768) < 65536);
}

TEST(calvin_restart) {
    Player p(sine(1000, 77));
    p.start(0, 3, 500, 999, 0x5123);
    const auto a = p.play(0, 3000);
    p.start(0, 3, 500, 999, 0x5123);
    CHECK(a == p.play(0, 3000));
    p.c.write(0x16, 1);  // still running: no new start
    CHECK(a != p.play(0, 3000));
}

TEST(calvin_rate_glides) {
    // A ramp of words shows the position: after n samples from rate a to b it has moved by the sum of the rates.
    std::vector<int16_t> rom(20000);
    for (size_t i = 0; i < rom.size(); ++i) rom[i] = int16_t(i);
    Player p(rom);
    p.start(0, 0, 0, 19999, 0x4000);
    const auto at = [&] { return p.out[0] / 32768.; };
    p.play(0, 101);
    CHECK(std::abs(at() - 50) < .1);
    p.c.write(0x12, 0x8000);
    p.play(0, 240);
    const double half = at();
    CHECK(std::abs(half - (50 + 240 * .625)) < 1);  // .5 to .75
    p.play(0, 240);
    CHECK(std::abs(at() - half - 240 * .875) < 1);  // .75 to 1
    const double full = at();
    p.play(0, 1000);
    CHECK(std::abs(at() - full - 1000) < 1);
}

namespace {

Player ramp() {
    std::vector<int16_t> rom(1000);
    for (size_t i = 0; i < rom.size(); ++i) rom[i] = int16_t(i * 30);
    return Player(rom);
}

// The filter mixes neighboring words, also at rate 1. So the order of the words is checked against a voice that plays the same
// words forwards, one after the other: word(i) is the number of the word of the ramp that must come at sample i.
void checkOrder(Player& p, int count, const std::function<int(int)>& word) {
    std::vector<int16_t> rom;
    for (int i = 0; i < count + 20; ++i) rom.push_back(int16_t(word(i) * 30));
    Player forwards(rom);
    forwards.start(0, 0, 0, uint32_t(rom.size() - 1), 0x8000);
    CHECK(p.play(0, count) == forwards.play(0, count));
}

}  // namespace

TEST(calvin_bidirectional) {
    Player p = ramp();
    p.start(0, 100, 100, 109, 0x8000, 5);
    checkOrder(p, 45, [](int i) { return 109 - std::abs(9 - i % 18); });
    p.start(0, 200, 200, 200, 0x8000, 5);  // a single word
    checkOrder(p, 5, [](int) { return 200; });
}

TEST(calvin_bidirectional_turns_smoothly) {
    // Between the words: a whole cosine period from peak to trough, played both ways, is one endless cosine.
    std::vector<int16_t> rom;
    for (int i = 0; i <= 20; ++i) rom.push_back(int16_t(std::lround(20000 * std::cos(kPi * i / 20))));
    Player p(rom);
    p.start(0, 0, 0, 20, 0x4000, 5);
    const auto y = p.play(0, 400);
    CHECK(errorAgainst(y, 100, [](size_t i) { return 20000 * std::cos(kPi * double(i) / 40); }) < 20);
}

TEST(calvin_reverse) {
    Player p = ramp();
    p.start(0, 109, 100, 109, 0x8000, 3);
    checkOrder(p, 25, [](int i) { return 109 - i % 10; });
    p.start(0, 150, 100, 109, 0x8000, 3);  // from above its end: down to the loop point, then round the loop
    checkOrder(p, 80, [](int i) { return i <= 50 ? 150 - i : 109 - (i - 51) % 10; });
    p.start(0, 150, 100, 100, 0x8000, 3);  // once
    checkOrder(p, 45, [](int i) { return 150 - i; });
    p.play(0, 20);
    checkOrder(p, 20, [](int) { return 100; });
}

TEST(calvin_noise) {
    const auto play = [](int voice, int rate) {
        Player p(std::vector<int16_t>(10));
        p.start(voice, 0, 0, 0, rate, 7);
        return p.play(voice, 100000);
    };
    const auto a = play(0, 0x8000);
    double mean = 0, square = 0;
    for (int32_t x : a) mean += x / 1073741824. / double(a.size()), square += std::pow(x / 1073741824., 2) / double(a.size());
    CHECK(std::abs(mean) < .02);
    CHECK(std::abs(std::sqrt(3 * square) - .923) < .02);  // the filter takes .7 dB of white noise away
    CHECK(a == play(0, 0x8000));
    CHECK(a != play(1, 0x8000));

    const auto above9k = [](const std::vector<int32_t>& y) {
        double sum = 0;
        for (int bin = 192; bin < 512; bin += 5) {
            double re = 0, im = 0;
            for (int i = 0; i < 1024; ++i) {
                const double w = (1 - std::cos(2 * kPi * i / 1024)) * y[size_t(1000 + i)];
                re += w * std::cos(2 * kPi * bin * i / 1024);
                im += w * std::sin(2 * kPi * bin * i / 1024);
            }
            sum += re * re + im * im;
        }
        return sum;
    };
    CHECK(above9k(play(0, 0x2000)) < .01 * above9k(a));
}

TEST(calvin_bad_addresses) {
    const uint32_t bad[][3] = {{0, 0, 1000}, {0, 500, 400}, {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF}, {0, 0, 0x80000000}};
    for (int run : {1, 3, 5})
        for (const auto& b : bad) {
            Player p(std::vector<int16_t>(1000, 10000));
            p.start(0, b[0], b[1], b[2], 0xFFFF, run);
            CHECK_EQ(peak(p.play(0, 3000)), 0);
        }
    for (const auto& [start, run] : {std::pair<uint32_t, int>{500, 1}, {500, 5}, {1000, 3}}) {  // above the end, forwards; and past the ROM
        Player p(std::vector<int16_t>(1000, 10000));
        p.start(0, start, 0, 400, 0xFFFF, run);
        CHECK_EQ(peak(p.play(0, 3000)), 0);
    }
    Player below(std::vector<int16_t>(1000, 10000));
    below.start(0, 0, 500, 999, 0xFFFF, 3);  // reverse from below its loop
    CHECK_EQ(peak(below.play(0, 3000)), 0);
    for (int run : {1, 3, 5}) {
        Player edge(std::vector<int16_t>(1000, 10000));
        edge.start(0, 999, 999, 999, 0xFFFF, run);
        CHECK(peak(edge.play(0, 100)) > 0);
    }
}

TEST(calvin_past) {  // the last samples once more, in every direction of play, before and after the loop is reached
    const auto rom = sine(3000, 37.3);
    for (int mode : {0, 1, 2})
        for (int played : {500, 5000})
            for (uint32_t loop : {100u, 1900u, 2000u}) {
                Player p(rom);
                p.start(3, mode == 1 ? 2000 : 0, mode == 1 ? 100 : loop, 2000, 0x9123, 1 | mode << 1);
                const auto all = p.play(3, played);
                std::vector<int32_t> past(300);
                p.c.past(3, past.data(), 300);
                CHECK(std::equal(past.begin(), past.end(), all.end() - 300));
                CHECK(p.play(3, 1)[0] != 0);
            }
    for (int played : {500, 5000}) {  // backwards from above the end
        Player p(rom);
        p.start(3, 2500, 1900, 2000, 0x9123, 3);
        const auto all = p.play(3, played);
        std::vector<int32_t> past(300);
        p.c.past(3, past.data(), 300);
        CHECK(std::equal(past.begin(), past.end(), all.end() - 300));
    }
    Player broken(rom);
    broken.start(0, 0, 2001, 2000, 0x8000);  // no loop at all: silent
    int32_t past[4] = {1, 1, 1, 1};
    broken.c.past(0, past, 4);
    CHECK(!past[0] && !past[3]);
}

TEST(calvin_plays_ram) {
    const std::vector<int16_t> wave = sine(2000, 37);
    std::vector<int16_t> ram(3000);
    std::copy(wave.begin(), wave.end(), ram.begin() + 1000);
    k2::Calvin both(std::vector<int16_t>(500), ram.data(), ram.size());
    Player a(wave), b({});
    b.c = std::move(both);
    a.start(3, 0, 100, 1999, 0x9000);
    b.start(3, 0x2000000 + 1000, 0x2000000 + 1100, 0x2000000 + 2999, 0x9000);
    CHECK(a.play(3, 5000) == b.play(3, 5000) && peak(a.play(3, 100)) > 1000);
    b.start(3, 0x2000000, 0x2000000, 0x2000000 + 3000, 0x8000);  // past the end
    CHECK_EQ(peak(b.play(3, 100)), 0);
    b.start(3, 0x1FFFFFF, 0x1FFFFFF, 0x2000000 + 2000, 0x8000);  // begins outside
    CHECK_EQ(peak(b.play(3, 100)), 0);
}

TEST(calvin_filter) {  // the response measured on a K2000 with OS 3.87; u: the frequency, 1 = half the rate of the words
    constexpr int kWords = 4000, kRate = 13107, kFrames = 20000;
    const auto level = [&](double u, double heard) {  // dB at the frequency `heard` when the words hold the frequency u
        std::vector<int16_t> rom;
        for (int i = 0; i < kWords; ++i) rom.push_back(int16_t(std::lround(12000 * std::cos(kPi * u * i))));
        Player p(rom);
        p.start(0, 0, 0, kWords - 1, kRate);
        const auto y = p.play(0, kFrames);
        double re = 0, im = 0;
        for (int i = 0; i < kFrames; ++i) {
            const double w = y[size_t(i)] * (1 - std::cos(2 * kPi * (i + .5) / kFrames)), a = kPi * heard * i * kRate / 32768;
            re += w * std::cos(a);
            im += w * std::sin(a);
        }
        return 10 * std::log10(re * re + im * im + 1e-30);
    };
    const double low = level(.01, .01);
    const double measured[][2] = {{.1, .3}, {.2, .5}, {.3, .3}, {.4, -.2}, {.5, -.4}, {.6, .1}, {.66, .25}, {.74, -.8}, {.82, -3}, {.9, -7.2}, {.98, -13.5}};
    for (const auto& m : measured) CHECK(std::abs(level(m[0], m[0]) - low - m[1]) < .4);
    CHECK(level(.05, 1.95) - low < -90);  // almost no false tones
    CHECK(level(.5, 1.5) - low < -60);
}

TEST(calvin_stereo) {  // bit 5 of the run register starts the next voice too
    Player p(std::vector<int16_t>(1000, 10000));
    const auto sounding = [&] {
        p.play(0, 20);
        std::vector<int> v;
        for (int n = 0; n < 24; ++n)
            if (p.out[n]) v.push_back(n);
        return v;
    };
    p.start(5, 0, 0, 999, 0x8000, 0);
    p.start(4, 0, 0, 999, 0x8000, 0x21);
    CHECK(sounding() == (std::vector<int>{4, 5}));
    CHECK_EQ(p.out[4], p.out[5]);
    p.c.write(5 * 32 + 0x16, 0);  // each side stops by itself
    CHECK(sounding() == std::vector<int>{4});
    p.c.write(4 * 32 + 0x16, 0x20);  // no run bit: nothing starts
    CHECK(sounding().empty());
    p.start(4, 0, 0, 999, 0x8000, 1);
    CHECK(sounding() == std::vector<int>{4});
    p.start(23, 0, 0, 999, 0x8000, 0x21);  // there is no voice after the last one
    CHECK(sounding() == (std::vector<int>{4, 23}));
}

TEST(calvin_portamento_changes_sample) {
    std::vector<int16_t> rom = sine(4000, 100);
    for (size_t i = 2000; i < 4000; ++i) rom[i] = int16_t(-rom[i] / 2);
    const auto place = [](Player& p, int voice, uint32_t start, uint32_t loop, uint32_t end) {  // in the order of the OS
        p.address(voice, 8, loop);
        p.address(voice, 4, end);
        p.address(voice, 0, start);
    };
    Player p(rom), fresh(rom);
    p.start(0, 0, 100, 1999, 0x8000);
    p.start(1, 0, 100, 1999, 0x8000);
    fresh.start(1, 0, 100, 1999, 0x8000);
    p.play(0, 700);
    fresh.play(1, 700);
    place(p, 0, 2000, 2100, 3999);
    p.c.write(0x12, 0x5000);
    fresh.start(0, 2000, 2100, 3999, 0x5000);
    for (int i = 0; i < 6000; ++i) {  // at once, with the new rate, round the new loop; the other voice goes on
        p.c.sample(p.out);
        fresh.c.sample(fresh.out);
        CHECK(p.out[0] == fresh.out[0] && p.out[1] == fresh.out[1]);
    }
    p.c.write(0x12, 0x8000);  // the next rate glides again
    fresh.c.write(0x12, 0x8000);
    CHECK(p.play(0, 600) == fresh.play(0, 600));

    Player noise(rom), same(rom);  // noise has no sample to change
    noise.start(0, 0, 0, 0, 0x8000, 7);
    same.start(0, 0, 0, 0, 0x8000, 7);
    noise.play(0, 100);
    same.play(0, 100);
    place(noise, 0, 2000, 2100, 3999);
    CHECK(noise.play(0, 100) == same.play(0, 100));

    Player off(rom);  // a place outside the ROM: silence
    off.start(0, 0, 100, 1999, 0x8000);
    off.play(0, 100);
    place(off, 0, 2000, 2100, 4000);
    CHECK_EQ(peak(off.play(0, 100)), 0);
}

// Fixed input (no ROMs needed). Exercise forward, backward, bouncing, one-word loops,
// noise, fractional phases, rate ramps, sleep/advance, and past() across loop edges.
// The checksum is from the unmodified 2.0.0 sample chip, not from hardware.
TEST(calvin_interpolation_stays_bit_exact) {
    uint32_t rng = 0x12345678;
    std::vector<int16_t> rom(4096);
    for (auto& word : rom) {
        rng = rng * 1664525u + 1013904223u;
        word = int16_t(int32_t(rng >> 16) - 32768);
    }
    Player p(std::move(rom));
    for (int n = 0; n < 24; ++n) {
        const int mode = n % 4;
        const uint32_t loop = 100u + 120u * n;
        const uint32_t end = loop + (n % 3 == 0 ? 0 : n % 3 == 1 ? 4 : 89);
        const uint32_t start = mode == 1 ? end : loop - (mode == 3 ? 0 : n % 5);
        p.start(n, start, loop, end, 0x1234 + n * 2111, 1 + 2 * mode);
    }
    uint64_t hash = 0xcbf29ce484222325ULL;
    const auto add = [&hash](int32_t sample) {
        for (int i = 0; i < 4; ++i)
            hash = (hash ^ ((uint32_t(sample) >> (8*i)) & 255u)) * 0x100000001b3ULL;
    };
    for (int frame = 0; frame < 12000; ++frame) {
        bool asleep[24]{};
        for (int n = 0; n < 24; ++n) {
            asleep[n] = (frame / 191 + n) % 5 == 0;
            if (frame % 997 == 0) p.c.write(uint32_t(n * 32 + 0x12), uint16_t(frame * 17 + n * 2333));
        }
        p.c.sample(p.out, asleep);
        for (int32_t sample : p.out) add(sample);
        if (frame % 113 == 0) {
            int32_t past[23];
            for (int n = 0; n < 24; ++n) {
                p.c.past(n, past, 23);
                for (int32_t sample : past) add(sample);
            }
        }
    }
    std::printf("  interpolation hash %016llx\n", (unsigned long long)hash);
    CHECK_EQ(hash, 0xDDA08EF0B781DF13ULL);
}
