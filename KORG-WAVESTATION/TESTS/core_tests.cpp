// Core tests. No Korg data is involved; every signal and program comes from Fixtures.h.
#include <complex>
#include "LibraryCheck.h"
#include "H16.h"
#include "AbTest.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include "Fixtures.h"
#include "Substitutes.h"
#include "FirmwareAnalysis.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
using namespace ws;
static thread_local bool watch = false; static thread_local long allocs = 0;
static void* take(size_t n) { if (watch) ++allocs; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { if (watch) ++allocs; return std::malloc(n ? n : 1); }          // std::stable_sort
void* operator new(size_t n) { return take(n); } void* operator new[](size_t n) { return take(n); }
void operator delete(void* p) noexcept { if (watch) ++allocs; std::free(p); } void operator delete[](void* p) noexcept { if (watch) ++allocs; std::free(p); }
void operator delete(void* p, size_t) noexcept { if (watch) ++allocs; std::free(p); } void operator delete[](void* p, size_t) noexcept { if (watch) ++allocs; std::free(p); }
static int fails = 0, checks = 0; static bool skipped = false;
static bool check(bool ok, const char* expr, int line, const std::string& info = "") { ++checks; if (!ok && ++fails < 60) std::printf("    FAIL line %d: %s  %s\n", line, expr, info.c_str()); return ok; }
#define CHECK(x) check((x), #x, __LINE__)
#define CHECKI(x, i) check((x), #x, __LINE__, (i))
static std::string str(double v) { return std::to_string(v); }

// A playable set-up: one part, one patch, one or more waves of the fixture.
struct Rig {
    std::unique_ptr<Library> lib = std::make_unique<Library>(); std::shared_ptr<const WaveSet> w = fixture::waves(); Synth s; uint8_t* patch; uint8_t* perf; double rate;
    explicit Rig(double r = 48000, bool dac = false) : rate(r) {
        patch = lib->bank[0].patch[0]; perf = lib->bank[0].perf[0]; lib->bank[0].present = true; initPatch(patch); initPerformance(perf);
        for (int p = 0; p < 8; ++p) setPartPatch(partBlock(perf, p), 0, -1);
        auto* b = partBlock(perf, 0); setPartPatch(b, 0, 0); part(ppf::Level, 99); part(ppf::Output, 50); part(ppf::LoKey, 0); part(ppf::HiKey, 127); part(ppf::LoVel, 0); part(ppf::HiVel, 127); setPartModes(b, 3, 0, 2);
        FxConfig fx; fx.mix3 = fx.mix4 = 0; encodeFx(fx, perf + kFxOffset); g(pf::NumWaves, 0);
        for (int k = 0; k < 4; ++k) { setPatchWaveNumber(patch, k, 32); for (auto f : { wf::S1PitchAmt, wf::S2PitchAmt, wf::S1FilterAmt, wf::S2FilterAmt, wf::KeyFilter, wf::PegAmt, wf::VelPegA, wf::VelAegA, wf::VelAegR, wf::KeyAegR, wf::S1AmpAmt, wf::S2AmpAmt, wf::Exciter, wf::KeyPan, wf::VelPan, wf::Coarse, wf::Fine }) v(k, f, 0); v(k, wf::Slope, 50); v(k, wf::Cutoff, 99); v(k, wf::Level, 99); v(k, wf::AegRate1, 0); v(k, wf::AegRate2, 0); v(k, wf::AegRate3, 0); v(k, wf::AegRate4, 0); for (int l = 0; l < 4; ++l) v(k, wf::AegLevel0 + l, 99); }
        s.prepare(r, dac); s.engine.setWaves(w.get()); s.engine.setLibrary(lib.get()); go();
    }
    void part(int f, int x, int p = 0) { setRaw(partBlock(perf, p), kPartFields[size_t(f)], x); } void g(int f, int x) { setRaw(patch, kPatchFields[size_t(f)], x); } void v(int k, int f, int x) { setRaw(waveBlock(patch, k), kWaveFields[size_t(f)], x); }
    void go() { refreshDerived(patch); lib->bank[0].index.rebuild(lib->bank[0].ws); s.engine.selectPerformance(0, 0); }
    std::array<std::vector<float>, 4> run(double sec, std::vector<MidiEvent> ev = {}, int block = 128, std::function<void(int)> each = {}) {
        const int n = int(sec * rate); std::array<std::vector<float>, 4> o; for (auto& x : o) x.resize(size_t(n)); size_t e = 0;
        for (int i = 0; i < n; i += block) { if (each) each(i); const int k = std::min(block, n - i); std::vector<MidiEvent> now; while (e < ev.size() && ev[e].offset < i + k) { now.push_back(ev[e]); now.back().offset -= i; ++e; } float* p[4] = { &o[0][size_t(i)], &o[1][size_t(i)], &o[2][size_t(i)], &o[3][size_t(i)] }; s.process(p, nullptr, k, now.data(), int(now.size())); } return o;
    }
};
static double rms(const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += double(x[i]) * x[i]; return std::sqrt(s / double(b - a)); }
static double freq(const std::vector<float>& x, double rate, size_t a, size_t b) { double first = -1, last = 0; int n = 0; for (size_t i = a + 1; i < b; ++i) if (x[i - 1] < 0 && x[i] >= 0) { const double t = double(i) - 1 + x[i - 1] / double(x[i - 1] - x[i]); if (first < 0) first = t; else ++n; last = t; } return n ? n * rate / (last - first) : 0; }
static double tone(const std::vector<float>& x, double rate, double f, size_t a, size_t b) { double re = 0, im = 0, ws = 0; for (size_t i = a; i < b; ++i) { const double w = 0.5 - 0.5 * std::cos(6.283185307179586 * double(i - a) / double(b - a)), p = 6.283185307179586 * f * double(i) / rate; re += w * x[i] * std::cos(p); im += w * x[i] * std::sin(p); ws += w; } return 2 * std::hypot(re, im) / ws; }

static void hashes() {
    const std::string a = "abc", q = "123456789"; auto p = [](const std::string& s) { return reinterpret_cast<const uint8_t*>(s.data()); };
    CHECK(crc32(p(q), 9) == 0xCBF43926u); CHECK(sha1Hex(p(a), 3) == "a9993e364706816aba3e25717850c26c9cd0d89d"); CHECK(sha256Hex(p(a), 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::string l(1000, 'x'); CHECK(sha256Hex(p(l), 1000).size() == 64);
}
static void fields() {
    std::mt19937 r(2); auto all = [&](auto& fs, int size) { for (size_t i = 0; i < fs.size(); ++i) { std::vector<uint8_t> d(size_t(size), 0); for (int t = 0; t < 20; ++t) { const int v = fs[i].lo + int(r() % unsigned(fs[i].hi - fs[i].lo + 1)); setRaw(d.data(), fs[i], v); CHECKI(getRaw(d.data(), fs[i]) == v, fs[i].id); } } };
    all(kPatchFields, kPatchSize); all(kWaveFields, kWaveStride); all(kPartFields, kPartStride);
    // no two fields of a block share a byte
    auto overlap = [&](auto& fs, int size) { std::vector<int> used(size_t(size), -1); for (size_t i = 0; i < fs.size(); ++i) { const int n = fs[i].type == FT::U8 || fs[i].type == FT::S8 ? 1 : fs[i].type == FT::U32 ? 4 : 2; for (int k = 0; k < n; ++k) { CHECKI(fs[i].off + k < size && used[size_t(fs[i].off + k)] < 0, fs[i].id); used[size_t(fs[i].off + k)] = int(i); } } };
    overlap(kWaveFields, kWaveStride); overlap(kPartFields, kPartStride); overlap(kPatchFields, kPatchSize);
    uint8_t p[kPatchSize]; for (int n = 0; n < 518; ++n) for (int w = 0; w < 4; ++w) { initPatch(p); for (int b = 0; b < 12; ++b) { setPatchWaveNumber(p, w, n); setPatchWaveBank(p, w, b); CHECK(patchWaveNumber(p, w) == n && patchWaveBank(p, w) == b); } }
    uint8_t q[kPerfSize]; initPerformance(q); for (int k = 0; k < 8; ++k) for (int b = 0; b < 12; ++b) for (int n = 0; n < kPatches; ++n) { setPartPatch(partBlock(q, k), b, n); CHECK(partUsed(partBlock(q, k)) && partBank(partBlock(q, k)) == b && partBlock(q, k)[1] == n); }
    for (int a = 1; a < 4; ++a) for (int b = 0; b < 3; ++b) for (int c = 0; c < 3; ++c) { setPartModes(partBlock(q, 3), a, b, c); CHECK(partPlayMode(partBlock(q, 3)) == a && partVoiceMode(partBlock(q, 3)) == b && partKeyPriority(partBlock(q, 3)) == c); }
}
static void effectsCodec() {
    std::mt19937 r(3); for (int t = 0; t < 20000; ++t) { FxConfig c, d; c.series = r() & 1; c.mix3 = int(r() % 12); c.mix4 = int(r() % 12); c.fx[0] = fixture::randomFx(r, t % 56); c.fx[1] = fixture::randomFx(r, int(r() % 56)); uint8_t b[kFxBlockSize]{}, b2[kFxBlockSize]; encodeFx(c, b); decodeFx(b, d); CHECKI(c == d, kFxTypes[size_t(t % 56)].name); std::copy_n(b, kFxBlockSize, b2); encodeFx(d, b2); CHECK(std::equal(b, b + kFxBlockSize, b2)); }
}
static void sequences() {
    std::mt19937 r(4); auto b = std::make_unique<Bank>(); initWsBlock(b->ws); std::array<Sequence, kSeqs> q;
    for (int t = 0; t < 400; ++t) { const int n = int(r() % kSeqs); int others = 0; for (int i = 0; i < kSeqs; ++i) if (i != n) others += int(q[size_t(i)].steps.size()); auto s = fixture::randomSequence(r, 1 + int(r() % 40)); const bool fits = others + int(s.steps.size()) <= 500; const bool ok = writeSequence(b->ws, n, s); CHECK(ok == fits); if (ok) q[size_t(n)] = s; }
    b->index.rebuild(b->ws); int total = 0;
    for (int n = 0; n < kSeqs; ++n) { const auto s = readSequence(b->ws, n); const auto& e = q[size_t(n)]; total += int(e.steps.size()); if (!CHECK(s.steps.size() == e.steps.size())) continue; CHECK(b->index.count[size_t(n)] == e.steps.size()); for (size_t i = 0; i < s.steps.size(); ++i) { const auto &x = s.steps[i], &y = e.steps[i]; CHECK(x.wave == y.wave && x.coarse == y.coarse && x.fine == y.fine && x.level == y.level && x.duration == y.duration && x.xfade == y.xfade); } if (!e.steps.empty()) CHECK(s.loopStart == e.loopStart && s.loopEnd == e.loopEnd && s.loopCount == e.loopCount && s.backForth == e.backForth); }
    CHECK(countSteps(b->ws) == total);
    for (int t = 0; t < 300; ++t) { for (auto& x : b->ws) x = uint8_t(r()); b->index.rebuild(b->ws); for (int n = 0; n < kSeqs; ++n) { CHECK(b->index.first[size_t(n)] + b->index.count[size_t(n)] <= kSteps); readSequence(b->ws, n); } }   // garbage must not hang or overrun
}
static void sysex() {
    std::mt19937 r(5); auto a = std::make_unique<Library>(); fixture::randomBank(r, *a, 0); fixture::randomBank(r, *a, 7);
    for (auto& x : a->multiset) x = uint8_t(r()); for (auto& x : a->mtune) x = uint8_t(r());
    auto file = dumpBank(*a, 0); for (auto& m : { dumpBank(*a, 7), dumpMultisets(*a), dumpScales(*a) }) file.insert(file.end(), m.begin(), m.end()); file.insert(file.begin(), { 0x90, 60, 100, 0xF0, 0x41, 1, 2, 0xF7 });
    auto b = std::make_unique<Library>(); auto rep = importSysex(*b, file); CHECK(rep.messages == 8 && rep.ignored == 1 && rep.badChecksum == 0 && rep.malformed == 0);
    for (int k : { 0, 7 }) CHECK(!std::memcmp(a->bank[k].perf, b->bank[k].perf, sizeof a->bank[k].perf) && !std::memcmp(a->bank[k].patch, b->bank[k].patch, sizeof a->bank[k].patch) && !std::memcmp(a->bank[k].ws, b->bank[k].ws, kWsBlockSize));
    CHECK(!std::memcmp(a->multiset, b->multiset, sizeof a->multiset) && !std::memcmp(a->mtune, b->mtune, sizeof a->mtune)); CHECK(!b->bank[1].present);
    auto bad = dumpBank(*a, 0); bad[500] ^= 1; auto c = std::make_unique<Library>(); rep = importSysex(*c, bad); CHECK(rep.badChecksum == 1 && rep.messages == 3);
    rep = importSysex(*c, dumpBank(*a, 7), 11); CHECK(rep.lastBank == 11 && !std::memcmp(a->bank[7].patch[0] + 0, c->bank[11].patch[0], 16)); rebaseBank(a->bank[7], 7, 11); CHECK(!std::memcmp(a->bank[7].patch, c->bank[11].patch, sizeof c->bank[11].patch) && !std::memcmp(a->bank[7].perf, c->bank[11].perf, sizeof c->bank[11].perf));
    const uint8_t rq[8] = { 0xF0, 0x42, 0x30, 0x28, 0x10, 0, 5, 0xF7 }; CHECK(answerRequest(*a, rq) == dumpPatch(*a, 0, 5));
    auto ok = dumpBank(*a, 0); for (int t = 0; t < 400; ++t) { auto x = ok; for (int k = 0; k < 3; ++k) x[r() % x.size()] = uint8_t(r()); x.resize(r() % x.size()); importSysex(*c, x); }   // corrupted and truncated files
    for (int t = 0; t < 20000; ++t) { std::vector<uint8_t> x(r() % 30); for (auto& y : x) y = uint8_t(r()); SysexReport q; applySysex(*c, x, q); answerRequest(*c, x); if (x.size() > 5) { x[0] = 0xF0; x[1] = 0x42; x[2] = 0x30; x[3] = 0x28; x.back() = 0xF7; applySysex(*c, x, q); answerRequest(*c, x); } }
}
// Synthetic images only: opcodes and tables put together here, nothing from a real ROM.
static void firmwareTools() {
    MemoryRegion m; m.name = "test"; m.base = 0xC00000; m.data.assign(0x20000, 0xFF);
    const uint8_t head[] = { 0x00, 0xFF, 0xF0, 0x00, 0x00, 0xC0, 0x00, 0x10 }, code[] = { 0x2C, 0x12, 0x3D, 0x35, 0x15, 0x01 };
    std::copy(head, head + 8, m.data.begin()); std::copy(code, code + 6, m.data.begin() + 16);
    auto f = RomManager::inspectImage(m); CHECK(f.valid && f.initialSp == 0x00FFF000 && f.initialPc == 0x00C00010);
    const auto a = disassemble(m, f.initialPc, 3); CHECK(a.size() == 3);
    if (a.size() == 3) { CHECK(a[0].length == 2 && a[0].text == "MOV.B    R1, R2"); CHECK(a[1].address == 0xC00012 && a[1].text.rfind("MOV.W    #5, R3", 0) == 0); CHECK(a[2].text.rfind("CLR.W", 0) == 0); }
    m.data[5] = 0x10; CHECK(!RomManager::inspectImage(m).valid); m.loaded = { true, false }; CHECK(!RomManager::inspectImage(m).valid);
    std::mt19937 r(5); for (auto& x : m.data) x = uint8_t(r()); size_t bytes = 0; const auto all = disassemble(m, m.base, 1 << 20); for (auto& l : all) bytes += size_t(l.length); CHECK(bytes >= m.data.size() && bytes < m.data.size() + 32); outsideReferences(m, all);
    CHECK(outsideReferences(m, { { 0, 1, "MOV.B @H'D00010, R1" }, { 0, 1, "MOV.B @H'C00010, @H'D00010" } }) == (std::map<uint32_t, int>{ { 0xD00010, 2 } }));
    std::vector<uint8_t> d(60000, 0); for (int w = 40; w < 500; ++w) { const auto n = waveName(w); std::copy(n.begin(), n.end(), d.begin() + 100 + (w - 40) * 38); }
    const auto t = findWaveNames(d); CHECK(t.stride == 38 && t.votes > 200); CHECK(findWaveNames(std::vector<uint8_t>(5000, 0)).hits.empty());
    std::printf("wave names: %zu hits, stride %d, %d pairs\n", t.hits.size(), t.stride, t.votes);
}
static void roms() {
    RomManager m; CHECK(m.detectedModels().empty()); for (auto& s : m.status()) CHECK(s.present == 0 && !s.complete());
    auto c = m.add("814.ic1", std::vector<uint8_t>(1 << 20, 0)); CHECK(c.status == RomStatus::WrongContents && c.message.find("checksum") != std::string::npos);
    c = m.add("815.ic2", std::vector<uint8_t>(77, 0)); CHECK(c.status == RomStatus::WrongContents && c.message.find("expected 1048576") != std::string::npos); c = m.add("junk.bin", { 1, 2 }); CHECK(c.status == RomStatus::Unknown);
    CHECK(m.add("m37450m4-233fp.bin", std::vector<uint8_t>(8192)).message.find("unverified") != std::string::npos); CHECK(m.report().find("no verified dump") != std::string::npos); CHECK(!m.inspectFirmware("SR").valid);
    for (auto& s : m.status()) { const auto im = m.image(s.set); CHECK(!im.data.empty() && im.data[0] == 0xFF); }
    std::vector<uint8_t> d; for (int i = 0; i < 256; ++i) { d.push_back(uint8_t(i)); d.push_back(uint8_t(255 - i)); } std::string e; MapEntry x; x.length = 4;
    x.format = "s16be"; CHECK(std::abs(decodePcm(d, x, e)[1] - float(int16_t(0x01FE)) / 32768) < 1e-7f); x.format = "s16le"; CHECK(std::abs(decodePcm(d, x, e)[1] - float(int16_t(0xFE01)) / 32768) < 1e-7f); x.format = "s8"; CHECK(std::abs(decodePcm(d, x, e)[1] + 1.0f / 128) < 1e-7f); x.format = "?"; e.clear(); decodePcm(d, x, e); CHECK(!e.empty()); x.format = "s8"; x.offset = 510; x.length = 100; e.clear(); decodePcm(d, x, e); CHECK(!e.empty());
    const auto w = parseWaveMap("# note\nwave,rom,offset,length,loopStart,loopEnd,format,root,name\n32,test.bin,0,64,0,64,s8,60,\"A, B\"\n33,test.bin,zz,1,,,,,\n"); CHECK(w.entries.size() == 1 && w.errors.size() == 1 && w.names.at(32) == "A, B");
    std::vector<std::string> er; const auto set = buildFromMap({ identifyRom("test.bin", d) }, w.entries, er); CHECK(set->loaded == 1 && er.empty()); float g; CHECK(set->find(32, 60, g) && set->samples[size_t(set->find(32, 60, g)->sample)].loop && !set->find(33, 60, g));
    std::vector<uint8_t> wav = { 'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0,0x44,0xAC,0,0,0,0,0,0,2,0,16,0,'d','a','t','a',4,0,0,0,0,0x40,0,0xC0 }; auto p = parseWav(wav); CHECK(p.error.empty() && p.samples.size() == 2 && p.samples[0] == 0.5f && p.samples[1] == -0.5f && p.rate == 44100);
    std::mt19937 r(6); for (int t = 0; t < 20000; ++t) { auto q = wav; for (int k = 0; k < 3; ++k) q[12 + r() % (q.size() - 12)] = uint8_t(r()); parseWav(q); }
    int n, k; CHECK(parseWaveFileName("032_k72 x.wav", n, k) && n == 32 && k == 72); CHECK(!parseWaveFileName("kick.wav", n, k) && !parseWaveFileName("5.wav", n, k));
}
static void pitchAndGain() {
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) for (bool dac : { false, true }) {
        Rig x(rate, dac); auto o = x.run(1.0, { { 0, 0x90, 69, 127 } }); const auto a = size_t(rate * 0.3), b = size_t(rate * 0.95); const double f = freq(o[0], rate, a, b); CHECKI(std::abs(1200 * std::log2(f / 440)) < 0.2, str(f)); const double l = rms(o[0], a, b); CHECKI(std::abs(l - 0.3 / 2) < 0.005, str(l)); CHECK(std::abs(rms(o[1], a, b) - l) < 1e-4);
    }
    for (int n = 24; n <= 108; n += 7) { Rig x; auto o = x.run(1, { { 0, 0x90, uint8_t(n), 127 } }); const double want = 440 * std::exp2((std::min(n, 106) - 69) / 12.0), f = freq(o[0], 48000, 14400, 47000), step = 1200 * std::log2(1 + 0.5 / 8192 * 31250 / 64 / want); CHECKI(n > 106 ? std::abs(f - 31250 / 8.0) < 1 : std::abs(1200 * std::log2(f / want)) < 0.4 + step, std::to_string(n) + " " + str(f)); }
    { Rig x; x.v(0, wf::Coarse, 12); x.v(0, wf::Fine, 50); x.go(); auto o = x.run(1, { { 0, 0x90, 57, 127 } }); CHECK(std::abs(1200 * std::log2(freq(o[0], 48000, 14400, 47000) / 440) - 50) < 0.5); }
    { Rig x; x.v(0, wf::PwRange, 2); x.go(); auto o = x.run(1, { { 0, 0xE0, 127, 127 }, { 0, 0x90, 67, 127 } }); CHECK(std::abs(1200 * std::log2(freq(o[0], 48000, 14400, 47000) / 440)) < 1); }
    { Rig x; x.v(0, wf::Slope, 0); x.go(); auto o = x.run(1, { { 0, 0x90, 90, 127 } }); CHECK(std::abs(1200 * std::log2(freq(o[0], 48000, 14400, 47000) / 261.6256)) < 1); }
    // images of the 31.25 kHz converter: present with the DAC model, absent without it
    for (bool dac : { false, true }) { Rig x(96000, dac); auto o = x.run(1, { { 0, 0x90, 103, 127 } }); const double f = 440 * std::exp2(34 / 12.0), im = tone(o[0], 96000, 31250 - f, 30000, 90000) / tone(o[0], 96000, f, 30000, 90000); CHECKI(dac ? im > 0.03 : im < 1e-3, str(im)); }
}
static void blockIndependence() {
    std::vector<float> ref; for (int bl : { 512, 1, 7, 16, 64, 441, 2048, 8192 }) { Rig x(44100); x.v(0, wf::AegRate1, 30); x.go(); const auto o = x.run(0.6, { { 1000, 0x90, 60, 100 }, { 15000, 0x80, 60, 0 } }, bl); if (ref.empty()) ref = o[0]; else { double d = 0; for (size_t i = 0; i < ref.size(); ++i) d = std::max(d, double(std::abs(ref[i] - o[0][i]))); CHECKI(d < 1e-4, std::to_string(bl) + ": " + str(d)); } }
}
static void envelopes() {
    { Rig x; x.v(0, wf::AegLevel0, 0); x.v(0, wf::AegRate1, 50); x.go(); auto o = x.run(4, { { 0, 0x90, 69, 127 } }); const double t = 65536 / law::envStep(50) * 0.014; const auto h = size_t(t * 24000); CHECKI(std::abs(rms(o[0], h - 400, h + 400) / rms(o[0], 180000, 190000) - 0.5) < 0.03, str(t)); }
    { Rig x; x.v(0, wf::AegRate4, 40); x.go(); auto o = x.run(3, { { 0, 0x90, 69, 127 }, { 24000, 0x80, 69, 0 } }); CHECK(rms(o[0], 20000, 24000) > 0.1); CHECKI(rms(o[0], 24000 + size_t(65536 / law::envStep(40) * 0.014 * 48000) + 4000, 144000) < 1e-5, std::to_string(kRateTab[40])); CHECK(x.s.engine.activeVoices() == 0); }
    { Rig x; auto o = x.run(1, { { 0, 0xB0, 64, 127 }, { 0, 0x90, 69, 127 }, { 9600, 0x80, 69, 0 }, { 24000, 0xB0, 64, 0 } }); CHECK(rms(o[0], 15000, 23000) > 0.1 && rms(o[0], 26000, 47000) < 1e-4); }
    { Rig a, b; a.v(0, wf::VelAegA, 127); a.go(); b.v(0, wf::VelAegA, 0); b.go(); const double p = rms(a.run(0.5, { { 0, 0x90, 69, 30 } })[0], 9600, 20000), q = rms(b.run(0.5, { { 0, 0x90, 69, 30 } })[0], 9600, 20000); CHECKI(std::abs(p / q - 30.0 / 127) < 0.03, str(p / q)); }
}
// The laws read out of the SR operating system, as seen from outside
static void firmwareLaws() {
    auto at = [](Rig& x, double sec, std::vector<MidiEvent> ev, double t, double len = 0.02) { const auto o = x.run(sec, ev); const auto a = size_t(t * 48000); return rms(o[0], a, a + size_t(len * 48000)); }; const std::vector<MidiEvent> on = { { 0, 0x90, 69, 127 } };
    for (int lv : { 25, 50, 75 }) { Rig a, b; b.v(0, wf::Level, lv); b.go(); CHECKI(std::abs(at(b, 0.4, on, 0.3) / at(a, 0.4, on, 0.3) - lv / 99.0) < 0.005, std::to_string(lv)); }         // levels are linear
    { Rig x; x.v(0, wf::AegLevel0, 99); x.v(0, wf::AegLevel1, 0); x.v(0, wf::AegLevel2, 0); x.v(0, wf::AegLevel3, 0); x.v(0, wf::AegRate1, 60); x.go(); Rig y; const double full = at(y, 0.4, on, 0.3), T = 65536 / law::envStep(60) * 0.014; for (double p : { 0.2, 0.5 }) { Rig z = std::move(x); x = Rig(); x.v(0, wf::AegLevel0, 99); x.v(0, wf::AegLevel1, 0); x.v(0, wf::AegLevel2, 0); x.v(0, wf::AegLevel3, 0); x.v(0, wf::AegRate1, 60); x.go(); const double g = at(z, T, on, p * T) / full; CHECKI(std::abs(g - (1 - law::fall(float(p)))) < 0.03, str(p) + " " + str(g)); } }
    { Rig x; x.v(0, wf::S1Pitch, 9); x.v(0, wf::S1PitchAmt, 127); x.go(); auto o = x.run(1, { { 0, 0xB0, 1, 127 }, { 0, 0x90, 57, 127 } }); const double c = 1200 * std::log2(freq(o[0], 48000, 14400, 47000) / 220); CHECKI(std::abs(c - 1575) < 2, str(c)); }                     // full pitch modulation is 15.75 semitones
    { Rig x; x.v(0, wf::S1Amp, 9); x.v(0, wf::S1AmpAmt, 64); x.go(); Rig y; const double full = at(y, 0.4, on, 0.3), lo = at(x, 0.4, on, 0.3); CHECKI(std::abs(lo / full - 63.0 * 63 / 16129) < 0.01, str(lo / full)); }                                       // the index gives way to the modulation, then it is squared
    for (int out : { 0, 25, 50, 100 }) { Rig x; x.part(ppf::Output, out); x.go(); auto o = x.run(0.4, on); const double a = rms(o[0], 9600, 19000), b = rms(o[1], 9600, 19000), full = 0.3 / std::sqrt(2.0); CHECKI(std::abs(a / full - std::sqrt(1 - out / 100.0)) < 0.01 && std::abs(b / full - std::sqrt(out / 100.0)) < 0.01, std::to_string(out)); }   // equal power
    { Rig x; x.v(0, wf::S1Pitch, 4); x.v(0, wf::S1PitchAmt, 127); x.v(0, wf::Lfo1Amt, 127); x.v(0, wf::Lfo1Rate, 49); x.v(0, wf::Lfo1Shape, 129); x.go(); auto o = x.run(1.5, on); const double hi = freq(o[0], 48000, 9600, 14000), lo = freq(o[0], 48000, 20000, 30000); CHECKI(std::abs(1200 * std::log2(lo / 440)) < 25 && 1200 * std::log2(hi / 440) > 1500, str(hi) + " " + str(lo)); }   // the square LFO is one-sided; 0.67 s a cycle at rate 49
}
static void filterResponse() {
    double last = 0; for (int c : { 10, 30, 50, 70, 90, 99 }) { Rig x; setPatchWaveNumber(x.patch, 0, 33); x.v(0, wf::Cutoff, c); x.go(); auto o = x.run(0.5, { { 0, 0x90, 48, 127 } }); const double h = tone(o[0], 48000, 130.8128 * 20, 9600, 23000); CHECKI(h >= last, str(h)); last = h; }
    Calibration cal; const double fc = cal.cutoffLowHz * std::exp2(std::log2(cal.cutoffHighHz / cal.cutoffLowHz) * 40.0 / 99);   // four first-order sections: -12 dB at the corner
    Rig a, b; b.v(0, wf::Cutoff, 40); b.go(); const int n = 69 + int(std::lround(12 * std::log2(fc / 440))); const std::vector<MidiEvent> e = { { 0, 0x90, uint8_t(n), 127 } }; const double f = 440 * std::exp2((n - 69) / 12.0), db = 20 * std::log10(tone(b.run(1, e)[0], 48000, f, 9600, 47000) / tone(a.run(1, e)[0], 48000, f, 9600, 47000)); CHECKI(std::abs(db + 40 * std::log10(1 + f * f / fc / fc)) < 0.3, str(db));
}
static void vectors() {
    auto level = [](int waves, float jx, float jy, int mute) { Rig x; x.g(pf::NumWaves, waves / 2); for (int i = 0; i < 5; ++i) { x.g(pf::MixX0 + i, 127); x.g(pf::MixY0 + i, 127); } x.go(); x.s.engine.setJoystick(jx, jy); x.s.engine.setMuteMask(mute); return rms(x.run(0.4, { { 0, 0x90, 69, 127 } })[0], 9600, 19000); };
    const double all = level(4, 0, 0, 0); for (int w = 0; w < 4; ++w) CHECKI(std::abs(level(4, 0, 0, 15 & ~(1 << w)) / all - 0.25) < 0.01, std::to_string(w));
    CHECK(std::abs(level(4, -1, 0, ~1) / all - 1) < 0.01); CHECK(std::abs(level(4, 0, 1, ~2) / all - 1) < 0.01); CHECK(std::abs(level(4, 1, 0, ~4) / all - 1) < 0.01); CHECK(std::abs(level(4, 0, -1, ~8) / all - 1) < 0.01);   // A left, B up, C right, D down
    CHECK(level(4, -1, 0, 1) < all * 0.005); const double two = level(2, 0, 0, 0); CHECK(std::abs(level(2, -1, 0, ~1) / two - 1) < 0.01 && std::abs(level(2, 1, 0, ~4) / two - 1) < 0.01);
    { Rig x; x.g(pf::NumWaves, 2); for (int i = 0; i < 5; ++i) { x.g(pf::MixX0 + i, i & 1 ? 254 : 0); x.g(pf::MixY0 + i, 127); } for (int i = 0; i < 4; ++i) x.g(pf::MixRate1 + i, 30); x.g(pf::MixLoop, 1); x.g(pf::MixRepeats, 127); x.go(); float lo = 1, hi = -1; x.run(5, { { 0, 0x90, 60, 100 } }, 128, [&](int i) { if (i > 144000) { const auto d = x.s.engine.display(); lo = std::min(lo, d.x); hi = std::max(hi, d.x); } }); CHECKI(lo < -0.9f && hi > 0.9f, str(lo) + " " + str(hi)); }
}
static std::vector<int> stepsOver(Rig& x, double sec, std::vector<MidiEvent> ev, std::vector<double>* times = nullptr) { std::vector<int> v; x.run(sec, ev, 48, [&](int i) { const int s = x.s.engine.display().step; if (s >= 0 && (v.empty() || v.back() != s)) { v.push_back(s); if (times) times->push_back(i / 48000.0); } }); return v; }
static void waveSequencing() {
    auto rig = [](int n, int ls, int le, int count, bool bf, int dur) { auto x = std::make_unique<Rig>(); Sequence s; s.name = "T"; for (int i = 0; i < n; ++i) s.steps.push_back({ 32, 0, 0, 99, dur, 0 }); s.loopStart = ls; s.loopEnd = le; s.loopCount = count; s.backForth = bf; writeSequence(x->lib->bank[0].ws, 0, s); setPatchWaveBank(x->patch, 0, 0); setPatchWaveNumber(x->patch, 0, 0); x->go(); return x; };
    const std::vector<MidiEvent> on = { { 0, 0x90, 60, 100 } }; using V = std::vector<int>; const double u = law::kSeqMs * 0.001;
    { auto x = rig(4, 0, 3, 127, false, 4); std::vector<double> t; const auto v = stepsOver(*x, 1.2, on, &t); CHECK(v.size() > 8 && V(v.begin(), v.begin() + 9) == (V{ 0, 1, 2, 3, 0, 1, 2, 3, 0 })); for (size_t i = 2; i < t.size(); ++i) CHECKI(std::abs(t[i] - t[i - 1] - 4 * u) < 0.0035, str(t[i] - t[i - 1])); }
    { auto x = rig(4, 0, 3, 127, true, 4); const auto v = stepsOver(*x, 1.2, on); CHECK(v.size() > 8 && V(v.begin(), v.begin() + 9) == (V{ 0, 1, 2, 3, 2, 1, 0, 1, 2 })); }
    { auto x = rig(5, 1, 2, 2, false, 3); const auto v = stepsOver(*x, 2, on); CHECKI(v == (V{ 0, 1, 2, 1, 2, 1, 2, 3, 4 }), std::to_string(v.size())); CHECK(x->s.engine.activeVoices() == 0); }   // loop count = repeats after the first pass
    { auto x = rig(3, 0, 0, 0, false, 4); auto s = readSequence(x->lib->bank[0].ws, 0); s.steps[0].duration = kGate; writeSequence(x->lib->bank[0].ws, 0, s); x->go(); CHECK(stepsOver(*x, 1, on) == V{ 0 }); x->s.engine.allNotesOff(true); x->run(0.05); x->v(0, wf::AegRate4, 60); x->go(); const auto w = stepsOver(*x, 1, { { 0, 0x90, 60, 100 }, { 24000, 0x80, 60, 0 } }); CHECK(w == (V{ 0, 1, 2 })); }
    { auto x = rig(4, 0, 3, 127, false, 24); Globals g; g.seqMidiSync = true; x->s.engine.setGlobals(g); x->s.engine.setTempo(240); std::vector<double> t; stepsOver(*x, 1.6, on, &t); CHECKI(t.size() > 4 && std::abs(t[3] - t[2] - 0.25) < 0.003, t.size() > 3 ? str(t[3] - t[2]) : ""); }
    { auto x = rig(8, 0, 7, 127, false, 4); auto s = readSequence(x->lib->bank[0].ws, 0); s.modSrc = 9; s.modAmt = 64; writeSequence(x->lib->bank[0].ws, 0, s); x->go(); auto v = stepsOver(*x, 1, { { 0, 0x90, 60, 100 }, { 12000, 0xB0, 1, 64 }, { 30000, 0xB0, 1, 127 } }); CHECK(v == (V{ 0, 4, 7 })); }   // a dynamic source takes the step position over
    { auto x = rig(2, 0, 1, 127, false, 10); auto s = readSequence(x->lib->bank[0].ws, 0); for (auto& q : s.steps) q.xfade = 10; writeSequence(x->lib->bank[0].ws, 0, s); x->go(); auto o = x->run(2, { { 0, 0x90, 69, 127 } }); double lo = 9, hi = 0; for (size_t i = 24000; i < 90000; i += 480) { const double l = rms(o[0], i, i + 960); lo = std::min(lo, l); hi = std::max(hi, l); } CHECK(hi < 0.23 && lo > 0); }
}
static void factoryRules() {   // rules read out of an original factory backup (see RESEARCH.md); only the numbers are used here, not the sounds
    auto thresholds = [](int n, int start, int amount) { Sequence q; q.steps.resize(size_t(n)); q.startStep = start; q.modAmt = amount; seqThresholds(q); std::vector<int> v; for (auto& s : q.steps) v.push_back(s.threshold); return v; }; using V = std::vector<int>;
    CHECK(thresholds(7, 0, 85) == (V{ 0, 13, 27, 41, 54, 68, 82 })); CHECK(thresholds(8, 5, -70) == (V{ 117, 93, 70, 46, 23, 0, 39, 78 })); CHECK(thresholds(3, 0, 0) == (V{ 127, 127, 127 }));
    Library l; Sequence q; q.name = "T"; for (int i = 0; i < 8; ++i) q.steps.push_back({ 32, 0, 0, 99, 32, 31 }); q.loopEnd = 7; q.startStep = 5; q.modSrc = 3; q.modAmt = -70; writeSequence(l.bank[0].ws, 0, q); const uint8_t* h = l.bank[0].ws; auto w = [&](int i) { return int(int16_t(h[i] << 8 | h[i + 1])); };
    CHECK(w(14) == 271 && w(12) == 160 && w(10) == -149 && h[8] == 0x83);                              // total time with half of the last crossfade, start time, depth
    l.bank[0].index.rebuild(l.bank[0].ws); auto step = [&](float v) { return seqStartStep(h, h, l.bank[0].index.order.data(), 8, v); }; CHECK(step(0) == 5 && step(22.5f / 127) == 5 && step(23.5f / 127) == 4 && step(1) == 0 && step(-40.f / 127) == 6);
    q.steps[7].duration = kGate; writeSequence(l.bank[0].ws, 0, q); CHECK(w(14) == 7 * 32 + 500 + 15);
    uint8_t p[kPatchSize]; initPatch(p); CHECK(patchWaves(p) == 1); p[86] = 1; CHECK(patchWaves(p) == 2); p[86] = 2; CHECK(patchWaves(p) == 4);
    // two waves are A and C; the crossfade is centred: with 20 units a step and a crossfade of 10, wave 2 begins 5 units before the boundary
    { Rig x; x.g(pf::NumWaves, 1); x.go(); x.run(0.1, { { 0, 0x90, 60, 100 } }); CHECK(x.s.engine.activeVoices() == 2); }
    { Rig x; Sequence s; s.name = "T"; s.steps = { { 32, 0, 0, 99, 20, 10 }, { 32, 12, 0, 99, 20, 10 } }; s.loopEnd = 1; writeSequence(x.lib->bank[0].ws, 0, s); setPatchWaveBank(x.patch, 0, 0); setPatchWaveNumber(x.patch, 0, 0); x.go(); std::vector<double> t; stepsOver(x, 1, { { 0, 0x90, 60, 100 } }, &t); const double u = law::kSeqMs * 0.001; CHECKI(t.size() > 1 && std::abs(t[1] - t[0] - 15 * u) < 0.004, t.size() > 1 ? str(t[1] - t[0]) : ""); }
}
#ifndef WS_ROM_FOLDER
#define WS_ROM_FOLDER ""
#endif
#ifndef WS_FACTORY_FOLDER
#define WS_FACTORY_FOLDER ""
#endif
static void firmwareFolder(RomManager& m) { std::error_code e; for (auto& f : std::filesystem::directory_iterator(WS_ROM_FOLDER, e)) if (f.is_regular_file() && f.file_size() == 0x40000) { std::ifstream i(f.path(), std::ios::binary); m.add(f.path().filename().string(), { std::istreambuf_iterator<char>(i), {} }); } }
static void factoryLibrary() {   // runs only where the user's own factory data has been supplied; never part of the repository
    namespace fs = std::filesystem; std::error_code ec; std::vector<NamedData> v; std::set<fs::path> files; if (fs::is_directory(WS_FACTORY_FOLDER, ec)) for (auto& f : fs::recursive_directory_iterator(WS_FACTORY_FOLDER, ec)) if (f.path().extension() == ".syx") files.insert(f.path());
    for (auto& f : files) { std::ifstream i(f, std::ios::binary); v.push_back({ f.filename().string(), { std::istreambuf_iterator<char>(i), {} } }); } if (v.empty()) { std::printf("  SKIPPED: no factory SysEx in FACTORY-SOUNDS\n"); skipped = true; return; }
    Control c; firmwareFolder(c.roms); const auto r = checkLibrary(c, v, fixture::waves()); std::printf("  %d banks from the firmware, %zu files skipped as copies\n", r.romBanks, r.skipped.size()); std::printf("  %d performances, %d patches, %d wave sequences in %zu banks\n", r.performances, r.patches, r.sequences, r.banks.size());
    CHECK(r.import.badChecksum == 0 && r.import.malformed == 0); CHECKI(r.outOfRange == 0, r.fields.empty() ? "" : r.fields.begin()->first); CHECK(r.seqChanged == 0); CHECK(r.exportChanged == 0); CHECKI(r.fxChanged <= r.performances / 50, std::to_string(r.fxChanged)); CHECK(r.rendered == r.performances && r.broken == 0); std::printf("  silent: %d (waves of a bank that is not loaded)\n", r.silent);
}
static void converter() {
    // three gain ranges with 16-bit steps each: full scale clips, small signals get steps of about 2^-17
    CHECK(Synth::dacWord(2) < 1 && Synth::dacWord(2) > 0.9999f && Synth::dacWord(-2) == -1);
    for (auto [at, step] : { std::pair{ 0.1, 0.25 }, { 0.3, 0.5 }, { 0.7, 1.0 } }) { std::set<float> v; for (int i = 0; i < 4096; ++i) v.insert(Synth::dacWord(float(at + i * 1e-3 / 4096))); const double q = (*v.rbegin() - *v.begin()) / double(v.size() - 1) * 32768; CHECKI(std::abs(q - step) < 0.03, str(q)); }
    CHECK(Synth::dacWord(0) == 0 && Synth::dacWord(-1e-20f) == 0 && Synth::dacWord(-1e-5f) < 0);
    { Rig a(48000, true), b(48000, true); for (auto* r : { &a, &b }) { r->part(ppf::Output, 104); r->part(ppf::Level, 99); r->go(); } b.s.setVolume(0.25f); b.s.prepare(48000, true); const auto p = a.run(0.3, { { 0, 0x90, 60, 100 } }), q = b.run(0.3, { { 0, 0x90, 60, 100 } }); double e = 0, m = 0; for (size_t i = 0; i < p[0].size(); ++i) { e = std::max({ e, std::abs(double(p[0][i]) * 0.25 - q[0][i]), std::abs(double(p[2][i]) - q[2][i]) }); m = std::max(m, std::abs(double(p[2][i]))); } CHECKI(e < 1e-6 && m > 0.05, str(e) + " " + str(m)); }   // Master Volume: behind the converter, outputs 1 and 2 only
    // output 1 (left) follows output 2 (right) by a quarter of an engine sample, 8 us
    Rig x(48000, true); const auto o = x.run(1, { { 0, 0x90, 93, 100 } }); double a[2][2]{}; const double f = freq(o[0], 48000, 12000, 44000); for (size_t i = 12000; i < 44000; ++i) for (size_t c = 0; c < 2; ++c) { a[c][0] += o[c][i] * std::cos(6.283185307179586 * f * double(i) / 48000); a[c][1] += o[c][i] * std::sin(6.283185307179586 * f * double(i) / 48000); }
    const double lag = std::remainder(std::atan2(a[0][1], a[0][0]) - std::atan2(a[1][1], a[1][0]), 6.283185307179586) / 6.283185307179586 / f; CHECKI(std::abs(lag - 0.25 / 31250) < 2e-7, str(lag * 1e6));
}
// Short hand-assembled programs for the processor of the analysis tool; the encodings and results are from Hitachi's manual.
static void processor() {
    auto cpu = [](std::vector<uint8_t> code) { MemoryRegion m; m.name = "test"; m.base = 0xC00000; m.data.assign(4096, 0); const uint8_t v[] = { 0, 0, 0x30, 0, 0, 0xC0, 1, 0 }; std::copy(std::begin(v), std::end(v), m.data.begin()); std::copy(code.begin(), code.end(), m.data.begin() + 256); return std::make_unique<H16>(m); };
    { auto c = cpu({ 0x3E, 0x17, 0x3E, 0x2B, 0xEE, 0x00, 0x41, 0x42, 0x0C, 0x42, 0x77, 0, 0, 0x10, 0 });          // MOV.L #7,R1  MOV.L #-5,R2  MULXS.B R1,R2  MOV.B R2,@1000
      CHECK(c->pc == 0xC00100); CHECK(c->run(4) == H16::Stop::Steps); CHECK((c->reg(2) & 0xFFFF) == 0xFFDD); CHECK(c->read(0x1000, 1) == 0xDD); }
    { auto c = cpu({ 0x3E, 0x04, 0x3E, 0x34, 0x3E, 0x55, 0x3E, 0x6F, 0xD5, 0x03, 0x45, 0x46 }); c->run(5); CHECKI(c->reg(6) == 0xF5FFFFFFu, std::to_string(c->reg(6))); }   // BFINS: 4 bits from bit 4 become 5
    { auto c = cpu({ 0xF8, 0xA0, 0x72, 0xDF, 0xFF, 0x3E, 0x17, 0xE7, 0x03, 0x80, 0x02, 0x3E, 0x11, 0x0E, 0x41, 0x6F, 0x0E, 0x5F, 0x44, 0xE8 });          // user mode: every global bank has its own stack pointer
      c->run(1); c->setReg(15, 0x2000); c->run(2); CHECK(c->gbnr == 3); const uint32_t sp = c->reg(15); CHECK(c->reg(1) == 7); c->run(2); CHECK(c->reg(15) == sp - 4); CHECK(c->read(sp - 4, 4) == 1);
      c->run(1); CHECK(c->reg(4) == 1 && c->reg(15) == sp); c->run(1); CHECK(c->gbnr == 0); CHECK(c->reg(1) == 7); CHECK(c->reg(15) == 0x2000); }
}
namespace ws { struct EngineProbe {
    static std::vector<int> notes(const Engine& e) { std::vector<int> v; for (auto& c : e.chip) if (c.group >= 0) v.push_back(e.group[size_t(c.group)].note); std::sort(v.begin(), v.end()); return v; }
    static int random(Engine& e) { return e.nextRandom(); }
    static float rampAmount(const Engine& e) { for (auto& x : e.group) if (x.on) return x.v[0].rampAmt; return 0; }
}; }
static void voices() {
    // 32 voices in two queues: a new note takes the voice released longest ago, then the oldest one that only the pedal holds, then the oldest
    { Rig x; x.v(0, wf::AegRate4, 90); x.go(); auto ev = [&](int st, int a, int b) { x.s.engine.midi(uint8_t(st), uint8_t(a), uint8_t(b)); }; auto has = [&](int n) { const auto v = EngineProbe::notes(x.s.engine); return std::find(v.begin(), v.end(), n) != v.end(); };
      for (int i = 0; i < 32; ++i) { ev(0x90, 40 + i, 100); x.run(0.004); } CHECK(x.s.engine.activeVoices() == 32); ev(0x80, 50, 0); x.run(0.004); ev(0x80, 45, 0); x.run(0.004); CHECK(x.s.engine.activeVoices() == 32);
      ev(0x90, 90, 100); x.run(0.004); CHECK(!has(50) && has(45) && has(40)); ev(0x90, 91, 100); x.run(0.004); CHECK(!has(45) && has(40));
      ev(0xB0, 64, 127); ev(0x80, 60, 0); x.run(0.004); CHECK(has(60)); ev(0x90, 92, 100); x.run(0.004); CHECK(!has(60) && has(40)); ev(0x90, 93, 100); x.run(0.004); CHECK(!has(40) && has(41)); CHECK(x.s.engine.activeVoices() == 32); }
    // on the bus PATCH a wave without an output takes no voice
    { Rig x; x.g(pf::NumWaves, 2); x.part(ppf::Output, 105); for (int k = 0; k < 4; ++k) x.v(k, wf::Output, k == 1 || k == 3 ? 0 : 1); x.go(); x.run(0.02, { { 0, 0x90, 60, 100 } }); CHECKI(x.s.engine.activeVoices() == 3, std::to_string(x.s.engine.activeVoices()));
      x.part(ppf::Output, 50); x.go(); x.s.engine.allNotesOff(true); x.run(0.05); x.run(0.02, { { 0, 0x90, 60, 100 } }); CHECK(x.s.engine.activeVoices() == 4); }
    // the random source comes back after 64897 draws (the period of that register from its start value), without a preferred sign
    { Rig x; const int first = EngineProbe::random(x.s.engine); CHECKI(first == int8_t(0xAA), std::to_string(first)); std::vector<int> v; for (int i = 0; i < 129794; ++i) v.push_back(EngineProbe::random(x.s.engine)); CHECK(std::equal(v.begin(), v.begin() + 64897, v.begin() + 64897)); double m = 0; for (int i = 0; i < 64897; ++i) m += v[size_t(i)]; CHECK(std::abs(m / 64897) < 1); CHECK(!std::equal(v.begin(), v.begin() + 1000, v.begin() + 21632)); }
    // stored LFO slopes survive an edit of something else and are renewed when their own values change
    { uint8_t a[kPatchSize], b[kPatchSize]; initPatch(a); auto* w = waveBlock(a, 0); w[74] = 1; w[75] = 2; w[76] = 3; w[77] = 4; std::copy_n(a, kPatchSize, b); refreshDerived(b, a); CHECK(std::equal(a, a + kPatchSize, b)); waveBlock(b, 0)[7] ^= 5; refreshDerived(b, a); CHECK(waveBlock(b, 0)[75] != 2 || waveBlock(b, 0)[76] != 3); }
    { Rig x; x.g(pf::NumWaves, 2); x.go(); std::vector<MidiEvent> e; for (int i = 0; i < 20; ++i) e.push_back({ i * 200, 0x90, uint8_t(40 + i), 100 }); int hi = 0; x.run(0.5, e, 64, [&](int) { hi = std::max(hi, x.s.engine.activeVoices()); }); CHECKI(hi == 32, std::to_string(hi)); x.s.engine.allNotesOff(true); x.run(0.1); CHECK(x.s.engine.activeVoices() == 0); }
    { Rig x; setPartModes(partBlock(x.perf, 0), 3, 1, 2); x.go(); auto o = x.run(1.5, { { 0, 0x90, 69, 100 }, { 24000, 0x90, 81, 100 }, { 48000, 0x80, 81, 0 } }); CHECK(x.s.engine.activeVoices() == 1); CHECK(std::abs(freq(o[0], 48000, 30000, 47000) / 880 - 1) < 0.001); CHECK(std::abs(freq(o[0], 48000, 52000, 71000) / 440 - 1) < 0.001); }   // unison falls back to the held key
    { Rig x; x.part(ppf::LoKey, 60); x.part(ppf::HiVel, 100); x.go(); CHECK(rms(x.run(0.2, { { 0, 0x90, 59, 90 } })[0], 0, 9600) == 0); CHECK(rms(x.run(0.2, { { 0, 0x90, 60, 101 } })[0], 0, 9600) == 0); CHECK(rms(x.run(0.2, { { 0, 0x90, 60, 100 } })[0], 4800, 9600) > 0.01); }
    { Rig x; x.part(ppf::Delay, 200); x.go(); auto o = x.run(0.5, { { 0, 0x90, 60, 100 } }); CHECK(rms(o[0], 0, 9000) < 1e-6 && rms(o[0], 12000, 24000) > 0.05); }
    { Rig x; x.part(ppf::Output, 0); x.go(); auto o = x.run(0.3, { { 0, 0x90, 60, 100 } }); CHECK(rms(o[0], 7000, 14000) > 0.05 && rms(o[1], 7000, 14000) < 1e-6); }
    { Rig x; Globals g; g.midiMode = MidiMode::Poly; g.basicChannel = 2; x.s.engine.setGlobals(g); x.s.engine.midi(0x90, 60, 100); CHECK(x.s.engine.activeVoices() == 0); x.s.engine.midi(0x92, 60, 100); CHECK(x.s.engine.activeVoices() == 1); }
    { Rig x; auto* m = x.lib->multiset + 22; for (int c = 0; c < 16; ++c) { m[4 * c] = c < 2; m[4 * c + 1] = 0; m[4 * c + 2] = 0; m[4 * c + 3] = 99; } Globals g; g.midiMode = MidiMode::Multi; x.s.engine.setGlobals(g); for (int c = 0; c < 4; ++c) x.s.engine.midi(uint8_t(0x90 | c), 60, 100); CHECK(x.s.engine.activeVoices() == 2); }
    { Rig x; Globals g; for (auto [md, w, want] : { std::tuple(Model::WAVESTATION, 396, 1), { Model::WAVESTATION, 397, 0 }, { Model::EX, 397, 1 }, { Model::EX, 516, 0 }, { Model::AD, 516, 1 }, { Model::SR, 516, 0 } }) { g.model = md; x.s.engine.setGlobals(g); setPatchWaveNumber(x.patch, 0, w); x.go(); x.run(0.05); x.s.engine.allNotesOff(true); x.run(0.05); x.run(0.1, { { 0, 0x90, 60, 100 } }); CHECKI((x.s.engine.activeVoices() > 0) == (want == 1), std::to_string(w)); } }   // model limits
}
static void analogInputs() {
    for (Model md : { Model::AD, Model::SR }) { Rig x; Globals g; g.model = md; g.analog[0] = { 1, 0 }; g.analog[1] = { 1, 100 }; x.s.engine.setGlobals(g); std::vector<float> l(24000), r(24000), o[4]; for (size_t i = 0; i < l.size(); ++i) { l[i] = 0.5f * float(std::sin(6.283185307 * 1000 * double(i) / 48000)); r[i] = 0.25f * float(std::sin(6.283185307 * 3000 * double(i) / 48000)); } for (auto& q : o) q.resize(l.size()); for (int i = 0; i < 24000; i += 480) { float* p[4] = { &o[0][size_t(i)], &o[1][size_t(i)], &o[2][size_t(i)], &o[3][size_t(i)] }; const float* in[2] = { &l[size_t(i)], &r[size_t(i)] }; x.s.process(p, in, 480, nullptr, 0); }
        if (md == Model::AD) { CHECKI(std::abs(tone(o[0], 48000, 1000, 4800, 23000) - 0.5) < 0.01, str(tone(o[0], 48000, 1000, 4800, 23000))); CHECK(std::abs(tone(o[1], 48000, 3000, 4800, 23000) - 0.25) < 0.01); CHECK(tone(o[0], 48000, 3000, 4800, 23000) < 1e-3); } else CHECK(rms(o[0], 0, 24000) == 0); }
}
static void allEffects() {
    std::mt19937 r(8); std::vector<float> in(size_t(kFs * 1.5f)); for (size_t i = 0; i < in.size(); ++i) in[i] = i < 20000 ? 0.4f * float(std::sin(0.0884 * double(i))) + 0.2f * float(int(r() % 2001) - 1000) / 1000 : 0;
    for (int t = 0; t < 56; ++t) {
        for (int trial = 0; trial < 12; ++trial) { EffectsUnit u; FxConfig c; if (trial == 0) setFxType(c.fx[0], t); else c.fx[trial & 1] = fixture::randomFx(r, t); c.series = trial & 2; if (t >= 1 && trial == 0) c.mix3 = 11; u.set(c); FxMods m{}; for (auto& x : m) x = float(r() % 100) / 99; m[0] = 0; float pk = 0; bool ok = true; double diff = 0; float o[4][kBlock]; float* op[4] = { o[0], o[1], o[2], o[3] };
            for (size_t i = 0; i + kBlock <= in.size(); i += kBlock) { const float* b[4] = { &in[i], &in[i], &in[i], &in[i] }; if (i == 9600 && trial > 3) { c.fx[trial & 1] = fixture::randomFx(r, t); u.set(c); } u.process(b, m, op, kBlock, false); for (auto& q : o) for (int k = 0; k < kBlock; ++k) { ok &= std::isfinite(q[k]); pk = std::max(pk, std::abs(q[k])); diff += std::abs(q[k] - in[i + size_t(k)]); } }
            CHECKI(ok && pk < 30, std::string(kFxTypes[size_t(t)].name) + " peak " + str(pk)); if (t && trial == 0) CHECKI(diff > 1, kFxTypes[size_t(t)].name); }
    }
}
static void robustness() {
    std::mt19937 r(9); auto w = fixture::waves(); auto lib = std::make_unique<Library>(); for (int b = 0; b < 11; ++b) fixture::randomBank(r, *lib, b); Synth s; s.prepare(44100, true); s.engine.setWaves(w.get()); s.engine.setLibrary(lib.get()); std::vector<float> o[4]; for (auto& x : o) x.resize(1024); float* p[4] = { o[0].data(), o[1].data(), o[2].data(), o[3].data() }; float pk = 0; bool ok = true; long al = 0;
    for (int i = 0; i < 6000; ++i) { MidiEvent e[12]; const int n = int(r() % 1024) + 1; int ne = int(r() % 12); for (int k = 0; k < ne; ++k) { const int t = int(r() % 10); e[k] = { int(r() % unsigned(n)), uint8_t(t < 5 ? 0x90 : t < 7 ? 0x80 : t == 7 ? 0xB0 : t == 8 ? 0xE0 : r() % 20 == 0 ? 0xC0 : 0xD0), uint8_t(r() % 128), uint8_t(r() % 128) }; } std::sort(e, e + ne, [](auto& a, auto& b) { return a.offset < b.offset; }); if (i % 60 == 0) { Globals g; g.model = Model(r() % 4); g.midiMode = MidiMode(r() % 4); g.fxBypass = r() % 5 == 0; s.engine.setGlobals(g); s.engine.selectPerformance(int(r() % 11), int(r() % 50)); }
        allocs = 0; watch = true; s.process(p, nullptr, n, e, ne); watch = false; al += allocs; for (auto& q : o) for (int k = 0; k < n; ++k) { ok &= std::isfinite(q[size_t(k)]); pk = std::max(pk, std::abs(q[size_t(k)])); } CHECK(s.engine.activeVoices() >= 0 && s.engine.activeVoices() <= 32); }
    CHECK(ok); CHECKI(pk < 100, str(pk)); CHECKI(al == 0, std::to_string(al) + " allocations in process()"); s.engine.allNotesOff(true); s.process(p, nullptr, 1024, nullptr, 0); s.process(p, nullptr, 1024, nullptr, 0); CHECKI(s.engine.activeVoices() == 0, std::to_string(s.engine.activeVoices()));
}
static void silentWithoutPcm() {
    Control c; Synth s; s.prepare(48000, true); std::mt19937 r(10); auto l = std::make_unique<Library>(); fixture::randomBank(r, *l, 0); c.importSysex(dumpBank(*l, 0)); c.selectPerformance(0, 3); std::vector<float> o[4]; for (auto& x : o) x.resize(4800); float* p[4] = { o[0].data(), o[1].data(), o[2].data(), o[3].data() }; const MidiEvent e{ 0, 0x90, 60, 100 }; c.link.apply(s); s.engine.setGlobals(c.link.globals()); s.process(p, nullptr, 4800, &e, 1); CHECK(rms(o[0], 0, 4800) == 0 && rms(o[2], 0, 4800) == 0); CHECK(c.waveSet()->loaded == 0);
}
static void controlLayer() {
    std::mt19937 r(11); auto src = std::make_unique<Library>(); fixture::randomBank(r, *src, 0); fixture::randomBank(r, *src, 4); for (int n = 0; n < kSeqs; ++n) writeSequence(src->bank[0].ws, n, Sequence{}); Sequence q; q.name = "S"; q.steps = { { 40 }, { 41 } }; writeSequence(src->bank[0].ws, 2, q);
    std::copy_n(src->bank[0].patch[1], kPatchSize, src->bank[0].patch[9]); setName(src->bank[0].patch[9], "COPY"); auto* pt = src->bank[0].patch[5]; setRaw(pt, kPatchFields[pf::NumWaves], 0); setPatchWaveBank(pt, 0, 0); setPatchWaveNumber(pt, 0, 2); auto* pf0 = src->bank[0].perf[0]; for (int p = 0; p < 8; ++p) setPartPatch(partBlock(pf0, p), 0, -1); setPartPatch(partBlock(pf0, 0), 0, 5); setName(pf0, "Alpha \"One\"");
    Control c; Synth s; s.prepare(48000, false); auto pump = [&] { c.link.apply(s); s.engine.setGlobals(c.link.globals()); c.link.publish(s); c.poll(); }; pump(); CHECK(c.list(ItemKind::Performance).empty()); auto rep = c.importSysex(dumpBank(*src, 0)); CHECK(rep.changed()); c.importSysex(dumpBank(*src, 4)); pump(); CHECK(c.list(ItemKind::Performance).size() == 100 && c.list(ItemKind::Patch, 4).size() == 35 && c.list(ItemKind::WaveSequence, 0).size() == 1);
    CHECK(s.engine.library() != &c.library() && !std::memcmp(s.engine.library()->bank[4].patch, c.library().bank[4].patch, sizeof src->bank[4].patch)); CHECK(c.search("alpha").size() == 1);
    auto d = c.dependencies({ ItemKind::Performance, 0, 0 }); CHECKI(d.size() == 4, std::to_string(d.size())); int miss = 0; for (auto& x : d) miss += !x.available; CHECK(miss == 2); c.setWaveSet(fixture::waves()); pump(); d = c.dependencies({ ItemKind::Performance, 0, 0 }); for (auto& x : d) CHECK(x.available);
    bool found = false; for (auto& g : c.duplicates(ItemKind::Patch)) found |= std::count(g.begin(), g.end(), ItemId{ ItemKind::Patch, 0, 9 }) > 0; CHECK(found); c.setFavourite({ ItemKind::Patch, 0, 5 }, true); c.setCategory({ ItemKind::Patch, 0, 5 }, "Pads"); CHECK(c.search("", {}, true).size() == 1 && c.search("", ItemKind::Patch, false, "Pads").size() == 1);
    CHECK(c.manifestJson().find("Alpha \\\"One\\\"") != std::string::npos);
    c.selectPerformance(0, 0); pump(); CHECK(s.engine.currentNumber() == 0 && !c.performanceEdited()); c.setPartField(0, ppf::Level, 12); pump(); CHECK(c.performanceEdited() && partBlock(s.engine.performanceBuffer(), 0)[2] == 12); c.compare(true); pump(); CHECK(partBlock(s.engine.performanceBuffer(), 0)[2] == partBlock(pf0, 0)[2]); c.compare(false);
    CHECK(!c.writePerformance(4, 1)); CHECK(c.writePerformance(1, 7)); pump(); CHECK(partBlock(s.engine.library()->bank[1].perf[7], 0)[2] == 12 && s.engine.currentBank() == 1); c.protectInternal = true; CHECK(!c.writePerformance(1, 8)); c.protectInternal = false;
    c.openPatch(0, 5); c.setWaveField(0, wf::Cutoff, 33); CHECK(c.patchEdited()); CHECK(c.writePatch(0, 6)); auto seq = c.sequence(0, 2); seq.steps.push_back({ 50 }); CHECK(c.setSequence(0, 2, seq)); pump(); CHECK(s.engine.library()->bank[0].index.count[2] == 3); CHECK(!c.setSequence(4, 2, seq));
    s.engine.midi(0xC0, 57, 0); c.link.publish(s); c.poll(); CHECK(c.bank() == 1 && c.number() == 7);
    c.setPatchField(pf::HardSync, 1); c.globals.model = Model::EX; c.globals.transpose = -3; c.globalsChanged(); const auto st = c.save(); Control e; CHECK(e.load(st)); CHECK(e.save() == st); CHECK(e.globals == c.globals && e.patchEdited() && e.bank() == 1 && e.search("", {}, true).size() == 1);
    for (int t = 0; t < 300; ++t) { auto x = st; for (int k = 0; k < 4; ++k) x[r() % 200] = uint8_t(r()); if (t & 1) x.resize(r() % x.size()); Control z; z.load(x); z.manifestJson(); }
    for (int i = 0; i < 5000; ++i) { c.setPartField(0, ppf::Level, i % 100); if (i % 700 == 0) pump(); } for (int i = 0; i < 9; ++i) pump(); CHECK(partBlock(s.engine.performanceBuffer(), 0)[2] == 4999 % 100);   // far more edits than the queue holds
    allocs = 0; c.selectPerformance(0, 0); c.setWaveSet(fixture::waves()); allocs = 0; watch = true; c.link.apply(s); watch = false; CHECKI(allocs == 0, std::to_string(allocs));
}
static void frontPanel() {
    std::mt19937 r(12); auto src = std::make_unique<Library>(); for (int b : { 0, 1, 10 }) fixture::randomBank(r, *src, b); Control c; for (int b : { 0, 1, 10 }) c.importSysex(dumpBank(*src, b)); FrontPanel p(c); Synth s; s.prepare(48000, false); auto pump = [&] { c.link.apply(s); s.engine.setGlobals(c.link.globals()); c.link.publish(s); c.poll(); }; const bool show = std::getenv("WS_SHOW_LCD") != nullptr;
    // every page, for every model: nothing overlaps, nothing is cut off
    for (int m = 0; m < 4; ++m) for (int k = 0; k <= int(Page::Copy); ++k) { c.globals.model = Model(m); c.selectPerformance(0, m); p.open(Page(k)); const int e = p.layoutErrors(); for (int f = 0; f < p.numFields(); ++f) { p.key(Key::Right); if (Page(k) != Page::WritePerf && Page(k) != Page::WritePatch) { p.key(Key::Inc); p.key(Key::Dec); } } CHECKI(p.layoutErrors() == e, std::string(FrontPanel::pageName(Page(k))) + " " + std::to_string(p.layoutErrors() - e)); if (show && m == 2) { std::printf("--- %s\n", FrontPanel::pageName(Page(k))); for (int y = 0; y < 7; ++y) std::printf("|%s|\n", p.row(y).c_str()); std::printf("|"); for (int i = 0; i < 6; ++i) std::printf("%-6s|", p.softLabel(i).c_str()); std::printf("\n"); } pump(); }
    for (int t = 0; t < 56; ++t) for (int sl = 0; sl < 2; ++sl) { auto e = c.effects(); e.fx[sl] = fixture::randomFx(r, t); c.setEffects(e); p.open(Page::Effects); p.key(sl ? Key::Soft2 : Key::Soft1); for (int i = 0; i < 14; ++i) { const int b = p.layoutErrors(); p.key(Key::Down); if (p.layoutErrors() != b && show) for (int y = 0; y < 8; ++y) std::printf("!%s!\n", p.row(y).c_str()); } }
    CHECKI(p.layoutErrors() == 0, std::to_string(p.layoutErrors())); c.globals.model = Model::SR; c.globalsChanged(); p.open(Page::Select);
    // presets change at once, without ENTER
    c.selectPerformance(0, 10); p.key(Key::Right); p.key(Key::Inc); CHECK(c.number() == 11); p.dial(-3); CHECK(c.number() == 8); p.stepPerformance(1); CHECK(c.number() == 9); pump(); CHECK(s.engine.currentNumber() == 9);
    p.key(Key::D2); CHECK(c.number() == 9 && p.entry() == "2"); p.tick(500); CHECK(c.number() == 9); p.key(Key::D4); CHECK(c.number() == 24 && p.entry().empty());   // 2, 4: only 24 is ever selected
    p.key(Key::D7); CHECK(c.number() == 7); p.key(Key::D0); p.key(Key::D3); CHECK(c.number() == 3); p.key(Key::D4); p.tick(1300); CHECK(c.number() == 4); p.key(Key::D1); p.key(Key::Enter); CHECK(c.number() == 1); p.key(Key::D3); p.key(Key::Exit); p.tick(2000); CHECK(c.number() == 1);
    c.selectPerformance(0, 49); p.stepPerformance(1); CHECK(c.bank() == 1 && c.number() == 0); p.stepPerformance(-1); CHECK(c.bank() == 0 && c.number() == 49); c.selectPerformance(1, 49); p.stepPerformance(1); CHECK(c.bank() == 10); c.selectPerformance(0, 0); p.stepPerformance(-1); CHECK(c.bank() == 10 && c.number() == 49);
    // editing reaches the engine; compare, write, wave sequence editing
    c.selectPerformance(0, 0); for (int i = 0; i < 8; ++i) c.setPart(i, 0, i ? -1 : 4); p.open(Page::PartDetail); while (p.part()) p.key(Key::Soft2); p.key(Key::D3); p.key(Key::D7); pump(); CHECK(partBlock(s.engine.performanceBuffer(), 0)[2] == 37); p.key(Key::Compare); CHECK(p.compareLed()); p.key(Key::Compare); CHECK(!p.compareLed()); p.open(Page::WritePerf); p.key(Key::Enter); CHECK(!c.performanceEdited() && partBlock(c.library().bank[0].perf[0], 0)[2] == 37);
    p.open(Page::Name); for (char ch : std::string("Hello")) p.type(ch); CHECK(getName(c.performance()).substr(0, 5) == "Hello");
    { Sequence q; q.steps = { { 40 }, { 41 } }; for (int n = 0; n < kSeqs; ++n) c.setSequence(0, n, q); p.open(Page::WaveSeq); p.key(Key::Right); p.key(Key::D0); p.key(Key::D3); CHECK(p.row(0).find("03") != std::string::npos); p.key(Key::Down); p.key(Key::Soft3); CHECK(c.sequence(0, 3).steps.size() == 3); p.key(Key::Soft4); CHECK(c.sequence(0, 3).steps.size() == 2); p.key(Key::Right); p.key(Key::Minus); p.key(Key::D1); p.key(Key::D2); bool neg = false; for (auto& x : c.sequence(0, 3).steps) neg |= x.coarse == -12 || x.fine == -12; CHECK(neg); }
    p.open(Page::Global); p.jumpMark(true); p.open(Page::Select); p.key(Key::Jump); CHECK(p.page() == Page::Global); p.key(Key::Exit); CHECK(p.page() == Page::Select);
    for (int i = 0; i < 60000; ++i) { const unsigned a = r() % 40; if (a < 27) p.key(Key(a)); else if (a < 33) p.dial(int(r() % 9) - 4); else if (a < 36) p.click(int(r() % 240), int(r() % 64)); else if (a == 36) p.type(char(32 + r() % 95)); else if (a == 37) p.tick(400); else if (a == 38) p.jumpMark(r() & 1); if (static int seen = 0; show && p.layoutErrors() != seen) { seen = p.layoutErrors(); for (int y = 0; y < 8; ++y) std::printf("#%s#\n", p.row(y).c_str()); } if (i % 50 == 0) pump(); }
    CHECKI(p.layoutErrors() == 0, std::to_string(p.layoutErrors()));
}
static void speed() {
    Rig x(48000, true); x.g(pf::NumWaves, 2); FxConfig c; setFxType(c.fx[0], 1); setFxType(c.fx[1], 1); encodeFx(c, x.perf + kFxOffset); for (int k = 0; k < 4; ++k) x.v(k, wf::Exciter, 50); x.go(); std::vector<MidiEvent> e; for (int i = 0; i < 8; ++i) e.push_back({ 0, 0x90, uint8_t(48 + i * 5), 100 }); const auto t = std::chrono::steady_clock::now(); x.run(10, e, 256); const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); std::printf("    32 voices + 2 reverbs: %.1f %% of one core at 48 kHz\n", sec * 10); CHECK(x.s.engine.activeVoices() == 32);
}
// The SR directory reader and the search for the PCM layout, on invented ROMs
static void srDirectory() {
    for (int layout = 0; layout < 4; ++layout) {
        const auto f = fixture::sr(layout); const auto d = readSrDirectory(f.fw); CHECKI(d.valid, d.error); if (!d.valid) { for (auto& c : d.checks) std::printf("%s: %s\n", c.name.c_str(), c.detail.c_str()); continue; }
        CHECK(d.names.size() == 484 && d.zones.size() == size_t((131 + 89) * 3 + (234 + 30) * 9)); const auto o = resolveSrPcm(d, f.chips); CHECK(o.verdict == WaveScan::Verdict::Verified); if (o.verdict != WaveScan::Verdict::Verified || layout == 0) for (auto& c : o.checks) std::printf("    %s: %s\n", c.name.c_str(), c.detail.c_str());
        std::vector<uint8_t> x; std::string e; CHECK(assembleRom(f.chips, o.rom, x, e)); CHECK(x.size() == f.pcm.size() * 2); static const int blocks[6] = { 0, 1, 2, 5, 6, 7 };
        for (int k = 0; k < 6 && x.size() == f.pcm.size() * 2; ++k) { int bad = 0; const int mask = k < 4 ? 0xFFF0 : 0xFF00; for (int i = 0; i < 0x80000; ++i) { const auto a = size_t(blocks[k] * 0x80000 + i); bad += ((x[2 * a] << 8 | x[2 * a + 1]) ^ f.pcm[a]) & mask ? 1 : 0; } CHECKI(bad == 0, "layout " + std::to_string(layout) + " block " + std::to_string(blocks[k]) + ": " + std::to_string(bad)); }
        const auto m = parseWaveMap(o.csv()); std::vector<std::string> er; const auto s = buildFromMap(f.chips, m.entries, er); CHECK(m.errors.empty() && er.empty() && s->loaded == 484);
        if (layout == 0) { Rig q; q.s.engine.setWaves(s.get()); int out = 0; for (int w : { 32, 100, 163, 300, 397, 486, 515 }) { setPatchWaveNumber(q.patch, 0, w); q.go(); const auto a = q.run(0.3, { { 0, 0x90, 57, 100 }, { 9600, 0x80, 57, 0 } }); out += rms(a[0], 100, 2000) > 1e-4; } CHECKI(out == 7, std::to_string(out)); }
    }
    { auto f = fixture::sr(0); std::mt19937 r(5); for (auto& c : f.chips) for (auto& b : c.data) b = uint8_t(r()); const auto o = resolveSrPcm(readSrDirectory(f.fw), f.chips); CHECK(o.verdict != WaveScan::Verdict::Verified && o.map.empty()); }   // noise: nothing may be claimed
    { auto f = fixture::sr(0); f.fw.data[0x40034] = 9; CHECK(!readSrDirectory(f.fw).valid); }
}
static void parameterChanges() {
    Control c; std::vector<uint8_t> reply; int accepted = 0; auto send = [&](int n, const std::string& v) { std::vector<uint8_t> m = { 0xF0, 0x42, 0x30, 0x28, uint8_t(n < 380 ? 0x41 : n < 407 ? 0x42 : 0x43), uint8_t(n & 127), uint8_t(n >> 7) }; for (char ch : v) m.push_back(uint8_t(ch)); m.push_back(0); m.push_back(0xF7); return c.handleIncomingSysex(m, reply); };
    auto w = [&](int k, int f) { return getRaw(waveBlock(c.patch(), k), kWaveFields[size_t(f)]); }; auto g = [&](int f) { return getRaw(c.patch(), kPatchFields[size_t(f)]); }; auto part = [&](int k, int f) { return getRaw(partBlock(c.performance(), k), kPartFields[size_t(f)]); };
    CHECK(send(3, "Test\x7FName") && getName(c.performance()) == "Test Name" && send(59, "A PATCH") && getName(c.patch()) == "A PATCH");
    CHECK(send(56, "3") && send(57, "10") && send(58, "7") && send(61, "88") && send(68, "-20") && send(70, "1500") && partBank(partBlock(c.performance(), 2)) == wireBankToSlot(10) && partBlock(c.performance(), 2)[1] == 7 && part(2, ppf::Level) == 88 && part(2, ppf::Detune) == -20 && part(2, ppf::Delay) == 1500);
    CHECK(send(79, "2") && send(93, "61") && send(127, "3") && send(128, "1") && send(133, "7") && send(144, "-33") && send(124, "12") && w(2, wf::Cutoff) == 61 && w(2, wf::Lfo1Shape) == 0x83 && w(2, wf::Lfo1RateSrc) == 7 && w(2, wf::Lfo2RateAmt) == -33 && w(2, wf::KeyAegR) == 12);
    CHECK(send(162, "403") && send(164, "55") && send(167, "100") && send(373, "1") && patchWaveNumber(c.patch(), 2) == 403 && w(2, wf::Level) == 55 && w(2, wf::Slope) == 50 && (w(2, wf::Output) & 8)); CHECK(send(411, "500") && patchWaveNumber(c.patch(), 2) == 500);
    CHECK(send(193, "4") && send(195, "254") && send(196, "0") && send(194, "50") && g(pf::MixX4) == 254 && g(pf::MixY4) == 0 && g(pf::MixRate4) == 50 && formatValue(Disp::MixY, 0) == "+127"); CHECK(send(77, "4") && patchWaves(c.patch()) == 4 && send(77, "2") && patchWaves(c.patch()) == 2);
    CHECK(send(258, "12") && send(260, "5") && c.effects().fx[0].type == 12 && c.effects().mix3 == 5 && send(42, "-10") && c.globals.masterTuneCents == -10); CHECK(!send(93, "xx") && !send(500, "1") && !send(451, "1") && !send(58, "99"));
    std::mt19937 r(3); for (int n = 0; n < 600; ++n) for (int k = 0; k < 4; ++k) accepted += send(n, std::to_string(int(r() % 700) - 200)); std::vector<uint8_t> z = { 0xF0, 0x42, 0x30, 0x28, 0x41, 5, 0xF7 }; c.handleIncomingSysex(z, reply); CHECK(accepted > 400);   // nothing out of range gets in
    for (int k = 0; k < 4; ++k) for (auto& f : kWaveFields) { const int v = getRaw(waveBlock(c.patch(), k), f); CHECKI(v >= f.lo && v <= f.hi, f.id); }
}
static void srFirmware() {   // runs only where the user's own firmware has been supplied
    RomManager m; firmwareFolder(m); bool have = false; for (auto& s : m.status()) have = have || (s.set == "SR" && s.complete()); if (!have) { std::printf("    skipped: no SR firmware in ROMS/Firmware\n"); skipped = true; return; }
    const auto im = m.image("SR"); const auto d = readSrDirectory(im); CHECKI(d.valid, d.error); for (auto& c : d.checks) { std::printf("    %s: %s\n", c.name.c_str(), c.detail.c_str()); } CHECK(d.zones.size() == 1029 + 264 * 9);
    auto u16 = [&](uint32_t a) { return int(im.data[a - im.base] << 8 | im.data[a - im.base + 1]); }; double env = 0, lfo = 0, fall = 0, sq = 0, lev = 0, pan = 0, tim = 0;
    for (int i = 0; i < 100; ++i) { const auto k = uint32_t(2 * i); if (i) env = std::max(env, std::abs(double(law::envStep(i)) - u16(0xC13795 + k)) / std::max(200, u16(0xC13795 + k))); lfo = std::max(lfo, std::abs(double(law::lfoStep(i)) / u16(0xC134CD + k) - 1)); lev = std::max(lev, std::abs(i * 32767 / 99.0 - u16(0xC130DB + k))); tim = std::max(tim, double(std::abs(kRateTab[size_t(i)] - u16(0xC1385D + k)))); }
    for (int i = 0; i < 256; ++i) fall = std::max(fall, std::abs(double(law::fall(float(i) / 255)) * 65536 - u16(0xC13595 + uint32_t(2 * i)))); for (int i = 0; i < 128; ++i) sq = std::max(sq, std::abs(double(law::square((float(i) + 0.5f) / 128)) * 32767 - u16(0xC13925 + uint32_t(2 * i)))); for (int i = 0; i <= 100; ++i) pan = std::max(pan, std::abs(std::sqrt(i / 100.0) * 255 - (u16(0xC12EC7 + uint32_t(2 * i)) >> 8)));
    std::printf("    laws against the tables: envelope %.4f, LFO %.4f, fall %.1f/65536, square %.1f/32767, level %.1f/32767, pan %.1f/255, fade %.0f\n", env, lfo, fall, sq, lev, pan, tim); CHECK(env < 0.02 && lfo < 0.03 && fall < 24 && sq <= 1 && lev <= 1 && pan <= 1.01 && tim == 0);
    auto l = std::make_unique<Library>(); CHECK(importSrBanks(*l, m).banks == 8); int steps = 0; for (int b = 3; b < 11; ++b) for (int s = 0; s < kSeqs; ++s) steps += l->bank[b].index.count[size_t(s)]; CHECK(steps > 2000); std::printf("    8 banks, %d wave sequence steps\n", steps);
}
// The one ROM bank of the EX and A/D, against the SR's ROM11
static void presetBank() {
    namespace fs = std::filesystem; std::error_code ec; RomManager sr; firmwareFolder(sr); auto ref = std::make_unique<Library>(); const bool haveSr = importSrBanks(*ref, sr).banks == 8; RomManager all; if (fs::is_directory(WS_ROM_FOLDER, ec)) for (auto& f : fs::recursive_directory_iterator(WS_ROM_FOLDER, ec)) if (f.is_regular_file() && f.file_size() == 0x20000) { std::ifstream i(f.path(), std::ios::binary); all.add(f.path().filename().string(), { std::istreambuf_iterator<char>(i), {} }); }
    { auto l = std::make_unique<Library>(); RomManager none; CHECK(!importPresetBank(*l, none) && !l->bank[10].present); Control c; CHECK(c.importRomBanks(false) == 0); }
    int sets = 0; for (const char* set : { "EX v3.19", "A/D v1.25", "A/D v1.18" }) {
        Control c; int parts = 0; for (auto& f : all.loaded()) if (f.info && std::string(f.info->set) == set) { c.roms.add(f.name, f.data); ++parts; } if (parts != 2) continue;
        ++sets; CHECK(c.importRomBanks(true) == 1); const auto& b = c.library().bank[10]; CHECK(b.present && !c.library().bank[3].present); for (int i = 0; i < kPerfs; ++i) { const auto n = getName(b.perf[i]); CHECK(!n.empty() && std::all_of(n.begin(), n.end(), [](char x) { return x >= 32 && x < 127; })); for (int q = 0; q < 8; ++q) if (const auto* k = partBlock(b.perf[i], q); partUsed(k)) CHECK(partBank(k) < kNumBanks && k[1] < kPatches); }
        if (haveSr) { size_t same = 0; const auto& r = ref->bank[10]; const size_t n = sizeof b.perf + sizeof b.patch + sizeof b.ws; auto count = [&](const uint8_t* x, const uint8_t* y, size_t k) { for (size_t i = 0; i < k; ++i) same += x[i] == y[i]; }; count(&b.perf[0][0], &r.perf[0][0], sizeof b.perf); count(&b.patch[0][0], &r.patch[0][0], sizeof b.patch); count(b.ws, r.ws, sizeof b.ws); std::printf("    %s: %zu of %zu bytes as in the SR\n", set, same, n); CHECK(same * 100 > n * 99); }
    }
    if (!sets) { std::printf("    skipped: no EX or A/D firmware in ROMS/Firmware\n"); skipped = true; }
}
static void waveScan() {
    for (int layout = 0; layout < 4; ++layout) {
        const auto f = fixture::rom(layout); const auto o = scanWaves(f.fw, f.chips); CHECK(o.verdict == WaveScan::Verdict::Verified); if (o.verdict != WaveScan::Verdict::Verified) std::printf("layout %d (%zu zones)\n%s", layout, f.truth.size(), o.report().c_str());
        CHECK(o.map.size() == f.truth.size()); int bad = 0; double worst = 0; const char* first = nullptr; if (o.map.size() == f.truth.size()) for (size_t i = 0; i < f.truth.size(); ++i) { const auto& a = o.map[i]; const auto& b = f.truth[i]; const bool same = a.wave == b.wave && a.hiKey == b.hiKey && a.offset == b.offset && a.length == b.length && a.loopStart == b.loopStart && a.loopEnd == b.loopEnd; if (!same && !bad++) std::printf("layout %d, zone %zu: wave %d/%d key %d/%d offset %d/%d length %d/%d loop %d-%d/%d-%d\n", layout, i, a.wave, b.wave, a.hiKey, b.hiKey, a.offset, b.offset, a.length, b.length, a.loopStart, a.loopEnd, b.loopStart, b.loopEnd); worst = std::max(worst, std::abs(a.root - b.root)); }
        (void) first; CHECK(bad == 0); CHECK(worst < 0.6);
        const auto m = parseWaveMap(o.csv()); CHECK(m.errors.empty() && m.entries.size() == o.map.size() && m.names.size() == 484); std::vector<std::string> e; const auto s = buildFromMap(f.chips, m.entries, e); CHECK(e.empty() && s->loaded == 484);
    }
}
static void waveScanRejects() {
    { auto f = fixture::rom(1); f.fw.data.assign(f.fw.data.size(), 0); std::mt19937 r(3); for (auto& b : f.fw.data) b = uint8_t(r()); const auto o = scanWaves(f.fw, f.chips); CHECK(o.verdict != WaveScan::Verdict::Verified); }   // no directory: nothing may be invented
    { const auto f = fixture::rom(1, 7, true); CHECK(scanWaves(f.fw, f.chips).verdict != WaveScan::Verdict::Verified); }
    { auto f = fixture::rom(3); std::mt19937 r(5); for (auto& c : f.chips) for (auto& b : c.data) b = uint8_t(r()); const auto o = scanWaves(f.fw, f.chips); CHECK(o.verdict == WaveScan::Verdict::NotFound); }
    { RomManager m; const auto o = scanWaves(m, "SR", "SR waves"); CHECK(o.verdict == WaveScan::Verdict::NotFound && o.map.empty()); }
}
// Four made-up expansion ROMs with the header, tables and block layout of the real ones; the signals are sums of two sines.
static std::array<std::vector<uint8_t>, 4> cardFixture() {
    constexpr int N = 0x80000; std::vector<int> x(size_t(3 * N), 0); std::vector<std::array<int, 3>> smp; std::vector<int> offsets; std::mt19937 r(11); int at[3] = { 40, 40, 200 };
    for (int w = 0; w < 100; ++w) { const int b = w % 3, period = 40 + int(r() % 160), lead = 100 + int(r() % 900), n = period * 3, st = b * N + at[b]; for (int i = 0; i < lead + n + 2; ++i) x[size_t(st + i)] = int(12000 * std::sin(6.283185307179586 * (i % period) / period) + 6000 * std::sin(6.283185307179586 * 3 * (i % period) / period + 1)); smp.push_back({ st, st + lead, st + lead + n }); at[b] += lead + n + 60; offsets.push_back(period); }
    auto put = [&](int a, int v) { x[size_t(2 * N + a)] = int16_t(v); }; auto put32 = [&](int a, uint32_t v) { put(a, int(v & 0xFFFF)); put(a + 1, int(v >> 16)); }; auto bytes = [&](int a, int lo, int hi) { put(a, (lo & 255) | hi << 8); };
    const int waves = 0x70000, zones = waves + 119 * 7, samples = zones + 100 * 5; bytes(0, 'K', 'O'); bytes(1, 'R', 'G'); put32(8, uint32_t(2 * N + waves)); put(10, 119); put(11, 89); put32(16, uint32_t(2 * N + zones)); put(18, 100); put32(20, uint32_t(2 * N + samples));
    for (int w = 0; w < 119; ++w) { const int a = waves + 7 * w; put(a, w < 89 ? w : 0); bytes(a + 1, w >= 89, w < 88 ? 1 : 12); if (w >= 89) bytes(a + 1, 1, 0); for (int k = 0; k < 5; ++k) bytes(a + 2 + k, k ? ' ' : 'T', k ? ' ' : 'A' + w % 26); }
    for (int z = 0; z < 100; ++z) { const double root = 69 + 12 * std::log2(31250.0 / offsets[size_t(z)] / 440); const int key = int(std::ceil(root)), off = int(std::lround((key - root) * 128)); put(zones + 5 * z, z); bytes(zones + 5 * z + 1, z < 88 ? 127 : 20 + z, 5); bytes(zones + 5 * z + 2, 0, key); put(zones + 5 * z + 3, 0); put(zones + 5 * z + 4, 0);
        const int a = samples + 7 * z; bytes(a, off >> 8, off & 255); put32(a + 1, uint32_t(smp[size_t(z)][0])); put32(a + 3, uint32_t(smp[size_t(z)][1]) | 1u << 26); put32(a + 5, uint32_t(smp[size_t(z)][2])); }
    std::array<std::vector<uint8_t>, 4> o; for (auto& v : o) v.resize(N); for (int i = 0; i < N; ++i) { o[0][size_t(i)] = uint8_t(x[size_t(i)] >> 8); o[1][size_t(i)] = uint8_t(x[size_t(N + i)] >> 8); o[2][size_t(i)] = uint8_t(x[size_t(2 * N + i)]); o[3][size_t(i)] = uint8_t(x[size_t(2 * N + i)] >> 8); }
    return o;
}
static void expansionRoms() {
    const char* names[4] = { "ws3p7.bin", "ws3p8.bin", "ws3p9.bin", "ws4p0.bin" }; const auto good = cardFixture(); auto scan = [&](const std::array<std::vector<uint8_t>, 4>& c, int skip = -1) { RomManager m; for (int k = 0; k < 4; ++k) if (k != skip) m.add(names[k], c[size_t(k)]); return std::pair(scanExpansion(m), m); };
    { const auto [o, m] = scan(good); CHECKI(o.verdict == WaveScan::Verdict::Verified, o.report()); CHECK(o.map.size() == 100); std::vector<std::string> e; const auto parsed = parseWaveMap(o.csv()); const auto w = buildFromMap(m.loaded(), parsed.entries, e); CHECKI(w->loaded == 89 && e.empty(), std::to_string(w->loaded)); CHECK(w->waves[396].zones.empty() && w->waves[397].zones.size() == 1 && w->waves[485].zones.size() == 12);
      bool noCycles = false; for (auto& c : o.checks) noCycles = noCycles || (c.name == "single cycles" && !c.ok); CHECK(noCycles);
      for (int n : { 397, 398, 399, 420 }) { const auto& q = w->samples[size_t(w->waves[size_t(n)].zones[0].sample)]; const double p = 31250 / (440 * std::exp2((q.root - 69) / 12)); CHECKI(std::abs((q.loopEnd - q.loopStart) / p - 3) < 0.003, str((q.loopEnd - q.loopStart) / p)); } }
    for (int k = 0; k < 4; ++k) CHECK(scan(good, k).first.verdict == WaveScan::Verdict::NotFound);
    { auto c = good; std::swap(c[0], c[1]); CHECK(scan(c).first.verdict != WaveScan::Verdict::Verified); }                       // the two 8 bit chips exchanged
    { auto c = good; std::swap(c[2], c[3]); CHECK(scan(c).first.verdict != WaveScan::Verdict::Verified); }                       // the bytes of the 16 bit block exchanged
    { auto c = good; for (int k = 0; k < 2; ++k) std::rotate(c[size_t(k)].begin(), c[size_t(k)].begin() + 1, c[size_t(k)].end()); CHECK(scan(c).first.verdict != WaveScan::Verdict::Verified); }   // one sample off
    { std::mt19937 r(3); for (int t = 0; t < 12; ++t) { auto c = good; for (int k = 0; k < 4000; ++k) c[size_t(2 + r() % 2)][0x70000 + r() % 2100] = uint8_t(r()); CHECK(scan(c).first.verdict != WaveScan::Verdict::Verified); } }         // garbage in the tables
}
// Several files for RAM3: one gets the slot, the next goes to the card slot, no more; nothing is overwritten.
static void ram3Files() {
    std::mt19937 r(21); std::vector<NamedData> f; auto bank = [&](const char* name) { auto l = std::make_unique<Library>(); fixture::randomBank(r, *l, 0); for (auto& p : l->bank[0].perf) setPartPatch(partBlock(p, 0), 0, 3); auto a = dumpAllPatches(*l, 0), b = dumpAllPerformances(*l, 0), c = dumpWaveSequences(*l, 0); a.insert(a.end(), b.begin(), b.end()); a.insert(a.end(), c.begin(), c.end()); f.push_back({ name, a }); return l; };
    const auto ex = bank("FACTORY3.SYX"), ad = bank("WSADRAM3.SYX"), sr = bank("RAM3_SR.syx"), one = bank("ram1.syx"); auto lib = std::make_unique<Library>(); const auto rep = importLibrary(*lib, f); CHECK(rep.size() == 4);
    auto name = [](const Bank& b) { return std::string(reinterpret_cast<const char*>(b.perf[7]), 16); }; CHECK(name(lib->bank[0]) == name(one->bank[0])); CHECK(!lib->bank[1].present); CHECK(name(lib->bank[2]) == name(sr->bank[0])); CHECK(name(lib->bank[kCardBank]) == name(ex->bank[0])); CHECK(partBank(partBlock(lib->bank[2].perf[0], 0)) == 2 && partBank(partBlock(lib->bank[kCardBank].perf[0], 0)) == kCardBank);
    int skipped = 0; for (auto& x : rep) skipped += x.report.skipped; CHECK(skipped == 1);
}
// The model of the effects chip with short programs of our own.
struct ChipProgram {
    korgm1::Mde chip; uint8_t w[128][6]{};
    // operation, write and latch of an instruction stand in the word after it. out: 0..3 strobes the accumulator before this word to an output
    void word(int k, int addr, int src, int c, int op = 0, bool write = false, bool latchT = false, int h = 0, int g = 0, bool cr = false) {
        auto& a = w[k]; auto& b = w[(k + 1) & 127]; a[0] = uint8_t(addr); a[1] = uint8_t(addr >> 8); const int v = std::abs(c) | (c < 0 ? 0x200 : 0) | (cr ? 0x400 : 0) | src << 11; a[2] = uint8_t(v); a[3] = uint8_t((a[3] & 0xC0) | v >> 8);
        b[3] = uint8_t((b[3] & 0x3F) | op << 6); if (write) b[5] |= 0x40; if (latchT) b[4] |= 8; a[4] |= uint8_t(g << 4); a[5] |= uint8_t(h);
    }
    void load(int strobe) {
        for (int k = 0; k < 128; ++k) { const int slot = ((k + 2) >> 5) & 3; w[k][4] = uint8_t((w[k][4] & 0xFC) | (k == strobe ? 3 : k > 100 && k < 104 && k - 101 != slot ? slot : slot)); for (int r = 0; r < 6; ++r) chip.portWrite(r, w[k][r]); chip.portWrite(6, uint8_t(k)); }
    }
    float run(float a, float b = 0) { const float in[4] = { a, b, 0, 0 }; float o[4]; chip.sample(in, o); return o[0]; }
};
static void effectsChip() {
    { ChipProgram p; p.word(10, 0, 4, 256); p.word(11, 0, 1, 256, 2); p.load(12); CHECKI(std::abs(p.run(0.4f) - 0.3f) < 1e-6f, str(p.run(0.4f))); }                      // half of the bus, plus half of that
    { ChipProgram p; p.word(10, 0x100, 4, 256); p.word(11, 0x100, 0, 0, 0, true); p.word(12, 0x100 + 25, 0, 0); p.word(13, 0, 0, 511); p.load(14); int at = -1; for (int i = 0; i < 60; ++i) if (std::abs(p.run(i == 0 ? 1.f : 0.f)) > 0.1f) { CHECK(at < 0); at = i; } CHECKI(at == 25, std::to_string(at)); }   // a delay line
    { ChipProgram p; p.word(10, 0, 4, 256, 0, false, true); p.word(11, 0, 5, 256, 0, false, true); p.word(12, 0, 2, 511); p.load(13); CHECKI(std::abs(p.run(0.8f, 0.2f) - 0.4f * 511 / 512) < 1e-5f, str(p.run(0.8f, 0.2f))); }   // T is read one word late: A, not B
    { ChipProgram p; p.word(10, 0, 4, 256, 0, false, false, 4); p.load(11); CHECKI(std::abs(p.run(-0.5f) - 0.25f) < 1e-6f, "magnitude"); }                                  // H 4
    { ChipProgram p; p.word(10, 0, 4, 256, 0, false, false, 4); p.word(11, 0, 1, 256, 0, false, false, 8); p.load(12); CHECKI(std::abs(p.run(-0.5f) + 0.125f) < 1e-6f && std::abs(p.run(0.5f) - 0.125f) < 1e-6f, "sign"); }   // H 8 puts it back
    { ChipProgram p; p.word(10, 0, 4, 511); p.word(11, 0, 1, 511, 2); p.word(12, 0, 1, 511, 2); p.word(13, 0, 1, 511, 2); p.load(14); CHECKI(p.run(1) == 4 && p.run(-1) == -4, "limit"); }
}
// The effects as the SR's own operating system makes them; needs the user's two system ROMs.
struct ChipRig {
    std::unique_ptr<ChipEffects> e; FxMods mod{}; std::string why; ChipRig() { RomManager m; firmwareFolder(m); e = ChipEffects::create(m, why); mod[7] = mod[8] = 1; mod[13] = mod[14] = 0.5f; }
    std::array<std::vector<float>, 4> run(const FxConfig& c, int n, std::function<void(int, float*)> in) {
        uint8_t b[kFxBlockSize]{}; encodeFx(c, b); e->load(b); e->settle(); std::array<std::vector<float>, 4> o; for (auto& x : o) x.resize(size_t(n));
        for (int k = 0; k + 16 <= n; k += 16) { float x[4][16]{}; for (int i = 0; i < 16; ++i) { float t[4]{}; in(k + i, t); for (int q = 0; q < 4; ++q) x[q][i] = t[q]; } const float* bus[4] = { x[0], x[1], x[2], x[3] }; float* out[4] = { &o[0][size_t(k)], &o[1][size_t(k)], &o[2][size_t(k)], &o[3][size_t(k)] }; e->process(bus, mod, out, 16, false); }
        return o;
    }
    static FxConfig fx(int type, std::initializer_list<std::pair<int, int>> v) { FxConfig c; c.series = true; c.mix3 = c.mix4 = 1; setFxType(c.fx[0], type); for (auto [i, x] : v) c.fx[0].p[size_t(i)] = x; if (type >= 54) c.fx[1] = c.fx[0]; return c; }
};
static double tone(const std::vector<float>& x, double hz, size_t from) { double a = 0, b = 0; for (size_t i = from; i < x.size(); ++i) { const double w = 6.283185307179586 * hz * double(i) / 31250; a += x[i] * std::cos(w); b += x[i] * std::sin(w); } return 2 * std::hypot(a, b) / double(x.size() - from); }
static void originalEffects() {
    ChipRig r; if (!r.e) { std::printf("  skipped: %s\n", r.why.c_str()); skipped = true; return; } auto impulse = [](int k, float* t) { t[0] = t[1] = k == 0; };
    { FxConfig c; c.mix3 = c.mix4 = 0; const auto o = r.run(c, 320, [](int, float* t) { t[0] = t[1] = 0.1f; }); CHECKI(std::abs(o[0][300] - 0.1f) < 0.001f && std::abs(o[1][300] - 0.1f) < 0.001f, "parallel routing as the first program: " + str(o[0][300])); }
    RomManager m; firmwareFolder(m); auto lib = std::make_unique<Library>(); importSrBanks(*lib, m);
    for (int j = 0; j < 400; j += 5) { const uint8_t* b = lib->bank[3 + j / 50].perf[j % 50] + kFxOffset; FxConfig c; decodeFx(b, c); r.e->load(b); r.e->settle(); CHECKI(r.e->ok() && r.e->type(0) == c.fx[0].type && r.e->type(1) == c.fx[1].type, std::to_string(j)); }
    auto peak = [](const std::vector<float>& x, size_t from) { size_t at = from; for (size_t i = from; i < x.size(); ++i) if (std::abs(x[i]) > std::abs(x[at])) at = i; return at; };
    { const auto o = r.run(ChipRig::fx(15, { { 0, 100 }, { 3, 250 }, { 6, 0 }, { 7, 50 } }), 25000, impulse); const size_t a = peak(o[0], 0), b = peak(o[0], a + 100); CHECKI(std::abs(double(a) / 31.25 - 250) < 0.2 && std::abs(double(b) / 31.25 - 500) < 0.3, str(double(a) / 31.25)); CHECK(std::abs(o[0][a] - 0.98f) < 0.02f && std::abs(o[1][peak(o[1], 0)] - 0.98f) < 0.02f); }
    { const auto o = r.run(ChipRig::fx(15, { { 0, 0 } }), 3200, impulse); CHECKI(std::abs(o[0][peak(o[0], 0)] - 0.98f) < 0.02f && std::abs(o[1][peak(o[1], 0)] - o[0][peak(o[0], 0)]) < 0.01f, "dry"); }
    for (int mix : { 0, 1 }) { auto c = ChipRig::fx(0, {}); c.mix3 = c.mix4 = mix; const auto o = r.run(c, 3200, [](int k, float* t) { t[2] = 0.5f * (k == 0); t[3] = 0.25f * (k == 0); }); auto at = [&](size_t q) { return std::abs(o[q][peak(o[q], 0)]); };   // series: C and D always leave by outputs 3 and 4; mix 1 also sends them past effect 2 to 1 and 2
      CHECKI(std::abs(at(2) - 0.5f) < 0.01f && std::abs(at(3) - 0.25f) < 0.01f && std::abs(at(0) - 0.5f * float(mix)) < 0.01f && std::abs(at(1) - 0.25f * float(mix)) < 0.01f, "buses C and D: " + str(at(0)) + " " + str(at(1)) + " " + str(at(2)) + " " + str(at(3))); }
    for (int f : { 25, 75 }) { double best = 0, at = 0; for (double hz = 300; hz < 9000; hz *= 1.25) { const auto o = r.run(ChipRig::fx(36, { { 0, 20 }, { 1, 0 }, { 2, f }, { 3, 12 }, { 4, 50 }, { 7, 12 }, { 8, 0 } }), 4800, [&](int k, float* t) { t[0] = 0.1f * float(std::sin(6.283185307179586 * hz * k / 31250)); }); const double g = tone(o[0], hz, 1600) / 0.1; if (g > best) { best = g; at = hz; } } CHECKI(best > 2 && (f == 25 ? at > 900 && at < 1700 : at > 3300 && at < 5600), str(at)); }
    { auto sine = [](float g) { return [g](int k, float* t) { t[0] = t[1] = g * float(std::sin(0.06 * k)); }; }; const auto o = r.run(ChipRig::fx(30, { { 0, 10 }, { 1, 60 }, { 2, 100 }, { 6, 20 } }), 9600, sine(0.5f)); float lo = 0, hi = 0; for (size_t i = 4800; i < 9600; ++i) { lo = std::min(lo, o[0][i]); hi = std::max(hi, o[0][i]); } CHECKI(hi > 0.1f && std::abs(hi + lo) < 0.02f * hi, str(hi) + " " + str(lo));
      const auto q = r.run(ChipRig::fx(49, {}), 16000, sine(0.1f)), l = r.run(ChipRig::fx(49, {}), 16000, sine(1.0f)); const double a = tone(q[0], 0.06 * 31250 / 6.283185307179586, 8000), b = tone(l[0], 0.06 * 31250 / 6.283185307179586, 8000); CHECKI(a > 0.05 && b / a < 9, str(b / a)); }
    for (int t : { 50, 54 }) for (int mode = 0; mode < 3; ++mode) { const auto o = r.run(ChipRig::fx(t, { { 4, 0 } }), 9600, [&](int k, float* x) { if (mode != 1) x[0] = 0.3f * float(std::sin(0.06 * k)); if (mode != 2) x[1] = 0.3f * float(std::fmod(k * 0.0035, 2) - 1); }); double s = 0; for (size_t i = 4800; i < 9600; ++i) s += o[0][i] * o[0][i]; s = std::sqrt(s / 4800); CHECKI(mode == 0 ? s > 0.02 : s < 1e-3, std::to_string(t) + " " + std::to_string(mode) + " " + str(s)); }
    { r.mod[1] = 0; auto c = ChipRig::fx(15, { { 0, 0 }, { 1, 1 }, { 2, 15 }, { 3, 100 }, { 7, 0 } }); r.run(c, 16, impulse); r.mod[1] = 1; uint8_t b[kFxBlockSize]{}; encodeFx(c, b); r.e->load(b); std::vector<float> z(16), y[4]; for (auto& v : y) v.resize(16); const float* in[4] = { z.data(), z.data(), z.data(), z.data() }; float* out[4] = { y[0].data(), y[1].data(), y[2].data(), y[3].data() };
      float echo = 0; for (int k = 0; k < 500; ++k) { z[0] = k == 300; r.e->process(in, r.mod, out, 16, false); if (k > 310) for (float v : y[0]) echo = std::max(echo, std::abs(v)); } CHECKI(echo > 0.8f, "wheel opens the mix: " + str(echo)); r.mod[1] = 0; }
    // pitch shifters: the strongest partial of a 1 kHz tone. Modulatable: the set number of semitones; Stereo: left up, right down.
    { auto peak = [&](FxConfig c, int ch) { c.series = true; c.mix3 = c.mix4 = 0; c.fx[0].p[0] = 10; uint8_t b[kFxBlockSize]{}; encodeFx(c, b); r.e->load(b); r.e->settle(); std::vector<float> v; float x[16], y[4][16]; const float* in[4] = { x, x, x, x }; float* out[4] = { y[0], y[1], y[2], y[3] };
          for (int k = 0; k < 3000; ++k) { for (int i = 0; i < 16; ++i) x[i] = 0.2f * float(std::sin(6.283185307 * 1000 * (k * 16 + i) / kEngineRate)); r.e->process(in, r.mod, out, 16, false); if (k >= 1000) v.insert(v.end(), y[ch], y[ch] + 16); }
          double best = 0, at = 0; for (double f = 450; f < 2100; f += 1) { std::complex<double> w = std::polar(1.0, -6.283185307 * f / kEngineRate), p = 1, s = 0; for (size_t i = 0; i < v.size(); ++i) { s += double(v[i]) * (0.5 - 0.5 * std::cos(6.283185307 * double(i) / double(v.size()))) * p; p *= w; } if (std::abs(s) > best) { best = std::abs(s); at = f; } } return 1200 * std::log2(at / 1000); };
      for (int semi : { 12, 7, -5, -12 }) { FxConfig c; setFxType(c.fx[0], 48); c.fx[0].p[3] = semi; c.fx[0].p[4] = 100; c.fx[0].p[5] = 0; c.fx[0].p[9] = 0; const double q = peak(c, 0); CHECKI(std::abs(q - 100 * semi) < 50, std::to_string(semi) + " semitones: " + str(q) + " cents"); }
      FxConfig c; setFxType(c.fx[0], 47); c.fx[0].p[3] = 30; const double l = peak(c, 0), q = peak(c, 1); CHECKI(l > 15 && l < 40 && q < -15 && q > -40, str(l) + " " + str(q)); }
    { std::vector<float> z(16), y[4]; for (auto& v : y) v.resize(16); const float* in[4] = { z.data(), z.data(), z.data(), z.data() }; float* out[4] = { y[0].data(), y[1].data(), y[2].data(), y[3].data() };       // nothing in, nothing out: no click when a program starts, whatever it is
      for (int j = 0; j < 400; ++j) { FxConfig c; const uint8_t* b = lib->bank[3 + j / 50].perf[j % 50] + kFxOffset; decodeFx(b, c); if (j % 9 && c.fx[0].type != 29 && c.fx[0].type != 30 && c.fx[1].type != 29 && c.fx[1].type != 30) continue; r.e->load(b); r.e->settle(); float m0 = 0; for (int k = 0; k < 600; ++k) { r.e->process(in, r.mod, out, 16, false); for (auto& v : y) for (float x : v) m0 = std::max(m0, std::abs(x)); } CHECKI(m0 < 1e-3f, std::to_string(j) + " " + str(m0)); } }
    { std::string why; const auto e = ChipEffects::create(m, why); float x[16]; std::fill(std::begin(x), std::end(x), 0.1f); float y[4][16]; const float* in[4] = { x, x, x, x }; float* out[4] = { y[0], y[1], y[2], y[3] }; long n = 0; for (int j = 0; j < 400; j += 23) { const uint8_t* b = lib->bank[3 + j / 50].perf[j % 50] + kFxOffset; allocs = 0; watch = true; e->load(b); for (int k = 0; k < 600; ++k) { r.mod[1] = float(k % 100) / 100; e->process(in, r.mod, out, 16, false); } watch = false; n += allocs; } CHECKI(n == 0, std::to_string(n)); r.mod[1] = 0; }   // on the audio thread: no memory requests
    { std::string why; const auto e = ChipEffects::create(m, why); Rig x; x.s.engine.setChipEffects(e.get()); FxConfig c = ChipRig::fx(15, { { 0, 100 }, { 3, 200 }, { 7, 0 } }); encodeFx(c, x.perf + kFxOffset); x.go(); x.s.reset(); const auto o = x.run(0.5, { { 0, 0x90, 60, 100 } }); auto rms = [&](double a, double b) { double s = 0; for (size_t i = size_t(a * 48000); i < size_t(b * 48000); ++i) s += o[0][i] * o[0][i]; return std::sqrt(s); }; CHECKI(rms(0.02, 0.19) < 1e-3 && rms(0.25, 0.45) > 0.1, str(rms(0.02, 0.19)) + " " + str(rms(0.25, 0.45))); x.s.engine.setChipEffects(nullptr); }
}
// The comparison tool must find differences of known size, and only those.
static void abTool() {
    Control c; c.setWaveSet(fixture::waves()); auto s = diagnosticSuite(c.library()); CHECK(s.tests.size() <= size_t(kPerfs)); { SysexReport r; auto l = std::make_unique<Library>(); const auto d = dumpBank(c.library(), 0); r = importSysex(*l, d); CHECK(r.badChecksum == 0 && r.malformed == 0); for (int i = 0; i < int(s.tests.size()); ++i) CHECK(std::memcmp(l->bank[0].perf[i], c.library().bank[0].perf[i], kPerfSize) == 0); }
    { const auto m = s.midiFile(); CHECK(m.size() > 500 && std::memcmp(m.data(), "MThd", 4) == 0 && size_t(m[18] << 24 | m[19] << 16 | m[20] << 8 | m[21]) == m.size() - 22); }
    // our own test signals: each change must be reported with its size
    AbSuite t; AbTest x; x.id = "tone"; x.group = "test"; x.start = 1; x.length = 4; using P = AbProbe;
    x.probes = { { P::Level, "level", 0.6, 1.4, 0.5 }, { P::Pitch, "pitch", 0.6, 1.4, 1, { 500 } }, { P::Tones, "harmonics", 0.6, 1.4, 1, { 500, 1000, 1500 } }, { P::Rise, "rise", 0.4, 1.4, 2 }, { P::Balance, "balance", 0.6, 1.4, 0.3 }, { P::Echo, "echo", 1.95, 2.6, 1, { 100 } }, { P::EchoRatio, "echo level", 1.95, 2.6, 0.5, { 100 } }, { P::VibratoRate, "vibrato", 2.8, 3.9, 1, { 500 } }, { P::VibratoDepth, "vibrato depth", 2.8, 3.9, 2, { 500 } } };
    for (int i = 0; i < 6; ++i) { AbTest y; y.id = "level"; y.group = "levels"; y.start = 1; y.length = 4; y.probes = { { P::Level, "level", 0.6, 1.4, 0.5 } }; t.tests.push_back(y); } t.tests.push_back(x); t.length = 6;
    struct Shape { double gain = 1, cents = 0, second = 0.2, rise = 0.02, left = 1, echo = 0.2, echoGain = 0.5, vibrato = 5, depth = 30, late = 0; };
    auto make = [](Shape q, double rate) { AbAudio a; a.rate = rate; double ph = 0; for (int i = 0; i < int(6.5 * rate); ++i) { const double u = i / rate - q.late - 1; double y = 0; if (u > 0.5 && u < 1.5) { const double w = 6.283185307179586 * 500 * std::exp2(q.cents / 1200) * u; y = std::min(1.0, (u - 0.5) / q.rise) * 0.3 * (std::sin(w) + q.second * std::sin(2 * w) + 0.1 * std::sin(3 * w)); } for (int k = 0; k < 2; ++k) { const double v = u - 2 - k * q.echo; if (v > 0 && v < 0.05) y += (k ? q.echoGain : 1) * 0.5 * std::exp(-v * 200) * std::sin(6000 * v); } if (u > 2.7) { ph += 6.283185307179586 * 500 * std::exp2(q.depth / 1200 * std::sin(6.283185307179586 * q.vibrato * u)) / rate; y += 0.3 * std::sin(ph); } a.l.push_back(float(y * q.gain * q.left)); a.r.push_back(float(y * q.gain)); } return a; };
    for (double rate : { 44100.0, 48000.0, 96000.0 }) {
        const auto ours = make({}, rate); auto run = [&](Shape q) { return compare(t, make(q, rate), ours); }; auto diff = [&](const AbReport& r, const char* n) { for (auto& y : r.results) if (y.test->id == "tone" && n == std::string(y.probe->name)) return y; return AbResult{}; };
        { Shape q; q.late = 0.1234; q.gain = 0.5; const auto r = run(q); CHECKI(r.count(0) == int(r.results.size()), r.markdown("x")); CHECKI(std::abs(r.offset - 0.1234) < 2e-4, str(r.offset)); CHECKI(std::abs(r.gainDb + 6.02) < 0.02, str(r.gainDb)); }
        { Shape q; q.cents = 7; const auto r = run(q); CHECKI(std::abs(diff(r, "pitch").difference + 7) < 0.05 && diff(r, "pitch").verdict == AbResult::Differs && diff(r, "harmonics").verdict == AbResult::Match, str(diff(r, "pitch").difference)); }
        { Shape q; q.second = 0.4; CHECKI(std::abs(diff(run(q), "harmonics").difference + 5.8) < 0.5, str(diff(run(q), "harmonics").difference)); }
        { Shape q; q.rise = 0.05; CHECKI(std::abs(diff(run(q), "rise").difference + 24) < 2, str(diff(run(q), "rise").difference)); } { Shape q; q.left = 0.8; CHECKI(std::abs(diff(run(q), "balance").difference - 1.94) < 0.02, str(diff(run(q), "balance").difference)); }
        { Shape q; q.echo = 0.22; q.echoGain = 0.25; const auto r = run(q); CHECKI(std::abs(diff(r, "echo").difference + 20) <= 1 && std::abs(diff(r, "echo level").difference - 6) < 0.3, str(diff(r, "echo level").difference)); }
        { Shape q; q.vibrato = 5.5; q.depth = 50; const auto r = run(q); CHECKI(std::abs(diff(r, "vibrato").difference + 9.1) < 0.6 && std::abs(diff(r, "vibrato depth").difference + 20) < 2, str(diff(r, "vibrato").difference) + " " + str(diff(r, "vibrato depth").difference)); }
        { AbAudio none = ours; std::fill(none.l.begin(), none.l.end(), 0.f); std::fill(none.r.begin(), none.r.end(), 0.f); const auto r = compare(t, none, ours); CHECK(r.count(AbResult::NoReference) == int(r.results.size())); }
    }
    { const auto f = (std::filesystem::temp_directory_path() / ("ws_ab_test_" + std::to_string(std::random_device{}()) + ".wav")).string(); const auto a = make({}, 48000); AbAudio b; std::string e; CHECK(writeWav(f, a) && readWav(f, b, e) && b.rate == 48000 && b.l == a.l && b.r == a.r); std::filesystem::remove(f); CHECK(!readWav(f, b, e) && !e.empty()); }
    { const auto a = renderSuite(c, s, 32000), b = renderSuite(c, s, 32000); CHECK(a.l == b.l && a.r == b.r); const auto r = compare(s, a, b); CHECK(r.count(1) + r.count(2) == 0);
      double first = 0; for (auto& y : r.results) if (y.test->group == "LFO" && std::string(y.probe->name) == "Rate" && y.test->id != "TREMOLO") { if (!first) first = y.ours[0]; CHECKI(first > 3 && first < 4 && std::abs(y.ours[0] / first - 1) < 0.02, y.test->id + " " + str(y.ours[0])); } }   // wide vibrato: one rate for all four shapes          // two renderings of the suite are identical
}
// The stand-ins for missing waves: complete, in tune, without clicks in their loops, never in the way of a loaded wave, and always marked
static void substitutes() {
    const auto set = substituteWaves(); CHECK(set == substituteWaves()); CHECK(set->waves.size() == size_t(kInput2Wave + 1));
    for (int w = kFirstWave; w < kInput1Wave; ++w) {
        const auto& z = set->waves[size_t(w)].zones; CHECKI(!z.empty() && z.back().hiKey == 127, waveName(w)); if (z.empty()) continue;
        for (const auto& x : z) { const auto& q = set->samples[size_t(x.sample)]; double e = 0; float m = 0; bool finite = true; for (float v : q.d) { e += double(v) * v; m = std::max(m, std::abs(v)); finite &= std::isfinite(v); } CHECKI(finite && m <= 1 && std::sqrt(e / double(q.d.size())) > 0.02, waveName(w));
            if (q.loop) { double step = 0, jump = std::abs(double(q.d[size_t(q.loopEnd)]) - q.d[size_t(q.loopStart)]); for (size_t i = size_t(q.loopStart); i + 1 < size_t(q.loopEnd); ++i) step = std::max(step, std::abs(double(q.d[i + 1]) - q.d[i])); CHECKI(jump <= step * 0.6 + 1e-4, waveName(w)); } }
    }
    Control c; c.installDemos(); auto& lib = c.library(); CHECK(lib.bank[0].demo && !lib.bank[0].present); CHECK(c.list(ItemKind::Performance, 0).size() == size_t(kDemos));
    for (const auto& i : c.list(ItemKind::Performance, 0)) CHECKI(i.name.rfind("Demo ", 0) == 0, i.name);
    Synth s; s.prepare(48000, false); std::vector<float> o[4]; float* op[4]; for (int i = 0; i < 4; ++i) { o[i].resize(480); op[i] = o[i].data(); } auto pump = [&](int blocks, std::vector<MidiEvent> ev = {}) { double e = 0; for (int i = 0; i < blocks; ++i) { c.poll(); c.link.apply(s); s.process(op, nullptr, 480, ev.data(), int(ev.size())); ev.clear(); for (int ch = 0; ch < 2; ++ch) for (float x : o[ch]) e += double(x) * x; } return 10 * std::log10(e / (960.0 * blocks) + 1e-20); };
    for (bool on : { true, false }) { c.setSubstitutes(on); for (int n = 0; n < kDemos; ++n) { c.selectPerformance(0, n); pump(2); s.reset(); const double l = pump(100, { { 0, 0x90, 48, 100 }, { 0, 0x90, 60, 100 } }); CHECKI(on ? l > -50 : l < -110, getName(lib.bank[0].perf[n]) + " " + str(l)); CHECK(c.missingWaves() > 0); } }
    // a program change from the host brings the patch pages along, and a reloaded project comes back byte for byte
    { Control d; d.installDemos(); Synth t; t.prepare(48000, false); d.link.apply(t); t.engine.selectFromHost(0, 7); d.link.publish(t); d.poll(); CHECK(d.number() == 7 && std::memcmp(d.patch(), d.library().bank[0].patch[partBlock(d.performance(), 0)[1]], kPatchSize) == 0); const auto a = d.save(); Control e; CHECK(e.load(a)); e.installDemos(); CHECK(e.save() == a); }
    // what the display says
    FrontPanel f(c); auto text = [&] { f.refresh(); std::string t; for (int r = 0; r < 8; ++r) t += f.row(r); return t; }; c.selectPerformance(0, 3); c.setSubstitutes(true); CHECK(text().find("SUBSTITUTE PCM") != std::string::npos); c.setSubstitutes(false); CHECK(text().find("PCM NOT LOADED") != std::string::npos);
    for (int i = 0; i < kDemos; ++i) f.stepPerformance(1); CHECK(c.bank() == 0 && c.number() == 3);       // the arrows stay within the sixteen
    // a wave that is loaded always wins, and nothing is then reported as missing
    c.setSubstitutes(true); auto own = std::make_shared<WaveSet>(*fixture::waves()); own->loaded = 4; c.setWaveSet(own); WaveSet both; both.own = own; both.standIn = set; float g = 1; const Sample* q = nullptr; for (int w = kFirstWave; w < kInput1Wave; ++w) { const auto* z = both.find(w, 60, g, q); CHECK(z && q); if (own->has(w)) CHECK(q >= own->samples.data() && q < own->samples.data() + own->samples.size()); else CHECK(q >= set->samples.data() && q < set->samples.data() + set->samples.size()); }
    // imported data replaces the demonstrations, and a saved project never holds them
    { Control d; d.installDemos(); const auto state = d.save(); Control e; CHECK(e.load(state)); CHECK(!e.library().bank[0].present && !e.library().bank[0].demo); std::mt19937 r(3); auto l = std::make_unique<Library>(); fixture::randomBank(r, *l, 0); const auto x = dumpBank(*l, 0); d.importSysex(x, 0); CHECK(d.library().bank[0].present && std::memcmp(d.library().bank[0].perf, l->bank[0].perf, sizeof l->bank[0].perf) == 0); d.installDemos(); CHECK(std::memcmp(d.library().bank[0].perf, l->bank[0].perf, sizeof l->bank[0].perf) == 0); }
}
int main(int argc, char** argv) {
    const std::pair<const char*, void (*)()> t[] = { { "hashes", hashes }, { "ab-tool", abTool }, { "effects-chip", effectsChip }, { "original-effects", originalEffects }, { "fields", fields }, { "effects-codec", effectsCodec }, { "sequences", sequences }, { "sysex", sysex }, { "roms", roms }, { "firmware-tools", firmwareTools }, { "parameter-changes", parameterChanges }, { "sr-directory", srDirectory }, { "sr-firmware", srFirmware }, { "preset-bank", presetBank }, { "firmware-laws", firmwareLaws }, { "wave-scan", waveScan }, { "wave-scan-rejects", waveScanRejects }, { "pitch-and-gain", pitchAndGain }, { "block-independence", blockIndependence }, { "envelopes", envelopes }, { "filter", filterResponse }, { "vector", vectors }, { "wave-sequencing", waveSequencing }, { "factory-rules", factoryRules }, { "factory-library", factoryLibrary }, { "converter", converter }, { "voices", voices }, { "processor", processor }, { "substitutes", substitutes }, { "expansion-roms", expansionRoms }, { "ram3-files", ram3Files }, { "analog-inputs", analogInputs }, { "all-effects", allEffects }, { "robustness", robustness }, { "silent-without-pcm", silentWithoutPcm }, { "control-layer", controlLayer }, { "front-panel", frontPanel }, { "speed", speed } };
    bool ran = false; for (auto& [n, f] : t) if (argc < 2 || std::string(argv[1]) == n) { const int before = fails; std::printf("%s\n", n); std::fflush(stdout); f(); if (fails != before) std::printf("  -> %d failed\n", fails - before); ran = true; }
    std::printf("%d checks, %d failed\n", checks, fails); return fails || !ran ? 1 : skipped && argc > 1 ? 77 : 0;
}
