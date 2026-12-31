// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
#include "effect_edit.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace kv::effect {
namespace {
using K = Kind;
struct Type { std::string name; std::vector<Field> fields; };
// "Group: Label/kind, Label/kind; Group: ..." in the order of the stored values. A group can come more than once.
const char* const Eq = "Equalizer: Band 1 frequency/f1, Band 1 level/g, Band 2 frequency/f2, Band 2 level/g, Band 3 frequency/f3, Band 3 level/g;";
const char* const Tail4 = "Mixer: EQ level/l, %W level/l, Tap 1 right/l, Tap 1 left/l, Tap 2 level/l, Tap 3 level/l, Tap 4 right/l, Tap 4 left/l";
const std::pair<const char*, std::string> Table[Types] = {
    { "Dry", "" },
    { "Stereo Chorus", "Chorus: Chorus delay/60, LFO speed/s, LFO depth/d; Mixer: Dry level/l, Right level/l, Left level/l" },
    { "Stereo Flange", "Flange: Flange delay/10, LFO speed/s, LFO depth/d, Flange feedback/f; Mixer: Dry level/l, Right level/l, Left level/l" },
    { "Stereo Delay", "Delay: Delay time/750, Delay feedback/f; Mixer: Dry level/l, Right level/l, Left level/l" },
    { "4-Tap Delay", "Delay: Tap 1 delay/1500, Tap 2 delay/1500, Tap 3 delay/1500, Tap 4 delay/1500, Feedback delay/1500, Delay feedback/f; Mixer: Dry level/l, Tap 1 right/l, Tap 1 left/l, Tap 2 right/l, Tap 2 left/l, Tap 3 right/l, Tap 3 left/l, Tap 4 right/l, Tap 4 left/l" },
    { "Ultimate Reverb", "Mixer: Dry level/l, Early level/l, Later level/l; Reverb: Decay time/tu, Room volume/v, High damping/9, Envelopment/9, Later delay/70, Later diffusion/9, Early delay/70, Early diffusion/9" },
    { "Room Simulator", "Reverb: Room size/size, Decay time/tg, Listening position/pos, High damping/9; Mixer: Reverb level/l, Dry level/l" },
    { "Gated Reverb", "Reverb: Pre-delay/80, Envelope/shape, Decay time/tr, Accent delay/a; Mixer: Accent level/l, Dry level/l, Right level/l, Left level/l" },
    { "Reverse Reverb", "Reverb: Pre-delay/80, Reverse time/tr, Accent delay/a; Mixer: Accent level/l, Dry level/l, Right level/l, Left level/l" },
    { "Parametric EQ", std::string(Eq) + "Mixer: EQ level/l" },
    { "Graphic EQ", "Equalizer: 63 Hz/g, 125 Hz/g, 250 Hz/g, 500 Hz/g, 1 kHz/g, 2 kHz/g, 4 kHz/g, 8 kHz/g, 16 kHz/g" },
    { "EQ, Delay", std::string(Eq) + "Delay: Delay source/src, Delay in/l, Delay time/1500, Delay feedback/f; Mixer: Dry level/l, EQ level/l, Delay right/l, Delay left/l" },
    { "EQ, Chorus", std::string(Eq) + "Chorus: Chorus source/src, Chorus delay/60, LFO speed/s, LFO depth/d; Mixer: Dry level/l, EQ level/l, Chorus right/l, Chorus left/l" },
    { "Chorus, Room", "Chorus: Chorus delay/60, LFO speed/s, LFO depth/d; Reverb: Dry to reverb/l, Chorus to reverb/l, Reverb pre-delay/60, High damping/hd, Reverb time/tr2; Mixer: Dry level/l, Chorus right/l, Chorus left/l, Reverb right/l, Reverb left/l" },
    { "Delay, Room", "Delay: Delay time/750, Delay feedback/f; Reverb: Dry to reverb/l, Delay to reverb/l, Reverb pre-delay/60, High damping/hd, Reverb time/tr2; Mixer: Dry level/l, Delay right/l, Delay left/l, Reverb right/l, Reverb left/l" },
    { "Chorus, Hall", "Chorus: Chorus delay/60, LFO speed/s, LFO depth/d; Reverb: Dry to reverb/l, Chorus to reverb/l, Reverb pre-delay/60, High damping/hd, Reverb time/th; Mixer: Dry level/l, Chorus right/l, Chorus left/l, Reverb right/l, Reverb left/l" },
    { "Delay, Hall", "Delay: Delay time/750, Delay feedback/f; Reverb: Dry to reverb/l, Delay to reverb/l, Reverb pre-delay/60, High damping/hd, Reverb time/th; Mixer: Dry level/l, Delay right/l, Delay left/l, Reverb right/l, Reverb left/l" },
    { "EQ, Gated Reverb", "Equalizer: Low-pass frequency/lp; Reverb: Pre-delay/80, Envelope/shape, Decay time/tr, Accent delay/a; Mixer: EQ right/l, EQ left/l, Accent right/l, Accent left/l, Reverb right/l, Reverb left/l" },
    { "EQ, Reverse Reverb", "Equalizer: Low-pass frequency/lp; Reverb: Pre-delay/80, Reverse time/tr, Accent delay/a; Mixer: EQ right/l, EQ left/l, Accent right/l, Accent left/l, Reverb right/l, Reverb left/l" },
    { "EQ, Chorus, Delay", std::string(Eq) + "Chorus: Chorus source/src, Chorus delay/60, LFO speed/s, LFO depth/d; Delay: Delay source/src, EQ or dry to delay/l, Chorus to delay/l, Delay time/1500, Delay feedback/f; Mixer: Dry level/l, EQ level/l, Delay right/l, Delay left/l, Chorus right/l, Chorus left/l" },
    { "EQ, Flange, Delay", std::string(Eq) + "Flange: Flange source/src, Flange delay/10, LFO speed/s, LFO depth/d, Flange feedback/f; Delay: Delay source/src, EQ or dry to delay/l, Flange to delay/l, Delay time/1500, Delay feedback/f; Mixer: EQ level/l, Delay right/l, Delay left/l, Flange right/l, Flange left/l" },
    { "Chorus, Delay, Room", "Chorus: Chorus delay/60, LFO speed/s, LFO depth/d; Delay: Dry to delay/l, Chorus to delay/l, Delay time/750, Delay feedback/f; Reverb: Dry to reverb/l, Chorus to reverb/l, Delay to reverb/l, Reverb pre-delay/60, High damping/hd, Reverb time/tr2; Mixer: Dry level/l, Chorus right/l, Chorus left/l, Delay right/l, Delay left/l, Reverb right/l, Reverb left/l" },
    { "Flange, Delay, Room", "Flange: Flange delay/60, LFO speed/s, LFO depth/d, Flange feedback/f; Delay: Dry to delay/l, Flange to delay/l, Delay time/750, Delay feedback/f; Reverb: Dry to reverb/l, Flange to reverb/l, Delay to reverb/l, Reverb pre-delay/60, High damping/hd, Reverb time/tr2; Mixer: Dry level/l, Flange right/l, Flange left/l, Delay right/l, Delay left/l, Reverb right/l, Reverb left/l" },
    { "Chorus, Delay, Hall", "Chorus: Chorus delay/60, LFO speed/s, LFO depth/d; Delay: Dry to delay/l, Chorus to delay/l, Delay time/750, Delay feedback/f; Reverb: Dry to reverb/l, Chorus to reverb/l, Delay to reverb/l, Reverb pre-delay/60, High damping/hd, Reverb time/th; Mixer: Dry level/l, Chorus right/l, Chorus left/l, Delay right/l, Delay left/l, Reverb right/l, Reverb left/l" },
    { "Flange, Delay, Hall", "Flange: Flange delay/60, LFO speed/s, LFO depth/d, Flange feedback/f; Delay: Dry to delay/l, Flange to delay/l, Delay time/750, Delay feedback/f; Reverb: Dry to reverb/l, Flange to reverb/l, Delay to reverb/l, Reverb pre-delay/60, High damping/hd, Reverb time/th; Mixer: Dry level/l, Flange right/l, Flange left/l, Delay right/l, Delay left/l, Reverb right/l, Reverb left/l" },
    { "EQ, Chorus, 4-Tap", std::string("Equalizer: Low-pass frequency/lp; Chorus: Chorus delay/60, LFO speed/s, LFO depth/d; Delay: EQ to delay/l, Chorus to delay/l, Tap 1 delay/1500, Tap 2 delay/1500, Tap 3 delay/1500, Tap 4 delay/1500, Feedback delay/1500, Delay feedback/f;") + Tail4 },
    { "EQ, Flange, 4-Tap", std::string("Equalizer: Low-pass frequency/lp; Flange: Flange delay/60, LFO speed/s, LFO depth/d, Flange feedback/f; Delay: EQ to delay/l, Flange to delay/l, Tap 1 delay/1500, Tap 2 delay/1500, Tap 3 delay/1500, Tap 4 delay/1500, Feedback delay/1500, Delay feedback/f;") + Tail4 } };
K kindOf(const std::string& s) {
    static const std::pair<const char*, K> k[] = { { "l", K::Level }, { "s", K::Speed }, { "d", K::Depth }, { "9", K::Nine }, { "f", K::Feedback }, { "10", K::Ms10 }, { "60", K::Ms60 }, { "70", K::Ms70 }, { "80", K::Ms80 }, { "750", K::Delay750 }, { "1500", K::Delay1500 }, { "f1", K::Band1 }, { "f2", K::Band2 }, { "f3", K::Band3 }, { "g", K::Gain }, { "lp", K::LowPass }, { "src", K::Source }, { "hd", K::Damping }, { "tr2", K::RoomTime }, { "th", K::HallTime }, { "tu", K::UltimateTime }, { "v", K::Volume }, { "size", K::Size }, { "pos", K::Position }, { "tg", K::GrossTime }, { "shape", K::Shape }, { "tr", K::GateTime }, { "a", K::Accent } };
    for (auto& [n, v] : k) if (s == n) return v;
    throw std::logic_error("effect table: " + s);
}
std::string trim(const std::string& s) { size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' '); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }
std::vector<std::string> split(const std::string& s, char c) { std::vector<std::string> o; size_t a = 0; while (a <= s.size()) { size_t b = std::min(s.find(c, a), s.size()); if (auto t = trim(s.substr(a, b - a)); !t.empty()) o.push_back(t); a = b + 1; } return o; }
const std::array<Type, Types>& table() {
    static const std::array<Type, Types> t = [] {
        std::array<Type, Types> o;
        for (size_t i = 0; i < o.size(); ++i) {
            o[i].name = Table[i].first; std::string s = Table[i].second; if (size_t p = s.find("%W"); p != std::string::npos) s.replace(p, 2, i == 26 ? "Flange" : "Chorus");
            int at = 0;
            for (auto& g : split(s, ';')) { size_t c = g.find(':'); for (auto& f : split(g.substr(c + 1), ',')) { size_t d = f.rfind('/'); o[i].fields.push_back({ g.substr(0, c), trim(f.substr(0, d)), kindOf(f.substr(d + 1)), at++ }); } }
            // the mixer comes last, also where the K2000 stores it first
            std::stable_partition(o[i].fields.begin(), o[i].fields.end(), [](auto& f) { return f.group != "Mixer"; });
        }
        return o;
    }();
    return t;
}
using List = std::vector<double>;
const List Band1{ .10, .14, .20, .28, .40, .56, .80, 1.13, 1.60, 2.26, 3.20, 4.53, 6.40, 9.05, 12.60 },
    Band2{ .10, .12, .16, .20, .25, .31, .40, .50, .63, .80, 1.00, 1.25, 1.60, 2.00, 2.50, 3.20, 4.00, 5.00, 6.40, 8.00, 10.00, 12.80 },
    Band3{ .10, .12, .14, .17, .20, .24, .28, .34, .40, .48, .56, .67, .80, .95, 1.13, 1.35, 1.60, 1.90, 2.26, 2.69, 3.20, 3.80, 4.53, 5.40, 6.40, 7.60, 9.05, 10.80, 12.80 },
    Low{ .10, .48, .57, .67, .80, .95, 1.10, 1.30, 1.60, 1.90, 2.20, 2.60, 3.20, 3.80, 4.50, 5.30, 6.40, 7.60, 9.00, 10, 12, 15, 18 },
    Hall{ 1.00, 1.15, 1.33, 1.53, 1.77, 2.00, 2.35, 2.71, 3.13, 3.61, 4.16, 4.80, 5.54, 6.39, 7.37, 8.50, 9.80, 11.3, 13.0, 15.0, 17.3, 20.0 },
    Ultimate{ 1.0, 1.2, 1.4, 1.6, 1.9, 2.2, 2.5, 2.9, 3.4, 4.0, 4.6, 5.4, 6.3, 7.4, 8.6, 10, 12, 14, 16, 19, 22, 25, 29, 34, 40, 46, 54, 63, 74, 86, 99 };
