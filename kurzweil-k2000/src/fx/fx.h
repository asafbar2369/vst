#pragma once
// The K2000's effects unit, a DigiTech DSP-256XL: its original firmware on its processor, its DSP, and the analog path and
// mixer around them.
#include <array>
#include <cstdint>
#include <vector>

#include "fx/fx_dsp.h"
#include "fx/hd6303.h"

namespace k2 {

// The converters' filters of the unit and the change of sample rate in one step: rows of weights, newest sample last.
struct FxFilters {
    static constexpr int kTaps = 72, kInAhead = 24, kOutAhead = 16;
    std::array<std::array<double, kTaps>, 25> in;   // 48 kHz -> 33.3 kHz
    std::array<std::array<double, kTaps>, 36> out;  // and back
    static const FxFilters& get();                  // made once, by the first Fx
};

class Fx {
public:
    // How many voices at full scale the K2000's own converters (6 V) hold. Inferred: the service manual gives .05 to .1 V of 3 V
    // for normal playing, which is .13 to .27 of a voice here; below 4 the unit clips in factory songs, and the recordings don't.
    static constexpr double kVoices = 8;
    static constexpr int kDelay = 48;  // samples from sample()'s input to its output, dry side
    explicit Fx(std::vector<uint8_t> rom);  // 65536 bytes
    Fx(const Fx&) = delete;
    Fx& operator=(const Fx&) = delete;
    void reset();  // power on; battery RAM stays
    std::array<uint8_t, 0x2000>& ram() { return ram_; }
    const std::array<uint8_t, 0x2000>& ram() const { return ram_; }
    void hear(uint8_t byte);           // from the OS's serial line; lost in the second after power on, before the firmware listens
    void levels(int dry, int effect);  // the scanner's volumes, 0 to 127, half a dB a step
    void sample(const double pairA[2], double out[2]);  // one 48 kHz sample, 1.0 = one voice at full scale
    const uint16_t* effect() const { return dsp_.bank(1); }  // the 240 words of the loaded effect

    FxDsp::Arithmetic& arithmetic() { return dsp_.arithmetic; }  // change it only in silence

private:
    void tick();  // one sample of the unit, 30 cycles of its processor
    struct Level {
        double target, a, b;  // dB: where it goes, and the two smoothing stages
        double next();        // -> gain
    };

    std::vector<uint8_t> rom_;
    const bool there_;  // false: an empty socket. The unit is silent then, and costs no time
    std::array<uint8_t, 0x2000> ram_{};
    Hd6303 cpu_;
    FxDsp dsp_;
    const FxFilters& filters_;
    std::array<uint8_t, 32768> queue_;  // more than a hard reset sends
    uint32_t queueIn_, queueOut_;
    int64_t cycles_, nextByte_;         // of the unit's processor, due and spent; when the line can bring the next byte
    int64_t spent_;
    uint64_t now_, unit_;               // samples at 48 kHz, and of the unit
    std::array<double, 128> heard_, left_, right_;
    std::array<std::array<double, 2>, 64> dry_;
    Level dryLevel_, effectLevel_;
    int effectTarget_;
    bool muted_;
};

}  // namespace k2
