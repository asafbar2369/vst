#pragma once
// The effects LSI of the DSP-256XL with its microcode RAM, delay RAM and chorus counter. What the bits mean: decode/NOTES.md
// (EFFECTS) and the K2000 service manual, schematic of the audio board, sheet 7.
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace k2 {

class FxDsp {
public:
    void reset();
    void latch(int n, uint8_t v);  // $200-$3FF, n = address & 3: word high, word low, address low, control
    void counterOn(bool on) { counterOn_ = on; }  // port 1 bit 4
    bool irq() const { return counterOn_ && atEnd(); }
    void sample(double in, double out[2]);  // one of 33,333 a second, full scale 1
    // How it calculates. Verified (service manual 5.1.5): the delay memory holds words of 20 bits, and one converter of 16 bits
    // takes the input in and both sides out. Not known, and chosen here: the LSI's own registers are as wide as the memory's
    // words, plus `guard` bits, and what a shift drops makes a value smaller, never larger. This is inferred from the DigiTech
    // firmware: always downward, its reverbs and echoes never end, but stay at up to 16 % of full scale for ever (Swimming Delay).
    // exact: doubles and ideal converters instead, to compare with.
    struct Arithmetic {
        bool exact = false;
        int guard = 8;  // 0 to 10; from 6 on, every effect of the firmware ends in silence
    } arithmetic;
    const uint16_t* bank(int n) const { return &microcode_[std::size_t(n) * 256]; }

private:
    bool atEnd() const { return count_ == (latch_[3] & 0x80 ? 0 : 255); }

    template <class T>
    struct State {
        std::array<T, 65536> memory{};
        T sum = 0, term = 0, read = 0, store = 0, kept = 0;
        void clear() {  // in place: too large for the stack
            memory.fill(0);
            sum = term = read = store = kept = 0;
        }
    };
    template <class Math, class T>
    void run(const Math& math, State<T>& state, T in, T out[2]);

    std::array<uint16_t, 2048> microcode_{};
    std::unique_ptr<State<int32_t>> words_ = std::make_unique<State<int32_t>>();
    std::unique_ptr<State<double>> doubles_ = std::make_unique<State<double>>();
    uint8_t latch_[4] = {}, count_ = 0;
    bool counterOn_ = false, skip_ = false;  // skip_: the next operation adds nothing
    uint16_t base_ = 0, last_ = 0;           // delay address of the newest sample; address of the instruction before
};

}  // namespace k2
