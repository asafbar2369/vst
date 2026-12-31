#pragma once
// From the converted pairs to the ten outputs: Mix with its volume and boost, and the separate outputs A to D.
// The boost has a limiter that looks kLookMs ahead. It turns the mix down over that time instead of within one sample, which
// cut the tops off loud waves, and goes back smoothly also when the boost is switched off, which was a click.
// None of this is in a K2000: it is there because a host's full scale is lower than what 24 voices can add up to.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace k2::app {

class MixStage {
public:
    static constexpr int kIn = 10, kOut = 10;  // in: pairs A to D for Mix, then pair A for its own output
    static constexpr double kFull = .25;       // the mix with the volume full up: a usual chord peaks near -12 dB
    static constexpr double kCeiling = .98;
    static int look(double rate) { return int(std::ceil(rate * .001)); }  // frames that all outputs are late

    explicit MixStage(double rate) : look_(look(rate)), release_(5 / rate), delay_(size_t(look_ + 1) * kIn), need_(size_t(look_ + 1), 1.),
                                     smooth_(size_t(look_ + 1), kUnit), sum_(kUnit * (look_ + 1)) {}

    // The slider, 0 to 1, and a factor. Above 1 the peaks are held below full scale.
    void setVolume(float position, float boost = 1) {
        hold_ = boost > 1;
        const double target = kFull * double(position) * double(position) * double(boost);
        if (target == target_) return;
        target_ = target;
        step_ = (target_ - gain_) / kRamp;
        ramp_ = kRamp;
    }
    void copyVolume(const MixStage& o) {  // to another rate: at once, with the audio stopped
        gain_ = target_ = o.target_;
        hold_ = o.hold_;
    }

    void process(const double in[kIn], float out[kOut]) {
        if (ramp_) gain_ = --ramp_ ? gain_ + step_ : target_;
        double* slot = &delay_[size_t(at_) * kIn];
        double mix[2] = {(in[0] + in[2] + in[4] + in[6]) * gain_, (in[1] + in[3] + in[5] + in[7]) * gain_};
        slot[0] = mix[0];
        slot[1] = mix[1];
        slot[2] = in[8];
        slot[3] = in[9];
        for (int k = 2; k < 8; ++k) slot[k + 2] = in[k];

        // The least gain that any sample in the delay needs, back up within a second, then its mean over the delay: when a
        // peak leaves the delay, every value in that mean is at most what the peak needs.
        const double peak = std::max(std::abs(mix[0]), std::abs(mix[1]));
        need_[size_t(at_)] = hold_ && peak > kCeiling ? kCeiling / peak : 1.;
        if (need_[size_t(at_)] <= least_) least_ = need_[size_t(at_)], leastAge_ = 0;
        else if (++leastAge_ > look_) {
            least_ = 2;
            for (int k = 0; k <= look_; ++k)  // from the oldest to the newest: of equal ones the newest counts
                if (const double v = need_[size_t((at_ + 1 + k) % (look_ + 1))]; v <= least_) least_ = v, leastAge_ = look_ - k;
        }
        level_ = std::min(least_, level_ + (1 - level_) * release_);
        if (level_ > 1 - 1e-7 && least_ >= 1) level_ = 1;
        const int64_t now = int64_t(level_ * double(kUnit));  // whole numbers: the sum stays exact
        sum_ += now - smooth_[size_t(at_)];
        smooth_[size_t(at_)] = now;

        at_ = at_ == look_ ? 0 : at_ + 1;
        const double* old = &delay_[size_t(at_) * kIn];
        const double limit = double(sum_) / (double(kUnit) * (look_ + 1));
        out[0] = float(old[0] * limit);
        out[1] = float(old[1] * limit);
        for (int k = 2; k < kOut; ++k) out[k] = float(old[k]);
    }

private:
    static constexpr int kRamp = 480;
    static constexpr int64_t kUnit = int64_t(1) << 40;
    int look_, at_ = 0, ramp_ = 0, leastAge_ = 0;
    double release_, gain_ = kFull, target_ = kFull, step_ = 0, least_ = 1, level_ = 1;
    bool hold_ = false;
    std::vector<double> delay_, need_;
    std::vector<int64_t> smooth_;
    int64_t sum_;
};

}  // namespace k2::app
