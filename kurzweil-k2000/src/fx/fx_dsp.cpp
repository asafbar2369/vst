#include "fx/fx_dsp.h"

#include <algorithm>
#include <cmath>

namespace k2 {

namespace {

enum Source : uint8_t { Nothing, TermAgain, Memory, Input, OldSum, MemoryKept, Kept, OldSumKept };

// The low digit of an operation: the term that the next one adds or subtracts, shifted to the right. 7 makes that nothing, but the
// term is shifted on behind it, and a later 8, 9 or B goes on from there: this gives the coefficients of the firmware's filters
// exactly.
struct Next {
    Source source;
    int shift;
};
constexpr Next kNext[16] = {{Memory, 0}, {Memory, 1}, {MemoryKept, 1}, {Input, 0}, {Nothing, 0}, {Nothing, 0},
                            {Nothing, 0}, {TermAgain, 3}, {TermAgain, 2}, {TermAgain, 1}, {OldSum, 0}, {TermAgain, 3},
                            {OldSumKept, 0}, {OldSum, 1}, {Kept, 0}, {Memory, 2}};

constexpr int kBits = 20;  // of a word of the delay memory, with its sign

struct Doubles {
    static double limit(double v) { return std::clamp(v, -1., 1.); }
    static double shift(double v, int n) { return v / double(1 << n); }
    static double toMemory(double v) { return v > 1e-20 || v < -1e-20 ? v : 0; }  // a tail must not fade into slow denormals
    static double fromMemory(double v) { return v; }
};

struct Words {
    int guard;
    int32_t limit(int32_t v) const {
        const int32_t full = int32_t(1) << (kBits - 1 + guard);
        return v < -full ? -full : v >= full ? full - 1 : v;
    }
    static int32_t shift(int32_t v, int n) { return v >> n; }  // arithmetic on every compiler we use, and in C++20 by its rules
    int32_t toMemory(int32_t v) const { return v >> guard; }
    int32_t fromMemory(int32_t v) const { return v * (1 << guard); }
};

}  // namespace

void FxDsp::reset() {
    microcode_.fill(0);
    words_->clear();
    doubles_->clear();
    std::fill(latch_, latch_ + 4, uint8_t(0));
    count_ = 0;
    counterOn_ = false;
    base_ = last_ = 0;
    skip_ = false;
}

void FxDsp::latch(int n, uint8_t v) {
    if (n == 3 && v & 0x20 && !(latch_[3] & 0x20)) microcode_[size_t((v & 7) << 8 | latch_[2])] = uint16_t(latch_[0] << 8 | latch_[1]);
    latch_[n] = v;
}

template <class Math, class T>
void FxDsp::run(const Math& math, State<T>& state, T in, T out[2]) {
    const uint16_t* code = bank(latch_[3] >> 3 & 3);
    // The first 16 operations, not their addresses, come from the counter's row while the chorus is on.
    const uint16_t* first = latch_[3] & 0x40 ? code : bank(4) + (count_ >> 2) * 16;
    T left = 0, right = 0, sum = state.sum, term = state.term, read = state.read, store = state.store, kept = state.kept;
    auto& memory = state.memory;
    uint16_t last = last_;
    bool skip = skip_;
    for (int k = 0; k < 240; ++k) {
        const uint8_t op = uint8_t(k < 16 ? first[k] : code[k]);
        const bool second = k & 1;
        const T old = sum;
        sum = math.limit((op & 0x20 ? sum : T(0)) + (skip ? T(0) : op & 0x10 ? term : -term));
        if (!second && (op & 0x80 || (op & 15) == 3)) memory[last] = store;
        if (op & 0x40) (second ? left : right) = sum;
        if (second && op & 0x80) store = math.toMemory(sum);
        const Next& next = kNext[op & 15];
        skip = (op & 15) == 7;
        switch (next.source) {
            case Nothing: term = 0; break;
            case TermAgain: term = math.shift(term, next.shift); break;
            case Memory: term = math.shift(read, next.shift); break;
            case Input: term = in; break;
            case OldSum: term = math.shift(old, next.shift); break;
            case MemoryKept: kept = read; term = math.shift(read, next.shift); break;
            case Kept: term = kept; break;
            case OldSumKept: kept = old; term = old; break;
        }
        if (second) {
            last = uint16_t((code[k] & 0xFF00) + (code[k - 1] >> 8) + base_);
            read = math.fromMemory(memory[last]);
        }
    }
    state.sum = sum;
    state.term = term;
    state.read = read;
    state.store = store;
    state.kept = kept;
    last_ = last;
    skip_ = skip;
    out[0] = left;
    out[1] = right;
}

void FxDsp::sample(double in, double out[2]) {
    if (arithmetic.exact) {
        run(Doubles{}, *doubles_, in, out);
    } else {
        const int guard = arithmetic.guard;
        constexpr int32_t kStep = 1 << (kBits - 16);  // of the converter, in units of the memory
        const int32_t taken = int32_t(std::clamp(std::floor(in * 32768 + .5), -32768., 32767.));
        int32_t sides[2];
        run(Words{guard}, *words_, int32_t(taken * kStep * (1 << guard)), sides);
        // The converter gets 16 of the bits. Rounded, not cut off: the difference is a constant half step, which no output passes.
        for (int k = 0; k < 2; ++k) out[k] = std::min(((sides[k] >> guard) + kStep / 2) >> (kBits - 16), 32767) / 32768.;
    }
    ++base_;
    for (int i = 0; i < 4 && counterOn_ && !atEnd(); ++i) count_ = uint8_t(count_ + (latch_[3] & 0x80 ? -1 : 1));
}

}  // namespace k2
