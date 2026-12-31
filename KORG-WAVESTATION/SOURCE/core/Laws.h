// Control laws of the SR operating system v1.15, read out of the user's firmware and written down as formulas (docs/RESEARCH.md, "SR firmware").
// The firmware uses tables; the comment gives the largest deviation of each formula from its table. Nothing here comes from listening.
#pragma once
#include <algorithm>
#include <cmath>
#include <iterator>
namespace ws::law {
// Tasks of the operating system, in ms. The slow one runs half as often, with doubled steps, while more than 16 voices sound.
constexpr float kFastMs = 14, kSlowMs = 42, kSeqMs = 24;
constexpr float kRampSamples = 409.6f;                              // the OS asks the filter / amplifier chip to reach the new value in this time
template <size_t N> inline float nodes(const float (&t)[N][2], float x) { size_t i = 1; while (i + 1 < N && x > t[i][0]) ++i; const float f = (x - t[i - 1][0]) / (t[i][0] - t[i - 1][0]); return t[i - 1][1] + f * (t[i][1] - t[i - 1][1]); }
// Envelope time 0..99 -> phase step per fast tick, 65536 = whole segment. 0: the segment is skipped. (+-2)
inline float envStep(int i) {
    static constexpr float t[][2] = { { 41, 1424 }, { 46, 1344 }, { 50, 1216 }, { 51, 1152 }, { 60, 639 }, { 61, 576 }, { 70, 324 }, { 71, 288 }, { 80, 162 }, { 81, 144 }, { 82, 140 }, { 85, 122 }, { 88, 98 }, { 89, 86 }, { 90, 78 }, { 91, 72 }, { 94, 64 }, { 99, 24 } };
    i = std::clamp(i, 0, 99); return i == 0 ? 0 : i == 1 ? 65535 : i <= 36 ? 65536.0f / float(i) : i <= 41 ? 65536.0f / float(2 * i - 36) : nodes(t, float(i));
}
// Falling segments follow this curve, rising ones are straight. x = 0..1 (+-5 / 65536)
inline float fall(float x) { return std::clamp(1.01725f * (1 - std::exp(-4.11f * x)) - 0.0006f * x, 0.0f, 1.0f); }
// LFO rate 0..99 -> phase step per slow tick, 65536 = one cycle: 0.009 .. 5.95 Hz (+-30)
inline float lfoStep(int i) { static constexpr float t[][2] = { { -1, 0 }, { 9, 256 }, { 19, 512 }, { 29, 1024 }, { 39, 2048 }, { 49, 4096 }, { 59, 6144 }, { 69, 8192 }, { 79, 10240 }, { 89, 12288 }, { 98, 15744 }, { 99, 16383 } }; return nodes(t, float(std::clamp(i, 0, 99))); }
// Amount (-127..127) times source (1 = 127) as a share of full scale: the OS keeps 2 * source * amount in 16 bits
inline float mod(float source, int amount) { return source * float(amount) * (254.0f / 32767.0f); }
inline int modIndex(float source, int amount) { return int(std::floor(source * float(amount) * (254.0f / 256.0f))); }     // the same, high byte
constexpr float kPitchMod = 254.0f / 16 / 128;                      // semitones per unit of amount at full source, 15.75 at 127
inline float square(float v) { const float n = std::floor(std::clamp(v, 0.0f, 0.9999f) * 128); return n * n / 16129.0f; }  // amplitude index -> gain, 128 steps (1 LSB)
inline float expoVelocity(int v) { return std::floor(float(v * v) / 127.0f) / 127.0f; }
}
