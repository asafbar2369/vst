// Parameter change messages (functions 41h, 42h, 43h). Numbers: SR Reference Guide, appendix 4, section 5.15; values are decimal text. Conventions that
// the guide leaves open (part from 1, wave from 0, mix points 0..254, slope in percent) are those Edisyn uses with real instruments.
// Accepted: every number that stands for one parameter of the edit buffers or a global setting. Not accepted (returns false): cursor, copy, macro and
// EXECUTE numbers, which operate the original's pages rather than its sound.
#include "Control.h"
#include <algorithm>
#include <cstdlib>
namespace ws {
struct ParamRun { int first, count; const int16_t* field; };
static constexpr int16_t kWaveRunA[] = { wf::PwRange, wf::PegAmt, wf::PegRate, wf::VelPegA, wf::S1Pitch, wf::S1PitchAmt, wf::S2Pitch, wf::S2PitchAmt, wf::Cutoff, wf::KeyFilter, wf::Exciter, wf::S1Filter, wf::S1FilterAmt, wf::S2Filter, wf::S2FilterAmt,
    wf::EgLevel0, wf::EgLevel1, wf::EgLevel2, wf::EgLevel3, wf::EgLevel4, wf::EgRate1, wf::EgRate2, wf::EgRate3, wf::EgRate4, wf::VelEgA, wf::AegLevel0, wf::AegLevel1, wf::AegLevel2, wf::AegLevel3, wf::AegRate1, wf::AegRate2, wf::AegRate3, wf::AegRate4,
    wf::VelAegA, wf::S1Amp, wf::S1AmpAmt, wf::S2Amp, wf::S2AmpAmt, wf::VelAegR, wf::KeyAegR };                                                           // 85..124
static constexpr int16_t kLfoRun[] = { wf::Lfo1Rate, wf::Lfo1Amt, -1, -2, wf::Lfo1Delay, wf::Lfo1Fade, wf::Lfo1DepthSrc, wf::Lfo1DepthAmt, wf::Lfo1RateSrc, wf::Lfo1RateAmt };                                                                 // 125.., 135..
static constexpr int16_t kPartRun[] = { ppf::Level, ppf::Output, ppf::LoKey, ppf::HiKey, ppf::LoVel, ppf::HiVel, ppf::Trans, ppf::Detune, ppf::Sustain, ppf::Delay, -1, ppf::Scale, ppf::ScaleKey, ppf::MidiChan, -1, ppf::MidiProg };              // 61..76
static constexpr int16_t kMixRun[] = { pf::MixLoop, pf::MixRepeats, pf::S1Ac, pf::S1AcAmt, pf::S2Ac, pf::S2AcAmt, pf::S1Bd, pf::S1BdAmt, pf::S2Bd, pf::S2BdAmt };                                                                               // 201..210
static_assert(std::size(kWaveRunA) == 40 && std::size(kPartRun) == 16 && std::size(kMixRun) == 10);

bool Control::parameterChange(int n, const std::string& text) {
    std::lock_guard g(lock); char* end = nullptr; const std::string t = text.c_str(); const long parsed = std::strtol(t.c_str(), &end, 10); const bool number = end != t.c_str(); const int v = int(std::clamp(parsed, -99999L, 99999L));
    auto trimmed = [&] { std::string s = t; for (auto& c : s) if (c == 0x7F) c = ' '; while (!s.empty() && s.back() == ' ') s.pop_back(); return s; };
    if (n == 3) { setPerformanceName(trimmed()); return true; } if (n == 59) { setPatchName(trimmed()); return true; }
    if (!number) return false;
    auto wave = [&](int w, int f, int x) { const auto& q = kWaveFields[size_t(f)]; setWaveField(w, f, std::clamp(x, q.lo, q.hi)); return true; };
    auto patchF = [&](int f, int x) { const auto& q = kPatchFields[size_t(f)]; setPatchField(f, std::clamp(x, q.lo, q.hi)); return true; };
    auto partF = [&](int f, int x) { const auto& q = kPartFields[size_t(f)]; setPartField(pcPart, f, std::clamp(x, q.lo, q.hi)); return true; };
    auto source = [&](int w, int what, int x) {                  // bank, number, (name), level, coarse, fine, slope of one wave
        switch (what) {
            case 0: { const int b = wireBankToSlot(x); if (b < 0) return false; setWaveBank(w, b); return true; } case 1: if (x < 0 || x > kInput2Wave) return false; setWaveNumber(w, x); return true;
            case 3: return wave(w, wf::Level, x); case 4: return wave(w, wf::Coarse, x); case 5: return wave(w, wf::Fine, x); case 6: return wave(w, wf::Slope, x / 2); default: return false; }
    };
    auto bus = [&](int w, int bit, int x) { const int old = getRaw(waveBlock(patchBuf.data(), w), kWaveFields[wf::Output]); return wave(w, wf::Output, x ? old | 1 << bit : old & ~(1 << bit)); };
    auto global = [&](auto& field, auto x) { field = x; globalsChanged(); return true; };
    const uint8_t* part = partBlock(perf.data(), pcPart); FxConfig fx = effects(); auto fxSet = [&](int& f, int lo, int hi) { f = std::clamp(v, lo, hi); setEffects(fx); return true; };
    if (n >= 61 && n <= 76 && kPartRun[n - 61] >= 0) return partF(kPartRun[n - 61], v);
    if (n >= 85 && n <= 124) return wave(pcWave, kWaveRunA[n - 85], v);
    if (n >= 125 && n <= 144) {
        const int l = (n - 125) / 10, f = kLfoRun[(n - 125) % 10], shift = l * (wf::Lfo2Rate - wf::Lfo1Rate), shape = getRaw(waveBlock(patchBuf.data(), pcWave), kWaveFields[size_t(wf::Lfo1Shape + shift)]);
        return f == -1 ? wave(pcWave, wf::Lfo1Shape + shift, (shape & 0x80) | std::clamp(v, 0, 4)) : f == -2 ? wave(pcWave, wf::Lfo1Shape + shift, (shape & 0x7F) | (v ? 0x80 : 0)) : wave(pcWave, f + shift, v);
    }
    if (n >= 147 && n <= 174) return source((n - 147) / 7, (n - 147) % 7, v);
    if (n >= 201 && n <= 210) return patchF(kMixRun[n - 201], v);
    if (n >= 362 && n <= 377) return bus((n - 362) / 4, (n - 362) % 4, v);
    if (n >= 410 && n <= 416) return source(pcWave, n - 410, v);
    if (n >= 417 && n <= 420) return bus(pcWave, n - 417, v);
    if (n >= 421 && n <= 424) return patchF(pf::MixRate1 + n - 421, v);
    switch (n) {
        case 0: { const int b = wireBankToSlot(v); if (b < 0) return false; selectPerformance(b, curNum); return true; } case 2: if (v < 0 || v >= kPerfs) return false; selectPerformance(curBank, v); return true;
        case 5: return global(globals.basicChannel, std::clamp(v, 0, 15)); case 7: case 406: return global(globals.transpose, std::clamp(v, -24, 24)); case 9: return global(globals.midi1Cc, std::clamp(v, 0, 119)); case 10: return global(globals.midi2Cc, std::clamp(v, 0, 119));
        case 42: return global(globals.masterTuneCents, float(std::clamp(v, -50, 50))); case 43: return global(globals.fxBypass, v == 0); case 44: protectInternal = v != 0; return true; case 45: protectCard = v != 0; return true;
        case 46: return global(globals.bendRange, std::clamp(v, 0, 12)); case 47: return global(globals.velocityCurve, std::clamp(v, 1, 8)); case 349: return global(globals.seqMidiSync, v != 0);
        case 56: if (v < 1 || v > 8) return false; pcPart = v - 1; { const auto* q = partBlock(perf.data(), pcPart); if (partUsed(q)) openPatch(partBank(q), q[1]); } return true;
        case 57: { const int b = wireBankToSlot(v); if (b < 0) return false; setPart(pcPart, b, partUsed(part) ? part[1] : 0); return true; } case 58: if (v < -1 || v >= kPatches) return false; setPart(pcPart, partUsed(part) ? partBank(part) : 0, v); return true;
        case 60: setPartModes(pcPart, partPlayMode(part), std::clamp(v, 0, 2), partKeyPriority(part)); return true; case 71: setPartModes(pcPart, partPlayMode(part), partVoiceMode(part), std::clamp(v, 0, 2)); return true; case 75: setPartModes(pcPart, std::clamp(v, 1, 3), partVoiceMode(part), partKeyPriority(part)); return true;
        case 77: return patchF(pf::NumWaves, v >= 4 ? 2 : v == 2 ? 1 : v); case 78: return patchF(pf::HardSync, v != 0); case 79: if (v < 0 || v > 3) return false; pcWave = v; return true;
        case 145: return wave(pcWave, wf::VelPan, v); case 146: return wave(pcWave, wf::KeyPan, v); case 347: return wave(pcWave, wf::VelEgR, v); case 348: return wave(pcWave, wf::KeyEgR, v);
        case 193: if (v < 0 || v > 4) return false; pcPoint = v; return true; case 194: return pcPoint ? patchF(pf::MixRate1 + pcPoint - 1, v) : false; case 195: return patchF(pf::MixX0 + pcPoint, v); case 196: return patchF(pf::MixY0 + pcPoint, v);
        case 257: fx.series = v != 0; setEffects(fx); return true; case 258: case 259: if (v < 0 || v > 55) return false; setFxType(fx.fx[n - 258], v); setEffects(fx); return true;
        case 260: return fxSet(fx.mix3, 0, 11); case 261: return fxSet(fx.mix4, 0, 11); case 262: return fxSet(fx.mod3, 0, 15); case 263: return fxSet(fx.mod4, 0, 15); case 264: return fxSet(fx.amt3, -15, 15); case 265: return fxSet(fx.amt4, -15, 15);
        default: return n >= 244 && n <= 255 ? (setScaleByte(n - 244, uint8_t(int8_t(std::clamp(v, -99, 99)))), true) : false;   // first user scale
    }
}
}
