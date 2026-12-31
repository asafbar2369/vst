// The whole way from the sample memory to the ten outputs, with ROM images written for these tests (test_machine_rom.h).
#include <algorithm>
#include <chrono>
#include <cstdio>

#include "app/engine.h"
#include "check.h"
#include "test_machine_rom.h"

namespace {

using k2::app::Engine;
using k2::app::MixStage;
using Audio = std::array<std::vector<float>, 10>;

std::unique_ptr<Engine> engine(double rate = 48000) {
    static const k2::Roms roms = TestRom::roms();
    std::string err;
    auto e = Engine::create(roms, TestRom::ram(), TestRom::sine(), err);
    CHECK(e != nullptr);
    if (!e) std::abort();
    TestRom::microcode(e->machine());
    e->prepare(rate);
    return e;
}

Audio play(Engine& e, int frames, int block = 512) {
    Audio a;
    for (auto& v : a) v.resize(size_t(frames));
    for (int at = 0; at < frames; at += block) {
        float* out[10];
        for (size_t k = 0; k < 10; ++k) out[k] = a[k].data() + at;
        e.render(out, std::min(block, frames - at));
    }
    return a;
}

double loudest(const std::vector<float>& v, size_t from = 0) {
    double most = 0;
    for (size_t i = from; i < v.size(); ++i) most = std::max(most, std::abs(double(v[i])));
    return most;
}

// The level of the 1 kHz in a part of a whole number of its waves, and everything else against it.
std::pair<double, double> tone(const std::vector<float>& v, double rate, double f = 1000) {
    const size_t from = v.size() / 2, n = size_t(rate / 10);
    double s = 0, c = 0, left = 0;
    for (size_t i = from; i < from + n; ++i) {
        const double w = 2 * 3.14159265358979323846 * f * double(i) / rate;
        s += v[i] * std::sin(w) * 2 / double(n), c += v[i] * std::cos(w) * 2 / double(n);
    }
    for (size_t i = from; i < from + n; ++i) {
        const double w = 2 * 3.14159265358979323846 * f * double(i) / rate, d = v[i] - s * std::sin(w) - c * std::cos(w);
        left += d * d / double(n);
    }
    return {std::hypot(s, c), std::sqrt(2 * left) / std::hypot(s, c)};
}

// The largest step in the difference from one sample to the next: what a click is.
double jolt(const std::vector<float>& v, size_t from, size_t to) {
    double most = 0;
    for (size_t i = from + 2; i < to; ++i) most = std::max(most, std::abs(double(v[i]) - 2 * double(v[i - 1]) + double(v[i - 2])));
    return most;
}

}  // namespace

TEST(own_rom_routes_each_pair) {  // A to D come out on their own outputs only, and all of them in Mix
    for (int pair = 0; pair < 4; ++pair) {
        auto e = engine();
        e->machine().fx.levels(127, 0);
        play(*e, 24000);  // the effects unit's volumes settle
        TestRom::start(e->machine(), 5 * pair, 0, 4800, pair);
        const Audio a = play(*e, 48000);
        for (int k = 0; k < 4; ++k)
            for (int side = 0; side < 2; ++side) CHECK((loudest(a[size_t(2 + 2 * k + side)], 24000) > .3) == (k == pair));
        CHECK(loudest(a[0], 24000) > .1);
        const auto [level, rest] = tone(a[size_t(2 + 2 * pair)], 48000);
        if (!pair) std::printf("  1 kHz at %.4f, everything else %.1f dB below it\n", level, 20 * std::log10(rest));
        CHECK(rest < 1e-4);
    }
}

TEST(own_rom_separate_output_a_is_dry) {  // whatever the effects unit's mixer does with it
    auto e = engine();
    e->machine().fx.levels(127, 0);
    play(*e, 24000);
    TestRom::start(e->machine(), 0, 0, 4800, 0);
    const Audio with = play(*e, 48000);
    e->machine().fx.levels(0, 0);
    play(*e, 48000);
    const Audio without = play(*e, 48000);
    CHECK(loudest(with[0]) > .1 && loudest(without[0], 24000) < .001);
    CHECK(std::abs(loudest(with[2], 24000) - loudest(without[2])) < 1e-4);
}

TEST(own_rom_same_time_on_all_outputs) {  // Mix against A and B, sample for sample
    auto e = engine(44100);
    e->machine().fx.levels(127, 0);
    play(*e, 44100);
    TestRom::start(e->machine(), 0, 0, 4800, 0);
    TestRom::start(e->machine(), 1, 0, 4800, 1);
    const Audio a = play(*e, 44100);
    double worst = 0;
    for (size_t i = 0; i < a[0].size(); ++i) worst = std::max(worst, std::abs(double(a[0][i]) - (double(a[2][i]) + double(a[4][i])) * .25));
    CHECK(worst < 1e-6);
}

