#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <memory>

#include "check.h"
#include "fx/fx.h"
#include "hobbes_ref.h"

namespace {

using Stereo = std::array<double, 2>;

std::unique_ptr<k2::Fx> blank() {
    auto rom = readFile(K2_ROM_DIR "/fx.bin");
    if (rom.size() == 0x10000) return std::make_unique<k2::Fx>(std::move(rom));
    BLOCKED("effects ROM");
    return nullptr;
}

std::vector<Stereo> play(k2::Fx& fx, double seconds, double level = 0) {  // level: of the noise at the input
    Draws d;
    std::vector<Stereo> y(size_t(seconds * 48000));
    for (Stereo& v : y) {
        const double x = level ? level * d.next() / 2147483648. : 0, in[2] = {x, x};
        fx.sample(in, v.data());
    }
    return y;
}

double decibels(const std::vector<Stereo>& y, int side, size_t from, size_t count) {
    double sum = 1e-30;
    for (size_t i = from; i < from + count; ++i) sum += y[i][size_t(side)] * y[i][size_t(side)] / double(count);
    return 10 * std::log10(sum);
}

// What the OS sends on the scanner's line during a hard reset, at its own times, heard by a new unit; its battery RAM afterwards.
const std::array<uint8_t, 0x2000>* resetRam() {
    static const auto ram = []() -> std::unique_ptr<std::array<uint8_t, 0x2000>> {
        auto m = firmwareMachine(testOs(), Effects);
        auto fx = m ? blank() : nullptr;
        if (!m || !fx) return nullptr;
        std::vector<std::pair<uint64_t, uint8_t>> sent;
        m->onDevice = [&](const k2::BusEvent& e) {
            if (e.write && e.addr == 0x400199) sent.push_back({e.cycle * 3 / 1000, uint8_t(e.value)});
        };
        CHECK(hardReset(*m));
        CHECK(sent.size() > 15000);
        size_t next = 0;
        const Stereo silence{};
        Stereo out;
        for (uint64_t t = 0; next < sent.size() || t < sent.back().first + 48000; ++t) {
            for (; next < sent.size() && sent[next].first <= t; ++next) fx->hear(sent[next].second);
            fx->sample(silence.data(), out.data());
        }
        return std::make_unique<std::array<uint8_t, 0x2000>>(fx->ram());
    }();
    return ram.get();
}

// A unit with the K2000's effects in its battery RAM and one of them chosen, as the OS does it after power on.
std::unique_ptr<k2::Fx> loaded(int effect, int dry = 127, int wet = 127) {
    auto fx = blank();
    const auto* ram = resetRam();
    if (!fx || !ram) return nullptr;
    fx->ram() = *ram;
    fx->reset();
    fx->levels(dry, wet);
    play(*fx, 2);
    fx->hear(0xCF);
    fx->hear(uint8_t(effect - 1));
    play(*fx, 2);
    return fx;
}

uint64_t hashOf(const k2::Fx& fx) {
    Fnv f;
    for (int k = 0; k < 240; ++k)
        if (k != 2 && k != 3 && k != 8 && k != 9) f.add(fx.effect()[k]);  // those four belong to the sweep
    return f.h;
}

}  // namespace

TEST(fx_loads_effects) {
    for (const RefCase& c : refCases("load", "fx_ref.txt")) {
        auto fx = loaded(int(c.a));
        if (!fx) return;
        CHECK_EQ(hashOf(*fx), c.hash);
    }
}

TEST(fx_parameter) {
    int effect = 0;
    std::unique_ptr<k2::Fx> fx;
    for (const RefCase& c : refCases("control", "fx_ref.txt")) {
        if (int(c.a) != effect) fx = loaded(effect = int(c.a));
        if (!fx) return;
        fx->hear(0xCF);  // the effect as it was
        fx->hear(uint8_t((effect + 1) % 47));
        fx->hear(0xCF);
        fx->hear(uint8_t(effect - 1));
        play(*fx, .6);
        for (int byte : {0xBF, int(c.b), int(c.code)}) fx->hear(uint8_t(byte));
        play(*fx, .1);
        CHECK_EQ(hashOf(*fx), c.hash);
    }
}

