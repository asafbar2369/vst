#pragma once
// The "Hobbes" DSP chip's instruction set, as decoded in decode/interp.py and NOTES.md. Fixed point, full scale = 2^31.
#include <cstdint>

namespace k2 {

struct Step {
    uint8_t alu, mem, y, x, c, b, a, scale, src;
    bool other;    // the state word of the other row of the pair
    bool doubles;  // the routine's output is doubled
};

Step decodeStep(uint32_t word);  // 22 bits

// What one chip carries from a row to the next.
struct RowRegs {
    int64_t a = 0, b = 0, r = 0, md = 0, x = 0, y = 0;
    int64_t pipe[2] = {0, 0};  // products under way
    int64_t pending = 0;       // a write to state memory that has not picked its address yet
    bool hasPending = false, yIsCoef = false;
};

constexpr int64_t kOne = int64_t(1) << 31;
inline int64_t saturate(int64_t v) { return v < -kOne ? -kOne : v > kOne - 1 ? kOne - 1 : v; }

// The chip's float: 5-bit exponent, 11-bit fraction. The OS uses exponents -24..7.
inline int32_t unwrapCode(uint16_t code) { return code >= 0x4000 ? int32_t(code) - 0x10000 : code; }
int64_t coefficient(int32_t code, int64_t x);  // x times the coefficient, not saturated

// One 8-step routine. False: it writes nothing, and out is unchanged.
bool runRow(const Step prog[8], RowRegs& regs, int64_t in0, int64_t in1, int64_t& own, int64_t& partner,
            int32_t code, int64_t& out);

}  // namespace k2