TEST(own_rom_block_sizes_and_rates) {  // the same sound in every block size, the same pitch and level at every rate
    double at48 = 0;
    for (double rate : {48000., 44100., 88200., 96000., 192000.}) {
        Audio first;
        for (int block : {512, 1, 333}) {
            auto e = engine(rate);
            TestRom::start(e->machine(), 3, 0, 4800, 1);
            const int frames = int(rate * .5);
            const Audio a = play(*e, frames, block);
            if (block == 512) first = a;
            CHECK(a == first);
        }
        const auto [level, rest] = tone(first[4], rate);
        if (rate == 48000) at48 = level;
        std::printf("  %.0f Hz: %+.3f dB, everything else %.1f dB below\n", rate, 20 * std::log10(level / at48), 20 * std::log10(rest));
        CHECK(std::abs(20 * std::log10(level / at48)) < .05 && rest < 2e-4);
    }
}

TEST(own_rom_latency) {
    for (double rate : {44100., 48000., 96000.}) {
        auto e = engine(rate);
        play(*e, 1000);
        TestRom::start(e->machine(), 0, 0, 4800, 1);
        const Audio a = play(*e, 4000);
        size_t at = 0;
        while (at < 4000 && std::abs(a[4][at]) < 1e-3) ++at;
        CHECK(std::abs(double(at) - Engine::latency(rate)) < 8 * rate / 48000);
    }
}

TEST(own_rom_converters) {  // 18 bits: whole steps, the noise that goes with them, and full scale at the ends
    CHECK(k2::Machine::convert(0) == 0 && k2::Machine::convert(100) < 8 && k2::Machine::convert(100) > 7.999 && k2::Machine::convert(-100) == -8);
    auto ideal = engine(), real = engine();
    real->converters(true);
    for (auto* e : {ideal.get(), real.get()}) TestRom::start(e->machine(), 1, 0, 4800, 1);
    const Audio a = play(*ideal, 48000), b = play(*real, 48000);
    double noise = 0;
    for (size_t i = 24000; i < 48000; ++i) noise += std::pow(double(b[4][i]) - double(a[4][i]), 2) / 24000;
    const double level = 10 * std::log10(noise / 32), ideal18 = -10 * std::log10(12.) - 20 * std::log10(131072.) + 3.01;
    std::printf("  noise %.1f dB below a sine at full scale, 18 ideal bits: %.1f\n", level, ideal18);
    CHECK(std::abs(level - ideal18) < 3);
}

