#include "WaveScan.h"
#include "SrFirmware.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <unordered_map>
namespace ws {
using Bytes = std::vector<uint8_t>;
static std::string text(const char* f, auto... a) { char b[400]; std::snprintf(b, sizeof b, f, a...); return b; }
static double median(std::vector<double> v) { if (v.empty()) return 0; const auto m = v.begin() + long(v.size() / 2); std::nth_element(v.begin(), m, v.end()); return *m; }

// ---------------------------------------------------------------------------------------------- encoding
bool assembleRom(const std::vector<RomFile>& files, const std::string& spec, Bytes& out, std::string& error) {
    if (spec.rfind("blocks ", 0) == 0) return assembleBlocks(files, spec, out, error);
    if (spec == "card") return assembleCard(files, out, error);
    auto join = [&](const std::string& s, Bytes& d) {
        for (size_t p = 0; p <= s.size();) { const size_t q = std::min(s.find('+', p), s.size()); const auto n = s.substr(p, q - p); const RomFile* r = nullptr; for (auto& f : files) if (f.name == n || (f.info && n == f.info->part) || f.sha1 == n) r = &f;
            if (!r) { error = "ROM " + n + " not loaded"; return false; } d.insert(d.end(), r->data.begin(), r->data.end()); p = q + 1; }
        return true;
    };
    out.clear(); const size_t slash = spec.find('/'); if (slash == std::string::npos) return join(spec, out);
    Bytes hi, lo; if (!join(spec.substr(0, slash), hi) || !join(spec.substr(slash + 1), lo)) return false; if (hi.size() != lo.size()) { error = "the byte halves differ in size"; return false; }
    out.resize(hi.size() * 2); for (size_t i = 0; i < hi.size(); ++i) { out[2 * i] = hi[i]; out[2 * i + 1] = lo[i]; } return true;
}
static int bytesPer(const std::string& f, int n) { return f == "s12be" ? (n * 3 + 1) / 2 : f[0] == 's' && f[1] == '1' ? 2 * n : n; }
static std::vector<float> decodeAll(const Bytes& d, const std::string& f) { MapEntry e; e.format = f; e.length = int(f == "s12be" ? d.size() / 3 * 2 : f == "s8" || f == "u8" ? d.size() : d.size() / 2); std::string er; return decodePcm(d, e, er); }
static double noiseOf(const std::vector<float>& x) {
    std::vector<double> v; for (size_t b = 0; b + 1027 <= x.size(); b += 1024) {
        double m = 0, e = 0, q = 0; for (size_t i = b; i < b + 1024; ++i) m += x[i]; m /= 1024; for (size_t i = b; i < b + 1024; ++i) { const double y = x[i] - m, t = double(x[i + 3]) - 3 * double(x[i + 2]) + 3 * double(x[i + 1]) - x[i]; e += y * y; q += t * t; }
        if (e > 1024 * 1e-5) v.push_back(std::log2((q + 1e-12) / (20 * e)));            // white noise gives 0
    }
    return v.size() < 4 ? 9 : median(v);
}
// The low bytes hardly show in the overall noise, so a pair of chips is judged where the high bytes alone are smoothest: only the right low bytes
// make those places smoother still.
static double pairNoise(const Bytes& hi, const Bytes& lo) {
    std::vector<std::pair<double, double>> v; double w[1027];
    for (size_t b = 0; b + 1027 <= hi.size(); b += 1024) { double r[2];
        for (int with = 0; with < 2; ++with) { double m = 0, e = 0, q = 0; for (size_t i = 0; i < 1027; ++i) { w[i] = int8_t(hi[b + i]) * 256.0 + (with ? lo[b + i] : 128); m += w[i]; } m /= 1027; for (size_t i = 0; i < 1024; ++i) { const double y = w[i] - m, t = w[i + 3] - 3 * w[i + 2] + 3 * w[i + 1] - w[i]; e += y * y; q += t * t; } r[with] = e > 1024 * 1e4 ? std::log2((q + 1) / (20 * e)) : 99; }
        if (r[0] < 90 && r[1] < 90) v.push_back({ r[0], r[1] }); }
    if (v.size() < 8) return 9; std::sort(v.begin(), v.end()); std::vector<double> all; size_t better = 0; const size_t half = std::max<size_t>(8, v.size() / 2); for (size_t i = 0; i < v.size(); ++i) { all.push_back(v[i].second); better += i < half && v[i].second < v[i].first; }
    const double share = double(better) / double(half); return median(all) + (share > 0.7 ? -0.5 * share : 6);   // foreign low bytes only add noise
}
std::vector<Encoding> rankEncodings(const std::vector<RomFile>& c) {
    std::vector<Encoding> v; if (c.empty()) return v; std::string all; std::vector<size_t> ord(c.size()); bool same = true; for (size_t i = 0; i < c.size(); ++i) { all += (i ? "+" : "") + c[i].name; ord[i] = i; same = same && c[i].data.size() == c[0].data.size(); }
    for (auto* f : { "s8", "u8", "s16be", "s16le", "s12be" }) v.push_back({ all, f });
    for (auto& e : v) { Bytes d; std::string er; assembleRom(c, e.rom, d, er); e.noise = noiseOf(decodeAll(d, e.format)); }
    if (same && c.size() % 2 == 0 && c.size() <= 4) {                                      // every way to pair chips as high and low bytes
        std::map<std::pair<size_t, size_t>, double> pair; for (size_t a = 0; a < c.size(); ++a) for (size_t b = 0; b < c.size(); ++b) if (a != b) pair[{ a, b }] = pairNoise(c[a].data, c[b].data);
        const size_t h = c.size() / 2; do {
            std::string s; double q = 0; for (size_t i = 0; i < c.size(); ++i) { s += (i == 0 ? "" : i == h ? "/" : "+") + c[ord[i]].name; if (i < h) q += pair[{ ord[i], ord[i + h] }] / double(h); } v.push_back({ s, "s16be", q });
        } while (std::next_permutation(ord.begin(), ord.end()));
    }
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.noise < b.noise; }); return v;
}

