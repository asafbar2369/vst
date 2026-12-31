#include "app/resampler.h"

#include <algorithm>
#include <cmath>

namespace k2::app {

namespace {

constexpr int kPhases = 512, kBaseHalf = 32;
constexpr int64_t kInRate = 48000;
constexpr double kPi = 3.14159265358979323846, kBeta = 9;

double bessel0(double x) {
    double term = 1, sum = 1;
    for (int k = 1; k < 60; ++k) sum += term *= x * x / (4. * k * k);
    return sum;
}

}  // namespace

int Resampler::half(double outRate) {
    const int64_t rate = std::llround(outRate);
    return rate == kInRate ? 0 : int(std::max<int64_t>(kBaseHalf, (kBaseHalf * kInRate + rate - 1) / rate));
}

Resampler::Resampler(double outRate) : rate_(std::llround(outRate)), half_(half(outRate)), size_(1) {
    while (size_ < size_t(2 * half_ + kMaxPush)) size_ *= 2;
    history_.resize(2 * size_ * kChannels);
    const double cutoff = .92 * double(std::min(kInRate, rate_)) / double(kInRate);  // of half the input rate
    std::vector<double> h(size_t(2 * half_));
    for (int phase = 0; phase <= kPhases && half_; ++phase) {
        double sum = 0;
        for (int k = 0; k < 2 * half_; ++k) {
            const double d = k - (half_ - 1) - double(phase) / kPhases, r = d / half_;
            const double sinc = std::abs(d) < 1e-12 ? cutoff : std::sin(kPi * cutoff * d) / (kPi * d);
            sum += h[size_t(k)] = sinc * bessel0(kBeta * std::sqrt(std::max(0., 1 - r * r)));
        }
        for (double v : h) table_.push_back(float(v / sum));
    }
}

int Resampler::needed(int outFrames) const {
    if (outFrames <= 0) return 0;
    return int(std::max<int64_t>(0, (out_ + outFrames - 1) * kInRate / rate_ + 1 - in_));
}

void Resampler::push(const double (*in)[kChannels], int frames) {
    for (int i = 0; i < frames; ++i, ++in_) {
        double* to = &history_[(size_t(in_) & (size_ - 1)) * kChannels];
        std::copy(in[i], in[i] + kChannels, to);
        std::copy(in[i], in[i] + kChannels, to + size_ * kChannels);
    }
}

void Resampler::pull(double (*out)[kChannels], int frames) {
    for (int i = 0; i < frames; ++i, ++out_) {
        const int64_t at = out_ * kInRate / rate_, rest = out_ * kInRate % rate_;
        if (!half_) {
            const double* x = &history_[(size_t(at) & (size_ - 1)) * kChannels];
            std::copy(x, x + kChannels, out[i]);
            continue;
        }
        // The output is the input half_ frames ago; its newest input frame is `at`.
        const double* x = &history_[(size_t(at - 2 * half_ + 1) & (size_ - 1)) * kChannels];
        const int64_t phase = rest * kPhases;
        const float* row = &table_[size_t(phase / rate_) * size_t(2 * half_)];
        const double blend = double(phase % rate_) / double(rate_);
        double sum[kChannels] = {};
        for (int k = 0; k < 2 * half_; ++k, x += kChannels) {
            const double c = double(row[k]) + blend * (double(row[k + 2 * half_]) - double(row[k]));
            for (int ch = 0; ch < kChannels; ++ch) sum[ch] += c * x[ch];
        }
        std::copy(sum, sum + kChannels, out[i]);
    }
}

}  // namespace k2::app