TEST(own_rom_24_voices) {  // all of them sound, and exactly 24 times one
    auto one = engine(), all = engine();
    TestRom::start(one->machine(), 0, 0, 4800, 1);
    for (int n = 0; n < 24; ++n) TestRom::start(all->machine(), n, 0, 4800, 1);
    const Audio a = play(*one, 24000);
    const auto start = std::chrono::steady_clock::now();
    const Audio b = play(*all, 24000);
    std::printf("  24 voices take %.1f %% of a core\n", 200 * std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    double worst = 0;
    for (size_t i = 0; i < a[4].size(); ++i) worst = std::max(worst, std::abs(double(b[4][i]) - 24 * double(a[4][i])));
    CHECK(loudest(a[4]) > .3 && worst < 2e-5);
}

TEST(own_rom_all_voices_at_once_in_time) {  // the longest block of 64 at 48 kHz while the whole chip wakes up: no dropout
    auto e = engine();
    play(*e, 9600);  // everything sleeps
    float buffer[10][64];
    float* out[10];
    for (int k = 0; k < 10; ++k) out[k] = buffer[k];
    double worst = 0;
    for (int round = 0; round < 40; ++round) {
        const auto start = std::chrono::steady_clock::now();
        for (int n = 0; n < 24; ++n) TestRom::start(e->machine(), n, 0, 4800, n % 4);
        e->render(out, 64);
        worst = std::max(worst, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        for (int n = 0; n < 24; ++n) TestRom::stop(e->machine(), n);
        play(*e, 9600);
    }
    std::printf("  24 notes at once: %.3f ms at most, for a block of 1.333 ms\n", worst * 1000);
    CHECK(worst < .02);  // a busy computer must not fail the suite
}

TEST(mix_stage_plain_is_exact) {  // without boost: the volume and nothing else, late by the look ahead
    MixStage m(48000);
    std::vector<std::array<double, 10>> in(2000);
    uint32_t x = 1;
    for (auto& f : in)
        for (double& v : f) v = 3 * double(int32_t(x = x * 1664525 + 1013904223)) / 2147483648.;
    const auto late = size_t(MixStage::look(48000));
    CHECK_EQ(late, size_t(48));
    int wrong = 0;
    for (size_t i = 0; i < in.size(); ++i) {
        float out[10];
        m.process(in[i].data(), out);
        if (i < late) continue;
        const auto& p = in[i - late];
        wrong += out[0] != float((p[0] + p[2] + p[4] + p[6]) * .25) || out[1] != float((p[1] + p[3] + p[5] + p[7]) * .25);
        wrong += out[2] != float(p[8]) || out[3] != float(p[9]);
        for (size_t k = 2; k < 8; ++k) wrong += out[k + 2] != float(p[k]);
    }
    CHECK_EQ(wrong, 0);
}

TEST(mix_stage_never_over_full_scale) {  // with any boost, on the worst signals: steps, noise, single peaks
    for (float boost : {2.f, 4.f, 8.f})
        for (double rate : {44100., 48000., 192000.}) {
            MixStage m(rate);
            m.setVolume(1, boost);
            uint32_t x = 7;
            double most = 0;
            for (int i = 0; i < 60000; ++i) {
                x = x * 1664525 + 1013904223;
                double in[10] = {};
                in[0] = i % 3000 < 1500 ? (x >> 31 ? 6 : -6) : x % 997 == 0 ? 11 : .01;
                in[1] = double(int32_t(x)) / 2147483648. * (i % 7000 < 3500 ? 9 : .5);
                float out[10];
                m.process(in, out);
                if (i > 600) most = std::max({most, std::abs(double(out[0])), std::abs(double(out[1]))});
            }
            CHECK(most <= .98001 && most > .9);
        }
}

TEST(mix_stage_boost_changes_do_not_click) {  // while the limiter holds a loud chord down: louder, off, on again
    constexpr double kW = 2 * 3.14159265358979323846 * 200 / 48000;
    MixStage m(48000);
    m.setVolume(1, 8);
    std::vector<float> out;
    for (int i = 0; i < 96000; ++i) {
        if (i == 48000) m.setVolume(1, 1);
        if (i == 60000) m.setVolume(1, 8);
        if (i == 72000) m.setVolume(1, 2);
        double in[10] = {};
        in[0] = in[1] = 2.5 * std::sin(kW * i);
        float y[10];
        m.process(in, y);
        out.push_back(y[0]);
    }
    const double steady = jolt(out, 40000, 47000), changes = jolt(out, 47000, 96000);
    std::printf("  bend of the wave: %.5f steady, at most %.5f where the boost changes\n", steady, changes);
    CHECK(changes < 3 * steady);
}

TEST(mix_stage_attack_keeps_the_wave) {  // a loud note's first waves are turned down, not cut off flat
    constexpr double kW = 2 * 3.14159265358979323846 * 100 / 48000;
    MixStage m(48000);
    m.setVolume(1, 2);
    std::vector<float> out;
    for (int i = 0; i < 24000; ++i) {
        double in[10] = {};
        in[0] = i < 9600 ? 0 : 4 * std::sin(kW * (i - 9600));
        float y[10];
        m.process(in, y);
        out.push_back(y[0]);
    }
    int flat = 0, run = 0;
    for (size_t i = 9601; i < out.size(); ++i) {
        run = out[i] == out[i - 1] && std::abs(out[i]) > .9f ? run + 1 : 0;
        flat = std::max(flat, run);
    }
    std::printf("  longest flat top: %d samples\n", flat);
    CHECK(flat < 4);
}

TEST(ram_copy_does_not_grow) {  // for saving while the audio waits at the lock
    auto e = engine();
    std::vector<uint8_t> v(k2::Machine::kRamBytes);
    const uint8_t* at = v.data();
    e->machine().write8(0x400001, 7);  // some P/RAM, so that all of it is copied
    e->copyRam(v);
    CHECK(v.data() == at && v == e->ram() && v.size() == k2::Machine::kRamBytes);
}

TEST(engine_24_voices_resume_sample_input) {
    auto fast = engine(), reference = engine();
    reference->machine().hobbes.translates = false;
    for (auto* e : {fast.get(), reference.get()}) {
        auto& m = e->machine();
        for (int n = 0; n < 24; ++n) {
            TestRom::start(m, n, 0, 4800, n % 4, 14000 + 709 * n);
            // Keep the output connected, but feed it from an unused bus.
            m.write16(0x680000 + 32 * n + 20, (1 << 10) | (7 << 4) | (5 << 1));
        }
    }
    CHECK(play(*fast, 1024, 128) == play(*reference, 1024, 128));
    for (int n = 0; n < 24; ++n) {
        CHECK(!fast->machine().hobbes.needsInput(n));
        CHECK(reference->machine().hobbes.needsInput(n));
        for (auto* e : {fast.get(), reference.get()}) {
            auto& m = e->machine();
            m.write16(0x680000 + 32 * n + 22, 0x49);  // pan only
            CHECK(m.hobbes.needsInput(n) == (e == reference.get()));
            m.write16(0x680000 + 32 * n + 20, (1 << 10) | (6 << 4) | (5 << 1));
            CHECK(m.hobbes.needsInput(n));  // first frame after rewiring
        }
    }
    const auto heard = play(*fast, 1024, 128);
    CHECK(heard == play(*reference, 1024, 128));
    CHECK(loudest(heard[2]) > .01);  // dry A, independent of the effects volume
}