// ---------------------------------------------------------------------------------------------- loops and pitch
// Energy of the third difference across the jump from loop end to loop start, relative to the inside of the loop: about 1 for a clean loop.
static double seam(const std::vector<float>& x, int64_t l, int64_t e) {
    if (l < 0 || e > int64_t(x.size()) || e - l < 8) return -1;
    const int64_t n = e - l, w = std::min<int64_t>(n, 512); auto at = [&](int64_t i) { return double(x[size_t(l + ((i % n) + n) % n)]); };
    auto d3 = [&](int64_t i) { const double t = at(i + 3) - 3 * at(i + 2) + 3 * at(i + 1) - at(i); return t * t; };
    double in = 0, a = 0; for (int64_t i = 0; i + 3 < w; ++i) { in += d3(i); a += at(i) * at(i); } in /= double(w - 3); a /= double(w - 3); if (a < 1e-7) return -1;   // silence proves nothing
    return (d3(-3) + d3(-2) + d3(-1)) / 3 / (in + 4e-9 + a * 1e-7);
}
double measurePeriod(const std::vector<float>& x, int l, int e) {
    const int n = e - l; if (l < 0 || e > int(x.size()) || n < 8) return 0;
    const bool whole = n <= 2048; const int w = whole ? n : 1024, top = whole ? n : std::min(1024, n - w); std::vector<float> y(size_t(w + top)); double m = 0;
    for (int i = 0; i < w + top; ++i) y[size_t(i)] = x[size_t(l + (whole ? i % n : i))]; for (int i = 0; i < w; ++i) m += y[size_t(i)]; m /= w; for (auto& s : y) s -= float(m);
    double e0 = 0; for (int i = 0; i < w; ++i) e0 += double(y[size_t(i)]) * y[size_t(i)]; if (e0 < w * 1e-7) return 0;
    std::vector<double> r(size_t(top + 1)); double best = 0;
    for (int p = 1; p <= top; ++p) { float c = 0, g = 0; for (int i = 0; i < w; ++i) { c += y[size_t(i)] * y[size_t(i + p)]; g += y[size_t(i + p)] * y[size_t(i + p)]; } r[size_t(p)] = c / std::sqrt(e0 * g + 1e-20); }
    int first = 1; while (first < top && r[size_t(first)] > 0.5) ++first;                 // leave the peak at lag 0
    for (int p = first; p <= top; ++p) best = std::max(best, r[size_t(p)]); if (best < 0.9) return whole && n <= 256 ? n : 0;
    for (int p = first; p <= top; ++p) if (r[size_t(p)] >= best - 0.03 && (p == top || r[size_t(p)] >= r[size_t(p + 1)]) && r[size_t(p)] >= r[size_t(p - 1)]) {
        if (whole) return double(n) / std::max(1.0, std::round(double(n) / p));
        if (p == top) return p; const double a = r[size_t(p - 1)], b = r[size_t(p)], c = r[size_t(p + 1)], q = a - 2 * b + c; return p + (q < 0 ? 0.5 * (a - c) / q : 0);
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------- directory
namespace {
struct Column { int base = 0, stride = 0, width = 3, n = 0; };
struct Slot { int at = 0, width = 3, how = 0, unit = 1; };                                          // how: 0 absolute, 1 from the start, 2 back from the end
struct Table { int base = 0, stride = 0, n = 0; Slot s, l, e; int inclusive = 0; double adj = 0, seams = 0, control = 0; int judged = 0; };
struct Rom {
    const Bytes& d; uint32_t get(int64_t i, int w) const { uint32_t v = 0; for (int k = 0; k < w; ++k) v = v << 8 | d[size_t(i + k)]; return v; }
    bool ok(int64_t i, int w) const { return i >= 0 && i + w <= int64_t(d.size()); }
};
}
// Columns of records that hold addresses covering most of the wave memory.
static std::vector<Column> addressColumns(const Rom& r, int64_t range, int unit) {
    std::vector<Column> v; const int64_t lim = range * unit; const int size = int(r.d.size());
    for (int w = 3; w <= 4; ++w) { if (lim >= (int64_t(1) << (8 * w)) || (w == 4 && lim < (1 << 24))) continue;   // a 4-byte field that fits into 3 is found as such
        for (int st = w; st <= 64; ++st) for (int ph = 0; ph < st; ++ph) {
            int n = 0, from = 0, moves = 0; int64_t top = 0, prev = -1;
            auto flush = [&] { if (n >= 48 && moves > n / 3 && top > lim / 2) v.push_back({ from, st, w, n }); n = moves = 0; top = 0; prev = -1; };
            for (int i = ph; i + w <= size; i += st) { const int64_t x = r.get(i, w); if (x > lim) { flush(); continue; } if (!n) from = i; ++n; moves += x != prev; prev = x; top = std::max(top, x); }
            flush();
        }
    }
    return v;
}
static int64_t place(const Rom& r, const Table& t, const Slot& f, int k, int64_t s, int64_t e) {
    const int64_t v = r.get(int64_t(t.base) + int64_t(k) * t.stride + f.at, f.width); return f.how == 0 ? v / f.unit : f.how == 1 ? s + v / f.unit : e - v / f.unit;
}
struct Rec { int64_t s = 0, l = 0, e = 0; };
static Rec record(const Rom& r, const Table& t, int k) { Rec q; q.s = place(r, t, t.s, k, 0, 0); q.e = place(r, t, t.e, k, q.s, 0) + t.inclusive; q.l = place(r, t, t.l, k, q.s, q.e); return q; }
static void judgeLoops(const Rom& r, const std::vector<float>& x, Table& t, int most) {
    int good = 0, all = 0, ctl = 0, ctlAll = 0; std::set<std::pair<int64_t, int64_t>> seen;
    for (int i = 0, step = std::max(1, t.n / most); i < t.n; i += step) { const Rec q = record(r, t, i); if (q.e - q.l < 8 || !seen.insert({ q.l, q.e }).second) continue; const double a = seam(x, q.l, q.e); if (a < 0) continue; ++all; good += a < 6;
        const int64_t shift = 3 + (q.e - q.l) / 5; const double c = seam(x, q.l + shift, q.e); if (c >= 0) { ++ctlAll; ctl += c < 6; } }
    t.judged = all; t.seams = all ? double(good) / all : 0; t.control = ctlAll ? double(ctl) / ctlAll : 1;
}
struct Hypothesis { Table t; double score = 0; };
static const std::vector<std::pair<int, int>> kKinds = { { 0, 1 }, { 0, 2 }, { 0, 16 }, { 1, 1 }, { 1, 2 }, { 2, 1 }, { 2, 2 } };   // how, unit
using Columns = std::vector<std::pair<Column, int>>;
// Records with a start and an end address, judged by the firmware alone: the samples should follow one another and fill the wave memory.
static std::vector<Hypothesis> findRecords(const Rom& r, int64_t range, int minRecords, Columns& cols, const std::atomic<bool>* stop) {
    std::vector<Hypothesis> all; for (int unit : { 1, 2, 16 }) for (auto& c : addressColumns(r, range, unit)) cols.push_back({ c, unit });
    std::stable_sort(cols.begin(), cols.end(), [](auto& a, auto& b) { return a.first.n > b.first.n; }); if (cols.size() > 600) cols.resize(600);
    for (auto& [c, unit] : cols) {
        if (stop && *stop) break;
        Table t; t.base = c.base; t.stride = c.stride; t.n = c.n; t.s = { 0, c.width, 0, unit }; std::vector<Hypothesis> ends;
        auto valid = [&](const Slot& f, int k) { if (!r.ok(int64_t(t.base) + int64_t(k) * t.stride + f.at, f.width)) return false; const int64_t s = place(r, t, t.s, k, 0, 0), e = place(r, t, f, k, s, 0); return e > s + 3 && e <= range && e - s < (1 << 19); };
        auto consider = [&](Slot f) {                                                    // longest run of records with start < end, and how often the next start follows the end
            int quick = 0; for (int i = 0; i < 24; ++i) quick += valid(f, t.n * (2 * i + 1) / 48); if (quick < 12) return;
            Table u = t; u.e = f; int from = 0, run = 0, bf = 0, bn = 0; for (int k = 0; k <= t.n; ++k) { if (k < t.n && valid(f, k)) { if (!run++) from = k; } else { if (run > bn) { bn = run; bf = from; } run = 0; } }
            if (bn < minRecords) return; u.base += bf * u.stride; u.n = bn;
            std::vector<std::pair<int64_t, int64_t>> v; int64_t cover = 0; for (int k = 0; k < bn; ++k) { const int64_t s = place(r, u, u.s, k, 0, 0); v.push_back({ s, place(r, u, f, k, s, 0) }); } std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end());
            int adj = 0, wrong = 0; for (size_t i = 0; i + 1 < v.size(); ++i) { const int64_t gap = v[i + 1].first - v[i].second; adj += gap >= -1 && gap <= 64; wrong += gap < -64 && v[i + 1].first != v[i].first; cover += v[i].second - v[i].first; }
            if (v.size() < 16) return; u.adj = double(adj) / double(v.size() - 1); const double score = u.adj - 0.5 * double(wrong) / double(v.size()) + 0.3 * std::min(1.0, double(cover) / double(range)) + 0.1 * std::log2(double(bn) / minRecords); if (score >= 0.4) ends.push_back({ u, score });
        };
        for (int at = 1 - c.stride; at < c.stride; ++at) for (int w = 2; w <= 4; ++w) { if ((at > -w && at < c.width) || (at < 0 && at + w > 0) || at + w > c.stride) continue; for (auto [how, un] : kKinds) if (how < 2 && !(w == 2 && how == 0) && !(how == 0 && range * un >= (int64_t(1) << (8 * w)))) consider({ at, w, how, un }); }
        for (auto& [o, un] : cols) if (o.stride == c.stride && std::abs(o.base - c.base) >= c.stride && std::abs(o.n - c.n) < c.n / 8 + 8) consider({ o.base - c.base, o.width, 0, un });   // separate arrays
        std::stable_sort(ends.begin(), ends.end(), [](auto& a, auto& b) { return a.score > b.score; }); if (ends.size() > 3) ends.resize(3); all.insert(all.end(), ends.begin(), ends.end());
    }
    std::stable_sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.score > b.score; }); if (all.size() > 40) all.resize(40); return all;
}
// The loop field of those records, judged by the sound.
static bool findLoops(const Rom& r, const std::vector<float>& x, const std::vector<Hypothesis>& records, const Columns& cols, Table& best, const std::atomic<bool>* stop) {
    double bestScore = -9;
    for (auto& h : records) {
        if (h.score + 2 < bestScore || (stop && *stop)) break; const Table& t = h.t;
        auto loops = [&](Slot f) {
            Table u = t; u.l = f; int bad = 0, some = 0; std::set<int64_t> dist; for (int k = 0; k < u.n; ++k) { if (!r.ok(int64_t(u.base) + int64_t(k) * u.stride + f.at, f.width)) return; const Rec q = record(r, u, k); bad += q.l < q.s || q.l > q.e + 1; some += q.e - q.l >= 8; if (k < 64) dist.insert(q.e - q.l); if (bad > u.n / 50) return; } if (some < 16 || dist.size() < 4) return;
            for (int inc = 0; inc < 2; ++inc) { u.inclusive = inc; judgeLoops(r, x, u, 16); if (u.judged >= 8 && u.seams - u.control < 0.3 && h.score < bestScore) continue; judgeLoops(r, x, u, 96); const double sc = h.score + (u.judged >= 16 ? 2 * (u.seams - u.control) : 0) - 0.1 * inc; if (sc > bestScore + 1e-9) { bestScore = sc; best = u; } }
        };
        for (int at = 1 - t.stride; at < t.stride; ++at) for (int w = 2; w <= 4; ++w) { if ((at > -w && at < t.s.width) || (at < t.e.at + t.e.width && at + w > t.e.at) || (at < 0 && at + w > 0) || at + w > t.stride) continue; for (auto [how, un] : kKinds) if (!(w == 2 && how == 0)) loops({ at, w, how, un }); }
        for (auto& [o, un] : cols) if (o.stride == t.stride && std::abs(o.base - t.base) >= t.stride && std::abs(o.n - t.n) < t.n / 8 + 8) loops({ o.base - t.base, o.width, 0, un });
    }
    if (best.n) judgeLoops(r, x, best, best.n);
    return best.n > 0;
}

