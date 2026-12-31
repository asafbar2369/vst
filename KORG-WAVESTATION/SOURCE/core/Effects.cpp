#include "Effects.h"
#include <algorithm>
#include <cmath>
namespace ws {
static constexpr float kPi = 3.14159265f;
static float db(float x) { return std::pow(10.0f, x / 20.0f); }
static float rateHz(float v) { return kFxLfoHz[size_t(std::clamp(int(v), 1, 100) - 1)]; }
static float rateHzMod(float v, float m) { return kFxLfoHz[size_t(std::clamp(int(v + m * 99), 1, 100) - 1)]; }
static float ms(float x) { return x * kFs / 1000.0f; }
static float wet100(float v) { return std::clamp(v / 100.0f, 0.0f, 1.0f); }
static float wetSmall(float v) { return std::clamp((v - 1) / 10.0f, 0.0f, 1.0f); }
static float soft(float x) { return std::tanh(x); }

void OnePole::hz(float f) { a = 1 - std::exp(-2 * kPi * std::min(f, kFs * 0.49f) / kFs); }
static void norm(Biquad& q, float b0, float b1, float b2, float a0, float a1, float a2) { q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0; }
static void trig(float hz, float q, float& c, float& al) { const float w = 2 * kPi * std::clamp(hz, 10.0f, kFs * 0.47f) / kFs; c = std::cos(w); al = std::sin(w) / (2 * std::max(q, 0.05f)); }
void Biquad::peak(float hz, float q, float g) { float c, al; trig(hz, q, c, al); const float A = db(g / 2); norm(*this, 1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A); }
void Biquad::band(float hz, float q) { float c, al; trig(hz, q, c, al); norm(*this, al, 0, -al, 1 + al, -2 * c, 1 - al); }
void Biquad::low(float hz, float q) { float c, al; trig(hz, q, c, al); norm(*this, (1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al); }
void Biquad::high(float hz, float q) { float c, al; trig(hz, q, c, al); norm(*this, (1 + c) / 2, -1 - c, (1 + c) / 2, 1 + al, -2 * c, 1 - al); }
void Shelf::low(float hz, float g) { const float G = db(g), t = std::tan(kPi * std::min(hz, kFs * 0.45f) / kFs), r = std::sqrt(G); const float n = t / r, a0 = 1 + n; b0 = (1 + n * G) / a0; b1 = (n * G - 1) / a0; a1 = (n - 1) / a0; }
void Shelf::high(float hz, float g) { const float G = db(g), t = std::tan(kPi * std::min(hz, kFs * 0.45f) / kFs), r = std::sqrt(G); const float n = t * r, a0 = 1 + n; b0 = (G + n) / a0; b1 = (n - G) / a0; a1 = (n - 1) / a0; }

Effect::Effect() { for (int i = 0; i < 4; ++i) { combRam[i].assign(8192, 0.0f); diffRam[i].assign(2048, 0.0f); } }
void Effect::reset() {
    for (auto& r : ram) r.clear();
    for (auto& v : combRam) std::fill(v.begin(), v.end(), 0.0f);
    for (auto& v : diffRam) std::fill(v.begin(), v.end(), 0.0f);
    for (auto& s : shelf) s.x1 = s.y1 = 0;
    for (auto& s : lp) s.y = 0;
    for (auto& s : bq) s.z1 = s.z2 = 0;
    for (auto& c : comb) c.z = 0;
    std::fill(env, env + 24, 0.0f); for (auto& a : ap) std::fill(a, a + 12, 0.0f); std::fill(slew, slew + 6, -1.0f);
    phase = phase2 = 0; gate = 0; hold = 0; frozen = false; dirty = true; mix = -1;
}
void Effect::set(const FxSlot& s) { if (s == slot) return; const bool t = s.type != slot.type; slot = s; dirty = true; if (t) reset(); }
void Effect::eq(int l, int h) { for (int i = 0; i < 2; ++i) { shelf[i].low(300, par(l)); shelf[2 + i].high(3000, par(h)); } }
void Effect::mixTo(float t, int n) { if (mix < 0) mix = t; mixStep = (t - mix) / float(n); }

// Shape: index -21..-1 triangle, 0..20 sine, each with a skew from -10 to +10.
float Effect::lfoWave(double ph, int shape) const {
    const bool tri = shape < 0; const float skew = tri ? float(-shape - 11) : float(shape - 10);
    float p = float(ph - std::floor(ph));
    const float k = 0.5f + skew * 0.04f; p = p < k ? p * 0.5f / k : 0.5f + (p - k) * 0.5f / (1 - k);
    return tri ? 1 - 4 * std::abs(p - 0.5f) : -std::cos(2 * kPi * p);
}

// Four combs into two all-passes a side. The Hall lengths (4595/4027/3774/1975 and 647/732/1014/1124 samples), the comb gain
// 10^(-3 L / (RT fs)) and the damping position are those Lemus decoded from the Korg M1's Hall program for the same MDE chip.
// The other sizes are scaled from it and are guesses.
void Effect::setupReverb(int kind, float decay, float damp) {
    static const float size[10] = { 1, 0.8f, 1, 1.3f, 0.32f, 0.5f, 0.62f, 0.42f, 0.34f, 0.55f };
    static const int cl[4] = { 4595, 4027, 3774, 1975 }, dl[4] = { 647, 732, 1014, 1124 };
    const bool hall = kind >= 1 && kind <= 3; const float rt = std::max(0.2f, decay * (hall ? 0.1f : 0.05f)), sz = size[std::clamp(kind, 0, 9)];
    dampA = 1 - 0.0085f * damp;
    for (int i = 0; i < 4; ++i) {
        comb[i].len = std::min(8190, int(float(cl[i]) * sz) | 1); comb[i].g = std::pow(10.0f, -3 * float(comb[i].len) / (rt * kFs));
        diff[i].len = std::min(2046, int(float(dl[i]) * (0.35f + 0.65f * sz)) | 1); diff[i].g = 0.6f;
    }
}
void Effect::reverb(float in, float& l, float& r, float pre) {
    ram[1].push(in + 1e-20f); const float x = ram[1].frac(pre);
    float s[4];
    for (int i = 0; i < 4; ++i) {
        auto& c = comb[i]; auto& v = combRam[i]; int& p = combPos[i];
        const float y = v[size_t(p)]; c.z += dampA * (y - c.z); v[size_t(p)] = x * 0.35f + c.g * c.z; if (++p >= c.len) p = 0; s[i] = y;
    }
    float o[2] = { s[0] - s[1] + s[2] + s[3], s[0] + s[1] - s[2] + s[3] };
    for (int i = 0; i < 4; ++i) { auto& v = diffRam[i]; int& p = diffPos[i]; if (p >= diff[i].len) p = 0; const float d = v[size_t(p)], w = o[i & 1] + diff[i].g * d; v[size_t(p)] = w; if (++p >= diff[i].len) p = 0; o[i & 1] = d - diff[i].g * w; }
    l = o[0]; r = o[1];
}

void EffectsUnit::reset() { fx[0].reset(); fx[1].reset(); }
void EffectsUnit::set(const FxConfig& c) { cfg = c; fx[0].set(c.fx[0]); fx[1].set(c.fx[1]); }
void EffectsUnit::process(const float* const* bus, const FxMods& m, float* const* out, int n, bool bypass) {
    if (bypass) { for (int c = 0; c < 4; ++c) std::copy_n(bus[c], n, out[c]); return; }
    // 1 = left / dry ... 11 = right / wet, 0 = off
    auto pos = [&](int v, int src, int amt) { return std::clamp((float(v) - 1) / 10.0f + m[size_t(src)] * float(amt) / 15.0f, 0.0f, 1.0f); };
    const bool on3 = cfg.mix3 > 0, on4 = cfg.mix4 > 0; const float t3 = on3 ? pos(cfg.mix3, cfg.mod3, cfg.amt3) : 0, t4 = on4 ? pos(cfg.mix4, cfg.mod4, cfg.amt4) : 0;
    float a[kBlock], b[kBlock], c[kBlock], d[kBlock];
    fx[0].process({ bus[0], bus[1], bus, &m }, a, b, n);
    if (fx[0].type() >= 54) {       // the stereo vocoders use both effect slots; Mix 3/4 pan their output pair
        std::copy_n(a, n, out[0]); std::copy_n(b, n, out[1]); std::copy_n(bus[2], n, out[2]); std::copy_n(bus[3], n, out[3]); return;
    }
    const float s3 = (t3 - w3) / float(n), s4 = (t4 - w4) / float(n);
    if (cfg.series) {
        float il[kBlock], ir[kBlock]; float u = w3, v = w4;
        for (int i = 0; i < n; ++i) { u += s3; v += s4; il[i] = a[i] + bus[2][i] * u; ir[i] = b[i] + bus[3][i] * v; }
        fx[1].process({ il, ir, bus, &m }, c, d, n);
        u = w3; v = w4;
        for (int i = 0; i < n; ++i) { u += s3; v += s4; out[0][i] = c[i] + (on3 ? bus[2][i] * (1 - u) : 0); out[1][i] = d[i] + (on4 ? bus[3][i] * (1 - v) : 0); out[2][i] = bus[2][i]; out[3][i] = bus[3][i]; }     // dry: past effect 2 to outputs 1 and 2
    } else {
        fx[1].process({ bus[2], bus[3], bus, &m }, c, d, n);
        float u = w3, v = w4;
        for (int i = 0; i < n; ++i) {
            u += s3; v += s4;
            const float cl = on3 ? c[i] * (1 - u) : 0, cr = on3 ? c[i] * u : 0, dl = on4 ? d[i] * (1 - v) : 0, dr = on4 ? d[i] * v : 0;
            out[0][i] = a[i] + cl + dl; out[1][i] = b[i] + cr + dr; out[2][i] = c[i]; out[3][i] = d[i];
        }
    }
    w3 = t3; w4 = t4;
}

void Effect::process(const Io& io, float* L, float* R, int n) {
    const int t = slot.type, g = kFxTypes[size_t(t)].group; const float fn = float(n);
    const float* il = io.l; const float* ir = io.r; const FxMods& m = *io.mods;
    const bool sw = m[8] > 0.5f || m[7] > 0.5f;
    auto approach = [&](int i, float target, float k) { if (slew[i] < 0) slew[i] = target; slew[i] += k * (target - slew[i]); return slew[i]; };
    auto advance = [](double& p, float hz) { p += double(hz) / kFs; if (p >= 1) p -= std::floor(p); };
    auto cr = [](float x) { return std::clamp(x, 1.0f, float(DelayRam::kSize - 3)); };
    auto fb = [](float v) { return std::clamp(v / 100.0f, -0.98f, 0.98f); };
    // a chain of first-order all-passes
    auto phaser = [&](int ch, float x, float a, int stages) { for (int s = 0; s < stages; ++s) { float& z = ap[ch][s]; const float y = -a * x + z; z = x + a * y; x = y; } return x; };
    // two-tap pitch shifter with crossfading windows
    auto shift = [&](DelayRam& r, double& ph, float ratio, float extra) {
        constexpr float win = 1400; ph += (1 - ratio) / win; ph -= std::floor(ph); const float p1 = float(ph), p2 = p1 < 0.5f ? p1 + 0.5f : p1 - 0.5f;
        const float w1 = 0.5f - 0.5f * std::cos(2 * kPi * p1); return r.frac(cr(p1 * win + 2 + extra)) * w1 + r.frac(cr(p2 * win + 2 + extra)) * (1 - w1);
    };
    auto drive = [&](float x, float edge, bool over) {          // odd saturation s (1 - (1 - |x|/s)^(2^N)): N = 2 overdrive, N = 4 distortion (Lemus)
        const float d = edge / 111, gn = std::pow(1 + d, 4.0f) * (over ? 1.5f : 2.5f), a = std::min(std::abs(x) * gn, 1.0f); float k = 1 - a; k *= k; k *= k; if (!over) { k *= k; k *= k; }
        return std::copysign(0.5f * (1 - k), x);
    };
    if (g == 0) { std::copy_n(il, n, L); std::copy_n(ir, n, R); return; }

    switch (g) {
    case 1: case 2: {
        if (dirty) { setupReverb(t, par(3), par(6)); eq(7, 8); for (int i = 0; i < 2; ++i) lp[i].hz(t == 9 ? 4500 : 11000); }
        mixTo(std::clamp(wet100(par(0)) + mod(io, 1, 2), 0.0f, 1.0f), n);
        const float pre = cr(ms(par(4))), er = par(5) / 10 * 0.5f; static const float at[5] = { 137, 311, 523, 797, 1103 };
        for (int i = 0; i < n; ++i) {
            mix += mixStep; const float in = (il[i] + ir[i]) * 0.5f; float a, b; reverb(in, a, b, pre);
            float e1 = 0, e2 = 0; for (int k = 0; k < 5; ++k) { e1 += ram[1].at(int(pre + at[k])) * (k & 1 ? -0.6f : 0.7f); e2 += ram[1].at(int(pre + at[k] * 1.27f)) * (k & 1 ? 0.6f : -0.7f); }
            a = a * 0.7f + e1 * er; b = b * 0.7f + e2 * er;
            if (t == 9) { a = phaser(0, a, 0.6f, 8); b = phaser(1, b, 0.6f, 8); }
            a = lp[0](shelf[2](shelf[0](a))); b = lp[1](shelf[3](shelf[1](b)));
            L[i] = il[i] + mix * (a - il[i]); R[i] = ir[i] + mix * (b - ir[i]);
        }
        break;
    }
    case 3: case 4: {   // early reflections; gated reverb and reverse gate
        const bool gated = g == 4, reverse = t == 12 || t == 14; const float decay = ms((gated ? par(1) : par(3)) * 10), pre = ms(gated ? par(2) : par(4));
        if (dirty) {
            numTaps = 16; uint32_t s = uint32_t(t) * 2654435761u + 77;
            for (int c = 0; c < 2; ++c) for (int k = 0; k < 16; ++k) {
                s = s * 1664525u + 1013904223u; const float u = float(s >> 8) / 16777216.0f, x = (float(k) + 0.25f + 0.7f * u) / 16;
                taps[c][size_t(k)] = { int(x * decay) + 1, (k * 7 + c) % 3 ? 0.42f : -0.42f };
                taps[c][size_t(k)].g *= reverse ? std::pow(x, 1.5f) * 1.5f : std::pow(1 - x * 0.92f, 1.3f) * 1.2f;
            }
            if (!gated) eq(5, 6);
        }
        float target = std::clamp(wet100(par(0)) + (gated ? 0 : mod(io, 1, 2)), 0.0f, 1.0f); mixTo(target, n);
        if (gated) { if (slot.p[4] == 0 || m[size_t(slot.p[4])] * 100 > par(5)) hold = int(ms(par(3) * 10)); else hold = std::max(0, hold - n); }
        const float gt = !gated || hold > 0 ? 1.0f : 0.0f;
        for (int i = 0; i < n; ++i) {
            mix += mixStep; ram[0].push((il[i] + ir[i]) * 0.5f); gate += 0.01f * (gt - gate); float o[2] = { 0, 0 };
            for (int c = 0; c < 2; ++c) for (const auto& q : taps[c]) o[c] += q.g * ram[0].at(std::min(int(pre) + q.t, DelayRam::kSize - 1));
            if (gated) { o[0] *= gate; o[1] *= gate; } else { o[0] = shelf[2](shelf[0](o[0])); o[1] = shelf[3](shelf[1](o[1])); }
            L[i] = il[i] + mix * (o[0] - il[i]); R[i] = ir[i] + mix * (o[1] - ir[i]);
        }
        break;
    }
    case 5: {           // stereo and ping-pong delay
        mixTo(std::clamp(wet100(par(0)) + mod(io, 1, 2), 0.0f, 1.0f), n);
        const float f = kFactors[size_t(slot.p[6])], fl = f < 1 ? f : 1, fr = f < 1 ? 1 : 1 / f, dt = ms(par(3)) * std::clamp(1 + mod(io, 4, 5), 0.0f, 2.0f);
        const float input = slot.p[8] ? std::clamp((slot.p[9] < 0 ? 1.0f : 1 - float(slot.p[9]) / 15) + mod(io, 8, 9), 0.0f, 1.0f) : 1, k = fb(par(7));
        for (int i = 0; i < n; ++i) {
            mix += mixStep; const float inG = approach(2, input, 0.002f), a = ram[0].frac(cr(approach(0, dt * fl, 0.0008f))), b = ram[1].frac(cr(approach(1, dt * fr, 0.0008f)));
            const bool pp = t == 16; ram[0].push(il[i] * inG + k * (pp ? b : a)); ram[1].push(ir[i] * inG + k * (pp ? a : b));
            L[i] = il[i] + mix * (a - il[i]); R[i] = ir[i] + mix * (b - ir[i]);
        }
        break;
    }
    case 6: {           // dual mono delay
        const float wa = wetSmall(par(0)), wb = wetSmall(par(3)), ka = fb(par(2)), kb = fb(par(5));
        for (int i = 0; i < n; ++i) {
            const float a = ram[0].frac(cr(approach(0, ms(par(1)), 0.0008f))), b = ram[1].frac(cr(approach(1, ms(par(4)), 0.0008f)));
            ram[0].push(il[i] + ka * a); ram[1].push(ir[i] + kb * b); L[i] = il[i] + wa * (a - il[i]); R[i] = ir[i] + wb * (b - ir[i]);
        }
        break;
    }
    case 7: {           // multi-tap: series / parallel with cross panning / crossover feedback
        if (dirty) eq(8, 9);
        mixTo(std::clamp(wet100(par(0)) + mod(io, 1, 2), 0.0f, 1.0f), n);
        const float d1 = ms(par(3)), d2 = ms(par(4)), k = fb(par(5)), input = slot.p[6] ? std::clamp((slot.p[7] < 0 ? 1.0f : 1 - float(slot.p[7]) / 15) + mod(io, 6, 7), 0.0f, 1.0f) : 1;
        for (int i = 0; i < n; ++i) {
            mix += mixStep; const float inG = approach(2, input, 0.002f), x = shelf[2](shelf[0](il[i])), y = shelf[3](shelf[1](ir[i]));
            const float t1 = approach(0, d1, 0.0008f), t2 = approach(1, d2, 0.0008f), sum = t1 + t2; float a, b;
            if (t == 18) { const float a1 = ram[0].frac(cr(t1)), a2 = ram[0].frac(cr(sum)), b1 = ram[1].frac(cr(t1)), b2 = ram[1].frac(cr(sum)); ram[0].push(x * inG + k * a2); ram[1].push(y * inG + k * b2); a = a1 + 0.7f * b2; b = b1 + 0.7f * a2; }
            else { a = ram[0].frac(cr(t1)); b = ram[1].frac(cr(t2)); if (t == 19) { ram[0].push(x * inG + k * a); ram[1].push(y * inG + k * b); std::swap(a, b); } else { ram[0].push(x * inG + k * b); ram[1].push(y * inG + k * a); } }
            L[i] = x + mix * (a - x); R[i] = y + mix * (b - y);
        }
        break;
    }
    case 8: case 9: {   // choruses
        const bool harm = g == 9; if (dirty) { if (!harm) eq(8, 9); else for (int i = 0; i < 4; ++i) lp[i].hz(kSplitHz[size_t(slot.p[6])]); }
        const bool off = slot.p[size_t(harm ? 9 : 7)] && !sw; mixTo(off ? 0.0f : 0.5f, n);
        const float hz = harm ? rateHzMod(par(3), mod(io, 4, 5)) : rateHzMod(par(1), mod(io, 2, 3)), depth = std::clamp(par(0) / 100 + (harm ? mod(io, 1, 2) : 0), 0.0f, 1.0f) * ms(5);
        const float dl = ms(par(harm ? 7 : 5)), dr = ms(par(harm ? 8 : 6)); const int shape = harm ? 10 : slot.p[4]; const double off2 = t == 21 ? 0.0 : t == 23 ? 0.5 : 0.25;
        for (int i = 0; i < n; ++i) {
            mix += mixStep; advance(phase, hz); const float dp = approach(4, depth, 0.002f);
            float x = il[i], y = ir[i], lowL = 0, lowR = 0; if (harm) { lowL = lp[2](lp[0](x)); lowR = lp[3](lp[1](y)); x -= lowL; y -= lowR; }
            ram[0].push(x); ram[1].push(y);
            float a = ram[0].frac(cr(approach(0, dl, 0.0008f) + 2 + dp * (1 + lfoWave(phase, shape)))), b = ram[1].frac(cr(approach(1, dr, 0.0008f) + 2 + dp * (1 + lfoWave(phase + off2, shape))));
            if (t == 23) std::swap(a, b);
            const float dG = 1 - mix * 0.6f; float ol = x * dG + a * mix * 1.2f, orr = y * dG + b * mix * 1.2f;
            if (harm) { L[i] = lowL + ol; R[i] = lowR + orr; } else { L[i] = shelf[2](shelf[0](ol)); R[i] = shelf[3](shelf[1](orr)); }
        }
        break;
    }
    case 10: {          // flangers. Range, top delay and output mix as documented; speed 0 = manual
        if (dirty) eq(8, 9);
        const bool manual = slot.p[1] == 0, off = slot.p[7] && !sw; mixTo(off ? 0.0f : std::abs(par(6)) / 10, n); const float sg = par(6) < 0 ? -1.0f : 1.0f;
        const float hz = manual ? 0 : rateHzMod(par(1), mod(io, 2, 3)), top = ms(par(5) * 0.1f), range = par(0) / 100, k = fb(par(4)), man = std::clamp(mod(io, 2, 3), -1.0f, 1.0f); const double off2 = t == 26 ? 0.5 : 0.0;
        for (int i = 0; i < n; ++i) {
            mix += mixStep; advance(phase, hz);
            const float a0 = manual ? approach(5, 0.5f - 0.5f * man, 0.002f) : 0.5f - 0.5f * lfoWave(phase, -11), b0 = manual ? slew[5] : 0.5f - 0.5f * lfoWave(phase + off2, -11);
            const float a = ram[0].frac(cr(1.5f + top * (1 - range * a0))), b = ram[1].frac(cr(1.5f + top * (1 - range * b0))); const bool x = t == 27;
            ram[0].push(il[i] + k * (x ? b : a)); ram[1].push(ir[i] + k * (x ? a : b));
            const float wl = shelf[2](shelf[0](a)) * sg, wr = shelf[3](shelf[1](b)) * sg; L[i] = il[i] + mix * (wl - il[i]); R[i] = ir[i] + mix * (wr - ir[i]);
        }
        break;
    }
    case 11: {          // enhancer / exciter
        if (dirty) { eq(5, 6); for (int c = 0; c < 2; ++c) bq[c].high(1200 * std::pow(1.11f, par(2)), 0.8f); }
        mixTo(wetSmall(par(0)), n); const float ex = par(1) / 100, w = par(3) / 100 * 0.5f; const int dly = 32 * (1 + int(par(4)) / 4);
        for (int i = 0; i < n; ++i) {
            mix += mixStep; float o[2]; const float in[2] = { il[i], ir[i] };
            for (int c = 0; c < 2; ++c) { const float h = bq[c](in[c]); o[c] = in[c] + ex * (0.8f * h + 0.6f * soft(4 * h) * std::abs(h)); }
            ram[0].push(o[0]); ram[1].push(o[1]); const float a = o[0] - w * ram[1].at(dly), b = o[1] - w * ram[0].at(dly);
            L[i] = shelf[2](shelf[0](il[i] + mix * (a - il[i]))); R[i] = shelf[3](shelf[1](ir[i] + mix * (b - ir[i])));
        }
        break;
    }
    case 12: {          // distortion / overdrive into a "wah" filter
        if (dirty) eq(10, 11);
        const bool off = slot.p[9] && !sw; mixTo(off ? 0.0f : wetSmall(par(0)), n);
        const float hot = approach(0, std::clamp(par(2) / 100 + mod(io, 3, 4), 0.0f, 1.0f), 0.3f), fc = 180 * std::pow(45.0f, hot), q = 0.6f + par(5) / 100 * 7; for (int c = 0; c < 2; ++c) bq[c].low(fc, q);
        const float lv = std::clamp(par(6) / 100 + mod(io, 7, 8), 0.0f, 1.0f), norm = 1 / std::sqrt(q / 0.7f);
        for (int i = 0; i < n; ++i) {
            mix += mixStep; const float v = approach(1, lv, 0.002f) * norm;
            const float a = shelf[2](shelf[0](bq[0](drive(il[i], par(1), t == 30)))) * v, b = shelf[3](shelf[1](bq[1](drive(ir[i], par(1), t == 30)))) * v;
            L[i] = il[i] + mix * (a - il[i]); R[i] = ir[i] + mix * (b - ir[i]);
        }
        break;
    }
    case 13: {          // phasers
        const bool fixed = slot.p[4] == 0, off = slot.p[9] && !sw; mixTo(off ? 0.0f : std::abs(par(0)) / 10, n); const float sg = par(0) < 0 ? -1.0f : 1.0f;
        const float hz = fixed ? 0 : rateHzMod(par(4), mod(io, 5, 6)), dep = fixed ? 0 : std::clamp(par(1) / 100 + mod(io, 2, 3), 0.0f, 1.0f), cen = par(7) / 100 + (fixed ? mod(io, 5, 6) : 0), k = fb(par(8)) * 0.9f;
        for (int i = 0; i < n; ++i) {
            mix += mixStep; advance(phase, hz); const float in[2] = { il[i], ir[i] }; float o[2];
            for (int c = 0; c < 2; ++c) {
                const float p = std::clamp(approach(c, cen, 0.002f) + 0.5f * dep * lfoWave(phase + (c && t == 32 ? 0.5 : 0), 10), 0.0f, 1.0f), w = std::tan(kPi * 120 * std::pow(55.0f, p) / kFs), a = (1 - w) / (1 + w);
                env[c] = phaser(c, in[c] + k * env[c], a, 6); o[c] = env[c];
            }
            L[i] = il[i] * (1 - 0.5f * mix) + 0.5f * mix * sg * o[0] * 1.4f; R[i] = ir[i] * (1 - 0.5f * mix) + 0.5f * mix * sg * o[1] * 1.4f;
        }
        break;
    }
    case 14: {          // rotary speaker
        const bool off = slot.p[6] && !sw && slot.p[4] != 7 && slot.p[4] != 8; mixTo(off ? 0.0f : wetSmall(par(0)), n);
        const float target = rateHz(par(2)) + std::clamp(m[size_t(slot.p[4])], 0.0f, 1.0f) * (rateHz(par(3)) - rateHz(par(2))), acc = 0.4f * std::pow(1.35f, par(5)) / kFs, dep = par(1) / 15 * ms(1.2f);
        if (dirty) { lp[0].hz(800); lp[1].hz(800); }
        for (int i = 0; i < n; ++i) {
            mix += mixStep; const float hz = approach(0, target, acc); advance(phase, hz); advance(phase2, hz * 0.87f);
            const float x = (il[i] + ir[i]) * 0.5f, lo = lp[1](lp[0](x)), hi = x - lo; ram[0].push(hi); ram[1].push(lo);
            const float s = std::sin(2 * kPi * float(phase)), c = std::cos(2 * kPi * float(phase)), s2 = std::sin(2 * kPi * float(phase2));
            const float a = ram[0].frac(3 + dep * (1 + s)) * (1 + 0.45f * c), b = ram[0].frac(3 + dep * (1 - s)) * (1 - 0.45f * c), l2 = ram[1].frac(3 + dep * 0.3f * (1 + s2));
            const float wl = a + l2 * (1 + 0.2f * s2), wr = b + l2 * (1 - 0.2f * s2); L[i] = il[i] + mix * (wl - il[i]); R[i] = ir[i] + mix * (wr - ir[i]);
        }
        break;
    }
    case 15: {          // modulated pan
        if (dirty) eq(7, 8);
        mixTo(std::clamp(wetSmall(par(0)) + mod(io, 1, 2), 0.0f, 1.0f), n); const float dep = std::clamp(par(3) / 10 + mod(io, 4, 5), 0.0f, 1.0f), hz = rateHz(par(6)); const double off2 = t == 34 ? 0.5 : 0.25;
        for (int i = 0; i < n; ++i) {
            mix += mixStep; advance(phase, hz); const float x = shelf[2](shelf[0](il[i])), y = shelf[3](shelf[1](ir[i])), pa = 0.5f + 0.5f * dep * lfoWave(phase, 10), pb = 0.5f + 0.5f * dep * lfoWave(phase + off2, 10);
            const float a = x * (1 - pa) + y * (1 - pb), b = x * pa + y * pb; L[i] = x + mix * (a - x); R[i] = y + mix * (b - y);
        }
        break;
    }
    case 16: {          // parametric EQ
        const float f = 100 * std::pow(100.0f, std::clamp(approach(0, par(2) / 100 + mod(io, 5, 6), 0.3f), 0.0f, 1.0f)), q = 0.3f + 6 * std::pow(1 - par(4) / 101, 2.0f);
        for (int c = 0; c < 2; ++c) { bq[c].peak(f, q, par(3)); if (dirty) { shelf[2 + c].high(kEqHz[size_t(slot.p[0])], par(1)); shelf[c].low(kEqHz[size_t(slot.p[7])], par(8)); } }
        for (int i = 0; i < n; ++i) { L[i] = shelf[2](bq[0](shelf[0](il[i]))); R[i] = shelf[3](bq[1](shelf[1](ir[i]))); }
        break;
    }
    case 17: case 18: { // mono chorus or flanger into a stereo delay with sample / hold
        if (dirty) eq(8, 9);
        mixTo(wet100(par(0)), n); const bool hold2 = slot.p[7] && sw; const float hz = rateHz(par(3)), base = ms(par(1)), dep = par(2) / 100 * (g == 17 ? ms(4) : std::max(ms(0.5f), base * 0.48f)), kc = fb(par(4)), kd = fb(par(6));
        for (int i = 0; i < n; ++i) {
            mix += mixStep; advance(phase, hz); const float x = (il[i] + ir[i]) * 0.5f;
            // the modulated line lives in the comb memory, the echoes in the main one
            auto& v = combRam[0]; int& p = combPos[0]; auto rd = [&](float d) { d = std::clamp(d, 1.0f, 8180.0f); const int k = int(d); const float f = d - float(k); auto at = [&](int j) { return v[size_t((p - j) & 8191)]; }; return at(k) + f * (at(k + 1) - at(k)); };
            const float b0 = approach(0, base, 0.0008f), a = rd(b0 + 2 + dep * (1 + lfoWave(phase, 10))), b = rd(b0 + 2 + dep * (1 + lfoWave(phase + 0.25, 10)));
            v[size_t(p)] = x + kc * a; p = (p + 1) & 8191; const float ml = 0.6f * (x + a), mr = 0.6f * (x + b);
            gate += 0.004f * ((hold2 ? 1.0f : 0.0f) - gate); const float d = cr(approach(1, ms(par(5)), 0.0008f)), e1 = ram[0].frac(d), e2 = ram[1].frac(d);
            ram[0].push((ml + kd * e1) * (1 - gate) + e1 * gate); ram[1].push((mr + kd * e2) * (1 - gate) + e2 * gate);
            const float wl = shelf[2](shelf[0](ml + e1)), wr = shelf[3](shelf[1](mr + e2)); L[i] = il[i] + mix * (wl - il[i]); R[i] = ir[i] + mix * (wr - ir[i]);
        }
        break;
    }
    case 19: case 20: case 21: case 22: case 23: case 24: case 25: {   // delay on A, a second mono effect on B
        const float wa = wetSmall(par(0)), ka = fb(par(2));
        if (dirty && g <= 20) setupReverb(g == 19 ? 2 : 5, par(4), par(6));
        if (dirty && g == 25) lp[0].hz(800);
        if (g == 23) bq[0].low(180 * std::pow(45.0f, approach(1, par(4) / 100, 0.3f)), 0.6f + par(5) / 100 * 7);
        const float hz = g == 21 || g == 22 || g == 24 ? rateHz(par(5)) : g == 25 ? rateHz(par(3)) + std::clamp(m[size_t(slot.p[5])], 0.0f, 1.0f) * (rateHz(par(4)) - rateHz(par(3))) : 0, k = g == 21 || g == 22 || g == 24 ? fb(par(6)) : 0;
        for (int i = 0; i < n; ++i) {
            const float a = ram[0].frac(cr(approach(0, ms(par(1)), 0.0008f))); ram[0].push(il[i] + ka * a); L[i] = il[i] + wa * (a - il[i]);
            const float y = ir[i]; float o = y;
            if (g <= 20) { float p, q; reverb(y, p, q, cr(ms(par(5)))); o = y + wet100(par(3)) * (0.7f * p - y); }
            else if (g <= 22) {
                advance(phase, hz); const float base = ms(g == 21 ? par(3) : par(3) * 0.1f), dep = par(4) / 100 * (g == 21 ? ms(4) : ms(3));
                const float w = ram[1].frac(cr(approach(1, base, 0.0008f) + 2 + dep * (1 + lfoWave(phase, 10)))); ram[1].push(y + k * w); o = 0.7f * (y + w);
            } else if (g == 23) o = bq[0](drive(y, par(3), t == 44)) * par(6) / 100;
            else if (g == 24) { advance(phase, hz); const float p = std::clamp(par(3) / 100 + 0.5f * par(4) / 100 * lfoWave(phase, 10), 0.0f, 1.0f), w = std::tan(kPi * 120 * std::pow(55.0f, p) / kFs); env[0] = phaser(0, y + 0.9f * k * env[0], (1 - w) / (1 + w), 10); o = 0.7f * (y + env[0]); }
            else { const float h = approach(1, hz, 0.4f * std::pow(1.35f, par(6)) / kFs); advance(phase, h); const float lo = lp[0](y); ram[1].push(y - lo); const float s = std::sin(2 * kPi * float(phase)); o = lo + ram[1].frac(3 + ms(0.8f) * (1 + s)) * (1 + 0.65f * std::cos(2 * kPi * float(phase))); }
            R[i] = o;
        }
        break;
    }
    case 26: case 27: { // pitch shifters
        const bool md = g == 27; mixTo(std::clamp(wetSmall(par(0)) + mod(io, 1, 2), 0.0f, 1.0f), n);
        const float semis = md ? par(3) * std::clamp(par(4) / 100 + mod(io, 5, 6), 0.0f, 1.0f) : par(3) / 100, k = md ? fb(par(9)) : 0, rl = std::exp2(semis / 12), rr = md ? rl : 1 / rl, dl = ms(par(md ? 7 : 4)), dr = ms(par(md ? 8 : 5));
        for (int i = 0; i < n; ++i) {
            mix += mixStep; const float a = shift(ram[0], phase, approach(2, rl, 0.005f), approach(0, dl, 0.0008f)), b = shift(ram[1], phase2, approach(3, rr, 0.005f), approach(1, dr, 0.0008f));
            ram[0].push(il[i] + k * a); ram[1].push(ir[i] + k * b); L[i] = il[i] + mix * (a - il[i]); R[i] = ir[i] + mix * (b - ir[i]);
        }
        break;
    }
    case 28: {          // compressor - limiter / gate
        const float sens = std::pow(10.0f, par(1) / 50 - 0.5f), ratio = 1 - 1 / (1 + par(2) * 0.2f), thr = std::pow(10.0f, -par(3) / 100 * 2), gt = par(4) * par(4) * 1e-4f * 0.1f, lv = par(5) / 100 * 1.5f;
        for (int i = 0; i < n; ++i) {
            const float in[2] = { il[i], ir[i] }; float o[2];
            for (int c = 0; c < 2; ++c) {
                const float key = slot.p[0] == 0 ? in[c] : slot.p[0] == 1 ? 0.7f * (io.bus[0][i] + io.bus[1][i]) : slot.p[0] == 2 ? 0.7f * (io.bus[2][i] + io.bus[3][i]) : io.bus[c][i];
                const float a = std::abs(key) * sens; env[c] += (a > env[c] ? 0.02f : 0.0003f) * (a - env[c]);
                const float gain = env[c] > thr ? std::pow(env[c] / thr, -ratio) : 1; env[2 + c] += 0.003f * ((env[c] >= gt ? 1.0f : 0.0f) - env[2 + c]); o[c] = in[c] * gain * env[2 + c] * lv;
            }
            L[i] = o[0]; R[i] = o[1];
        }
        break;
    }
    case 29: case 30: { // vocoders
        const bool st = g == 30; const int bands = st ? 14 : 7;
        if (dirty) for (int b = 0; b < bands; ++b) {
            const bool low = t == 50 || t == 52 || t == 54; const float f0 = low ? 160.0f : 300.0f, f1 = (low ? 4200.0f : 8500.0f), f = f0 * std::pow(f1 / f0, float(b) / float(bands - 1));
            float q = st ? 6.0f : 3.2f; if ((t == 50 && b == 0) || (t == 51 && b == bands - 1)) q *= 0.5f;
            for (int c = 0; c < 2; ++c) { const float z1 = bq[b * 2 + c].z1, z2 = bq[b * 2 + c].z2; bq[b * 2 + c].band(f, q); bq[b * 2 + c].z1 = z1; bq[b * 2 + c].z2 = z2; }
        }
        if (dirty) { lp[0].hz(4500); lp[1].hz(4500); }
        const float* mo = io.bus[slot.p[0]]; const float* ca = io.bus[slot.p[2]]; const float ms1 = par(1) / 100 * 12, cs = par(3) / 100 * 4, sib = std::clamp(par(4) / 10 + mod(io, 5, 6), 0.0f, 1.0f);
        const float width = st ? par(7) / 10 : 0, k = st ? fb(par(9)) : 0, dlv = st ? par(10) / 100 : 0;
        for (int i = 0; i < n; ++i) {
            float o[2] = { 0, 0 };
            for (int b = 0; b < bands; ++b) { const float a = std::abs(bq[b * 2](mo[i])); env[b] += (a > env[b] ? 0.02f : 0.003f) * (a - env[b]); const float y = bq[b * 2 + 1](ca[i]) * env[b] * ms1 * cs * 2; const float p = 0.5f + 0.5f * width * (b & 1 ? 1.0f : -1.0f); o[0] += y * 2 * (1 - p); o[1] += y * 2 * p; }
            const float hs = mo[i] - lp[0](mo[i]); o[0] = soft(o[0] + sib * hs); o[1] = soft(o[1] + sib * hs);
            if (st) { const float d = cr(approach(0, ms(par(8)), 0.0008f)), a = ram[0].frac(d), b = ram[1].frac(d); ram[0].push(o[0] + k * a); ram[1].push(o[1] + k * b); o[0] += dlv * a; o[1] += dlv * b; }
            L[i] = o[0]; R[i] = o[1];
        }
        break;
    }
    default: std::copy_n(il, n, L); std::copy_n(ir, n, R); break;
    }
    dirty = false; (void) fn;
}
}
