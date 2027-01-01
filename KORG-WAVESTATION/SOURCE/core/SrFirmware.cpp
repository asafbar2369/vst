#include "SrFirmware.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
namespace ws {
static std::string text(const char* f, auto... a) { char b[400]; std::snprintf(b, sizeof b, f, a...); return b; }
static int centsTo128(int c) { return int(std::floor(c * 128 / 100.0 + 0.5)); }

// ---------------------------------------------------------------------------------------------- directory
// Table addresses in v1.15. Wave: 14 bytes (first zone, kind, zones, name). Zone: 10 bytes (sample, highest key, 5, fine, root, level, cutoff, 0, 0).
// Sample: 14 bytes (pitch offset in 1/128 semitone, start, loop start with bit 26 = loop on, end).
struct Group { uint32_t waves, zones, samples; int first, count, cycles; uint32_t cycleBase; };
static constexpr Group kGroups[2] = { { 0xC007AE, 0xC01BAE, 0xC0366E, 0, 365, 131, 0 }, { 0xC05BEE, 0xC06270, 0xC06FE0, 365, 119, 89, 0x300000 } };
static constexpr uint32_t kCycleZones = 0xC13A25; static constexpr int kCycleStride = 0x97B, kCycleCount = 9;

SrDirectory readSrDirectory(const MemoryRegion& m) {
    SrDirectory d; if (m.base != 0xC00000 || m.data.size() < 0x80000) { d.error = "not an SR system ROM image"; return d; }
    auto u8 = [&](uint32_t a) { return int(m.data[(a - m.base) % m.data.size()]); }; auto u16 = [&](uint32_t a) { return u8(a) << 8 | u8(a + 1); }; auto s16 = [&](uint32_t a) { return int(int16_t(u16(a))); }; auto u32 = [&](uint32_t a) { return uint32_t(u16(a)) << 16 | uint32_t(u16(a + 2)); };
    if (u16(0xC40034) != 365 || u16(0xC40038) != 484 || u16(0xC40036) != 131 || u16(0xC40030) != 89 || u16(0xC40032) != 119) { d.error = "the wave counts of SR system v1.15 are not at their place"; return d; }
    int badZones = 0, keys = 0, tuned = 0; double cents = 0;
    for (const auto& g : kGroups) for (int w = 0; w < g.count; ++w) {
        const uint32_t r = g.waves + 14 * uint32_t(w); const int kind = u8(r + 2), wave = kFirstWave + g.first + w; std::string n; for (uint32_t k = 4; k < 14; ++k) { const int c = u8(r + k); n += c >= 32 && c < 127 ? char(c) : ' '; } while (!n.empty() && n.back() == ' ') n.pop_back(); d.names[wave] = n;
        if (kind > 1 || (kind == 1) != (w >= g.cycles)) { d.error = text("wave %d: unexpected kind %d", wave, kind); return d; }
        const int count = kind ? kCycleCount : u8(r + 3); int last = -1;
        for (int k = 0; k < count; ++k) {
            SrZone z; z.wave = wave; uint32_t q; int offset = 0;
            if (kind) { q = kCycleZones + 14 * uint32_t(k); z.cycle = z.loop = true; z.start = z.loopStart = int(g.cycleBase) + (w - g.cycles) * kCycleStride + u16(q + 10); z.end = z.start + u16(q + 12); }
            else { q = g.zones + 10 * uint32_t(u16(r) + k); const uint32_t s = g.samples + 14 * uint32_t(u16(q)); if (s + 14 > 0xC40000) { ++badZones; continue; } offset = s16(s); const uint32_t l = u32(s + 6); z.loop = l >> 26 & 1; z.start = int(u32(s + 2)); z.loopStart = int(l & 0x3FFFFFF); z.end = int(u32(s + 10)); }
            z.hiKey = u8(q + 2); const int fine = int8_t(u8(q + 4)), root = u8(q + 5); z.fixed = root & 128; z.root = (z.fixed ? 60 : root) - (centsTo128(fine) + offset) / 128.0;
            z.level = float(centsTo128(int8_t(u8(q + 6)))); z.cutoff = float(centsTo128(int8_t(u8(q + 7))) * 256);
            if (z.start < 0 || z.end > 0x400000 || z.end <= z.start || (z.loop && (z.loopStart < z.start || z.loopStart >= z.end))) ++badZones;
            keys += z.hiKey < last; last = z.hiKey;
            if (z.loop) { const double p = kEngineRate / (440 * std::exp2((z.root - 69) / 12)), n2 = (z.end - z.loopStart) / p; if (n2 > 0.5 && n2 < 6) { ++tuned; cents += 1200 * std::abs(std::log2(n2 / std::max(1.0, std::round(n2)))); } }
            d.zones.push_back(z);
        }
    }
    cents = tuned ? cents / tuned : 999; int named = 0; for (auto& [w, n] : d.names) { const std::string k = waveName(w); size_t a = 0, b = 0, same = 0; for (; a < n.size() && b < k.size(); ++a, ++b) same += n[a] == k[b]; named += same * 10 >= std::min(n.size(), k.size()) * 7; }
    d.checks.push_back({ "directory", d.names.size() == size_t(kGroups[0].count + kGroups[1].count) && !badZones && !keys, text("%zu waves, %zu zones, %d outside the address space, %d keys out of order", d.names.size(), d.zones.size(), badZones, keys) });
    d.checks.push_back({ "tuning", tuned > 100 && cents < 5, text("%d loops of one to five cycles agree with their root notes within %.2f cents on average", tuned, cents) });
    d.checks.push_back({ "names", true, text("%d of %zu names agree with the printed list", named, d.names.size()) });
    d.valid = d.checks[0].ok && d.checks[1].ok; if (!d.valid) d.error = "the tables do not pass the checks"; return d;
}

// ---------------------------------------------------------------------------------------------- PCM layout
namespace { enum Part { Lower, Upper, Even, Odd }; enum Low { None, High4, Low4, Byte, PackHi0, PackHi1, PackLo0, PackLo1 }; }
static constexpr const char* kPartName[4] = { "lo", "hi", "even", "odd" }; static constexpr const char* kLowName[8] = { "", "h", "l", "b", "ph0", "ph1", "pl0", "pl1" };
static constexpr int N = SrDirectory::kBlock;
struct Slice { const uint8_t* p; int step; uint8_t operator[](int i) const { return p[size_t(i) * size_t(step)]; } };
static Slice slice(const RomFile& f, int part) { const uint8_t* p = f.data.data(); return part == Lower ? Slice{ p, 1 } : part == Upper ? Slice{ p + N, 1 } : part == Even ? Slice{ p, 2 } : Slice{ p + 1, 2 }; }
static int lowBits(const Slice& s, int mode, int i) {
    switch (mode) {
        case High4: return s[i] & 0xF0; case Low4: return (s[i] & 15) << 4; case Byte: return s[i];
        case PackHi0: case PackHi1: case PackLo0: case PackLo1: { const int b = s[i / 2 + ((mode - PackHi0) & 1) * N / 2]; const bool hi = ((i & 1) == 0) == (mode < PackLo0); return hi ? b & 0xF0 : (b & 15) << 4; }
        default: return 0;
    }
}
bool assembleBlocks(const std::vector<RomFile>& files, const std::string& spec, std::vector<uint8_t>& out, std::string& error) {
    auto find = [&](const std::string& s, size_t dot, Slice& o) { const std::string n = s.substr(0, dot), p = s.substr(dot + 1); for (auto& f : files) if (f.name == n || (f.info && n == f.info->part)) for (int k = 0; k < 4; ++k) if (p == kPartName[k] && f.data.size() == size_t(2 * N)) { o = slice(f, k); return true; } error = "ROM " + s + " not loaded"; return false; };
    out.assign(size_t(16 * N), 0); size_t p = spec.find(' ');
    while (p < spec.size()) {
        const size_t q = std::min(spec.find('|', p + 1), spec.size()), eq = spec.find('=', p); if (eq == std::string::npos || eq > q) { error = "bad block list"; return false; }
        const int b = std::atoi(spec.c_str() + p + 1); std::string hi = spec.substr(eq + 1, q - eq - 1), lo; bool flip = false; if (const auto k = hi.find('+'); k != std::string::npos) { lo = hi.substr(k + 1); hi.resize(k); } if (!hi.empty() && hi[0] == '~') { flip = true; hi.erase(0, 1); }
        Slice h{ nullptr, 1 }, l{ nullptr, 1 }; int mode = None; if (b < 0 || b > 7 || hi.rfind('.') == std::string::npos || !find(hi, hi.rfind('.'), h)) { if (error.empty()) error = "bad block list"; return false; }
        if (!lo.empty()) { const size_t d = lo.rfind('.'); if (d == std::string::npos) { error = "bad block list"; return false; } for (int k = 1; k < 8; ++k) if (lo.substr(d + 1) == kLowName[k]) mode = k; const std::string s = lo.substr(0, d); if (!mode || s.rfind('.') == std::string::npos || !find(s, s.rfind('.'), l)) { if (error.empty()) error = "bad block list"; return false; } }
        for (int i = 0; i < N; ++i) { const size_t at = size_t(2 * (b * N + i)); out[at] = uint8_t(h[i] ^ (flip ? 0x80 : 0)); out[at + 1] = uint8_t(mode ? lowBits(l, mode, i) : 0); }
        p = q;
    }
    return true;
}
namespace {
struct Loop { int s, l, e; };
// Third difference across the jump of a loop against the one inside it; a clean loop gives about 1.
double seamOf(const float* x, int l, int e) {
    const int n = e - l, w = std::min(n, 400); auto at = [&](int i) { return double(x[l + ((i % n) + n) % n]); }; auto d3 = [&](int i) { const double t = at(i + 3) - 3 * at(i + 2) + 3 * at(i + 1) - at(i); return t * t; };
    double in = 0, m = 0, a = 0; for (int i = 0; i + 3 < w; ++i) { in += d3(i); m += at(i); } m /= w - 3; for (int i = 0; i + 3 < w; ++i) { const double y = at(i) - m; a += y * y; } in /= w - 3; a /= w - 3; if (a < 9) return -1;
    return (d3(-3) + d3(-2) + d3(-1)) / 3 / (in + 20 + a * 1e-4);        // 20: rounding to 8 bits
}
}
static void addZones(WaveScan& o, const SrDirectory& dir) {
    for (auto& z : dir.zones) {
        MapEntry m; m.wave = z.wave; m.rom = o.rom; m.offset = 2 * z.start; m.length = z.end - z.start + (z.loop ? 0 : 1); if (z.loop) { m.loopStart = z.loopStart - z.start; m.loopEnd = m.length; }
        m.root = z.root; m.hiKey = z.hiKey; m.fixed = z.fixed; m.level = z.level; m.cutoff = z.cutoff; o.map.push_back(m); o.rootSource.push_back(2);
    }
}
WaveScan resolveSrPcm(const SrDirectory& dir, const std::vector<RomFile>& chips, const std::atomic<bool>* stop) {
    WaveScan o; o.checks = dir.checks; o.names = dir.names; if (!dir.valid) { o.checks.push_back({ "directory", false, dir.error }); return o; }
    if (chips.size() != 4 || std::any_of(chips.begin(), chips.end(), [](auto& c) { return c.data.size() != size_t(2 * N); })) { o.checks.push_back({ "chips", false, "four wave ROMs of 1 MB are needed" }); return o; }
    static constexpr int blocks[6] = { 0, 1, 2, 5, 6, 7 }; std::vector<Loop> loops[8], used[8];
    for (auto& z : dir.zones) if (z.start / N == (z.end - 1) / N) { const int b = z.start / N; const Loop q{ z.start % N, z.loopStart - b * N, z.end - b * N }; used[b].push_back(q); if (z.loop && q.e - q.l >= 16) loops[b].push_back(q); }
    // the high bytes: for each block the piece of ROM in which that block's loops close
    struct Fit { double score = -9; int src = 0; bool flip = false; }; Fit fits[8][16], best[8]; double margin[8]{}; std::vector<float> x(static_cast<size_t>(N));
    for (int src = 0; src < 16; ++src) {
        if (stop && *stop) return o;
        const auto s = slice(chips[size_t(src / 4)], src % 4);
        for (int flip = 0; flip < 2; ++flip) {
            for (int i = 0; i < N; ++i) x[size_t(i)] = float(int8_t(s[i] ^ (flip ? 0x80 : 0)));
            for (int b : blocks) {
                int n = 0, ok = 0, off = 0; const size_t hop = std::max<size_t>(1, loops[b].size() / 400); for (size_t k = 0; k < loops[b].size(); k += hop) { const auto& q = loops[b][k]; const double a = seamOf(x.data(), q.l, q.e); if (a < 0) continue; ++n; ok += a < 8; const int d = 5 + (q.e - q.l) / 7; if (q.e + d < N) off += seamOf(x.data(), q.l, q.e + d) < 8; }
                auto& f = fits[b][src]; f.src = src; f.score = std::max(f.score, n < 8 ? -1 : double(ok - off) / n);
            }
        }
        // An exact loop closes in either sign convention; the right one is the one without jumps between neighbouring samples.
        for (int b : blocks) {
            double plain = 0, flipped = 0; for (auto& q : used[b]) for (int i = q.s; i + 1 < q.e; i += 3) { plain += std::abs(int(int8_t(s[i + 1])) - int(int8_t(s[i]))); flipped += std::abs(int(s[i + 1]) - int(s[i])); }
            fits[b][src].flip = flipped < plain;
        }
    }
    auto clash = [&](int a, int b) { return a / 4 == b / 4 && (a % 4 == b % 4 || (a % 4 < 2) != (b % 4 < 2)); };
    // Blocks 0 and 6 hold generated waves at the same places, so one piece can suit both. All blocks are therefore placed together, each piece used
    // once; the margin of a block is what the best arrangement loses when that block has to come from somewhere else.
    double total = -99; int chosen[6]{}, at[6]{}; std::vector<std::array<double, 16>> with(6); for (auto& w : with) w.fill(-99);
    for (int split = 0; split < 16; ++split) {
        auto place = [&](auto& self, int k, int taken, double sum) -> void {
            if (k == 6) { if (sum > total) { total = sum; std::copy_n(at, 6, chosen); } for (int i = 0; i < 6; ++i) with[size_t(i)][size_t(at[i])] = std::max(with[size_t(i)][size_t(at[i])], sum); return; }
            for (int slot = 0; slot < 8; ++slot) if (!(taken >> slot & 1)) { const int chip = slot / 2, src = chip * 4 + (split >> chip & 1) * 2 + slot % 2; at[k] = src; self(self, k + 1, taken | 1 << slot, sum + fits[blocks[k]][src].score); }
        };
        place(place, 0, 0, 0.0);
    }
    bool hi = true; std::string where;
    for (int k = 0; k < 6; ++k) {
        const int b = blocks[k]; best[b] = fits[b][chosen[k]]; double other = -99; for (int src = 0; src < 16; ++src) if (src != chosen[k]) other = std::max(other, with[size_t(k)][size_t(src)]);
        margin[b] = total - other; hi = hi && best[b].score > 0.5 && margin[b] > 0.2; where += text("%s%d: %s.%s %.2f (margin %.2f)", where.empty() ? "" : ", ", b, chips[size_t(best[b].src / 4)].name.c_str(), kPartName[best[b].src % 4], best[b].score, margin[b]);
    }
    o.checks.push_back({ "high bytes", hi, "share of loops that close, by block: " + where }); if (!hi) { o.verdict = WaveScan::Verdict::NotFound; return o; }
    // the low bits: the ROM left over has to make the smooth passages of a block smoother
    std::string spec = "blocks "; int extended = 0; std::string low;
    for (int b : blocks) {
        if (stop && *stop) return o;
        const auto h = slice(chips[size_t(best[b].src / 4)], best[b].src % 4); const int sign = best[b].flip ? 0x80 : 0; auto hv = [&](int i) { return int(int8_t(h[i] ^ sign)); }; struct P { double e; int at; }; std::vector<P> quiet;
        for (auto& q : used[b]) for (int i = q.s; i + 259 <= q.e; i += 256) { double e = 0; int step = 0; for (int k = 0; k < 256; ++k) { const int v = hv(i + k + 3) - 3 * hv(i + k + 2) + 3 * hv(i + k + 1) - hv(i + k); e += v * v; step += h[i + k] != h[i + k + 1]; } if (step > 40) quiet.push_back({ e, i }); }
        std::sort(quiet.begin(), quiet.end(), [](auto& a, auto& c) { return a.e < c.e; }); quiet.resize(std::min<size_t>(quiet.size(), 300));
        double top = 0, next = 0; int bs = 0, bm = 0;
        for (int src = 0; src < 16; ++src) { bool free = true; for (int c : blocks) free = free && !clash(src, best[c].src); if (!free) continue; const auto l = slice(chips[size_t(src / 4)], src % 4);
            for (int mode = High4; mode <= PackLo1; ++mode) {
                int better = 0; for (auto& q : quiet) { double with = 0, without = 0; double w[4], v[4]; for (int k = 0; k < 259; ++k) { const int base = hv(q.at + k) * 256; w[k & 3] = base + lowBits(l, mode, q.at + k); v[k & 3] = base; if (k < 3) continue; auto d = [&](double* r) { const double t = r[k & 3] - 3 * r[(k - 1) & 3] + 3 * r[(k - 2) & 3] - r[(k - 3) & 3]; return t * t; }; with += d(w); without += d(v); } better += with < 0.7 * without; }
                const double share = quiet.size() < 20 ? 0 : double(better) / double(quiet.size()); if (share > top) { if (!(src == bs && ((mode == Byte) != (bm == Byte)) )) next = top; top = share; bs = src; bm = mode; } else if (share > next && src != bs) next = share;
            } }
        const bool ok = top > 0.5; extended += ok; if (spec.size() > 7) spec += "|"; spec += text("%d=%s%s.%s", b, best[b].flip ? "~" : "", chips[size_t(best[b].src / 4)].name.c_str(), kPartName[best[b].src % 4]);
        if (ok) spec += text("+%s.%s.%s", chips[size_t(bs / 4)].name.c_str(), kPartName[bs % 4], kLowName[bm]); low += text("%s%d: %.2f", low.empty() ? "" : ", ", b, top);
    }
    // four megabytes minus six high-byte pieces leave two: nibbles for four blocks, or bytes for two
    o.checks.push_back({ "low bits", true, text("found for %d of 6 blocks (share of quiet passages made smoother, %s)%s", extended, low.c_str(), extended < 2 ? "; the rest of the ROM is not understood, so these waves have 8 bits" : "") });
    o.rom = spec; o.format = "s16be"; o.layout.push_back(spec);
    std::vector<uint8_t> d; std::string e; if (!assembleBlocks(chips, spec, d, e)) { o.checks.push_back({ "assembly", false, e }); return o; }
    addZones(o, dir);
    o.verdict = WaveScan::Verdict::Verified; return o;
}

// ---------------------------------------------------------------------------------------------- expansion waves of the EX
static constexpr const char* kCardChip[4] = { "ws3p7.bin", "ws3p8.bin", "ws3p9.bin", "ws4p0.bin" };
static constexpr int kCardBlock[3] = { 6, 5, 7 };                      // block of the card -> block of the SR's address space
static const RomFile* cardChip(const std::vector<RomFile>& files, int k) { for (auto& f : files) if (f.info ? std::string(f.info->part) == kCardChip[k] : f.name == kCardChip[k]) if (f.data.size() == size_t(N)) return &f; return nullptr; }
bool assembleCard(const std::vector<RomFile>& files, std::vector<uint8_t>& out, std::string& error) {
    const RomFile* c[4]; for (int k = 0; k < 4; ++k) if (!(c[k] = cardChip(files, k))) { error = std::string("ROM ") + kCardChip[k] + " not loaded"; return false; }
    out.assign(size_t(16 * N), 0);
    for (int i = 0; i < N; ++i) { for (int b = 0; b < 2; ++b) out[size_t(2 * (kCardBlock[b] * N + i))] = c[b]->data[size_t(i)]; uint8_t* p = &out[size_t(2 * (kCardBlock[2] * N + i))]; p[0] = c[3]->data[size_t(i)]; p[1] = c[2]->data[size_t(i)]; }
    return true;
}
// Nine records of 14 bytes in a system ROM: highest key, root, place and length of the nine octave steps of a single-cycle wave. Found by its own structure.
static int findCycleTable(const MemoryRegion& m) {
    auto u16 = [&](size_t a) { return m.data[a] << 8 | m.data[a + 1]; };
    for (size_t a = 0; a + size_t(14 * kCycleCount) <= m.data.size(); a += 1) {
        if (u16(a + 12) != 512 || u16(a + 10) != 0) continue; bool ok = true;
        for (size_t k = 1; k < size_t(kCycleCount) && ok; ++k) { const size_t q = a + 14 * k; ok = u16(q + 10) > u16(q - 4) + u16(q - 2) && u16(q + 10) <= u16(q - 4) + u16(q - 2) + 2 && m.data[q + 2] > m.data[q - 12] && u16(q + 12) >= 16; }
        if (ok) return int(a);
    }
    return -1;
}
WaveScan scanExpansion(const RomManager& roms) {
    WaveScan o; o.rom = "card"; o.format = "s16be"; std::vector<uint8_t> pcm; std::string error; auto check = [&](const char* name, bool ok, const std::string& t) { o.checks.push_back({ name, ok, t }); return ok; };
    if (!assembleCard(roms.loaded(), pcm, error)) { check("chips", false, error); return o; }
    const size_t base = size_t(2 * kCardBlock[2] * N); auto word = [&](int a) { return a >= 0 && a < N ? pcm[base + size_t(2 * a)] << 8 | pcm[base + size_t(2 * a) + 1] : 0; }; auto byte = [&](int a, int i) { const int w = word(a + i / 2); return i & 1 ? w >> 8 : w & 255; };
    auto pointer = [&](int a) { const int64_t p = int64_t(word(a)) | int64_t(word(a + 1)) << 16; return p >= 2 * N && p < 3 * N ? int(p - 2 * N) : -1; };
    const int waves = pointer(8), count = word(10), cycles = word(11), zones = pointer(16), numZones = word(18), samples = pointer(20);
    if (!check("header", byte(0, 0) == 'K' && byte(0, 1) == 'O' && byte(0, 2) == 'R' && byte(0, 3) == 'G' && waves >= 0 && zones >= waves + 7 * count && samples >= zones + 5 * numZones && cycles <= count && count == kInput1Wave - kFirstWave - 365, text("%d waves, %d of them single cycles, %d zones", count, count - cycles, numZones))) return o;
    // the generated waves have no zones of their own
    MemoryRegion sys; int table = -1; for (const char* set : { "SR", "EX v3.19" }) if (table < 0) for (const auto& q : roms.status()) if (q.set == set && q.complete()) { sys = roms.image(set); table = findCycleTable(sys); }
    SrDirectory d; int bad = 0; double cents = 0; int tuned = 0;
    for (int w = 0; w < count; ++w) {
        const int r = waves + 7 * w, wave = kFirstWave + 365 + w, kind = byte(r, 2); std::string n; for (int k = 4; k < 14; ++k) { const int c = byte(r, k); n += c >= 32 && c < 127 ? char(c) : ' '; } while (!n.empty() && n.back() == ' ') n.pop_back(); d.names[wave] = n; if ((kind == 1) != (w >= cycles)) ++bad;
        for (int k = 0; k < (w >= cycles ? table >= 0 ? kCycleCount : 0 : byte(r, 3)); ++k) {
            SrZone z; z.wave = wave; int fine, root, offset = 0;
            if (w >= cycles) { const uint8_t* q = &sys.data[size_t(table + 14 * k)]; z.cycle = z.loop = true; z.start = z.loopStart = (w - cycles) * kCycleStride + (q[10] << 8 | q[11]); z.end = z.start + (q[12] << 8 | q[13]); z.hiKey = q[2]; fine = int8_t(q[4]); root = q[5]; z.level = float(centsTo128(int8_t(q[6]))); z.cutoff = float(centsTo128(int8_t(q[7])) * 256); }
            else {
                const int zi = word(r) + k, q = zones + 5 * zi, s = samples + 7 * word(q); if (zi >= numZones || s + 7 > N) { ++bad; continue; } offset = int16_t(byte(s, 0) << 8 | byte(s, 1)); auto at = [&](int i) { return int(word(s + i) | word(s + i + 1) << 16); };
                z.start = at(1); z.loop = at(3) >> 26 & 1; z.loopStart = at(3) & 0x3FFFFFF; z.end = at(5); z.hiKey = byte(q, 2); fine = int8_t(byte(q, 4)); root = byte(q, 5); z.level = float(centsTo128(int8_t(byte(q, 6)))); z.cutoff = float(centsTo128(int8_t(byte(q, 7))) * 256);
            }
            const int b = z.start / N; if (z.start < 0 || b > 2 || z.end <= z.start || z.end > (b + 1) * N || (z.loop && (z.loopStart < z.start || z.loopStart >= z.end))) { ++bad; continue; }
            const int move = (kCardBlock[b] - b) * N; z.start += move; z.loopStart += move; z.end += move; z.fixed = root & 128; z.root = (z.fixed ? 60 : root) - (centsTo128(fine) + offset) / 128.0;
            if (z.loop && !z.fixed) { const double p = kEngineRate / (440 * std::exp2((z.root - 69) / 12)), n2 = (z.end - z.loopStart) / p; if (n2 > 0.5 && n2 < 6) { ++tuned; cents += 1200 * std::abs(std::log2(n2 / std::max(1.0, std::round(n2)))); } }
            d.zones.push_back(z);
        }
    }
    check("directory", !bad, text("%zu zones, %d outside the ROMs", d.zones.size(), bad));
    check("tuning", tuned > 20 && cents / std::max(1, tuned) < 5, text("%d loops of one to five cycles agree with their root notes within %.2f cents on average", tuned, tuned ? cents / tuned : 0));
    if (table < 0) check("single cycles", false, "the key zones of the single-cycle waves are in the system ROMs (EX v3.19 or SR v1.15), which are not loaded");
    // the samples: what precedes the loop start has to be what precedes the loop end
    auto at = [&](int i) { return double(int16_t(pcm[size_t(2 * i)] << 8 | pcm[size_t(2 * i) + 1])); }; std::vector<double> fit[3]; int closed = 0, loops = 0, exact = 0, whole = 0, records = 0, words = 0; std::vector<int> seen;
    for (auto& z : d.zones) if (z.loop && std::find(seen.begin(), seen.end(), z.loopStart) == seen.end()) {
        seen.push_back(z.loopStart); if (z.cycle) { ++loops; closed += at(z.end) == at(z.loopStart); continue; }
        if (z.end + 1 < 8 * N) { ++records; const bool e = at(z.end) == at(z.loopStart) && at(z.end + 1) == at(z.loopStart + 1); exact += e; words += e && z.start / N == kCardBlock[2]; whole += !e && z.loopStart == z.start; }
        const int n = std::min({ 24, z.loopStart - z.start, z.end - z.loopStart }); if (n < 12) continue; double c[3]; bool ok = true;
        for (int k = 0; k < 3; ++k) { double a = 0, b = 0, aa = 0, bb = 0, ab = 0; for (int i = 1; i <= n; ++i) { const double u = at(z.loopStart - i), v = at(std::min(8 * N - 1, z.end + k - 1 - i)); a += u; b += v; aa += u * u; bb += v * v; ab += u * v; } const double q = (aa - a * a / n) * (bb - b * b / n); if (q <= 0) { ok = false; break; } c[k] = (ab - a * b / n) / std::sqrt(q); }
        if (ok) for (int k = 0; k < 3; ++k) fit[k].push_back(c[k]);
    }
    double med[3]{}; for (int k = 0; k < 3; ++k) if (!fit[k].empty()) { std::nth_element(fit[k].begin(), fit[k].begin() + long(fit[k].size() / 2), fit[k].end()); med[k] = fit[k][fit[k].size() / 2]; }
    check("loops", fit[1].size() > 50 && med[1] > 0.98 && med[1] > med[0] + 0.01 && med[1] > med[2] + 0.01, text("%zu sample loops: correlation before start and end %.4f (one sample earlier %.4f, later %.4f)", fit[1].size(), med[1], med[0], med[2]));
    check("loop ends", records > 50 && exact * 10 >= records * 9, text("%d of %d loops go on after their end with exactly the two samples of their start, %d of them in all 16 bits; of the others %d repeat a whole sample", exact, records, words, whole));
    if (table >= 0) check("cycles", loops > 200 && closed * 100 >= loops * 95, text("%d of %d single cycles return to their first sample", closed, loops));
    if (const auto sr = readSrDirectory(roms.image("SR")); sr.valid) {
        size_t n = 0, same = 0; auto key = [](const SrZone& z) { return std::tuple(z.wave, z.hiKey, z.start, z.loopStart, z.end, z.loop, z.fixed, z.root, z.level, z.cutoff); }; std::vector<decltype(key(SrZone{}))> mine; for (auto& z : d.zones) mine.push_back(key(z)); std::sort(mine.begin(), mine.end());
        for (auto& z : sr.zones) if (z.wave >= kFirstWave + 365) { ++n; same += std::binary_search(mine.begin(), mine.end(), key(z)); } check("SR firmware", n == same && n == mine.size(), text("%zu of %zu zones are the same in the tables of the SR", same, n));
    }
    o.names = d.names; o.layout.push_back("card: ws3p7 = 8 bit block at 300000, ws3p8 = 8 bit block at 280000, ws4p0 / ws3p9 = high / low bytes of the 16 bit block at 380000 (sample addresses of the SR)"); addZones(o, d);
    bool pass = true, cyclesOnly = true; for (auto& c : o.checks) if (!c.ok) { pass = false; cyclesOnly = cyclesOnly && c.name == "single cycles"; } o.verdict = pass || cyclesOnly ? WaveScan::Verdict::Verified : WaveScan::Verdict::Partial; return o;
}

// ---------------------------------------------------------------------------------------------- factory banks
// Each chip holds four complete banks in plain byte order, ic22 the even ones: performances at 20060, patches at 28DC8, sequence headers at 376C0,
// steps at 37EC0 and names at 3FC00.
SrBanks importSrBanks(Library& lib, const RomManager& m) {
    SrBanks r; const RomFile* chip[2] = {}; for (auto& f : m.loaded()) if (f.info && std::string(f.info->set) == "SR") chip[f.info->offset & 1] = &f;
    if (!chip[0] || !chip[1]) { r.error = "both SR system ROMs are needed"; return r; }
    for (int b = 0; b < 8; ++b) {
        const uint8_t* d = chip[b & 1]->data.data(); const size_t k = size_t(b / 2); auto& to = lib.bank[3 + b]; constexpr size_t steps = size_t(kWsBlockSize - 512 - 256);
        std::copy_n(d + 0x20060 + k * sizeof to.perf, sizeof to.perf, &to.perf[0][0]); std::copy_n(d + 0x28DC8 + k * sizeof to.patch, sizeof to.patch, &to.patch[0][0]);
        std::copy_n(d + 0x376C0 + k * 512, 512, to.ws); std::copy_n(d + 0x37EC0 + k * steps, steps, to.ws + 512); std::copy_n(d + 0x3FC00 + k * 256, 256, to.ws + 512 + steps);
        to.present = true; to.index.rebuild(to.ws); ++r.banks;
    }
    return r;
}
// EX v3.19, A/D v1.18 and A/D v1.25 hold their one ROM bank at the same places: patches, sequence headers and names in the even chip, performances and
// steps in the odd one. It is the SR's ROM11 but for about one byte in two hundred.
bool importPresetBank(Library& lib, const RomManager& m) {
    for (const char* set : { "EX v3.19", "A/D v1.25", "A/D v1.18" }) {
        const RomFile* chip[2] = {}; for (auto& f : m.loaded()) if (f.info && std::string(f.info->set) == set) chip[f.info->offset & 1] = &f;
        if (!chip[0] || !chip[1]) continue;
        const uint8_t *e = chip[0]->data.data(), *o = chip[1]->data.data(); auto& to = lib.bank[10]; constexpr size_t steps = size_t(kWsBlockSize - 512 - 256);
        std::copy_n(o + 0x1ABBE, sizeof to.perf, &to.perf[0][0]); std::copy_n(e + 0x1AECB, sizeof to.patch, &to.patch[0][0]); std::copy_n(e + 0x1E909, 512, to.ws); std::copy_n(o + 0x1CF18, steps, to.ws + 512); std::copy_n(e + 0x1EB09, 256, to.ws + 512 + steps);
        to.present = true; to.index.rebuild(to.ws); return true;
    }
    return false;
}
}
