#include "Substitutes.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
namespace ws {
namespace {
constexpr double kTau = 6.283185307179586;

struct Rng { uint32_t s; explicit Rng(uint32_t seed) : s(seed * 2654435761u + 12345u) { next(); } uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; } double uni() { return next() / 4294967296.0; } double bi() { return 2 * uni() - 1; } };

// One partial: its frequency in units of the fundamental, the level it settles at and holds in the loop, and a part that dies away.
struct Partial { double ratio, hold, strike = 0, decay = 0.1; };
struct Recipe {
    std::vector<Partial> partials;
    double attack = 0;                               // seconds before the loop starts; 0: a single cycle
    double rise = 0.002;                             // fade-in
    int cycles = 1;                                  // cycles in the loop: partials are rounded to 1/cycles
    double breath = 0, breathDecay = 0.05;           // noise at the start
    bool oneShot = false; double seconds = 0.5;      // no loop
    bool noise = false; double tone = 0, toneDecay = 0.05, drop = 0, noiseLevel = 1, noiseDecay = 0.1, low = 0, high = 1; bool loop = false;   // drums and noises: a falling tone and filtered noise
};

// ---- rendering
Sample tonal(const Recipe& r, int period, double up, uint32_t seed) {
    const int loop = period * r.cycles, lead = r.attack > 0 ? std::max(1, int(r.attack * kEngineRate / loop)) * loop : 0;
    const int n = r.oneShot ? int(r.seconds * kEngineRate) : lead + loop; std::vector<double> d(size_t(n), 0.0);
    const double limit = kEngineRate * 0.48 / up; Rng rng(seed);
    for (const auto& p : r.partials) {
        const double q = r.oneShot ? p.ratio : std::round(p.ratio * r.cycles) / r.cycles; if (q <= 0 || q * kEngineRate / period > limit) continue;
        const double w = kTau * q / period, c = 2 * std::cos(w); double s1 = -std::sin(w), s2 = -std::sin(2 * w);      // sine by recurrence
        const double fall = std::exp(-1 / (std::max(0.001, p.decay) * kEngineRate)); double e = p.strike;
        for (int i = 0; i < n; ++i) {
            const double s = c * s1 - s2; s2 = s1; s1 = s; double a = p.hold;
            if (i < lead || r.oneShot) { const double left = r.oneShot ? double(n - i) / n : double(lead - i) / lead; a += e * std::min(1.0, left * 4); e *= fall; }   // gone when the loop starts
            d[size_t(i)] += a * s;
        }
    }
    if (r.breath > 0) { double e = r.breath, y = 0; const double fall = std::exp(-1 / (r.breathDecay * kEngineRate)); const int m = r.oneShot ? n : lead; for (int i = 0; i < m; ++i) { y += 0.5 * (rng.bi() - y); d[size_t(i)] += y * e * std::min(1.0, 4.0 * (m - i) / m); e *= fall; } }
    const int fade = (lead || r.oneShot) ? int(r.rise * kEngineRate) : 0; for (int i = 0; i < fade && i < n; ++i) d[size_t(i)] *= double(i) / fade;
    // the same loudness for all, in the range of the expansion waves: 0.3 RMS in a loop
    double sum = 0, peak = 1e-9; for (int i = lead; i < n; ++i) sum += d[size_t(i)] * d[size_t(i)]; for (double x : d) peak = std::max(peak, std::abs(x));
    const double g = std::min(0.98 / peak, r.oneShot ? 1e9 : 0.3 / std::sqrt(std::max(1e-12, sum / std::max(1, n - lead))));
    Sample s; s.d.resize(size_t(n)); for (int i = 0; i < n; ++i) s.d[size_t(i)] = float(d[size_t(i)] * g);
    s.root = 69 + 12 * std::log2(kEngineRate / period / 440); s.finish(lead, n, !r.oneShot); return s;
}
Sample drum(const Recipe& r, uint32_t seed) {
    const int n = int(r.seconds * kEngineRate); std::vector<double> d(size_t(n), 0.0); Rng rng(seed); double lo = 0, hi = 0, ph = 0;
    for (int i = 0; i < n; ++i) {
        const double t = i / kEngineRate, x = rng.bi(); lo += r.high * (x - lo); hi += r.low * (lo - hi);                       // one low pass, one high pass
        double y = (lo - hi) * r.noiseLevel * (r.loop ? 1 : std::exp(-t / r.noiseDecay)); if (r.tone > 0) { ph += r.tone * (1 + r.drop * std::exp(-t / 0.02)) / kEngineRate; y += std::sin(kTau * ph) * std::exp(-t / r.toneDecay); }
        d[size_t(i)] = y;
    }
    for (const auto& p : r.partials) for (int i = 0; i < n; ++i) { const double t = i / kEngineRate; d[size_t(i)] += (p.hold + p.strike) * std::sin(kTau * p.ratio * t) * (r.loop ? 1 : std::exp(-t / p.decay)); }   // here the ratio is in Hz
    if (r.loop) { const int f = std::min(1024, n / 4); for (int i = 0; i < f; ++i) { const double a = double(i) / f; d[size_t(n - f + i)] = d[size_t(n - f + i)] * std::sqrt(1 - a) + d[size_t(i)] * std::sqrt(a); } d.erase(d.begin(), d.begin() + f); }
    else for (int i = 0; i < n / 8; ++i) d[size_t(n - 1 - i)] *= double(i) / (n / 8.0);
    double sum = 0, peak = 1e-9; for (double x : d) { sum += x * x; peak = std::max(peak, std::abs(x)); } const double g = std::min(0.98 / peak, r.loop ? 0.3 / std::sqrt(sum / double(d.size())) : 1e9);
    Sample s; for (double x : d) s.d.push_back(float(x * g)); s.root = 60; s.finish(0, int(s.d.size()), r.loop); return s;
}

// ---- recipes
using Ps = std::vector<Partial>;
Ps harmonics(int n, const std::function<double(int)>& a) { Ps p; for (int h = 1; h <= n; ++h) if (const double x = a(h); std::abs(x) > 1e-4) p.push_back({ double(h), x }); return p; }
Ps struck(int n, double bright, double hold, double longest) { Ps p; for (int h = 1; h <= n; ++h) { const double a = std::pow(h, -bright); p.push_back({ double(h), a * hold / h, a, longest / std::sqrt(h) }); } return p; }   // the upper partials die first
Ps pulse(double width) { return harmonics(64, [width](int h) { return std::sin(kTau / 2 * h * width) / h; }); }
double bump(double hz, double at, double width) { const double x = (hz - at) / width; return std::exp(-x * x); }
Ps voice(double f1, double f2, double f3, double tilt = 1) { return harmonics(48, [=](int h) { const double f = 220.0 * h; return std::pow(h, -tilt) * (0.15 + bump(f, f1, 180) + 0.7 * bump(f, f2, 220) + 0.4 * bump(f, f3, 300)); }); }
Recipe metal(std::initializer_list<double> ratios, double longest, double hold, double attack = 0.22) { Recipe r; r.cycles = 16; r.attack = attack; int i = 0; for (double q : ratios) { const double a = 1 / (1 + 0.5 * i); r.partials.push_back({ q, a * hold / (1 + i), a, longest / (1 + 0.6 * i) }); ++i; } return r; }
Recipe hit(double tone, double toneDecay, double drop, double noise, double noiseDecay, double low, double high, double seconds) { Recipe r; r.noise = r.oneShot = true; r.tone = tone; r.toneDecay = toneDecay; r.drop = drop; r.noiseLevel = noise; r.noiseDecay = noiseDecay; r.low = low; r.high = high; r.seconds = seconds; return r; }
Recipe hiss(double low, double high, double seconds = 0.6) { Recipe r; r.noise = r.loop = true; r.low = low; r.high = high; r.seconds = seconds; return r; }
Recipe shortOne(Recipe r, double seconds) { r.oneShot = true; r.seconds = seconds; for (auto& p : r.partials) p.hold = 0; return r; }

Recipe recipe(int number, const std::string& name) {
    auto has = [&](const char* s) { return name.find(s) != std::string::npos; }; Rng q{ uint32_t(number) }; Recipe r; r.attack = 0.22; const double v = q.uni(); const int tail = [&] { const auto i = name.find_last_not_of("0123456789"); return i + 1 < name.size() ? std::atoi(name.c_str() + i + 1) : 0; }();
    auto cycle = [&](Ps p) { r.partials = std::move(p); r.attack = 0; return r; };
    // plain shapes, as their names say
    if (name == "Sine") return cycle({ { 1, 1 } }); if (name == "Triangle") return cycle(harmonics(31, [](int h) { return h & 1 ? ((h / 2) & 1 ? -1.0 : 1.0) / h / h : 0; }));
    if (name == "Square") return cycle(pulse(0.5)); if (has("Pulse")) return cycle(pulse(std::max(1, tail) / 64.0)); if (name == "saw" || has("SAW")) return cycle(harmonics(64, [&](int h) { return std::pow(h, name == "saw" ? -1 : -0.9 - 0.3 * v); }));
    if (has("PUL")) return cycle(pulse(0.5 - 0.06 * tail)); if (has("RES") || has("res")) { const double at = has("resx") ? tail : 3 + 14 * v; return cycle(harmonics(48, [at](int h) { return 1.0 / h + 0.7 * bump(h, at, 1.2); })); }
    if (has("13 - ")) return cycle(harmonics(48, [&](int h) { return (h % 2 ? 1.0 : 0.4) / h + 0.5 * bump(h, 0.5 + tail * 0.5, 1.5); })); if (has("Formant")) return cycle(voice(300 + 90 * tail, 900 + 260 * tail, 2600)); if (has("Glottal")) return cycle(harmonics(40, [](int h) { return std::pow(h, -1.6); }));
    if (has("Inharm")) { r = metal({ 1, 1.5 + v, 2.25 + v, 3.1 + 2 * v, 4.6 + v, 6.2 + v }, 0.2, 0.8); return r; }
    if (has("VS ") || has("Spectrm") || has("Digital") || has("TRES") || has("Min1") || has("Pres")) { const double tilt = 0.6 + 1.1 * v, comb = 1 + q.uni() * 5, at = 2 + q.uni() * 14; std::vector<double> a; for (int h = 1; h <= 48; ++h) a.push_back(std::pow(h, -tilt) * (0.25 + std::abs(std::cos(comb * h)) + 1.2 * bump(h, at, 2)) * (q.uni() < 0.5 ? -1 : 1)); return cycle(harmonics(48, [&](int h) { return a[size_t(h - 1)]; })); }
    // noises and drums
    if (name == "WhiteNoi" || name == "Noise 2") return hiss(0.01, 1); if (has("Crickets")) { r = hiss(0.5, 0.9, 0.4); r.noiseLevel = 0.2; r.partials = { { 4200, 0.5 }, { 4700, 0.4 } }; return r; } if (has("HH Loop") || has("Ticker")) { r = hit(0, 0.1, 0, 1, 0.02, 0.6, 1, 0.25); return r; }
    if (has("HiHat") || has("Cabasa") || has("Tambourine") || has("\"sss") || has("\"ch\"") || has("\"Tchh") || has("\"Chhi")) return hit(0, 0.1, 0, 1, has("Open") ? 0.25 : 0.04 + 0.05 * v, 0.55, 1, has("Open") ? 0.7 : 0.25);
    if (has("Kick") || name == "BD head" || has("\"Thuum")) return hit(52 + 12 * v, 0.14, 2.2, 0.3, 0.008, 0.05, 0.6, has("Ambi") ? 0.7 : 0.4); if (has("Snar") || has("ShellDrum")) return hit(185, 0.06, 0.4, 0.9, 0.09, 0.2, 0.9, 0.35); if (has("Tom")) return hit(110, 0.2, 0.6, 0.15, 0.02, 0.1, 0.5, 0.6); if (has("Conga")) return hit(210, 0.1, 0.25, 0.2, 0.012, 0.15, 0.6, 0.35);
    if (has("Claves") || has("Woodblock") || has("Sidestick") || has("Agogo") || has("TinCup") || has("Tick")) { r = hit(0, 0.1, 0, 0.3, 0.004, 0.3, 1, 0.25); r.partials = { { 1400 + 1400 * v, 0, 1, 0.03 }, { 3100 + 1400 * v, 0, 0.5, 0.015 } }; return r; }
    if ((has("\"") && !has("Vox") && !has("Haaa") && !has("hhh")) || has("noise") || has("Hit") || has("Whack") || has("Thonk") || has("Hammer") || has("Bowing") || has("PercWave") || has("NoiseVibe")) { r = hit(180 + 500 * v, 0.05, 0.2, 0.6, 0.03 + 0.03 * v, 0.1, 0.4 + 0.5 * v, 0.3); return r; }
    // sounds with a pitch
    if (has("EP") || has("PIAN") || has("Piano")) { const bool tine = has("Tine") || has("Digi") || has("E_"); r.partials = struck(has("Grand") ? 24 : 10, has("Soft") ? 2.2 : 1.5, 0.7, 0.25); if (tine) r.partials.push_back({ 14, 0.01, 0.35, 0.05 }); r.breath = 0.15; r.breathDecay = 0.01; return r; }
    if (has("Organ") || has("Harmonium") || has("Hrmnium")) { const bool pipe = has("Pipe"); r.attack = 0; for (int h : { 1, 2, 3, 4, 6, 8, 10, 12, 16 }) r.partials.push_back({ double(h), (pipe ? 1.0 : q.uni() + 0.2) / std::sqrt(h) }); return r; }
    if (has("Bass") || has("BASS") || has("Fretles")) { const bool synth = has("Syn") || has("Dyno") || has("Deep") || has("Mini"); r.partials = struck(synth ? 32 : 18, synth ? 1.1 : 1.5, 0.7, has("Slap") ? 0.12 : 0.2); r.breath = has("Slap") ? 0.6 : 0.1; r.breathDecay = 0.008; return has("TR") ? shortOne(r, 0.25) : r; }
    if (has("CLAV") || has("Pluck") || has("Guitar") || has("Gtr") || has("Koto") || has("Harp") || has("Shams") || has("Shamisen") || has("Dulci") || has("Stick") || has("EGuit")) { r.partials = struck(28, 0.9 + 0.5 * v, has("Mute") ? 0.05 : 0.5, has("Mute") ? 0.04 : 0.15 + 0.1 * v); if (has("Dist")) for (auto& p : r.partials) p.hold = 0.8 / p.ratio; r.breath = 0.2; r.breathDecay = 0.006; return has("TR") ? shortOne(r, 0.25) : r; }
    if (has("Mar") || has("Mrmba") || has("Kalim") || has("New Pole") || has("Gendar")) { r = metal({ 1, 3.94, 9.2 }, 0.16, 0.35); return has("TR") ? shortOne(r, 0.3) : r; }
    if (has("Vib") || has("Bell") || has("BrBel") || has("Heaven") || has("Crystal") || has("Glass H") || has("Tubular") || has("Jar") || has("Metal") || has("Gamelan") || has("Sonar") || has("ell")) { r = metal({ 1, has("Vib") ? 4.0 : 2.0, 2.76, 4.07, 5.4, 6.8, 8.21 }, 0.35, has("Vib") ? 0.6 : 0.8); if (has("Vib")) r.partials.erase(r.partials.begin() + 2, r.partials.begin() + 4); return has("TR") ? shortOne(r, 0.35) : r; }
    if (has("Flu") || has("PanFl") || has("Bottle") || has("Overblown") || has("Hose")) { r.partials = harmonics(8, [&](int h) { return std::pow(h, -2.0 - v) * (has("Over") && h == 2 ? 4 : 1); }); r.rise = 0.03; r.breath = 0.35; r.breathDecay = 0.1; return r; }
    if (has("Clarinet") || has("Oboe") || has("Sax")) { r.partials = harmonics(24, [&](int h) { return (has("Clar") && !(h & 1) ? 0.15 : 1.0) * std::pow(h, -0.9) * (0.3 + bump(h, 4, 3)); }); r.rise = 0.025; r.breath = 0.15; r.breathDecay = 0.05; return r; }
    if (has("Brass") || has("Trp") || has("Tuba") || has("Horn")) { r.partials = harmonics(24, [&](int h) { return std::pow(h, has("French") ? -1.5 : -0.9); }); for (auto& p : r.partials) { p.strike = -p.hold * 0.9; p.decay = 0.015 * std::sqrt(p.ratio); } r.rise = 0.02; return r; }   // the upper partials come later
    if (has("Voice") || has("Voi") || has("Vox") || has("Airvox") || has("Choir") || has("MV") || has("FV") || has("Haaa") || has("hhh")) { const bool ooh = has("OO") || has("Glass"); r.cycles = 16; Ps p = ooh ? voice(320, 800, 2400, 1.2) : voice(700, 1150, 2700, 0.9); for (auto& x : p) for (double d : { -1.0, 0.0, 1.0 }) r.partials.push_back({ x.ratio + d / 16 * (x.ratio > 3 ? 1 : 0), x.hold * (d == 0 ? 0.6 : 0.25) }); r.attack = 0; return r; }
    if (has("Str") || has("String") || has("Pad") || has("Pd") || has("Cello") || has("orch") || has("PWM") || has("Super") || has("Birdland") || has("AirSynth")) { r.cycles = 16; for (int h = 1; h <= 32; ++h) for (int d : { -1, 0, 1 }) { if (h < 4 && d) continue; r.partials.push_back({ h + d / 16.0, std::pow(h, has("Pad") || has("Air") ? -1.5 : -1.0) * (d ? 0.4 : 0.7) * (q.uni() < 0.5 ? -1 : 1) }); } r.attack = 0; return r; }
    { const double tilt = 0.8 + 0.7 * v, at = 4 + 10 * q.uni(); return cycle(harmonics(40, [&](int h) { return std::pow(h, -tilt) + 0.3 * bump(h, at, 2); })); }          // whatever the name does not settle
}
}
std::shared_ptr<const WaveSet> substituteWaves() {
    static std::mutex m; static std::shared_ptr<const WaveSet> made; const std::lock_guard g(m); if (made) return made;
    auto s = std::make_shared<WaveSet>(); s->label = "SUBSTITUTE"; s->waves.resize(size_t(kInput2Wave + 1));
    for (int w = kFirstWave; w < kInput1Wave; ++w) {
        const std::string name = waveName(w); auto& z = s->waves[size_t(w)].zones; const uint32_t seed = uint32_t(w); auto add = [&](Sample x, int hi, bool fixed = false) { s->samples.push_back(std::move(x)); z.push_back({ hi, int(s->samples.size()) - 1, fixed }); };
        if (name == "Drum Kit") { int key = 35; for (const char* d : { "Kick", "Kick", "Sidestick", "Snare", "Claves", "Snare", "Tom", "HiHat Clos", "Tom", "HiHat Clos", "Tom", "HiHat Open", "Conga", "Tambourine", "Conga", "Cabasa" }) { add(drum(recipe(w + key, d), seed + uint32_t(key)), key, true); ++key; } z.back().hiKey = 127; continue; }
        const Recipe r = recipe(w, name); if (r.noise) { add(drum(r, seed), 127); continue; }
        // a single cycle costs little: one for each octave. A wave with an attack gets three.
        const bool cheap = r.attack == 0; const int step = cheap ? 12 : 20; for (int root = cheap ? 30 : 42; root < 104; root += step) { const int hi = root + step / 2; add(tonal(r, std::max(8, int(std::lround(kEngineRate / (440 * std::exp2((root - 69) / 12.0))))), std::exp2(step / 24.0), seed), root + step >= 104 ? 127 : hi); }
    }
    made = s; return made;
}

