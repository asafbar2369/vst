// The MDE's two effect slots and its bus routing: a behavioural reconstruction of the 55 programs at 31.25 kHz.
// Parameters, ranges and signal flow follow Korg's documentation. The DSP inside each program is an approximation, except where noted.
#pragma once
#include "Model.h"
namespace ws {
constexpr int kBlock = 32;                            // largest control block, internal samples
constexpr float kFs = 31250.0f;
using FxMods = std::array<float, 15>;                 // current values of the fifteen effect modulation sources

struct DelayRam {                                     // 32 K samples: one half of the MDE's 64 K x 16 DRAM
    static constexpr int kSize = 32768, kMask = kSize - 1;
    std::vector<float> d = std::vector<float>(kSize, 0.0f); int w = 0;
    void push(float x) { w = (w + 1) & kMask; d[size_t(w)] = x; }
    float at(int n) const { return d[size_t((w - n) & kMask)]; }
    float frac(float n) const { const int i = int(n); const float f = n - float(i); return at(i) + f * (at(i + 1) - at(i)); }
    void clear() { std::fill(d.begin(), d.end(), 0.0f); w = 0; }
};
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float operator()(float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void peak(float hz, float q, float db); void band(float hz, float q); void low(float hz, float q); void high(float hz, float q);
};
struct Shelf {                                        // first-order shelf whose far gain is exactly the dB setting (as decoded for the M1's MDE)
    float b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;
    float operator()(float x) { const float y = b0 * x + b1 * x1 - a1 * y1; x1 = x; y1 = y; return y; }
    void low(float hz, float db); void high(float hz, float db);
};
struct OnePole { float a = 1, y = 0; float operator()(float x) { return y += a * (x - y); } void hz(float f); };

class Effect {
public:
    Effect();
    void set(const FxSlot&);                          // keeps the tail when only parameter values change
    void reset();
    int type() const { return slot.type; }
    struct Io { const float* l; const float* r; const float* const* bus; const FxMods* mods; };
    void process(const Io&, float* outL, float* outR, int n);
private:
    float par(int i) const { return float(slot.p[size_t(i)]); }
    float mod(const Io& io, int src, int amt) const { return (*io.mods)[size_t(slot.p[size_t(src)])] * float(slot.p[size_t(amt)]) / 15.0f; }
    void eq(int lowIdx, int highIdx);
    void reverb(float in, float& l, float& r, float preDelay);
    void setupReverb(int kind, float decay, float damp);
    float lfoWave(double phase, int shape) const;
    void mixTo(float target, int n);
    FxSlot slot; bool dirty = true;
    DelayRam ram[2];
    Shelf shelf[4]; OnePole lp[8]; Biquad bq[48]; float env[24]{}; float ap[2][12]{};
    struct Line { int len = 1; float g = 0, z = 0; } comb[4], diff[4];
    std::vector<float> combRam[4], diffRam[4]; int combPos[4]{}, diffPos[4]{};
    struct Tap { int t; float g; }; std::array<Tap, 16> taps[2]; int numTaps = 0;
    double phase = 0, phase2 = 0; float mix = 0, mixStep = 0, slew[6]{}; float gate = 0; int hold = 0; bool frozen = false; uint32_t rng = 1;
    float dampA = 1;
};

class EffectsUnit {
public:
    void set(const FxConfig&); void reset();
    const FxConfig& config() const { return cfg; }
    // bus: A..D in; out: jacks 1..4
    void process(const float* const* bus, const FxMods&, float* const* out, int n, bool bypass);
private:
    FxConfig cfg; Effect fx[2]; float w3 = 0, w4 = 0;
};
}
