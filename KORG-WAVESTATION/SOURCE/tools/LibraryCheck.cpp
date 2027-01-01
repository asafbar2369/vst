#include "LibraryCheck.h"
#include <sstream>
namespace ws {
LibraryCheck checkLibrary(Control& c, std::vector<NamedData> files, std::shared_ptr<const WaveSet> waves) {
    LibraryCheck r; r.romBanks = c.importRomBanks(false); for (auto& [name, q] : c.importLibrary(files)) { auto& i = r.import; if (q.skipped || q.rebased) r.skipped.insert(name); for (auto& l : q.log) l = name + ": " + l; i.messages += q.messages; i.patches += q.patches; i.performances += q.performances; i.seqBlocks += q.seqBlocks; i.multisets += q.multisets; i.scales += q.scales; i.ignored += q.ignored; i.badChecksum += q.badChecksum; i.malformed += q.malformed; i.lastBank = q.lastBank; i.log.insert(i.log.end(), q.log.begin(), q.log.end()); }
    auto& lib = c.library(); auto range = [&](const char* where, const uint8_t* d, const Field& f) { const int v = getRaw(d, f); if (&f == &kPartFields[ppf::LoVel] && v == 0) return; if (v < f.lo || v > f.hi) { ++r.outOfRange; ++r.fields[std::string(where) + "." + f.id + " = " + std::to_string(v)]; } };
    if (waves) c.setWaveSet(waves);
    for (int b = 0; b < kNumBanks; ++b) if (auto& k = lib.bank[b]; k.present) {
        r.banks.push_back(kBankNames[b]); r.steps += countSteps(k.ws);
        for (auto& p : k.perf) {
            ++r.performances; FxConfig x; decodeFx(p + kFxOffset, x); uint8_t e[kFxBlockSize]; std::copy_n(p + kFxOffset, kFxBlockSize, e); encodeFx(x, e); r.fxChanged += !std::equal(e, e + kFxBlockSize, p + kFxOffset); for (auto& s : x.fx) r.fxTypes.insert(s.type);
            for (auto& s : x.fx) { const auto& g = kFxGroups[size_t(kFxTypes[size_t(std::clamp(s.type, 0, 55))].group)]; for (int i = 0; i < g.numParams; ++i) if (s.p[size_t(i)] < g.params[i].lo || s.p[size_t(i)] > g.params[i].hi) { ++r.outOfRange; ++r.fields["effect " + std::to_string(s.type) + "." + g.params[i].name + " = " + std::to_string(s.p[size_t(i)])]; } }
            for (int q = 0; q < 8; ++q) if (partUsed(partBlock(p, q))) for (auto& f : kPartFields) range("part", partBlock(p, q), f);
        }
        for (auto& p : k.patch) {
            ++r.patches; for (auto& f : kPatchFields) range("patch", p, f); const int nw = patchWaves(p); for (int w = 0; w < 4; w += nw == 2 ? 2 : 1) { if (w >= nw && nw != 2) break; for (auto& f : kWaveFields) range("wave", waveBlock(p, w), f); if (const int n = patchWaveNumber(p, w); n >= kFirstWave) r.waves.insert(n); }
            uint8_t e[kPatchSize]; std::copy_n(p, kPatchSize, e); refreshDerived(e); bool diff = false; for (int i = 0; i < kPatchSize; ++i) if (e[i] != p[i]) { diff = true; ++r.derivedAt[i]; } r.derivedChanged += diff;
        }
        std::vector<uint8_t> w(k.ws, k.ws + kWsBlockSize); for (int s = 0; s < kSeqs; ++s) { const auto q = readSequence(k.ws, s); if (q.steps.empty()) continue; ++r.sequences; for (auto& t : q.steps) { r.waves.insert(t.wave); if (t.wave < kFirstWave || t.wave > kInput2Wave || std::abs(t.coarse) > 24 || std::abs(t.fine) > 99 || t.level > 99 || t.duration > kGate) { ++r.outOfRange; ++r.fields["sequence step"]; } }
            if (!writeSequence(w.data(), s, q)) { ++r.seqChanged; continue; } const auto z = readSequence(w.data(), s); r.seqChanged += z.steps.size() != q.steps.size() || z.loopStart != q.loopStart || z.loopEnd != q.loopEnd || z.loopCount != q.loopCount || z.backForth != q.backForth || z.modSrc != q.modSrc || z.modAmt != q.modAmt || z.startStep != q.startStep; }
        for (int n = 0; n < kPerfs; ++n) { std::set<std::string> why; int have = 0, lack = 0; for (auto& d : c.dependencies({ ItemKind::Performance, b, n })) { if (d.id.kind == ItemKind::Wave) ++(d.available ? have : lack); if (!d.available) why.insert(d.problem + (d.id.kind == ItemKind::Wave ? "" : " (" + std::string(kBankNames[d.id.bank]) + ")")); } r.complete += have && !lack; r.partly += have && lack; for (auto& s : why) ++r.missing[s]; }
    }
    // the dump of every bank that came in as a complete message has to contain the same bytes
    r.exportChanged = 0; std::set<int> seen; for (auto f = files.rbegin(); f != files.rend(); ++f) if (!r.skipped.count(f->name)) {   // not what went to another slot
        const auto& d = f->data;
        for (size_t i = 0; i + 6 < d.size();) { size_t e = i; while (e < d.size() && d[e] != 0xF7) ++e; if (e == d.size()) break; const int t = d[i + 4], s = wireBankToSlot(d[i + 5]); std::vector<uint8_t> x; if (s >= 0 && seen.insert(t << 8 | s).second) x = t == 0x4C ? dumpAllPatches(lib, s) : t == 0x4D ? dumpAllPerformances(lib, s) : t == 0x54 ? dumpWaveSequences(lib, s) : x; if (!x.empty() && x.size() == e - i + 1) for (size_t k = 5; k < x.size(); ++k) r.exportChanged += x[k] != d[i + k]; i = e + 1; }
    }
    if (waves) {
        Synth y; y.prepare(48000, true); y.engine.setLibrary(&lib); y.engine.setWaves(waves.get()); y.engine.setGlobals(c.globals); std::string why; const auto fx = ChipEffects::create(c.roms, why); y.engine.setChipEffects(fx.get()); std::vector<float> o[4]; for (auto& v : o) v.resize(480); float* p[4] = { o[0].data(), o[1].data(), o[2].data(), o[3].data() };
        for (int b = 0; b < kNumBanks; ++b) if (lib.bank[b].present) for (int n = 0; n < kPerfs; ++n) {
            y.engine.selectPerformance(b, n); y.reset(); double e = 0; bool bad = false; const MidiEvent on[3] = { { 0, 0x90, 48, 100 }, { 0, 0x90, 60, 100 }, { 0, 0x90, 67, 100 } };
            // the level without DC, which the distortion programs have
            for (int i = 0; i < 30; ++i) { y.process(p, nullptr, 480, on, i == 0 ? 3 : 0); for (auto& v : o) { double m = 0, q = 0; for (float s : v) { m += s; q += double(s) * s; bad |= !std::isfinite(s) || std::abs(s) > 8; } e += std::max(0.0, q - m * m / 480); } } ++r.rendered; r.broken += bad; r.silent += e < 1e-9;
        }
    }
    return r;
}
std::string LibraryCheck::report(bool names, const Control& c) const {
    std::ostringstream o; if (romBanks) o << romBanks << " banks from the SR firmware\n"; o << "SysEx: " << import.messages << " messages, " << import.badChecksum << " checksum errors, " << import.malformed << " malformed, " << import.ignored << " not program data\nBanks:"; for (auto& b : banks) o << " " << b; o << "\n" << performances << " performances, " << patches << " patches, " << sequences << " wave sequences with " << steps << " steps, " << import.multisets << " multisets, " << import.scales << " scales\n";
    for (auto& l : import.log) o << "  " << l << "\n"; o << "Values outside their documented range: " << outOfRange << "\n"; for (auto& [f, n] : fields) o << "  " << f << ": " << n << "\n";
    o << "Effect blocks that change when encoded again: " << fxChanged << "\nWave sequences that change when written again: " << seqChanged << "\nPatches whose derived bytes differ: " << derivedChanged << "\n"; for (auto& [b, n] : derivedAt) o << "  byte " << b << ": " << n << "\n";
    o << "Bytes that differ when dumped again: " << exportChanged << "\nPCM waves in use: " << waves.size() << "\nEffect types in use: " << fxTypes.size() << "\n"; for (auto& [m, n] : missing) o << "Not available in " << n << " performances: " << m << "\n"; o << "Performances with all their waves: " << complete << ", with some of them: " << partly << "\n"; if (rendered) o << "Rendered: " << rendered << ", silent " << silent << ", broken " << broken << "\n";
    if (names) for (auto k : { ItemKind::Performance, ItemKind::Patch, ItemKind::WaveSequence }) { o << (k == ItemKind::Performance ? "\nPERFORMANCES\n" : k == ItemKind::Patch ? "\nPATCHES\n" : "\nWAVE SEQUENCES\n"); for (auto& i : c.list(k)) if (const_cast<Control&>(c).library().bank[i.id.bank].present) o << "  " << kBankNames[i.id.bank] << " " << i.id.num << "  " << i.name << "\n"; }
    return o.str();
}
}
