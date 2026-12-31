#pragma once
// The output stage that takes constant offsets away: two 2.3 Hz highpasses, measured in a recording
// (decode/NOTES.md, "Offsets and the output stage"). Where they sit in the K2000 is not known.
#include <cmath>

namespace k2 {

template <int N>
class PairFilter {  // for each side of each pair
public:
    void process(double pairs[N]) {
        for (Stage& s : stage_)
            for (int i = 0; i < N; ++i) {
                s.y[i] = gain_ * (pairs[i] - s.x[i]) + pole_ * s.y[i];
                s.x[i] = pairs[i];
                pairs[i] = s.y[i];
            }
    }

private:
    struct Stage {
        double x[N] = {}, y[N] = {};
    } stage_[2];
    double k_ = std::tan(3.14159265358979323846 * 2.3 / 48000), gain_ = 1 / (1 + k_), pole_ = (1 - k_) / (1 + k_);
};

class Output {  // the main mix: the pairs added
public:
    void process(const double in[8], float out[2]) {  // not clipped
        double x[2] = {in[0] + in[2] + in[4] + in[6], in[1] + in[3] + in[5] + in[7]};
        filter_.process(x);
        out[0] = float(x[0]);
        out[1] = float(x[1]);
    }

private:
    PairFilter<2> filter_;
};

}  // namespace k2