// the decay of the room simulator, for each size
const List Gross[5] = { { .20, .24, .28, .32, .40, .45, .50, .60, .70, .80, .90, 1.0, 1.3, 1.5, 1.7, 2.0, 2.4, 2.8, 3.2, 3.8, 4.4, 5.0, 5.8, 6.8 },
    { .30, .35, .40, .50, .55, .65, .75, .85, 1.0, 1.2, 1.4, 1.6, 1.9, 2.2, 2.6, 3.0, 3.6, 4.2, 4.8, 5.7, 6.6, 7.5, 8.7, 10.2 },
    { .50, .60, .70, .80, 1.0, 1.1, 1.3, 1.5, 1.7, 2.0, 2.3, 2.7, 3.2, 3.7, 4.3, 5.0, 6.0, 7.0, 8.0, 9.5, 11, 12.5, 14.5, 17 },
    { .70, .80, 1.0, 1.1, 1.3, 1.5, 1.8, 2.0, 2.4, 2.8, 3.2, 3.8, 4.4, 5.2, 6.0, 7.0, 8.4, 9.8, 11.2, 13.3, 15.4, 17.5, 20.3, 23.8 },
    { 1.0, 1.2, 1.4, 1.6, 1.9, 2.2, 2.5, 2.9, 3.4, 4.0, 4.6, 5.4, 6.3, 7.4, 8.6, 10, 12, 14, 16, 19, 22, 25, 29, 34 } };