// ---- key zones: groups of ascending keys, all ending at the same highest key (or all starting at the same lowest one)
namespace { struct Zones { int base = 0, stride = 0, n = 0, keyAt = 0, sampleAt = -1, sampleWidth = 0, sampleFirst = 0; bool low = false; std::vector<int> start{}; }; }
static bool groupKeys(const Rom& r, Zones& z, int wanted) {
    z.start.clear(); auto key = [&](int k) { return int(r.d[size_t(z.base + k * z.stride + z.keyAt)]); }; for (int k = 0; k < z.n; ++k) if (key(k) > 127) { z.n = k; break; } if (z.n < wanted) return false;
    int first = key(0), last = -1; bool same = true, sameLow = true; std::vector<int> end; for (int k = 0; k < z.n; ++k) if (k == 0 || key(k) <= key(k - 1)) { z.start.push_back(k); if (k) end.push_back(key(k - 1)); sameLow = sameLow && key(k) == first; }
    for (size_t i = 0; i < end.size() && i + 1 < size_t(wanted); ++i) { if (last < 0) last = end[i]; same = same && end[i] == last; }
    z.low = !same && sameLow; return int(z.start.size()) == wanted && int(z.start.size()) < z.n && (z.low || (same && last >= 96));
}
// Several readings can split into the right number of waves (for example with the key taken from the neighbouring record); the wave table decides.
static std::vector<Zones> findZones(const Rom& r, const Table& t, int wanted) {
    std::vector<Zones> all; Zones z;
    for (int at = 1 - t.stride; at < t.stride; ++at) { if (t.base + at < 0) continue; z = { t.base, t.stride, t.n, at }; if (groupKeys(r, z, wanted)) all.push_back(z); }     // the key sits in the sample record itself
    const int size = int(r.d.size());                                                                                              // a table of its own: key + number of the sample record
    for (int w = t.n > 256 ? 2 : 1; w <= 2; ++w) for (int first = 0; first < 2; ++first) {
        std::vector<uint8_t> number(static_cast<size_t>(size)); for (int i = 0; i + w <= size; ++i) { const int v = int(r.get(i, w)) - first; number[size_t(i)] = v >= 0 && v < t.n; }
        for (int st = 2; st <= 16; ++st) for (int ka = 1 - st; ka < st; ++ka) if (ka <= -1 || ka >= w) for (int ph = 0; ph < st; ++ph) {
            int run = 0, from = 0;
            for (int i = ph;; i += st) {
                const bool end = i + w > size || i + ka >= size; if (!end && number[size_t(i)] && i + ka >= 0 && r.d[size_t(i + ka)] < 128) { if (!run++) from = i; continue; }
                if (run >= wanted) { z = { from, st, run, ka, 0, w, first }; if (groupKeys(r, z, wanted)) { std::set<int> u; for (int k = 0; k < z.n; ++k) u.insert(int(r.get(z.base + k * st, w))); if (int(u.size()) * 2 > std::min(t.n, z.n)) { all.push_back(z); if (all.size() >= 32) return all; } } }
                run = 0; if (end) break;
            }
        }
    }
    return all;
}
// A table with one record per wave that points at the first zone of the wave. It fixes the order of the waves and confirms the grouping.
struct WaveTable { int base = 0, stride = 0, width = 0, kind = -1; std::vector<int> group; };
static bool findWaveTable(const Rom& r, uint32_t romBase, const Zones& z, int wanted, WaveTable& t) {
    const int size = int(r.d.size()); std::vector<int> groupAt(size_t(z.n) + 1, -1); for (size_t g = 0; g < z.start.size(); ++g) groupAt[size_t(z.start[g])] = int(g);
    std::vector<int> group(static_cast<size_t>(size)), shift(static_cast<size_t>(size));
    for (int kind = 0; kind < 3; ++kind) for (int w = kind == 0 ? 3 : 2; w <= 4; ++w) {      // 0 address in the ROM, 1 byte offset, 2 index
        // An address may point at any fixed place of the record: where the record itself begins is not known yet.
        const uint32_t mask = w == 4 ? 0xFFFFFFFFu : (1u << (8 * w)) - 1; const int st0 = kind == 2 ? 1 : z.stride, slack = kind == 0 ? z.stride - 1 : 0;
        for (int i = 0; i < size; ++i) { group[size_t(i)] = -1; if (i + w > size) continue; const int64_t v = int64_t(r.get(i, w)) - (kind == 0 ? int64_t((romBase + uint32_t(z.base)) & mask) - slack : 0); if (v < 0 || v >= int64_t(z.n) * st0 + 2 * slack) continue;
            for (int d = 0; d <= (kind == 0 ? 1 : 0); ++d) { const int64_t q = v / st0 - d; if ((kind == 1 && v % st0) || q < 0 || q > z.n) continue; if (kind == 0) { const int sh = int(v - q * st0); if (sh > 2 * slack) continue; if (groupAt[size_t(q)] >= 0) { group[size_t(i)] = groupAt[size_t(q)]; shift[size_t(i)] = sh; break; } } else { group[size_t(i)] = groupAt[size_t(q)]; shift[size_t(i)] = 0; } } }
        for (int st = w; st <= 64; ++st) for (int ph = 0; ph < st; ++ph) { int run = 0;
            for (int i = ph; i + w <= size; i += st) {
                if (group[size_t(i)] < 0) { run = 0; continue; } run = run && (shift[size_t(i)] - shift[size_t(i - st)]) % st0 == 0 ? run + 1 : 1; if (run < wanted) continue;
                const int from = i - (wanted - 1) * st; std::vector<int> g; std::set<int> u; const int sh = shift[size_t(from)]; bool fits = true;
                for (int k = 0; k < wanted; ++k) { const size_t at = size_t(from + k * st); int q = group[at]; if (shift[at] != sh) { const int zone = z.start[size_t(q)] + (shift[at] - sh) / st0; q = zone >= 0 && zone <= z.n ? groupAt[size_t(zone)] : -1; } fits = fits && q >= 0; g.push_back(q); u.insert(q); }
                if (fits && int(u.size()) >= wanted * 9 / 10) { t = { from, st, w, kind, g }; return true; } run = wanted - 1; } }
    }
    return false;
}

