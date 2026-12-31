// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
// Port of KurzFiler's krz-core.js. See krz.h.
#include "krz.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

namespace kv {
namespace {
int i8(int x) { return int8_t(x & 255); }
int i16(int x) { return int16_t(x & 0xffff); }

struct Reader {
    const uint8_t* d; size_t n; size_t pos = 0;
    void need(size_t c) const { if (pos + c > n) throw Error("Unexpected end of file"); }
    int u8() { need(1); return d[pos++]; }
    int s8() { return i8(u8()); }
    int u16() { need(2); int v = d[pos] << 8 | d[pos + 1]; pos += 2; return v; }
    int s16() { return i16(u16()); }
    int32_t s32() { need(4); uint32_t v = uint32_t(d[pos]) << 24 | uint32_t(d[pos + 1]) << 16 | uint32_t(d[pos + 2]) << 8 | d[pos + 3]; pos += 4; return int32_t(v); }
    Bytes bytes(size_t c) { need(c); Bytes b(d + pos, d + pos + c); pos += c; return b; }
};
struct Writer {
    Bytes b;
    void u8(int v) { b.push_back(uint8_t(v)); }
    void u16(int v) { u8(v >> 8); u8(v); }
    void s32(int64_t v) { auto x = uint32_t(v); u16(int(x >> 16)); u16(int(x & 0xffff)); }
    void set32(size_t at, int64_t v) { auto x = uint32_t(v); for (int i = 0; i < 4; ++i) b[at + size_t(i)] = uint8_t(x >> (24 - 8 * i)); }
    void bytes(const uint8_t* p, size_t n) { b.insert(b.end(), p, p + n); }
    void bytes(const Bytes& x) { b.insert(b.end(), x.begin(), x.end()); }
};
std::vector<int> sorted(const std::set<int>& s) { return { s.begin(), s.end() }; }
int linked(const Links& m, int h, int same) { auto i = m.find(h); return i == m.end() ? same : hashID(i->second); }
}

// ---------------------------------------------------------------- numbers and names
int hashType(int h) { return h & 0x8000 ? (h & 0xffff) >> 10 : h >> 8; }
int hashID(int h) {
    if (h & 0x8000) return h & 1023;
    int t = hashType(h), s = h & 255;
    if (t == Effect_) return s < 38 ? s : (s - 8) % 10 + 10 * ((s - 28) - (s - 8) % 10);
    if (t == Song_ || t == QABank_) return 1023 & ((s - 16) % 20 + 5 * ((s - 56) - (s - 16) % 20));
    return s;
}
std::optional<int> hashFor(int id, int type) {
    if (type >= 32 && type < 64) return id >= 1 && id <= 999 ? std::optional<int>(makeHash(id, type)) : std::nullopt;
    for (int b = 1; b < 256; ++b) if (hashID(type << 8 | b) == id) return type << 8 | b;
    return std::nullopt;
}
const char* typeName(int h) {
    switch (hashType(h)) {
        case Program_: return "Program"; case Keymap_: return "Keymap"; case Sample_: return "Sample";
        case Setup_: case SetupK25_: return "Setup"; case Studio_: return "Studio";
        case QABank_: return "QA Bank"; case Song_: return "Song"; case Effect_: return "Effect";
    }
    return "Object";
}
std::string noteName(int n) {
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (n < 0) n += 256;
    return names[n % 12] + std::to_string(n / 12 - 1);
}
std::optional<int> parseNote(const std::string& text) {
    std::string s;
    for (char c : text) if (!isspace(uint8_t(c)) || !s.empty()) s += char(toupper(uint8_t(c)));
    while (!s.empty() && isspace(uint8_t(s.back()))) s.pop_back();
    auto number = [](const std::string& t) -> std::optional<int> {
        size_t i = !t.empty() && (t[0] == '+' || t[0] == '-');
        if (i == t.size() || t.size() > 6) return {};
        for (size_t k = i; k < t.size(); ++k) if (!isdigit(uint8_t(t[k]))) return {};
        int v = std::stoi(t); return v < -128 || v > 127 ? std::nullopt : std::optional<int>(v);
    };
    std::optional<int> v;
    if (!s.empty() && s[0] >= 'A' && s[0] <= 'G') {
        static const int steps[] = { 9, 11, 0, 2, 4, 5, 7 };
        int b = steps[s[0] - 'A']; size_t at = 1;
        if (s.size() < 2) return {};
        if (s[1] == '#') { ++b; at = 2; } else if (s[1] == 'B' && s.size() > 2) { --b; at = 2; }
        auto o = number(s.substr(at)); if (!o) return {};
        v = i8(b + *o * 12 + 12);
    } else v = number(s);
    return v && *v >= 0 ? v : std::nullopt;
}
std::string cleanName(const std::string& s) {
    // Latin letters with accents lose the accent; any other character becomes "_"
    static const char* from = "ÀÁÂÃÄÅàáâãäåÇçÈÉÊËèéêëÌÍÎÏìíîïÑñÒÓÔÕÖòóôõöÙÚÛÜùúûüÝýÿ";
    static const char* to = "AAAAAAaaaaaaCcEEEEeeeeIIIIiiiiNnOOOOOoooooUUUUuuuuYyy";
    static const std::map<std::string, char> plain = [] { std::map<std::string, char> m; for (int i = 0; to[i]; ++i) m[std::string(from + 2 * i, 2)] = to[i]; return m; }();
    std::string out;
    for (size_t i = 0; i < s.size();) {
        auto c = uint8_t(s[i]); size_t n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
        if (n == 1) out += c >= 32 && c < 127 ? char(c) : '_';
        else { auto f = plain.find(s.substr(i, n)); out += f == plain.end() ? '_' : f->second; }
        i += n;
    }
    return out;
}

// ---------------------------------------------------------------- setups
std::string Setup::problem() const {
    if (data.size() < size_t(Size)) return "the data is too short";
    bool ok = data[0] == 15;
    for (int z = 0; z < Zones; ++z) ok = ok && data[size_t(Head + z * Zone)] == 3 + z;
    return ok ? "" : "the data does not start as expected";
}
int Setup::programID(int z) const { auto at = size_t(Head + z * Zone + 2); return data[at] << 8 | data[at + 1]; }
int Setup::ownProgram(int z) const { return (data[size_t(Head + z * Zone + 6)] & 3) == 1 ? 0 : programID(z); }
bool Setup::zoneOn(int z) const { return (data[size_t(Head + z * Zone + 6)] & 3) != 3; }
std::shared_ptr<const QuickBank> QuickBank::make(int hash, const std::string& name) { auto o = std::make_shared<QuickBank>(hash, name, Bytes(Size)); o->data[3] = Entries; o->data[5] = 2; return o; }
bool QuickBank::known() const { return data.size() == Size && data[2] == 0 && data[3] == Entries && data[4] == 0 && data[5] == 2; }
int QuickBank::entry(int i) const { if (!known() || i < 0 || i >= Entries) return 0; auto at = size_t(6 + 2 * i); int h = data[at] << 8 | data[at + 1]; return (hashType(h) == Program_ || hashType(h) == Setup_) && hashID(h) ? h : 0; }
std::shared_ptr<const QuickBank> QuickBank::withEntry(int i, int h) const { auto o = std::make_shared<QuickBank>(*this); if (known() && i >= 0 && i < Entries) { auto at = size_t(6 + 2 * i); o->data[at] = uint8_t(h >> 8); o->data[at + 1] = uint8_t(h); } return o; }
std::vector<int> QuickBank::dependants() const { std::set<int> s; for (int i = 0; i < Entries; ++i) if (int h = entry(i)) s.insert(h); return sorted(s); }
ObjectPtr QuickBank::withLinks(const Links& m) const { std::shared_ptr<const QuickBank> o; for (int i = 0; i < Entries; ++i) if (auto x = m.find(entry(i)); entry(i) && x != m.end() && x->second != entry(i)) o = (o ? *o : *this).withEntry(i, x->second); return o; }
std::vector<int> Setup::dependants() const {
    std::set<int> s; if (!problem().empty()) return {};
    for (int z = 0; z < Zones; ++z) if (int id = ownProgram(z); id > 0 && id < 1000) s.insert(makeHash(id, Program_));
    return sorted(s);
}
ObjectPtr Setup::withLinks(const Links& m) const {
    if (!problem().empty()) return nullptr;
    Bytes d = data; bool changed = false;
    for (int z = 0; z < Zones; ++z) {
        int own = ownProgram(z); auto i = m.find(makeHash(own & 1023, Program_));
        if (!own || i == m.end()) continue;
        auto at = size_t(Head + z * Zone + 2); int id = hashID(i->second);
        d[at] = uint8_t(id >> 8); d[at + 1] = uint8_t(id); changed = true;
    }
    return changed ? withData(std::move(d)) : nullptr;
}
std::string Setup::description() const {
    if (!problem().empty()) return {};
    std::string s; int n = 0;
    for (int z = 0; z < Zones; ++z) if (zoneOn(z)) { s += (n++ ? ", " : "") + (programID(z) ? std::to_string(programID(z)) : std::string("none")); }
    return n ? (n == 1 ? "Program " : "Programs ") + s : "All zones off";
}

// ---------------------------------------------------------------- programs
int segmentLength(int tag) {
    if (tag == 8 || tag == 9) return 15;
    if (tag == 15) return 7;
    switch (tag & 0xf8) {
        case 24: return 3;
        case 16: case 20: case 104: return 7;
        case 32: case 80: return 15;
        case 64: case 120: return 31;
    }
    return 0;
}
Program::Program(int h, std::string n, Bytes raw) : Object(h, std::move(n)), raw_(std::move(raw)) {
    const Bytes& r = *raw_; size_t p = 0;
    while (p < r.size() && r[p]) {
        int tag = r[p]; auto len = size_t(segmentLength(tag));
        if (!len) { problem = "unknown segment " + std::to_string(tag); break; } // nothing after it can be trusted
        if (p + 1 + len > r.size()) { problem = "incomplete segment " + std::to_string(tag); break; }
        segments.push_back({ tag, Bytes(r.begin() + long(p) + 1, r.begin() + long(p + 1 + len)) });
        p += 1 + len;
    }
    if (problem.empty() && std::any_of(r.begin() + long(p), r.end(), [](uint8_t b) { return b != 0; })) tail_.assign(r.begin() + long(p), r.end());
}
std::shared_ptr<const Program> Program::withSegments(std::vector<Segment> s) const {
    if (!problem.empty()) throw Error("This program has data that is not understood (" + problem + "), so it cannot be changed.");
    auto p = std::make_shared<Program>(hash, name, std::move(s)); p->tail_ = tail_; return p;
}
Bytes Program::body() const {
    if (raw_) return *raw_;
    Writer w; for (auto& s : segments) { w.u8(s.tag); w.bytes(s.data); }
    w.bytes(tail_); return w.b;
}
static const Segment* find(const std::vector<Segment>& l, int tag) { for (auto& s : l) if (s.tag == tag) return &s; return nullptr; }
int Program::mode() const { auto s = find(segments, 8); return s ? i8(s->data[0]) : 0; }
int Program::layers() const { auto s = find(segments, 8); return s ? i8(s->data[1]) : 0; }
std::vector<int> Program::keymapIDs() const {
    std::vector<int> out;
    for (auto& s : segments) if (s.tag == 64) for (size_t at : { 7u, 11u }) out.push_back(i16(s.data[at] << 8 | s.data[at + 1]));
    return out;
}
std::vector<int> Program::dependants() const {
    std::set<int> s; for (int k : keymapIDs()) if (k) s.insert(makeHash(k & 0xffff, Keymap_));
    return sorted(s);
}
ObjectPtr Program::withLinks(const Links& m) const {
    if (!problem.empty()) return nullptr;
    auto l = segments; bool changed = false;
    for (auto& s : l) if (s.tag == 64) for (size_t at : { 7u, 11u }) {
        auto i = m.find(makeHash(s.data[at] << 8 | s.data[at + 1], Keymap_)); if (i == m.end()) continue;
        int id = hashID(i->second); s.data[at] = uint8_t(id >> 8); s.data[at + 1] = uint8_t(id); changed = true;
    }
    return changed ? withSegments(std::move(l)) : nullptr;
}
std::string Program::description() const {
    std::string s = std::to_string(layers()) + (layers() == 1 ? " Layer" : " Layers");
    return s + (mode() == 3 ? " · requires K2500" : mode() == 4 ? " · requires KDFX" : "");
}
std::shared_ptr<const Program> Program::stripped(int target) const {
    if (mode() <= target || !problem.empty()) return nullptr;
    std::vector<Segment> l;
    for (auto s : segments) {
        if (s.tag == 8) s.data[0] = uint8_t(target);
        else if ((target == 2 && s.tag == 39) || (s.tag & 96) == 96) continue;
        l.push_back(std::move(s));
    }
    return withSegments(std::move(l));
}
std::shared_ptr<const Program> makeProgram(int hash, const std::string& name, int keymapID, bool stereo) {
    std::vector<Segment> l;
    auto seg = [&](int tag, std::initializer_list<std::pair<int, int>> at) { Segment s{ tag, Bytes(size_t(segmentLength(tag))) }; for (auto [i, v] : at) s.data[size_t(i)] = uint8_t(v); l.push_back(std::move(s)); };
    seg(8, { { 0, 2 }, { 1, 1 }, { 3, 0x37 }, { 4, 64 } });
    seg(9, { { 1, 0x18 }, { 4, 0x7f }, { 6, 0x7f }, { 8, stereo ? 0x24 : 4 } });
    seg(32, {}); seg(33, { { 1, 100 }, { 7, 100 } });
    seg(64, { { 0, 0x7f }, { 3, 0x2b }, { 29, 1 }, { 7, keymapID >> 8 }, { 8, keymapID }, { 11, keymapID >> 8 }, { 12, keymapID } });
    seg(80, { { 0, 62 } }); seg(81, { { 0, 60 } }); seg(82, { { 0, 60 } });
    seg(83, { { 0, 1 }, { 2, 0x70 }, { 13, 4 }, { 14, stereo ? 0x90 : 0 } });
    return std::make_shared<Program>(hash, name, std::move(l));
}

// ---------------------------------------------------------------- keymaps
int Keymap::methodSize(int m) { return (m & 16 ? 2 : m & 8 ? 1 : 0) + (m & 4 ? 1 : 0) + (m & 2 ? 2 : 0) + (m & 1); }
std::shared_ptr<Keymap> Keymap::parse(int hash, const std::string& name, const Bytes& body) {
    auto k = std::make_shared<Keymap>(hash, name); Reader r{ body.data(), body.size() };
    k->sampleID = r.s16(); k->method = r.s16(); k->basePitch = r.s16(); k->centsPerEntry = r.s16(); k->entriesPerVel = r.s16(); k->entrySizeField = r.s16();
    int lev[8]; for (int j = 0; j < 8; ++j) lev[j] = r.s16() - (8 - j) * 2;
    int m = k->method, n = k->entriesPerVel + 1, lsize = n * methodSize(m), count = 1, most = *std::max_element(lev, lev + 8);
    if (n < 0) throw Error("The keymap has a form that is not known.");
    if (lsize > 0 && (most % lsize || most < 0 || most / lsize > 7)) { for (int j = 1; j < 8; ++j) if (lev[j] != lev[j - 1]) ++count; } // as the original KurzFiler
    else if (lsize > 0) count = most / lsize + 1;
    for (int c = 0; c < count; ++c) {
        auto& l = k->maps.emplace_back();
        for (int i = 0; i < n; ++i) {
            KeymapEntry e;
            if (m & 16) e.tuning = r.s16(); else if (m & 8) e.tuning = r.s8();
            if (m & 4) e.vol = r.s8();
            if (m & 2) e.sid = r.s16();
            if (m & 1) e.ss = r.s8();
            l.push_back(e);
        }
    }
    for (size_t j = 0; j < 8; ++j) k->velocity[j] = lsize > 0 ? std::min(count - 1, std::max(0, jsRound(double(lev[j]) / lsize))) : 0;
    k->raw = body; return k;
}
Bytes Keymap::body() const {
    if (raw) return *raw;
    Writer w; int m = method, es = methodSize(m), lsize = (entriesPerVel + 1) * es;
    for (int v : { sampleID, m, basePitch, centsPerEntry, entriesPerVel, es }) w.u16(v);
    for (int j = 0; j < 8; ++j) w.u16((8 - j) * 2 + velocity[size_t(j)] * lsize);
    for (auto& l : maps) for (auto& e : l) {
        if (m & 16) w.u16(e.tuning); else if (m & 8) w.u8(e.tuning);
        if (m & 4) w.u8(e.vol);
        if (m & 2) w.u16(e.sid);
        if (m & 1) w.u8(e.ss);
    }
    return w.b;
}
std::vector<int> Keymap::dependants() const {
    std::set<int> s;
    if (!perEntrySamples()) { if (sampleID) s.insert(makeHash(sampleID & 1023, Sample_)); }
    else for (auto& l : maps) for (auto& e : l) if (e.sid) s.insert(makeHash(e.sid & 1023, Sample_));
    return sorted(s);
}
ObjectPtr Keymap::withLinks(const Links& m) const {
    auto conv = [&](int sid) { return linked(m, makeHash(sid & 1023, Sample_), sid); };
    auto k = std::make_shared<Keymap>(*this); bool changed = false;
    if (!perEntrySamples()) { k->sampleID = conv(sampleID); changed = k->sampleID != sampleID; }
    else for (auto& l : k->maps) for (auto& e : l) if (e.sid) { int n = conv(e.sid); changed = changed || n != e.sid; e.sid = n; }
    if (!changed) return nullptr;
    k->raw.reset(); return k;
}
std::string Keymap::description() const { return std::to_string(maps.size()) + (maps.size() == 1 ? " Velocity Level" : " Velocity Levels"); }

// ---------------------------------------------------------------- samples
void SoundHeader::setRootKey(int r) {
    rootKey = r;
    maxPitch = i16(int(std::ceil(1200.0 * std::log(96000.0 / 1000000000 * period) / std::log(2.0)) + 100 * r - 1200));
}
Bytes Sample::defaultEnvelopes() { Writer w; for (int k = 0; k < 2; ++k) for (int v : { -1, 1, 0, 0, -1600, 0 }) w.u16(v); return w.b; }
std::shared_ptr<Sample> Sample::parse(int hash, const std::string& name, const Bytes& body, std::vector<std::string>& warnings) {
    auto s = std::make_shared<Sample>(hash, name); Reader r{ body.data(), body.size() };
    s->baseID = r.s16(); int count = r.s16(); r.s16(); s->flags = r.s8(); s->ks1 = r.s8(); s->copyID = r.s16(); s->ks2 = r.s16();
    for (int n = 0; n <= count; ++n) {
        SoundHeader h;
        h.rootKey = r.s8(); h.flags = r.u8(); h.volumeAdjust = r.s8(); h.altVolumeAdjust = r.s8(); h.maxPitch = r.s16(); h.offsetToName = r.s16();
        h.start = r.s32(); h.alt = r.s32(); h.loop = r.s32(); h.end = r.s32(); h.envelope = r.s16(); h.altEnvelope = r.s16(); h.period = r.s32();
        if (h.period < 1) { h.period = 22675; h.setRootKey(h.rootKey); warnings.push_back("Bad sampling frequency reset to 44100 Hz."); }
        if (h.start > h.end) { h.start = 0; warnings.push_back("Bad sample start reset to 0."); }
        if (h.loop > h.end) { h.loop = 0; warnings.push_back("Bad sample loop start reset to 0."); }
        if (h.end < 0) { h.end = 0; warnings.push_back("Bad sample end reset to 0."); }
        s->headers.push_back(std::move(h));
    }
    s->tail.assign(body.begin() + long(r.pos), body.end()); s->recalcEnvelopes = false;
    return s;
}
std::vector<int> Sample::soundIndexes() const { std::vector<int> o; for (int i = 0; i < int(headers.size()); i += stereo() ? 2 : 1) o.push_back(i); return o; }
int64_t Sample::ramSize() const { int64_t n = 0; for (auto& h : headers) n += h.ramSize(); return n; }
Bytes Sample::bodyWith(const std::vector<int64_t>* offsets) const {
    Writer w; int H = int(headers.size());
    w.u16(baseID); w.u16(H - 1); w.u16(8); w.u8(flags); w.u8(ks1); w.u16(copyID); w.u16(ks2);
    for (int n = 0; n < H; ++n) {
        auto& h = headers[size_t(n)]; int64_t st = h.start, alt = h.alt, loop = h.loop, end = h.end;
        if (h.needsLoad()) { int64_t o = offsets ? (*offsets)[size_t(n)] : 0, a = alt - st; if (a > end - st) a = 0; end += o - st; loop += o - st; alt = a + o; st = o; }
        w.u8(h.rootKey); w.u8(h.flags); w.u8(h.volumeAdjust); w.u8(h.altVolumeAdjust); w.u16(h.maxPitch); w.u16(h.offsetToName);
        for (int64_t v : { st, alt, loop, end }) w.s32(v);
        int env = H * 32 - 32 - 32 * n;
        w.u16(recalcEnvelopes ? env + 8 : h.envelope); w.u16(recalcEnvelopes ? env + 6 : h.altEnvelope); w.s32(h.period);
    }
    w.bytes(tail); return w.b;
}
std::string Sample::description() const {
    std::string s = multiRoot() ? "MultiRoot" : headers.empty() ? "" : noteName(headers[0].rootKey);
    return s + (stereo() ? " Stereo" : " Mono") + " · " + std::to_string(ramSize() / 1024) + " KB";
}

// ---------------------------------------------------------------- files
ObjectPtr makeObject(int hash, const std::string& name, const Bytes& body, std::vector<std::string>& warnings) {
    switch (hashType(hash)) {
        case Sample_: return Sample::parse(hash, name, body, warnings);
        case Keymap_: return Keymap::parse(hash, name, body);
        case Program_: {
            auto p = std::make_shared<Program>(hash, name, body);
            if (!p->problem.empty()) warnings.push_back("Program " + std::to_string(p->id()) + " \"" + name + "\" has data that K2VAST does not know (" + p->problem + "). It is kept unchanged, and its keymap numbers are not updated.");
            return p;
        }
        case Setup_: {
            auto s = std::make_shared<Setup>(hash, name, body); auto why = s->problem();
            if (!why.empty()) warnings.push_back("Setup " + std::to_string(s->id()) + " \"" + name + "\" has data that K2VAST does not know (" + why + "). It is kept unchanged.");
            return s;
        }
    }
    if (hashType(hash) == QABank_) return std::make_shared<QuickBank>(hash, name, body);
    return std::make_shared<Plain>(hash, name, body);
}
static ObjectPtr parseObject(Reader& r, std::vector<std::string>& warnings) {
    size_t start = r.pos; int hash = r.u16(), size = r.u16(), ofs = r.u16();
    if (ofs < 2) throw Error("Corrupt object at byte " + std::to_string(start));
    Bytes nb = r.bytes(size_t(ofs - 2)); std::string name;
    for (uint8_t b : nb) { if (!b) break; name += char(b); }
    if (size - ofs - 4 < 0) throw Error("Corrupt object at byte " + std::to_string(start));
    return makeObject(hash, name, r.bytes(size_t(size - ofs - 4)), warnings);
}
KrzFile readFile(const uint8_t* data, size_t size, bool objectsOnly) {
    if (size < 36 || std::string(data, data + 4) != "PRAM") throw Error("Not a K2x00 file (the file does not start with \"PRAM\").");
    KrzFile f; auto& warnings = f.warnings; Reader r{ data, size, 4 };
    f.soundStart = r.s32(); r.pos += 24;
    int64_t block = r.s32(); size_t pos = r.pos;
    while (block < 0) {
        Reader sub{ data, std::min(size, size_t(int64_t(pos) - 4 - block)) };
        // Some files have all objects in one block: the next one starts at the next even position.
        for (size_t at = pos;;) {
            sub.pos = at; auto o = parseObject(sub, warnings);
            if (!f.objects.emplace(o->hash, o).second) warnings.push_back("Duplicate object " + std::string(typeName(o->hash)) + " " + std::to_string(o->id()) + " ignored.");
            at = pos + ((sub.pos - pos + 1) & ~size_t(1));
            if (sub.n < at + 10) break;
            const uint8_t* p = data + at; int h = p[0] << 8 | p[1], sz = p[2] << 8 | p[3], ofs = p[4] << 8 | p[5];
            if (!h || ofs < 2 || sz < ofs + 4 || at + size_t(sz) > sub.n) {
                if (std::any_of(p, data + sub.n, [](uint8_t b) { return b != 0; })) warnings.push_back("There is unknown data after " + std::string(typeName(o->hash)) + " " + std::to_string(o->id()) + " \"" + o->name + "\". K2VAST does not read or save it.");
                break;
            }
        }
        r.pos = size_t(int64_t(pos) - block - 4); block = r.s32(); pos = r.pos;
    }
    if (!objectsOnly) for (auto& [h0, o] : f.objects) {
        auto old = as<Sample>(o); if (!old) continue;
        auto s = std::make_shared<Sample>(*old);
        for (auto& h : s->headers) {
            if (!h.needsLoad()) continue;
            int64_t from = f.soundStart + int64_t(h.start) * 2, len = h.frames() * 2;
            if (from < 0 || from + len > int64_t(size)) {
                int64_t avail = std::max<int64_t>(1, int64_t(std::floor((double(size) - double(from)) / 2)));
                warnings.push_back("Sample data of \"" + s->name + "\" is incomplete (file truncated?). It was shortened.");
                if (avail > int64_t(size)) avail = 1;
                Bytes d(size_t(avail * 2));
                if (from >= 0 && from < int64_t(size)) std::copy(data + from, data + std::min(int64_t(size), from + avail * 2), d.begin());
                h.sound = Sound::of(std::move(d)); h.end = int32_t(h.start + avail - 1); if (h.loop > h.end) h.loop = h.end;
            } else h.sound = Sound::of(Bytes(data + from, data + from + len));
            int32_t st = h.start; h.end -= st; h.loop -= st; h.alt -= st; h.start = 0; if (h.alt > h.end) h.alt = 0;
        }
        o = s;
    }
    std::vector<std::string> once; for (auto& w : warnings) if (std::find(once.begin(), once.end(), w) == once.end()) once.push_back(w);
    warnings = std::move(once); return f;
}
Bytes serialize(const Object& o, int nameMax, const Bytes* given) {
    std::string name = nameMax && int(o.name.size()) > nameMax ? o.name.substr(0, size_t(nameMax)) : o.name;
    Bytes own; if (!given) { own = o.body(); given = &own; }
    size_t n = name.size(), field = n & 1 ? n + 1 : n + 2, total = 6 + field + given->size(); total += total & 1;
    if (total > 0xffff) throw Error("\"" + o.name + "\" is too large for a K2000 object.");
    Writer w; w.u16(o.hash); w.u16(int(total)); w.u16(int(field + 2)); w.bytes(reinterpret_cast<const uint8_t*>(name.data()), n);
    w.b.resize(6 + field); w.bytes(*given); w.b.resize(total); return w.b;
}
Bytes writeFile(const Objects& objects, bool forK2000) {
    std::vector<ObjectPtr> list; std::vector<std::vector<int64_t>> offsets; int64_t off = 0;
    for (auto& [h, o] : objects) {
        ObjectPtr x = o; if (auto p = as<Program>(o); p && forK2000) if (auto s = p->stripped(2)) x = s;
        auto& arr = offsets.emplace_back();
        if (auto s = as<Sample>(x)) for (auto& e : s->headers) { arr.push_back(off); if (e.needsLoad()) off += e.frames(); }
        list.push_back(x);
    }
    Writer w; w.bytes(Bytes{ 'P', 'R', 'A', 'M' }); for (int v : { 0, 0, 0, 353, 0, 0, 0 }) w.s32(v);
    for (size_t i = 0; i < list.size(); ++i) {
        size_t at = w.b.size(); w.s32(0); int most = forK2000 ? 16 : 0;
        if (auto s = as<Sample>(list[i])) { Bytes b = s->bodyWith(&offsets[i]); w.bytes(serialize(*s, most, &b)); } else w.bytes(serialize(*list[i], most));
        while (w.b.size() & 3) w.u8(0);
        w.set32(at, int64_t(at) - int64_t(w.b.size()));
    }
    w.s32(0); w.set32(4, int64_t(w.b.size()));
    w.b.reserve(w.b.size() + size_t(off * 2));
    for (auto& o : list) if (auto s = as<Sample>(o)) for (auto& h : s->headers) if (h.needsLoad()) {
        auto n = size_t(h.frames() * 2), have = h.sound ? std::min(n, h.sound.size) : 0;
        if (have) w.bytes(h.sound.data(), have);
        w.b.resize(w.b.size() + n - have);
    }
    return w.b;
}

// ---------------------------------------------------------------- numbers
static int nextHash(int h) {
    int t = hashType(h);
    if (t >= 32 && t < 64) { int id = hashID(h) + 1; return makeHash(id > 999 ? 1 : id, t); }
    int lo = (h & 255) + 1; return (h & 0xff00) | (lo > 255 ? 1 : lo);
}
std::vector<int> importObjects(Objects& target, Objects pool, Fill mode, int start) {
    std::vector<int> added;
    auto free = [&](int h) { int first = h, n = 0; while (target.count(h)) { h = nextHash(h); if (++n > 1100) throw Error("No free object number left for " + std::string(typeName(first)) + "s."); } return h; };
    auto phase = [&](std::function<bool(int)> pred) {
        Links map; std::vector<int> ids; for (auto& [h, o] : pool) if (pred(hashType(h))) ids.push_back(h);
        for (int h : ids) {
            int t = hashType(h), nh = mode == Fill::Merge ? h : mode == Fill::Fill && (t == Program_ || t == Keymap_ || t == Sample_) ? free(makeHash(start, t)) : free(h);
            ObjectPtr o = pool[h]; if (nh != h) { o = o->withHash(nh); map[h] = nh; }
            target[nh] = o; added.push_back(nh); pool.erase(h);
        }
        if (!map.empty()) for (auto& [h, o] : pool) if (auto n = o->withLinks(map)) o = n;
    };
    phase([](int t) { return t == Sample_; }); phase([](int t) { return t == Keymap_; });
    phase([](int t) { return t == Program_; }); phase([](int t) { return t != QABank_; }); phase([](int) { return true; });
    return added;
}
std::vector<int> dependantsRecursive(const Objects& all, int hash) {
    std::set<int> out; std::vector<int> todo{ hash };
    while (!todo.empty()) {
        auto i = all.find(todo.back()); todo.pop_back(); if (i == all.end()) continue;
        for (int d : i->second->dependants()) if (all.count(d) && out.insert(d).second) todo.push_back(d);
    }
    out.erase(hash); return sorted(out);
}
std::vector<int> users(const Objects& all, int hash) {
    std::vector<int> out; for (auto& [h, o] : all) { auto d = o->dependants(); if (std::find(d.begin(), d.end(), hash) != d.end()) out.push_back(h); }
    return out;
}
}
