#pragma once
// The machine's 48 kHz to the host's rate. A windowed sinc (Kaiser, beta 9), cutoff 0.92 of the lower rate's half,
// 512 phases with straight lines between them; 64 taps, more in proportion when the rate goes down.
// The filter is TS Reborn's; the buffers here are fixed, for the audio thread.
#include <cstdint>
#include <vector>

namespace k2::app {

class Resampler {
public:
    static constexpr int kChannels = 10, kMaxPush = 1024;
    explicit Resampler(double outRate);  // whole Hz
    int needed(int outFrames) const;     // input frames to push before pull(outFrames); must not exceed kMaxPush
    void push(const double (*in)[kChannels], int frames);
    void pull(double (*out)[kChannels], int frames);
    static int half(double outRate);
    double delay() const { return half_; }  // input frames from input to output; 0 at 48 kHz

private:
    int64_t rate_;
    int half_ = 0;  // input frames on either side of an output
    int64_t in_ = 0, out_ = 0;  // frames so far
    size_t size_;               // of the history: a power of two
    std::vector<float> table_;  // kPhases + 1 rows of 2 * half_
    std::vector<double> history_;  // written twice, size_ frames apart, so that every stretch is in one piece
};

}  // namespace k2::app
