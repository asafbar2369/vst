#include "SysEx.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>
namespace ws {
int wireBankToSlot(int w) { static const int t[12] = { 0, 1, 10, 11, 2, 3, 4, 5, 6, 7, 8, 9 }; return w >= 0 && w < 12 ? t[w] : -1; }
int slotToWireBank(int s) { for (int w = 0; w < 12; ++w) if (wireBankToSlot(w) == s) return w; return 0; }
std::vector<uint8_t> nibblise(std::span<const uint8_t> d) { std::vector<uint8_t> v; v.reserve(d.size() * 2); for (uint8_t b : d) { v.push_back(b & 15); v.push_back(b >> 4); } return v; }
std::vector<uint8_t> denibblise(std::span<const uint8_t> d) { std::vector<uint8_t> v; v.reserve(d.size() / 2); for (size_t i = 0; i + 1 < d.size(); i += 2) v.push_back(uint8_t((d[i] & 15) | (d[i + 1] & 15) << 4)); return v; }
uint8_t sysexChecksum(std::span<const uint8_t> n) { unsigned s = 0; for (uint8_t b : n) s += b; return uint8_t(s & 127); }

static std::vector<uint8_t> wrap(int channel, uint8_t type, std::initializer_list<int> head, std::span<const uint8_t> raw) {
    std::vector<uint8_t> m = { 0xF0, 0x42, uint8_t(0x30 | (channel & 15)), 0x28, type };
    for (int h : head) m.push_back(uint8_t(h));
    const auto n = nibblise(raw); m.insert(m.end(), n.begin(), n.end()); m.push_back(sysexChecksum(n)); m.push_back(0xF7); return m;
}

void applySysex(Library& lib, std::span<const uint8_t> m, SysexReport& r, int target) {
    if (m.size() < 6 || m[0] != 0xF0 || m.back() != 0xF7 || m[1] != 0x42 || (m[2] & 0xF0) != 0x30 || m[3] != 0x28) { ++r.ignored; return; }
    ++r.messages;
    const int type = m[4];
    const size_t head = type == 0x40 || type == 0x49 ? 2 : type == 0x4C || type == 0x4D || type == 0x54 ? 1 : 0;
    const bool dump = type == 0x40 || type == 0x49 || type == 0x4C || type == 0x4D || type == 0x50 || type == 0x54 || type == 0x55 || type == 0x5E || type == 0x5A;
    if (!dump) { ++r.ignored; return; }
    if (m.size() < 5 + head + 2) { ++r.malformed; return; }
    const auto nib = m.subspan(5 + head, m.size() - 7 - head);
    if (sysexChecksum(nib) != m[m.size() - 2]) { ++r.badChecksum; r.log.push_back("checksum error, message type " + std::to_string(type) + " rejected"); return; }
    const auto raw = denibblise(nib);
    int slot = head ? wireBankToSlot(m[5]) : -1; if (target >= 0 && head) slot = target;
    auto expect = [&](size_t n) { if (raw.size() == n && (!head || slot >= 0)) return true; ++r.malformed; r.log.push_back("unexpected size " + std::to_string(raw.size()) + " for type " + std::to_string(type)); return false; };
    auto perfs = [&](Bank& b, const uint8_t* p) { std::copy_n(p, kPerfs * kPerfSize, b.perf[0]); b.present = true; r.performances += kPerfs; };
    auto patches = [&](Bank& b, const uint8_t* p) { std::copy_n(p, kPatches * kPatchSize, b.patch[0]); b.present = true; r.patches += kPatches; };
    auto seqs = [&](Bank& b, const uint8_t* p) { std::copy_n(p, kWsBlockSize, b.ws); b.index.rebuild(b.ws); b.present = true; ++r.seqBlocks; };
    switch (type) {
        case 0x40: if (expect(kPatchSize) && m[6] < kPatches) { std::copy(raw.begin(), raw.end(), lib.bank[slot].patch[m[6]]); lib.bank[slot].present = true; ++r.patches; r.lastBank = slot; } break;
        case 0x49: if (expect(kPerfSize) && m[6] < kPerfs) { std::copy(raw.begin(), raw.end(), lib.bank[slot].perf[m[6]]); lib.bank[slot].present = true; ++r.performances; r.lastBank = slot; } break;
        case 0x4C: if (expect(kPatches * kPatchSize)) { patches(lib.bank[slot], raw.data()); r.lastBank = slot; } break;
        case 0x4D: if (expect(kPerfs * kPerfSize)) { perfs(lib.bank[slot], raw.data()); r.lastBank = slot; } break;
        case 0x54: if (expect(kWsBlockSize)) { seqs(lib.bank[slot], raw.data()); r.lastBank = slot; } break;
        case 0x55: case 0x5E: if (expect(kMultisetBlockSize)) { std::copy(raw.begin(), raw.end(), lib.multiset); r.multisets += 16; } break;
        case 0x5A: if (expect(kMtuneBlockSize)) { std::copy(raw.begin(), raw.end(), lib.mtune); r.scales += 12; } break;
        case 0x50: {   // everything: setup blocks, then RAM1/RAM2 performances, patches and sequences. Located from the end.
            constexpr size_t body = 2 * (kPerfs * kPerfSize + kPatches * kPatchSize + kWsBlockSize);
            if (raw.size() < body) { ++r.malformed; break; }
            const uint8_t* p = raw.data() + (raw.size() - body);
            for (int b = 0; b < 2; ++b, p += kPerfs * kPerfSize) perfs(lib.bank[b], p);
            for (int b = 0; b < 2; ++b, p += kPatches * kPatchSize) patches(lib.bank[b], p);
            for (int b = 0; b < 2; ++b, p += kWsBlockSize) seqs(lib.bank[b], p);
            r.lastBank = 0; break;
        }
        default: break;
    }
}
SysexReport importSysex(Library& lib, std::span<const uint8_t> f, int target) {
    SysexReport r;
    for (size_t i = 0; i < f.size();) {
        if (f[i] != 0xF0) { ++i; continue; }
        size_t e = i + 1; while (e < f.size() && f[e] < 0x80) ++e;
        if (e < f.size() && f[e] == 0xF7) { applySysex(lib, f.subspan(i, e - i + 1), r, target); i = e + 1; }
        else { ++r.malformed; r.log.push_back("unterminated message at byte " + std::to_string(i)); i = e; }
    }
    if (const int from = target >= 0 && target < kNumBanks && !r.badChecksum && !r.malformed ? completeBank(f) : -1; from >= 0 && from != target) { r.rebased = rebaseBank(lib.bank[target], from, target); if (r.rebased) r.log.push_back(std::to_string(r.rebased) + " references to its own bank now say " + kBankNames[target]); }
    return r;
}
int completeBank(std::span<const uint8_t> f) {
    int slot = -1, types = 0; for (size_t i = 0; i + 6 < f.size(); ++i) { if (f[i] != 0xF0 || f[i + 1] != 0x42 || f[i + 3] != 0x28) continue; const int t = f[i + 4] == 0x4C ? 1 : f[i + 4] == 0x4D ? 2 : f[i + 4] == 0x54 ? 4 : 0; if (!t) continue; const int s = wireBankToSlot(f[i + 5]); if (s < 0 || (slot >= 0 && s != slot)) return -1; slot = s; types |= t; }
    return types == 7 ? slot : -1;
}
int rebaseBank(Bank& b, int from, int to) {
    int n = 0; for (auto& p : b.perf) for (int q = 0; q < 8; ++q) if (auto* k = partBlock(p, q); partUsed(k) && partBank(k) == from) { setPartPatch(k, to, k[1]); ++n; }
    for (auto& p : b.patch) for (int w = 0; w < 4; ++w) if (patchWaveBank(p, w) == from) { setPatchWaveBank(p, w, to); const int nw = patchWaves(p); n += patchWaveNumber(p, w) < kFirstWave && (nw == 2 ? w == 0 || w == 2 : w < nw); }
    return n;
}
std::vector<FileReport> importLibrary(Library& lib, std::vector<NamedData> files) {
    std::vector<FileReport> out; std::vector<int> from; for (auto& f : files) from.push_back(completeBank(f.data));
    for (int pass = 0; pass < 2; ++pass) for (size_t i = 0; i < files.size(); ++i) {
        if ((from[i] >= 3) != (pass == 0)) continue;
        FileReport r{ files[i].name, {} }; std::string up = r.name; for (auto& c : up) c = char(std::toupper(uint8_t(c))); const int target = from[i] >= 0 && from[i] < 2 && up.find("RAM3") != std::string::npos ? 2 : -1; bool copy = false;
        if (from[i] >= 0 && from[i] < 3) { auto t = std::make_unique<Library>(); importSysex(*t, files[i].data); auto& k = t->bank[from[i]]; int at = from[i];
            for (int b = 3; b < kCardBank && !copy; ++b) if (auto& x = lib.bank[b]; x.present) { rebaseBank(k, at, b); at = b; copy = !std::memcmp(k.perf, x.perf, sizeof x.perf) && !std::memcmp(k.patch, x.patch, sizeof x.patch) && !std::memcmp(k.ws, x.ws, sizeof x.ws); if (copy) { r.report.skipped = true; r.report.log.push_back(std::string("the same bank as ") + kBankNames[b] + ", which is loaded already; skipped"); } } }
        if (!copy) r.report = importSysex(lib, files[i].data, target);
        out.push_back(std::move(r));
    }
    return out;
}
std::vector<uint8_t> dumpPatch(const Library& l, int b, int n, int ch) { return wrap(ch, 0x40, { slotToWireBank(b), n }, l.bank[b].patch[n]); }
std::vector<uint8_t> dumpPerformance(const Library& l, int b, int n, int ch) { return wrap(ch, 0x49, { slotToWireBank(b), n }, l.bank[b].perf[n]); }
std::vector<uint8_t> dumpAllPatches(const Library& l, int b, int ch) { return wrap(ch, 0x4C, { slotToWireBank(b) }, { l.bank[b].patch[0], size_t(kPatches * kPatchSize) }); }
std::vector<uint8_t> dumpAllPerformances(const Library& l, int b, int ch) { return wrap(ch, 0x4D, { slotToWireBank(b) }, { l.bank[b].perf[0], size_t(kPerfs * kPerfSize) }); }
std::vector<uint8_t> dumpWaveSequences(const Library& l, int b, int ch) { return wrap(ch, 0x54, { slotToWireBank(b) }, l.bank[b].ws); }
std::vector<uint8_t> dumpMultisets(const Library& l, int ch) { return wrap(ch, 0x5E, {}, l.multiset); }
std::vector<uint8_t> dumpScales(const Library& l, int ch) { return wrap(ch, 0x5A, {}, l.mtune); }
std::vector<uint8_t> dumpBank(const Library& l, int b, int ch) {
    auto v = dumpAllPerformances(l, b, ch); for (const auto& x : { dumpAllPatches(l, b, ch), dumpWaveSequences(l, b, ch) }) v.insert(v.end(), x.begin(), x.end()); return v;
}
std::vector<uint8_t> answerRequest(const Library& l, std::span<const uint8_t> m, int ch) {
    if (m.size() >= 6 && m[0] == 0xF0 && m[1] == 0x7E && m[3] == 6 && m[4] == 1) return { 0xF0, 0x7E, uint8_t(ch & 15), 6, 2, 0x42, 0x28, 0, 1, 0, 0, 0, 0, 0, 0xF7 };
    if (m.size() < 6 || m[1] != 0x42 || (m[2] & 0xF0) != 0x30 || m[3] != 0x28) return {};
    const int bank = m.size() > 6 ? wireBankToSlot(m[5]) : -1, num = m.size() > 7 ? m[6] : 0;
    switch (m[4]) {
        case 0x10: if (bank >= 0 && num < kPatches) return dumpPatch(l, bank, num, ch); break;
        case 0x19: if (bank >= 0 && num < kPerfs) return dumpPerformance(l, bank, num, ch); break;
        case 0x1C: if (bank >= 0) return dumpAllPatches(l, bank, ch); break;
        case 0x1D: if (bank >= 0) return dumpAllPerformances(l, bank, ch); break;
        case 0x0C: if (bank >= 0) return dumpWaveSequences(l, bank, ch); break;
        case 0x06: return dumpMultisets(l, ch);
        case 0x08: return dumpScales(l, ch);
        default: break;
    }
    return {};
}
}
