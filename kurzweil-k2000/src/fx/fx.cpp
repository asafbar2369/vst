#include "fx/fx.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace k2 {

namespace {

constexpr double kPi = 3.14159265358979323846, kUnitRate = 1e6 / 30;
constexpr int kByteCycles = 320;  // 31,250 baud at 1 MHz

using Complex = std::complex<double>;

// Service manual, audio board sheets 4 to 6. R - C1 to ground - R - C2 from the output - R - C3 to ground, unity follower.
Complex threePole(Complex s) {
    constexpr double r = 3740, c1 = 4.7e-9, c2 = 18e-9, c3 = 220e-12;
    const Complex b = 1. + s * r * c3, i = s * c3 + (b - 1.) * s * c2, a = b + r * i;
    return 1. / (a + r * (i + a * s * c1));
}

// Treble boost of the input mixer, two stages.
Complex before(double f) {
    const Complex s(0, 2 * kPi * f), x = s * 11300. * 8.2e-9, y = s * 11300. * 1.2e-9, t = threePole(s);
    return (1. + x / (1. + x) + y / (1. + y)) * t * t;
}

// Treble cut, two stages, and the output that holds each sample.
Complex after(double f) {
    const Complex s(0, 2 * kPi * f), x = s * 15000. * 5.6e-9, t = threePole(s);
    const double w = kPi * f / kUnitRate;
    return (1. + x) / (1. + 2. * x) * t * t * (w ? std::sin(w) / w : 1);
}

// The impulse response of a filter, band-limited to half the unit's rate, at a time in seconds.
double response(Complex (*filter)(double), double t) {
    constexpr double step = 50, edge = kUnitRate / 2, slope = 1300;
    double sum = filter(0).real() / 2;
    for (double f = step; f < edge + slope; f += step) {
        const double c = f < edge - slope ? 1 : std::cos(kPi / 4 * (f - edge + slope) / slope);
        sum += c * c * (filter(f) * std::polar(1., 2 * kPi * f * t)).real();
    }
    return 2 * step * sum;
}

// Rounded, so that every compiler gives the same sound.
double weight(double v) { return std::floor(v * 1073741824. + .5) / 1073741824.; }

// 2^x for x <= 0, the same on every compiler.
double exp2(double x) {
    if (x < -40) return 0;
    double scale = 1;
    for (; x < -1; ++x) scale *= .5;
    const double y = x * .693147180559945309;
    double term = 1, sum = 1;
    for (int k = 1; k < 15; ++k) sum += term *= y / k;
    return sum * scale;
}

}  // namespace

const FxFilters& FxFilters::get() {
    static const FxFilters filters = [] {
        FxFilters f;
        for (int p = 0; p < 25; ++p)
            for (int k = 0; k < kTaps; ++k)
                f.in[size_t(p)][size_t(kTaps - 1 - k)] = weight(response(before, (p / 25. + k - kInAhead) / 48000) / 48000);
        for (int p = 0; p < 36; ++p)
            for (int k = 0; k < kTaps; ++k)
                f.out[size_t(p)][size_t(kTaps - 1 - k)] = weight(response(after, (p / 36. + k - kOutAhead) / kUnitRate) / kUnitRate);
        return f;
    }();
    return filters;
}

Fx::Fx(std::vector<uint8_t> rom)
    : rom_(std::move(rom)), emptySocket_(std::all_of(rom_.begin(), rom_.end(), [](uint8_t v) { return v == 0xFF; })),
      filters_(FxFilters::get()) {
    cpu_.read = [this](uint16_t a) { return a < 0x2000 ? ram_[a] : rom_[a]; };
    cpu_.write = [this](uint16_t a, uint8_t v) {
        if (a < 0x2000) ram_[a] = v;
        if (a >= 0x200 && a < 0x400) dsp_.latch(a & 3, v);
    };
    cpu_.port = [this](uint8_t v) {
        dsp_.counterOn(v & 0x10);
        muted_ = !(v & 8);
        levels(-1, effectTarget_);
    };
    reset();
}

