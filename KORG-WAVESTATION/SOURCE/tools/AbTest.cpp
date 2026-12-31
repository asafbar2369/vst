#include "AbTest.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <sstream>
namespace ws {
static constexpr double kPi = 3.141592653589793;
static double db(double x) { return 20 * std::log10(std::max(x, 1e-9)); }
static double noteHz(double n) { return 440 * std::exp2((n - 69) / 12); }

// ---- files
bool readWav(const std::string& path, AbAudio& a, std::string& error) {
    std::ifstream f(path, std::ios::binary); const std::vector<uint8_t> d{ std::istreambuf_iterator<char>(f), {} }; auto fail = [&](const char* e) { error = path + ": " + e; return false; };
    auto u32 = [&](size_t i) { return uint32_t(d[i] | d[i + 1] << 8 | d[i + 2] << 16) | uint32_t(d[i + 3]) << 24; }; auto u16 = [&](size_t i) { return d[i] | d[i + 1] << 8; };
    if (d.size() < 44 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(&d[8], "WAVE", 4)) return fail("not a WAV file"); int format = 0, channels = 0, bits = 0; a = {};
    for (size_t i = 12; i + 8 <= d.size();) {
        const size_t n = u32(i + 4), at = i + 8; if (!std::memcmp(&d[i], "fmt ", 4) && at + 16 <= d.size()) { format = u16(at); channels = u16(at + 2); a.rate = u32(at + 4); bits = u16(at + 14); if (format == 0xFFFE && n >= 26 && at + 26 <= d.size()) format = u16(at + 24); }
        if (!std::memcmp(&d[i], "data", 4)) {
            if (channels < 1 || !((format == 1 && (bits == 16 || bits == 24 || bits == 32)) || (format == 3 && bits == 32))) return fail("only 16, 24 or 32 bit PCM and 32 bit float");
            const size_t bytes = size_t(bits / 8), frame = bytes * size_t(channels), count = std::min(n, d.size() - at) / frame; a.l.resize(count); a.r.resize(count);
            auto get = [&](size_t p) { if (format == 3) { const uint32_t v = u32(p); float x; std::memcpy(&x, &v, 4); return std::isfinite(x) ? x : 0.f; } int32_t v = 0; for (size_t k = 0; k < bytes; ++k) v = int32_t(uint32_t(v) | uint32_t(d[p + k]) << (8 * (4 - bytes + k))); return float(double(v) / 2147483648.0); };
            for (size_t k = 0; k < count; ++k) { a.l[k] = get(at + k * frame); a.r[k] = channels > 1 ? get(at + k * frame + bytes) : a.l[k]; } return a.rate > 0 && count > 0 ? true : fail("empty");
        }
        i = at + n + (n & 1);
    }
    return fail("no audio data");
}
bool writeWav(const std::string& path, const AbAudio& a) {
    std::vector<uint8_t> o; auto put = [&](const char* s) { o.insert(o.end(), s, s + 4); }; auto w = [&](uint32_t v, int n) { for (int i = 0; i < n; ++i) o.push_back(uint8_t(v >> 8 * i)); }; const auto n = uint32_t(a.size() * 8);
    put("RIFF"); w(36 + n, 4); put("WAVE"); put("fmt "); w(16, 4); w(3, 2); w(2, 2); w(uint32_t(a.rate), 4); w(uint32_t(a.rate) * 8, 4); w(8, 2); w(32, 2); put("data"); w(n, 4);
    for (size_t i = 0; i < a.size(); ++i) for (float x : { a.l[i], a.r[i] }) { uint32_t v; std::memcpy(&v, &x, 4); w(v, 4); }
    std::ofstream f(path, std::ios::binary); f.write(reinterpret_cast<const char*>(o.data()), std::streamsize(o.size())); return bool(f);
}

// ---- measurements
static void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { const auto w = std::polar(1.0, -2 * kPi / double(len)); for (size_t i = 0; i < n; i += len) { std::complex<double> q = 1; for (size_t k = 0; k < len / 2; ++k, q *= w) { const auto u = a[i + k], v = a[i + k + len / 2] * q; a[i + k] = u + v; a[i + k + len / 2] = u - v; } } }
}
namespace {
struct Part {                                                  // one stretch of a recording
    const AbAudio& a; size_t from, to; Part(const AbAudio& x, double t0, double t1) : a(x), from(size_t(std::max(0.0, t0) * x.rate)), to(std::min(x.size(), size_t(std::max(0.0, t1) * x.rate))) { from = std::min(from, to); }
    size_t n() const { return to - from; } double mid(size_t i) const { return 0.5 * (double(a.l[from + i]) + a.r[from + i]); }
    double power() const { double s = 0; for (size_t i = from; i < to; ++i) s += double(a.l[i]) * a.l[i] + double(a.r[i]) * a.r[i]; return n() ? s / double(2 * n()) : 0; }
    std::complex<double> at(double hz, size_t start, size_t len) const { std::complex<double> s = 0; double w = 0; const auto turn = std::polar(1.0, -2 * kPi * hz / a.rate); auto p = std::polar(1.0, -2 * kPi * hz * double(start) / a.rate); for (size_t i = 0; i < len; ++i, p *= turn) { const double g = 0.5 - 0.5 * std::cos(2 * kPi * (double(i) + 0.5) / double(len)); s += p * (g * mid(start + i)); w += g; } return s * (2 / w); }
    double pitch(double hz, size_t start, size_t len) const {    // the partial next to hz, by its phase over growing distances
        double f = hz; for (double hop : { 0.05, 0.2, 0.5 }) { const size_t h = size_t(hop * double(len)), m = len - h; const auto x = at(f, start, m), y = at(f, start + h, m); f += std::arg(y * std::conj(x)) / (2 * kPi) * a.rate / double(h); } return f;
    }
    std::vector<double> envelope(double ms) const { const size_t w = std::max<size_t>(1, size_t(ms * a.rate / 1000)); std::vector<double> e; for (size_t i = 0; i + w <= n(); i += w) { double s = 0; for (size_t k = 0; k < w; ++k) { const double l = a.l[from + i + k], r = a.r[from + i + k]; s += l * l + r * r; } e.push_back(std::sqrt(s / double(2 * w))); } return e; }
    std::vector<double> spectrum() const {                      // mean power in FFT bins of a 16384 point Hann window
        const size_t N = 16384; std::vector<double> p(N / 2, 0.0); int count = 0; std::vector<std::complex<double>> x(N); for (size_t i = 0; i == 0 || i + N <= n(); i += N / 2) { for (int c = 0; c < 2; ++c) { const auto& s = c ? a.r : a.l; for (size_t k = 0; k < N; ++k) x[k] = i + k < n() ? double(s[from + i + k]) * (0.5 - 0.5 * std::cos(2 * kPi * double(k) / double(N))) : 0; fft(x); for (size_t k = 0; k < N / 2; ++k) p[k] += std::norm(x[k]); } ++count; } for (auto& v : p) v *= 16.0 / 3 / double(N) / double(N) / count / 2 / 2 * 1; return p;
    }
};
}
static constexpr double kSilence = 1e-5;                       // -100 dB
static std::pair<double, double> swing(std::vector<double> v, double dt) {     // rate and half the range of a periodic movement
    if (v.size() < 8) return { 0, 0 }; double m = 0; for (double x : v) m += x; m /= double(v.size()); double e = 0; for (auto& x : v) { x -= m; e += x * x; } auto s = v; std::sort(s.begin(), s.end()); const double half = (s[size_t(0.98 * double(s.size() - 1))] - s[size_t(0.02 * double(s.size() - 1))]) / 2; if (e / double(v.size()) < 1e-12) return { 0, half };
    double best = 0, rate = 0; const double T = double(v.size()) * dt; auto power = [&](double hz) { std::complex<double> c = 0; for (size_t i = 0; i < v.size(); ++i) c += std::polar(v[i] * (0.5 - 0.5 * std::cos(2 * kPi * (double(i) + 0.5) / double(v.size()))), -2 * kPi * hz * double(i) * dt); return std::norm(c); };
    for (double hz = 1.2 / T; hz < 0.4 / dt; hz += 0.2 / T) if (const double p = power(hz); p > best) { best = p; rate = hz; } for (double d = 0.1 / T; d > 0.0005 / T; d /= 2) for (double hz : { rate - d, rate + d }) if (const double p = power(hz); p > best) { best = p; rate = hz; } return { rate, half };
}
const char* unitOf(AbProbe::Kind k) {
    using P = AbProbe; switch (k) { case P::Level: case P::Peak: case P::Tones: case P::Residual: case P::Spectrum: case P::Envelope: case P::Balance: case P::EchoRatio: return "dB"; case P::Pitch: case P::VibratoDepth: return "cents"; case P::Rise: case P::Fall: case P::Echo: case P::StepTime: case P::FadeTime: return "ms"; case P::Decay: return "s"; case P::VibratoRate: case P::TremoloRate: return "% of the rate"; case P::TremoloDepth: return "% of the level"; default: return ""; }
}
std::vector<double> measure(const AbAudio& a, double t, const AbProbe& p) {
    using P = AbProbe; const Part w(a, t + p.a, t + p.b); if (w.n() < 64) return {}; const double power = w.power(); if (std::sqrt(power) < kSilence) return {};
    auto track = [&](double winMs) { std::vector<double> v; const size_t len = size_t(winMs * a.rate / 1000), hop = size_t(a.rate / 250), near = std::max<size_t>(1, size_t(a.rate / 2000)); const double hz = p.x[0]; for (size_t i = 0; i + len + near <= w.n(); i += hop) v.push_back(1200 * std::log2(std::max(0.05, 1 + std::arg(w.at(hz, i + near, len) * std::conj(w.at(hz, i, len))) / (2 * kPi) * a.rate / double(near) / hz))); return v; };
    auto pairShare = [&] { std::vector<double> s; const size_t len = size_t(0.012 * a.rate), hop = size_t(a.rate / 1000); for (size_t i = 0; i + len <= w.n(); i += hop) { const double x = std::norm(w.at(p.x[0], i, len)), y = std::norm(w.at(p.x[1], i, len)); s.push_back(y / std::max(1e-20, x + y)); } return s; };
    switch (p.kind) {
        case P::Level: return { 10 * std::log10(power) };
        case P::Peak: { float m = 0; for (size_t i = w.from; i < w.to; ++i) m = std::max({ m, std::abs(a.l[i]), std::abs(a.r[i]) }); return { db(m) }; }
        case P::Pitch: { const double f = w.pitch(p.x[0], 0, w.n()); return { 1200 * std::log2(std::max(1.0, f) / p.x[0]) }; }
        case P::Tones: { std::vector<double> v; for (double hz : p.x) { if (hz > a.rate * 0.45) { v.push_back(-180); continue; } const double f = w.pitch(hz, 0, w.n()); double y = std::abs(w.at(hz, 0, w.n())); if (std::abs(f / hz - 1) < 0.02) y = std::max(y, std::abs(w.at(f, 0, w.n()))); v.push_back(db(y)); } return v; }   // also a little out of tune
        case P::Residual: { const auto s = w.spectrum(); const double bin = a.rate / 16384, f = w.pitch(p.x[0], 0, w.n()); double all = 0, rest = 0; for (size_t k = 3; k < s.size() && double(k) * bin < 15000; ++k) { all += s[k]; const double h = double(k) * bin / f; if (std::abs(h - std::round(h)) * f > 4 * bin || h < 0.5) rest += s[k]; } return { 10 * std::log10(std::max(1e-12, rest / std::max(1e-20, all))) }; }
        case P::Spectrum: { const auto s = w.spectrum(); std::vector<double> v; const double bin = a.rate / 16384; for (int b = -13; b <= 12; ++b) { const double lo = 1000 * std::exp2((b - 0.5) / 3), hi = 1000 * std::exp2((b + 0.5) / 3); double e = 0; for (size_t k = size_t(lo / bin); k < s.size() && double(k) * bin < hi; ++k) if (double(k) * bin >= lo) e += s[k]; v.push_back(10 * std::log10(std::max(1e-14, e))); } return v; }
        case P::Rise: { const auto e = w.envelope(p.x.empty() ? 2 : p.x[0]); const double step = p.x.empty() ? 2 : p.x[0], m = *std::max_element(e.begin(), e.end()); double t1 = -1; auto cross = [&](size_t i, double y) { return i ? (double(i) - (e[i] - y) / std::max(1e-12, e[i] - e[i - 1])) * step : 0; }; for (size_t i = 0; i < e.size(); ++i) { if (t1 < 0 && e[i] >= 0.1 * m) t1 = cross(i, 0.1 * m); if (e[i] >= 0.9 * m) return { cross(i, 0.9 * m) - t1 }; } return {}; }
        case P::Fall: { const double step = 2; const auto e = w.envelope(step); if (e.size() < 4) return {}; const double y = std::max(e[0], e[1]) * 0.1; for (size_t i = 1; i < e.size(); ++i) if (e[i] < y) return { (double(i) - (y - e[i]) / std::max(1e-12, e[i - 1] - e[i])) * step }; return {}; }
        case P::Envelope: { auto e = w.envelope((p.b - p.a) * 1000 / 40); e.resize(std::min<size_t>(40, e.size())); for (auto& x : e) x = db(x); return e; }
        case P::VibratoRate: { const double r = swing(track(8), double(size_t(a.rate / 250)) / a.rate).first; return r > 0 ? std::vector<double>{ r } : std::vector<double>{}; }
        case P::VibratoDepth: return { swing(track(8), double(size_t(a.rate / 250)) / a.rate).second };
        case P::TremoloRate: case P::TremoloDepth: { const auto e = w.envelope(4); double m = 0; for (double x : e) m += x / double(e.size()); const auto [r, h] = swing(e, 0.004); if (p.kind == P::TremoloDepth) return { 100 * h / m }; return r > 0 ? std::vector<double>{ r } : std::vector<double>{}; }
        case P::Echo: case P::EchoRatio: { const auto fine = w.envelope(0.25); std::vector<double> e(fine.size() > 8 ? fine.size() - 8 : 0); for (size_t i = 0; i < e.size(); ++i) { for (size_t k = 0; k < 8; ++k) e[i] += fine[i + k] * fine[i + k]; e[i] = std::sqrt(e[i]); } const size_t skip = size_t(4 * p.x[0]); const auto first = std::max_element(e.begin(), e.begin() + ptrdiff_t(std::min(e.size(), skip))); if (e.size() < 2 * skip) return {}; const auto next = std::max_element(first + ptrdiff_t(skip), e.end()); if (*next < *first * 1e-3) return {}; if (p.kind == P::Echo) return { double(next - first) / 4 }; return { db(*next / *first) }; }
        case P::Decay: { const auto e = w.envelope(5); std::vector<double> s(e.size() + 1, 0.0); for (size_t i = e.size(); i-- > 0;) s[i] = s[i + 1] + e[i] * e[i]; size_t i5 = 0, i25 = 0; while (i5 < e.size() && s[i5] > s[0] * 0.3162) ++i5; while (i25 < e.size() && s[i25] > s[0] * 0.003162) ++i25; if (i25 + 1 >= e.size()) return {}; return { double(i25 - i5) * 0.005 * 3 }; }
        case P::Balance: case P::Correlation: { double l = 0, r = 0, x = 0; for (size_t i = w.from; i < w.to; ++i) { l += double(a.l[i]) * a.l[i]; r += double(a.r[i]) * a.r[i]; x += double(a.l[i]) * a.r[i]; } if (p.kind == P::Balance) return { std::clamp(10 * std::log10((l + 1e-12) / (r + 1e-12)), -60.0, 60.0) }; return l * r > 1e-20 ? std::vector<double>{ x / std::sqrt(l * r) } : std::vector<double>{}; }
        case P::StepTime: case P::FadeTime: {
            const auto s = pairShare(); std::vector<double> at, len; bool high = s.empty() ? false : s[0] > 0.5; double left = -1;
            for (size_t i = 1; i < s.size(); ++i) { const double y = high ? 1 - s[i] : s[i], q = high ? 1 - s[i - 1] : s[i - 1]; if (q < 0.1 && y >= 0.1) left = double(i); if (y > 0.5) { at.push_back(double(i) - (y - 0.5) / std::max(1e-9, y - q)); size_t k = i; while (k < s.size() && (high ? 1 - s[k] : s[k]) < 0.9) ++k; if (left >= 0 && k < s.size()) len.push_back(double(k) - left); high = !high; left = -1; } }
            if (p.kind == P::FadeTime) { if (len.empty()) return {}; double m = 0; for (double x : len) m += x; return { m / double(len.size()) }; } if (at.size() < 3) return {}; return { (at.back() - at.front()) / double(at.size() - 1) };
        }
        case P::Sounding: { double m = 0; std::vector<double> v; for (double hz : p.x) { v.push_back(std::abs(w.at(hz, 0, w.n()))); m = std::max(m, v.back()); } int n = 0; for (double x : v) n += x > m * 0.05; return { double(n) }; }
    }
    return {};
}

