#pragma once
// A voice's four routines, wired as its registers say, turned into the few operations that its sound and its memory need.
// Bit for bit the same as runRow(), many times faster. Made while running, from the microcode that the OS loaded.
#include <array>
#include <cstdint>

#include "hobbes/microcode.h"

namespace k2 {

struct Op {
    enum Kind : uint8_t { Add, Sub, Wrap, Double, Twice, Shift, Abs, Coef, Mul };  // see runVoice()
    uint8_t kind, shift, to, a, b;  // numbers of values
};

struct VoiceProgram {
    static constexpr int kValues = 256;
    int count = 0;
    std::array<Op, kValues> ops;
    std::array<int64_t, kValues> value;  // 0: the input, 1-4: codes, 5-8: state words, then constants and results
    uint8_t state[4];                    // where the new state words are
    uint8_t out[2];                      // and the outputs of the second chip's rows
    bool hasOut[2];
    bool usesInput;  // Calvin feeds an output or a state word
};

// config: the registers at +4 of the voice's rows. False: too long.
bool translate(const Step program[2][32][8], const uint16_t config[4], const bool connected[2], int voice, VoiceProgram& to);
void runVoice(VoiceProgram& p, int64_t in, const int32_t code[4], int64_t state[4], int64_t out[2]);

}  // namespace k2