int delayMs(int v) { return v <= 40 ? v : v <= 112 ? 5 * v - 160 : 10 * v - 720; }
int size(const Plain& o) { return std::clamp(int(o.data[3]), 0, 4); }
const List* listOf(const Plain& o, K k) {
    switch (k) { case K::Band1: return &Band1; case K::Band2: return &Band2; case K::Band3: return &Band3; case K::LowPass: return &Low; case K::HallTime: return &Hall; case K::UltimateTime: return &Ultimate; case K::GrossTime: return &Gross[size(o)]; default: return nullptr; }
}
/** the value in its unit: ms, seconds, kHz, dB or percent */
double real(const Plain& o, K k, int v) {
    if (auto l = listOf(o, k)) return (*l)[size_t(std::clamp(v, 0, int(l->size()) - 1))];
    switch (k) {
        case K::Delay750: case K::Delay1500: return delayMs(v); case K::Feedback: return v >= 10 ? 99 : v * 10; case K::Gain: return v * 2 - 12; case K::Volume: return v / 10.;
        case K::RoomTime: return (v + 1) / 10.; case K::GateTime: return (v + 1) * 50; case K::Accent: return v * 10 - 50; default: return v;
    }
}
std::string dec(double v, int places) { char s[32]; snprintf(s, sizeof s, "%.*f", places, v); return s; }
int start(const Field& f) {
    switch (f.kind) {
        case K::Level: return f.label == "Dry level" ? 0 : f.label.find("Accent") == 0 ? 3 : f.label.find(" to ") != std::string::npos ? 6 : 8;
        case K::Speed: return 10; case K::Depth: return 40; case K::Nine: return 5; case K::Feedback: return 3; case K::Ms10: return 2; case K::Ms60: case K::Ms70: case K::Ms80: return 10;
        case K::Delay750: case K::Delay1500: return f.label == "Tap 1 delay" ? 41 + 11 : f.label == "Tap 2 delay" ? 72 : f.label == "Tap 3 delay" ? 92 : 112; // 100, 200, 300 and 400 ms
        case K::Band1: return 4; case K::Band2: return 10; case K::Band3: return 20; case K::Gain: return 6; case K::LowPass: return 22; case K::Damping: return 1; case K::RoomTime: return 7;
        case K::HallTime: return 6; case K::UltimateTime: return 6; case K::Volume: return 5; case K::Size: return 3; case K::GrossTime: return 8; case K::GateTime: return 5; case K::Accent: return 5; default: return 0;
    }
}
}
const std::string& typeName(int t) { return table()[size_t(std::clamp(t, 1, Types) - 1)].name; }
const std::vector<Field>& fields(int t) { return table()[size_t(std::clamp(t, 1, Types) - 1)].fields; }
std::string whyNotEditable(const Object& o) {
    auto p = dynamic_cast<const Plain*>(&o); if (!p || o.type() != Effect_) return "This is not an effect of the K2000.";
    if (p->data.size() < 2 + 2 * Values) return "The data of this effect is not complete.";
    int t = type(*p); if (t < 1 || t > Types) return "K2VAST does not know this type of effect.";
    return "";
}
int type(const Plain& o) { return o.data[0] << 8 | o.data[1]; }
int get(const Plain& o, const Field& f) { size_t i = size_t(2 + 2 * f.index); return o.data[i] << 8 | o.data[i + 1]; }
int maximum(const Field& f) {
    switch (f.kind) {
        case K::Level: case K::Feedback: case K::Ms10: case K::Accent: return 10; case K::Speed: return 65; case K::Depth: return 99; case K::Nine: case K::Volume: return 9; case K::Ms60: return 60; case K::Ms70: return 70; case K::Ms80: return 80;
        case K::Delay750: return 147; case K::Delay1500: return 222; case K::Band1: return int(Band1.size()) - 1; case K::Band2: return int(Band2.size()) - 1; case K::Band3: return int(Band3.size()) - 1; case K::Gain: return 12; case K::LowPass: return int(Low.size()) - 1;
        case K::Source: case K::Shape: return 1; case K::Damping: case K::Position: return 2; case K::RoomTime: case K::GateTime: return 11; case K::HallTime: return int(Hall.size()) - 1; case K::UltimateTime: return int(Ultimate.size()) - 1; case K::Size: return 4; case K::GrossTime: return 23;
    }
    return 0;
}
Ptr set(const Ptr& o, const Field& f, int v) {
    v = std::clamp(v, 0, maximum(f)); if (v == get(*o, f)) return o;
    auto n = std::static_pointer_cast<Plain>(o->clone()); size_t i = size_t(2 + 2 * f.index); n->data[i] = uint8_t(v >> 8); n->data[i + 1] = uint8_t(v); return n;
}
Ptr setType(const Ptr& o, int t) {
    t = std::clamp(t, 1, Types); if (t == type(*o)) return o;
    auto n = std::static_pointer_cast<Plain>(o->clone()); std::fill(n->data.begin(), n->data.end(), uint8_t(0)); n->data[1] = uint8_t(t);
    for (auto& f : fields(t)) {
        int v = start(f); for (auto& g : fields(type(*o))) if (g.group == f.group && g.label == f.label && (g.kind == f.kind || (f.kind != K::GrossTime && g.kind != K::GrossTime && real(*o, g.kind, 1) == real(*o, f.kind, 1)))) v = get(*o, g);
        n->data[size_t(3 + 2 * f.index)] = uint8_t(std::min(v, maximum(f)));
    }
    return n;
}
std::string text(const Plain& o, const Field& f, int v) {
    static const char* const sizes[] = { "Studio", "Chamber", "Club", "Hall", "Arena" }; static const char* const places[] = { "Front", "Middle", "Back" }; static const char* const damp[] = { "Warm", "Soft", "Bright" };
    v = std::max(v, 0); double r = real(o, f.kind, v);
    switch (f.kind) {
        case K::Size: return sizes[std::min(v, 4)]; case K::Position: return places[std::min(v, 2)]; case K::Damping: return damp[std::min(v, 2)]; case K::Source: return v ? "Dry" : "EQ"; case K::Shape: return v ? "Decaying" : "Flat";
        case K::Ms10: case K::Ms60: case K::Ms70: case K::Ms80: case K::Delay750: case K::Delay1500: case K::GateTime: case K::Accent: return dec(r, 0) + "ms";
        case K::Feedback: return dec(r, 0) + "%"; case K::Gain: return dec(r, 0) + "dB"; case K::Volume: return dec(r, 1);
        case K::Band1: case K::Band2: case K::Band3: case K::LowPass: return dec(r, 2) + "kHz";
        case K::RoomTime: case K::UltimateTime: return dec(r, 1) + "s"; case K::HallTime: case K::GrossTime: return dec(r, 2) + "s";
        default: return std::to_string(v);
    }
}
std::optional<int> parse(const Plain& o, const Field& f, const std::string& s) {
    std::string t; for (char c : s) t += c == ',' ? '.' : char(tolower(uint8_t(c)));
    if (f.list()) { t = trim(t); for (int v = 0; v <= maximum(f); ++v) { auto n = text(o, f, v); for (auto& c : n) c = char(tolower(uint8_t(c))); if (!t.empty() && n.compare(0, t.size(), t) == 0) return v; } return {}; }
    size_t i = t.find_first_of("0123456789"); if (i == std::string::npos) return {}; if (i && t[i - 1] == '.') --i; if (i && t[i - 1] == '-') --i;
    double x = std::strtod(t.c_str() + i, nullptr); auto unit = [&](const char* u) { return t.find(u, i) != std::string::npos; };
    bool ms = f.kind == K::Delay750 || f.kind == K::Delay1500 || f.kind == K::GateTime || f.kind == K::Accent || f.kind == K::Ms10 || f.kind == K::Ms60 || f.kind == K::Ms70 || f.kind == K::Ms80, sec = f.kind == K::RoomTime || f.kind == K::HallTime || f.kind == K::UltimateTime || f.kind == K::GrossTime, khz = f.kind == K::Band1 || f.kind == K::Band2 || f.kind == K::Band3 || f.kind == K::LowPass;
    if (ms && unit("s") && !unit("ms")) x *= 1000;
    if (sec && unit("ms")) x /= 1000;
    if (khz && !unit("k") && (unit("hz") || x > 20)) x /= 1000;
    int best = 0; for (int v = 1; v <= maximum(f); ++v) if (std::abs(real(o, f.kind, v) - x) < std::abs(real(o, f.kind, best) - x) - 1e-9) best = v;
    return best;
}
Ptr newEffect(int hash, const std::string& name, int t) { auto o = std::make_shared<Plain>(hash, name, Bytes(2 + 2 * Values)); o->data[1] = 1; return setType(o, t); }
}