// ---- the diagnostic bank. Its waves are expansion waves, which the EX, the A/D and the SR all have: SftKalim1a, nearly a sine wave; TrashWave, all harmonics; Claves, a click.
static constexpr int kPure = 449, kRich = 413, kClick = 466;
AbSuite diagnosticSuite(Library& lib) {
    AbSuite s; Bank& bank = lib.bank[0]; lib.initBank(0); bank.present = true; using P = AbProbe; int patches = 0;
    struct Patch { uint8_t* p; void g(int f, int x) { setRaw(p, kPatchFields[size_t(f)], x); } void v(int f, int x, int w = 0) { setRaw(waveBlock(p, w), kWaveFields[size_t(f)], x); } };
    auto patch = [&](const std::string& name, int wave) { Patch q{ bank.patch[patches++] }; initPatch(q.p); setName(q.p, name); for (int w = 0; w < 4; ++w) { setPatchWaveNumber(q.p, w, wave); for (int f : { wf::VelAegA, wf::VelAegR, wf::KeyAegR, wf::KeyFilter, wf::AegRate4, wf::EgRate4 }) q.v(f, 0, w); } return q; };
    auto test = [&](const std::string& id, const char* group, double length, std::vector<AbEvent> ev, std::vector<AbProbe> pr) -> AbTest& { AbTest t; t.id = id; t.group = group; t.number = int(s.tests.size()); t.length = length; t.events = std::move(ev); t.probes = std::move(pr); uint8_t* f = bank.perf[t.number]; initPerformance(f); setName(f, "AB " + id); FxConfig fx; fx.mix3 = fx.mix4 = 0; encodeFx(fx, f + kFxOffset); setPartPatch(partBlock(f, 0), 0, patches - 1); setPartModes(partBlock(f, 0), 3, 0, 2); s.tests.push_back(std::move(t)); return s.tests.back(); };
    auto note = [](double t, double len, int n, int vel = 100) { return std::vector<AbEvent>{ { t, 0x90, uint8_t(n), uint8_t(vel) }, { t + len, 0x80, uint8_t(n), 64 } }; }; auto join = [](std::vector<std::vector<AbEvent>> v) { std::vector<AbEvent> o; for (auto& x : v) o.insert(o.end(), x.begin(), x.end()); std::stable_sort(o.begin(), o.end(), [](auto& a, auto& b) { return a.t < b.t; }); return o; };
    auto harmonics = [](double f, int n) { std::vector<double> v; for (int i = 1; i <= n && i * f < 14000; ++i) v.push_back(i * f); return v; }; const double c4 = noteHz(60); auto cc = [](double t, int n, int v) { return std::vector<AbEvent>{ { t, 0xB0, uint8_t(n), uint8_t(v) } }; };

    patch("SYNC", kClick); test("SYNC", "Level", 3, join({ note(0.5, 0.2, 60), note(0.9, 0.2, 60), note(1.5, 0.2, 60) }), { { P::Peak, "Peak of a short attack", 0.45, 0.85, 1 }, { P::Spectrum, "Spectrum of a short attack", 0.45, 0.85, 3 }, { P::Rise, "Attack time", 0.45, 0.85, 3, { 0.5 } } });
    patch("PURE", kPure); test("LEVEL", "Level", 3, note(0.5, 2, 60), { { P::Level, "Level", 1, 2.2, 0.5 }, { P::Peak, "Peak", 1, 2.2, 0.5 }, { P::Pitch, "Pitch", 0.8, 2.4, 2, { c4 } }, { P::Tones, "Harmonics 1 to 8", 1, 2.2, 1.5, harmonics(c4, 8) }, { P::Residual, "Everything between the harmonics", 1, 2.2, 6, { c4 } }, { P::Balance, "Left to right", 1, 2.2, 0.5 }, { P::Correlation, "Correlation of left and right", 1, 2.2, 0.05 } });
    { std::vector<std::vector<AbEvent>> e; std::vector<AbProbe> p; static const char* pn[] = { "Pitch C2", "Pitch C3", "Pitch G4", "Pitch C5", "Pitch C6", "Pitch C7" }; static const char* ln[] = { "Level C2", "Level C3", "Level G4", "Level C5", "Level C6", "Level C7" }; const int n[] = { 36, 48, 67, 72, 84, 96 }; for (int i = 0; i < 6; ++i) { const double t = 0.5 + 0.8 * i; e.push_back(note(t, 0.7, n[i])); p.push_back({ P::Pitch, pn[i], t + 0.1, t + 0.65, 2, { noteHz(n[i]) } }); p.push_back({ P::Level, ln[i], t + 0.1, t + 0.65, 1 }); } test("KEYS", "Pitch", 5.6, join(e), p); }
    test("BEND", "Pitch", 3.2, join({ note(0.5, 2.4, 60), { { 1.2, 0xE0, 127, 127 } }, { { 1.9, 0xE0, 0, 0 } }, { { 2.6, 0xE0, 0, 64 } } }), { { P::Pitch, "Bend up", 1.4, 1.85, 5, { noteHz(62) } }, { P::Pitch, "Bend down", 2.1, 2.55, 5, { noteHz(58) } } });
    { auto q = patch("VELOCITY", kPure); q.v(wf::VelAegA, 99); std::vector<std::vector<AbEvent>> e; std::vector<AbProbe> p; static const char* n[] = { "Velocity 1", "Velocity 32", "Velocity 64", "Velocity 96", "Velocity 127" }; const int v[] = { 1, 32, 64, 96, 127 }; for (int i = 0; i < 5; ++i) { const double t = 0.5 + 0.6 * i; e.push_back(note(t, 0.45, 60, v[i])); p.push_back({ P::Level, n[i], t + 0.1, t + 0.4, 1 }); } test("VELOCITY", "Velocity", 3.8, join(e), p); }
    patch("RICH", kRich); test("INTERPOLATION", "Oscillator", 5, join({ note(0.5, 1, 48), note(1.8, 1, 60), note(3.1, 1, 86) }), { { P::Tones, "Harmonics C3", 0.8, 1.4, 1.5, harmonics(noteHz(48), 40) }, { P::Residual, "Between the harmonics, C3", 0.8, 1.4, 4, { noteHz(48) } }, { P::Tones, "Harmonics C4", 2.1, 2.7, 1.5, harmonics(c4, 30) }, { P::Residual, "Between the harmonics, C4", 2.1, 2.7, 4, { c4 } }, { P::Tones, "Harmonics D6", 3.4, 4, 2, harmonics(noteHz(86), 12) }, { P::Residual, "Between the harmonics, D6", 3.4, 4, 4, { noteHz(86) } } });
    for (int c : { 0, 20, 40, 60, 80 }) { auto q = patch("CUTOFF " + std::to_string(c), kRich); q.v(wf::Cutoff, c); test("CUTOFF" + std::to_string(c), "Filter", 2.2, note(0.5, 1.4, 36), { { P::Tones, "Harmonics 1 to 60", 0.8, 1.8, 2, harmonics(noteHz(36), 60) }, { P::Level, "Level", 0.8, 1.8, 1 } }); }
    for (int x : { 40, 99 }) { auto q = patch("EXCITER " + std::to_string(x), kRich); q.v(wf::Cutoff, 60); q.v(wf::Exciter, x); test("EXCITER" + std::to_string(x), "Filter", 2.2, note(0.5, 1.4, 36), { { P::Tones, "Harmonics 1 to 60", 0.8, 1.8, 2, harmonics(noteHz(36), 60) } }); }
    { auto q = patch("FILTER ENV", kRich); q.v(wf::Cutoff, 20); q.v(wf::S1Filter, 6); q.v(wf::S1FilterAmt, 100); q.v(wf::EgLevel0, 0); q.v(wf::EgRate1, 50); q.v(wf::EgLevel1, 99); q.v(wf::EgRate2, 60); q.v(wf::EgLevel2, 30); q.v(wf::EgLevel3, 30); test("FILTERENV", "Filter", 4.5, note(0.5, 3.6, 48), { { P::Envelope, "Loudness while the filter moves", 0.55, 4, 2 }, { P::Spectrum, "Spectrum at the start", 0.6, 1, 3 }, { P::Spectrum, "Spectrum at the end", 3.4, 4, 3 } }); }
    for (int r : { 30, 60, 80 }) { auto q = patch("ATTACK " + std::to_string(r), kPure); q.v(wf::AegLevel0, 0); q.v(wf::AegRate1, r); const double len = r == 80 ? 7 : r == 60 ? 3 : 1.5; test("ATTACK" + std::to_string(r), "Envelopes", len + 1, note(0.5, len, 60), { { P::Rise, "10 to 90 % of the attack", 0.48, 0.4 + len, r == 80 ? 60. : r == 60 ? 15. : 5. }, { P::Envelope, "Shape", 0.5, 0.45 + len, 2 } }); }
    for (int r : { 30, 60, 80 }) { auto q = patch("RELEASE " + std::to_string(r), kPure); q.v(wf::AegRate4, r); const double len = r == 80 ? 7 : r == 60 ? 3 : 1.5; test("RELEASE" + std::to_string(r), "Envelopes", len + 1.2, note(0.4, 0.6, 60), { { P::Fall, "Time to -20 dB", 1.0, 1 + len, r == 80 ? 60. : r == 60 ? 15. : 5. }, { P::Envelope, "Shape", 1.0, 1 + len / 2, 2 } }); }
    { auto q = patch("DECAY", kPure); q.v(wf::AegRate1, 0); q.v(wf::AegRate2, 50); q.v(wf::AegLevel2, 50); q.v(wf::AegRate3, 60); q.v(wf::AegLevel3, 80); test("SEGMENTS", "Envelopes", 4, note(0.5, 3, 60), { { P::Envelope, "Shape of four segments", 0.52, 3.4, 1.5 } }); }
    static const char* shape[] = { "TRIANGLE", "SQUARE", "SAWTOOTH", "RAMP" }; for (int i = 0; i < 4; ++i) { auto q = patch(std::string("LFO ") + shape[i], kPure); q.v(wf::Lfo1Shape, i); q.v(wf::Lfo1Rate, 75); q.v(wf::Lfo1Amt, 60); q.v(wf::S1Pitch, 4); q.v(wf::S1PitchAmt, 60); test(std::string("LFO") + shape[i], "LFO", 3.6, note(0.5, 2.9, 84), { { P::VibratoRate, "Rate", 0.6, 3.3, 2, { noteHz(84) } }, { P::VibratoDepth, "Depth", 0.6, 3.3, 8, { noteHz(84) } } }); }
    { auto q = patch("LFO FAST", kPure); q.v(wf::Lfo1Shape, 0); q.v(wf::Lfo1Rate, 85); q.v(wf::Lfo1Amt, 100); q.v(wf::S1Amp, 4); q.v(wf::S1AmpAmt, 80); test("TREMOLO", "LFO", 2.6, note(0.5, 1.9, 72), { { P::TremoloRate, "Rate", 0.7, 2.3, 2 }, { P::TremoloDepth, "Depth", 0.7, 2.3, 5 } }); }
    const std::vector<double> four = { noteHz(48), noteHz(60), noteHz(67), noteHz(72) }; auto vectorPatch = [&](const char* n) { auto q = patch(n, kPure); q.g(pf::NumWaves, 2); q.v(wf::Coarse, -12, 0); q.v(wf::Coarse, 0, 1); q.v(wf::Coarse, 7, 2); q.v(wf::Coarse, 12, 3); return q; };
    { auto q = vectorPatch("VECTOR"); for (int f = pf::MixX0; f <= pf::MixX4; ++f) q.g(f, 127); test("VECTOR", "Vector synthesis", 6, join({ note(0.5, 5, 60), cc(0.05, 16, 64), cc(0.05, 17, 64), cc(1.2, 16, 0), cc(2, 16, 127), cc(2.8, 16, 64), cc(2.8, 17, 127), cc(3.6, 17, 0), cc(4.4, 16, 96), cc(4.4, 17, 96), cc(5.8, 16, 64), cc(5.8, 17, 64) }),
        { { P::Tones, "Waves A to D, joystick at rest", 0.7, 1.15, 1, four }, { P::Tones, "Joystick at the left", 1.4, 1.95, 1, four }, { P::Tones, "Joystick at the right", 2.2, 2.75, 1, four }, { P::Tones, "Joystick at the top", 3, 3.55, 1, four }, { P::Tones, "Joystick at the bottom", 3.8, 4.35, 1, four }, { P::Tones, "Joystick at the upper right", 4.6, 5.4, 1, four } }); }
    { auto q = vectorPatch("MIX ENVELOPE"); const int x[5] = { 0, 254, 254, 0, 127 }, y[5] = { 0, 0, 254, 254, 127 }; for (int i = 0; i < 5; ++i) { q.g(pf::MixX0 + i, x[i]); q.g(pf::MixY0 + i, y[i]); } for (int i = 0; i < 4; ++i) q.g(pf::MixRate1 + i, 50); std::vector<AbProbe> p; static const char* n[] = { "Waves A to D after 0.1 s", "Waves A to D after 0.4 s", "Waves A to D after 0.8 s", "Waves A to D after 1.4 s", "Waves A to D after 2.4 s" }; int i = 0; for (double t : { 0.1, 0.4, 0.8, 1.4, 2.4 }) p.push_back({ P::Tones, n[i++], 0.45 + t, 0.55 + t, 2, four }); p.push_back({ P::Envelope, "Loudness", 0.52, 3.3, 1.5 }); test("MIXENV", "Vector synthesis", 4, note(0.5, 3, 60), p); }
    int seq = 0; auto sequence = [&](const char* id, int duration, int fade, int loopEnd, bool both) { auto q = patch(std::string("SEQ ") + id, kPure); setPatchWaveNumber(q.p, 0, seq); setPatchWaveBank(q.p, 0, 0); Sequence e; e.name = id; for (int i = 0; i < 8; ++i) { SeqStep st; st.wave = kPure; st.coarse = i & 1 ? 12 : 0; st.duration = duration; st.xfade = fade; e.steps.push_back(st); } e.loopStart = 0; e.loopEnd = loopEnd; e.loopCount = 127; e.backForth = both; seqThresholds(e); writeSequence(bank.ws, seq++, e); return q; }; const std::vector<double> two = { c4, 2 * c4 };
    for (auto [id, d, f] : { std::tuple{ "SEQHARD", 24, 0 }, { "SEQFADE", 24, 12 }, { "SEQLONG", 72, 60 } }) { sequence(id, d, f, 7, false); test(id, "Wave sequencing", d > 24 ? 6.6 : 3.6, note(0.5, d > 24 ? 6 : 3, 60), { { P::StepTime, "Time from step to step", 0.6, d > 24 ? 6.4 : 3.4, 1, two }, { P::FadeTime, "Length of a crossfade", 0.6, d > 24 ? 6.4 : 3.4, 6, two }, { P::Envelope, "Loudness", 0.6, d > 24 ? 6.4 : 3.4, 2 } }); }
    { auto q = patch("PAN", kPure); (void) q; const int part = int(s.tests.size()); test("PAN25", "Stereo", 2, note(0.5, 1.2, 60), { { P::Balance, "Left to right at pan 75/25", 0.7, 1.6, 1 } }); setRaw(partBlock(bank.perf[part], 0), kPartFields[size_t(ppf::Output)], 25); }
    { patch("VOICES", kPure); std::vector<std::vector<AbEvent>> e; std::vector<double> hz; for (int i = 0; i < 40; ++i) { e.push_back(note(0.5 + 0.03 * i, 2.8 - 0.03 * i, 36 + i)); hz.push_back(noteHz(36 + i)); } test("VOICES", "Voices", 4, join(e), { { P::Sounding, "Notes that sound of 40 held", 2.2, 3.2, 0.5, hz } }); setRaw(partBlock(bank.perf[s.tests.back().number], 0), kPartFields[size_t(ppf::Level)], 14); }      // quiet: 32 voices at full level drive the converter into distortion
    auto effect = [&](const char* id, int type, std::vector<std::pair<int, int>> set, double length, std::vector<AbEvent> ev, std::vector<AbProbe> p) { const int n = int(s.tests.size()); test(id, "Effects", length, std::move(ev), std::move(p)); FxConfig c; c.series = true; c.mix3 = c.mix4 = 0; setFxType(c.fx[0], type); for (auto [i, v] : set) c.fx[0].p[size_t(i)] = v; encodeFx(c, bank.perf[n] + kFxOffset); };
    patch("CLICK", kClick);
    effect("DELAY", 15, { { 0, 50 }, { 3, 250 }, { 6, 0 }, { 7, 60 } }, 3, note(0.5, 0.2, 60), { { P::Echo, "Delay time", 0.48, 0.9, 1, { 150 } }, { P::EchoRatio, "Echo to direct sound", 0.48, 0.9, 1, { 150 } }, { P::Envelope, "Echoes", 0.5, 2.5, 3 } });
    effect("HALL", 2, { { 0, 100 } }, 6, note(0.5, 0.2, 60), { { P::Decay, "Reverberation time", 0.6, 5.8, 0.25 }, { P::Spectrum, "Spectrum of the reverberation", 0.8, 2, 3 }, { P::Correlation, "Correlation of left and right", 0.8, 2, 0.15 }, { P::Envelope, "Decay", 0.6, 3, 3 } });
    effect("ROOM", 5, { { 0, 100 } }, 3, note(0.5, 0.2, 60), { { P::Decay, "Reverberation time", 0.6, 2.8, 0.15 }, { P::Spectrum, "Spectrum of the reverberation", 0.6, 1.4, 3 } });
    patch("FX RICH", kRich); auto held = note(0.5, 3, 60);
    effect("DRY", 0, {}, 4, held, { { P::Level, "Level", 0.8, 3.2, 0.5 }, { P::Spectrum, "Spectrum", 0.8, 3.2, 1.5 } });
    effect("CHORUS", 21, {}, 4, held, { { P::Spectrum, "Spectrum", 0.8, 3.2, 3 }, { P::Correlation, "Correlation of left and right", 0.8, 3.2, 0.15 }, { P::TremoloDepth, "Movement of the level", 0.8, 3.2, 6 } });
    effect("PHASER", 31, {}, 4, held, { { P::Spectrum, "Spectrum", 0.8, 3.2, 3 }, { P::TremoloDepth, "Movement of the level", 0.8, 3.2, 6 } });
    effect("EQ", 36, { { 1, 0 }, { 3, 12 }, { 4, 50 }, { 8, 0 } }, 4, held, { { P::Spectrum, "Spectrum", 0.8, 3.2, 1.5 } });
    patch("FX PURE", kPure); effect("OVERDRIVE", 30, {}, 4, held, { { P::Tones, "Harmonics 1 to 12", 0.8, 3.2, 3, harmonics(c4, 12) }, { P::Level, "Level", 0.8, 3.2, 1 } });
    for (int i = 0; i < patches; ++i) refreshDerived(bank.patch[i]); bank.index.rebuild(bank.ws); double t = 2; for (auto& x : s.tests) { x.start = t; t += x.length; } s.length = t + 1; return s;
}
AbSuite factorySuite(Control& c, int most) {
    AbSuite s; using P = AbProbe; std::vector<std::pair<int, int>> ok; for (int b = 3; b <= 10; ++b) if (c.library().bank[b].present) for (int n = 0; n < kPerfs; ++n) { const auto d = c.dependencies({ ItemKind::Performance, b, n }); if (!d.empty() && std::all_of(d.begin(), d.end(), [](auto& x) { return x.available && !(x.id.kind == ItemKind::Wave && x.id.num >= kInput1Wave); })) ok.push_back({ b, n }); }
    const int count = std::min(most, int(ok.size())); double t = 2; for (int i = 0; i < count; ++i) { const auto [b, n] = ok[size_t(i) * ok.size() / size_t(count)]; AbTest x; x.id = std::string(kBankNames[b]) + "-" + std::to_string(n); x.group = "Factory performances"; x.bank = b; x.number = n; x.start = t; x.length = 6; for (int k : { 48, 60, 67 }) { x.events.push_back({ 0.5, 0x90, uint8_t(k), 100 }); } for (int k : { 48, 60, 67 }) x.events.push_back({ 4, 0x80, uint8_t(k), 64 });
        x.probes = { { P::Level, "Level", 0.6, 3.9, 1.5 }, { P::Spectrum, "Spectrum", 0.6, 3.9, 3 }, { P::Envelope, "Loudness", 0.5, 5.8, 4 }, { P::Balance, "Left to right", 0.6, 3.9, 1.5 }, { P::Correlation, "Correlation of left and right", 0.6, 3.9, 0.2 } }; s.tests.push_back(std::move(x)); t += 6; }
    s.length = t + 1; return s;
}
static std::vector<AbEvent> timeline(const AbSuite& s) {
    static const std::pair<int, int> select[kNumBanks] = { { 0, 0 }, { 0, 50 }, { 2, 0 }, { 2, 50 }, { 3, 0 }, { 3, 50 }, { 4, 0 }, { 4, 50 }, { 5, 0 }, { 5, 50 }, { 1, 0 }, { 1, 50 } };   // controller 32 and first program: the SR's own numbers
    std::vector<AbEvent> e; for (auto& t : s.tests) { const auto [lsb, first] = select[t.bank]; e.push_back({ t.start, 0xB0, 0, 0 }); e.push_back({ t.start, 0xB0, 32, uint8_t(lsb) }); e.push_back({ t.start + 0.005, 0xC0, uint8_t(first + t.number), 0 }); for (auto x : t.events) { x.t += t.start; e.push_back(x); } } std::stable_sort(e.begin(), e.end(), [](auto& a, auto& b) { return a.t < b.t; }); return e;
}
std::vector<uint8_t> AbSuite::midiFile() const {                 // 120 beats a minute, 960 ticks a beat: 1920 ticks a second
    std::vector<uint8_t> t = { 0, 0xFF, 0x51, 3, 0x07, 0xA1, 0x20 }; long at = 0; auto var = [&](long v) { uint8_t b[5]; int n = 0; do b[n++] = uint8_t(v & 127); while (v >>= 7); while (n--) t.push_back(uint8_t(b[n] | (n ? 0x80 : 0))); };
    for (auto& e : timeline(*this)) { const long x = std::lround(e.t * 1920); var(x - at); at = x; t.push_back(e.s); t.push_back(e.d1); if ((e.s & 0xF0) != 0xC0) t.push_back(e.d2); } var(std::max(0L, std::lround(length * 1920) - at)); t.insert(t.end(), { 0xFF, 0x2F, 0 });
    std::vector<uint8_t> o = { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x03, 0xC0, 'M', 'T', 'r', 'k' }; for (int s = 24; s >= 0; s -= 8) o.push_back(uint8_t(t.size() >> s)); o.insert(o.end(), t.begin(), t.end()); return o;
}
std::string AbSuite::manifest() const { std::ostringstream o; o << "start,length,bank,performance,test,group\n"; for (auto& t : tests) o << t.start << "," << t.length << "," << kBankNames[t.bank] << "," << t.number << "," << t.id << "," << t.group << "\n"; return o.str(); }
AbAudio renderSuite(Control& c, const AbSuite& s, double rate) {
    Synth y; y.prepare(rate, true); y.engine.setLibrary(&c.library()); y.engine.setWaves(c.waveSet().get()); y.engine.setGlobals(c.globals); std::string why; const auto fx = ChipEffects::create(c.roms, why); y.engine.setChipEffects(fx.get()); y.reset();
    const auto ev = timeline(s); AbAudio a; a.rate = rate; const size_t n = size_t(s.length * rate), latency = size_t(y.latencySamples()); a.l.reserve(n + 512); a.r.reserve(n + 512); std::vector<float> o[4]; float* p[4]; for (int i = 0; i < 4; ++i) { o[i].resize(480); p[i] = o[i].data(); } size_t e = 0;
    for (size_t i = 0; i < n + latency; i += 480) { std::vector<MidiEvent> now; for (; e < ev.size() && size_t(ev[e].t * rate) < i + 480; ++e) now.push_back({ int(size_t(ev[e].t * rate) - i), ev[e].s, ev[e].d1, ev[e].d2 }); y.process(p, nullptr, 480, now.data(), int(now.size())); a.l.insert(a.l.end(), o[0].begin(), o[0].end()); a.r.insert(a.r.end(), o[1].begin(), o[1].end()); }
    a.l.erase(a.l.begin(), a.l.begin() + ptrdiff_t(latency)); a.r.erase(a.r.begin(), a.r.begin() + ptrdiff_t(latency)); a.l.resize(n); a.r.resize(n); return a;
}