// ---- tuning: a column that follows the pitch measured in the loops, up to a constant
namespace { struct Tuning { bool found = false; std::string where; double offset = 0, spread = 0; std::vector<double> root; int pitched = 0; }; }
static Tuning findTuning(const Rom& r, const std::vector<double>& pitch, const std::vector<std::vector<int64_t>>& rows, const std::vector<int>& strides) {
    Tuning best; std::vector<size_t> use; for (size_t i = 0; i < pitch.size(); ++i) if (pitch[i] > 0) use.push_back(i); best.pitched = int(use.size()); if (use.size() < 24) return best; double top = 0.94;
    auto test = [&](auto value, const std::string& name, double wrap) {
        double c = 0, s = 0; std::set<int> kinds; std::vector<double> d; for (size_t i : use) { const double v = value(i), a = (pitch[i] - v) * 2 * 3.14159265358979 / 12; c += std::cos(a); s += std::sin(a); kinds.insert(int(std::lround(v)) % 12); d.push_back(pitch[i] - v); }
        const double R = std::hypot(c, s) / double(use.size()); if (R <= top + 1e-4 || kinds.size() < 4) return; top = R; best.found = true; best.where = name; best.spread = std::sqrt(std::max(0.0, -2 * std::log(R))) * 12 / 6.283185;
        const double m = median(d), ph = std::atan2(s, c) * 12 / 6.283185307; best.offset = ph + 12 * std::round((m - ph) / 12); best.root.resize(pitch.size()); for (size_t i = 0; i < pitch.size(); ++i) { double v = value(i) + best.offset; if (wrap > 0) v += wrap * std::round(((pitch[i] > 0 ? pitch[i] : 60) - v) / wrap); best.root[i] = v; }
    };
    for (size_t t = 0; t < rows.size(); ++t) for (int at = 0; at < strides[t]; ++at) for (int sign : { 1, -1 }) {
        test([&](size_t i) { return sign * double(r.d[size_t(rows[t][i] + at)]); }, text("byte %d, %s semitones", at, sign > 0 ? "rising" : "falling"), 0);
        test([&](size_t i) { return sign * double(int8_t(r.d[size_t(rows[t][i] + at)])); }, text("signed byte %d, %s semitones", at, sign > 0 ? "rising" : "falling"), 0);
        if (at + 2 <= strides[t]) for (auto [u, n] : { std::pair{ 256.0, "1/256 semitone" }, { 4096 / 12.0, "1/4096 octave" }, { 100.0, "cents" } }) test([&, u = u](size_t i) { return sign * double(int16_t(r.get(rows[t][i] + at, 2))) / u; }, text("word %d, %s, %s", at, n, sign > 0 ? "rising" : "falling"), 65536 / u);
    }
    return best;
}

