#include "Control.h"
#include "Substitutes.h"
#include "SrFirmware.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <functional>
#include <sstream>
namespace ws {
using LibPayload = PayloadOf<std::unique_ptr<Library>>; using WavePayload = PayloadOf<std::shared_ptr<const WaveSet>>; using FxPayload = PayloadOf<std::unique_ptr<ChipEffects>>; using Bytes = PayloadOf<std::vector<uint8_t>>;

Link::~Link() { Command c; while (in.pop(c)) delete c.p; for (auto& w : waiting) delete w.p; Payload* p; while (out.pop(p)) delete p; delete lib; delete waves; delete effects; }
void Link::send(Command c) { if (c.op == Command::Midi && waiting.size() > 4096) return; waiting.push_back(c); collect(); }
void Link::collect() { Payload* p; while (out.pop(p)) delete p; while (!waiting.empty() && in.push(waiting.front())) waiting.pop_front(); }
void Link::retire(Payload* p) { if (p) out.push(p); }        // cannot fill: at most as many payloads are in flight as commands, and apply() checks for room
void Link::apply(Synth& s) {
    auto& e = s.engine; Command c;
    while (!out.full() && in.pop(c)) {
        switch (c.op) {
            case Command::SetLibrary: e.setLibrary(static_cast<LibPayload*>(c.p)->v.get()); std::swap(lib, c.p); break;
            case Command::SetWaves: e.setWaves(static_cast<WavePayload*>(c.p)->v.get()); std::swap(waves, c.p); break;
            case Command::SetEffects: e.setChipEffects(static_cast<FxPayload*>(c.p)->v.get()); std::swap(effects, c.p); break;
            case Command::Perf: e.setPerformanceBuffer(static_cast<Bytes*>(c.p)->v.data()); break;
            case Command::Patch: e.setPatchBuffer(c.a, c.b, c.p ? static_cast<Bytes*>(c.p)->v.data() : nullptr); break;
            case Command::WsBlock: if (auto* l = e.library()) { auto& b = l->bank[c.a]; std::copy_n(static_cast<Bytes*>(c.p)->v.data(), kWsBlockSize, b.ws); b.index.rebuild(b.ws); } break;
            case Command::SetGlobals: base = static_cast<PayloadOf<Globals>*>(c.p)->v; break;
            case Command::Select: e.selectPerformance(c.a, c.b); break;
            case Command::Mute: e.setMuteMask(c.a); break;
            case Command::SoloPart: e.setSoloPart(c.a); break;
            case Command::SoloStep: e.setSoloStep(c.a); break;
            case Command::Calibrate: e.setCalibration(static_cast<PayloadOf<Calibration>*>(c.p)->v); break;
            case Command::Midi: e.midi(uint8_t(c.a), uint8_t(c.b), uint8_t(c.c)); break;
            case Command::AllOff: e.allNotesOff(c.a != 0); break;
        }
        retire(c.p);
    }
}
void Link::publish(const Synth& s) {
    const auto& e = s.engine; const auto d = e.display(); voices.store(e.activeVoices(), std::memory_order_relaxed); mixX.store(d.x, std::memory_order_relaxed); mixY.store(d.y, std::memory_order_relaxed); seqStep.store(d.step, std::memory_order_relaxed); bend.store(e.bend(), std::memory_order_relaxed); wheel.store(e.wheel(), std::memory_order_relaxed);
    for (int i = 0; i < 4; ++i) keys[size_t(i)].store(e.heldKeys(i), std::memory_order_relaxed);
    if (e.programChanges() != lastPc) { lastPc = e.programChanges(); bank.store(e.currentBank()); number.store(e.currentNumber()); selects.fetch_add(1); }
}

Control::Control() : lib(std::make_unique<Library>()) { initPerformance(perf.data()); initPatch(patchBuf.data()); sendLibrary(); globalsChanged(); selectPerformance(0, 0); setWaveSet(std::make_shared<WaveSet>()); }
void Control::sendLibrary() { std::lock_guard g(lock); link.send({ Command::SetLibrary, 0, 0, 0, new LibPayload(std::make_unique<Library>(*lib)) }); }
void Control::sendPerf() { link.send({ Command::Perf, 0, 0, 0, new Bytes(cmp ? std::vector<uint8_t>(lib->bank[curBank].perf[curNum], lib->bank[curBank].perf[curNum] + kPerfSize) : std::vector<uint8_t>(perf.begin(), perf.end())) }); }
void Control::sendPatch() { if (!patchDirty || cmp) link.send({ Command::Patch, -1, -1, 0, nullptr }); else link.send({ Command::Patch, pBank, pNum, 0, new Bytes({ patchBuf.begin(), patchBuf.end() }) }); }
void Control::selectPerformance(int b, int n) {
    std::lock_guard g(lock); curBank = std::clamp(b, 0, kNumBanks - 1); curNum = std::clamp(n, 0, kPerfs - 1); std::copy_n(lib->bank[curBank].perf[curNum], kPerfSize, perf.begin()); perfDirty = cmp = false;
    link.send({ Command::Select, curBank, curNum, 0, nullptr }); followPatch();
}
void Control::followPatch() { if (!patchDirty) for (int p = 0; p < 8; ++p) if (const auto* q = partBlock(perf.data(), p); partUsed(q)) { openPatch(partBank(q), q[1]); break; } }   // the patch pages show the first part's patch, unless one is being edited
void Control::openPatch(int b, int n) { std::lock_guard g(lock); pBank = std::clamp(b, 0, kNumBanks - 1); pNum = std::clamp(n, 0, kPatches - 1); std::copy_n(lib->bank[pBank].patch[pNum], kPatchSize, patchBuf.begin()); patchDirty = false; sendPatch(); }
void Control::setPerformanceName(const std::string& s) { std::lock_guard g(lock); setName(perf.data(), s); perfDirty = true; }
void Control::setPatchName(const std::string& s) { std::lock_guard g(lock); setName(patchBuf.data(), s); patchDirty = true; }
void Control::setPartField(int p, int f, int v) { std::lock_guard g(lock); setRaw(partBlock(perf.data(), p), kPartFields[size_t(f)], v); perfDirty = true; sendPerf(); }
void Control::setPart(int p, int b, int n) { std::lock_guard g(lock); setPartPatch(partBlock(perf.data(), p), b, n); perfDirty = true; sendPerf(); }
void Control::setPartModes(int p, int a, int b, int c) { std::lock_guard g(lock); ws::setPartModes(partBlock(perf.data(), p), a, b, c); perfDirty = true; sendPerf(); }
FxConfig Control::effects() const { std::lock_guard g(lock); FxConfig c; decodeFx(perf.data() + kFxOffset, c); return c; }
// A stereo vocoder takes both effect slots: the slot that was changed is copied to the other one, and leaving it in one slot turns it off in the other.
void Control::setEffects(const FxConfig& in) {
    std::lock_guard g(lock); FxConfig old, c = in; decodeFx(perf.data() + kFxOffset, old); const int k = in.fx[1] == old.fx[1] ? 0 : 1; auto& a = c.fx[k]; auto& b = c.fx[1 - k];
    if (a.type >= 54) b = a; else if (b.type >= 54) b = {};
    encodeFx(c, perf.data() + kFxOffset); perfDirty = true; sendPerf(); }
void Control::touchPatch() { refreshDerived(patchBuf.data(), lib->bank[pBank].patch[pNum]); patchDirty = true; sendPatch(); }
void Control::setPatchField(int f, int v) { std::lock_guard g(lock); setRaw(patchBuf.data(), kPatchFields[size_t(f)], v); touchPatch(); }
void Control::setWaveField(int w, int f, int v) { std::lock_guard g(lock); setRaw(waveBlock(patchBuf.data(), w), kWaveFields[size_t(f)], v); touchPatch(); }
void Control::setWaveNumber(int w, int n) { std::lock_guard g(lock); setPatchWaveNumber(patchBuf.data(), w, n); touchPatch(); }
void Control::setWaveBank(int w, int b) { std::lock_guard g(lock); setPatchWaveBank(patchBuf.data(), w, b); touchPatch(); }
Sequence Control::sequence(int b, int n) const { std::lock_guard g(lock); return readSequence(lib->bank[b].ws, n); }
bool Control::setSequence(int b, int n, const Sequence& s) {
    std::lock_guard g(lock); auto& k = lib->bank[b]; if (!writable(b) || !writeSequence(k.ws, n, s)) return false;
    k.present = true; k.index.rebuild(k.ws); link.send({ Command::WsBlock, b, 0, 0, new Bytes({ k.ws, k.ws + kWsBlockSize }) }); return true;
}
void Control::setMultisetByte(int o, uint8_t v) { std::lock_guard g(lock); if (o >= 0 && o < kMultisetBlockSize) { lib->multiset[o] = v; sendLibrary(); } }
void Control::setScaleByte(int o, uint8_t v) { std::lock_guard g(lock); if (o >= 0 && o < kMtuneBlockSize) { lib->mtune[o] = v; sendLibrary(); } }
void Control::compare(bool on) { std::lock_guard g(lock); cmp = on; sendPerf(); sendPatch(); }
bool Control::writable(int b) const { return b >= 0 && b < kNumBanks && ((modelInfo(globals.model).bankMask >> b) & 1) && (b < 3 ? !protectInternal : b == kCardBank && !protectCard); }
bool Control::writePerformance(int b, int n) { std::lock_guard g(lock); if (!writable(b) || n < 0 || n >= kPerfs) return false; std::copy(perf.begin(), perf.end(), lib->bank[b].perf[n]); lib->bank[b].present = true; sendLibrary(); curBank = b; curNum = n; perfDirty = cmp = false; link.send({ Command::Select, b, n, 0, nullptr }); return true; }
bool Control::writePatch(int b, int n) { std::lock_guard g(lock); if (!writable(b) || n < 0 || n >= kPatches) return false; std::copy(patchBuf.begin(), patchBuf.end(), lib->bank[b].patch[n]); lib->bank[b].present = true; sendLibrary(); pBank = b; pNum = n; patchDirty = cmp = false; sendPatch(); return true; }
void Control::revert() { std::lock_guard g(lock); patchDirty = false; const int b = pBank, n = pNum; selectPerformance(curBank, curNum); openPatch(b, n); }
void Control::globalsChanged() { std::lock_guard g(lock); link.send({ Command::SetGlobals, 0, 0, 0, new PayloadOf<Globals>(globals) }); }
void Control::calibrationChanged() { std::lock_guard g(lock); link.send({ Command::Calibrate, 0, 0, 0, new PayloadOf<Calibration>(calibration) }); }

SysexReport Control::importSysex(std::span<const uint8_t> d, int target) { std::lock_guard g(lock); auto r = ws::importSysex(*lib, d, target); if (r.changed()) { sendLibrary(); if (!perfDirty) selectPerformance(curBank, curNum); if (!patchDirty) openPatch(pBank, pNum); } return r; }
std::vector<FileReport> Control::importLibrary(std::vector<NamedData> f) { std::lock_guard g(lock); auto r = ws::importLibrary(*lib, std::move(f)); if (std::any_of(r.begin(), r.end(), [](auto& x) { return x.report.changed(); })) { sendLibrary(); if (!perfDirty) selectPerformance(curBank, curNum); if (!patchDirty) openPatch(pBank, pNum); } return r; }
int Control::importRomBanks(bool onlyMissing) {
    std::lock_guard g(lock); auto t = std::make_unique<Library>(); if (importSrBanks(*t, roms).banks != 8 && !importPresetBank(*t, roms)) return 0; int n = 0; for (int b = 3; b < kCardBank; ++b) if (t->bank[b].present && (!onlyMissing || !lib->bank[b].present)) { lib->bank[b] = t->bank[b]; ++n; }
    if (n) { sendLibrary(); if (!perfDirty) selectPerformance(curBank, curNum); if (!patchDirty) openPatch(pBank, pNum); } return n;
}
std::vector<uint8_t> Control::exportBank(int b) const { std::lock_guard g(lock); return dumpBank(*lib, b, globals.basicChannel); }
bool Control::handleIncomingSysex(std::span<const uint8_t> m, std::vector<uint8_t>& reply) { std::lock_guard g(lock); reply = answerRequest(*lib, m, globals.basicChannel); if (!reply.empty()) return true;
    if (m.size() >= 8 && m[0] == 0xF0 && m[1] == 0x42 && (m[2] & 0xF0) == 0x30 && m[3] == 0x28 && m[4] >= 0x41 && m[4] <= 0x43) { std::string v; for (size_t i = 7; i < m.size() && v.size() < 16 && m[i] && m[i] != 0xF7; ++i) v += char(m[i]); return parameterChange(m[5] | m[6] << 7, v); }
    if (protectInternal) return false; return importSysex(m).changed(); }
void Control::setWaveSet(std::shared_ptr<const WaveSet> w) { std::lock_guard g(lock); waves = std::move(w); sendWaves(); }
void Control::sendWaves() { auto w = waves; if (standIns && waves->loaded < kPcmWaves) { auto two = std::make_shared<WaveSet>(); two->own = waves; two->standIn = substituteWaves(); w = two; } link.send({ Command::SetWaves, 0, 0, 0, new WavePayload(w) }); }
void Control::setSubstitutes(bool on) { std::lock_guard g(lock); if (on != standIns) { standIns = on; sendWaves(); } }
void Control::installDemos() { std::lock_guard g(lock); auto& k = lib->bank[0]; if (k.present || k.demo) return; makeDemoBank(k, 0); sendLibrary(); if (curBank == 0 && !perfDirty && !patchDirty) { const int b = pBank, n = pNum; selectPerformance(0, curNum); if (b != 0 || n != 0) openPatch(b, n); } else if (!patchDirty) openPatch(pBank, pNum); }
int Control::missingWaves() const {
    std::lock_guard g(lock); std::set<int> missing; auto look = [&](const std::vector<Dependency>& v) { for (const auto& d : v) if (d.id.kind == ItemKind::Wave && !d.available && d.id.num < kInput1Wave) missing.insert(d.id.num); };
    for (int p = 0; p < 8; ++p) if (const auto* b = partBlock(perf.data(), p); partUsed(b)) { const int k = partBank(b); if (patchDirty && k == pBank && b[1] == pNum) { for (int w = 0; w < 4; ++w) if (patchWaves(patchBuf.data()) == 4 || w == 0 || (w == 2 && patchWaves(patchBuf.data()) == 2)) { const int n = patchWaveNumber(patchBuf.data(), w); if (n >= kFirstWave) { if (n < kInput1Wave && !waves->has(n)) missing.insert(n); } else look(dependencies({ ItemKind::WaveSequence, patchWaveBank(patchBuf.data(), w), n })); } } else look(dependencies({ ItemKind::Patch, k, b[1] })); }
    return int(missing.size());
}
void Control::loadWaveMap(const std::string& csv, std::vector<std::string>& errors) { auto m = parseWaveMap(csv); errors = m.errors; auto s = buildFromMap(roms.loaded(), m.entries, errors); if (s->loaded) { std::lock_guard g(lock); waveNames = m.names; setWaveSet(s); } else errors.push_back("no wave was decoded; the current wave memory is unchanged"); }
std::string Control::startChipEffects() {
    std::string why; auto e = ChipEffects::create(roms, why); std::lock_guard g(lock); chipEffects = e != nullptr;
    if (e) { uint8_t b[kFxBlockSize]; std::copy_n(perf.data() + kFxOffset, kFxBlockSize, b); FxConfig c; decodeFx(b, c); encodeFx(c, b); e->load(b); e->settle(); }
    link.send({ Command::SetEffects, 0, 0, 0, new FxPayload(std::move(e)) }); return why;
}
WaveScan Control::loadExpansion() { auto o = scanExpansion(roms); if (o.verdict == WaveScan::Verdict::Verified) { std::vector<std::string> e; loadWaveMap(o.csv(), e); for (auto& t : e) o.checks.push_back({ "loading", false, t }); } return o; }
std::string Control::nameOfWave(int n) const { const auto it = waveNames.find(n); return it != waveNames.end() ? it->second : waveName(n); }
void Control::poll() { std::lock_guard g(lock); link.collect(); const int s = link.selects.load(); if (s != seenSelects) { seenSelects = s; const int b = link.bank.load(), n = link.number.load(); if (b != curBank || n != curNum) { curBank = b; curNum = n; std::copy_n(lib->bank[b].perf[n], kPerfSize, perf.begin()); perfDirty = cmp = false; followPatch(); } } }

static std::string itemName(const Control& c, const Library& l, ItemId i) { const auto& b = l.bank[i.kind == ItemKind::Wave ? 0 : i.bank]; switch (i.kind) { case ItemKind::Performance: return getName(b.perf[i.num]); case ItemKind::Patch: return getName(b.patch[i.num]); case ItemKind::WaveSequence: return getName(b.ws + 8528 + 8 * i.num, 8); default: return c.nameOfWave(i.num); } }
std::vector<Item> Control::list(ItemKind k, int bank) const {
    std::lock_guard g(lock); std::vector<Item> v; auto add = [&](ItemId i) { const auto c = category.find(i); v.push_back({ i, itemName(*this, *lib, i), c == category.end() ? "" : c->second, favourites.count(i) > 0 }); };
    if (k == ItemKind::Wave) { for (int n = kFirstWave; n < int(waves->waves.size()); ++n) if (!waves->waves[size_t(n)].zones.empty()) add({ k, 0, n }); return v; }
    const int count = k == ItemKind::Performance ? kPerfs : k == ItemKind::Patch ? kPatches : kSeqs;
    for (int b = 0; b < kNumBanks; ++b) if ((bank < 0 || bank == b) && (lib->bank[b].present || lib->bank[b].demo) && ((modelInfo(globals.model).bankMask >> b) & 1)) for (int n = 0; n < (lib->bank[b].present ? count : std::min(count, kDemos)); ++n) if (k != ItemKind::WaveSequence || lib->bank[b].index.count[size_t(n)]) add({ k, b, n });
    return v;
}
std::vector<Item> Control::search(const std::string& t, std::optional<ItemKind> only, bool fav, const std::string& cat) const {
    auto low = [](std::string s) { for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c))); return s; }; const auto q = low(t); std::vector<Item> r;
    for (auto k : { ItemKind::Performance, ItemKind::Patch, ItemKind::WaveSequence, ItemKind::Wave }) if (!only || *only == k) for (auto& i : list(k)) if (low(i.name).find(q) != std::string::npos && (!fav || i.favourite) && (cat.empty() || i.category == cat)) r.push_back(i);
    return r;
}
void Control::setFavourite(ItemId i, bool on) { std::lock_guard g(lock); if (on) favourites.insert(i); else favourites.erase(i); }
void Control::setCategory(ItemId i, const std::string& s) { std::lock_guard g(lock); if (s.empty()) category.erase(i); else category[i] = s; }
std::set<std::string> Control::categories() const { std::lock_guard g(lock); std::set<std::string> s; for (auto& [i, c] : category) s.insert(c); return s; }
std::vector<Dependency> Control::dependencies(ItemId root) const {
    std::lock_guard g(lock); std::vector<Dependency> v; std::set<ItemId> seen; const auto& mi = modelInfo(globals.model);
    std::function<void(ItemId)> visit = [&](ItemId i) {
        if (!seen.insert(i).second) return;
        if (i != root) {
            Dependency d{ i, itemName(*this, *lib, i), true, "" };
            if (i.kind == ItemKind::Wave) { if (i.num >= kInput1Wave) { d.available = mi.analogIn; d.problem = mi.analogIn ? "" : "analog input: A/D only"; } else if (!mi.expandedWaves && i.num > kLastOriginalWave) { d.available = false; d.problem = "not in this model's wave ROM"; } else if (i.num >= int(waves->waves.size()) || waves->waves[size_t(i.num)].zones.empty()) { d.available = false; d.problem = "PCM not loaded"; } }
            else if (!((mi.bankMask >> i.bank) & 1)) { d.available = false; d.problem = "bank not on this model"; } else if (!lib->bank[i.bank].present && !lib->bank[i.bank].demo) { d.available = false; d.problem = "bank not loaded"; }
            else if (i.kind == ItemKind::WaveSequence && !lib->bank[i.bank].index.count[size_t(i.num)]) { d.available = false; d.problem = "empty wave sequence"; }
            v.push_back(d);
        }
        const auto& b = lib->bank[i.kind == ItemKind::Wave ? 0 : i.bank];
        if (i.kind == ItemKind::Performance) { for (int p = 0; p < 8; ++p) if (const auto* q = partBlock(b.perf[i.num], p); partUsed(q)) visit({ ItemKind::Patch, partBank(q), q[1] }); }
        else if (i.kind == ItemKind::Patch) { const auto* p = b.patch[i.num]; const int nw = patchWaves(p); for (int w = 0; w < nw; ++w) { const int pw = nw == 2 && w ? 2 : w, n = patchWaveNumber(p, pw); if (n < kFirstWave) visit({ ItemKind::WaveSequence, patchWaveBank(p, pw), n }); else visit({ ItemKind::Wave, 0, n }); } }
        else if (i.kind == ItemKind::WaveSequence) for (const auto& s : readSequence(b.ws, i.num).steps) visit({ ItemKind::Wave, 0, s.wave });
    };
    visit(root); return v;
}
std::vector<std::vector<ItemId>> Control::duplicates(ItemKind k) const {
    std::map<std::string, std::vector<ItemId>> by; std::lock_guard g(lock);
    for (auto& i : list(k)) { const auto& b = lib->bank[i.id.bank]; std::string h; if (k == ItemKind::Performance) h = sha1Hex(b.perf[i.id.num] + 16, kPerfSize - 16); else if (k == ItemKind::Patch) h = sha1Hex(b.patch[i.id.num] + 16, kPatchSize - 16); else if (k == ItemKind::WaveSequence) { std::vector<uint8_t> t; const auto q = readSequence(b.ws, i.id.num); for (int x : { q.loopStart, q.loopEnd, q.loopCount, int(q.backForth), q.startStep, q.modSrc, q.modAmt }) t.push_back(uint8_t(x)); for (auto& s : q.steps) for (int x : { s.wave, s.coarse, s.fine, s.level, s.duration, s.xfade }) { t.push_back(uint8_t(x >> 8)); t.push_back(uint8_t(x)); } h = sha1Hex(t.data(), t.size()); } else continue; by[h].push_back(i.id); }
    std::vector<std::vector<ItemId>> r; for (auto& [h, v] : by) if (v.size() > 1) r.push_back(v); return r;
}
std::string Control::manifestJson() const {
    std::lock_guard g(lock); std::ostringstream o; auto q = [](const std::string& s) { std::string r = "\""; for (char c : s) { if (c == '"' || c == '\\') r += '\\'; r += c; } return r + "\""; };
    o << "{\n \"model\": " << q(kModelNames[int(globals.model)]) << ",\n \"waveMemory\": " << q(waves->label) << ",\n \"wavesLoaded\": " << waves->loaded << ",\n \"banks\": [";
    bool first = true; for (int b = 0; b < kNumBanks; ++b) if (const auto& k = lib->bank[b]; k.present) {
        o << (first ? "\n" : ",\n") << "  {\"bank\": " << q(kBankNames[b]) << ", \"sha256Performances\": " << q(sha256Hex(k.perf[0], sizeof k.perf)) << ", \"sha256Patches\": " << q(sha256Hex(k.patch[0], sizeof k.patch)) << ", \"sha256WaveSequences\": " << q(sha256Hex(k.ws, sizeof k.ws)) << ", \"sequenceSteps\": " << countSteps(k.ws); first = false;
        const std::pair<const char*, ItemKind> parts[3] = { { "performances", ItemKind::Performance }, { "patches", ItemKind::Patch }, { "waveSequences", ItemKind::WaveSequence } };
        for (auto& [n, kd] : parts) { o << ",\n   \"" << n << "\": ["; bool f2 = true; for (auto& i : list(kd, b)) { int miss = 0; for (auto& d : dependencies(i.id)) miss += !d.available; o << (f2 ? "" : ", ") << "{\"number\": " << i.id.num << ", \"name\": " << q(i.name) << ", \"missingDependencies\": " << miss << "}"; f2 = false; } o << "]"; }
        o << "}";
    }
    o << "\n ]\n}\n"; return o.str();
}