TEST(fx_filters) {
    const auto gain = [](const auto& rows, double rate, double f) {  // from the time each weight stands for
        double least = 1e9, most = 0;
        for (const auto& row : rows) {
            std::complex<double> sum = 0;
            for (size_t k = 0; k < row.size(); ++k) sum += row[k] * std::polar(1., 2 * 3.14159265358979323846 * f * double(k) / rate);
            least = std::min(least, std::abs(sum));
            most = std::max(most, std::abs(sum));
        }
        CHECK(20 * std::log10(most / least) < .2 || f > 15000);  // no row louder than another
        return 20 * std::log10(most);
    };
    const auto& f = k2::FxFilters::get();
    for (const RefCase& c : refCases("before", "fx_ref.txt"))
        CHECK(std::abs(gain(f.in, 48000, c.a) - double(int64_t(c.hash)) / 100) < (c.a <= 12000 ? .5 : 1.5));
    for (const RefCase& c : refCases("after", "fx_ref.txt"))
        CHECK(std::abs(gain(f.out, 1e6 / 30, c.a) - double(int64_t(c.hash)) / 100) < (c.a <= 12000 ? .5 : 1.5));
}

TEST(fx_response) {
    const auto refs = refCases("level", "fx_ref.txt");
    double worst = 0;
    for (size_t first = 0; first < refs.size(); first += 80) {  // two sides of 40 blocks of 50 ms, from an impulse on
        const int effect = int(refs[first].a);
        const bool moving = effect != 1 && effect != 2 && effect != 16;  // echoes cross the edge between blocks at other times
        auto fx = loaded(effect, 0, 127);
        if (!fx) return;
        fx->arithmetic().exact = true;  // as the reference was calculated; below -72 dB the real converters' steps would show
        std::vector<Stereo> y(96000 + k2::Fx::kDelay);
        for (size_t i = 0; i < y.size(); ++i) {
            const Stereo x = i ? Stereo{} : Stereo{.5, .5};
            fx->sample(x.data(), y[i].data());
        }
        for (size_t k = first; k < first + 80; ++k) {
            const RefCase& c = refs[k];
            const double want = double(int64_t(c.hash)) / 100, got = decibels(y, int(c.b), k2::Fx::kDelay + c.code * 2400, 2400);
            if (want < -110) continue;  // the first block is near -50
            double low = want, high = want;
            for (size_t n : {k - (c.code > 0), k + (c.code < 39)})
                if (moving) low = std::min(low, double(int64_t(refs[n].hash)) / 100), high = std::max(high, double(int64_t(refs[n].hash)) / 100);
            const double off = std::max({low - got, got - high, 0.});
            if (off > (moving ? 1 : .5)) std::printf("  effect %d side %u block %u: %.2f dB, not %.2f\n", effect, c.b, c.code, got, want);
            CHECK(off < (moving ? 1 : .5));
            worst = std::max(worst, off);
        }
    }
    std::printf("  worst %.2f dB\n", worst);
}

TEST(fx_chorus) {
    // Medium Chorus moves the pitch of its delayed voice by speed / 16 samples every 71 (decode/effects.py): 12.2 cents.
    auto fx = loaded(21, 0);
    if (!fx) return;
    constexpr double pi = 3.14159265358979323846;
    std::vector<std::complex<double>> z;  // the 1 kHz tone, 12 ms at a time
    for (int i = 0; i < 48000 * 4; ++i) {
        if (i % 576 == 0) z.push_back(0);
        const Stereo x{.2 * std::sin(2 * pi * i / 48), .2 * std::sin(2 * pi * i / 48)};
        Stereo y;
        fx->sample(x.data(), y.data());
        z.back() += y[0] * std::polar(1., -2 * pi * i / 48);
    }
    std::vector<double> cents;
    for (size_t i = 10; i < z.size(); ++i) cents.push_back(1200 * std::log2(1 + std::arg(z[i] / z[i - 1]) / (2 * pi * .012 * 1000)));
    std::sort(cents.begin(), cents.end());
    const double low = cents[cents.size() / 10], high = cents[cents.size() * 9 / 10];
    std::printf("  effect 21 moves %.1f to %.1f cents\n", low, high);
    CHECK(std::abs(low + 12.2) < 1 && std::abs(high - 12.2) < 1);
}

