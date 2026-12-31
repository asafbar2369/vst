// VAST as the original OS v3.87C plays it on the emulated sound chips: programs of the tests' own go in over SysEx, notes over
// MIDI, and what comes out of the pairs A to D is measured. What a value should do is taken from the K2000's own display and
// manual (Hz, dB, cents, seconds), not from this engine.
#include <algorithm>
#include <cmath>
#include <complex>
#include <functional>
#include <random>
#include <set>

#include "check.h"
#include "hobbes_ref.h"
#include "k2_firmware.h"

namespace {

using namespace kv;
using Frame = std::array<double, 8>;
using Sound = std::vector<Frame>;
constexpr double kRate = 48000, kPi = 3.14159265358979323846;

struct Rig {
    std::unique_ptr<k2::Machine> m = running("3.87C");
    explicit operator bool() const { return m != nullptr; }
    Rig() { if (m) m->effects = false; }
    void send(std::initializer_list<int> bytes) {
        std::vector<uint8_t> v;
        for (int b : bytes) v.push_back(uint8_t(b));
        CHECK(m->midi(v.data(), int(v.size())));
    }
    Sound play(double seconds) {
        Sound v(size_t(seconds * kRate));
        for (size_t i = 0; i < v.size(); i += 4096) m->render(reinterpret_cast<double(*)[8]>(v.data() + i), int(std::min(size_t(4096), v.size() - i)));
        return v;
    }
    bool write(const Object& o) { return vast::Loader(*m).write(o); }
    void choose(int id, int channel = 0) {
        const auto b = sysex::selectProgram(channel, id);
        CHECK(m->midi(b.data(), int(b.size())));
        play(.4);
    }
    // The program as number 201, and chosen.
    void use(const prog::Ptr& p) {
        CHECK(write(*p->withHash(makeHash(201, Program_))));
        choose(201);
    }
    void on(int key = 69, int velocity = 100, int channel = 0) { send({0x90 | channel, key, velocity}); }
    void off(int key = 69, int channel = 0) { send({0x80 | channel, key, 64}); }
    Sound note(double held, double after = 0, int key = 69, int velocity = 100) {
        on(key, velocity);
        auto v = play(held);
        off(key);
        const auto w = play(after);
        v.insert(v.end(), w.begin(), w.end());
        return v;
    }
};

double loud(const Sound& v, double from, double to, int channel = 0) {
    double sum = 0;
    const auto a = size_t(from * kRate), b = std::min(size_t(to * kRate), v.size());
    for (size_t i = a; i < b; ++i) sum += v[i][size_t(channel)] * v[i][size_t(channel)];
    return std::sqrt(sum / double(b - a));
}
double db(double x) { return 20 * std::log10(std::max(x, 1e-12)); }

// Of a sound with one crossing upward in a period.
double hertz(const Sound& v, double from, double to, int channel = 0) {
    double first = -1, last = -1;
    int n = -1;
    for (size_t i = size_t(from * kRate) + 1; i < std::min(size_t(to * kRate), v.size()); ++i) {
        const double a = v[i - 1][size_t(channel)], b = v[i][size_t(channel)];
        if (!(a < 0 && b >= 0)) continue;
        last = double(i) - b / (b - a);
        if (first < 0) first = last;
        ++n;
    }
    return n > 0 ? kRate * n / (last - first) : 0;
}
double cents(double a, double b) { return 1200 * std::log2(a / b); }

// How much of a frequency there is.
double part(const Sound& v, double hz, double from, double to, int channel = 0) {
    double re = 0, im = 0, sum = 0;
    const auto a = size_t(from * kRate), b = std::min(size_t(to * kRate), v.size());
    for (size_t i = a; i < b; ++i) {
        const double w = .5 - .5 * std::cos(2 * kPi * double(i - a) / double(b - a)), p = 2 * kPi * hz * double(i) / kRate;
        re += w * v[i][size_t(channel)] * std::cos(p);
        im += w * v[i][size_t(channel)] * std::sin(p);
        sum += w;
    }
    return 2 * std::hypot(re, im) / sum;
}

// The sine sample of the own bank, 440 Hz at A 4, or an oscillator; full envelope.
prog::Ptr plain(int algorithm = 1, int keymap = vast::kOwnKeymap) {
    auto p = vast::plainEnvelope(prog::setAlgorithm(prog::newProgram(201, "Vast"), 0, algorithm));
    if (prog::usesKeymap(algorithm)) p = vast::with(p, 0, "keymap", "keymap", keymap);
    return p;
}
prog::Ptr put(const prog::Ptr& p, const prog::Field& f, const char* text, int layer = 0) {
    const auto v = f.parse(text);
    CHECK(v);
    return v ? prog::set(p, layer, f, *v) : p;
}
prog::Field input(int block, const char* page, const char* id) {
    for (const auto& f : prog::inputFields(block, page))
        if (f.id == id) return f;
    CHECK(false);
    return {};
}
const prog::Field& modulator(const char* name, const char* id) {
    for (const auto& m : prog::modulators(false))
        if (m.name == name)
            for (const auto& f : m.fields)
                if (f.id == id) return f;
    CHECK(false);
    return prog::algorithmField();
}
int codeOf(const std::string& name, const prog::Ptr& p, int block) {
    for (const auto& b : prog::blocks(*p, 0))
        if (b.block == block)
            for (int c : b.choices)
                if (prog::functionName(c) == name) return c;
    return -1;
}
prog::Ptr source(const prog::Ptr& p, const prog::Field& f, const std::string& name) {
    for (int v = 0; v < 252; ++v)
        if (prog::sourceName(v) == name) return prog::set(p, 0, f, v);
    std::printf("  no source %s\n", name.c_str());
    CHECK(false);
    return p;
}

// Noise that repeats: every multiple of 48000 / 4800 Hz, all of the same size. Sample and keymap 198.
constexpr int kComb = 198;
bool writeComb(Rig& r, size_t at) {
    std::vector<int16_t> v(4800);
    std::vector<double> x(4800);
    for (int k = 1; k < 1600; ++k) {
        const double phase = kPi * k * k / 1600;  // flat in time too
        for (int i = 0; i < 4800; ++i) x[size_t(i)] += std::sin(2 * kPi * double(k * i % 4800) / 4800 + phase);
    }
    double top = 0;
    for (double y : x) top = std::max(top, std::abs(y));
    for (size_t i = 0; i < v.size(); ++i) v[i] = int16_t(std::lround(3000 * x[i] / top));
    std::vector<int16_t> twice(v);
    twice.insert(twice.end(), v.begin(), v.end());
    audio::Info info;
    info.root = 69;
    info.loop = {4800, 9599};
    vast::Loader l(*r.m);
    return l.writeSample(*vast::wave(kComb, {twice}, 48000, info), at) && l.write(*keymap::assign(keymap::newKeymap(kComb, "Comb"), 0, 0, 127, kComb, 1));
}

}  // namespace

// ------------------------------------------------------------------- every function in every algorithm that offers it, 3 settings