void Fx::reset() {
    queueIn_ = queueOut_ = 0;
    cycles_ = nextByte_ = spent_ = 0;
    now_ = 3600;  // away from 0, so that nothing below is negative
    unit_ = 2484;
    heard_.fill(0);
    left_.fill(0);
    right_.fill(0);
    dry_.fill({});
    effectTarget_ = 0;
    muted_ = true;
    dryLevel_ = effectLevel_ = {-127 / 2., -127 / 2., -127 / 2.};
    dsp_.reset();
    cpu_.reset();
}

void Fx::hear(uint8_t byte) {
    if (cpu_.listening() && queueIn_ - queueOut_ < queue_.size()) queue_[queueIn_++ % queue_.size()] = byte;
}

void Fx::levels(int dry, int effect) {
    if (dry >= 0) dryLevel_.target = (std::min(dry, 127) - 127) / 2.;
    effectTarget_ = std::min(effect, 127);
    effectLevel_.target = muted_ ? -100 : (effectTarget_ - 127) / 2.;
}

// The control voltage, in dB, passes two stages of 220k and .1 uF.
double Fx::Level::next() {
    constexpr double k = 9.46521462665495e-4;  // 1 - exp(-1 / (48000 * .022))
    a += k * (target - a);
    b += k * (a - b);
    if (std::abs(b - target) < 1e-9 && std::abs(a - target) < 1e-9) a = b = target;
    return exp2(b / 6.02059991327962390);
}

void Fx::tick() {
    for (cycles_ += 30; spent_ < cycles_;) {
        if (queueIn_ != queueOut_ && spent_ >= nextByte_ && cpu_.listening() && cpu_.receive(queue_[queueOut_ % queue_.size()])) {
            ++queueOut_;
            nextByte_ = spent_ + kByteCycles;
        }
        cpu_.irq(dsp_.irq());
        spent_ += cpu_.step();
    }
    const uint64_t at = unit_ * 36 / 25 + FxFilters::kInAhead;
    const auto& row = filters_.in[unit_ * 36 % 25];
    double in = 0, out[2];
    for (size_t k = 0; k < row.size(); ++k) in += row[k] * heard_[(at - (row.size() - 1) + k) % heard_.size()];
    dsp_.sample(std::clamp(in, -1., 1.), out);
    left_[unit_ % left_.size()] = out[0];
    right_[unit_ % right_.size()] = out[1];
    ++unit_;
}

static constexpr double kFull = Fx::kVoices * 8 / 6;  // the unit's converters reach 8 V

void Fx::sample(const double pairA[2], double out[2]) {
    dry_[now_ % dry_.size()] = {pairA[0], pairA[1]};
    const auto& dry = dry_[(now_ - kDelay) % dry_.size()];
    const double d = dryLevel_.next();
    // emptySockets() supplies erased bytes for a missing effects ROM. Keep the analog
    // dry path and its latency, without executing a blank CPU and DSP program.
    if (emptySocket_) {
        out[0] = d * dry[0];
        out[1] = d * dry[1];
        ++now_;
        return;
    }
    heard_[now_ % heard_.size()] = (pairA[0] + pairA[1]) / kFull;
    while (unit_ * 36 / 25 + FxFilters::kInAhead <= now_) tick();
    const uint64_t at = (now_ - kDelay) * 25, first = at / 36 + FxFilters::kOutAhead - (FxFilters::kTaps - 1);
    const auto& row = filters_.out[at % 36];
    double left = 0, right = 0;
    for (size_t k = 0; k < row.size(); ++k) {
        left += row[k] * left_[(first + k) % left_.size()];
        right += row[k] * right_[(first + k) % right_.size()];
    }
    // back by kFull * 6/8 (volts), then 20k into the effect's amplifier and 15k behind it: 8/6 * 15/20 = 1
    const double e = effectLevel_.next();
    out[0] = d * dry[0] + e * left * kVoices;
    out[1] = d * dry[1] + e * right * kVoices;
    ++now_;
}

}  // namespace k2