TEST(fx_dry) {
    auto fx = blank();
    if (!fx) return;
    fx->levels(127, 0);
    play(*fx, 1.5);
    Draws d;
    std::vector<Stereo> in, out(1000);
    for (Stereo& v : out) {
        in.push_back({d.next() / 2147483648., d.next() / 2147483648.});
        fx->sample(in.back().data(), v.data());
    }
    for (size_t i = k2::Fx::kDelay; i < out.size(); ++i) CHECK(out[i] == in[i - k2::Fx::kDelay]);
}

TEST(fx_headroom) {  // several loud voices together get as much effect as one: factory songs reach 5.6 on a side
    auto soft = loaded(1, 0), loud = loaded(1, 0);
    if (!soft) return;
    const auto a = play(*soft, 1, .01), b = play(*loud, 1, 2.5);
    const double more = decibels(b, 0, 24000, 24000) - decibels(a, 0, 24000, 24000);
    std::printf("  %.2f dB louder, not %.2f\n", more, 20 * std::log10(250.));
    CHECK(std::abs(more - 20 * std::log10(250.)) < .1);
}

TEST(fx_loud) {
    auto fx = loaded(1, 0);
    if (!fx) return;
    double most = 0;
    for (const Stereo& v : play(*fx, 1, 40)) most = std::max({most, std::abs(v[0]), std::abs(v[1])});
    std::printf("  loudest %.2f\n", most);
    CHECK(most > 3 && most < 16);  // one converter's full scale, and what a filter adds to a clipped wave
    const auto tail = play(*fx, 12);
    CHECK(decibels(tail, 0, tail.size() - 4800, 4800) < -60);
}

TEST(fx_dies_away) {  // Swimming Delay has 20 % feedback, Cavernous Hall a long reverb: neither rings for ever
    for (int effect : {37, 38}) {
        auto fx = loaded(effect, 0);
        if (!fx) return;
        play(*fx, 1, .5);
        const auto y = play(*fx, 12);
        const double tail = decibels(y, 0, y.size() - 4800, 4800);
        std::printf("  effect %d: %.1f dB after 12 s\n", effect, tail);
        CHECK(tail < -90);
    }
}

TEST(fx_silent_while_loading) {
    auto fx = loaded(4, 0);  // a long reverb
    if (!fx) return;
    play(*fx, 1, .5);
    fx->hear(0xCF);
    fx->hear(0);
    const auto y = play(*fx, .5);
    CHECK(decibels(y, 0, 4800, 1200) < -100);
    CHECK(decibels(y, 0, 19200, 4800) < -100);  // no old tail in the new effect
    CHECK(decibels(play(*fx, 1, .5), 0, 24000, 24000) > -50);
}

TEST(fx_speed) {
    auto fx = loaded(21);
    if (!fx) return;
    const auto start = std::chrono::steady_clock::now();
    play(*fx, 10, .1);
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("  %.1f %% of a core\n", took * 10);
    CHECK(took < 5);  // the target is .5; a busy computer must not fail the suite
}

TEST(fx_empty_socket_preserves_dry_path) {
    auto empty = std::make_unique<k2::Fx>(std::vector<uint8_t>(0x10000, 0xFF));
    // An idle processor looping at $E000, with an unprogrammed DSP.
    std::vector<uint8_t> rom(0x10000);
    rom[0xFFFE] = 0xE0;
    rom[0xE000] = 0x20;
    rom[0xE001] = 0xFE;
    auto idle = std::make_unique<k2::Fx>(std::move(rom));
    for (int dry : {127, 50, 0, 100}) {
        for (auto* fx : {empty.get(), idle.get()}) fx->levels(dry, 127);
        for (int i = 0; i < 4096; ++i) {
            Stereo in{double(i % 53) / 53., -double(i % 71) / 71.}, a, b;
            empty->sample(in.data(), a.data());
            idle->sample(in.data(), b.data());
            CHECK(a == b);
        }
    }
}
