// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
#include "sysex.h"
#include <algorithm>

namespace kv::sysex {
namespace {
constexpr int kInRam = 0x10, kLoadData = 0x40; // flags of a sample header
void put(Bytes& b, int v, int n) { for (int i = n - 1; i >= 0; --i) b.push_back(uint8_t(v >> 7 * i & 127)); }
int join(const Bytes& m, size_t from, size_t n) { int v = 0; for (size_t i = 0; i < n; ++i) v = v * 128 + m[from + i]; return v; }
Bytes start(int dev, int msg, int hash) { Bytes b{ 0xf0, 7, uint8_t(dev), 0x78, uint8_t(msg) }; put(b, messageType(hashType(hash)), 2); put(b, hashID(hash), 2); return b; }
Bytes end(Bytes b) { b.push_back(0xf7); return b; }

// Over MIDI, the K2000 (OS 3.87) knows programs only in a form in which every segment is there, in this order:
// 48 bytes, then 224 bytes for each layer, then a zero word.
using Order = std::vector<std::pair<int, int>>;
const Order kHead{ { 8, 15 }, { 17, 7 }, { 25, 3 }, { 21, 7 }, { 27, 3 }, { 15, 7 } };
const Order kLayer{ { 9, 15 }, { 16, 7 }, { 17, 7 }, { 24, 3 }, { 25, 3 }, { 20, 7 }, { 21, 7 }, { 26, 3 }, { 27, 3 }, { 32, 15 }, { 33, 15 }, { 34, 15 }, { 35, 15 }, { 64, 31 }, { 80, 15 }, { 81, 15 }, { 82, 15 }, { 83, 15 } };
bool shared(int t) { return t == 17 || t == 25 || t == 21 || t == 27; } // for the program or for each layer, as Globals says
bool always(int t) { return t == 8 || t == 9 || t == 32 || t == 33 || t == 64 || (t >= 80 && t <= 83); }
int oldHead(int t) { return t == 16 ? 17 : t == 24 ? 25 : t == 20 ? 21 : t == 25 ? 27 : t; } // the global segments in programs of mode 1
}
int messageType(int t) { return t >= 32 && t < 64 ? t + 96 : t; }
Bytes write(int dev, int hash, const std::string& name, const Bytes& data) {
    Bytes b = start(dev, Write, hash); put(b, int(data.size()), 3); b.push_back(0);
    std::string n = cleanName(name).substr(0, 16); while (!n.empty() && n.back() == ' ') n.pop_back();
    b.insert(b.end(), n.begin(), n.end()); b.push_back(0); b.push_back(0); int sum = 0;
    for (uint8_t x : data) { b.push_back(x >> 4); b.push_back(x & 15); sum += (x >> 4) + (x & 15); }
    b.push_back(uint8_t(sum & 127)); return end(std::move(b));
}
Bytes dir(int dev, int hash) { return end(start(dev, Dir, hash)); }
Bytes readObject(int dev, int hash) { auto b = start(dev, Read, hash); b.push_back(0); return end(std::move(b)); }
Bytes del(int dev, int hash) { return end(start(dev, Del, hash)); }
Bytes dump(int dev, int hash, int offset, int size) { auto b = start(dev, Dump, hash); put(b, offset, 3); put(b, size, 3); b.push_back(0); return end(std::move(b)); }
std::optional<Answer> parse(const Bytes& m) {
    if (m.size() < 10 || m[0] != 0xf0 || m[1] != 7 || m[3] != 0x78 || m.back() != 0xf7) return {};
    Answer r; r.dev = m[2]; r.msg = m[4]; r.type = join(m, 5, 2); r.id = join(m, 7, 2);
    if (r.msg == Dack || r.msg == Dnak) { if (m.size() < 16 + size_t(r.msg == Dnak)) return {}; r.size = join(m, 12, 3); if (r.msg == Dnak) r.code = m[15]; return r; }
    auto data = [&](size_t p) {
        if (m.size() < p + 3) return false;
        int form = m[p]; Bytes body(m.begin() + long(p) + 1, m.end() - 2); int sum = 0; for (uint8_t x : body) sum += x;
        r.ok = !form && body.size() % 2 == 0 && (sum & 127) == m[m.size() - 2];
        for (size_t i = 0; i + 1 < body.size(); i += 2) r.data.push_back(uint8_t(body[i] << 4 | body[i + 1]));
        return true;
    };
    if (r.msg == Load) { if (m.size() < 18) return {}; r.offset = join(m, 9, 3); r.size = join(m, 12, 3); return data(15) ? std::optional(r) : std::nullopt; }
    if (r.msg != Info && r.msg != Write) return r;
    if (m.size() < 15) return {};
    r.size = join(m, 9, 3); size_t p = 13; while (p < m.size() - 1 && m[p]) r.name += char(m[p++]);
    if (r.msg == Info) { r.inRam = m[12] == 1; return r; }
    return data(p + 1) ? std::optional(r) : std::nullopt;
}
std::array<uint8_t, 4> selectProgram(int c, int id) { auto s = uint8_t(0xc0 | c); return { s, uint8_t(100 + id / 100), s, uint8_t(id % 100) }; }

Bytes programBytes(const Program& p, bool unused) {
    if (p.segments.empty() || p.segments[0].tag != 8) throw Error("Program \"" + p.name + "\" cannot be played: its data is not known.");
    std::vector<std::vector<const Segment*>> parts(1); for (auto& s : p.segments) { if (s.tag == 9) parts.emplace_back(); parts.back().push_back(&s); }
    bool old = p.segments[0].data[0] == 1, globals = p.segments[0].data[2] & 4; Bytes out;
    for (size_t i = 0; i < parts.size(); ++i) {
        auto& order = i ? kLayer : kHead; auto tagOf = [&](const Segment* s) { return !i && old ? oldHead(s->tag) : s->tag; };
        for (auto s : parts[i]) if (std::none_of(order.begin(), order.end(), [&](auto& o) { return o.first == tagOf(s); })) throw Error("Program \"" + p.name + "\" has a part (" + std::to_string(s->tag) + ") that the K2000 does not know.");
        for (auto [tag, len] : order) {
            const Segment* s = nullptr; for (auto x : parts[i]) if (tagOf(x) == tag) { s = x; break; }
            out.push_back(uint8_t(tag)); Bytes d(static_cast<size_t>(len)); if (s && (unused || !(shared(tag) && globals == (i > 0)))) d = s->data;
            out.insert(out.end(), d.begin(), d.end());
        }
    }
    if (old) out[1] = 2;
    out.push_back(0); out.push_back(0); return out;
}
std::optional<std::vector<Segment>> fileSegments(const Bytes& d) {
    if (d.size() < 50 || d[0] != 8 || d.size() != 48 + 224 * size_t(d[2]) + 2) return {};
    std::vector<Segment> o; size_t p = 0;
    for (int i = 0; i <= d[2]; ++i) for (auto [tag, len] : i ? kLayer : kHead) {
        if (d[p] != tag) return {};
        Bytes x(d.begin() + long(p) + 1, d.begin() + long(p) + 1 + len); p += size_t(1 + len);
        if (always(tag) || std::any_of(x.begin(), x.end(), [](uint8_t b) { return b != 0; })) o.push_back({ tag, std::move(x) });
    }
    return d[p] || d[p + 1] ? std::nullopt : std::optional(std::move(o));
}
bool hasSound(const Sample& s) {
    for (auto& h : s.headers) if (h.needsLoad() ? !h.sound || int64_t(h.sound.size) != 2 * h.frames() : (h.flags & kInRam) != 0) return false;
    return !s.headers.empty();
}
int64_t framesOf(const Sample& s) { return s.ramSize() / 2; }
Bytes sampleBody(const Sample& s, int64_t at) {
    std::vector<int64_t> o; for (auto& h : s.headers) { o.push_back(at); if (h.needsLoad()) at += h.frames(); }
    Bytes b = s.bodyWith(&o);
    for (size_t i = 0; i < s.headers.size(); ++i) if (s.headers[i].needsLoad()) b[13 + 32 * i] = uint8_t((b[13 + 32 * i] & ~kLoadData) | kInRam);
    return b;
}
Bytes objectBytes(const Object& o, int64_t address) {
    if (auto p = dynamic_cast<const Program*>(&o)) return programBytes(*p);
    if (auto s = dynamic_cast<const Sample*>(&o)) return sampleBody(*s, address);
    return o.body();
}
}
