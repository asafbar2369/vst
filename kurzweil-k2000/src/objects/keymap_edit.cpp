// From K2VAST (core/), https://github.com/leonardolopezchavira/k2vast, AGPLv3; its object code is a port of KurzFiler (GPLv3 or later). See NOTICE.md.
#include "keymap_edit.h"
#include <algorithm>
#include <climits>

namespace kv::keymap {
namespace {
struct SampleRow { int id; const char* name; std::vector<int> roots; };
struct NumberedName { int number; const char* name; };
#include "rom_tables.inc"
const KeymapEntry kSilent{ 0, 0, Silence, 1 };
int cl(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }
}
std::string romProgram(int);
std::string setupControl(int);
std::string romProgram(int id) { for (auto& p : kRomPrograms) if (p.number == id) return p.name; return {}; }
std::string setupControl(int v) { for (auto& p : kControls) if (p.number == v) return p.name; return "control " + std::to_string(v); }

const std::map<int, std::string>& romSamples() { static const auto m = [] { std::map<int, std::string> o; for (auto& r : kRomSamples) o[r.id] = r.name; return o; }(); return m; }
std::optional<SampleInfo> sampleInfo(const Objects& objects, int id) {
    auto i = objects.find(makeHash(id & 1023, Sample_));
    if (i != objects.end()) if (auto s = as<Sample>(i->second)) { SampleInfo o{ s->name, {}, s }; for (int h : s->soundIndexes()) o.roots.push_back({ h + 1, s->headers[size_t(h)].rootKey, "" }); return o; }
    for (auto& r : kRomSamples) if (r.id == id) { SampleInfo o{ r.name, {}, nullptr }; int n = 0; for (int root : r.roots) { o.roots.push_back({ n + 1, root, id == 20 ? kRomDrums[n] : "" }); ++n; } return o; }
    return {};
}
std::optional<int> parseKey(const std::string& s) { auto n = parseNote(s); if (n && *n < FirstNote) n.reset(); return n ? std::optional<int>(*n - FirstNote) : n; }
int coarse(int t) { int v = t - 50; return v > 0 ? (v + 99) / 100 : -(-v / 100); }
std::string whyNotEditable(const Keymap& k) {
    bool bad = k.maps.empty() || k.centsPerEntry < 1 || (k.raw && k.entrySizeField != Keymap::methodSize(k.method));
    for (auto& m : k.maps) bad = bad || int(m.size()) != k.entriesPerVel + 1;
    return bad ? "The keymap has a form that K2VAST does not know." : "";
}
std::array<KeyList, 8> entries(const Keymap& k) {
    std::array<KeyList, 8> out;
    for (size_t l = 0; l < 8; ++l) for (int i = 0; i < Keys; ++i) {
        int c = 100 * i; auto e = k.maps[size_t(k.velocity[l])][size_t(std::min(k.entriesPerVel, c < k.basePitch ? 0 : c / k.centsPerEntry))];
        if ((k.method & 0x18) == 0x18) e.tuning -= c;
        e.tuning = int16_t(e.tuning); if (!(k.method & 2)) e.sid = k.sampleID; out[l].push_back(e);
    }
    return out;
}
void pack(Keymap& k) {
    int t0 = INT_MAX, t1 = INT_MIN, s0 = INT_MAX, s1 = INT_MIN; bool tuning = false, vol = false, ss = false;
    for (auto& m : k.maps) for (auto& e : m) { t0 = std::min(t0, e.tuning); t1 = std::max(t1, e.tuning); s0 = std::min(s0, e.sid); s1 = std::max(s1, e.sid); tuning |= e.tuning != 0; vol |= e.vol != 0; ss |= e.ss != 0; }
    k.method = (tuning ? t0 >= -128 && t1 < 127 ? 8 : 16 : 0) | (vol ? 4 : 0);
    if (s0 == s1) { k.sampleID = s0; if (ss) k.method |= 1; } else { k.sampleID = 0; k.method |= 3; }
    k.entrySizeField = Keymap::methodSize(k.method); k.raw.reset();
}
std::vector<Range> ranges(const Keymap& k) {
    std::vector<Range> r; auto all = entries(k);
    if (!(k.method & 1)) for (auto& l : all) for (auto& e : l) e.ss = 1; // without this part, a keymap plays the first sound
    for (int l = 0; l < Levels; ++l) if (l && k.velocity[size_t(l)] == k.velocity[size_t(l - 1)]) r.back().hi = l; else r.push_back({ l, l, all[size_t(l)] });
    return r;
}
std::vector<KeyZone> zones(const KeyList& keys) {
    std::vector<KeyZone> o; for (int i = 0; i < int(keys.size()); ++i) if (!o.empty() && o.back().entry == keys[size_t(i)]) o.back().hi = i; else o.push_back({ i, i, keys[size_t(i)] });
    return o;
}
KeyZone zoneAt(const KeyList& keys, int key) { for (auto& z : zones(keys)) if (key <= z.hi) return z; return zones(keys).back(); }

Ptr build(const Keymap& k, const std::vector<Range>& list) {
    auto c = std::make_shared<Keymap>(k); c->raw.reset();
    c->sampleID = 0; c->method = 0x17; c->basePitch = 0; c->centsPerEntry = 100; c->entriesPerVel = Keys - 1; c->entrySizeField = 6; c->maps.clear();
    for (size_t i = 0; i < list.size(); ++i) { c->maps.push_back(list[i].keys); for (int l = list[i].lo; l <= list[i].hi; ++l) c->velocity[size_t(l)] = int(i); }
    pack(*c); return c;
}
Ptr withKeys(const Ptr& k, int r, const KeyList& keys) { auto l = ranges(*k); if (l.at(size_t(r)).keys == keys) return k; l[size_t(r)].keys = keys; return build(*k, l); }
Ptr shiftTuning(const Ptr& k, int r, int lo, int hi, int v) { int by = v - ranges(*k).at(size_t(r)).keys[size_t(lo)].tuning; return change(k, r, lo, hi, [by](KeymapEntry& e, int) { e.tuning += by; }); }
Ptr shiftVolume(const Ptr& k, int r, int lo, int hi, int v) { int by = v - ranges(*k).at(size_t(r)).keys[size_t(lo)].vol; return change(k, r, lo, hi, [by](KeymapEntry& e, int) { e.vol += by; }); }
Ptr assign(const Ptr& k, int r, int lo, int hi, int sid, int ss) { return change(k, r, lo, hi, [=](KeymapEntry& e, int) { e.sid = sid; e.ss = ss; }); }
Ptr removeSample(const Ptr& k, int sid) {
    auto l = ranges(*k); bool found = false;
    for (auto& r : l) for (auto& e : r.keys) if (e.sid == sid && sid != Silence) { e = kSilent; found = true; }
    return found ? build(*k, l) : k;
}
Ptr spread(const Ptr& k, int r, int lo, int hi, int sid, const std::vector<Root>& roots) {
    if (roots.empty()) return k;
    return change(k, r, lo, hi, [&](KeymapEntry& e, int key) {
        const Root* best = &roots[0]; for (auto& x : roots) if (std::abs(x.root - noteOf(key)) < std::abs(best->root - noteOf(key))) best = &x;
        e.sid = sid; e.ss = best->ss;
    });
}
Ptr originalPitch(const Ptr& k, int r, int lo, int hi, int root) { int t = 100 * (root - noteOf(lo)); return change(k, r, lo, hi, [t](KeymapEntry& e, int) { e.tuning = t; }); }
Ptr resize(const Ptr& k, int r, int lo, int hi, int nlo, int nhi) {
    auto keys = ranges(*k).at(size_t(r)).keys; auto at = [&](int i) { return keys[size_t(i)]; };
    nlo = cl(nlo, 0, Keys - 1); nhi = cl(nhi, nlo, Keys - 1);
    KeymapEntry own = at(lo), last = at(hi), below = lo > 0 ? at(lo - 1) : kSilent, above = hi < Keys - 1 ? at(hi + 1) : kSilent; KeyList out = keys;
    for (int i = 0; i < Keys; ++i) {
        auto& e = out[size_t(i)];
        if (i >= nlo && i <= nhi) { if (i < lo) e = own; else if (i > hi) e = last; } else if (i >= lo && i <= hi) e = i < nlo ? below : above;
    }
    return withKeys(k, r, out);
}
Ptr addVelocity(const Ptr& k, int r) {
    auto l = ranges(*k); Range x = l.at(size_t(r)); if (x.lo == x.hi) throw Error("This velocity range has only one level, so it cannot be split.");
    int mid = x.lo + (x.hi - x.lo + 1) / 2; l[size_t(r)].hi = mid - 1; x.lo = mid; l.insert(l.begin() + r + 1, x); return build(*k, l);
}
Ptr deleteVelocity(const Ptr& k, int r) {
    auto l = ranges(*k); if (l.size() < 2) throw Error("A keymap needs at least one velocity range.");
    Range x = l.at(size_t(r)); auto& n = l[size_t(r ? r - 1 : 1)]; n.lo = std::min(n.lo, x.lo); n.hi = std::max(n.hi, x.hi); l.erase(l.begin() + r); return build(*k, l);
}
Ptr setCrossover(const Ptr& k, int r, int level) {
    if (r < 1) return k;
    auto l = ranges(*k); level = cl(level, l.at(size_t(r - 1)).lo + 1, l.at(size_t(r)).hi);
    if (level == l[size_t(r)].lo) return k;
    l[size_t(r)].lo = level; l[size_t(r - 1)].hi = level - 1; return build(*k, l);
}
Ptr newKeymap(int id, const std::string& name) { Keymap k(makeHash(id, Keymap_), name); return build(k, { { 0, Levels - 1, KeyList(size_t(Keys), kSilent) } }); }
}