// ---------------------------------------------------------------------------------------------- all together
WaveScan scanWaves(const MemoryRegion& fw, const std::vector<RomFile>& chips, int firstWave, int waves, const std::atomic<bool>* stop) {
    WaveScan o; auto check = [&](const std::string& n, bool ok, const std::string& d) { o.checks.push_back({ n, ok, d }); return ok; }; if (chips.empty() || fw.data.size() < 1024) { check("input", false, "firmware or wave ROMs missing"); return o; }
    const auto enc = rankEncodings(chips); o.rom = enc[0].rom; o.format = enc[0].format; double other = 9; for (size_t i = 1; i < enc.size(); ++i) if (enc[i].format != enc[0].format || enc[i].rom != enc[0].rom) { other = enc[i].noise; break; }
    // With the chips swapped as a pair ("a+b/c+d" against "b+a/d+c") the sound is as smooth; the directory decides between those.
    std::vector<Encoding> cand; for (auto& e : enc) if (e.noise < enc[0].noise + 0.35 && cand.size() < 6) cand.push_back(e);
    check("encoding", enc[0].noise < -2.5, text("%s, noise %.1f octaves below white (next candidate %.1f)", enc[0].format.c_str(), -enc[0].noise, -other)); if (enc[0].noise > -1) return o;
    const Rom r{ fw.data }; Table t; std::map<int64_t, std::pair<std::vector<Hypothesis>, Columns>> tables; std::vector<float> x; double got = -9;
    for (auto& e : cand) { Bytes d; std::string er; if (!assembleRom(chips, e.rom, d, er)) continue; auto y = decodeAll(d, e.format); auto it = tables.find(int64_t(y.size())); if (it == tables.end()) { it = tables.emplace(int64_t(y.size()), std::pair<std::vector<Hypothesis>, Columns>{}).first; it->second.first = findRecords(r, int64_t(y.size()), std::max(24, waves / 8), it->second.second, stop); } Table u; if (!findLoops(r, y, it->second.first, it->second.second, u, stop)) continue; const double q = u.seams - u.control + u.adj + 0.3 * std::log2(double(u.n)); if (q > got + 0.02) { got = q; t = u; x = std::move(y); o.rom = e.rom; o.format = e.format; } }
    if (!check("directory", t.n > 0 && t.adj > 0.5, t.n ? text("%d records of %d bytes at %06X; %.0f %% of the samples follow one another without gaps", t.n, t.stride, unsigned(fw.base) + unsigned(t.base), 100 * t.adj) : std::string("no table of sample addresses found"))) return o;
    static const char* const how[] = { "absolute", "from the start", "back from the end" };
    o.layout.push_back(text("sample record: start +0 (%d bytes, 1/%d sample), loop %+d (%d bytes, 1/%d sample, %s), end %+d (%d bytes, 1/%d sample, %s%s)", t.s.width, t.s.unit, t.l.at, t.l.width, t.l.unit, how[t.l.how], t.e.at, t.e.width, t.e.unit, how[t.e.how], t.inclusive ? ", inclusive" : ""));
    check("loops", t.judged >= 16 && t.seams > 0.85 && t.seams - t.control > 0.4, text("%.0f %% of %d loops are seamless; with displaced loop points %.0f %%", 100 * t.seams, t.judged, 100 * t.control));

    const auto readings = findZones(r, t, waves); const bool zones = !readings.empty(); Zones z; WaveTable wt; bool order = false; for (auto& q : readings) if (findWaveTable(r, fw.base, q, waves, wt)) { z = q; order = true; break; } if (zones && !order) z = readings[0]; check("key zones", zones, zones ? text("%d zones form exactly %d waves; table at %06X, %d bytes a zone, key at +%d (%s)", z.n, waves, unsigned(fw.base) + unsigned(z.base), z.stride, z.keyAt, z.low ? "lowest key" : "highest key") : text("no table that splits into %d waves", waves)); if (!zones) return o;
    check("wave table", order, order ? text("%d records of %d bytes at %06X point at the first zones (%s)", waves, wt.stride, unsigned(fw.base) + unsigned(wt.base), wt.kind == 0 ? "address" : wt.kind == 1 ? "byte offset" : "index") : std::string("no table that points at the zones; the order of the zones is not confirmed"));

    // names: the documented name of wave w has to stand at the same distance from record w for (nearly) all waves
    const std::string_view all(reinterpret_cast<const char*>(fw.data.data()), fw.data.size()); int named = 0, looked = 0; int nameStride = 0; int64_t nameBase = 0; std::map<std::pair<int, int64_t>, int> votes; std::vector<std::pair<int, int64_t>> hits;
    for (int w = 0; w < waves; ++w) { const std::string n = waveName(firstWave + w); if (n.size() < 4) continue; ++looked; for (size_t p = all.find(n); p != std::string_view::npos; p = all.find(n, p + 1)) hits.push_back({ w, int64_t(p) }); }
    for (size_t a = 0; a < hits.size(); ++a) for (size_t b = a + 1; b < hits.size() && hits[b].first <= hits[a].first + 2; ++b) if (const int dw = hits[b].first - hits[a].first; dw > 0) { const int64_t d = hits[b].second - hits[a].second; if (d > 0 && d % dw == 0 && d / dw <= 128) ++votes[{ int(d / dw), hits[a].second - hits[a].first * (d / dw) }]; }
    for (auto& [k, n] : votes) if (n > named) { named = n; nameStride = k.first; nameBase = k.second; }
    int right = 0; std::set<int> counted; for (auto& [w, p] : hits) if (nameStride && std::abs(p - nameBase - int64_t(w) * nameStride) <= 1 && counted.insert(w).second) ++right;
    check("names", looked > 0 && right > looked * 9 / 10, right ? text("%d of %d documented names stand in order, %d bytes apart, from %06X", right, looked, nameStride, unsigned(fw.base) + unsigned(nameBase)) : std::string("the documented names were not found in a table"));

    std::vector<int> sampleOf(static_cast<size_t>(z.n)); for (int k = 0; k < z.n; ++k) sampleOf[size_t(k)] = z.sampleAt < 0 ? k : int(r.get(z.base + k * z.stride + z.sampleAt, z.sampleWidth)) - z.sampleFirst;
    std::vector<double> pitch(static_cast<size_t>(z.n)); std::map<int, double> memo; for (int k = 0; k < z.n; ++k) { const int s = sampleOf[size_t(k)]; auto it = memo.find(s); if (it == memo.end()) { const Rec q = record(r, t, s); const double p = measurePeriod(x, int(q.l), int(q.e)); it = memo.emplace(s, p > 0 ? 69 + 12 * std::log2(kEngineRate / p / 440) : -1).first; } pitch[size_t(k)] = it->second; }
    std::vector<std::vector<int64_t>> rows(1); std::vector<int> strides{ t.stride }; for (int k = 0; k < z.n; ++k) rows[0].push_back(int64_t(t.base) + int64_t(sampleOf[size_t(k)]) * t.stride); const int before = std::min(t.stride - 1, t.base); strides[0] += before; for (auto& p : rows[0]) p -= before;
    if (z.sampleAt >= 0) { rows.emplace_back(); strides.push_back(z.stride); for (int k = 0; k < z.n; ++k) rows[1].push_back(int64_t(z.base) + int64_t(k) * z.stride); }
    const Tuning tune = findTuning(r, pitch, rows, strides); if (tune.found) o.layout.push_back("tuning: " + tune.where + text(", constant %+.2f", tune.offset));
    check("tuning", tune.found && tune.spread < 0.5, tune.found ? text("%s agrees with the pitch of %d loops, spread %.2f semitones", tune.where.c_str(), tune.pitched, tune.spread) : text("no column follows the pitch of the %d pitched loops; root notes are measured from the loops where possible", tune.pitched));

    int outside = 0; for (int w = 0; w < waves; ++w) {
        const int g = order ? wt.group[size_t(w)] : w, a = z.start[size_t(g)], b = g + 1 < int(z.start.size()) ? z.start[size_t(g + 1)] : z.n; o.names[firstWave + w] = waveName(firstWave + w);
        for (int k = a; k < b; ++k) {
            const Rec q = record(r, t, sampleOf[size_t(k)]); if (q.s < 0 || q.e > int64_t(x.size()) || q.e <= q.s) { ++outside; continue; }
            const int64_t s = o.format == "s12be" ? q.s & ~int64_t(1) : q.s; MapEntry m; m.wave = firstWave + w; m.rom = o.rom; m.format = o.format; m.offset = bytesPer(o.format, int(s)); m.length = int(q.e - s); if (q.e - q.l >= 8) { m.loopStart = int(q.l - s); m.loopEnd = m.length; }
            auto key = [&](int i) { return int(r.d[size_t(z.base + i * z.stride + z.keyAt)]); }; m.hiKey = k + 1 == b ? 127 : z.low ? std::max(0, key(k + 1) - 1) : key(k);
            const double p = pitch[size_t(k)]; const uint8_t src = tune.found ? 2 : p > 0 ? 1 : 0; m.root = src == 2 ? tune.root[size_t(k)] : src == 1 ? p : 60; o.map.push_back(m); o.rootSource.push_back(src);
        }
    }
    check("range", outside == 0, text("%zu zones inside the wave ROMs, %d outside", o.map.size(), outside));
    // The names only confirm the assignment. They are not required: the firmware may store them packed, and the exact number of waves is the stronger test.
    bool pass = true; for (auto& c : o.checks) if (!c.ok && c.name != "names") pass = false; o.verdict = pass ? WaveScan::Verdict::Verified : WaveScan::Verdict::Partial; return o;
}
WaveScan scanWaves(const RomManager& m, const std::string& sys, const std::string& set, const std::atomic<bool>* stop) {
    std::vector<RomFile> chips; for (const auto& k : kKnownRoms) if (set == k.set) for (const auto& f : m.loaded()) if (f.info == &k) { chips.push_back(f); chips.back().name = k.part; break; }
    WaveScan o; for (const auto& s : m.status()) if ((s.set == sys || s.set == set) && !s.complete()) { std::string t = s.set + " incomplete, missing"; for (auto& p : s.missing) t += " " + p; o.checks.push_back({ "input", false, t }); }
    if (!o.checks.empty()) return o;
    if (sys == "SR") { const auto dir = readSrDirectory(m.image(sys)); if (dir.valid) { o = resolveSrPcm(dir, chips, stop); if (o.verdict == WaveScan::Verdict::Verified || (stop && *stop)) return o; const auto known = o; o = scanWaves(m.image(sys), chips, kFirstWave, kInput1Wave - kFirstWave, stop); if (o.verdict != WaveScan::Verdict::Verified) o = known; return o; } }
    o = scanWaves(m.image(sys), chips, kFirstWave, kInput1Wave - kFirstWave, stop); for (auto& f : m.loaded()) if (f.info && (sys == f.info->set || set == f.info->set)) o.layout.push_back(std::string("source: ") + f.info->part + " sha1 " + f.sha1); return o;
}
std::string scanKey(const RomManager& m) {
    std::string s = "scan 2"; for (const char* set : { "SR", "SR waves" }) { bool ok = false; for (const auto& q : m.status()) ok = ok || (q.set == set && q.complete()); if (!ok) return {}; for (const auto& k : kKnownRoms) if (std::string(set) == k.set) s += std::string(" ") + std::string(k.sha1).substr(0, 12); } return s;
}
std::string WaveScan::csv() const {
    std::string s = "# KORG WAVESTATION wave map, made automatically from the user's ROMs. " + std::string(verdict == Verdict::Verified ? "All checks passed.\n" : "NOT VERIFIED: do not use as an original map.\n"); for (auto& c : checks) s += "# " + std::string(c.ok ? "ok    " : "FAILED ") + c.name + ": " + c.detail + "\n"; for (auto& l : layout) s += "# " + l + "\n";
    s += "wave,rom,offset,length,loopStart,loopEnd,format,rate,root,hiKey,rootSource,fixed,level,cutoff,name\n"; static const char* const src[] = { "unknown", "measured", "directory" };
    for (size_t i = 0; i < map.size(); ++i) { const auto& e = map[i]; const auto n = names.find(e.wave); s += text("%d,", e.wave) + e.rom + text(",%d,%d,%d,%d,", e.offset, e.length, e.loopStart, e.loopEnd) + e.format + text(",%.0f,%.4f,%d,%s,%d,%.0f,%.0f,\"", e.rate, e.root, e.hiKey, src[rootSource[i]], int(e.fixed), double(e.level), double(e.cutoff)) + (n == names.end() ? std::string() : n->second) + "\"\n"; }
    return s;
}
std::string WaveScan::report() const {
    std::string s = "Automatic wave directory analysis: "; s += verdict == Verdict::Verified ? "VERIFIED\n" : verdict == Verdict::Partial ? "PARTIAL, not used\n" : "NOT FOUND, not used\n"; for (auto& c : checks) s += "  " + std::string(c.ok ? "ok      " : "FAILED  ") + c.name + ": " + c.detail + "\n"; for (auto& l : layout) s += "  " + l + "\n"; return s;
}
}