// ---- comparison
static double findOffset(const AbAudio& ref, const AbAudio& ours, double attack) {      // seconds by which the reference is later, from the loudness of the whole recording
    auto env = [](const AbAudio& a) { auto e = Part(a, 0, double(a.size()) / a.rate).envelope(1); for (auto& x : e) x = std::sqrt(x); double m = 0; for (double x : e) m += x / double(std::max<size_t>(1, e.size())); for (auto& x : e) x -= m; return e; }; const auto a = env(ref), b = env(ours); size_t n = 1; while (n < a.size() + b.size()) n <<= 1;
    std::vector<std::complex<double>> x(n), y(n); for (size_t i = 0; i < a.size(); ++i) x[i] = a[i]; for (size_t i = 0; i < b.size(); ++i) y[i] = b[i]; fft(x); fft(y); for (size_t i = 0; i < n; ++i) x[i] = std::conj(x[i] * std::conj(y[i])); fft(x); size_t best = 0; for (size_t i = 0; i < n; ++i) if (x[i].real() > x[best].real()) best = i;
    const double ms = best < a.size() ? double(best) : double(best) - double(n); auto fine = [](const AbAudio& r, double t) { const Part p(r, t - 0.02, t + 0.06); if (!p.n()) return -1.0; float m = 0; for (size_t i = 0; i < p.n(); ++i) m = std::max(m, std::abs(float(p.mid(i)))); for (size_t i = 0; i < p.n(); ++i) if (std::abs(p.mid(i)) > 0.2 * m) return double(p.from + i) / r.rate; return -1.0; };
    const double p = fine(ref, attack + ms / 1000), q = fine(ours, attack); const double d = p > 0 && q > 0 ? p - q : ms / 1000; return std::abs(d - ms / 1000) < 0.02 ? d : ms / 1000;     // the first attack, to a fraction of a millisecond
}
AbReport compare(const AbSuite& s, const AbAudio& ref, const AbAudio& ours) {
    using P = AbProbe; AbReport r; if (s.tests.empty()) return r; r.offset = findOffset(ref, ours, s.tests[0].start + (s.tests[0].events.empty() ? 0.5 : s.tests[0].events[0].t)); std::vector<double> gains;
    for (auto& t : s.tests) for (auto& p : t.probes) { AbResult x{ &t, &p, measure(ref, t.start + r.offset, p), measure(ours, t.start, p) }; if (p.kind == P::Level && !x.reference.empty() && !x.ours.empty()) gains.push_back(x.reference[0] - x.ours[0]); r.results.push_back(std::move(x)); }
    if (!gains.empty()) { std::nth_element(gains.begin(), gains.begin() + ptrdiff_t(gains.size() / 2), gains.end()); r.gainDb = gains[gains.size() / 2]; }
    for (auto& x : r.results) {
        if (x.reference.empty() || x.ours.empty()) { x.verdict = x.reference.empty() ? AbResult::NoReference : AbResult::NotHere; if (x.reference.empty() && x.ours.empty()) x.verdict = AbResult::NoReference; continue; }
        const auto k = x.probe->kind; const bool absolute = k == P::Level || k == P::Peak || k == P::Tones || k == P::Spectrum || k == P::Envelope; const double shift = absolute ? r.gainDb : 0; double worst = 0;
        if (x.reference.size() > 1) { const double top = std::max(*std::max_element(x.reference.begin(), x.reference.end()), *std::max_element(x.ours.begin(), x.ours.end()) + shift), floor = top - 45; for (size_t i = 0; i < std::min(x.reference.size(), x.ours.size()); ++i) { const double d = std::max(x.ours[i] + shift, floor) - std::max(x.reference[i], floor); if (std::abs(d) > std::abs(worst)) worst = d; } }   // what is 45 dB below the loudest part does not count
        else if (k == P::VibratoRate || k == P::TremoloRate) worst = 100 * (x.ours[0] / x.reference[0] - 1); else worst = x.ours[0] + shift - x.reference[0];
        x.difference = worst; const double q = std::abs(worst) / x.probe->tolerance; x.verdict = q <= 1 ? AbResult::Match : q <= 3 ? AbResult::Near : AbResult::Differs;
    }
    return r;
}
int AbReport::count(int v) const { int n = 0; for (auto& x : results) n += int(x.verdict) == v; return n; }
static const char* kVerdicts[] = { "match", "near", "DIFFERS", "nothing in the reference", "nothing here" };
static std::string number(const std::vector<double>& v) { if (v.empty()) return "-"; if (v.size() > 1) return std::to_string(v.size()) + " values"; char b[32]; std::snprintf(b, sizeof b, "%.2f", v[0]); return b; }
std::string AbReport::markdown(const std::string& name) const {
    std::ostringstream o; char b[200]; std::snprintf(b, sizeof b, "The reference is %.1f ms later and %+.2f dB louder; both are taken out before the comparison.\n\n", offset * 1000, gainDb); o << "# Comparison with " << name << "\n\n" << b;
    o << "Match: within the tolerance. Near: within three times the tolerance. A list of values counts by its largest difference; parts 45 dB below the loudest are left out.\n\n| Area | Match | Near | Differs | Not measured |\n|---|---:|---:|---:|---:|\n";
    std::vector<std::string> groups; for (auto& x : results) if (std::find(groups.begin(), groups.end(), x.test->group) == groups.end()) groups.push_back(x.test->group);
    for (auto& g : groups) { int n[4]{}; for (auto& x : results) if (x.test->group == g) ++n[std::min(3, int(x.verdict))]; o << "| " << g << " | " << n[0] << " | " << n[1] << " | " << n[2] << " | " << n[3] << " |\n"; } o << "| **All** | " << count(0) << " | " << count(1) << " | " << count(2) << " | " << count(3) + count(4) << " |\n";
    for (auto& g : groups) { o << "\n## " << g << "\n\n| Test | Measured | Reference | Here | Difference | Tolerance | Result |\n|---|---|---:|---:|---:|---:|---|\n"; for (auto& x : results) if (x.test->group == g) { std::snprintf(b, sizeof b, "%+.2f", x.difference); o << "| " << x.test->id << " | " << x.probe->name << " | " << number(x.reference) << " | " << number(x.ours) << " | " << (x.verdict < 3 ? std::string(b) + " " + unitOf(x.probe->kind) : "-") << " | " << x.probe->tolerance << " | " << kVerdicts[x.verdict] << " |\n"; } }
    return o.str();
}
std::string AbReport::csv() const { std::ostringstream o; o << "group,test,measured,index,reference,ours,unit,difference,tolerance,result\n"; for (auto& x : results) for (size_t i = 0; i < std::max<size_t>(1, std::max(x.reference.size(), x.ours.size())); ++i) o << x.test->group << "," << x.test->id << ",\"" << x.probe->name << "\"," << i << "," << (i < x.reference.size() ? std::to_string(x.reference[i]) : "") << "," << (i < x.ours.size() ? std::to_string(x.ours[i]) : "") << "," << unitOf(x.probe->kind) << "," << x.difference << "," << x.probe->tolerance << "," << kVerdicts[x.verdict] << "\n"; return o.str(); }
}
