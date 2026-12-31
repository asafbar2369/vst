// The effects DSP's arithmetic, with microcode written for these tests: no ROM needed.
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "check.h"
#include "fx/fx_dsp.h"

namespace {

using Stereo = std::array<double, 2>;

// Operations: what to do with the term chosen by the operation before, and in the low digit the term for the next one.
enum : int { Add = 0x10, Keep = 0x20, Out = 0x40, Store = 0x80 };
enum : int { Read = 0, Half = 1, Input = 3, None = 4, Eighth = 7, Quarter = 8, Again = 9, Older = 10 };

struct Unit {
    k2::FxDsp dsp;
    std::vector<uint16_t> code = std::vector<uint16_t>(240, Keep | None);

    Unit() { dsp.reset(); }
    void op(int k, int bits) { code[size_t(k)] = uint16_t((code[size_t(k)] & 0xFF00) | bits); }
    void address(int pair, int delay) {  // the memory word that is read at the end of the pair, and written behind it
        const auto a = uint16_t(-delay);
        code[size_t(pair * 2)] = uint16_t((code[size_t(pair * 2)] & 0xFF) | a << 8);
        code[size_t(pair * 2 + 1)] = uint16_t((code[size_t(pair * 2 + 1)] & 0xFF) | (a & 0xFF00));
    }
    void load() {
        for (int k = 0; k < 240; ++k) {
            dsp.latch(0, uint8_t(code[size_t(k)] >> 8));
            dsp.latch(1, uint8_t(code[size_t(k)]));
            dsp.latch(2, uint8_t(k));
            dsp.latch(3, 0x40);
            dsp.latch(3, 0x60);
        }
        dsp.latch(3, 0x40);  // bank 0, no chorus counter
    }
    // out = in + 7/8 of itself, `delay` samples ago
    void comb(int delay) {
        address(0, delay);
        op(1, Keep | Input);
        op(2, Add | Half);
        op(3, Keep | Add | Again);
        op(4, Keep | Add | Again);
        op(5, Keep | Add | Store | Out | None);
        address(2, 0);
        op(6, Keep | Store | Out | None);
        load();
    }
    std::vector<Stereo> play(const std::vector<double>& in) {
        std::vector<Stereo> v(in.size());
        for (size_t i = 0; i < in.size(); ++i) dsp.sample(in[i], v[i].data());
        return v;
    }
};

std::vector<double> noise(size_t n, double level) {
    std::vector<double> v(n);
    uint32_t x = 1;
    for (double& y : v) y = level * double(int32_t(x = x * 1664525 + 1013904223)) / 2147483648.;
    return v;
}

double decibels(double power) { return 10 * std::log10(power + 1e-30); }

}  // namespace

TEST(fx_words_pass_through_is_16_bits) {  // the converter's width, both ways, and its ends
    Unit u;
    u.op(1, Keep | Input);
    u.op(2, Add | Out | None);
    u.op(3, Keep | Out | None);
    u.load();
    for (double x : {0., 1 / 32768., -1 / 32768., .4 / 32768, .6 / 32768, .25, -.7, 1., -1.}) {
        Stereo y;
        u.dsp.sample(x, y.data());
        const double want = std::clamp(std::floor(x * 32768 + .5), -32768., 32767.) / 32768;
        CHECK(y[0] == want && y[1] == want);
    }
}

TEST(fx_words_saturate) {  // the sum stops at full scale and does not wrap
    for (double x : {.7, -.7}) {
        Unit u;
        u.op(1, Keep | Input);
        u.op(3, Keep | Input);
        u.op(2, Add | None);
        u.op(4, Keep | Add | Out | None);
        u.op(5, Keep | Out | None);
        u.load();
        Stereo y;
        u.dsp.sample(x, y.data());
        CHECK(y[0] == (x > 0 ? 32767 / 32768. : -1) && y[1] == y[0]);
    }
}

TEST(fx_words_memory_is_20_bits) {  // a sum of 1/16 of the converter's step comes back from the memory, 1/32 does not
    for (int more : {0, 1}) {
        Unit u;
        u.dsp.arithmetic.guard = 4;
        u.op(1, Keep | Input);          // term = in
        u.op(2, Eighth | Keep);         // nothing: the term is cut to 1/8 behind it
        u.op(3, Keep | (more ? Quarter : Again));  // skipped; 1/32 or 1/16
        u.op(4, Add | None);
        u.op(5, Keep | Store | None);
        u.address(2, 0);
        u.op(6, Keep | Store | None);
        // Read one sample later and added up 16 times: large enough for the converter.
        u.address(10, 1);
        u.op(21, Keep | None);
        for (int k = 22; k < 38; ++k) u.op(k, (k > 22 ? Keep | Add : 0) | Read);
        u.address(18, 1);
        for (int k = 23; k < 38; k += 2) u.address(k / 2, 1);
        u.op(38, Keep | Add | Out | None);
        u.op(39, Keep | Out | None);
        u.load();
        const auto y = u.play({1 / 32768., 0, 0});
        CHECK(y[1][0] == (more ? 0 : 1 / 32768.));
    }
}

TEST(fx_words_comb_follows_the_exact_one) {
    const auto in = noise(200000, .1);
    for (int guard : {0, 4, 8}) {
        Unit exact, words;
        exact.dsp.arithmetic.exact = true;
        words.dsp.arithmetic.guard = guard;
        exact.comb(1499);
        words.comb(1499);
        const auto a = exact.play(in), b = words.play(in);
        double mean = 0, power = 0, signal = 0;
        for (size_t i = 20000; i < in.size(); ++i) mean += b[i][0] - a[i][0];
        mean /= double(in.size() - 20000);
        for (size_t i = 20000; i < in.size(); ++i) {
            const double d = b[i][0] - a[i][0] - mean;
            power += d * d, signal += a[i][0] * a[i][0];
        }
        const double error = decibels(power / double(in.size() - 20000)), ideal = decibels(1 / 32768. / 32768 / 12);
        std::printf("  registers of %d bits: error %.1f dB below full scale (one 16-bit converter: %.1f), offset %.2f steps, signal %.1f dB\n", 20 + guard,
                    error, ideal, mean * 32768, decibels(signal / double(in.size() - 20000)));
        CHECK(error > ideal - 1 && error < ideal + 12);  // two conversions, and the first one goes round the loop
        CHECK(std::abs(mean) < 3 / 32768.);
    }
}

TEST(fx_words_tail_ends) {  // after the last echo nothing moves but whole steps of the converter's last bit
    for (int guard : {0, 4, 8}) {
        Unit u;
        u.dsp.arithmetic.guard = guard;
        u.comb(1499);
        u.play(noise(20000, .5));
        u.play(std::vector<double>(33333 * 12));  // 12 s
        const auto y = u.play(std::vector<double>(33333));
        double low = 1, high = -1;
        for (const Stereo& v : y) low = std::min(low, v[0]), high = std::max(high, v[0]);
        std::printf("  registers of %d bits: the tail stays between %.0f and %.0f steps\n", 20 + guard, low * 32768, high * 32768);
        CHECK(low >= -2 / 32768. && high <= 1 / 32768.);
    }
}

TEST(fx_words_silence_is_silent) {
    Unit u;
    u.comb(37);
    for (const Stereo& v : u.play(std::vector<double>(100000))) CHECK(v[0] == 0 && v[1] == 0);
}