namespace {

const std::map<std::string, std::array<int, 3>> kSettings{
    {"AMP", {-12, 0, 6}}, {"FRQ", {-12, 24, 60}}, {"AMT", {6, 40, 120}}, {"DRV", {-20, 0, 20}}, {"EVN", {-20, -10, 0}}, {"ODD", {0, -10, -20}},
    {"DEP", {-20, -6, 6}}, {"WRP", {-20, 0, 12}}, {"PWM", {10, 50, 85}}, {"RES", {-20, 12, 40}}, {"WID", {20, 70, 110}}, {"PCH", {-24, 0, 24}},
    {"LF", {2, 3, 4}}, {"POS", {-60, 0, 60}}, {"XFD", {-50, 0, 50}}, {"SEP", {-12, 0, 12}}};

// Two K2000s do the same from power on. In one the DSP programs that the OS builds are translated, as when playing, in the other the
// microcode is interpreted word by word: the sound must be the same to the last bit.
void algorithmCase(int number) {
    Rig a, b;
    if (!a || !b) return;
    b.m->hobbes.translates = false;
    auto base = plain(number);
    int cases = 0, silent = 0, different = 0, left = 0;
    double top = 0;
    Fnv hash;
    for (const auto& block : prog::blocks(*base, 0)) {
        for (int code : block.choices) {
            auto p = prog::setFunction(base, 0, block.block, code);
            for (int level = 0; level < 3; ++level) {
                auto q = p;
                for (const auto& x : prog::blocks(*p, 0))
                    for (const auto& page : x.pages) {
                        const auto f = prog::inputFields(page.block, page.page);
                        const auto s = kSettings.find(page.page);
                        CHECK(s != kSettings.end());
                        if (s != kSettings.end()) q = prog::set(q, 0, f[0], page.page == "AMP" && page.block == 4 ? -6 : s->second[size_t(level)]);
                    }
                Sound v[2];
                int i = 0;
                for (Rig* r : {&a, &b}) {
                    r->use(q);
                    v[i++] = r->note(.12, .02);
                }
                ++cases;
                different += v[0] != v[1];
                left += a.m->hobbes.interpreted();
                double most = 0;
                for (const Frame& f : v[0])
                    for (double y : f) {
                        most = std::max(most, std::abs(y));
                        hash.add(int64_t(y * 2147483648.));
                    }
                top = std::max(top, most);
                if (most < 1e-5) {
                    ++silent;
                    std::printf("  silent: F%d %s, setting %d\n", block.block, prog::functionName(code).c_str(), level);
                }
                if (level == 0 && prog::functionName(code) == "NONE") break;
            }
        }
    }
    std::printf("  %d programs, %d silent, loudest %.3f, hash %016llx\n", cases, silent, top, (unsigned long long)hash.h);
    CHECK(cases > 0 && different == 0);
    CHECK_EQ(left, 0);      // every one was translated
    CHECK(top < 64);        // of one voice's full scale: nothing ran away
    for (const auto& ref : refCases("algorithm", "vast_ref.txt"))
        if (int(ref.a) == number) CHECK(ref.hash == hash.h && int(ref.b) == cases);
}

}  // namespace

