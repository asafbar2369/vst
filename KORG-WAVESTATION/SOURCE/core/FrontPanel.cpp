#include "FrontPanel.h"
#include "Substitutes.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
namespace ws {
const uint8_t kFont5x7[95][5] = {
    {0,0,0,0,0},{0,0,0x5F,0,0},{0,7,0,7,0},{0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,8,0x64,0x62},{0x36,0x49,0x56,0x20,0x50},{0,5,3,0,0},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},{0x2A,0x1C,0x7F,0x1C,0x2A},{8,8,0x3E,8,8},{0,0x50,0x30,0,0},{8,8,8,8,8},{0,0x60,0x60,0,0},{0x20,0x10,8,4,2},
    {0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1E},{0,0x36,0x36,0,0},{0,0x56,0x36,0,0},{8,0x14,0x22,0x41,0},{0x14,0x14,0x14,0x14,0x14},{0,0x41,0x22,0x14,8},{2,1,0x51,9,6},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,8,8,8,0x7F},{0,0x41,0x7F,0x41,0},{0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,2,0xC,2,0x7F},{0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{1,1,0x7F,1,1},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,8,0x14,0x63},{7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43},{0,0x7F,0x41,0x41,0},{2,4,8,0x10,0x20},{0,0x41,0x41,0x7F,0},{4,2,1,2,4},{0x40,0x40,0x40,0x40,0x40},
    {0,1,2,4,0},{0x20,0x54,0x54,0x54,0x78},{0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},{0x38,0x44,0x44,0x48,0x7F},{0x38,0x54,0x54,0x54,0x18},{8,0x7E,9,1,2},{0xC,0x52,0x52,0x52,0x3E},{0x7F,8,4,4,0x78},{0,0x44,0x7D,0x40,0},{0x20,0x40,0x44,0x3D,0},{0x7F,0x10,0x28,0x44,0},{0,0x41,0x7F,0x40,0},{0x7C,4,0x18,4,0x78},{0x7C,8,4,4,0x78},{0x38,0x44,0x44,0x44,0x38},
    {0x7C,0x14,0x14,0x14,8},{8,0x14,0x14,0x18,0x7C},{0x7C,8,4,4,8},{0x48,0x54,0x54,0x54,0x20},{4,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},{0x44,0x28,0x10,0x28,0x44},{0xC,0x50,0x50,0x50,0x3C},{0x44,0x64,0x54,0x4C,0x44},{0,8,0x36,0x41,0},{0,0,0x7F,0,0},{0,0x41,0x36,8,0},{0x10,8,8,0x10,8} };

