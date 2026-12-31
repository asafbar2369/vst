// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// Port of KurzFiler's k2-program.js. See program.h.
#include "program.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <regex>
#include <set>

namespace kv::prog {
namespace {
struct ScaleRow { const char *name, *unit; int dec, from, start; bool mirror; std::vector<std::pair<int, int>> runs; std::vector<int> skip; };
struct NumberedName { int number; const char* name; };
struct FunctionRow { int code; const char* name; std::vector<std::string> pages; };
struct SourceGroupRow { const char* name; std::vector<int> sources; };
#include "program_tables.inc"

std::map<int, std::string> toMap(const NumberedName* b, const NumberedName* e) { std::map<int, std::string> m; for (; b != e; ++b) m[b->number] = b->name; return m; }
std::vector<std::string> toList(const NumberedName* b, const NumberedName* e) { std::vector<std::string> v; for (; b != e; ++b) { v.resize(size_t(b->number) + 1); v.back() = b->name; } return v; }

Scale makeScale(const ScaleRow& t) {
    std::vector<int> up{ t.start }; for (auto [step, count] : t.runs) for (int i = 0; i < count; ++i) up.push_back(up.back() + step);
    Scale s; s.unit = t.unit; s.dec = t.dec; s.skip = t.skip;
    if (t.mirror) { for (size_t i = up.size(); i-- > 1;) s.values.push_back(-up[i]); s.min = 1 - int(up.size()); } else s.min = t.from;
    s.values.insert(s.values.end(), up.begin(), up.end()); s.max = s.min + int(s.values.size()) - 1; return s;
}
std::string fixed(double v, int dec) { char b[64]; snprintf(b, sizeof b, "%.*f", dec, v); return b; }
double toDouble(std::string s) { std::replace(s.begin(), s.end(), ',', '.'); double v = 0; bool neg = false; size_t i = 0; if (i < s.size() && (s[i] == '-' || s[i] == '+')) neg = s[i++] == '-'; for (; i < s.size() && isdigit(uint8_t(s[i])); ++i) v = v * 10 + (s[i] - '0'); if (i < s.size() && s[i] == '.') { double frac = 0, div = 1; for (++i; i < s.size() && isdigit(uint8_t(s[i])); ++i) { frac = frac * 10 + (s[i] - '0'); div *= 10; } v += frac / div; } return neg ? -v : v; }
const std::regex kNumber(R"(^\s*([-+]?(?:\d+(?:[.,]\d*)?|[.,]\d+))\s*(k|ms)?)", std::regex::icase), kPerKey(R"(^\s*[-+\d.,]+\s*key)", std::regex::icase),
    kNote(R"(^\s*([a-g])\s*([#b]?)\s*(-?\d+)\s*)", std::regex::icase), kPlain(R"(^\s*[-+]?\d+\s*$)"), kHz(R"(^\s*(\d+(?:[.,]\d*)?)\s*(k?))", std::regex::icase),
    kPan(R"(^\s*(l|r)?[a-z]*\s*([-+]?\d*))", std::regex::icase), kCentre(R"(^\s*c)", std::regex::icase), kBoth(R"(b|±)", std::regex::icase);
std::optional<int> noteIn(const std::string& s, std::string* rest = nullptr) {
    std::smatch m; if (!std::regex_search(s, m, kNote)) return {};
    if (rest) *rest = m.suffix();
    return kv::parseNote(m[1].str() + m[2].str() + m[3].str());
}

// makers of fields
Field f(const char* id, std::string label, int tag, int byte, Kind k, int min = 0, int max = 255) { Field x; x.id = id; x.label = std::move(label); x.tag = tag; x.byte = byte; x.kind = k; x.min = min; x.max = max; return x; }
Field num(const std::string& id, std::string label, int tag, int byte, const char* sc, int min, int max) { auto x = f(id.c_str(), std::move(label), tag, byte, Kind::Num, min, max); x.scale = sc; x.isSigned = min < 0; return x; }
Field list(const std::string& id, std::string label, int tag, int byte, std::vector<std::string> options, int shift = 0, int bits = 8, bool reverse = false) { auto x = f(id.c_str(), std::move(label), tag, byte, Kind::List, 0, int(options.size()) - 1); x.options = std::move(options); x.shift = shift; x.bits = bits; x.reverse = reverse; return x; }
Field flag(const char* id, const char* label, int tag, int byte, int bit, int on, const char* hint = "") { auto x = f(id, label, tag, byte, Kind::Flag, 0, 1); x.shift = bit; x.bits = 1; x.on = on; x.hint = hint; return x; }
Field src(const std::string& id, std::string label, int tag, int byte, Scope s = Scope::Layer) { auto x = f(id.c_str(), std::move(label), tag, byte, Kind::Source, 0, 251); x.scope = s; return x; }
Field with(Field x, const std::function<void(Field&)>& fn) { fn(x); return x; }

const std::vector<std::string> kVelocities{ "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff" }, kVelocitiesDown{ kVelocities.rbegin(), kVelocities.rend() };

struct Page { const char *id, *first; int lo, hi; const char *fine, *key; int keyMax; const char* vel; int velMax; bool freq, coarse, start, fineHz; int initial, initialKey; };
const Page kPages[] = {
    { "AMP", "db", -96, 48, nullptr, "dbKey", 100, "db", 96, false, false, false, false, 0, 0 },
    { "FRQ", nullptr, -48, 79, "cents", "ctKey2", 125, "cents100", 127, true, true, false, false, 0, 0 },
    { "AMT", "times", 4, 160, nullptr, "timesKey", 100, "timesVel", 80, false, false, true, false, 40, 0 },
    { "DRV", "db", -96, 48, nullptr, "dbKey", 100, "db", 96, false, false, true, false, 0, 0 },
    { "EVN", "db", -96, 48, nullptr, "dbKey", 100, "db", 96, false, false, true, false, 0, 0 },
    { "ODD", "db", -96, 48, nullptr, "dbKey", 100, "db", 96, false, false, true, false, 0, 0 },
    { "DEP", "db", -96, 48, nullptr, "dbKey", 100, "db", 96, false, false, true, false, 0, 0 },
    { "WRP", "dbQuarter", -128, 48, nullptr, "dbKey", 100, "dbHalfVel", 96, false, false, true, false, 0, 0 },
    { "PWM", "percent", 0, 100, nullptr, "pctKey1", 80, "percent", 100, false, false, false, false, 50, 0 },
    { "RES", "dbHalf", -24, 48, nullptr, "dbKey", 100, "dbHalf", 60, false, false, false, false, 0, 0 },
    { "WID", "octWidth", 0, 150, nullptr, "octKey", 100, "octVel", 105, false, false, false, false, 70, 0 },
    { "PCH", "semitones", -120, 60, "cents", "ctKey", 120, "ct", 123, false, true, false, true, 0, 43 },
    { "LF", "hzRange", 0, 4, "hzFine", "hzKey", 90, "hzVel", 110, false, true, false, false, 1, 0 },
    { "POS", "percent", -100, 100, nullptr, "pctKey2", 80, "pct2", 100, false, false, false, false, 0, 0 },
    { "XFD", "percent", -100, 100, nullptr, "pctKey2", 80, "pct2", 100, false, false, false, false, 0, 0 },
    { "SEP", "ct100", -108, 108, "cents", "ctKey2", 125, "cents100", 127, false, true, false, false, 0, 0 },
};
const Page* pageOf(const std::string& id) { for (auto& p : kPages) if (id == p.id) return &p; return nullptr; }

const std::vector<int> kLayerOrder{ 9, 16, 17, 24, 25, 20, 21, 26, 27, 32, 33, 34, 35, 64, 80, 81, 82, 83 }, kGlobalOrder{ 8, 17, 25, 21, 27, 15 }, kShared{ 17, 21, 25, 27 };
bool has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
size_t segLen(int tag) { return size_t(tag == 8 || tag == 9 ? 15 : tag < 24 ? 7 : tag < 28 ? 3 : tag == 64 ? 31 : 15); }
}

// ---------------------------------------------------------------- display values
std::optional<double> Scale::num(int raw) const { if (raw < min || raw > max) return {}; return values[size_t(raw - min)] / std::pow(10, dec); }
std::string Scale::text(int raw) const {
    auto v = num(raw); if (!v) return "value " + std::to_string(raw);
    int d = dec == 3 && values[size_t(raw - min)] % 10 == 0 ? 2 : dec; return fixed(*v, d) + unit;
}
std::optional<int> Scale::parse(const std::string& text, int lo, int hi) const {
    std::smatch m; if (!std::regex_search(text, m, kNumber)) return {};
    double v = toDouble(m[1]); std::string mult = m[2]; for (char& c : mult) c = char(tolower(c));
    if (mult == "ms" && unit == "s") v /= 1000;
    if (mult == "k" && !std::regex_search(text, kPerKey)) v *= 1000;
    std::optional<int> best; double dist = INFINITY;
    for (int r = std::max(min, lo); r <= std::min(max, hi); ++r) {
        if (std::find(skip.begin(), skip.end(), r) != skip.end()) continue;
        double d = std::fabs(*num(r) - v); if (d < dist - 1e-9) { dist = d; best = r; }
    }
    return best;
}
const Scale& scale(const std::string& name) {
    static const std::map<std::string, Scale> all = [] { std::map<std::string, Scale> m; for (auto& r : kScales) m[r.name] = makeScale(r); return m; }();
    return all.at(name);
}
std::string sourceName(int v) {
    static const std::vector<std::string> constants = [] {
        std::vector<int> up{ 0 }; for (auto [s, n] : { std::pair{ 1, 10 }, { 2, 40 }, { 1, 9 } }) for (int i = 0; i < n; ++i) up.push_back(up.back() + s);
        std::vector<std::string> o; for (size_t i = up.size(); i-- > 1;) o.push_back(fixed(-up[i] / 100.0, 2)); for (int x : up) o.push_back(fixed(x / 100.0, 2)); return o;
    }();
    return v < 133 ? kSources[v] : v <= 251 ? constants[size_t(v - 133)] : "source " + std::to_string(v);
}
bool sourceAllowed(Scope s, int v) {
    if (s == Scope::Fun) return v <= 251;
    if (v == 128 || v > 132) return false;
    return s == Scope::Layer || v < 96 || v >= 127 || v == 111 || v == 113 || v == 116 || v == 117 || v == 119; // ASR2, FUN2, LFO2 and FUN4 are the global ones
}
const std::vector<SourceGroup>& sourceGroups() { static const std::vector<SourceGroup> v = [] { std::vector<SourceGroup> o; for (auto& g : kSourceGroups) o.push_back({ g.name, g.sources }); return o; }(); return v; }
const std::map<int, std::string>& romKeymaps() { static const auto m = toMap(std::begin(kRomKeymaps), std::end(kRomKeymaps)); return m; }
const std::map<int, std::string>& romEffects() { static const auto m = toMap(std::begin(kRomEffects), std::end(kRomEffects)); return m; }
std::string romKeymapName(int id) { auto i = romKeymaps().find(id); return i == romKeymaps().end() ? "" : i->second; }
std::string romEffectName(int b) { auto i = romEffects().find(b); return i == romEffects().end() ? "" : i->second; }

std::string Field::text(int v) const {
    auto s = std::to_string(v);
    switch (kind) {
        case Kind::Num: return prog::scale(scale).text(v);
        case Kind::List: return v >= 0 && v < int(options.size()) && !options[size_t(v)].empty() ? options[size_t(v)] : "value " + s;
        case Kind::Flag: return v == on ? "On" : "Off";
        case Kind::Source: return sourceName(v);
        case Kind::Note: return v < 128 ? noteName(v) : "value " + s;
        case Kind::Freq: return noteName(v + 60) + " " + std::to_string(jsRound(440 * std::pow(2, (v + 60 - 69) / 12.0))) + "Hz";
        case Kind::Start: return v < 0 ? noteName(v + 120) + " both ways" : noteName(v) + " upward";
        case Kind::Pan: return v == 0 ? "Centre" : v == -8 ? "value -8" : (v < 0 ? "Left " : "Right ") + std::to_string(std::abs(v));
        case Kind::Effect: return std::to_string(effectID(v));
        case Kind::Keymap: break;
    }
    return s;
}
std::optional<int> Field::parse(const std::string& str) const {
    auto clamp = [&](double v) { return std::max(min, std::min(max, jsRound(v))); };
    std::optional<int> plain; if (std::regex_search(str, kPlain) && str.size() < 10) plain = std::atoi(str.c_str());
    std::smatch m; std::optional<int> n;
    switch (kind) {
        case Kind::Num: return prog::scale(scale).parse(str, min, max);
        case Kind::Note: n = noteIn(str); if (!n) n = plain; return n ? std::optional<int>(clamp(*n)) : n;
        case Kind::Freq: {
            if ((n = noteIn(str))) return clamp(*n - 60);
            if (!std::regex_search(str, m, kHz)) return {};
            double h = toDouble(m[1]) * (m[2].length() ? 1000 : 1); if (h <= 0) return {};
            return clamp(69 + 12 * std::log2(h / 440) - 60);
        }
        case Kind::Start: { std::string rest; n = noteIn(str, &rest); if (!n) return n; return clamp(std::regex_search(rest, kBoth) ? *n - 120 : *n); }
        case Kind::Pan: {
            if (std::regex_search(str, kCentre)) return 0;
            if (!std::regex_search(str, m, kPan) || m[2].length() == 0 || !isdigit(uint8_t(m[2].str().back()))) return {};
            char side = m[1].length() ? char(tolower(m[1].str()[0])) : 'r'; return clamp((side == 'l' ? -1 : 1) * std::atoi(m[2].str().c_str()));
        }
        case Kind::Effect: if (plain) for (int b = 1; b < 128; ++b) if (effectID(b) == *plain) return b; return {};
        default: return plain ? std::optional<int>(clamp(*plain)) : plain;
    }
}

// ---------------------------------------------------------------- fields
const std::vector<Group>& programGroups() {
    static const std::vector<Group> g = [] {
        std::vector<Group> o{
            { "common", { num("bendRange", "Pitch bend range", PGM, 4, "ct", -123, 123), flag("mono", "Monophonic", PGM, 3, 0, 1), flag("legato", "Legato play", PGM, 3, 4, 0), flag("porta", "Portamento", PGM, 3, 1, 1),
                num("portaRate", "Portamento rate", PGM, 5, "keysPerSec", 0, 127), flag("attackPorta", "Attack portamento", PGM, 3, 3, 0), flag("globals", "Globals", PGM, 3, 2, 1, "ASR2, LFO2, FUN2 and FUN4 are then shared by all layers.") } },
            { "effect", { f("effect", "Effect", FX, 2, Kind::Effect, 1, 127), num("wetDry", "Wet/dry mix", FX, 3, "percent", 0, 100), src("wetSrc", "Mix source", PGM, 6, Scope::Global), num("wetDepth", "Mix depth", PGM, 7, "percent", -100, 100) } } };
        for (int n : { 1, 2 }) {
            int b = n * 4 + 4; auto s = std::to_string(n);
            o.push_back({ n == 1 ? "fxmodA" : "fxmodB", { list("fxParam" + s, n == 1 ? "Parameter A" : "Parameter B", PGM, b + 3, { std::begin(kFxParams), std::end(kFxParams) }), num("fxAdjust" + s, "Adjust", PGM, b, "plain", -128, 127),
                src("fxSrc" + s, "Source", PGM, b + 1, Scope::Global), num("fxDepth" + s, "Depth", PGM, b + 2, "plain", -128, 127) } });
        }
        return o;
    }();
    return g;
}
const std::vector<Group>& layerGroups() {
    static const std::vector<Group> g = [] {
        auto shifted = [](Field x, int w) { x.shiftWith = w; return x; };
        auto offset = [](Field x, int o) { x.offset = o; return x; };
        auto keymap = [](const char* id, const char* label, int byte, const char* when) { auto x = f(id, label, CAL, byte, Kind::Keymap, 0, 999); x.word = true; x.when = when; return x; };
        std::vector<Group> o{
            { "range", { f("loKey", "Low key", LYR, 4, Kind::Note, 0, 127), f("hiKey", "High key", LYR, 5, Kind::Note, 0, 127), list("loVel", "Low velocity", LYR, 6, kVelocities, 3, 3), list("hiVel", "High velocity", LYR, 6, kVelocitiesDown, 0, 3, true) } },
            { "playing", { list("bendMode", "Pitch bend mode", LYR, 9, { "All", "Off", "Key" }, 0, 2), list("trigger", "Trigger", LYR, 9, { "Normal", "Reverse" }, 7, 1), src("delaySrc", "Delay control", LYR, 12),
                num("minDelay", "Minimum delay", LYR, 13, "delay", 0, 255), num("maxDelay", "Maximum delay", LYR, 14, "delay", 0, 255), flag("opaque", "Opaque", LYR, 9, 3, 1, "Hides layers with a higher number in the same key and velocity range.") } },
            { "enable", { src("enable", "Enable", LYR, 7, Scope::Global), list("enableSense", "Sense", LYR, 9, { "Reverse", "Normal" }, 2, 1), offset(num("enableMin", "Minimum", LYR, 1, "plain", -128, 127), 64), offset(num("enableMax", "Maximum", LYR, 11, "plain", -128, 127), 127) } },
            { "pedals", { flag("susPedal", "Sustain pedal", LYR, 8, 1, 0), flag("sosPedal", "Sostenuto pedal", LYR, 8, 2, 0), flag("frzPedal", "Freeze pedal", LYR, 8, 3, 0), flag("ignRelease", "Ignore release", LYR, 8, 0, 1),
                flag("throughAttack", "Hold through attack", LYR, 8, 4, 1), flag("untilDecay", "Hold until decay", LYR, 8, 5, 1) } },
            { "vtrig", {} },
            { "keymap", { keymap("keymap", "Keymap", 12, ""), flag("stereo", "Stereo", LYR, 9, 5, 1), keymap("keymap2", "Second keymap", 8, "stereo"), shifted(num("transpose", "Transpose", CAL, 2, "semitones", -120, 60), 1),
                num("kmKeyTrack", "Key tracking", CAL, 4, "ctKey", -120, 120), num("kmVelTrack", "Velocity tracking", CAL, 5, "ct", -123, 123), num("timbre", "Timbre shift", CAL, 16, "semitones", -60, 60),
                list("playback", "Playback mode", CAL, 29, { "Normal", "Reverse", "Bidirectional", "Noise" }, 1, 2), src("altSwitch", "Alternative start", CAL, 15) } },
            { "pitch", { shifted(num("coarse", "Coarse", CAL, 18, "semitones", -120, 60), -1), num("fine", "Fine", CAL, 19, "cents", -100, 100), num("fineHz", "Fine Hz", CAL, 31, "fineHz", -60, 60), num("keyTrack", "Key tracking", CAL, 20, "ctKey", -120, 120),
                num("velTrack", "Velocity tracking", CAL, 21, "ct", -123, 123), src("src1", "Source 1", CAL, 22), num("depth", "Depth", CAL, 23, "ct", -123, 123), src("src2", "Source 2", CAL, 27), src("depthCtl", "Depth control", CAL, 24),
                num("minDepth", "Minimum depth", CAL, 25, "ct", -123, 123), num("maxDepth", "Maximum depth", CAL, 26, "ct", -123, 123) } },
            { "crossfade", { src("xfade", "Crossfade", LYR, 15), list("xfadeSense", "Sense", LYR, 9, { "Normal", "Reverse" }, 4, 1) } } };
        for (int n : { 1, 2 }) { auto s = std::to_string(n); o[4].fields.push_back(list("vtrig" + s, "VTRIG" + s + " level", LYR, 10, kVelocities, n * 4 - 4, 3)); o[4].fields.push_back(list("vtrigSense" + s, "Sense", LYR, 10, { "Normal", "Reverse" }, n * 4 - 1, 1)); }
        return o;
    }();
    return g;
}
const Fields& group(const char* id) {
    for (auto* l : { &programGroups(), &layerGroups() }) for (auto& g : *l) if (g.id == id) return g.fields;
    throw Error(std::string("No group ") + id);
}
const Field& field(const char* g, const char* id) { for (auto& x : group(g)) if (x.id == id) return x; throw Error(std::string("No field ") + id); }
const Field& algorithmField() { static const Field x = num("algorithm", "Algorithm", CAL, 30, "plain", 1, 31); return x; }
const Field& ampModeField() { static const Field x = list("ampMode", "Mode", ENVCTL, 2, { "User", "Natural" }, 0, 1); return x; }
const std::vector<Group>& envctlGroups() {
    static const std::vector<Group> g = [] {
        std::vector<Group> o;
        for (auto [id, b] : { std::pair<std::string, int>{ "attack", 3 }, { "decay", 8 }, { "release", 12 } }) {
            bool a = b == 3; auto n = [&](const char* s, const char* l, int at) { return num(id + s, l, ENVCTL, at, "envScale", -43, 43); };
            Group x{ id, { n("Adjust", "Adjust", b), n("Key", "Key tracking", b + 1) } }; if (a) x.fields.push_back(n("Vel", "Velocity tracking", 5));
            x.fields.push_back(src(id + "Src", "Source", ENVCTL, b + (a ? 3 : 2))); x.fields.push_back(n("Depth", "Depth", b + (a ? 4 : 3))); o.push_back(std::move(x));
        }
        return o;
    }();
    return g;
}
const Envelope& envelope(int tag) {
    static const std::map<int, Envelope> all = [] {
        std::map<int, Envelope> m; const char* names[] = { "Att1", "Att2", "Att3", "Dec1", "Rel1", "Rel2", "Rel3" };
        for (int t : { AMPENV, ENV2, ENV3 }) {
            Envelope e; bool amp = t == AMPENV;
            for (int i = 0; i < 7; ++i) {
                std::string n = names[i], s = std::to_string(i); std::optional<Field> level;
                if (!amp || i != 6) level = num("level" + s, n + " level", t, 2 + 2 * i, "percent", amp ? 0 : -100, amp && i > 3 ? 150 : 100);
                e.points.push_back({ n, level, num("time" + s, n + " time", t, 3 + 2 * i, "time", 0, 255) });
            }
            e.loop = list("loop", "Loop", t, 1, { "Off", "Seg 1 forward", "Seg 2 forward", "Seg 3 forward", "", "Seg 1 both ways", "Seg 2 both ways", "Seg 3 both ways" }, 0, 3);
            std::vector<std::string> c{ "Infinite" }; for (int i = 1; i < 32; ++i) c.push_back(std::to_string(i));
            e.count = list("loopCount", "Repeats", t, 1, c, 3, 5); m[t] = std::move(e);
        }
        return m;
    }();
    return all.at(tag);
}
const std::vector<Modulator>& modulators(bool global) {
    static const auto make = [](bool g) {
        Scope sc = g ? Scope::Global : Scope::Layer; std::vector<Modulator> o;
        for (auto [name, tag] : { std::pair{ "ASR1", 16 }, { "ASR2", 17 }, { "LFO1", 20 }, { "LFO2", 21 }, { "FUN1", 24 }, { "FUN2", 25 }, { "FUN3", 26 }, { "FUN4", 27 } }) {
            Modulator m{ (g ? "G" : "") + std::string(name), tag, has(kShared, tag), {} }; if (g && !m.shared) continue;
            if (tag < 20) m.fields = { src("trigger", "Trigger", tag, 2, sc), list("mode", "Mode", tag, 3, { "Normal", "Hold", "Repeat" }, 0, 2), num("delay", "Delay", tag, 4, "time", 0, 249), num("attack", "Attack", tag, 5, "time", 0, 249), num("release", "Release", tag, 7, "time", 0, 249) };
            else if (tag < 24) m.fields = { list("shape", "Shape", tag, 6, toList(std::begin(kLfoShapes), std::end(kLfoShapes))), num("minRate", "Minimum rate", tag, 3, "lfoRate", 0, 184), num("maxRate", "Maximum rate", tag, 4, "lfoRate", 0, 184), src("rateCtl", "Rate control", tag, 2, sc), list("phase", "Phase", tag, 5, { "0°", "90°", "180°", "270°" }) };
            else m.fields = { list("fun", "Function", tag, 1, toList(std::begin(kFuns), std::end(kFuns))), src("a", "Input a", tag, 2, Scope::Fun), src("b", "Input b", tag, 3, Scope::Fun) };
            o.push_back(std::move(m));
        }
        return o;
    };
    static const auto own = make(false), shared = make(true); return global ? shared : own;
}

// ---------------------------------------------------------------- DSP functions
const Function* function(int code) {
    static const std::map<int, Function> all = [] { std::map<int, Function> m; for (auto& r : kFunctions) m[r.code] = { r.code, r.name, r.pages }; return m; }();
    auto i = all.find(code); return i == all.end() ? nullptr : &i->second;
}
std::string functionName(int code) { auto x = function(code); return x ? x->name : code == 0 ? "NONE" : "function " + std::to_string(code); }
std::string pageName(const std::string& p) { for (auto& [a, b] : kPageNames) if (p == a) return b; return p; }
Fields inputFields(int block, const std::string& page) {
    auto p = pageOf(page); if (!p) return {};
    int t = 79 + block; Fields o;
    if (p->freq) o.push_back(with(f("coarse", "Coarse", t, 2, Kind::Freq, p->lo, p->hi), [](Field& x) { x.isSigned = true; }));
    else o.push_back(num(p->coarse ? "coarse" : "adjust", p->coarse ? "Coarse" : "Adjust", t, 2, p->first, p->lo, p->hi));
    if (p->fine) o.push_back(num("fine", "Fine", t, 3, p->fine, page == "LF" ? 0 : -100, page == "LF" ? 255 : 100));
    if (p->fineHz) o.push_back(num("fineHz", "Fine Hz", t, 15, "fineHz", -60, 60));
    o.push_back(num("keyTrack", "Key tracking", t, 4, p->key, -p->keyMax, p->keyMax));
    if (p->start) o.push_back(with(f("keyStart", "Key start", t, 15, Kind::Start, -120, 120), [](Field& x) { x.isSigned = true; }));
    auto v = [&](const char* id, const char* label, int b) { o.push_back(num(id, label, t, b, p->vel, -p->velMax, p->velMax)); };
    v("velTrack", "Velocity tracking", 5); o.push_back(src("src1", "Source 1", t, 6)); v("depth", "Depth", 7); o.push_back(src("src2", "Source 2", t, 11)); o.push_back(src("depthCtl", "Depth control", t, 8));
    v("minDepth", "Minimum depth", 9); v("maxDepth", "Maximum depth", 10); o.push_back(list("pad", "Pad", t, 12, { "0dB", "6dB", "12dB", "18dB" }, 0, 2)); return o;
}
Fields outputFields(int block) {
    int t = 79 + block;
    auto pan = [&](const char* id, const char* label, int b, const char* when) { auto x = f(id, label, t, b, Kind::Pan, -7, 7); x.shift = 4; x.bits = 4; x.isSigned = true; x.when = when; return x; };
    return { list("pair", "Output pair", t, 14, { "A (FX)", "B (dry)", "C (dry)", "D (dry)" }, 3, 2), pan("pan", "Pan", 15, ""), pan("pan2", "Pan of second keymap", 3, "stereo"),
        list("panMode", "Pan mode", t, 15, { "Fixed", "+MIDI", "Auto", "Reverse" }, 2, 2), list("gain", "Gain", t, 14, { "30dB", "24dB", "18dB", "12dB", "6dB", "0dB", "-6dB", "-12dB" }, 0, 3, true) };
}
const std::map<int, std::vector<int>>& algorithm(int n) { return kAlgorithms[n >= 1 && n <= 31 ? n : 0]; }
bool doubleOutput(int a) { return has({ 2, 3, 13, 14, 15, 24, 25, 26, 31 }, a); }
std::vector<Wire> wiring(int a) {
    std::vector<Wire> o; if (a < 1 || a > 31) return o;
    for (const char* p = kWiring[a]; *p; p += p[5] == ' ' ? 6 : 5) o.push_back({ p[0] == 'P' ? 0 : p[0] - '0', p[1], p[2], p[3] - '0', p[4] });
    return o;
}

// ---------------------------------------------------------------- values of a field
namespace {
int readRaw(const Bytes& d, const Field& x) {
    auto b = size_t(x.byte - 1); if (x.word) return d[b] << 8 | d[b + 1];
    int v = d[b] >> x.shift & ((1 << x.bits) - 1); if (x.offset) v = (v + x.offset) & 255;
    int half = 1 << (x.bits - 1); return x.isSigned && v >= half ? v - 2 * half : v;
}
void writeRaw(Bytes& d, const Field& x, int v) {
    auto b = size_t(x.byte - 1); if (x.word) { d[b] = uint8_t(v >> 8); d[b + 1] = uint8_t(v); return; }
    v -= x.offset; int m = (1 << x.bits) - 1; d[b] = uint8_t((d[b] & ~(m << x.shift)) | (v & m) << x.shift);
}
const Field& timbre() { static const Field& x = field("keymap", "timbre"); return x; }
// Transpose and Coarse are stored without Timbre shift, which moves them in opposite directions
int value(const Bytes& d, const Field& x) { int v = readRaw(d, x); return x.shiftWith ? v + x.shiftWith * readRaw(d, timbre()) : v; }
void writeShifted(Bytes& d, const Field& x, int v) { writeRaw(d, x, std::max(-128, std::min(127, v - x.shiftWith * readRaw(d, timbre())))); }

using Segs = std::vector<Segment>;
struct Model {
    Segs head; std::vector<Segs> layers;
    Segs& part(int l) { return l == Global ? head : layers.at(size_t(l)); }
    /** the data of a segment, which is made if it is not there */
    Bytes& data(int layer, int tag) {
        auto& s = part(layer); for (auto& x : s) if (x.tag == tag) return x.data;
        auto& order = layer == Global ? kGlobalOrder : kLayerOrder; auto at = [&](int t) { return std::find(order.begin(), order.end(), t); };
        auto i = std::find_if(s.begin(), s.end(), [&](const Segment& x) { return at(x.tag) > at(tag) && at(x.tag) != order.end(); });
        return s.insert(i, { tag, Bytes(segLen(tag)) })->data;
    }
};
Model split(const Program& p) { Model m; for (auto& s : p.segments) { if (s.tag == LYR) m.layers.emplace_back(); (m.layers.empty() ? m.head : m.layers.back()).push_back(s); } return m; }
Ptr edit(const Ptr& p, const std::function<void(Model&)>& fn) {
    auto why = whyNotEditable(*p); if (!why.empty()) throw Error(why);
    Model m = split(*p); size_t before = m.layers.size(); fn(m);
    if (m.layers.size() != before) m.head[0].data[1] = uint8_t(m.layers.size());
    Segs all = std::move(m.head); for (auto& l : m.layers) for (auto& s : l) all.push_back(std::move(s));
    return p->withSegments(std::move(all));
}
Bytes defaultData(int tag) {
    auto b = [](size_t n, std::initializer_list<std::pair<int, int>> at) { Bytes d(n); for (auto [i, v] : at) d[size_t(i - 1)] = uint8_t(v); return d; };
    switch (tag) { // as in the instrument's own Default Program
        case PGM: return b(15, { { 1, 2 }, { 2, 1 }, { 4, 0x37 }, { 5, 0x40 } });
        case FX: return b(7, { { 2, 1 } });
        case LYR: return b(15, { { 4, 12 }, { 5, 108 }, { 7, 127 }, { 9, 4 } });
        case ASR1: return b(7, { { 2, 0x7f }, { 3, 1 }, { 4, 0x35 }, { 5, 0x35 }, { 7, 0x35 } });
        case ASR2: return b(7, { { 2, 0x7f }, { 3, 2 }, { 4, 0x35 }, { 5, 0x35 }, { 7, 0x35 } });
        case LFO1: case LFO2: return b(7, { { 3, 0x2e }, { 6, 1 } });
        case ENVCTL: return b(15, { { 2, 1 } });
        case AMPENV: return b(15, { { 2, 100 }, { 8, 100 } });
        case CAL: return b(31, { { 1, 127 }, { 4, 43 }, { 13, 1 }, { 24, 1 }, { 30, 1 } });
        case F1: return b(15, { { 1, 62 }, { 8, 1 } });
        case F2: return b(15, { { 8, 1 } });
        case F3: return b(15, { { 1, 40 }, { 8, 1 } });
        case F4: return b(15, { { 1, 1 }, { 2, 6 }, { 5, 20 }, { 8, 1 }, { 14, 4 }, { 15, 4 } });
    }
    return Bytes(segLen(tag));
}
Segs newLayer() { Segs l; for (int t : kLayerOrder) if (!has({ 24, 25, 26, 27, 34, 35 }, t)) l.push_back({ t, defaultData(t) }); return l; }
void checkRoom(const Model& m) { if (m.layers.size() >= size_t(MaxLayers)) throw Error("A program can have 32 layers at most."); }

void putFunction(Model& m, int layer, int alg, int block, int width, int code) {
    auto fn = function(code);
    for (int i = 0; i < width; ++i) {
        int b = block + i; Bytes& d = m.data(layer, 79 + b); auto p = fn && size_t(i) < fn->pages.size() ? pageOf(fn->pages[size_t(i)]) : nullptr;
        uint8_t third = d[2]; std::fill(d.begin() + 1, d.begin() + 13, uint8_t(0));
        if (b == 4 || (b == 3 && doubleOutput(alg))) d[2] = third & 0xf0; else d[14] = 0; // the output settings stay
        if (p) { d[1] = uint8_t(p->initial); d[3] = uint8_t(p->initialKey); d[7] = 1; }
    }
    m.data(layer, 79 + block)[0] = uint8_t(code);
}
template <class Fn> void eachBlock(const std::map<int, std::vector<int>>& t, Fn fn) { for (auto i = t.begin(); i != t.end(); ++i) { auto n = std::next(i); fn(i->first, (n == t.end() ? 5 : n->first) - i->first, i->second); } }
}

std::string whyNotEditable(const Program& p) {
    if (!p.problem.empty()) return "It has data that is not known (" + p.problem + ").";
    if (p.mode() > 2) return "It was made for the K2500 or K2600. This editor changes only K2000 programs.";
    for (auto& s : p.segments) if (!has(kLayerOrder, s.tag) && !has(kGlobalOrder, s.tag)) return "It has parts that are not in K2000 programs.";
    if (p.segments.empty() || p.segments[0].tag != PGM) return "The program data does not start as expected.";
    Model m = split(p); auto check = [](const Segs& l, const std::vector<int>& order, bool& twice, bool& wrong) { std::set<int> seen; for (auto& s : l) { twice = twice || !seen.insert(s.tag).second; wrong = wrong || !has(order, s.tag); } };
    bool twice = false, wrong = false; check(m.head, kGlobalOrder, twice, wrong); for (auto& l : m.layers) check(l, kLayerOrder, twice, wrong);
    if (twice) return "A part of the program is there twice.";
    if (wrong) return "The parts of the program are in an unexpected order.";
    return int(m.layers.size()) != p.layers() ? "The number of layers does not match the program data." : "";
}
static const Segment* findSeg(const Program& p, int layer, int tag) {
    int at = Global; for (auto& s : p.segments) { if (s.tag == LYR) ++at; if (at == layer && s.tag == tag) return &s; }
    return nullptr;
}
Bytes segData(const Program& p, int layer, int tag) { auto s = findSeg(p, layer, tag); return s ? s->data : Bytes(segLen(tag)); }
bool hasSeg(const Program& p, int layer, int tag) { return findSeg(p, layer, tag); }
int get(const Program& p, int layer, const Field& x) { return value(segData(p, layer, x.tag), x); }
std::pair<int, int> limits(const Program& p, int layer, const Field& x) {
    if (!x.shiftWith) return { x.min, x.max };
    int t = x.shiftWith * get(p, layer, timbre()); return { std::max(x.min, t - 128), std::min(x.max, t + 127) };
}
Ptr set(const Ptr& p, int layer, const Field& x, int v) {
    auto [lo, hi] = limits(*p, layer, x); v = std::max(lo, std::min(hi, v)); if (get(*p, layer, x) == v) return p;
    return edit(p, [&](Model& m) {
        Bytes& d = m.data(layer, x.tag);
        if (x.tag == CAL && x.id == "timbre") {
            const Field &a = field("keymap", "transpose"), &b = field("pitch", "coarse"); int va = value(d, a), vb = value(d, b);
            writeRaw(d, x, v); writeShifted(d, a, va); writeShifted(d, b, vb);
        } else if (x.shiftWith) writeShifted(d, x, v); else writeRaw(d, x, v);
        if (x.id == "globals" && v == x.on) for (int t : { 17, 25, 21, 27 }) m.data(Global, t);
    });
}
std::vector<Block> blocks(const Program& p, int layer) {
    std::vector<Block> o;
    eachBlock(algorithm(segData(p, layer, CAL)[29]), [&](int b, int w, const std::vector<int>& choices) {
        Block x{ b, w, segData(p, layer, 79 + b)[0], choices, {} };
        if (auto fn = function(x.code)) for (int i = 0; i < w && i < int(fn->pages.size()); ++i) x.pages.push_back({ b + i, fn->pages[size_t(i)] });
        o.push_back(std::move(x));
    });
    return o;
}
Ptr setFunction(const Ptr& p, int layer, int block, int code) {
    for (auto& b : blocks(*p, layer)) if (b.block == block && b.code != code && has(b.choices, code)) return edit(p, [&](Model& m) { putFunction(m, layer, m.data(layer, CAL)[29], block, b.width, code); });
    return p;
}
Ptr setAlgorithm(const Ptr& p, int layer, int alg) {
    int old = segData(*p, layer, CAL)[29]; if (algorithm(alg).empty() || alg == old) return p;
    return edit(p, [&](Model& m) {
        auto before = blocks(*p, layer); m.data(layer, CAL)[29] = uint8_t(alg);
        m.data(layer, F3); m.data(layer, F4); Bytes &f3 = m.data(layer, F3), &f4 = m.data(layer, F4);
        if (doubleOutput(alg) && !doubleOutput(old)) { f3[13] = f4[13]; f3[14] = f4[14]; f3[2] = f4[2] & 0xf0; }
        eachBlock(algorithm(alg), [&](int b, int w, const std::vector<int>& choices) {
            for (auto& was : before) if (was.block == b && was.width == w && has(choices, was.code)) return; // its inputs are still valid
            putFunction(m, layer, alg, b, w, choices[0]);
        });
    });
}
Ptr newProgram(int id, const std::string& name) {
    Segs l{ { PGM, defaultData(PGM) }, { FX, defaultData(FX) } }; for (auto& s : newLayer()) l.push_back(std::move(s));
    return std::make_shared<Program>(makeHash(id, Program_), name, std::move(l));
}
Ptr addLayer(const Ptr& p) { return edit(p, [](Model& m) { checkRoom(m); m.layers.push_back(newLayer()); }); }
Ptr duplicateLayer(const Ptr& p, int i) { return edit(p, [i](Model& m) { checkRoom(m); Segs c = m.layers.at(size_t(i)); m.layers.insert(m.layers.begin() + i + 1, std::move(c)); }); }
Ptr deleteLayer(const Ptr& p, int i) { return edit(p, [i](Model& m) { if (m.layers.size() < 2) throw Error("A program needs at least one layer."); m.layers.erase(m.layers.begin() + i); }); }
Ptr moveLayer(const Ptr& p, int from, int to) { return edit(p, [=](Model& m) { Segs l = std::move(m.layers.at(size_t(from))); m.layers.erase(m.layers.begin() + from); m.layers.insert(m.layers.begin() + to, std::move(l)); }); }
Ptr takeLayer(const Ptr& p, int i) {
    const Field& g = field("common", "globals"); bool global = get(*p, Global, g) == g.on;
    return edit(p, [&](Model& m) {
        if (global) for (int t : kShared) { Bytes d = segData(*p, Global, t); m.data(i, t) = d; }
        Segs l = std::move(m.layers.at(size_t(i))); m.layers.clear(); m.layers.push_back(std::move(l));
    });
}
Ptr putLayer(const Ptr& p, const Ptr& one) { return edit(p, [&](Model& m) { checkRoom(m); m.layers.push_back(split(*one).layers.at(0)); }); }
}