// ---- demonstration performances
void makeDemoBank(Bank& k, int bank) {
    struct Wave { int number, semi = 0, level = 99, fine = 0; }; struct Seq { int wave, semi, duration, fade; };
    int patches = 0, perfs = 0, seqs = 0;
    auto set = [&](int w, int f, int v) { setRaw(waveBlock(k.patch[patches - 1], w), kWaveFields[size_t(f)], v); }; auto every = [&](int f, int v) { for (int w = 0; w < 4; ++w) set(w, f, v); }; auto global = [&](int f, int v) { setRaw(k.patch[patches - 1], kPatchFields[size_t(f)], v); };
    auto patch = [&](const char* name, std::vector<Wave> w, int attack, int decay, int sustain, int release, int cutoff) {
        auto* p = k.patch[patches++]; initPatch(p); setName(p, name); setRaw(p, kPatchFields[pf::NumWaves], w.size() > 2 ? 2 : w.size() > 1 ? 1 : 0); if (w.size() == 2) w = { w[0], w[0], w[1], w[1] };      // two waves are A and C
        for (int i = 0; i < 4; ++i) { const auto& x = w[std::min(size_t(i), w.size() - 1)]; setPatchWaveNumber(p, i, x.number); if (x.number < kFirstWave) setPatchWaveBank(p, i, bank); set(i, wf::Coarse, x.semi); set(i, wf::Fine, x.fine); set(i, wf::Level, x.level); set(i, wf::AegLevel0, attack ? 0 : 99); set(i, wf::AegRate1, attack); set(i, wf::AegRate2, decay); set(i, wf::AegLevel2, sustain); set(i, wf::AegLevel3, sustain); set(i, wf::AegRate4, release); set(i, wf::Cutoff, cutoff); set(i, wf::KeyFilter, 30); }
    };
    auto sequence = [&](const char* name, std::initializer_list<Seq> steps) { Sequence s; s.name = name; for (const auto& x : steps) { SeqStep t; t.wave = x.wave; t.coarse = x.semi; t.duration = x.duration; t.xfade = x.fade; s.steps.push_back(t); } s.loopStart = 0; s.loopEnd = int(steps.size()) - 1; s.loopCount = 127; seqThresholds(s); writeSequence(k.ws, seqs, s); return seqs++; };
    struct Layer { int patch, lo = 0, hi = 127, level = 99, bus = 50, detune = 0, transpose = 0; };
    auto perf = [&](const char* name, std::vector<Layer> layers, int fx1, int fx2, bool solo = false) { auto* f = k.perf[perfs++]; initPerformance(f); setName(f, name); int i = 0; for (const auto& l : layers) { auto* b = partBlock(f, i++); setPartPatch(b, bank, l.patch); setPartModes(b, 3, solo ? 1 : 0, 2); setRaw(b, kPartFields[ppf::LoKey], l.lo); setRaw(b, kPartFields[ppf::HiKey], l.hi); setRaw(b, kPartFields[ppf::Level], l.level); setRaw(b, kPartFields[ppf::Output], l.bus); setRaw(b, kPartFields[ppf::Detune], l.detune); setRaw(b, kPartFields[ppf::Trans], l.transpose); } FxConfig c; c.series = true; c.mix3 = c.mix4 = 0; setFxType(c.fx[0], fx1); setFxType(c.fx[1], fx2); encodeFx(c, f + kFxOffset); };
    auto find = [](const char* name) { for (int w = kFirstWave; w < kInput1Wave; ++w) if (waveName(w) == name) return w; return kFirstWave; };
    auto vibrato = [&](int rate, int amount) { every(wf::Lfo1Rate, rate); every(wf::Lfo1Amt, 0); every(wf::S1Pitch, 4); every(wf::S1PitchAmt, 20); every(wf::Lfo1DepthSrc, 9); every(wf::Lfo1DepthAmt, amount); };     // from the modulation wheel
    auto sweep = [&](std::array<int, 5> x, std::array<int, 5> y, int time, int loop) { for (int i = 0; i < 5; ++i) { global(pf::MixX0 + i, x[size_t(i)]); global(pf::MixY0 + i, y[size_t(i)]); } for (int i = 0; i < 4; ++i) global(pf::MixRate1 + i, time); global(pf::MixLoop, loop); global(pf::MixRepeats, 127); };

    patch("Demo Vector Pad", { { find("PWM String"), 0, 90 }, { find("Choir"), 0, 90 }, { find("SynthPad"), 0, 90, 4 }, { find("Glass Vox"), 12, 80 } }, 62, 70, 90, 62, 80); vibrato(66, 40); sweep({ 0, 127, 254, 127, 0 }, { 127, 0, 127, 254, 127 }, 84, 1); perf("Demo Vector Pad", { { patches - 1 } }, 22, 2);
    { const int s = sequence("DemoRhy", { { find("Kick"), 0, 12, 0 }, { find("HiHat Clos"), 0, 12, 0 }, { find("Snare"), 0, 12, 0 }, { find("HiHat Clos"), 0, 6, 0 }, { find("Conga"), 5, 6, 0 }, { find("Kick"), 0, 12, 0 }, { find("HiHat Open"), 0, 12, 0 }, { find("Snare"), 0, 12, 0 }, { find("Conga"), 0, 12, 0 } }); patch("Demo Rhythm", { { s } }, 0, 0, 99, 30, 99); patch("Demo Seq Bass", { { find("SynBass3") } }, 0, 60, 60, 30, 60); perf("Demo WaveRhythm", { { patches - 2, 0, 59, 90 }, { patches - 1, 60, 127, 90, 50, 0, -24 } }, 0, 4); }
    { const int s = sequence("DemoFade", { { find("VS 40"), 0, 48, 40 }, { find("VS 71"), 0, 48, 40 }, { find("Formant3"), 0, 48, 40 }, { find("VS 110"), 0, 48, 40 }, { find("resx009"), 0, 48, 40 }, { find("VS 95"), 0, 48, 40 } }); patch("Demo Evolving", { { s, 0, 90 }, { find("AnaStrings"), 0, 75, 5 } }, 55, 60, 95, 62, 85); perf("Demo Evolving", { { patches - 1 } }, 21, 3); }
    patch("Demo Electric", { { find("Hard EP"), 0, 95 }, { find("EP Tine"), 0, 80, 3 } }, 0, 78, 0, 40, 95); every(wf::VelAegA, 70); perf("Demo ElectroPno", { { patches - 1 } }, 21, 4);
    patch("Demo Organ", { { find("Organ 1") }, { find("Organ 2") }, { find("Organ 3") }, { find("PipeOrg1") } }, 0, 0, 99, 12, 99); every(wf::VelAegA, 0); perf("Demo Organ", { { patches - 1, 0, 127, 85 } }, 33, 4);
    patch("Demo Strings", { { find("AnaStrings"), 0, 95, -4 }, { find("SynString"), 0, 95, 4 } }, 50, 0, 99, 52, 78); vibrato(68, 50); perf("Demo Strings", { { patches - 1, 0, 127, 90, 40, -5 }, { patches - 1, 0, 127, 90, 60, 5 } }, 22, 2);
    patch("Demo Bells", { { find("BrightBell"), 0, 90 }, { find("Crystal"), 12, 70 } }, 0, 84, 0, 66, 99); perf("Demo Bells", { { patches - 1 } }, 16, 7);
    patch("Demo Brass", { { find("Horn Sectn"), 0, 95, -5 }, { find("saw"), 0, 80, 5 } }, 22, 50, 80, 34, 66); every(wf::S1Filter, 6); every(wf::S1FilterAmt, 50); every(wf::EgLevel0, 0); every(wf::EgRate1, 28); every(wf::EgRate2, 50); every(wf::EgLevel2, 60); every(wf::EgLevel3, 60); perf("Demo Brass", { { patches - 1 } }, 0, 4);
    patch("Demo Solo Lead", { { find("Square Res"), 0, 90 }, { find("saw"), 0, 80, 7 } }, 5, 50, 85, 30, 82); vibrato(74, 80); perf("Demo Solo Lead", { { patches - 1 } }, 0, 4, true);
    patch("Demo Bass", { { find("DeepBass"), -12, 99 }, { find("Pulse16"), -12, 80, 4 } }, 0, 66, 40, 24, 58); every(wf::S1Filter, 6); every(wf::S1FilterAmt, 60); every(wf::EgLevel0, 99); every(wf::EgRate2, 46); every(wf::EgLevel2, 15); every(wf::EgLevel3, 15); perf("Demo Bass", { { patches - 1 } }, 0, 4);
    patch("Demo Voices", { { find("\"AH\" Vox"), 0, 95 }, { find("\"OO\" Vox"), 0, 90 } }, 46, 0, 99, 54, 88); vibrato(67, 40); sweep({ 0, 254, 0, 254, 127 }, { 127, 127, 127, 127, 127 }, 78, 1); perf("Demo Voices", { { patches - 1 } }, 22, 3);
    patch("Demo Mallets", { { find("Marimba"), 0, 99 }, { find("SofKalimba"), 12, 60 } }, 0, 70, 0, 36, 99); perf("Demo Mallets", { { patches - 1 } }, 0, 5);
    patch("Demo Pluck", { { find("Koto"), 0, 95 }, { find("Pluck 2"), 0, 80, 4 } }, 0, 80, 0, 44, 90); perf("Demo Pluck", { { patches - 1 } }, 17, 4);
    patch("Demo Flute", { { find("PanFlute"), 0, 95 } }, 24, 0, 99, 34, 92); vibrato(72, 60); perf("Demo Flute", { { patches - 1 } }, 0, 2);
    patch("Demo Drums", { { find("Drum Kit") } }, 0, 0, 99, 50, 99); perf("Demo Drums", { { patches - 1 } }, 0, 4);
    patch("Demo PWM", { { find("Pulse06"), 0, 90 }, { find("Pulse14"), 0, 90, 3 }, { find("Pulse30"), 0, 90, -3 }, { find("Pulse22"), 0, 90, 6 } }, 30, 0, 99, 44, 84); sweep({ 0, 127, 254, 127, 0 }, { 127, 0, 127, 254, 127 }, 60, 1); perf("Demo PulseSweep", { { patches - 1 } }, 21, 4);
    for (int i = 0; i < patches; ++i) refreshDerived(k.patch[i]); k.index.rebuild(k.ws); k.demo = true;
}
}
