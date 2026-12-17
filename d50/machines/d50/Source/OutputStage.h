#pragma once
// The D-50's output stage, from the LA32's 32 kHz sample clock to the host rate.
//
// The LA32 runs from a 32.768 MHz crystal and produces one stereo sample every 1024 clocks:
// 32 000 Hz exactly (MAME roland_d50.cpp; measured on a real D-50 to within about a cent by
// fm1-d50's RESEARCH.md against the Synthmania recordings). Everything the engine computes,
// including the chip's own aliasing on high synth notes, therefore happens at 32 kHz, and the
// only question left at the output is how those samples become a continuous signal.
//
// What is known about that path is modelled. What is not known is left out:
//  * The DAC holds each sample for a full period (a multibit converter without oversampling,
//    as every 1987 instrument at this rate was). Holding is a filter: |H(f)| = sinc(f / 32 kHz),
//    -1.4 dB at 10 kHz, -2.8 dB at 14 kHz. ZERO_ORDER_HOLD reproduces exactly that.
//  * Nothing above 16 kHz exists at 32 kHz, so the reconstruction is band-limited there. The
//    D-50's analogue anti-imaging filter has not been measured; a clean linear-phase low-pass
//    (pass band to ~14.5 kHz, stop band from 16 kHz, > 90 dB) stands in for it. No colouration,
//    noise or saturation is added.
// At a host rate of exactly 32 kHz the samples pass through untouched.
//
// The resampler is a windowed-sinc interpolator with a 2*kHalf-tap kernel, tabulated at
// kPhases sub-sample positions and interpolated linearly between them. Its latency is kHalf
// samples of 32 kHz (1.5 ms).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dc
{
class OutputStage
{
public:
    static constexpr double kChipRate = 32000.0;
    static constexpr int kHalf = 48;          // taps either side of the output instant
    static constexpr int kTaps = 2 * kHalf;
    static constexpr int kPhases = 512;       // kernel table resolution per input sample
    static constexpr int kRing = 256;         // input history, power of two >= kTaps + 2

    // zeroOrderHold: apply the DAC's sample-and-hold response (see above).
    void prepare (double hostRate, bool zeroOrderHold = true)
    {
        outRate = hostRate;
        step = kChipRate / hostRate;
        bypass = std::abs (hostRate - kChipRate) < 1.0e-6;
        // The kernel depends only on the rate and the hold switch; hosts call prepare often (FL
        // Studio on every transport start in some setups), so an unchanged one is kept.
        if (! bypass && (hostRate != kernelRate || zeroOrderHold != kernelZoh))
        {
            buildKernel (zeroOrderHold);
            kernelRate = hostRate;
            kernelZoh = zeroOrderHold;
        }
        reset();
    }

    void reset() noexcept
    {
        std::fill (std::begin (ringL), std::end (ringL), 0.0f);
        std::fill (std::begin (ringR), std::end (ringR), 0.0f);
        written = 0;
        // The first output instant sits kHalf samples behind the first input that will be written:
        // the window it reads is then entirely history (silence) plus what the engine produces next.
        pos = 0.0;
        base = -kHalf;
    }

    // Produces n host-rate samples into L/R (overwriting). gen(l, r) renders one 32 kHz sample.
    template <typename Gen>
    void process (float* L, float* R, int n, Gen&& gen) noexcept
    {
        if (bypass)
        {
            for (int i = 0; i < n; ++i) gen (L[i], R[i]);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            // Output instant: input index base + pos. Needs inputs up to floor(...) + kHalf.
            const int64_t centre = base + (int64_t) pos;
            const int64_t need = centre + kHalf;
            while (written <= need)
            {
                float l = 0.0f, r = 0.0f;
                gen (l, r);
                ringL[written & (kRing - 1)] = l;
                ringR[written & (kRing - 1)] = r;
                ++written;
            }
            const double frac = pos - std::floor (pos);
            const double ph = frac * kPhases;
            const int p0 = (int) ph;
            const float w = (float) (ph - p0);
            const float* k0 = &kernel[(size_t) p0 * kTaps];
            const float* k1 = &kernel[(size_t) (p0 + 1) * kTaps];
            float accL = 0.0f, accR = 0.0f;
            int64_t idx = centre - kHalf + 1;
            for (int t = 0; t < kTaps; ++t, ++idx)
            {
                const float h = k0[t] + (k1[t] - k0[t]) * w;
                const int r = (int) (idx & (kRing - 1));
                accL += ringL[r] * h;
                accR += ringR[r] * h;
            }
            L[i] = accL;
            R[i] = accR;
            pos += step;
            if (pos >= 1024.0)
            {
                const double whole = std::floor (pos);
                base += (int64_t) whole;
                pos -= whole;
            }
        }
    }

    // Kernel response at DC, for the tests (should be 1).
    double dcGain() const noexcept
    {
        double s = 0;
        for (int t = 0; t < kTaps; ++t) s += kernel[(size_t) t];
        return s;
    }
    bool isBypassed() const noexcept { return bypass; }

private:
    // h(x): the continuous kernel at distance x (in 32 kHz samples) from the output instant.
    // Tap t of phase p sits at x = frac - (t - kHalf + 1) for frac = p / kPhases.
    void buildKernel (bool zoh)
    {
        kernel.assign ((size_t) (kPhases + 1) * kTaps, 0.0f);
        // Cut-off as a fraction of the input rate: the -6 dB point at 15.25 kHz, or the host's
        // Nyquist when the host runs slower than the chip.
        const double nyqOut = 0.5 * outRate;
        const double fc = std::min (15250.0, 0.953 * nyqOut) / kChipRate;
        const double beta = 9.0;   // Kaiser window: ~90 dB stop band
        auto bessel0 = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 50; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
                if (term < 1.0e-12 * sum) break;
            }
            return sum;
        };
        const double i0b = bessel0 (beta);
        auto lp = [&] (double x)
        {
            const double r = x / kHalf;
            if (std::abs (r) >= 1.0) return 0.0;
            const double win = bessel0 (beta * std::sqrt (1.0 - r * r)) / i0b;
            const double a = 2.0 * 3.14159265358979323846 * fc * x;
            const double s = std::abs (x) < 1.0e-12 ? 2.0 * fc : std::sin (a) / (3.14159265358979323846 * x);
            return s * win;
        };
        // The DAC holds input k from k to k+1: the output instant x sees input k through
        // the average of lp over [x - 1, x] (box convolution). The 0.5-sample delay this adds
        // is the hardware's too; it is absorbed in the constant latency.
        auto h = [&] (double x)
        {
            if (! zoh) return lp (x);
            constexpr int sub = 32;
            double s = 0.0;
            for (int j = 0; j < sub; ++j) s += lp (x - (j + 0.5) / sub);
            return s / sub;
        };
        for (int p = 0; p <= kPhases; ++p)
        {
            const double frac = (double) p / kPhases;
            double sum = 0.0;
            for (int t = 0; t < kTaps; ++t)
                sum += h (frac - (t - kHalf + 1));
            for (int t = 0; t < kTaps; ++t)
                kernel[(size_t) p * kTaps + (size_t) t] = (float) (h (frac - (t - kHalf + 1)) / sum);
        }
    }

    std::vector<float> kernel;
    float ringL[kRing] {}, ringR[kRing] {};
    int64_t written = 0;   // inputs produced so far
    int64_t base = 0;      // integer part of the next output instant, in input samples
    double pos = 0.0;      // fractional (and small integer) remainder
    double step = 1.0;
    double outRate = kChipRate;
    bool bypass = false;
    double kernelRate = 0.0;   // rate and hold switch the kernel was last built for
    bool kernelZoh = false;
};
} // namespace dc
