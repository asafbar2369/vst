// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
#include "sample_edit.h"
#include <algorithm>
#include <cmath>

namespace kv::sample {
namespace {
int cl(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }
std::pair<size_t, size_t> headersOf(const Sample& s, int sound) { size_t n = s.stereo() ? 2 : 1, i = size_t(sound) * n; return i < s.headers.size() ? std::pair{ i, std::min(s.headers.size(), i + n) } : std::pair{ size_t(0), size_t(0) }; }
Points read(const SoundHeader& h) { int o = int(h.sound.from / 2); return { int(h.sound.store->size() / 2), o, o + h.alt, o + h.loop, o + h.end }; }
void put(SoundHeader& h, const Points& p) { h.sound.from = size_t(2 * p.start); h.sound.size = size_t(2 * (p.end - p.start + 1)); h.start = 0; h.end = p.end - p.start; h.loop = p.loop - p.start; h.alt = p.alt - p.start; }
Points moved(const Points& p, Point point, int to) { // the others stay between the start and the end
    Points n = p;
    if (point == Point::Start) { n.start = cl(to, 0, p.end); n.alt = p.alt == p.start ? n.start : std::max(p.alt, n.start); n.loop = std::max(p.loop, n.start); }
    else if (point == Point::End) { n.end = cl(to, p.start, p.frames - 1); n.alt = p.alt == p.end && p.alt != p.start ? n.end : std::min(p.alt, n.end); n.loop = p.loop == p.end ? n.end : std::min(p.loop, n.end); }
    else n.at(point) = cl(to, p.start, p.end);
    return n;
}
template <class Fn> Ptr edit(const Ptr& s, int sound, Fn fn) { auto c = std::make_shared<Sample>(*s); auto [a, b] = headersOf(*s, sound); for (size_t i = a; i < b; ++i) fn(c->headers[i]); return c; }
bool crossing(const Sound& d, int i) { return i > 0 && i < d.frames() && d.at(i - 1) < 0 && d.at(i) >= 0; }
}
Sound whole(const SoundHeader& h) { Sound s; s.store = h.sound.store; s.size = s.store ? s.store->size() : 0; return s; }
std::string whyNotEditable(const Object& o, int sound) {
    auto s = dynamic_cast<const Sample*>(&o); if (!s) return "This is not a sample.";
    auto [a, b] = headersOf(*s, sound); if (a == b) return "This sample has no sound.";
    for (size_t i = a; i < b; ++i) if (!s->headers[i].needsLoad()) return "This sample uses sound from the ROM of the K2000. The sound is not in this file.";
    for (size_t i = a; i < b; ++i) { auto& h = s->headers[i]; if (!h.sound || int64_t(h.sound.size) != 2 * h.frames() || h.start) return "The sound of this sample is not in this file."; }
    return "";
}
View view(const Sample& s, int sound) {
    auto [a, b] = headersOf(s, sound); auto& h = s.headers.at(a); View v; static_cast<Points&>(v) = read(h);
    v.looped = h.looped(); v.rate = h.rate(); v.root = h.rootKey; for (size_t i = a; i < b; ++i) v.channels.push_back(whole(s.headers[i])); return v;
}
Ptr move(const Ptr& s, int sound, Point p, int to) {
    auto [a, b] = headersOf(*s, sound); bool same = true;
    for (size_t i = a; i < b; ++i) { auto x = read(s->headers[i]); same = same && moved(x, p, to) == x; }
    return same ? s : edit(s, sound, [&](SoundHeader& h) { put(h, moved(read(h), p, to)); });
}
Ptr setLooped(const Ptr& s, int sound, bool on) {
    auto [a, b] = headersOf(*s, sound); bool same = true; for (size_t i = a; i < b; ++i) same = same && s->headers[i].looped() == on;
    return same ? s : edit(s, sound, [on](SoundHeader& h) { h.flags = on ? h.flags & ~0x80 : h.flags | 0x80; });
}
Ptr setRootKey(const Ptr& s, int sound, int root) { return edit(s, sound, [root](SoundHeader& h) { h.setRootKey(root); }); }
std::optional<int> nextZero(const Sound& d, Point p, int from, int dir) { int n = d.frames(), off = p == Point::End; for (int i = from + off + dir; i > 0 && i < n; i += dir) if (crossing(d, i)) return i - off; return {}; }
int snap(const Sound& d, Point p, int to) {
    int n = d.frames(), off = p == Point::End; if (to <= 0 || to >= n - 1) return to;
    for (int k = 0; k < 2048; ++k) for (int i : { to + off - k, to + off + k }) if (crossing(d, i)) return i - off;
    return to;
}
std::pair<int, int> range(const Sound& d, double from, double to) {
    int n = d.frames(); if (!n) return { 0, 0 };
    int a = cl(int(std::floor(from)), 0, n - 1), b = cl(int(std::ceil(to)), a + 1, n), lo = 32767, hi = -32768;
    int step = std::max(1, (b - a) / 4096); // a waveform on the screen does not need every value
    for (int i = a; i < b; i += step) { int v = d.at(i); lo = std::min(lo, v); hi = std::max(hi, v); }
    return { lo, hi };
}
}