// State: "WSST", version, then tagged chunks (tag, 32-bit length). Unknown chunks are skipped.
std::vector<uint8_t> Control::save() const {
    std::lock_guard g(lock); std::vector<uint8_t> v = { 'W', 'S', 'S', 'T', 1 }; auto chunk = [&](const char* t, const std::vector<uint8_t>& d) { v.insert(v.end(), t, t + 4); for (int i = 0; i < 4; ++i) v.push_back(uint8_t(d.size() >> (8 * i))); v.insert(v.end(), d.begin(), d.end()); };
    for (int b = 0; b < kNumBanks; ++b) if (const auto& k = lib->bank[b]; k.present) { std::vector<uint8_t> d = { uint8_t(b) }; d.insert(d.end(), k.perf[0], k.perf[0] + sizeof k.perf); d.insert(d.end(), k.patch[0], k.patch[0] + sizeof k.patch); d.insert(d.end(), k.ws, k.ws + sizeof k.ws); chunk("BANK", d); }
    chunk("MULT", { lib->multiset, lib->multiset + sizeof lib->multiset }); chunk("TUNE", { lib->mtune, lib->mtune + sizeof lib->mtune });
    std::ostringstream o; const auto& q = globals; o << int(q.model) << ' ' << int(q.midiMode) << ' ' << q.basicChannel << ' ' << q.multiset << ' ' << q.masterTuneCents << ' ' << q.transpose << ' ' << q.bendRange << ' ' << q.velocityCurve << ' ' << q.seqMidiSync << ' ' << q.midi1Cc << ' ' << q.midi2Cc << ' ' << q.fxBypass << ' ' << q.analog[0].level << ' ' << q.analog[0].bus << ' ' << q.analog[1].level << ' ' << q.analog[1].bus << ' ' << protectInternal << ' ' << protectCard;
    const auto s = o.str(); chunk("GLOB", { s.begin(), s.end() });
    chunk("EDIT", [&] { std::vector<uint8_t> d = { uint8_t(curBank), uint8_t(curNum), uint8_t(perfDirty), uint8_t(pBank), uint8_t(pNum), uint8_t(patchDirty) }; d.insert(d.end(), perf.begin(), perf.end()); d.insert(d.end(), patchBuf.begin(), patchBuf.end()); return d; }());
    std::vector<uint8_t> f; for (auto& i : favourites) f.insert(f.end(), { uint8_t(i.kind), uint8_t(i.bank), uint8_t(i.num >> 8), uint8_t(i.num) }); chunk("FAVS", f);
    std::vector<uint8_t> c; for (auto& [i, n] : category) { c.insert(c.end(), { uint8_t(i.kind), uint8_t(i.bank), uint8_t(i.num >> 8), uint8_t(i.num), uint8_t(std::min<size_t>(n.size(), 255)) }); c.insert(c.end(), n.begin(), n.begin() + long(std::min<size_t>(n.size(), 255))); } chunk("CATS", c);
    return v;
}
bool Control::load(std::span<const uint8_t> d) {
    if (d.size() < 5 || !std::equal(d.begin(), d.begin() + 4, "WSST") || d[4] != 1) return false;
    std::lock_guard g(lock); auto l = std::make_unique<Library>(); std::set<ItemId> fav; std::map<ItemId, std::string> cat; Globals gl = globals; bool pi = protectInternal, pc = protectCard; std::vector<uint8_t> edit;
    auto valid = [](ItemId i) { return int(i.kind) <= 3 && i.bank < kNumBanks; };
    for (size_t i = 5; i < d.size();) {
        if (d.size() - i < 8) return false;
        const size_t len = d[i + 4] | d[i + 5] << 8 | d[i + 6] << 16 | size_t(d[i + 7]) << 24; const std::string tag(d.begin() + long(i), d.begin() + long(i + 4)); i += 8; if (len > d.size() - i) return false; const auto c = d.subspan(i, len); i += len;
        if (tag == "BANK") { constexpr size_t n = 1 + kPerfs * kPerfSize + kPatches * kPatchSize + kWsBlockSize; if (len != n || c[0] >= kNumBanks) return false; auto& b = l->bank[c[0]]; const uint8_t* p = c.data() + 1; std::copy_n(p, sizeof b.perf, b.perf[0]); p += sizeof b.perf; std::copy_n(p, sizeof b.patch, b.patch[0]); p += sizeof b.patch; std::copy_n(p, sizeof b.ws, b.ws); b.index.rebuild(b.ws); b.present = true; }
        else if (tag == "MULT") { if (len != sizeof l->multiset) return false; std::copy(c.begin(), c.end(), l->multiset); } else if (tag == "TUNE") { if (len != sizeof l->mtune) return false; std::copy(c.begin(), c.end(), l->mtune); }
        else if (tag == "GLOB") { std::istringstream s(std::string(c.begin(), c.end())); int m = 3, mm = 0; Globals t; s >> m >> mm >> t.basicChannel >> t.multiset >> t.masterTuneCents >> t.transpose >> t.bendRange >> t.velocityCurve >> t.seqMidiSync >> t.midi1Cc >> t.midi2Cc >> t.fxBypass >> t.analog[0].level >> t.analog[0].bus >> t.analog[1].level >> t.analog[1].bus >> pi >> pc; if (!s) return false; t.model = Model(std::clamp(m, 0, 3)); t.midiMode = MidiMode(std::clamp(mm, 0, 3)); t.basicChannel &= 15; t.multiset &= 15; gl = t; }
        else if (tag == "EDIT") { if (len != 6 + kPerfSize + kPatchSize || c[0] >= kNumBanks || c[1] >= kPerfs || c[3] >= kNumBanks || c[4] >= kPatches) return false; edit.assign(c.begin(), c.end()); }
        else if (tag == "FAVS") { for (size_t k = 0; k + 4 <= len; k += 4) if (ItemId x{ ItemKind(c[k]), c[k + 1], c[k + 2] << 8 | c[k + 3] }; valid(x)) fav.insert(x); }
        else if (tag == "CATS") for (size_t k = 0; k + 5 <= len;) { const ItemId x{ ItemKind(c[k]), c[k + 1], c[k + 2] << 8 | c[k + 3] }; const size_t n = c[k + 4]; k += 5; if (n > len - k) return false; if (valid(x)) cat[x] = std::string(c.begin() + long(k), c.begin() + long(k + n)); k += n; }
    }
    lib = std::move(l); favourites = std::move(fav); category = std::move(cat); globals = gl; protectInternal = pi; protectCard = pc; sendLibrary(); globalsChanged(); patchDirty = false; cmp = false;
    if (!edit.empty()) { selectPerformance(edit[0], edit[1]); openPatch(edit[3], edit[4]); if (edit[2]) { std::copy_n(edit.begin() + 6, kPerfSize, perf.begin()); perfDirty = true; sendPerf(); } if (edit[5]) { std::copy_n(edit.begin() + 6 + kPerfSize, kPatchSize, patchBuf.begin()); patchDirty = true; sendPatch(); } } else selectPerformance(0, 0);
    return true;
}
}
