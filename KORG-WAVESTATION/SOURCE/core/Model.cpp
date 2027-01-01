#include "Model.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
namespace ws {
// Bank numbers on the wire: 0 RAM1, 1 RAM2, 2 ROM, 3 CARD, then the expansion groups. Order from Edisyn (wsExpToEdisynBank).
static const int kExpToBank[12] = { 0, 1, 10, 11, 3, 4, 2, 5, 6, 7, 8, 9 };
static int bankToExp(int b) { for (int i = 0; i < 12; ++i) if (kExpToBank[i] == b) return i; return 0; }

const ModelInfo& modelInfo(Model m) {
    // bankMask in kBankNames order. The one ROM bank of the keyboards and the A/D occupies the ROM11 slot (wire bank 2).
    static const ModelInfo info[4] = {
        { 0b110000000011u, false, false, false, true, true, 10 },
        { 0b110000000111u, true, true, false, true, true, 10 },
        { 0b110000000111u, true, true, true, true, false, 10 },
        { 0b111111111111u, true, true, false, false, false, 10 } };
    return info[int(m)];
}

int getRaw(const uint8_t* d, const Field& f) {
    d += f.off;
    switch (f.type) {
        case FT::U8: return d[0];
        case FT::S8: return int8_t(d[0]);
        case FT::U16: return d[0] << 8 | d[1];
        case FT::S16: return int16_t(d[0] << 8 | d[1]);
        case FT::U32: return int(uint32_t(d[0]) << 24 | d[1] << 16 | d[2] << 8 | d[3]);
    }
    return 0;
}
void setRaw(uint8_t* d, const Field& f, int v) {
    d += f.off; v = std::clamp(v, f.lo, f.hi);
    switch (f.type) {
        case FT::U8: case FT::S8: d[0] = uint8_t(v); break;
        case FT::U16: case FT::S16: d[0] = uint8_t(v >> 8); d[1] = uint8_t(v); break;
        case FT::U32: d[0] = uint8_t(v >> 24); d[1] = uint8_t(v >> 16); d[2] = uint8_t(v >> 8); d[3] = uint8_t(v); break;
    }
}

using enum FT;
const std::array<Field, pf::Count> kPatchFields = {{
    {"mixT1","Time 1",16,U8,0,99,Disp::Num},{"mixT2","Time 2",17,U8,0,99,Disp::Num},{"mixT3","Time 3",18,U8,0,99,Disp::Num},{"mixT4","Time 4",19,U8,0,99,Disp::Num},
    {"mixX0","Point 0 A-C",66,U8,0,255,Disp::Mix},{"mixX1","Point 1 A-C",67,U8,0,255,Disp::Mix},{"mixX2","Point 2 A-C",68,U8,0,255,Disp::Mix},{"mixX3","Point 3 A-C",69,U8,0,255,Disp::Mix},{"mixX4","Point 4 A-C",70,U8,0,255,Disp::Mix},
    {"mixY0","Point 0 B-D",71,U8,0,255,Disp::MixY},{"mixY1","Point 1 B-D",72,U8,0,255,Disp::MixY},{"mixY2","Point 2 B-D",73,U8,0,255,Disp::MixY},{"mixY3","Point 3 B-D",74,U8,0,255,Disp::MixY},{"mixY4","Point 4 B-D",75,U8,0,255,Disp::MixY},
    {"mixRep","Repeats",76,U8,0,127,Disp::Repeats},{"mixLoop","Loop",77,U8,0,6,Disp::Loop},
    {"acSrc1","A-C Source 1",78,U8,0,12,Disp::ModSrc},{"acAmt1","A-C Amount 1",79,S8,-127,127,Disp::Signed},{"acSrc2","A-C Source 2",80,U8,0,12,Disp::ModSrc},{"acAmt2","A-C Amount 2",81,S8,-127,127,Disp::Signed},
    {"bdSrc1","B-D Source 1",82,U8,0,12,Disp::ModSrc},{"bdAmt1","B-D Amount 1",83,S8,-127,127,Disp::Signed},{"bdSrc2","B-D Source 2",84,U8,0,12,Disp::ModSrc},{"bdAmt2","B-D Amount 2",85,S8,-127,127,Disp::Signed},
    {"numWaves","Structure",86,S8,0,2,Disp::NumWaves},{"hardSync","Hard Sync",87,U8,0,1,Disp::OnOff} }};
const std::array<Field, wf::Count> kWaveFields = {{
    {"coarse","Semi",0,S8,-24,24,Disp::Signed},{"fine","Fine",1,S8,-99,99,Disp::Signed},{"slope","Slope",5,S8,-100,100,Disp::Slope},
    {"l1Rate","Rate",6,U8,0,99,Disp::Num},{"l1Amt","Initial Amount",7,U8,0,127,Disp::Num},{"l1Dly","Delay",8,U8,0,99,Disp::Num},{"l1Fade","Fade-in",9,U8,0,99,Disp::Num},{"l1Shape","Shape",10,U8,0,255,Disp::LfoShape},
    {"l1RSrc","Rate Mod Src",11,U8,0,12,Disp::ModSrc},{"l1RAmt","Rate Mod Amt",12,S8,-127,127,Disp::Signed},{"l1DSrc","Depth Mod Src",13,U8,0,12,Disp::ModSrc},{"l1DAmt","Depth Mod Amt",14,S8,-127,127,Disp::Signed},
    {"l2Rate","Rate",15,U8,0,99,Disp::Num},{"l2Amt","Initial Amount",16,U8,0,127,Disp::Num},{"l2Dly","Delay",17,U8,0,99,Disp::Num},{"l2Fade","Fade-in",18,U8,0,99,Disp::Num},{"l2Shape","Shape",19,U8,0,255,Disp::LfoShape},
    {"l2RSrc","Rate Mod Src",20,U8,0,12,Disp::ModSrc},{"l2RAmt","Rate Mod Amt",21,S8,-127,127,Disp::Signed},{"l2DSrc","Depth Mod Src",22,U8,0,12,Disp::ModSrc},{"l2DAmt","Depth Mod Amt",23,S8,-127,127,Disp::Signed},
    {"e1T1","Time 1",24,U8,0,99,Disp::Num},{"e1T2","Time 2",25,U8,0,99,Disp::Num},{"e1T3","Time 3",26,U8,0,99,Disp::Num},{"e1T4","Time 4",27,U8,0,99,Disp::Num},
    {"e1L0","Level 0",28,U8,0,99,Disp::Num},{"e1L1","Level 1",29,U8,0,99,Disp::Num},{"e1L2","Level 2",30,U8,0,99,Disp::Num},{"e1L3","Level 3",31,U8,0,99,Disp::Num},{"e1L4","Level 4",32,U8,0,99,Disp::Num},{"e1VelA","Velocity Env Amt",33,S8,-127,127,Disp::Signed},
    {"aT1","Time 1",34,U8,0,99,Disp::Num},{"aT2","Time 2",35,U8,0,99,Disp::Num},{"aT3","Time 3",36,U8,0,99,Disp::Num},{"aT4","Time 4",37,U8,0,99,Disp::Num},
    {"aL0","Level 0",38,U8,0,99,Disp::Num},{"aL1","Level 1",39,U8,0,99,Disp::Num},{"aL2","Level 2",40,U8,0,99,Disp::Num},{"aL3","Level 3",41,U8,0,99,Disp::Num},
    {"pwRange","Bend Range",47,S8,-1,12,Disp::PwRange},{"pSrc1","Pitch Src 1",48,U8,0,12,Disp::ModSrc},{"pAmt1","Pitch Amt 1",49,S8,-127,127,Disp::Signed},{"pSrc2","Pitch Src 2",50,U8,0,12,Disp::ModSrc},{"pAmt2","Pitch Amt 2",51,S8,-127,127,Disp::Signed},
    {"fKey","Kbd Tracking",52,S8,-127,127,Disp::Signed},{"fSrc1","Filter Src 1",53,U8,0,12,Disp::ModSrc},{"fAmt1","Filter Amt 1",54,S8,-127,127,Disp::Signed},{"fSrc2","Filter Src 2",55,U8,0,12,Disp::ModSrc},{"fAmt2","Filter Amt 2",56,S8,-127,127,Disp::Signed},
    {"aVelA","Velocity Env Amt",57,S8,-127,127,Disp::Signed},{"aVelR","Attack Vel Mod",58,S8,-127,127,Disp::Signed},{"aKeyR","Env Kbd Mod",59,S8,-127,127,Disp::Signed},
    {"aSrc1","Amp Src 1",60,U8,0,12,Disp::ModSrc},{"aAmt1","Amp Amt 1",61,S8,-127,127,Disp::Signed},{"aSrc2","Amp Src 2",62,U8,0,12,Disp::ModSrc},{"aAmt2","Amp Amt 2",63,S8,-127,127,Disp::Signed},
    {"panKey","Kbd Pan Amt",64,S8,-127,127,Disp::Signed},{"panVel","Vel Pan Amt",65,S8,-127,127,Disp::Signed},{"cutoff","Cutoff",66,U8,0,99,Disp::Num},{"exciter","Exciter",67,U8,0,99,Disp::Num},
    {"e1VelR","Attack Vel Mod",68,S8,-127,127,Disp::Signed},{"e1KeyR","Env Kbd Mod",69,S8,-127,127,Disp::Signed},{"rampAmt","Ramp Amount",70,S8,-127,127,Disp::Signed},{"rampT","Ramp Time",71,U8,0,100,Disp::RampTime},{"rampVel","Ramp Vel Mod",72,S8,-127,127,Disp::Signed},
    {"level","Level",73,S8,0,99,Disp::Num},{"out","Patch Bus",82,U8,0,15,Disp::Num} }};
const std::array<Field, ppf::Count> kPartFields = {{
    {"level","Level",2,U8,0,99,Disp::Num},{"bus","FX Bus",3,S8,0,105,Disp::FxBus},{"loKey","Key Low",5,U8,0,127,Disp::Note},{"hiKey","Key High",6,U8,0,127,Disp::Note},{"loVel","Vel Low",7,U8,1,127,Disp::Num},{"hiVel","Vel High",8,U8,1,127,Disp::Num},
    {"trans","Transpose",9,S8,-24,24,Disp::Signed},{"detune","Detune",10,S8,-99,99,Disp::Signed},{"scale","Scale",11,U8,0,15,Disp::Scale},{"scaleKey","Scale Key",12,U8,0,11,Disp::RootKey},
    {"txChan","MIDI Out Ch",13,U8,0,15,Disp::Num},{"txProg","MIDI Prog",14,S8,-1,127,Disp::Num},{"sus","Sustain Ped",15,S8,0,1,Disp::OnOff},{"delay","Delay ms",16,U16,0,9999,Disp::Num} }};

static int u16(const uint8_t* p) { return p[0] << 8 | p[1]; }
static void w16(uint8_t* p, int v) { p[0] = uint8_t(v >> 8); p[1] = uint8_t(v); }

int patchWaveNumber(const uint8_t* p, int w) { auto* b = waveBlock(p, w); return std::clamp(u16(b + 3) + int8_t(b[83]), 0, 1023); }
void setPatchWaveNumber(uint8_t* p, int w, int n) {
    auto* b = waveBlock(p, w); n = std::clamp(n, 0, kInput2Wave);
    // The original keyboard ignores the expansion byte, so waves above 396 are split the way the A/D stores them.
    const int exp = n > kLastOriginalWave ? std::min(n - kLastOriginalWave, 127) : 0;
    w16(b + 3, n - exp); b[83] = uint8_t(exp);
}
int patchWaveBank(const uint8_t* p, int w) {
    int g = (p[88] >> (w + 4)) & 1 ? 8 : (p[88] >> w) & 1 ? 4 : 0;
    return kExpToBank[(waveBlock(p, w)[2] & 3) + g];
}
void setPatchWaveBank(uint8_t* p, int w, int bank) {
    const int e = bankToExp(std::clamp(bank, 0, 11));
    waveBlock(p, w)[2] = uint8_t(e & 3);
    p[88] = uint8_t((p[88] & ~(0x11 << w)) | (e & 4 ? 1 << w : 0) | (e & 8 ? 0x10 << w : 0));
}
void refreshDerived(uint8_t* p, const uint8_t* saved) {
    auto kept = [&](int from, int n) { return saved && std::equal(p + from, p + from + n, saved + from); };
    auto tab = [](int i) { return kRateTab[size_t(std::clamp(i, 0, 99))]; };
    auto w32 = [&](int off, int32_t v) { for (int i = 0; i < 4; ++i) p[off + i] = uint8_t(uint32_t(v) >> (24 - 8 * i)); };
    if (kept(16, 4) && kept(66, 11)) std::copy_n(saved + 20, 46, p + 20);
    else {
    const int r[4] = { tab(p[16]), tab(p[17]), tab(p[18]), tab(p[19]) };
    const int counts[7] = { r[0], r[1], r[2], r[2], r[1], r[0], r[3] };
    for (int i = 0; i < 7; ++i) w16(p + 20 + 2 * i, counts[i]);
    for (int i = 0; i < 4; ++i) {
        w32(34 + 4 * i, int32_t(int64_t(0x1000000) * (p[67 + i] - p[66 + i]) / r[i]));
        w32(50 + 4 * i, int32_t(int64_t(0x1000000) * (p[72 + i] - p[71 + i]) / r[i]));
    }
    }
    for (int w = 0; w < 4; ++w) {
        auto* b = waveBlock(p, w); const int o = int(b - p);
        if (kept(o + 7, 1) && kept(o + 9, 1)) std::copy_n(saved + o + 74, 4, p + o + 74); else w32(o + 74, int32_t(int64_t(0x7FFFFF) * b[7] / (tab(b[9]) * 127)));
        if (kept(o + 16, 1) && kept(o + 18, 1)) std::copy_n(saved + o + 78, 4, p + o + 78); else w32(o + 78, int32_t(int64_t(0x7FFFFF) * b[16] / (tab(b[18]) * 127)));
    }
}

bool partUsed(const uint8_t* p) { return int8_t(p[0]) >= 0 && int8_t(p[1]) >= 0 && p[1] < kPatches; }
int partBank(const uint8_t* p) { return kExpToBank[(p[4] >> 6) * 4 % 12 + (p[0] & 3)]; }
void setPartPatch(uint8_t* p, int bank, int patch) {
    if (patch < 0) { p[0] = p[1] = 0xFF; return; }
    const int e = bankToExp(std::clamp(bank, 0, 11));
    p[0] = uint8_t(e & 3); p[1] = uint8_t(std::min(patch, kPatches - 1)); p[4] = uint8_t((p[4] & 0x3F) | (e >> 2) << 6);
}
int partPlayMode(const uint8_t* p) { const int m = (p[4] >> 4) & 3; return m ? m : 1; }
int partVoiceMode(const uint8_t* p) { return std::max(0, ((p[4] >> 2) & 3) - 1); }
int partKeyPriority(const uint8_t* p) { return std::min(p[4] & 3, 2); }
void setPartModes(uint8_t* p, int play, int voice, int prio) { p[4] = uint8_t((p[4] & 0xC0) | (play & 3) << 4 | ((voice + 1) & 3) << 2 | (prio & 3)); }

std::string getName(const uint8_t* p, int len) {
    std::string s;
    for (int i = 0; i < len && p[i]; ++i) s += (p[i] >= 32 && p[i] < 127) ? char(p[i]) : ' ';
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}
void setName(uint8_t* p, const std::string& s, int len) {
    // names are NUL terminated: 15 characters in 16 bytes (8 of 8 for wave sequences)
    const int n = len == 8 ? 8 : len - 1;
    for (int i = 0; i < len; ++i) p[i] = i < n && i < int(s.size()) && s[size_t(i)] >= 32 && s[size_t(i)] < 127 ? uint8_t(s[size_t(i)]) : 0;
}

// ---- effects
void decodeFx(const uint8_t* b, FxConfig& c) {
    c.series = b[0] >> 7; c.mix3 = std::min(b[2] & 15, 11); c.mix4 = std::min(b[2] >> 4, 11);
    c.mod3 = std::min(b[3] & 15, 14); c.mod4 = std::min(b[3] >> 4, 14);
    c.amt3 = (b[4] & 15) | (b[0] & 0x40 ? -16 : 0); c.amt4 = (b[4] >> 4) | (b[1] & 0x40 ? -16 : 0);
    for (int f = 0; f < 2; ++f) {
        const uint8_t* d = b + 5 + 8 * f;
        int t = (b[f] & 63) - 2;
        if ((b[1] >> 7) && t == 0 && (d[0] & 15)) t = 47 + (d[0] & 15);
        auto& s = c.fx[f]; s = {}; s.type = t < 0 || t > 55 ? 0 : t;
        const auto& g = kFxGroups[size_t(kFxTypes[size_t(s.type)].group)];
        for (int i = 0; i < g.numBits; ++i) {
            const auto& q = g.bits[i]; if (q.index < 0) continue;
            const int n = std::abs(q.len); int v = (d[q.byte] >> q.bit) & ((1 << n) - 1);
            if (q.len < 0 && (v >> (n - 1))) v -= 1 << n;
            s.p[size_t(q.index)] |= v * (1 << q.shift);
        }
        for (int i = 0; i < g.numParams; ++i) s.p[size_t(i)] = std::clamp(s.p[size_t(i)], int(g.params[i].lo), int(g.params[i].hi));
    }
}
void encodeFx(const FxConfig& c, uint8_t* b) {
    const bool ext = c.fx[0].type >= 48 || c.fx[1].type >= 48;
    b[0] = uint8_t((c.series ? 0x80 : 0) | (c.amt3 < 0 ? 0x40 : 0)); b[1] = uint8_t(((b[1] & 0x80) || ext ? 0x80 : 0) | (c.amt4 < 0 ? 0x40 : 0));
    b[2] = uint8_t((c.mix3 & 15) | (c.mix4 & 15) << 4); b[3] = uint8_t((c.mod3 & 15) | (c.mod4 & 15) << 4); b[4] = uint8_t((c.amt3 & 15) | (c.amt4 & 15) << 4);
    for (int f = 0; f < 2; ++f) {
        uint8_t* d = b + 5 + 8 * f; const auto& s = c.fx[f];
        b[f] = uint8_t(b[f] | ((s.type >= 48 ? 0 : s.type) + 2));
        if (s.type >= 48) d[0] = uint8_t((d[0] & 0xF0) | (s.type - 47)); else if (s.type == 0) d[0] &= 0xF0;
        const auto& g = kFxGroups[size_t(kFxTypes[size_t(s.type)].group)];
        for (int i = 0; i < g.numBits; ++i) {
            const auto& q = g.bits[i]; if (q.index < 0) continue;
            const int m = (1 << std::abs(q.len)) - 1;
            d[q.byte] = uint8_t((d[q.byte] & ~(m << q.bit)) | ((s.p[size_t(q.index)] >> q.shift) & m) << q.bit);
        }
    }
}
void setFxType(FxSlot& s, int type) {
    s.type = std::clamp(type, 0, 55); s.p = {};
    for (int i = 0; i < kFxGroups[size_t(kFxTypes[size_t(s.type)].group)].numParams; ++i) s.p[size_t(i)] = kFxTypes[size_t(s.type)].defaults[size_t(i)];
}

// ---- wave sequences
static const uint8_t* stepPtr(const uint8_t* ws, int i) { return ws + 512 + 16 * i; }
void SeqIndex::rebuild(const uint8_t* ws) {
    int n = 0;
    std::array<bool, kSteps> seen{};
    for (int s = 0; s < kSeqs; ++s) {
        first[size_t(s)] = uint16_t(n);
        int step = u16(ws + 16 * s);
        while (step > 0 && step < kSteps && n < kSteps && !seen[size_t(step)] && n - first[size_t(s)] < 255) { seen[size_t(step)] = true; order[size_t(n++)] = uint16_t(step); step = u16(stepPtr(ws, step)); }
        count[size_t(s)] = uint16_t(n - first[size_t(s)]);
    }
}
SeqHeader readSeqHeader(const uint8_t* ws, int s) {
    const uint8_t* q = ws + 16 * s;
    return { q[4], q[5], q[6] & 127, q[7], std::min(q[8] & 127, 12), int8_t(q[9]), (q[6] & 128) != 0 };
}
SeqStep readStep(const uint8_t* ws, int i) {
    const uint8_t* q = stepPtr(ws, i); SeqStep s;
    s.wave = q[7] + (q[6] & 1 ? 256 : 0); s.coarse = int8_t(q[8]);
    if (s.coarse >= 48) { s.coarse -= 72; s.wave += 365; }
    s.fine = int8_t(q[9]); s.xfade = std::min(u16(q + 10), 998); s.duration = std::clamp(u16(q + 12), 1, kGate); s.level = std::min<int>(q[14], 99); s.threshold = q[15];
    return s;
}
Sequence readSequence(const uint8_t* ws, int seq) {
    SeqIndex ix; ix.rebuild(ws); Sequence r; r.name = getName(ws + 8528 + 8 * seq, 8);
    for (int i = 0; i < ix.count[size_t(seq)]; ++i) r.steps.push_back(readStep(ws, ix.order[size_t(ix.first[size_t(seq)] + i)]));
    const auto h = readSeqHeader(ws, seq);
    r.loopStart = h.loopStart; r.loopEnd = h.loopEnd; r.loopCount = h.loopCount; r.backForth = h.backForth; r.startStep = h.startStep; r.modSrc = h.modSrc; r.modAmt = h.modAmt; r.sourceFlag = ws[16 * seq + 8] & 128;
    return r;
}
void seqThresholds(Sequence& q) {
    const int n = int(q.steps.size()), st = std::clamp(q.startStep, 0, std::max(0, n - 1)), f = q.modAmt ? 8192 / std::abs(q.modAmt) : 0;
    for (int i = 0; i < n; ++i) q.steps[size_t(i)].threshold = f ? std::min(127, std::abs(i - st) * f / (i > st ? n - st : std::max(1, st))) : 127;
}
int seqStartStep(const uint8_t* h, const uint8_t* ws, const uint16_t* order, int count, float source) {
    const int amount = int8_t(h[9]); int k = std::clamp<int>(h[7], 0, std::max(0, count - 1)); if (!amount) return k;
    const int dir = (amount > 0) == (source >= 0) ? 1 : -1, v = int(std::min(1.0f, std::abs(source)) * 127 + 0.001f);
    while (k + dir >= 0 && k + dir < count && stepPtr(ws, order[k + dir])[15] <= v) k += dir;
    return k;
}
int countSteps(const uint8_t* ws) { SeqIndex ix; ix.rebuild(ws); int n = 0; for (auto c : ix.count) n += c; return n; }
bool writeSequence(uint8_t* ws, int seq, const Sequence& in) {
    std::vector<Sequence> all; int total = 0;
    for (int s = 0; s < kSeqs; ++s) { all.push_back(s == seq ? in : readSequence(ws, s)); if (all.back().steps.size() > 255) return false; total += int(all.back().steps.size()); }
    if (total > kSteps - 1) return false;
    std::memset(ws, 0, 512 + 16 * kSteps);
    int next = 1;
    for (int s = 0; s < kSeqs; ++s) {
        auto& q = all[size_t(s)]; if (s == seq) seqThresholds(q); uint8_t* h = ws + 16 * s; const int n = int(q.steps.size()), first = n ? next : 0;
        const int last = std::max(0, n - 1), ls = std::clamp(q.loopStart, 0, last), le = std::clamp(q.loopEnd, ls, last), st = std::clamp(q.startStep, 0, last);
        w16(h, first); w16(h + 2, n ? first + std::max(0, st - 1) : 0); h[4] = uint8_t(ls); h[5] = uint8_t(le);
        h[6] = uint8_t(std::clamp(q.loopCount, 0, 127) | (q.backForth ? 128 : 0)); h[7] = uint8_t(st); h[8] = uint8_t(q.modSrc | (q.sourceFlag ? 128 : 0)); h[9] = uint8_t(q.modAmt);
        int time = 0, startTime = 0;
        for (int i = 0; i < n; ++i) {
            const auto& t = q.steps[size_t(i)]; uint8_t* d = ws + 512 + 16 * next;
            if (i == st) startTime = time;
            time += t.duration;
            int wave = std::clamp(t.wave, kFirstWave, 515), coarse = std::clamp(t.coarse, -24, 24);
            if (wave > kLastOriginalWave) { wave -= 365; coarse += 72; }
            w16(d, i + 1 < n ? next + 1 : 0); w16(d + 2, i ? next - 1 : 0); w16(d + 4, i == le && n > 1 ? first + ls : i == ls ? 0xFFFE : 0xFFFF);
            d[6] = uint8_t(0x80 | (wave >> 8)); d[7] = uint8_t(wave); d[8] = uint8_t(coarse); d[9] = uint8_t(std::clamp(t.fine, -99, 99));
            w16(d + 10, std::clamp(t.xfade, 0, 998)); w16(d + 12, std::clamp(t.duration, 1, kGate)); d[14] = uint8_t(std::clamp(t.level, 0, 99)); d[15] = uint8_t(std::clamp(t.threshold, 0, 127));
            ++next;
        }
        if (n) time += std::clamp(q.steps.back().xfade, 0, 998) / 2;                                // crossfades are centred on the step boundaries
        w16(h + 10, time * q.modAmt / 127); w16(h + 12, startTime); w16(h + 14, time);
        setName(ws + 8528 + 8 * s, q.name, 8);
    }
    return true;
}

// ---- init programs
void initPatch(uint8_t* p) {
    std::memset(p, 0, kPatchSize); setName(p, "INIT PATCH");
    for (int i = 66; i <= 75; ++i) p[i] = 127;
    p[86] = 0;
    for (int w = 0; w < 4; ++w) {
        uint8_t* b = waveBlock(p, w); auto set = [&](int f, int v) { setRaw(b, kWaveFields[size_t(f)], v); };
        setPatchWaveNumber(p, w, kFirstWave); set(wf::Slope, 50); set(wf::Lfo1Rate, 60); set(wf::Lfo2Rate, 60); set(wf::PwRange, -1);
        set(wf::AegLevel0, 99); set(wf::AegLevel1, 99); set(wf::AegLevel2, 99); set(wf::AegLevel3, 99); set(wf::AegRate4, 20);
        set(wf::EgLevel1, 99); set(wf::EgLevel2, 99); set(wf::EgLevel3, 99); set(wf::EgRate4, 20);
        set(wf::Cutoff, 99); set(wf::Level, 99); set(wf::Output, 3); set(wf::VelAegA, 40);
        for (int f : { int(wf::S1Pitch), int(wf::S2Pitch), int(wf::S1Filter), int(wf::S2Filter), int(wf::S1Amp), int(wf::S2Amp) }) set(f, 4);
    }
    refreshDerived(p);
}
void initPerformance(uint8_t* p) {
    std::memset(p, 0, kPerfSize); setName(p, "INIT PERF");
    FxConfig c; encodeFx(c, p + kFxOffset);
    for (int i = 0; i < 8; ++i) {
        uint8_t* b = partBlock(p, i); b[2] = 99; b[3] = 50; b[6] = 127; b[7] = 1; b[8] = 127; b[14] = 0xFF; b[15] = 1; setPartModes(b, 1, 0, 2); setPartPatch(b, 0, i ? -1 : 0);
    }
}
void initWsBlock(uint8_t* ws) {
    std::memset(ws, 0, kWsBlockSize);
    for (int s = 0; s < kSeqs; ++s) { char n[9]; std::snprintf(n, sizeof n, "WS %d", s); setName(ws + 8528 + 8 * s, n, 8); }
}
void Library::initBank(int b) {
    auto& k = bank[b]; k.present = k.demo = false;
    for (auto& p : k.perf) { initPerformance(p); for (int i = 0; i < 1; ++i) setPartPatch(partBlock(p, i), b, 0); }
    for (auto& p : k.patch) initPatch(p);
    initWsBlock(k.ws); k.index.rebuild(k.ws);
}
Library::Library() {
    for (int b = 0; b < kNumBanks; ++b) initBank(b);
    for (int s = 0; s < 16; ++s) {
        uint8_t* m = multiset + s * kMultisetSize; m[0] = 0; FxConfig c; encodeFx(c, m + 1);
        for (int ch = 0; ch < 16; ++ch) { uint8_t* e = m + 22 + 4 * ch; e[0] = ch < 8; e[1] = 0; e[2] = uint8_t(ch); e[3] = 99; }
    }
}

// ---- text
std::string waveName(int n) {
    if (n < kFirstWave) return "*" + std::to_string(n);
    return n - kFirstWave < kNumWaveNames ? kWaveNames[size_t(n - kFirstWave)] : "WAVE " + std::to_string(n);
}
std::string formatValue(Disp d, int v) {
    char b[32]; auto pick = [v](const auto& t) { return std::string(v >= 0 && v < int(std::size(t)) ? t[size_t(v)] : "?"); };
    switch (d) {
        case Disp::Num: return std::to_string(v);
        case Disp::Signed: case Disp::Mix: case Disp::MixY: std::snprintf(b, sizeof b, "%+d", d == Disp::Mix ? v - 127 : d == Disp::MixY ? 127 - v : v); return b;
        case Disp::OnOff: return v ? "ON" : "OFF";
        case Disp::ModSrc: return pick(kModSrcNames);
        case Disp::LfoShape: v &= 127; return pick(kLfoShapeNames);
        case Disp::Loop: return pick(kLoopNames);
        case Disp::Repeats: return v == 0 ? "OFF" : v == 127 ? "INF" : std::to_string(v);
        case Disp::Note: std::snprintf(b, sizeof b, "%s%d", kNoteNames[v % 12], v / 12 - 1); return b;
        case Disp::RootKey: return pick(kNoteNames);
        case Disp::Bank: return pick(kBankNames);
        case Disp::Wave: return waveName(v);
        case Disp::FxBus: { static const char* n[] = { "BUS-B", "BUS-C", "C+D", "BUS-D", "ALL", "PATCH" }; if (v <= 0) return "BUS-A"; if (v >= 100) return n[std::min(v - 100, 5)]; std::snprintf(b, sizeof b, "%d/%d", 100 - v, v); return b; }
        case Disp::Scale: return pick(kScaleNames);
        case Disp::PwRange: { static const char* n[] = { "GLOBAL", "OFF", "SEMITONE", "WHOLETONE", "MINOR 3RD", "MAJOR 3RD", "PERFECT 4TH", "FLAT 5TH", "PERFECT 5TH", "MINOR 6TH", "MAJOR 6TH", "DOMINANT 7TH", "MAJOR 7TH", "OCTAVE" }; return n[std::clamp(v + 1, 0, 13)]; }
        case Disp::Slope: std::snprintf(b, sizeof b, "%+.2f", v / 50.0); return b;
        case Disp::PlayMode: return v == 1 ? "LOCAL" : v == 2 ? "MIDI" : "BOTH";
        case Disp::VoiceMode: return v == 0 ? "POLYPHONIC" : v == 1 ? "UNI RETRIG" : "UNI LEGATO";
        case Disp::KeyPrio: return v == 0 ? "LOW" : v == 1 ? "HIGH" : "LAST";
        case Disp::RampTime: return v >= 100 ? "ON" : std::to_string(v);
        case Disp::NumWaves: return v == 0 ? "1 OSC" : v == 1 ? "2 OSC" : "4 OSC";
    }
    return {};
}
std::string formatFx(const FxParam& p, int v) {
    char b[32];
    auto hz = [&](float f) { if (f >= 1000) std::snprintf(b, sizeof b, "%gkHz", f / 1000); else std::snprintf(b, sizeof b, "%gHz", f); return std::string(b); };
    switch (p.kind) {
        case FxKind::Int: std::snprintf(b, sizeof b, p.lo < 0 ? "%+d" : "%d", v); return b;
        case FxKind::Mix100: if (v <= 0) return "DRY"; if (v >= 100) return "WET"; std::snprintf(b, sizeof b, "%d/%d", 100 - v, v); return b;
        case FxKind::MixSmall: if (v <= 1) return "DRY"; if (v >= 11) return "WET"; std::snprintf(b, sizeof b, "%d/%d", 11 - v, v - 1); return b;
        case FxKind::PhaseMix: if (v == 0) return "DRY"; if (std::abs(v) == 10) return v < 0 ? "-WET" : "WET"; std::snprintf(b, sizeof b, "%s%d/%d", v < 0 ? "-" : "", 10 - std::abs(v), std::abs(v)); return b;
        case FxKind::ModSrc: return kFxModNames[std::clamp(v, 0, 14)];
        case FxKind::Factor: return kFactorNames[size_t(std::clamp(v, 0, 42))];
        case FxKind::Bus: return std::string("BUS-") + char('A' + std::clamp(v, 0, 3));
        case FxKind::Control: { static const char* n[] = { "NORMAL", "BUS A+B", "BUS C+D", "BUS A/B/C/D" }; return n[std::clamp(v, 0, 3)]; }
        case FxKind::OnOff: return v ? "ENABLE" : "DISABLE";
        case FxKind::LfoRate: if (v <= 0) return "FIXED"; return hz(kFxLfoHz[size_t(std::min(v, 100) - 1)]);
        case FxKind::LfoShape: if (v < 0) std::snprintf(b, sizeof b, "TRI%+d", -v - 11); else std::snprintf(b, sizeof b, "SIN%+d", v - 10); return b;
        case FxKind::Split: return hz(kSplitHz[size_t(std::clamp(v, 0, 18))]);
        case FxKind::Freq: return hz(kEqHz[size_t(std::clamp(v, 0, 29))]);
    }
    return {};
}
}