#define ALGORITHM(n) \
    TEST(vast_algorithm_##n) { algorithmCase(n); }
ALGORITHM(1) ALGORITHM(2) ALGORITHM(3) ALGORITHM(4) ALGORITHM(5) ALGORITHM(6) ALGORITHM(7) ALGORITHM(8) ALGORITHM(9) ALGORITHM(10) ALGORITHM(11)
ALGORITHM(12) ALGORITHM(13) ALGORITHM(14) ALGORITHM(15) ALGORITHM(16) ALGORITHM(17) ALGORITHM(18) ALGORITHM(19) ALGORITHM(20) ALGORITHM(21)
ALGORITHM(22) ALGORITHM(23) ALGORITHM(24) ALGORITHM(25) ALGORITHM(26) ALGORITHM(27) ALGORITHM(28) ALGORITHM(29) ALGORITHM(30) ALGORITHM(31)

// ------------------------------------------------------------------------------------------------------------------------- pitch

TEST(vast_pitch) {  // coarse, fine, Hz, key and velocity tracking, the wheel; each within a cent of what the page says
    Rig r;
    if (!r) return;
    double worst = 0;
    const auto heard = [&](const prog::Ptr& p, double expected, int key = 69, int velocity = 100) {
        r.use(p);
        const double hz = hertz(r.note(.5, .1, key, velocity), .1, .5), off = cents(hz, expected);
        if (std::abs(off) > 1) std::printf("  %.3f Hz, not %.3f: %.2f cents\n", hz, expected, off);
        worst = std::max(worst, std::abs(off));
    };
    const auto f = [](const char* id) { return prog::field("pitch", id); };
    const auto p = plain();
    heard(p, 440);
    for (int key : {33, 45, 57, 60, 68, 76, 80}) heard(p, 440 * std::exp2((key - 69) / 12.), key);  // a sample of 48 kHz goes up an octave and no further
    for (int s : {-24, -5, 1, 7, 11}) heard(prog::set(p, 0, f("coarse"), prog::get(*p, 0, f("coarse")) + s), 440 * std::exp2(s / 12.));
    for (int c : {-50, -7, 13, 100}) heard(prog::set(p, 0, f("fine"), c), 440 * std::exp2(c / 1200.));
    // The OS moves the pitch by half of the Hz on the page, in whole cents, and by 19 at most.
    for (const auto& [hz, key] : {std::pair<double, int>{2, 69}, {-3, 69}, {5, 69}, {4, 45}}) {
        const double at = 440 * std::exp2((key - 69) / 12.), by = std::trunc(std::max(-19., std::min(19., cents(at + hz / 2, at))));
        heard(put(p, f("fineHz"), std::to_string(hz).c_str()), at * std::exp2(by / 1200), key);
    }
    heard(put(p, f("keyTrack"), "50"), 440 * std::exp2((-1200 - 3 * 50) / 1200.), 57);  // cents a key from C 4, besides the keymap's 100
    heard(put(p, f("velTrack"), "600"), 440 * std::exp2(600 * 127 / 127 / 1200.), 69, 127);
    r.use(p);
    r.on();
    r.play(.05);
    for (const auto& [wheel, by] : {std::pair<int, int>{16383, 200}, {0, -200}, {8192, 0}}) {  // the default range
        r.send({0xE0, wheel & 127, wheel >> 7});
        const double off = cents(hertz(r.play(.4), .15, .4), 440) - by;
        std::printf("  wheel %d: %.2f cents off\n", wheel, off);
        CHECK(std::abs(off) < 2);
    }
    r.off();
    std::printf("  %.2f cents off at most\n", worst);
    CHECK(worst < 1.1);  // the OS works in whole cents
}

TEST(vast_oscillators) {  // SAW, SQUARE, SINE and the rest in tune, and with the right harmonics
    Rig r;
    if (!r) return;
    for (const char* name : {"SINE", "SAW", "SQUARE"})
        for (int key : {45, 57, 69}) {
            auto p = plain(8);
            const int code = codeOf(name, p, 1);
            CHECK(code > 0);
            p = prog::setFunction(p, 0, 1, code);
            r.use(p);
            const auto v = r.note(.7, .1, key);
            const double f = 440 * std::exp2((key - 69) / 12.), one = part(v, f, .1, .7);
            const double two = part(v, 2 * f, .1, .7) / one, three = part(v, 3 * f, .1, .7) / one, five = part(v, 5 * f, .1, .7) / one;
            std::printf("  %-6s key %d: harmonics 2, 3, 5: %.4f %.4f %.4f\n", name, key, two, three, five);
            CHECK(one > .001);
            if (!std::strcmp(name, "SINE")) CHECK(two < .001 && three < .04);  // the chip's sine is of parabolas
            if (!std::strcmp(name, "SAW")) CHECK(std::abs(two * 2 - 1) < .12 && std::abs(three * 3 - 1) < .12 && std::abs(five * 5 - 1) < .15);
            if (!std::strcmp(name, "SQUARE")) CHECK(two < .03 && std::abs(three * 3 - 1) < .12 && std::abs(five * 5 - 1) < .15);
        }
}

// ----------------------------------------------------------------------------------------------------------------------- filters

namespace {

struct Response {
    Rig& r;
    Sound flat;
    explicit Response(Rig& rig, int algorithm, int block) : r(rig) {
        r.use(prog::setFunction(plain(algorithm, kComb), 0, block, codeOf("NONE", plain(algorithm, kComb), block)));
        flat = r.note(.5, .1);
    }
    Sound now;
    void with(const prog::Ptr& p) {
        r.use(p);
        now = r.note(.5, .1);
    }
    double gain(double hz) const {
        const double line = std::round(hz / 10) * 10;
        return db(part(now, line, .1, .5) / part(flat, line, .1, .5));
    }
};

}  // namespace

namespace {

// The program with a function by itself, whichever algorithm offers it; its pages set as named.
prog::Ptr alone(const char* name, const std::map<std::string, const char*>& pages, int& algorithm, int& at) {
    algorithm = at = 0;
    for (int n = 1; n <= 25 && !algorithm; ++n)
        for (const auto& b : prog::blocks(*plain(n, kComb), 0))
            for (int code : b.choices)
                if (!algorithm && prog::functionName(code) == name) algorithm = n, at = b.block;
    if (!algorithm) return nullptr;
    auto p = plain(algorithm, kComb);
    for (const auto& b : prog::blocks(*p, 0))
        for (int code : b.choices)
            if (prog::functionName(code) == (b.block == at ? name : "NONE")) p = prog::setFunction(p, 0, b.block, code);
    for (const auto& b : prog::blocks(*p, 0))
        if (b.block == at)
            for (const auto& page : b.pages) {
                const auto f = prog::inputFields(page.block, page.page)[0];
                if (pages.count(page.page)) p = prog::set(p, 0, f, *f.parse(pages.at(page.page)));
            }
    return p;
}

using Complex = std::complex<double>;

}  // namespace

// Cutoffs, widths, slopes and gains, all at C 6. The curves are the textbook's for the poles that the pages name. Two families go
// another way in the ROM's own microcode: the highpass filters are the sound less a lowpass, and the double ones are the sound
// plus or less two allpass sections, one after the other, which at a separation of 0 leaves the middle through or takes it out.
// The second section of what takes three blocks has the two equal poles of LOPAS2 and BAND2.
TEST(vast_filters) {
    Rig r;
    if (!r || !writeComb(r, 0x8000)) return;
    const double c6 = 440 * std::exp2(15 / 12.);
    using Curve = std::function<Complex(double)>;  // of frequency / cutoff
    const Complex j(0, 1);
    const auto low = [j](double x) { return 1. / (1. + j * x); };
    const auto band = [j](double x, double q) { return j * x / q / (1. - x * x + j * x / q); };
    const double octave = std::sqrt(2) / (2 - 1);  // Q of a band of one octave
    const auto both = [=](double x) { return (1. - 2. * band(x, octave)) * (1. - 2. * band(x, .5)); };
    const Curve none = [](double) { return Complex(1); };
    struct Case { const char* name; std::map<std::string, const char*> pages; Curve curve; double top, off; };
    const std::vector<Case> cases{
        {"LOPASS", {{"FRQ", "C 6"}}, low, 5000, .5},
        {"HIPASS", {{"FRQ", "C 6"}}, [=](double x) { return 1. - low(x); }, 16000, .3},
        {"ALPASS", {{"FRQ", "C 6"}}, none, 16000, .1},
        {"GAIN", {{"AMP", "-12"}}, [](double) { return Complex(std::pow(10, -.6)); }, 16000, .1},
        {"BANDPASS FILT", {{"FRQ", "C 6"}, {"WID", "1"}}, [=](double x) { return band(x, octave); }, 5000, .6},
        {"NOTCH FILTER", {{"FRQ", "C 6"}, {"WID", "1"}}, [=](double x) { return 1. - band(x, octave); }, 16000, .3},
        {"2POLE ALLPASS", {{"FRQ", "C 6"}, {"WID", "1"}}, none, 16000, .1},
        {"PARAMETRIC EQ", {{"FRQ", "C 6"}, {"WID", "1"}, {"AMP", "0"}}, none, 16000, .1},
        {"PARA MID", {{"FRQ", "C 6"}, {"AMP", "0"}}, none, 16000, .1},
        {"LOPAS2", {{"FRQ", "C 6"}}, [=](double x) { return low(x) * low(x); }, 5000, .9},
        {"LPGATE", {{"FRQ", "C 6"}}, [=](double x) { return low(x) * low(x); }, 5000, .9},
        {"HIPAS2", {{"FRQ", "C 6"}}, [=](double x) { return 1. - low(x) * low(x); }, 16000, .3},
        {"TWIN PEAKS BANDPASS", {{"FRQ", "C 6"}, {"WID", "1"}, {"SEP", "0"}}, [=](double x) { return .5 * (1. - both(x)); }, 5000, .8},
        {"DOUBLE NOTCH W/SEP", {{"FRQ", "C 6"}, {"WID", "1"}, {"SEP", "0"}}, [=](double x) { return .5 * (1. + both(x)); }, 5000, 1.5}};
    for (const auto& c : cases) {
        int algorithm = 0, at = 0;
        const auto p = alone(c.name, c.pages, algorithm, at);
        CHECK(p);
        if (!p) continue;
        Response x(r, algorithm, at);
        x.with(p);
        double worst = 0, where = 0;
        std::string told;
        for (int third = -12; third <= 12; ++third) {
            const double hz = std::round(c6 * std::exp2(third / 3.) / 10) * 10;
            if (hz > c.top) break;
            const double should = db(std::abs(c.curve(hz / c6))), is = x.gain(hz), off = should < -25 ? std::max(0., is + 25) : std::abs(is - should);
            if (off > worst) worst = off, where = hz;
            if (third % 3 == 0) told += " " + std::to_string(is).substr(0, 5);
        }
        std::printf("  %-20s %.2f dB off at most (%.0f Hz); octaves around C 6:%s\n", c.name, worst, where, told.c_str());
        CHECK(worst < c.off);
    }
}

// The resonant ones: height of the peak, and the slope beyond it.
TEST(vast_resonance) {
    Rig r;
    if (!r || !writeComb(r, 0x8000)) return;
    const auto slope = [&](const char* name, double from, double to, double should) {
        int algorithm = 0, at = 0;
        const auto p = alone(name, {{"FRQ", "C 6"}, {"RES", "0"}, {"SEP", "0"}}, algorithm, at);
        CHECK(p);
        if (!p) return;
        Response x(r, algorithm, at);
        x.with(p);
        const double is = (x.gain(to) - x.gain(from)) / std::log2(to / from);
        std::printf("  %-20s %.1f dB an octave from %.0f to %.0f Hz\n", name, is, from, to);
        CHECK(std::abs(is - should) < 1.2);
    };
    slope("2POLE LOWPASS", 2500, 7000, -12);
    slope("4POLE LOPASS W/SEP", 2500, 7000, -24);
    double before = 0;
    for (const char* res : {"0", "6", "12", "18", "24"}) {
        int algorithm = 0, at = 0;
        const auto p = alone("2POLE LOWPASS", {{"FRQ", "C 6"}, {"RES", res}}, algorithm, at);
        Response x(r, algorithm, at);
        x.with(p);
        double top = -99, where = 0;
        for (double hz = 600; hz < 1500; hz += 10)
            if (const double g = x.gain(hz); g > top) top = g, where = hz;
        std::printf("  resonance %s dB: %.1f dB at %.0f Hz\n", res, top, where);
        if (std::atoi(res)) CHECK(std::abs(top - before - 6) < 1.5 && std::abs(cents(where, 1046.5)) < 250);
        before = top;
    }
    const auto boost = [&](const char* name, double hz, double calm) {
        int algorithm = 0, at = 0;
        for (const char* amount : {"-12", "12"}) {
            const auto p = alone(name, {{"FRQ", "C 6"}, {"WID", "1"}, {"AMP", amount}}, algorithm, at);
            Response x(r, algorithm, at);
            x.with(p);
            std::printf("  %-14s %s dB: %.1f dB at %.0f Hz, %.1f dB at %.0f Hz\n", name, amount, x.gain(hz), hz, x.gain(calm), calm);
            CHECK(std::abs(x.gain(hz) - std::atoi(amount)) < 1 && std::abs(x.gain(calm)) < 1);
        }
    };
    boost("PARAMETRIC EQ", 1050, 130);
    boost("PARA BASS", 50, 15000);
    boost("PARA TREBLE", 10000, 50);
}

// ------------------------------------------------------------------------------------------------- envelopes, LFOs, ASRs, FUNs

namespace {

std::vector<double> levels(const Sound& v, double step = .01) {
    std::vector<double> l;
    for (double t = 0; t + step <= double(v.size()) / kRate; t += step) l.push_back(loud(v, t, t + step) * std::sqrt(2));
    return l;
}
// The pitch of a sine, in cents from 440 Hz, every so often.
std::vector<double> pitches(const Sound& v, double step = .01) {
    std::vector<double> l;
    for (double t = 0; t + step <= double(v.size()) / kRate; t += step) l.push_back(cents(std::max(1., hertz(v, t, t + step)), 440));
    return l;
}
prog::Ptr moved(const char* by, const char* cents = "1200") {  // the pitch by a source
    return put(source(plain(), prog::field("pitch", "src1"), by), prog::field("pitch", "depth"), cents);
}

}  // namespace

TEST(vast_envelopes) {
    Rig r;
    if (!r) return;
    const auto& amp = prog::envelope(prog::AMPENV);
    auto p = prog::set(plain(), 0, prog::ampModeField(), 0);
    const char* const set[7][2] = {{"0.5", "100"}, {"0", "100"}, {"0", "100"}, {"0.5", "50"}, {"0.5", "0"}, {"0", "0"}, {"0", ""}};
    for (size_t i = 0; i < 7; ++i) {
        p = put(p, amp.points[i].time, set[i][0]);
        if (amp.points[i].level) p = put(p, *amp.points[i].level, set[i][1]);
    }
    r.use(p);
    auto l = levels(r.note(1.5, .8));
    const double full = *std::max_element(l.begin(), l.end());
    for (size_t i = 0; i < l.size(); i += 10) std::printf(" %.3f", l[i] / full);
    std::printf("\n");
    const auto at = [&](double t) { return l[size_t(t * 100)] / full; };
    for (double t = .05; t < .5; t += .05) CHECK(std::abs(at(t) - t / .5) < .03);  // the attack is a straight line
    CHECK(std::abs(db(at(.75)) + 9) < 1);                                          // the decay one in dB, 50% is 18 dB down
    for (double t = 1.1; t < 1.5; t += .1) CHECK(std::abs(db(at(t)) + 18) < .2);
    CHECK(at(1.6) < .05 && at(2.1) < .001);
    const auto& env = prog::envelope(prog::ENV2);
    p = moved("ENV2");
    const char* const second[7][2] = {{"0.5", "100"}, {"0", "100"}, {"0", "100"}, {"0.5", "-50"}, {"0.5", "0"}, {"0", "0"}, {"0", "0"}};
    for (size_t i = 0; i < 7; ++i) {
        p = put(p, env.points[i].time, second[i][0]);
        if (env.points[i].level) p = put(p, *env.points[i].level, second[i][1]);
    }
    r.use(p);
    l = pitches(r.note(1.5, .8), .02);
    for (size_t i = 0; i < l.size(); i += 5) std::printf(" %.0f", l[i]);
    std::printf("\n");
    double worst = 0;
    for (size_t i = 0; i < 75; ++i) {
        const double t = std::max(0., (double(i) + .5) * .02 - .045), should = t < .5 ? 2400 * t : t < 1 ? 1200 - 3600 * (t - .5) : -600;
        worst = std::max(worst, std::abs(l[i] - should));
    }
    std::printf("  ENV2 %.0f cents off its lines at most\n", worst);
    CHECK(worst < 100);  // of 1800; the control steps are 20 ms, and two go by first
}

TEST(vast_lfos) {  // all 26 shapes: the rate on the page, and the range, both ways or upward
    Rig r;
    if (!r) return;
    int shapes = 0;
    for (int shape = 1; shape < 40; ++shape) {
        const auto name = modulator("LFO1", "shape").text(shape);
        if (name.compare(0, 5, "value") == 0) continue;
        ++shapes;
        auto p = moved("LFO1");
        p = prog::set(p, 0, modulator("LFO1", "shape"), shape);
        p = put(p, modulator("LFO1", "minRate"), "2");
        r.use(p);
        const auto l = pitches(r.note(1.02, .1), .02);
        const bool up = name[0] == '+';
        const std::string plain = name.substr(up);
        const double most = *std::max_element(l.begin(), l.end()), least = *std::min_element(l.begin(), l.end());
        // Where in the 0.5 s of a turn does it go up through the middle, both times?
        double worst = 0;
        std::vector<double> apart;
        for (size_t i = 0; i < 25; ++i) apart.push_back(std::abs(l[i] - l[i + 25]));
        std::sort(apart.begin(), apart.end());
        const auto curve = [&](double turn) -> double {
            const double x = turn - std::floor(turn);
            if (plain == "Sine") return std::sin(2 * kPi * x);
            if (plain == "Square") return x < .5 ? 1 : -1;
            if (plain == "Triangle") return x < .25 ? 4 * x : x < .75 ? 2 - 4 * x : 4 * x - 4;
            if (plain == "Rise Saw") return x < .5 ? 2 * x : 2 * x - 2;
            if (plain == "Fall Saw") return x < .5 ? -2 * x : 2 - 2 * x;
            return 9;
        };
        if (curve(0) < 2) {
            std::vector<double> off;
            for (size_t i = 0; i < 50; ++i) {
                const double y = curve((double(i) * .02) / .5);
                off.push_back(std::abs(l[i] - 1200 * (up ? (y + 1) / 2 : y)));
            }
            std::sort(off.begin(), off.end());
            worst = off[44];  // but for the edges
        }
        std::printf("  %-10s %.0f to %.0f cents, median %.0f from turn to turn, %.0f off the curve\n", name.c_str(), least, most, apart[12], worst);
        CHECK(most < 1230 && most > 1050 && std::abs(least + (up ? 0 : 1200)) < 170);  // a control step rounds the corners
        CHECK(apart[12] < 120);  // half a control step later or earlier
        CHECK(worst < 260);
    }
    CHECK_EQ(shapes, 26);
}

TEST(vast_funs) {  // with a = 0.3 and b = 0.4 for good: what the name says, or for a function of its own past, where that ends
    Rig r;
    if (!r) return;
    const std::map<std::string, double> should{
        {"a+b", .7}, {"a-b", -.1}, {"(a+b)/2", .35}, {"a/2+b", .55}, {"a/4+b/2", .275}, {"(a+2b)/3", 1.1 / 3}, {"a*b", .12}, {"-a*b", -.12},
        {"a*10^b", .3 * std::pow(100, .4 - 1)}, {"|a+b|", .7}, {"|a-b|", .1}, {"min(a,b)", .3}, {"max(a,b)", .4}, {"lowpass(f=a,b)", .4}, {"hipass(f=a,b)", 0},
        {"b/(1-a)", .4 / .7}, {"a(b-y)", .12 / 1.3}, {"(a+b)^2", .49}, {"sin(a+b)", .84}, {"cos(a+b)", -.64}, {"tri(a+b)", .6}, {"a AND b", 0}, {"a OR b", 0},
        {"b > a", 1}, {"a(y+b)", .12 / .7}, {"ay+b", .4 / .7}, {"a|y|+b", .4 / .7}, {"Sample B On A", 0}, {"Sample B On ~A", .4}, {"Track B While A", 0},
        {"diode(a-b)", 0}, {"diode(a-b+.5)", .4}, {"diode(a-b-.5)", 0}, {"diode(a-b+.25)", .15}, {"diode(a-b-.25)", 0}, {"Track B While ~A", .4}};
    int known = 0;
    Fnv hash;
    for (int fun = 1; fun < 70; ++fun) {
        const auto name = modulator("FUN1", "fun").text(fun);
        if (name.compare(0, 5, "value") == 0) continue;
        auto p = prog::set(moved("FUN1"), 0, modulator("FUN1", "fun"), fun);
        p = source(source(p, modulator("FUN1", "a"), "0.30"), modulator("FUN1", "b"), "0.40");
        r.use(p);
        const auto l = pitches(r.note(.3, .1), .02);
        const auto i = should.find(name);
        if (i != should.end()) {
            ++known;
            if (std::abs(l[13] / 1200 - i->second) > .005) std::printf("  %s: %.3f, not %.3f\n", name.c_str(), l[13] / 1200, i->second);
            CHECK(std::abs(l[13] / 1200 - i->second) < .005);
        } else {
            std::printf("  %-18s %.3f %.3f %.3f\n", name.c_str(), l[2] / 1200, l[7] / 1200, l[13] / 1200);
        }
    }
    CHECK_EQ(known, int(should.size()));
}

TEST(vast_asr) {  // delay, attack and release, started by the wheel
    Rig r;
    if (!r) return;
    auto p = source(moved("ASR1"), modulator("ASR1", "trigger"), "MWheel");
    p = put(put(put(p, modulator("ASR1", "delay"), "0.2"), modulator("ASR1", "attack"), "0.4"), modulator("ASR1", "release"), "0.4");
    p = prog::set(p, 0, modulator("ASR1", "mode"), 1);  // Hold
    r.use(p);
    r.on();
    r.play(.2);
    r.send({0xB0, 1, 127});
    auto l = pitches(r.play(.8), .02);
    r.send({0xB0, 1, 0});
    const auto after = pitches(r.play(.6), .02);
    l.insert(l.end(), after.begin(), after.end());
    double worst = 0;
    for (size_t i = 0; i < l.size(); ++i) {
        const double t = (double(i) + .5) * .02 - .02, should = t < .2 ? 0 : t < .6 ? 3000 * (t - .2) : t < .8 ? 1200 : t < 1.2 ? 1200 - 3000 * (t - .8) : 0;
        worst = std::max(worst, std::abs(l[i] - should));
        if (i % 5 == 0) std::printf(" %.0f", l[i]);
    }
    std::printf("\n  %.0f cents off its lines at most\n", worst);
    CHECK(worst < 100);
    r.off();
}

TEST(vast_amp_and_velocity) {  // dB as on the AMP page
    Rig r;
    if (!r) return;
    const auto level = [&](const prog::Ptr& p, int velocity = 127, int key = 69) {
        r.use(p);
        return db(loud(r.note(.4, .1, key, velocity), .1, .4));
    };
    const auto p = put(plain(), input(4, "AMP", "velTrack"), "0");
    const double at = level(p), softer = level(p, 20);
    CHECK(std::abs(at - softer) < .1);
    for (const char* by : {"-6", "-24", "-48"}) {
        const auto f = input(4, "AMP", "adjust");
        const double now = level(prog::set(p, 0, f, prog::get(*p, 0, f) + std::atoi(by)));
        std::printf("  %s dB: %.2f\n", by, now - at);
        CHECK(std::abs(now - at - std::atoi(by) * 6.0206 / 6) < .03);  // its 6 dB are a half
    }
    const auto v = put(plain(), input(4, "AMP", "velTrack"), "35");
    const double full = level(v, 127);
    for (int velocity : {1, 32, 64, 96}) {
        const double is = level(v, velocity) - full, should = 35 * (velocity - 127) / 127.;
        std::printf("  velocity %d: %.2f dB, %.2f by a straight line\n", velocity, is, should);
        CHECK(std::abs(is - should) < 1.2);
    }
    const auto k = put(p, input(4, "AMP", "keyTrack"), "0.5");  // dB a key from C 4
    CHECK(std::abs(level(k, 127, 72) - level(k, 127, 60) - 6) < .3);
}

// ------------------------------------------------------------------------------------------------------------- outputs and layers

TEST(vast_outputs) {  // the pairs A to D, the pan and the gain
    Rig r;
    if (!r) return;
    const auto out = [](const char* id) {
        for (const auto& f : prog::outputFields(4))
            if (f.id == id) return f;
        return prog::Field();
    };
    double level = 0;
    for (int pair = 0; pair < 4; ++pair) {
        r.use(prog::set(plain(), 0, out("pair"), pair));
        const auto v = r.note(.3, .1);
        double here = 0, elsewhere = 0;
        for (int c = 0; c < 8; ++c) (c / 2 == pair ? here : elsewhere) = std::max(c / 2 == pair ? here : elsewhere, loud(v, .1, .3, c));
        std::printf("  pair %c: %.4f there, %.6f elsewhere\n", 'A' + pair, here, elsewhere);
        CHECK(here > .001 && elsewhere == 0);
        if (pair) CHECK(std::abs(here / level - 1) < 1e-3);
        level = here;
    }
    double last = -99;
    for (int pan = -7; pan <= 7; ++pan) {
        r.use(prog::set(plain(), 0, out("pan"), pan));
        const auto v = r.note(.3, .1);
        const double left = db(loud(v, .1, .3, 0)), right = db(loud(v, .1, .3, 1));
        CHECK(right - left > last - 1e-6);
        last = right - left;
        if (!pan) CHECK(std::abs(right - left) < .01);
        std::printf(" %.0f", right - left);
    }
    std::printf(" dB from left to right\n");
    double before = 0;
    for (int gain = 0; gain < 8; ++gain) {
        r.use(prog::set(plain(), 0, out("gain"), gain));
        const double now = db(loud(r.note(.3, .1), .1, .3));
        if (gain) CHECK(std::abs(std::abs(now - before) - 6.02) < .05);
        before = now;
    }
}

TEST(vast_layers) {  // key and velocity ranges, 32 layers in one program
    Rig r;
    if (!r) return;
    auto p = plain();
    for (int n = 1; n < 32; ++n) p = prog::duplicateLayer(p, 0);
    CHECK_EQ(p->layers(), 32);
    for (int n = 0; n < 32; ++n) {
        p = prog::set(p, n, prog::field("range", "loKey"), 48 + n);
        p = prog::set(p, n, prog::field("range", "hiKey"), 48 + n);
        const auto& coarse = prog::field("pitch", "keyTrack");
        p = prog::set(p, n, coarse, 0);
        p = prog::set(p, n, prog::field("pitch", "fine"), n);  // each to be told by its pitch
    }
    r.use(p);
    int right = 0;
    for (int n = 0; n < 32; ++n) {
        const auto v = r.note(.25, .05, 48 + n);
        const double off = cents(hertz(v, .1, .25), 440 * std::exp2((48 + n - 69) / 12.)) - n;
        right += std::abs(off) < 1.6;
    }
    CHECK_EQ(right, 32);
    CHECK(loud(r.note(.2, .1, 47), .05, .2) == 0 && loud(r.note(.2, .1, 80), .05, .2) == 0);
    p = prog::set(plain(), 0, prog::field("range", "loVel"), 4);  // mf and louder
    r.use(p);
    CHECK(loud(r.note(.2, .2, 69, 30), .05, .2) == 0 && loud(r.note(.2, .2, 69, 100), .05, .2) > .001);
}

// ------------------------------------------------------------------------------------------------------------------------- voices

namespace {
int count(uint32_t bits) {
    int n = 0;
    for (; bits; bits &= bits - 1) ++n;
    return n;
}
}  // namespace

TEST(vast_polyphony) {  // 24 notes sound at once, each in tune; the 25th takes the place of one, and nothing hangs
    Rig r;
    if (!r) return;
    r.use(plain());
    for (int k = 0; k < 24; ++k) r.on(45 + k), r.play(.02);
    CHECK_EQ(count(r.m->hobbes.sounding()), 24);
    auto v = r.play(1);
    double least = 1;
    for (int k = 0; k < 24; ++k) least = std::min(least, part(v, 440 * std::exp2((45 + k - 69) / 12.), 0, 1));
    std::printf("  the softest of 24: %.5f\n", least);
    CHECK(least > .001);
    r.on(75);
    r.play(.1);
    v = r.play(1);
    CHECK(part(v, 440 * std::exp2(6 / 12.), 0, 1) > .001);  // the new one sounds
    int gone = 0;
    for (int k = 0; k < 24; ++k) gone += part(v, 440 * std::exp2((45 + k - 69) / 12.), 0, 1) < least / 50;
    std::printf("  %d gone for it\n", gone);
    CHECK_EQ(gone, 1);
    CHECK_EQ(count(r.m->hobbes.sounding()), 24);
    for (int k = 0; k < 24; ++k) r.off(45 + k);
    r.off(75);
    r.play(1.5);
    CHECK(count(r.m->hobbes.sounding()) == 0 && loud(r.play(.2), 0, .2) == 0);
}

TEST(vast_stealing_storm) {  // 400 notes of a program with three layers in 4 s: 72 voices wanted. No voice hangs, none runs away.
    Rig r;
    if (!r) return;
    auto p = prog::duplicateLayer(prog::duplicateLayer(plain(), 0), 0);
    for (int n = 0; n < 3; ++n) p = prog::set(p, n, prog::field("pitch", "fine"), 7 * n);
    r.use(p);
    Draws draw;
    std::vector<int> down;
    double top = 0;
    for (int i = 0; i < 400; ++i) {
        const int key = 36 + int(uint32_t(draw.next()) >> 8) % 44;
        r.on(key, 40 + i % 80);
        down.push_back(key);
        if (down.size() > 24) r.off(down.front()), down.erase(down.begin());
        for (const Frame& f : r.play(.01)) top = std::max(top, std::abs(f[0]));
        CHECK(count(r.m->hobbes.sounding()) <= 24);
    }
    while (!down.empty()) r.off(down.back()), down.pop_back();
    r.play(1.5);
    std::printf("  loudest %.3f\n", top);
    CHECK(top > .01 && top < 8);
    CHECK(loud(r.play(.2), 0, .2) == 0);
    r.use(plain());
    CHECK(std::abs(cents(hertz(r.note(.3, .1), .1, .3), 440)) < 1);  // and it plays on in tune
}

TEST(vast_mono_legato_portamento) {
    Rig r;
    if (!r) return;
    const auto f = [](const char* id) { return prog::field("common", id); };
    const auto on = [&](const prog::Ptr& p, const char* id, bool yes) { return prog::set(p, prog::Global, f(id), yes == (f(id).on == 1) ? 1 : 0); };
    auto p = on(plain(), "mono", true);
    CHECK_EQ(f("mono").text(prog::get(*p, prog::Global, f("mono"))), std::string("On"));
    r.use(p);
    r.on(57);
    r.play(.3);
    r.on(64);  // the first is still held
    auto v = r.play(.4);
    CHECK(std::abs(cents(hertz(v, .1, .4), 440 * std::exp2(-5 / 12.))) < 1.1);
    CHECK(part(v, 220, .1, .4) < .0002);  // one voice
    r.off(64);
    v = r.play(.4);
    std::printf("  back at the held key: %.2f Hz\n", hertz(v, .1, .4));
    CHECK(std::abs(cents(hertz(v, .1, .4), 220)) < 1.1);
    r.off(57);
    r.play(.3);
    // Portamento, 20 keys a second: an octave takes 0.6 s, in a straight line, and ends exactly on the note.
    p = on(p, "porta", true);
    p = put(p, f("portaRate"), "20", prog::Global);
    r.use(p);
    r.on(57);
    r.play(.5);
    r.on(69);
    const auto l = pitches(r.play(1), .02);
    double worst = 0;
    for (size_t i = 0; i < l.size(); ++i) {
        const double t = (double(i) + .5) * .02 - .02, should = std::min(0., -1200 + 2000 * std::max(0., t));
        worst = std::max(worst, std::abs(l[i] - should));
        if (i % 5 == 0) std::printf(" %.0f", l[i]);
    }
    std::printf("\n  glide %.0f cents off the line at most, %.2f at the end\n", worst, l.back());
    CHECK(worst < 90 && std::abs(cents(hertz(r.play(.4), 0, .4), 440)) < 1.1);
    r.off(69);
    r.off(57);
}

TEST(vast_loop_and_stereo) {  // a loop without a seam; both sides of a stereo sample, from the same moment on, for as long as they sound
    Rig r;
    if (!r) return;
    r.use(plain());
    auto v = r.note(4, .1);
    double re = 0, im = 0;
    for (size_t i = 48000; i < 48000 * 4; ++i) re += v[i][0] * std::cos(2 * kPi * 440 * double(i) / kRate), im += v[i][0] * std::sin(2 * kPi * 440 * double(i) / kRate);
    re /= 72000, im /= 72000;
    double other = 0;
    for (size_t i = 48000; i < 48000 * 4; ++i) other = std::max(other, std::abs(v[i][0] - re * std::cos(2 * kPi * 440 * double(i) / kRate) - im * std::sin(2 * kPi * 440 * double(i) / kRate)));
    std::printf("  3 s of the loop: %.1f dB beside the sine\n", db(other / std::hypot(re, im)));
    CHECK(db(other / std::hypot(re, im)) < -50);

    std::vector<int16_t> left(4800), right(4800);
    for (int i = 0; i < 4800; ++i) left[size_t(i)] = int16_t(std::lround(9000 * std::sin(2 * kPi * i / 48.))), right[size_t(i)] = int16_t(std::lround(9000 * std::sin(2 * kPi * i / 48. + 1)));
    audio::Info info;
    info.root = 69;
    info.loop = {0, 4799};
    constexpr int kStereo = 197;
    vast::Loader l(*r.m);
    CHECK(l.writeSample(*vast::wave(kStereo, {left, right}, 48000, info), 0x10000));
    CHECK(l.write(*keymap::assign(keymap::newKeymap(kStereo, "Stereo"), 0, 0, 127, kStereo, 1)));
    auto p = vast::with(plain(1, kStereo), 0, "keymap", "stereo", 1);
    p = vast::with(p, 0, "keymap", "keymap2", kStereo);
    for (const auto& f : prog::outputFields(4)) {
        if (f.id == "pan") p = prog::set(p, 0, f, -7);
        if (f.id == "pan2") p = prog::set(p, 0, f, 7);
    }
    r.use(p);
    for (int key : {69, 62, 57}) {
        v = r.note(1.5, .3, key);
        const double hz = 1000 * std::exp2((key - 69) / 12.);
        const auto phase = [&](int c, double from) {
            double x = 0, y = 0;
            for (size_t i = size_t(from * kRate); i < size_t((from + .2) * kRate); ++i) x += v[i][size_t(c)] * std::cos(2 * kPi * hz * double(i) / kRate), y += v[i][size_t(c)] * std::sin(2 * kPi * hz * double(i) / kRate);
            return std::atan2(x, y);
        };
        double most = 0;
        for (double t : {.1, .7, 1.2}) most = std::max(most, std::abs(std::remainder(phase(1, t) - phase(0, t) - 1, 2 * kPi)));
        std::printf("  key %d: the right side 1 rad ahead, %.5f off at most; levels %.4f %.4f\n", key, most, loud(v, .1, 1, 0), loud(v, .1, 1, 1));
        CHECK(loud(v, .1, 1, 0) > .001 && loud(v, .1, 1, 1) > .001);
        CHECK(most < .02);
    }
}

// ------------------------------------------------------------------------------------------------------- MIDI channels and presets

TEST(vast_multitimbral) {  // 16 channels with a program each, one controller each
    Rig r;
    if (!r) return;
    for (int c = 0; c < 16; ++c) {
        auto p = plain();
        p = prog::set(p, 0, prog::field("pitch", "keyTrack"), 0);
        p = put(p, prog::field("pitch", "fine"), std::to_string(6 * c).c_str());
        for (const auto& f : prog::outputFields(4))
            if (f.id == "pair") p = prog::set(p, 0, f, c % 4);
        CHECK(r.write(*p->withHash(makeHash(210 + c, Program_))));
    }
    // The factory's MIDI mode is Multi; a memory without a setup ROM has it too.
    for (int c = 0; c < 16; ++c) {
        const auto b = sysex::selectProgram(c, 210 + c);
        CHECK(r.m->midi(b.data(), int(b.size())));
    }
    r.play(1);
    for (int c = 0; c < 16; ++c) r.on(48 + 2 * c, 100, c);
    r.play(.2);
    auto v = r.play(1);
    int right = 0;
    for (int c = 0; c < 16; ++c) {
        const double hz = 440 * std::exp2((48 + 2 * c - 69) / 12. + 6 * c / 1200.);
        const bool there = part(v, hz, 0, 1, c % 4 * 2) > .001;
        bool elsewhere = false;
        for (int pair = 0; pair < 4; ++pair) elsewhere = elsewhere || (pair != c % 4 && part(v, hz, 0, 1, pair * 2) > .0003);
        right += there && !elsewhere;
        if (!there || elsewhere) std::printf("  channel %d: %.5f of %.1f Hz on its pair\n", c + 1, part(v, hz, 0, 1, c % 4 * 2), hz);
    }
    CHECK_EQ(right, 16);
    r.send({0xE4, 127, 127});  // the wheel of channel 5 only
    r.play(.1);
    v = r.play(1);
    CHECK(part(v, 440 * std::exp2((56 - 69) / 12. + 224 / 1200.), 0, 1, 0) > .001 && part(v, 440 * std::exp2((56 - 69) / 12. + 24 / 1200.), 0, 1, 0) < .0003);
    CHECK(part(v, 440 * std::exp2((58 - 69) / 12. + 30 / 1200.), 0, 1, 2) > .001);
    for (int c = 0; c < 16; ++c) r.off(48 + 2 * c, c);
    r.play(1);
    CHECK(loud(r.play(.2), 0, .2) == 0);
}

TEST(vast_rapid_presets) {  // issue 8: 200 changes of program, 30 ms apart, with notes held through them
    Rig r;
    if (!r) return;
    std::vector<int> ids;
    for (int n = 1; n < 32; n += 2) {
        CHECK(r.write(*plain(n)->withHash(makeHash(210 + n, Program_))));
        ids.push_back(210 + n);
    }
    Draws draw;
    double top = 0, jump = 0;
    int bad = 0;
    for (int i = 0; i < 200; ++i) {
        const auto b = sysex::selectProgram(0, ids[(uint32_t(draw.next()) >> 8) % ids.size()]);
        CHECK(r.m->midi(b.data(), int(b.size())));
        const int key = 48 + i % 24;
        r.on(key);
        const auto v = r.play(.03);
        if (i % 3) r.off(key);
        for (size_t k = 1; k < v.size(); ++k)
            for (size_t c = 0; c < 8; ++c) {
                top = std::max(top, std::abs(v[k][c]));
                jump = std::max(jump, std::abs(v[k][c] - v[k - 1][c]));
                bad += !std::isfinite(v[k][c]);
            }
    }
    for (int k = 0; k < 128; ++k) r.off(k);
    r.play(1.5);
    std::printf("  loudest %.3f, steepest step %.3f\n", top, jump);
    CHECK(bad == 0 && top < 8);
    CHECK(loud(r.play(.2), 0, .2) == 0);
    r.use(plain());
    const auto v = r.note(.5, .1);
    CHECK(std::abs(cents(hertz(v, .1, .5), 440)) < 1);
}

// ------------------------------------------------------------------- the TMP68301 (timers, serial line, interrupts) under the OS

TEST(vast_midi_line_full) {  // 4 s of MIDI without a gap at 31250 baud, with 24 voices playing: every byte is heard, nothing is late
    Rig r;
    if (!r) return;
    auto p = source(plain(), prog::field("pitch", "src1"), "PWheel");
    p = put(p, prog::field("pitch", "depth"), "1200");
    r.use(p);
    for (int k = 0; k < 20; ++k) r.on(33 + k);
    r.play(.3);
    Draws draw;
    int wheel = 0;
    double most = 0;
    for (int ms = 0; ms < 4000; ms += 96) {  // 100 messages of 3 bytes in 96 ms
        for (int i = 0; i < 99; ++i) {
            wheel = int(uint32_t(draw.next()) >> 18);
            r.send({0xE0, wheel & 127, wheel >> 7});
        }
        r.send({0xE0, 0, 64});
        r.play(.096);
        most = std::max(most, double(r.m->midiWaiting()));
    }
    std::printf("  %.0f bytes waited at most\n", most);
    for (int k = 0; k < 20; ++k) r.off(33 + k);
    r.play(1.2);
    CHECK(loud(r.play(.1), 0, .1) == 0);  // no note off was lost
    const double end = hertz(r.note(.4, .1), .1, .4);
    std::printf("  then A 4 is at %.3f Hz\n", end);
    CHECK(std::abs(cents(end, 440)) < 2.5);  // and the wheel ended in the middle; the OS is a cent off for each use of it
}

TEST(vast_note_timing) {  // 100 notes 50 ms apart: how long each takes to sound, and how much that varies
    Rig r;
    if (!r) return;
    r.use(plain());
    std::vector<double> late;
    for (int i = 0; i < 100; ++i) {
        r.on(60 + i % 12);
        const auto v = r.play(.025);
        r.off(60 + i % 12);
        size_t k = 0;
        while (k < v.size() && std::abs(v[k][0]) < 1e-4) ++k;
        late.push_back(double(k) / 48);
        r.play(.4 + .0013 * (i % 7));
    }
    std::sort(late.begin(), late.end());
    std::printf("  a note sounds %.2f to %.2f ms after it is sent, half of them within %.2f\n", late.front(), late.back(), late[50]);
    CHECK(late.front() > .9 && late.back() < 8);
}

TEST(vast_clock) {  // the OS counts time with the TMP68301's timer: 20 turns of an LFO at 2 Hz are 10 s
    Rig r;
    if (!r) return;
    auto p = prog::set(moved("LFO1"), 0, modulator("LFO1", "shape"), 3);
    p = put(p, modulator("LFO1", "minRate"), "2");
    r.use(p);
    const auto l = pitches(r.note(10.6, .1), .01);
    std::vector<double> up;
    for (size_t i = 1; i < l.size(); ++i)
        if (l[i - 1] < 0 && l[i] >= 0 && i > 20) up.push_back(double(i) * .01);
    CHECK(up.size() >= 20);
    const double turn = (up[19] - up[0]) / 19;
    std::printf("  a turn takes %.4f s\n", turn);
    CHECK(std::abs(turn - .5) < .002);
}

TEST(vast_midi_sources) {  // controllers as sources of modulation, which the macros of the plugin use
    Rig r;
    if (!r) return;
    auto p = plain(8);
    p = prog::setFunction(p, 0, 1, codeOf("SAW", p, 1));
    p = source(p, input(1, "PCH", "src1"), "MIDI24");
    p = put(p, input(1, "PCH", "depth"), "1200");
    r.use(p);
    r.on(57);
    r.play(.1);
    const double before = hertz(r.play(.3), 0, .3);
    r.send({0xB0, 24, 127});
    r.play(.1);
    const double after = hertz(r.play(.3), 0, .3);
    std::printf("  %.2f Hz, with controller 24 at 127 %.2f Hz\n", before, after);
    CHECK(std::abs(before - 220) < .3 && std::abs(after - 440) < .6);
}

TEST(vast_playing_aids) {  // wheels, pressure, pedals and volume change the sound as they should, not only arrive
    Rig r;
    if (!r) return;
    // As in the app. On LocalKbdCh the OS takes the notes for its own keys: it leaves out the pressure of single keys, and gives the
    // pedals the tasks of the two foot switches (ROM $10F388).
    CHECK(k2::app::setReceivePage(*r.m, false));
    const struct { const char* source; std::vector<int> off, on; double cents; } cases[] = {
        {"MWheel", {0xB0, 1, 0}, {0xB0, 1, 127}, 1200}, {"MWheel", {0xB0, 1, 0}, {0xB0, 1, 64}, 1200 * 64 / 127.},
        {"MPress", {0xD0, 0}, {0xD0, 127}, 1200},       {"PWheel", {0xE0, 0, 64}, {0xE0, 127, 127}, 1400},  // and the program's bend range, 200
        {"PWheel", {0xE0, 0, 64}, {0xE0, 0, 0}, -1400}, {"Foot", {0xB0, 4, 0}, {0xB0, 4, 127}, 1200},
        {"Breath", {0xB0, 2, 0}, {0xB0, 2, 127}, 1200}, {"Data", {0xB0, 6, 0}, {0xB0, 6, 127}, 1200},
        {"PPress", {0xA0, 57, 0}, {0xA0, 57, 127}, 1200}};
    const auto send = [&](const std::vector<int>& m) {
        std::vector<uint8_t> v(m.begin(), m.end());
        CHECK(r.m->midi(v.data(), int(v.size())));
    };
    for (const auto& c : cases) {
        r.use(put(source(plain(), prog::field("pitch", "src1"), c.source), prog::field("pitch", "depth"), "1200"));
        send(c.off);
        r.on(57);
        r.play(.1);
        const double before = hertz(r.play(.3), 0, .3);
        send(c.on);
        r.play(.1);
        const double moved = cents(hertz(r.play(.3), 0, .3), before);
        send(c.off);
        r.off(57);
        r.play(.5);
        std::printf("  %-6s %7.1f cents, %.1f expected\n", c.source, moved, c.cents);
        CHECK(std::abs(moved - c.cents) < 12);  // a step of a 7-bit controller is 9.4
    }
    const auto level = [&](double seconds) { return loud(r.play(seconds), 0, seconds); };
    r.use(plain());
    r.on(57);
    r.play(.1);
    const double full = level(.2);
    r.send({0xB0, 64, 127});  // sustain: the key goes up, the note stays
    r.off(57);
    r.play(1);
    const double held = level(.2);
    r.send({0xB0, 64, 0});
    r.play(1.5);
    const double after = level(.2);
    r.on(57);
    r.send({0xB0, 66, 127});  // sostenuto: the key that is down stays, a later one does not
    r.on(76);
    r.off(57);
    r.off(76);
    r.play(1.5);
    auto v = r.play(.3);
    const double kept = part(v, 220, 0, .3), later = part(v, 659.255, 0, .3);
    r.send({0xB0, 66, 0});
    r.play(1.5);
    std::printf("  sustain: %.4f with the key, %.4f by the pedal, %.6f after it; sostenuto: %.4f kept, %.6f of the later key\n", full, held, after, kept, later);
    CHECK(full > .01 && std::abs(held / full - 1) < .02 && after == 0 && kept > .01 && later < kept / 100);
    r.on(57);
    r.play(.1);
    const double loudest = level(.2);
    r.send({0xB0, 7, 64});
    r.play(.2);
    const double half = level(.2);
    r.send({0xB0, 7, 0});
    r.play(.2);
    const double none = level(.2);
    r.send({0xB0, 7, 127});
    r.off(57);
    r.play(1);
    std::printf("  volume 127, 64, 0: 0 dB, %.1f dB, %.1f dB\n", 20 * std::log10(half / loudest), 20 * std::log10(none / loudest + 1e-12));
    CHECK(half < loudest * .7 && half > none && none < loudest / 100);
    CHECK(level(.2) == 0);
}

TEST(vast_long_play) {  // K2_LONG_PLAY: minutes; 1 without it. Nothing breaks, hangs or wears out
    Rig r;
    if (!r) return;
    CHECK(k2::app::setReceivePage(*r.m, false));
    const char* asked = std::getenv("K2_LONG_PLAY");
    const int minutes = asked ? std::max(1, std::atoi(asked)) : 1;
    const auto faults = [&] {
        uint32_t n = 0;
        for (int vector : {2, 3, 4, 5, 6, 7, 8, 10, 11}) n += r.m->cpu.exceptionCount(vector);
        return n;
    };
    const uint32_t before = faults();
    const auto everythingOff = [&] {
        for (int c = 0; c < 16; ++c) r.send({0xB0 | c, 64, 0, 0xB0 | c, 66, 0, 0xB0 | c, 123, 0, 0xE0 | c, 0, 64});
        r.play(8);
    };
    const auto chord = [&] {  // 24 notes of one program, for the level of all voices
        r.choose(98);
        for (int k = 0; k < 24; ++k) r.on(40 + k);
        r.play(.3);
        const double level = loud(r.play(.5), 0, .5);
        for (int k = 0; k < 24; ++k) r.off(40 + k);
        r.play(8);
        return level;
    };
    const double fresh = chord();
    CHECK(loud(r.play(.2), 0, .2) == 0);
    std::mt19937 random(7);
    const auto dice = [&](int n) { return int(random() % unsigned(n)); };
    double peak = 0;
    size_t bad = 0, silent = 0;
    for (int step = 0; step < minutes * 600; ++step) {  // of 100 ms
        for (int i = dice(8); i > 0; --i) {
            const int c = dice(16);
            switch (dice(12)) {
                case 0: r.send({0xC0 | c, dice(100)}); break;
                case 1: r.send({0xE0 | c, dice(128), dice(128)}); break;
                case 2: r.send({0xB0 | c, dice(2) ? 64 : 1, dice(128)}); break;
                case 3: r.send({0xD0 | c, dice(128)}); break;
                case 4: case 5: case 6: r.off(24 + dice(80), c); break;
                default: r.on(24 + dice(80), 1 + dice(127), c);
            }
        }
        bool sound = false;
        for (const auto& f : r.play(.1))
            for (double x : f) {
                bad += !std::isfinite(x);
                peak = std::max(peak, std::abs(x));
                sound = sound || x != 0;
            }
        silent += !sound;
    }
    everythingOff();
    const double left = loud(r.play(.5), 0, .5), again = chord();
    std::printf("  %d min: highest %.2f, %d of %d steps silent, %d bad samples, %u faults, %.6f left; 24 voices %.4f before, %.4f after\n", minutes, peak,
                int(silent), minutes * 600, int(bad), faults() - before, left, fresh, again);
    CHECK(bad == 0 && faults() == before && left == 0 && peak < 100 && silent * 10 < size_t(minutes) * 600);
    CHECK(fresh > .001 && std::abs(again / fresh - 1) < .05);
}

TEST(vast_calvin_test) {  // service manual, 2.17.4: 24 layers, the pitch wheel's range at 2400 cents, slowly up and down: "smooth with no glitches"
    Rig r;
    if (!r) return;
    CHECK(k2::app::setReceivePage(*r.m, false));
    auto p = plain();
    for (const auto& g : prog::programGroups())
        for (const auto& f : g.fields)
            if (f.id == "bendRange") p = put(p, f, "2400", prog::Global);
    for (int i = 1; i < 24; ++i) p = prog::duplicateLayer(p, 0);
    r.use(p);
    r.on(57);
    r.play(.5);
    std::vector<int> way;
    for (int v = 8192; v < 16384; v += 32) way.push_back(v);
    for (int v = 16383; v > 0; v -= 32) way.push_back(v);
    for (int v = 0; v <= 8192; v += 32) way.push_back(v);
    std::vector<double> x;
    for (int v : way) {
        r.send({0xE0, v & 127, v >> 7});
        for (const auto& f : r.play(.01)) x.push_back(f[0]);
    }
    // A sine of level A and w radians a sample never bends by more than A w^2. A glitch is a corner, and does. The sample's 16 bits add
    // up to a step of each layer.
    const size_t piece = 480;
    double worst = 0, most = 0;
    int highest = 0, lowest = 1 << 14;
    for (size_t n = 3; n + 3 < way.size(); ++n) {
        double level = 0, bend = 0;
        for (size_t i = (n - 3) * piece; i < (n + 4) * piece; ++i) level = std::max(level, std::abs(x[i]));
        for (size_t i = n * piece; i < (n + 1) * piece; ++i) bend = std::max(bend, std::abs(x[i + 1] - 2 * x[i] + x[i - 1]));
        int fastest = 0;  // the OS follows the wheel within 20 ms or so
        for (size_t k = n - 3; k <= n + 3; ++k) fastest = std::max(fastest, way[k]);
        const double w = 2 * 3.14159265358979 * 220 * std::pow(2, 2. * (fastest - 8192) / 8192) / kRate;
        worst = std::max(worst, bend - 1.1 * level * w * w);
        most = std::max(most, level);
        highest = std::max(highest, way[n]);
        lowest = std::min(lowest, way[n]);
    }
    std::printf("  24 layers, %d s, level up to %.2f: the wave bends by at most %.6f more than a clean sine can\n", int(x.size() / size_t(kRate)), most, worst);
    CHECK(most > .5 && worst < 24 * .19 / 32768 && highest > 16300 && lowest < 64);
}

TEST(vast_effects_through_the_os) {  // the OS chooses them by itself, and sets how much; the DigiTech's own firmware makes them
    if (!need(V3 | ::Setup | Effects, "3.87C")) return;  // the list of effects is in the setup ROM
    Rig r;
    if (!r) return;
    CHECK(vast::loadOwnBank(*r.m));  // its sine: no sample ROM is needed
    r.m->effects = true;
    std::map<uint64_t, int> known;
    for (const RefCase& c : refCases("load", "fx_ref.txt")) known[c.hash] = int(c.a);
    const auto with = [](int effect, int wet) {
        auto p = plain();
        for (const auto& g : prog::programGroups())
            for (const auto& f : g.fields) {
                if (f.id == "effect") p = put(p, f, std::to_string(effect).c_str(), prog::Global);
                if (f.id == "wetDry") p = put(p, f, std::to_string(wet).c_str(), prog::Global);
            }
        return p;
    };
    std::set<uint64_t> seen;
    int right = 0, others = 0, tails = 0;
    for (int effect = 1; effect <= 37; ++effect) {  // as many are in the ROM
        r.use(with(effect, 100));
        r.play(.6);
        Fnv f;
        for (int k = 0; k < 240; ++k)
            if (k != 2 && k != 3 && k != 8 && k != 9) f.add(r.m->fx.effect()[k]);  // those four belong to the sweep
        const auto it = known.find(f.h);
        const bool same = it != known.end() && it->second == effect, expected = std::any_of(known.begin(), known.end(), [&](const auto& k) { return k.second == effect; });
        right += same;
        others += !expected && it == known.end() && seen.insert(f.h).second;
        if (same != expected) std::printf("  effect %d: loaded %d\n", effect, it == known.end() ? 0 : it->second);
        const auto v = r.note(.5, 1);
        tails += loud(v, .53, .7) > 1e-3;
    }
    std::printf("  of 37 effects %d are the ones of the reference, %d more all differ; %d sound on after the key\n", right, others, tails);
    CHECK(right == int(known.size()) && right + others == 37 && tails > 25);
    // Dry, half and wet, of the room of number 1: what is left 0.2 to 0.4 s after the key.
    double left[3];
    int n = 0;
    for (int wet : {0, 50, 100}) {
        r.use(with(1, wet));
        r.play(1);
        const auto v = r.note(.5, .5);
        left[n] = db(loud(v, .7, .9));
        std::printf("  %3d %% wet: key held %.1f dB, 0.2 s after it %.1f dB; output B %.1f dB\n", wet, db(loud(v, .3, .5)), left[n], db(loud(v, .3, .5, 2)));
        ++n;
    }
    CHECK(left[0] < -80 && left[1] > -60 && left[2] > left[1]);
}