static std::string num(int v, int w = 2) { char b[16]; std::snprintf(b, sizeof b, "%0*d", w, v); return b; }
static std::string sgn(int v) { char b[16]; std::snprintf(b, sizeof b, "%+d", v); return b; }
static std::string fit(std::string s, int w) { if (int(s.size()) > w) s.resize(size_t(w)); while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
struct Module { const char* name; std::vector<int> f; };
static const std::vector<Module>& modules() {
    static const std::vector<Module> m = {
        { "PITCH", { wf::Coarse, wf::Fine, wf::Slope, wf::PwRange, wf::S1Pitch, wf::S1PitchAmt, wf::S2Pitch, wf::S2PitchAmt } }, { "PITCH RAMP", { wf::PegAmt, wf::PegRate, wf::VelPegA } },
        { "FILTER/EXCITER", { wf::Cutoff, wf::Exciter, wf::KeyFilter, wf::S1Filter, wf::S1FilterAmt, wf::S2Filter, wf::S2FilterAmt } }, { "AMPLIFIER", { wf::Level, wf::S1Amp, wf::S1AmpAmt, wf::S2Amp, wf::S2AmpAmt } },
        { "AMP ENVELOPE", { wf::AegRate1, wf::AegRate2, wf::AegRate3, wf::AegRate4, wf::VelAegR, wf::AegLevel0, wf::AegLevel1, wf::AegLevel2, wf::AegLevel3, wf::KeyAegR, wf::VelAegA } },
        { "ENVELOPE 1", { wf::EgRate1, wf::EgRate2, wf::EgRate3, wf::EgRate4, wf::VelEgR, wf::KeyEgR, wf::EgLevel0, wf::EgLevel1, wf::EgLevel2, wf::EgLevel3, wf::EgLevel4, wf::VelEgA } },
        { "LFO 1", { wf::Lfo1Rate, wf::Lfo1Shape, wf::Lfo1Amt, wf::Lfo1Delay, wf::Lfo1Fade, wf::Lfo1RateSrc, wf::Lfo1RateAmt, wf::Lfo1DepthSrc, wf::Lfo1DepthAmt } }, { "LFO 2", { wf::Lfo2Rate, wf::Lfo2Shape, wf::Lfo2Amt, wf::Lfo2Delay, wf::Lfo2Fade, wf::Lfo2RateSrc, wf::Lfo2RateAmt, wf::Lfo2DepthSrc, wf::Lfo2DepthAmt } },
        { "PAN", { wf::VelPan, wf::KeyPan } } };
    return m;
}
const char* FrontPanel::pageName(Page p) { static const char* n[] = { "PERFORMANCE SELECT", "EDIT PERFORMANCE", "PART DETAIL", "KEY/VELOCITY ZONES", "NAME", "EFFECTS", "EDIT EFFECT", "WRITE PERFORMANCE", "EDIT PATCH", "PATCH MODULES", "WAVES", "WAVE SEQUENCE", "WAVE SEQUENCE UTILITIES", "MIX ENVELOPE", "MIX MODULATION", "WRITE PATCH", "GLOBAL", "SCALE", "FOOT PEDALS", "ANALOG INPUTS", "MIDI", "MULTIMODE SETUP", "SYSEX", "VIEW", "COPY PART" }; return n[int(p)]; }

FrontPanel::FrontPanel(Control& x) : c(x) { refresh(); }
std::string FrontPanel::row(int r) const { return text[size_t(r)]; }

// ---------------------------------------------------------------------------------------------- drawing
void FrontPanel::put(int col, int r, const std::string& s, bool inv, bool big) {
    const int cw = big ? 2 : 1; if (inv) { for (int y = -1; y < 8 * cw; ++y) dot(col * 6 - 1, r * 8 + y); for (int x = 0; x < int(s.size()) * 6 * cw; ++x) dot(col * 6 + x, r * 8 - 1); }   // margin of a highlighted value
    if (r < 0 || r + cw > kRows || col < 0 || col + int(s.size()) * cw > kCols) { ++errors; return; }
    for (int i = 0; i < int(s.size()); ++i) {
        const char ch = s[size_t(i)] >= 32 && s[size_t(i)] < 127 ? s[size_t(i)] : '?'; const int x = col + i * cw;
        for (int a = 0; a < cw; ++a) for (int b = 0; b < cw; ++b) { auto& u = used[size_t(r + b)][size_t(x + a)]; if (u && ch != ' ') ++errors; if (ch != ' ') u = true; }
        text[size_t(r)][size_t(x)] = ch;
        for (int gx = 0; gx < 6; ++gx) for (int gy = 0; gy < 8; ++gy) { const bool on = (gx < 5 && ((kFont5x7[ch - 32][gx] >> gy) & 1)) != inv; if (on) for (int a = 0; a < cw; ++a) for (int b = 0; b < cw; ++b) dot(x * 6 + gx * cw + a, r * 8 + gy * cw + b); }
    }
}
void FrontPanel::line(int x0, int y0, int x1, int y1) { const int n = std::max({ std::abs(x1 - x0), std::abs(y1 - y0), 1 }); for (int i = 0; i <= n; ++i) dot(x0 + int(std::lround(double(x1 - x0) * i / n)), y0 + int(std::lround(double(y1 - y0) * i / n))); }
FrontPanel::Fld& FrontPanel::field(int col, int r, int w, int v, int lo, int hi, std::string t, std::function<void(int)> set, bool big) { fields.push_back({ col, r, w, v, lo, hi, std::move(set), std::move(t), {}, big }); return fields.back(); }
void FrontPanel::key_(int i, std::string l, std::function<void()> f, bool lit) { soft[size_t(i)] = { std::move(l), std::move(f), lit }; }
void FrontPanel::title(const std::string& s) { put(0, 0, s); }
void FrontPanel::message(std::string s) { msg = std::move(s); msgLeft = 1800; }

void FrontPanel::bankField(int col, int r, int w, int v, std::function<void(int)> set, bool big) { auto& f = field(col, r, w, v, 0, kNumBanks - 1, kBankNames[v], std::move(set), big); const uint32_t m = modelInfo(c.globals.model).bankMask; f.ok = [m](int b) { return ((m >> b) & 1) != 0; }; }
void FrontPanel::perfField(int i, int p, int col, int r, int lw) { const auto& f = kPartFields[size_t(i)]; const int v = getRaw(partBlock(c.performance(), p), f); put(col, r, f.label); field(col + lw, r, 8, v, f.lo, f.hi, formatValue(f.disp, v), [this, p, i](int x) { c.setPartField(p, i, x); }); }
void FrontPanel::patchField(int i, int col, int r, int lw, int vw) { const auto& f = kPatchFields[size_t(i)]; const int v = getRaw(c.patch(), f); if (lw) put(col, r, f.label); field(col + lw, r, vw, v, f.lo, f.hi, formatValue(f.disp, v), [this, i](int x) { c.setPatchField(i, x); }); }
void FrontPanel::waveField(int i, int col, int r, int lw, int vw) { const auto& f = kWaveFields[size_t(i)]; const int v = getRaw(waveBlock(c.patch(), wv), f), w = wv; if (lw) put(col, r, f.label); field(col + lw, r, vw, v, f.lo, f.hi, fit(formatValue(f.disp, v), vw), [this, i, w](int x) { c.setWaveField(w, i, x); }); }
int FrontPanel::waveHi() const { const auto& m = modelInfo(c.globals.model); return m.analogIn ? kInput2Wave : m.expandedWaves ? kInput1Wave - 1 : kLastOriginalWave; }
int FrontPanel::waveMask() const { const int n = patchWaves(c.patch()); return n == 4 ? 15 : n == 2 ? 5 : 1; }
void FrontPanel::waveNumberField(int w, int col, int r) { const int v = patchWaveNumber(c.patch(), w); field(col, r, 3, v, 0, std::max(v, waveHi()), num(v, 3), [this, w](int x) { c.setWaveNumber(w, x); }); }
void FrontPanel::globalsEdited() { c.globalsChanged(); if (onGlobals) onGlobals(); }

void FrontPanel::refresh() { std::lock_guard g(c.lock); const auto before = px; build(); if (px != before) ++rev; }
void FrontPanel::build() {
    px.fill(0); fields.clear(); for (auto& s : soft) s = {}; for (auto& t : text) t.assign(size_t(kCols), ' '); for (auto& u : used) u.fill(false);
    const auto* perf = c.performance(); const auto* patch = c.patch(); auto& lib = c.library(); const std::string perfName = getName(perf);
    if (!((waveMask() >> wv) & 1)) wv = 0;
    auto partKeys = [this] { key_(0, "PART-", [this] { prt = (prt + 7) % 8; }); key_(1, "PART+", [this] { prt = (prt + 1) % 8; }); key_(2, "SOLO", [this] { partSolo = !partSolo; }, partSolo); };
    auto partTitle = [&] { const auto* b = partBlock(perf, prt); title(std::string(pageName(pg)) + "  PART " + std::to_string(prt + 1)); return b; };
    auto waveKeys = [this] { for (int i = 0; i < 4; ++i) if ((waveMask() >> i) & 1) key_(i, std::string("WAVE ") + char('A' + i), [this, i] { wv = i; }, wv == i); };
    switch (pg) {
        case Page::Select: {
            const int b = c.bank(), n = c.number();
            put(0, 0, fit(perfName.empty() ? "(no name)" : perfName, 16), false, true); put(33, 0, c.performanceEdited() || c.patchEdited() ? "EDITED" : ""); put(0, 2, "Performance"); { const int lack = c.missingWaves(); put(26, 2, !lack ? "" : c.substitutes() ? "SUBSTITUTE PCM" : !c.waveSet()->loaded ? "PCM NOT LOADED" : "MISSING: " + std::to_string(lack)); }
            put(0, 4, "Bank:", false, true); put(24, 4, "Prf:", false, true);
            bankField(10, 4, 5, b, [this](int x) { selectPerformance(x, c.number()); }, true); field(32, 4, 2, n, 0, kPerfs - 1, num(n), [this](int x) { selectPerformance(c.bank(), x); }, true);
            key_(0, "BANK", [this] { const uint32_t m = modelInfo(c.globals.model).bankMask; int x = c.bank(); do x = (x + 1) % kNumBanks; while (!((m >> x) & 1)); selectPerformance(x, c.number()); });
            key_(1, "EDIT", [this] { push(Page::EditPerf); }); key_(2, "MIDI", [this] { push(Page::Midi); }); key_(3, "GLOBAL", [this] { push(Page::Global); }); key_(4, "VIEW", [this] { viewBank = c.bank(); viewTop = c.number() / 10 * 10; push(Page::View); });
            key_(5, "TEST", [this] { testOn = !testOn; if (onTestNote) onTestNote(testOn); }, testOn); break;
        }
        case Page::EditPerf: {
            put(0, 0, "EDIT PERFORMANCE"); put(18, 0, perfName); put(0, 1, "Part"); put(0, 2, "Bank"); put(0, 3, "Patch"); put(0, 4, "Level"); put(0, 5, "Bus");
            static const char* sb[kNumBanks] = { "RM1", "RM2", "RM3", "R4", "R5", "R6", "R7", "R8", "R9", "R10", "R11", "CRD" };
            for (int p = 0; p < 8; ++p) { const auto* q = partBlock(perf, p); const int x = 7 + 4 * p; const bool on = partUsed(q); put(x, 1, std::to_string(p + 1), p == prt);
                if (on) { bankField(x, 2, 3, partBank(q), [this, p](int b) { c.setPart(p, b, partBlock(c.performance(), p)[1]); }); fields.back().text = sb[partBank(q)]; }
                field(x, 3, 3, on ? q[1] : -1, -1, kPatches - 1, on ? num(q[1]) : "--", [this, p](int v) { const auto* z = partBlock(c.performance(), p); c.setPart(p, partUsed(z) ? partBank(z) : c.bank(), v); });
                if (on) { const int l = q[2], o = getRaw(q, kPartFields[ppf::Output]); field(x, 4, 3, l, 0, 99, num(l), [this, p](int v) { c.setPartField(p, ppf::Level, v); }); static const char* on2[] = { "B", "C", "C+D", "D", "ALL", "PAT" }; const std::string t = o <= 0 ? "A" : o < 100 ? num(o) : on2[std::min(o - 100, 5)]; field(x, 5, 3, o, kPartFields[ppf::Output].lo, kPartFields[ppf::Output].hi, t, [this, p](int v) { c.setPartField(p, ppf::Output, v); }); } }
            if (cur < int(fields.size())) prt = std::clamp((fields[size_t(cur)].col - 7) / 4, 0, 7);
            { const auto* q = partBlock(perf, prt); put(0, 6, partUsed(q) ? "Part " + std::to_string(prt + 1) + ": " + getName(lib.bank[partBank(q)].patch[q[1]]) : "Part " + std::to_string(prt + 1) + ": not used"); }
            key_(0, "DETAIL", [this] { push(Page::PartDetail); }); key_(1, "PATCH", [this] { const auto* q = partBlock(c.performance(), prt); if (partUsed(q)) { if (!c.patchEdited()) c.openPatch(partBank(q), q[1]); push(Page::EditPatch); } else message("PART NOT USED"); });
            key_(2, "SOLO", [this] { partSolo = !partSolo; }, partSolo); key_(3, "NAME", [this] { nameIsPatch = false; namePos = 0; push(Page::Name); }); key_(4, "EFFECT", [this] { push(Page::Effects); }); key_(5, "WRITE", [this] { destBank = c.writable(c.bank()) ? c.bank() : 0; destNum = c.number(); push(Page::WritePerf); }); break;
        }
        case Page::PartDetail: {
            const auto* q = partTitle(); const int f[] = { ppf::Level, ppf::Output, ppf::Trans, ppf::Detune, ppf::Delay, ppf::Sustain, ppf::Scale, ppf::ScaleKey, ppf::MidiChan }; int k = 0; for (int i : f) { perfField(i, prt, k / 6 * 21, 1 + k % 6, k < 6 ? 12 : 11); ++k; }
            const int pm = partPlayMode(q), vm = partVoiceMode(q), kp = partKeyPriority(q), p = prt; put(21, 4, "Play Mode"); field(32, 4, 7, pm, 1, 3, formatValue(Disp::PlayMode, pm), [this, p, vm, kp](int v) { c.setPartModes(p, v, vm, kp); }); put(21, 5, "Voice"); field(28, 5, 11, vm, 0, 2, formatValue(Disp::VoiceMode, vm), [this, p, pm, kp](int v) { c.setPartModes(p, pm, v, kp); }); put(21, 6, "Key Prio"); field(32, 6, 4, kp, 0, 2, formatValue(Disp::KeyPrio, kp), [this, p, pm, vm](int v) { c.setPartModes(p, pm, vm, v); });
            partKeys(); key_(3, "INIT", [this] { uint8_t t[kPerfSize]; initPerformance(t); for (int i = 0; i < ppf::Count; ++i) c.setPartField(prt, i, getRaw(partBlock(t, 0), kPartFields[size_t(i)])); c.setPartModes(prt, 1, 0, 2); message("PART INITIALIZED"); }); key_(4, "ZONES", [this] { push(Page::Zones); }); key_(5, "COPY", [this] { copySrc = prt; push(Page::Copy); }); break;
        }
        case Page::Zones: { partTitle(); int k = 0; for (int i : { ppf::LoKey, ppf::HiKey, ppf::LoVel, ppf::HiVel }) { perfField(i, prt, 0, 2 + k, 12); ++k; }
            const auto* q = partBlock(perf, prt); put(22, 1, "Key"); line(132, 16, 238, 16); line(132, 26, 238, 26); for (int y = 18; y < 25; ++y) line(132 + q[5] * 106 / 127, y, 132 + q[6] * 106 / 127, y); put(22, 4, "Velocity"); line(132, 40, 238, 40); line(132, 50, 238, 50); for (int y = 42; y < 49; ++y) line(132 + q[7] * 106 / 127, y, 132 + q[8] * 106 / 127, y); partKeys(); break; }
        case Page::Copy: { title("COPY PART"); put(0, 2, "From Part"); field(12, 2, 1, copySrc + 1, 1, 8, std::to_string(copySrc + 1), [this](int v) { copySrc = v - 1; }); put(0, 3, "To Part"); field(12, 3, 1, prt + 1, 1, 8, std::to_string(prt + 1), [this](int v) { prt = v - 1; });
            key_(5, "COPY", [this] { const auto* s = partBlock(c.performance(), copySrc); uint8_t t[kPartStride]; std::copy_n(s, kPartStride, t); if (partUsed(t)) c.setPart(prt, partBank(t), t[1]); else c.setPart(prt, 0, -1); for (int i = 0; i < ppf::Count; ++i) c.setPartField(prt, i, getRaw(t, kPartFields[size_t(i)])); c.setPartModes(prt, partPlayMode(t), partVoiceMode(t), partKeyPriority(t)); message("PART COPIED"); }); break; }
        case Page::Name: {
            title(nameIsPatch ? "NAME PATCH" : "NAME PERFORMANCE"); std::string s = nameIsPatch ? getName(patch) : perfName; s.resize(16, ' ');
            for (int i = 0; i < 16; ++i) { const int v = s[size_t(i)]; field(4 + 2 * i, 3, 1, v, 32, 126, std::string(1, char(v)), [this, i, s](int x) mutable { s[size_t(i)] = char(x); if (nameIsPatch) c.setPatchName(s); else c.setPerformanceName(s); }, true); }
            put(0, 6, "DIAL OR TYPE. CURSOR SELECTS CHARACTER"); key_(4, "CLEAR", [this] { cur = 0; if (nameIsPatch) c.setPatchName(""); else c.setPerformanceName(""); }); break;
        }
        case Page::Effects: {
            title("EFFECTS"); const auto fx = c.effects(); auto edit = [this](auto fn) { return [this, fn](int v) { auto e = c.effects(); fn(e, v); c.setEffects(e); }; }; const int hi = modelInfo(c.globals.model).extendedFx ? 55 : 47;
            put(0, 1, "Placement"); field(12, 1, 8, fx.series, 0, 1, fx.series ? "SERIES" : "PARALLEL", edit([](FxConfig& e, int v) { e.series = v != 0; }));
            for (int s = 0; s < 2; ++s) { put(0, 2 + s, "FX" + std::to_string(s + 1)); const int t = fx.fx[s].type; field(4, 2 + s, 2, t, 0, std::max(hi, t), num(t), edit([s](FxConfig& e, int v) { setFxType(e.fx[s], v); })); put(7, 2 + s, t ? kFxTypes[size_t(t)].name : "NO EFFECT"); }
            for (int k = 0; k < 2; ++k) { const int m = k ? fx.mix4 : fx.mix3, ms = k ? fx.mod4 : fx.mod3, am = k ? fx.amt4 : fx.amt3; put(0, 4 + k, k ? "Mix 4" : "Mix 3"); const FxParam mp{ "", 0, 11, FxKind::MixSmall }; field(7, 4 + k, 5, m, 0, 11, formatFx(mp, m), edit([k](FxConfig& e, int v) { (k ? e.mix4 : e.mix3) = v; })); put(14, 4 + k, "Mod"); field(18, 4 + k, 6, ms, 0, 14, kFxModNames[ms], edit([k](FxConfig& e, int v) { (k ? e.mod4 : e.mod3) = v; })); put(26, 4 + k, "Amount"); field(33, 4 + k, 3, am, -15, 15, sgn(am), edit([k](FxConfig& e, int v) { (k ? e.amt4 : e.amt3) = v; })); }
            for (int s = 0; s < 2; ++s) key_(s, s ? "FX2" : "FX1", [this, s] { slot = s; fxTop = 0; push(Page::FxEdit); }); key_(4, "BYPASS", [this] { c.globals.fxBypass = !c.globals.fxBypass; globalsEdited(); }, c.globals.fxBypass); key_(5, "SWAP", [this] { auto e = c.effects(); std::swap(e.fx[0], e.fx[1]); c.setEffects(e); }); break;
        }
        case Page::FxEdit: {
            const auto fx = c.effects(); const auto& q = fx.fx[slot]; const auto& t = kFxTypes[size_t(q.type)]; const auto& grp = kFxGroups[size_t(t.group)]; const int s = slot;
            put(0, 0, "FX" + std::to_string(s + 1)); put(4, 0, num(q.type)); put(7, 0, q.type ? t.name : "NO EFFECT"); const int n = grp.numParams; fxTop = std::clamp(fxTop, std::max(0, std::min(cur, n - 1) - 5), std::max(0, std::min(cur, std::max(0, n - 6))));
            for (int i = 0; i < n; ++i) { const auto& p = grp.params[i]; const int v = q.p[size_t(i)], r = 1 + i - fxTop; const bool vis = r >= 1 && r <= 6; if (vis) put(0, r, p.name); field(27, vis ? r : -1, 12, v, p.lo, p.hi, formatFx(p, v), [this, s, i](int x) { auto e = c.effects(); e.fx[s].p[size_t(i)] = x; c.setEffects(e); }); }
            if (fxTop > 0) put(39, 1, "^"); if (fxTop + 6 < n) put(39, 6, "v");
            key_(0, "FX1", [this] { slot = 0; cur = fxTop = 0; }, s == 0); key_(1, "FX2", [this] { slot = 1; cur = fxTop = 0; }, s == 1); key_(2, "TYPE-", [this, s] { auto e = c.effects(); const int h = modelInfo(c.globals.model).extendedFx ? 56 : 48; setFxType(e.fx[s], (e.fx[s].type + h - 1) % h); cur = fxTop = 0; c.setEffects(e); }); key_(3, "TYPE+", [this, s] { auto e = c.effects(); const int h = modelInfo(c.globals.model).extendedFx ? 56 : 48; setFxType(e.fx[s], (e.fx[s].type + 1) % h); cur = fxTop = 0; c.setEffects(e); }); key_(4, "INIT", [this, s] { auto e = c.effects(); setFxType(e.fx[s], e.fx[s].type); c.setEffects(e); }); break;
        }
        case Page::WritePerf: case Page::WritePatch: {
            const bool pt = pg == Page::WritePatch; title(pageName(pg)); destNum = std::min(destNum, (pt ? kPatches : kPerfs) - 1); put(0, 2, "Source"); put(9, 2, pt ? getName(patch) : perfName); put(0, 3, "To"); bankField(9, 3, 5, destBank, [this](int b) { destBank = b; }); field(16, 3, 2, destNum, 0, (pt ? kPatches : kPerfs) - 1, num(destNum), [this](int v) { destNum = v; }); put(20, 3, getName(pt ? lib.bank[destBank].patch[destNum] : lib.bank[destBank].perf[destNum]));
            put(0, 5, c.writable(destBank) ? "PRESS WRITE TO STORE" : "THIS BANK IS READ ONLY OR PROTECTED"); key_(5, "WRITE", [this, pt] { const bool ok = pt ? c.writePatch(destBank, destNum) : c.writePerformance(destBank, destNum); if (ok && !pt && onSelect) onSelect(destBank, destNum); message(ok ? "WRITTEN" : "WRITE PROTECTED"); if (ok) key(Key::Exit); }); break;
        }
        case Page::EditPatch: {
            put(0, 0, "EDIT PATCH"); put(12, 0, getName(patch)); put(33, 0, c.patchEdited() ? "EDITED" : ""); put(0, 1, "Patch"); bankField(6, 1, 5, c.patchBank(), [this](int b) { c.openPatch(b, c.patchNumber()); }); field(12, 1, 2, c.patchNumber(), 0, kPatches - 1, num(c.patchNumber()), [this](int v) { c.openPatch(c.patchBank(), v); }); patchField(pf::NumWaves, 16, 1, 10, 5); patchField(pf::HardSync, 0, 6, 10, 3);
            for (int w = 0; w < 4; ++w) if ((waveMask() >> w) & 1) { const int r = 2 + w, n = patchWaveNumber(patch, w); put(0, r, std::string(1, char('A' + w)), w == wv); if (n < kFirstWave) bankField(2, r, 5, patchWaveBank(patch, w), [this, w](int b) { c.setWaveBank(w, b); }); else put(2, r, c.substitutes() && n < kInput1Wave && !c.waveSet()->has(n) ? "SUB" : "PCM"); waveNumberField(w, 8, r); put(12, r, n < kFirstWave ? getName(lib.bank[patchWaveBank(patch, w)].ws + 8528 + 8 * n, 8) : c.nameOfWave(n)); }
            key_(0, "WAVES", [this] { push(Page::Waves); }); key_(1, "MODULE", [this] { push(Page::Modules); }); key_(2, "MIXENV", [this] { push(Page::MixEnv); }); key_(3, "NAME", [this] { nameIsPatch = true; namePos = 0; push(Page::Name); }); key_(4, "INIT", [this] { uint8_t t[kPatchSize]; initPatch(t); for (int i = 0; i < pf::Count; ++i) c.setPatchField(i, getRaw(t, kPatchFields[size_t(i)])); for (int w = 0; w < 4; ++w) { for (int i = 0; i < wf::Count; ++i) c.setWaveField(w, i, getRaw(waveBlock(t, w), kWaveFields[size_t(i)])); c.setWaveNumber(w, patchWaveNumber(t, w)); } message("PATCH INITIALIZED"); });
            key_(5, "WRITE", [this] { destBank = c.writable(c.patchBank()) ? c.patchBank() : 0; destNum = c.patchNumber(); push(Page::WritePatch); }); break;
        }
        case Page::Modules: {
            const auto& m = modules()[size_t(module)]; put(0, 0, m.name); put(17, 0, std::string("WAVE ") + char('A' + wv)); put(25, 0, fit(getName(patch), 15)); int k = 0;
            for (int i : m.f) { const std::string l = kWaveFields[size_t(i)].label; put(k / 6 * 21, 1 + k % 6, fit(l == "Velocity Env Amt" ? "Vel Env Amt" : l == "Initial Amount" ? "Initial Amt" : l == "Attack Vel Mod" ? "Attack Vel" : l == "Env Kbd Mod" ? "Env Kbd" : l, 13)); const int w = wv; const auto& f = kWaveFields[size_t(i)]; const int v = getRaw(waveBlock(patch, w), f); std::string t = formatValue(f.disp, v); if (f.disp == Disp::ModSrc) { static const char* ms[] = { "KBD", "CTR KBD", "VEL", "EXP VEL", "LFO1", "LFO2", "ENV1", "AFTER", "AT+MW", "WHEEL", "MIDI1", "MIDI2", "PEDAL" }; if (v >= 0 && v < 13) t = ms[v]; } if (f.disp == Disp::PwRange && v > 0) t = std::to_string(v) + " SEMI"; field(k / 6 * 21 + 12 + (k >= 6 ? 0 : 0), 1 + k % 6, 7, v, f.lo, f.hi, fit(t, 7), [this, w, i](int x) { c.setWaveField(w, i, x); }); ++k; }
            waveKeys(); key_(4, "MOD-", [this] { module = (module + int(modules().size()) - 1) % int(modules().size()); cur = 0; }); key_(5, "MOD+", [this] { module = (module + 1) % int(modules().size()); cur = 0; }); break;
        }
        case Page::Waves: {
            put(0, 0, "WAVES"); put(7, 0, getName(patch)); put(0, 1, "  Bank  No. Name       Sem Fin Lev Slope");
            for (int w = 0; w < 4; ++w) if ((waveMask() >> w) & 1) { const int r = 2 + w, n = patchWaveNumber(patch, w); put(0, r, std::string(1, char('A' + w)), w == wv); if (n < kFirstWave) bankField(2, r, 5, patchWaveBank(patch, w), [this, w](int b) { c.setWaveBank(w, b); }); else put(2, r, c.substitutes() && n < kInput1Wave && !c.waveSet()->has(n) ? "SUB" : "PCM"); waveNumberField(w, 8, r); put(12, r, fit(n < kFirstWave ? getName(lib.bank[patchWaveBank(patch, w)].ws + 8528 + 8 * n, 8) : c.nameOfWave(n), 10));
                const auto* b = waveBlock(patch, w); int x = 23; for (int f : { wf::Coarse, wf::Fine, wf::Level, wf::Slope }) { const auto& d = kWaveFields[size_t(f)]; const int v = getRaw(b, d); field(x, r, f == wf::Slope ? 4 : 3, v, d.lo, d.hi, f == wf::Level ? num(v) : sgn(v), [this, w, f](int y) { c.setWaveField(w, f, y); }); x += 4; } }
            if (cur < int(fields.size())) wv = fields[size_t(cur)].row - 2;
            for (int i = 0; i < 4; ++i) if ((waveMask() >> i) & 1) key_(i, std::string("MUTE") + char('A' + i), [this, i] { mutes ^= 1 << i; c.link.send({ Command::Mute, mutes, 0, 0, nullptr }); }, (mutes >> i) & 1);
            key_(4, "WAVSEQ", [this] { const int n = patchWaveNumber(c.patch(), wv); if (n < kFirstWave) { seqBank = patchWaveBank(c.patch(), wv); seqNum = n; } push(Page::WaveSeq); }); key_(5, "MIXENV", [this] { push(Page::MixEnv); }); break;
        }
        case Page::WaveSeq: {
            const auto q = c.sequence(seqBank, seqNum); const int n = int(q.steps.size()); put(0, 0, "WAVESEQ"); bankField(8, 0, 5, seqBank, [this](int b) { seqBank = b; step = 0; }); field(14, 0, 2, seqNum, 0, kSeqs - 1, num(seqNum), [this](int v) { seqNum = v; step = 0; }); put(17, 0, q.name); put(27, 0, "Steps " + std::to_string(n)); put(0, 1, "Step Wav Name       Sem Fin Lev Dur XFd");
            step = std::clamp(step, 0, std::max(0, n - 1)); auto save = [this](int i, auto fn) { return [this, i, fn](int v) { auto s = c.sequence(seqBank, seqNum); if (i < int(s.steps.size())) { fn(s.steps[size_t(i)], v); if (!c.setSequence(seqBank, seqNum, s)) message("READ ONLY OR PROTECTED"); } }; };
            if (cur >= 2 && cur < 2 + 6 * n) step = (cur - 2) / 6;
            stepTop = std::clamp(stepTop, std::max(0, step - 4), step);
            for (int i = 0; i < n; ++i) { const auto& s = q.steps[size_t(i)]; const int r = i - stepTop + 2; const bool vis = r >= 2 && r <= 6; if (vis) { put(0, r, num(i + 1, 3), i == c.link.seqStep.load()); put(9, r, fit(c.nameOfWave(s.wave), 10)); }
                const int R = vis ? r : -1; field(5, R, 3, s.wave, kFirstWave, std::max(s.wave, waveHi()), num(s.wave, 3), save(i, [](SeqStep& e, int v) { e.wave = v; })); field(20, R, 3, s.coarse, -24, 24, sgn(s.coarse), save(i, [](SeqStep& e, int v) { e.coarse = v; })); field(24, R, 3, s.fine, -99, 99, sgn(s.fine), save(i, [](SeqStep& e, int v) { e.fine = v; })); field(28, R, 2, s.level, 0, 99, num(s.level), save(i, [](SeqStep& e, int v) { e.level = v; }));
                field(32, R, 4, s.duration, 1, kGate, s.duration == kGate ? "GAT" : std::to_string(s.duration), save(i, [](SeqStep& e, int v) { e.duration = v; })); field(36, R, 3, s.xfade, 0, 998, std::to_string(s.xfade), save(i, [](SeqStep& e, int v) { e.xfade = v; })); }
            if (!n) put(0, 3, "EMPTY. PRESS INSERT TO ADD A STEP");
            key_(0, "UTILS", [this] { push(Page::SeqUtils); }); key_(1, "SOLO", [this] { stepSolo = !stepSolo; }, stepSolo);
            key_(2, "INSERT", [this] { auto s = c.sequence(seqBank, seqNum); SeqStep e; int at = 0; if (!s.steps.empty()) { e = s.steps[size_t(step)]; if (waveInc) e.wave = std::min(e.wave + 1, waveHi()); at = step + 1; } s.steps.insert(s.steps.begin() + at, e); if (s.loopEnd == int(s.steps.size()) - 2) ++s.loopEnd; if (c.setSequence(seqBank, seqNum, s)) { step = at; if (cur >= 2) cur = 2 + 6 * step + (cur - 2) % 6; } else message(c.writable(seqBank) ? "NO STEPS LEFT IN THIS BANK" : "READ ONLY OR PROTECTED"); });
            key_(3, "DELETE", [this] { auto s = c.sequence(seqBank, seqNum); if (s.steps.empty()) return; s.steps.erase(s.steps.begin() + step); const int m = std::max(0, int(s.steps.size()) - 1); s.loopEnd = std::min(s.loopEnd, m); s.loopStart = std::min(s.loopStart, m); s.startStep = std::min(s.startStep, m); if (!c.setSequence(seqBank, seqNum, s)) message("READ ONLY OR PROTECTED"); }); key_(4, "WAVINC", [this] { waveInc = !waveInc; }, waveInc); break;
        }
        case Page::SeqUtils: {
            const auto q = c.sequence(seqBank, seqNum); const int n = std::max(1, int(q.steps.size())); title("WAVESEQ UTILITIES"); put(19, 0, std::string(kBankNames[seqBank]) + " " + num(seqNum)); put(30, 0, q.name); auto ed = [this](auto fn) { return [this, fn](int v) { auto s = c.sequence(seqBank, seqNum); fn(s, v); if (!c.setSequence(seqBank, seqNum, s)) message("READ ONLY OR PROTECTED"); }; };
            put(0, 1, "Loop Start"); field(12, 1, 3, q.loopStart + 1, 1, n, std::to_string(q.loopStart + 1), ed([](Sequence& s, int v) { s.loopStart = v - 1; s.loopEnd = std::max(s.loopEnd, s.loopStart); })); put(0, 2, "Loop End"); field(12, 2, 3, q.loopEnd + 1, 1, n, std::to_string(q.loopEnd + 1), ed([](Sequence& s, int v) { s.loopEnd = v - 1; s.loopStart = std::min(s.loopStart, s.loopEnd); })); put(0, 3, "Direction"); field(12, 3, 7, q.backForth, 0, 1, q.backForth ? "BK/FWD" : "FORWARD", ed([](Sequence& s, int v) { s.backForth = v != 0; })); put(0, 4, "Repeats"); field(12, 4, 3, q.loopCount, 0, 127, formatValue(Disp::Repeats, q.loopCount), ed([](Sequence& s, int v) { s.loopCount = v; }));
            put(21, 1, "Start Step"); field(33, 1, 3, q.startStep + 1, 1, n, std::to_string(q.startStep + 1), ed([](Sequence& s, int v) { s.startStep = v - 1; })); put(21, 2, "Mod Source"); field(21, 3, 13, q.modSrc, 0, 12, formatValue(Disp::ModSrc, q.modSrc), ed([](Sequence& s, int v) { s.modSrc = v; })); put(21, 4, "Mod Amount"); field(33, 4, 4, q.modAmt, -127, 127, sgn(q.modAmt), ed([](Sequence& s, int v) { s.modAmt = v; }));
            put(0, 6, "XFADE and COMPAND act on every step"); auto all = [this](auto fn) { return [this, fn] { auto s = c.sequence(seqBank, seqNum); for (auto& e : s.steps) fn(e); if (!c.setSequence(seqBank, seqNum, s)) message("READ ONLY OR PROTECTED"); }; };
            key_(0, "XFD-10", all([](SeqStep& e) { e.xfade = std::max(0, e.xfade - 10); })); key_(1, "XFD+10", all([](SeqStep& e) { e.xfade = std::min(998, e.xfade + 10); })); key_(2, "CMP-5%", all([](SeqStep& e) { if (e.duration < kGate) e.duration = std::clamp(int(std::lround(e.duration * 0.95)), 1, kGate - 1); })); key_(3, "CMP+5%", all([](SeqStep& e) { if (e.duration < kGate) e.duration = std::clamp(std::max(e.duration + 1, int(std::lround(e.duration * 1.05))), 1, kGate - 1); })); key_(5, "CLEAR", [this] { auto s = c.sequence(seqBank, seqNum); s.steps.clear(); s.loopStart = s.loopEnd = s.startStep = 0; if (!c.setSequence(seqBank, seqNum, s)) message("READ ONLY OR PROTECTED"); }); break;
        }
        case Page::MixEnv: {
            title("MIX ENVELOPE"); put(14, 0, fit(getName(patch), 14)); put(0, 1, "Pt  A-C  B-D  Time"); for (int i = 0; i < 5; ++i) { put(0, 2 + i, std::to_string(i), i == point); patchField(pf::MixX0 + i, 4, 2 + i, 0, 4); { const int y = 254 - getRaw(patch, kPatchFields[size_t(pf::MixY0 + i)]); field(9, 2 + i, 4, y, 0, 254, sgn(y - 127), [this, i](int v) { c.setPatchField(pf::MixY0 + i, 254 - v); }); } if (i) patchField(pf::MixRate1 + i - 1, 14, 2 + i, 0, 3); }
            put(19, 5, "Loop"); patchField(pf::MixLoop, 25, 5, 0, 5); put(19, 6, "Repeat"); patchField(pf::MixRepeats, 26, 6, 0, 3); if (cur < int(fields.size()) && fields[size_t(cur)].col < 19) point = fields[size_t(cur)].row - 2;
            { const int cx = 211, cy = 32, h = 22; line(cx - h, cy, cx, cy - h); line(cx, cy - h, cx + h, cy); line(cx + h, cy, cx, cy + h); line(cx, cy + h, cx - h, cy); int ox = 0, oy = 0; for (int i = 0; i < 5; ++i) { const int x = cx + (getRaw(patch, kPatchFields[size_t(pf::MixX0 + i)]) - 127) * h / 127, y = cy + (getRaw(patch, kPatchFields[size_t(pf::MixY0 + i)]) - 127) * h / 127; if (i) line(ox, oy, x, y); const int s = i == point ? 2 : 1; for (int a = -s; a <= s; ++a) for (int b = -s; b <= s; ++b) dot(x + a, y + b); ox = x; oy = y; } }
            key_(0, "POINT", [this] { point = (point + 1) % 5; cur = point == 0 ? 0 : 2 + 3 * (point - 1); }); key_(1, "MIXMOD", [this] { push(Page::MixMod); }); key_(2, "CENTER", [this] { c.setPatchField(pf::MixX0 + point, 127); c.setPatchField(pf::MixY0 + point, 127); }); key_(3, "SETJOY", [this] { const auto g = joystick ? joystick() : std::pair(0.0f, 0.0f); c.setPatchField(pf::MixX0 + point, std::clamp(127 + int(std::lround(g.first * 127)), 0, 254)); c.setPatchField(pf::MixY0 + point, std::clamp(127 - int(std::lround(g.second * 127)), 0, 254)); }); break;
        }
        case Page::MixMod: title("MIX MODULATION"); put(18, 0, getName(patch)); for (int i = 0; i < 4; ++i) { patchField(pf::S1Ac + 2 * i, 0, 2 + i, 14, 12); put(28, 2 + i, "Amount"); const int f = pf::S1AcAmt + 2 * i, v = getRaw(patch, kPatchFields[size_t(f)]); field(35, 2 + i, 4, v, kPatchFields[size_t(f)].lo, kPatchFields[size_t(f)].hi, sgn(v), [this, f](int x) { c.setPatchField(f, x); }); } put(0, 6, "+ moves towards C or D"); break;
        case Page::Global: {
            title("GLOBAL"); auto& g = c.globals; auto e = [this](auto fn) { return [this, fn](int v) { fn(v); globalsEdited(); }; }; char t[16]; std::snprintf(t, sizeof t, "%+.0f c", double(g.masterTuneCents));
            put(0, 1, "Model"); field(13, 1, 15, int(g.model), 0, 3, kModelNames[int(g.model)], e([&g](int v) { g.model = Model(v); })); put(0, 2, "Master Tune"); field(13, 2, 6, int(std::lround(g.masterTuneCents)), -50, 50, t, e([&g](int v) { g.masterTuneCents = float(v); })); put(0, 3, "Transpose"); field(13, 3, 3, g.transpose, -24, 24, sgn(g.transpose), e([&g](int v) { g.transpose = v; })); put(0, 4, "Bend Range"); field(13, 4, 2, g.bendRange, 0, 12, std::to_string(g.bendRange), e([&g](int v) { g.bendRange = v; })); put(0, 5, "Vel Curve"); field(13, 5, 1, g.velocityCurve + 1, 1, 8, std::to_string(g.velocityCurve + 1), e([&g](int v) { g.velocityCurve = v - 1; }));
            put(21, 3, "WavSeq Sync"); field(34, 3, 6, g.seqMidiSync, 0, 1, g.seqMidiSync ? "MIDI" : "INTERN", e([&g](int v) { g.seqMidiSync = v != 0; })); put(21, 4, "Prot Intern"); field(34, 4, 3, c.protectInternal, 0, 1, c.protectInternal ? "ON" : "OFF", [this](int v) { c.protectInternal = v != 0; }); put(21, 5, "Prot Card"); field(34, 5, 3, c.protectCard, 0, 1, c.protectCard ? "ON" : "OFF", [this](int v) { c.protectCard = v != 0; });
            key_(0, "SCALE", [this] { push(Page::Scale); }); key_(1, "FOOT", [this] { push(Page::Foot); }); if (modelInfo(g.model).analogIn) key_(2, "ANALOG", [this] { push(Page::Analog); }); break;
        }
        case Page::Scale: { title("USER SCALES"); put(0, 1, "Scale"); field(7, 1, 6, scaleNum, 0, 11, "USER" + std::to_string(scaleNum + 1), [this](int v) { scaleNum = v; }); for (int i = 0; i < 12; ++i) { const int at = scaleNum * 12 + i, v = int8_t(lib.mtune[at]); put(i % 4 * 10, 3 + i / 4, kNoteNames[i]); field(i % 4 * 10 + 3, 3 + i / 4, 4, v, -99, 99, sgn(v), [this, at](int x) { c.setScaleByte(at, uint8_t(int8_t(x))); }); } key_(5, "RESET", [this] { for (int i = 0; i < 12; ++i) c.setScaleByte(scaleNum * 12 + i, 0); }); break; }
        case Page::Foot: title(pageName(pg)); put(0, 2, "Damper       CC 64"); put(0, 3, "Mod Pedal    CC 4"); put(0, 4, "Volume       CC 7"); put(0, 5, "FX Switch    CC 12"); put(0, 6, "Fixed here: pedals arrive as MIDI"); break;
        case Page::Analog: title(pageName(pg)); for (int i = 0; i < 2; ++i) { auto* a = &c.globals.analog[i]; put(0, 2 + 2 * i, "Input " + std::to_string(i + 1)); put(9, 2 + 2 * i, "Level"); const int l = int(std::lround(a->level * 99)); field(15, 2 + 2 * i, 2, l, 0, 99, num(l), [this, a](int v) { a->level = float(v) / 99; globalsEdited(); }); put(20, 2 + 2 * i, "Bus"); field(24, 2 + 2 * i, 7, a->bus, 0, 104, formatValue(Disp::FxBus, a->bus), [this, a](int v) { a->bus = v; globalsEdited(); }); } break;
        case Page::Midi: { title("MIDI"); auto& g = c.globals; static const char* mm[] = { "OMNI", "POLY", "MULTI", "MONO" }; auto e = [this](auto fn) { return [this, fn](int v) { fn(v); globalsEdited(); }; }; put(0, 2, "MIDI Mode"); field(15, 2, 5, int(g.midiMode), 0, 3, mm[int(g.midiMode)], e([&g](int v) { g.midiMode = MidiMode(v); })); put(0, 3, "Basic Channel"); field(15, 3, 2, g.basicChannel + 1, 1, 16, std::to_string(g.basicChannel + 1), e([&g](int v) { g.basicChannel = v - 1; })); put(0, 4, "MIDI 1 = CC"); field(15, 4, 3, g.midi1Cc, 0, 119, std::to_string(g.midi1Cc), e([&g](int v) { g.midi1Cc = v; })); put(0, 5, "MIDI 2 = CC"); field(15, 5, 3, g.midi2Cc, 0, 119, std::to_string(g.midi2Cc), e([&g](int v) { g.midi2Cc = v; }));
            key_(4, "MULTI", [this] { push(Page::Multiset); }); key_(5, "SYSEX", [this] { sxBank = c.bank(); push(Page::Sysex); }); break; }
        case Page::Multiset: { const int ms = c.globals.multiset, base = ms * kMultisetSize; const uint8_t* m = lib.multiset + base; title("MULTIMODE SETUP"); field(17, 0, 2, ms, 0, 15, num(ms), [this](int v) { c.globals.multiset = v; globalsEdited(); }); put(21, 0, "FX Ctrl Ch"); field(33, 0, 2, m[0] + 1, 1, 16, std::to_string(m[0] + 1), [this, base](int v) { c.setMultisetByte(base, uint8_t(v - 1)); }); put(0, 1, "Ch On  Bank  Prf Name             Lev"); static const int wire[4] = { 0, 1, 10, 11 };
            if (cur >= 2) chan = (cur - 2) / 4; const int top = std::clamp(chan - 2, 0, 11);
            for (int i = 0; i < 16; ++i) { const uint8_t* q = m + 22 + 4 * i; const int at = base + 22 + 4 * i, r = i - top + 2; const bool vis = r >= 2 && r <= 6; const int R = vis ? r : -1, b = q[1] < 4 ? wire[q[1]] : std::min<int>(q[1] - 2, 9), n = std::min<int>(q[2], kPerfs - 1); if (vis) { put(0, r, num(i + 1)); put(17, r, getName(lib.bank[b].perf[n])); } field(3, R, 3, q[0] != 0, 0, 1, q[0] ? "ON" : "OFF", [this, at](int v) { c.setMultisetByte(at, uint8_t(v)); }); bankField(7, vis ? r : 1, 5, b, [this, at](int x) { c.setMultisetByte(at + 1, uint8_t(slotToWireBank(x))); }); fields.back().row = R; field(13, R, 2, n, 0, kPerfs - 1, num(n), [this, at](int v) { c.setMultisetByte(at + 2, uint8_t(v)); }); field(34, R, 2, std::min<int>(q[3], 99), 0, 99, num(std::min<int>(q[3], 99)), [this, at](int v) { c.setMultisetByte(at + 3, uint8_t(v)); }); } break; }
        case Page::Sysex: title(pageName(pg)); put(0, 2, "Bank"); bankField(6, 2, 5, sxBank, [this](int b) { sxBank = b; exportBank = b; }); exportBank = sxBank; put(0, 4, "IMPORT reads a .syx or .zip file"); put(0, 5, "EXPORT writes the bank above as .syx"); if (onImport) key_(0, "IMPORT", onImport); if (onExport) key_(1, "EXPORT", onExport); break;
        case Page::View: { title("VIEW"); bankField(6, 0, 5, viewBank, [this](int b) { viewBank = b; }); put(14, 0, "PERFORMANCES " + num(viewTop) + "-" + num(viewTop + 9)); for (int i = 0; i < 10; ++i) { const int n = viewTop + i, x = i / 5 * 20, r = 1 + i % 5; put(x, r, num(n), viewBank == c.bank() && n == c.number()); const auto s = getName(lib.bank[viewBank].perf[n]); field(x + 3, r, 16, n, n, n, s.empty() ? "-" : s, {}); }
            put(0, 6, "ENTER plays the marked performance"); key_(0, "BANK", [this] { const uint32_t m = modelInfo(c.globals.model).bankMask; do viewBank = (viewBank + 1) % kNumBanks; while (!((m >> viewBank) & 1)); }); for (int i = 0; i < 5; ++i) key_(1 + i, num(i * 10), [this, i] { viewTop = i * 10; }, viewTop == i * 10); break; }
    }
    cur = std::clamp(cur, 0, std::max(0, int(fields.size()) - 1));
    if (const int s = partSolo ? prt : -1; s != sentPart) { sentPart = s; c.link.send({ Command::SoloPart, s, 0, 0, nullptr }); }
    if (const int s = stepSolo ? step : -1; s != sentStep) { sentStep = s; c.link.send({ Command::SoloStep, s, 0, 0, nullptr }); }
    for (int i = 0; i < int(fields.size()); ++i) { auto& f = fields[size_t(i)]; if (f.row < 0) continue; const bool here = i == cur; std::string t = here && !typed.empty() ? typed + "_" : f.text; const int cap = f.width; if (int(t.size()) > cap) { if (here && !typed.empty()) t = t.substr(t.size() - size_t(cap)); else { ++errors; t.resize(size_t(cap)); } } if (here && int(t.size()) < std::min(cap, 1)) t = " "; put(f.col, f.row, t, here, f.big); }
    if (msgLeft > 0) { for (int y = 48; y < 56; ++y) for (int x = 0; x < kW; ++x) px[size_t(y * kW + x)] = 0; used[6].fill(false); text[6].assign(size_t(kCols), ' '); put((kCols - int(msg.size())) / 2, 6, msg, true); }
    // six soft key labels above the six keys: 40 dots each
    for (int i = 0; i < 6; ++i) if (const auto& s = soft[size_t(i)]; !s.label.empty()) { if (s.label.size() > 6) ++errors; const int w = int(s.label.size()) * 6, x0 = i * 40 + (40 - w) / 2; if (text[6].find_first_not_of(' ') == std::string::npos) for (int x = i * 40 + 1; x < i * 40 + 39; ++x) dot(x, 55); for (int k = 0; k < int(s.label.size()); ++k) for (int gx = 0; gx < 5; ++gx) for (int gy = 0; gy < 7; ++gy) if ((kFont5x7[s.label[size_t(k)] - 32][gx] >> gy) & 1) dot(x0 + k * 6 + gx, 57 + gy); if (s.lit) for (int x = i * 40 + 1; x < i * 40 + 39; ++x) for (int y = 56; y < 64; ++y) px[size_t(y * kW + x)] ^= 1; }
}

// ---------------------------------------------------------------------------------------------- input
void FrontPanel::push(Page p) { savedCur[size_t(pg)] = cur; back.push_back(pg); pg = p; cur = 0; typed.clear(); }
void FrontPanel::open(Page p) { back.clear(); if (p != Page::Select) back.push_back(Page::Select); pg = p; cur = 0; typed.clear(); refresh(); }
void FrontPanel::openWrite(bool pt) { open(pt ? Page::EditPatch : Page::EditPerf); if (const auto f = soft[5].act) f(); refresh(); }
void FrontPanel::selectPerformance(int b, int n) { if (onSelect) onSelect(b, n); else c.selectPerformance(b, n); }
void FrontPanel::stepPerformance(int d) {
    std::lock_guard g(c.lock); const uint32_t m = modelInfo(c.globals.model).bankMask; auto& l = c.library(); int b = c.bank(), n = c.number(); typed.clear();
    auto usable = [&](int x) { return ((m >> x) & 1) && (l.bank[x].present || l.bank[x].demo); }; auto size = [&](int x) { return l.bank[x].demo && !l.bank[x].present ? kDemos : kPerfs; }; bool any = false; for (int x = 0; x < kNumBanks; ++x) any |= usable(x);
    for (; d; d += d > 0 ? -1 : 1) { n += d > 0 ? 1 : -1; if (n >= 0 && n < size(b)) continue; const bool down = n < 0; if (any) do b = (b + (down ? kNumBanks - 1 : 1)) % kNumBanks; while (!usable(b)); n = down ? size(b) - 1 : 0; }
    selectPerformance(b, n); refresh();
}
void FrontPanel::change(int d) {
    if (cur >= int(fields.size()) || !fields[size_t(cur)].set) return; const auto f = fields[size_t(cur)]; int v = f.value;
    for (int i = std::abs(d), s = d > 0 ? 1 : -1; i > 0; --i) { int t = v + s; while (t >= f.lo && t <= f.hi && f.ok && !f.ok(t)) t += s; if (t < f.lo || t > f.hi) break; v = t; }
    if (v != f.value) f.set(v);
}
void FrontPanel::dial(int d) { std::lock_guard g(c.lock); if (!d) return; typed.clear(); if (pg == Page::Select && cur == 1) stepPerformance(d); else if (pg == Page::View) move(0, d); else { build(); change(d); } refresh(); }
void FrontPanel::commit() {
    if (typed.empty() || cur >= int(fields.size())) { typed.clear(); return; }
    const auto f = fields[size_t(cur)]; const int v = std::atoi(typed.c_str()); typed.clear(); if (v < f.lo || v > f.hi || (f.ok && !f.ok(v))) { message("VALUE OUT OF RANGE"); return; } if (f.set) f.set(v);
}
// A number is complete as soon as no further digit could give a legal value, on ENTER, or after a pause. Nothing is applied before that,
// so typing 12 never plays performance 1 on the way.
void FrontPanel::digit(int d) {
    if (cur >= int(fields.size()) || !fields[size_t(cur)].set || pg == Page::Name) return; const auto& f = fields[size_t(cur)]; typed += char('0' + d); typedAge = 0;
    const bool minus = typed[0] == '-'; const int v = std::atoi(typed.c_str()), digits = int(typed.size()) - (minus ? 1 : 0), maxDigits = int(std::to_string(std::max(std::abs(f.lo), std::abs(f.hi))).size()); const int limit = minus ? -f.lo : f.hi;
    if (digits >= maxDigits || std::abs(v) * 10 > limit) commit();
}
void FrontPanel::tick(double ms) { bool r = false; { std::lock_guard g(c.lock); if (!typed.empty() && typed != "-" && (typedAge += ms) >= kEntryMs) { commit(); r = true; } if (msgLeft > 0 && (msgLeft -= ms) <= 0) r = true; } (void) r; refresh(); }
void FrontPanel::move(int dx, int dy) {
    if (fields.empty()) return; const auto& f = fields[size_t(cur)];
    if (dx) { cur = std::clamp(cur + dx, 0, int(fields.size()) - 1); return; }
    // the nearest field in the next occupied row; list pages keep rows beyond the window at row -1 and are walked by stride
    const int stride = pg == Page::FxEdit ? 1 : pg == Page::WaveSeq && cur >= 2 ? 6 : pg == Page::Multiset && cur >= 2 ? 4 : 0;
    if (stride) { const int n = cur + dy * stride; if (n < int(fields.size()) && n >= (stride > 1 ? 2 : 0)) { cur = n; return; } if (dy > 0 || stride == 1) return; cur = 0; return; }
    if (pg == Page::View) { const int n = cur + dy; if (n > 9 || n < 0) { const int t = viewTop + (n > 9 ? 10 : -10); if (t >= 0 && t < kPerfs) { viewTop = t; cur = n > 9 ? 0 : 9; } } else cur = n; return; }
    int best = -1, score = 1 << 20; for (int i = 0; i < int(fields.size()); ++i) { const auto& q = fields[size_t(i)]; const int r = (q.row - f.row) * dy; if (q.row < 0 || r <= 0) continue; const int s = r * 100 + std::abs(q.col - f.col); if (s < score) { score = s; best = i; } }
    if (best >= 0) cur = best;
}
void FrontPanel::type(char ch) { std::lock_guard g(c.lock); if (pg != Page::Name || cur >= int(fields.size()) || ch < 32 || ch > 126) return; fields[size_t(cur)].set(ch); if (cur < 15) ++cur; refresh(); }
void FrontPanel::jumpMark(bool mark) {
    std::lock_guard g(c.lock);
    if (mark) { marks.erase(std::remove(marks.begin(), marks.end(), pg), marks.end()); marks.push_back(pg); if (marks.size() > 6) marks.erase(marks.begin()); markAt = marks.size() - 1; message("PAGE MARKED"); }
    else if (marks.empty()) message("NO MARKED PAGES"); else { markAt = (markAt + 1) % marks.size(); if (marks[markAt] == pg && marks.size() > 1) markAt = (markAt + 1) % marks.size(); const Page p = marks[markAt]; if (p != pg) push(p); }
    refresh();
}
void FrontPanel::click(int x, int y) {
    std::lock_guard g(c.lock); if (y >= 55) { key(Key(std::clamp(x / 40, 0, 5))); return; }
    for (int i = 0; i < int(fields.size()); ++i) { const auto& f = fields[size_t(i)]; const int s = f.big ? 2 : 1; if (f.row >= 0 && x >= f.col * 6 && x < (f.col + f.width * s) * 6 && y >= f.row * 8 && y < (f.row + s) * 8) { typed.clear(); cur = i; if (pg == Page::View) key(Key::Enter); break; } } refresh();
}
void FrontPanel::key(Key k) {
    std::lock_guard g(c.lock);
    if (k <= Key::Soft6) { typed.clear(); if (const auto f = soft[size_t(k)].act) f(); }
    else switch (k) {
        case Key::Up: typed.clear(); move(0, -1); break; case Key::Down: typed.clear(); move(0, 1); break; case Key::Left: typed.clear(); move(-1, 0); break; case Key::Right: typed.clear(); move(1, 0); break;
        case Key::Inc: dial(1); break; case Key::Dec: dial(-1); break; case Key::Compare: typed.clear(); if (c.comparing() || c.performanceEdited() || c.patchEdited()) c.compare(!c.comparing()); else message("NOTHING EDITED"); break; case Key::Jump: jumpMark(false); break;
        case Key::Exit: if (!typed.empty()) typed.clear(); else if (!back.empty()) { pg = back.back(); back.pop_back(); cur = savedCur[size_t(pg)]; } break;
        case Key::Enter: if (!typed.empty()) commit(); else if (pg == Page::View && cur < int(fields.size())) selectPerformance(viewBank, fields[size_t(cur)].value); else if (pg == Page::WritePerf || pg == Page::WritePatch) { if (const auto f = soft[5].act) f(); } break;
        case Key::Minus: if (cur < int(fields.size()) && fields[size_t(cur)].lo < 0 && typed.empty()) { typed = "-"; typedAge = 0; } break;
        default: if (pg == Page::Select) cur = 1; digit(int(k) - int(Key::D0)); break;
    }
    refresh();
}
}
