#include "Engine.h"
#include <algorithm>
#include <cmath>
namespace ws {
static constexpr double kPi = 3.14159265358979;
static constexpr int kTaps = 8, kPhasesI = 4096;

Engine::Engine() {
    // Filter: four sections y = k (x + x1) - p y1 with k = (1 + p) / 2, the form Lemus read out of the coefficient ROMs of the
    // Korg M1's VDF chips. The cutoff scale (Calibration) is not known for the DF88.
    for (int i = 0; i <= 4096; ++i) { const double hz = 20 * std::pow(15600.0 / 20, i / 4096.0), t = std::tan(kPi * std::min(hz, 15500.0) / kEngineRate); poleTab[size_t(i)] = float((t - 1) / (t + 1)); }
    // 8 taps and 4096 phases, as in the ROM kernel of the Korg M1's TG II, the only chip of this family that has been read out. The curve is a cosine
    // series fitted to that kernel's published response: -1.5 dB at 6 kHz, -2.8 at 12.5, -10.5 at 15.6, then steeply down, and zero at both ends. The TG88's own is unknown.
    static constexpr double series[8] = { 1.83855, 1.76292, 1.65475, 0.59662, -0.03206, 0.02294, -0.02004, 0.01695 };
    interp.resize(size_t((kPhasesI + 1) * kTaps));
    for (int p = 0; p <= kPhasesI; ++p) {
        double sum = 0; const double f = double(p) / kPhasesI;
        for (int k = 0; k < kTaps; ++k) { const double x = (k - 3 - f) / 4; double s = 0; for (int m = 1; m <= 8; ++m) s += series[m - 1] * (std::cos(kPi * m * x) - (m & 1 ? -1 : 1)); interp[size_t(p * kTaps + k)] = float(s); sum += s; }
        for (int k = 0; k < kTaps; ++k) interp[size_t(p * kTaps + k)] /= float(sum);
    }
    for (auto& s : slot) initPerformance(s.perf);
}
void Engine::reset() { rng = 0x5555; for (auto& x : group) x.on = false; chip = {}; const auto ch = channel; for (size_t i = 0; i < 16; ++i) { channel[i] = {}; channel[i].jx = ch[i].jx; channel[i].jy = ch[i].jy; } fx.reset(); fxSwitch = fxToggle = true; loadFx(); if (chipFx) chipFx->settle(); }
void Engine::setLibrary(Library* l) { lib = l; if (lib && g.midiMode >= MidiMode::Multi) { loadMultiset(); loadFx(); } }
void Engine::setWaves(const WaveSet* w) { waves = w; for (auto& x : group) x.on = false; chip = {}; }
void Engine::setGlobals(const Globals& n) {
    if (n == g) return;
    const bool mode = n.midiMode != g.midiMode || n.multiset != g.multiset || n.model != g.model; g = n;
    if (mode) {
        allNotesOff(false);
        if (g.midiMode >= MidiMode::Multi && lib) loadMultiset(); else { slot[0].on = true; slot[0].level = 1; }
        loadFx();
    }
}
void Engine::loadMultiset() {
    const uint8_t* m = lib->multiset + g.multiset * kMultisetSize; fxChannel = m[0] & 15;
    static const int wire[4] = { 0, 1, 10, 11 };
    for (int c = 0; c < 16; ++c) { const uint8_t* e = m + 22 + 4 * c; auto& s = slot[size_t(c)]; s.on = e[0] != 0; s.level = float(std::min<int>(e[3], 99)) / 99; s.bank = e[1] < 4 ? wire[e[1]] : std::min<int>(e[1] - 2, 9); s.num = std::min<int>(e[2], kPerfs - 1); std::copy_n(lib->bank[s.bank].perf[s.num], kPerfSize, s.perf); }
}
void Engine::loadFx() {
    FxConfig c; decodeFx(g.midiMode >= MidiMode::Multi && lib ? lib->multiset + g.multiset * kMultisetSize + 1 : slot[0].perf + kFxOffset, c);
    if (!modelInfo(g.model).extendedFx) for (auto& f : c.fx) if (f.type >= 48) f = {};
    fx.set(c);
    if (chipFx) { uint8_t b[kFxBlockSize]; std::copy_n(g.midiMode >= MidiMode::Multi && lib ? lib->multiset + g.multiset * kMultisetSize + 1 : slot[0].perf + kFxOffset, kFxBlockSize, b); encodeFx(c, b); chipFx->load(b); }
}
void Engine::selectPerformance(int bank, int num, int ch) {
    if (!lib) return;
    auto& s = slot[size_t(ch)]; s.bank = std::clamp(bank, 0, kNumBanks - 1); s.num = std::clamp(num, 0, kPerfs - 1); std::copy_n(lib->bank[s.bank].perf[s.num], kPerfSize, s.perf);
    if (ch == 0) loadFx();
}
void Engine::setPerformanceBuffer(const uint8_t* p) { std::copy_n(p, kPerfSize, slot[0].perf); loadFx(); }
void Engine::setPatchBuffer(int b, int n, const uint8_t* p) { editBank = b; editNum = n; if (p) std::copy_n(p, kPatchSize, editPatch); if (b >= 0) patchChanged(b, n); }
const uint8_t* Engine::patchData(int b, int n) const { return b == editBank && n == editNum ? editPatch : lib->bank[b].patch[n]; }
void Engine::patchChanged(int b, int n) { if (lib) for (auto& x : group) if (x.on && x.patchBank == b && x.patchNum == n) { const auto old = x.p; decode(patchData(b, n), x.p); x.p.num = old.num; x.p.bank = old.bank; x.p.g[pf::NumWaves] = old.g[pf::NumWaves]; } }
void Engine::decode(const uint8_t* p, Params& o) const {
    for (size_t i = 0; i < pf::Count; ++i) o.g[i] = int16_t(std::clamp(getRaw(p, kPatchFields[i]), kPatchFields[i].lo, kPatchFields[i].hi));
    for (int w = 0; w < 4; ++w) { const uint8_t* b = waveBlock(p, w); for (size_t i = 0; i < wf::Count; ++i) o.w[size_t(w)][i] = int16_t(std::clamp(getRaw(b, kWaveFields[i]), kWaveFields[i].lo, kWaveFields[i].hi)); o.num[size_t(w)] = int16_t(patchWaveNumber(p, w)); o.bank[size_t(w)] = int16_t(patchWaveBank(p, w)); }
    for (size_t i = 0; i < 7; ++i) o.mixTicks[i] = uint16_t(p[20 + 2 * i] << 8 | p[21 + 2 * i]);      // times and slopes, not the rates and amounts next to them: the OS uses what was stored with the patch
    auto s32 = [&](int a) { return float(int32_t(uint32_t(p[a]) << 24 | uint32_t(p[a + 1]) << 16 | uint32_t(p[a + 2]) << 8 | p[a + 3])); };
    for (int i = 0; i < 4; ++i) { o.mixStep[size_t(i)] = { s32(34 + 4 * i) / 4294967296.0f, s32(50 + 4 * i) / 4294967296.0f }; const int b = int(waveBlock(p, i) - p); o.lfoStep[size_t(i)] = { s32(b + 74) / 65536, s32(b + 78) / 65536 }; }
    if (o.g[pf::NumWaves] == 1) { o.w[1] = o.w[2]; o.num[1] = o.num[2]; o.bank[1] = o.bank[2]; o.lfoStep[1] = o.lfoStep[2]; }   // two oscillators: waves A and C
}

// ---------------------------------------------------------------------------------------------- MIDI
int Engine::route(int ch) const { return g.midiMode == MidiMode::Omni ? 0 : g.midiMode == MidiMode::Poly ? (ch == g.basicChannel ? 0 : -1) : ch; }
void Engine::setJoystick(float x, float y) { for (auto& c : channel) { c.jx = x; c.jy = y; } }
void Engine::midi(uint8_t st, uint8_t d1, uint8_t d2) {
    const int c = route(st & 15); if (c < 0) return;
    auto& ch = channel[size_t(c)]; d1 &= 127; d2 &= 127;
    switch (st & 0xF0) {
        case 0x90: if (d2) { noteOn(c, d1, d2); break; } [[fallthrough]];
        case 0x80: noteOff(c, d1); break;
        case 0xA0: ch.poly[d1] = float(d2) / 127; break;
        case 0xD0: ch.at = float(d1) / 127; break;
        case 0xE0: ch.bend = float((d2 << 7 | d1) - 8192) / 8192; break;
        case 0xC0: if (g.midiMode < MidiMode::Multi) {
                // CC32 selects a pair of banks: 0 RAM1/2, 1 ROM/CARD, 2 RAM3; the SR adds its further ROM banks above that
                static const int pair[6][2] = { { 0, 1 }, { 10, 11 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 8, 9 } };
                const int b = pair[std::clamp(ch.bankLsb, 0, 5)][d1 >= 50 ? 1 : 0]; if (d1 < 100) { selectPerformance(b, d1 % 50, 0); ++pcCount; }
            } else if (d1 < 100) selectPerformance(d1 >= 50 ? 1 : 0, d1 % 50, c);
            break;
        case 0xB0: {
            const float v = float(d2) / 127;
            if (d1 == g.midi1Cc) ch.midi1 = v;
            if (d1 == g.midi2Cc) ch.midi2 = v;
            switch (d1) {
                case 1: ch.wheel = v; break;
                case 4: ch.pedal = v; break;
                case 7: ch.volume = v; break;
                case 12: { const bool s = d2 >= 64; if (s && !fxSwitch) fxToggle = !fxToggle; fxSwitch = s; break; }
                case 16: for (auto& x : channel) if (&x == &ch || g.midiMode < MidiMode::Multi) x.jx = std::clamp((float(d2) - 64) / 63, -1.0f, 1.0f); break;
                case 17: for (auto& x : channel) if (&x == &ch || g.midiMode < MidiMode::Multi) x.jy = -std::clamp((float(d2) - 64) / 63, -1.0f, 1.0f); break;   // high values lead to wave D in the firmware
                case 32: ch.bankLsb = d2; break;
                case 64: ch.sustain = d2 >= 64; if (!ch.sustain) for (auto& x : group) if (x.on && x.ch == c && !x.held && !x.released && x.offDelay < 0) releaseGroup(x); break;
                case 120: allNotesOff(true); break;
                case 121: ch.wheel = ch.at = ch.bend = ch.pedal = ch.midi1 = ch.midi2 = 0; ch.sustain = false; break;
                case 123: for (auto& x : group) if (x.on && x.ch == c) { x.held = false; releaseGroup(x); } ch.held.fill(0); break;
                default: break;
            }
            break;
        }
        default: break;
    }
}
float Engine::velocity(int v) const {
    const float x = float(v) / 127; static const float e[8] = { 0.4f, 0.6f, 0.8f, 1.0f, 1.3f, 1.7f, 2.2f, 3.0f }; return std::pow(x, e[std::clamp(g.velocityCurve, 0, 7)]);
}
void Engine::allNotesOff(bool hard) { for (auto& c : channel) { c.held.fill(0); c.sustain = false; } for (auto& x : group) if (x.on) { x.held = false; if (hard) killGroup(x); else releaseGroup(x); } }
void Engine::noteOn(int c, int note, int vel) {
    auto& ch = channel[size_t(c)]; const int s = g.midiMode >= MidiMode::Multi ? c : 0; if (!slot[size_t(s)].on || !lib || !waves) return;
    ch.held[size_t(note)] = uint8_t(vel); ch.order[size_t(note)] = ++clock; ch.poly[size_t(note)] = 0; lastVel = float(vel) / 127; startNote(s, c, note, vel);
}
int Engine::pickHeld(const uint8_t* part, int c) const {
    const auto& ch = chan(c); const int pr = partKeyPriority(part); int best = -1;
    for (int n = part[5]; n <= std::min<int>(part[6], 127); ++n) {
        const int v = ch.held[size_t(n)]; if (!v || v < part[7] || v > part[8]) continue;
        if (best < 0 || pr == 1 || (pr == 2 && ch.order[size_t(n)] > ch.order[size_t(best)])) best = n;
    }
    return best;
}
void Engine::startNote(int si, int c, int note, int vel) {
    const uint8_t* perf = slot[size_t(si)].perf;
    for (int p = 0; p < 8; ++p) {
        const uint8_t* b = partBlock(perf, p); if (!partUsed(b) || !(partPlayMode(b) & 1) || (soloPart >= 0 && soloPart != p)) continue;
        if (note < b[5] || note > b[6] || vel < b[7] || vel > b[8]) continue;
        const int bank = partBank(b); if (!((modelInfo(g.model).bankMask >> bank) & 1)) continue;
        const int mode = g.midiMode == MidiMode::Mono ? std::max(1, partVoiceMode(b)) : partVoiceMode(b);
        if (mode) {
            if (pickHeld(b, c) != note) continue;
            Group* cur = nullptr; for (auto& x : group) if (x.on && !x.dying && x.slotIx == si && x.part == p && x.ch == c && x.held) cur = &x;
            if (cur && mode == 2) { cur->note = note; continue; }
            for (auto& x : group) if (x.on && !x.dying && x.slotIx == si && x.part == p && x.ch == c) killGroup(x);
        }
        startPart(si, p, c, note, vel);
    }
}
void Engine::noteOff(int c, int note) {
    auto& ch = channel[size_t(c)]; if (!ch.held[size_t(note)]) return;
    const int s = g.midiMode >= MidiMode::Multi ? c : 0; ch.held[size_t(note)] = 0; monoRelease(s, c, note);
    for (auto& x : group) if (x.on && !x.dying && x.ch == c && x.note == note && x.held) {
        x.held = false; const uint8_t* b = partBlock(slot[size_t(x.slotIx)].perf, x.part);
        if (ch.sustain && b[15]) { for (auto& v : chip) if (v.group == index(x)) v.pedal = true; continue; }
        const float d = float(getRaw(b, kPartFields[ppf::Delay])) * 0.001f; if (d > 0) x.offDelay = d; else releaseGroup(x);
    }
}
void Engine::monoRelease(int si, int c, int note) {
    const uint8_t* perf = slot[size_t(si)].perf;
    for (int p = 0; p < 8; ++p) {
        const uint8_t* b = partBlock(perf, p); if (!partUsed(b)) continue; const int mode = g.midiMode == MidiMode::Mono ? std::max(1, partVoiceMode(b)) : partVoiceMode(b); if (!mode) continue;
        for (auto& x : group) if (x.on && !x.dying && x.slotIx == si && x.part == p && x.ch == c && x.note == note && x.held) {
            const int n = pickHeld(b, c); if (n < 0) break;
            if (mode == 2) x.note = n; else { killGroup(x); startPart(si, p, c, n, channel[size_t(c)].held[size_t(n)]); }
            break;
        }
    }
}

// ---------------------------------------------------------------------------------------------- voices
void Engine::killGroup(Group& x) { x.dying = true; for (int w = 0; w < 4; ++w) endVoice(x, w); }
// The operating system keeps its 32 voices in two queues. A released voice goes to the end of the free queue at once, while it still fades, and a new
// note takes the head of it: what was released longest ago is cut first. With no free voice it takes the oldest one that only the pedal holds, then the oldest.
void Engine::freeVoice(Group& x, int w) { for (auto& c : chip) if (c.active && c.group == index(x) && c.wave == w) { c.active = c.pedal = false; c.stamp = ++clock; } }
void Engine::endVoice(Group& x, int w) { freeVoice(x, w); for (auto& c : chip) if (c.group == index(x) && c.wave == w) c.group = -1; }
void Engine::takeVoice(Group& x, int w) {
    auto rank = [](const Chip& c) { return std::pair(c.active ? c.pedal ? 1 : 2 : 0, c.stamp); }; Chip* best = &chip[0]; for (auto& c : chip) if (rank(c) < rank(*best)) best = &c;
    if (best->group >= 0) { Group& o = group[size_t(best->group)]; const int ow = best->wave; o.v[ow].stolen = true; endVoice(o, ow); }
    best->stamp = ++clock; best->group = index(x); best->wave = w; best->active = true; best->pedal = false; x.v[w].hw = int(best - &chip[0]);
}
int Engine::activeVoices() const { int n = 0; for (auto& c : chip) n += c.group >= 0; return n; }
void Engine::releaseGroup(Group& x) {
    if (x.released) return;
    x.released = true; if (x.fresh) return; for (int w = 0; w < x.waves; ++w) freeVoice(x, w); if (x.waves > 1 && x.mixSeg < 0) mixSegment(x, 6);          // a mix envelope that still runs finishes first, repeats included
    for (int w = 0; w < x.waves; ++w) { auto& v = x.v[w]; const auto& q = x.p.w[size_t(w)]; for (Env* e : { &v.amp, &v.eg }) if (e->stage < 4) { e->stage = 4; e->from = e->level; e->to = e == &v.amp ? 0 : float(q[wf::EgLevel4]) / 99; e->phase = 0; e->step = e->rate[4]; } }
}
void Engine::startPart(int si, int part, int c, int note, int vel) {
    const uint8_t* b = partBlock(slot[size_t(si)].perf, part); const int bank = partBank(b), num = b[1];
    Params p; decode(patchData(bank, num), p); const int nw = 1 << p.g[pf::NumWaves];
    Group* x = nullptr; for (auto& q : group) if (!q.on) { x = &q; break; }
    if (!x) { for (auto& q : group) if (q.dying && (!x || q.kill < x->kill)) x = &q; if (!x) return; }
    *x = Group{}; x->on = x->held = true; x->ch = c; x->slotIx = si; x->part = part; x->note = note; x->vel = vel; x->age = ++clock; x->p = p; x->patchBank = bank; x->patchNum = num; x->waves = nw;
    x->delay = float(getRaw(b, kPartFields[ppf::Delay])) * 0.001f;
    if (x->delay <= 0) begin(*x);
}
void Engine::begin(Group& x) { x.fresh = false; mixSegment(x, 0); for (int w = 0; w < x.waves; ++w) startVoice(x, w); slowTick(x, 1, true); for (int w = 0; w < x.waves; ++w) fastTick(x, w, true); if (x.released) { x.released = false; releaseGroup(x); } }
// Pitch in semitones that depends on the key, relative to middle C, after the slope
float Engine::slopePitch(const Group& x, int w) const {
    const uint8_t* b = partBlock(slot[size_t(x.slotIx)].perf, x.part); const auto& q = x.p.w[size_t(w)];
    const int key = x.note + g.transpose + int8_t(b[9]); float tune = 0; const int sc = std::min<int>(b[11], 15), pc = ((key - b[12]) % 12 + 12) % 12;
    static const int8_t maj[12] = { 0, -30, 4, 15, -14, -2, -32, 2, -28, -16, 17, -12 }, mnr[12] = { 0, 33, 4, 16, -14, -2, 31, 2, 14, -16, 18, -12 };   // cents from equal temperament
    if (sc == 1) tune = x.v[w].detune; else if (sc == 2) tune = maj[pc] / 100.0f; else if (sc == 3) tune = mnr[pc] / 100.0f; else if (sc >= 4 && lib) tune = float(int8_t(lib->mtune[(sc - 4) * 12 + pc])) / 100;
    return (float(key - 60) + tune) * float(q[wf::Slope]) / 50;
}
float Engine::basePitch(const Group& x, int w) const { const uint8_t* b = partBlock(slot[size_t(x.slotIx)].perf, x.part); const auto& q = x.p.w[size_t(w)]; return 60 + float(q[wf::Coarse]) + float(q[wf::Fine]) / 100 + float(int8_t(b[10])) / 100 + g.masterTuneCents / 100; }
void Engine::setOsc(Group& x, int w, Osc& o, int num, float semis, float gain) {
    o = Osc{}; o.semis = semis; o.gain = gain;
    if (num == kInput1Wave || num == kInput2Wave) { if (modelInfo(g.model).analogIn) { o.input = num - kInput1Wave + 1; o.done = false; } return; }
    if (!modelInfo(g.model).expandedWaves && num > kLastOriginalWave) return;
    float gn = 1; const int key = 60 + int(std::floor(slopePitch(x, w) + 1e-3f)) + x.p.w[size_t(w)][wf::Coarse] + int(semis); const Sample* sm = nullptr; const Zone* z = waves->find(num, std::clamp(key, 0, 127), gn, sm);
    o.gain *= gn; if (z) { o.s = sm; o.fixed = z->fixed; o.level = z->level; o.cutoff = z->cutoff; } o.done = !z;
}
void Engine::startVoice(Group& x, int w) {
    auto& v = x.v[w]; v = Voice{}; const auto& q = x.p.w[size_t(w)];
    if (partBlock(slot[size_t(x.slotIx)].perf, x.part)[3] == 105 && !q[wf::Output] && !(x.waves == 2 && w == 0) && !(x.waves == 4 && w == 3)) return;   // bus PATCH, but the wave goes to no bus: the hardware spends no voice on it
    v.on = true; takeVoice(x, w); const int first = v.hw;
    startEnv(v.amp, q, true, x); startEnv(v.eg, q, false, x);
    if (partBlock(slot[size_t(x.slotIx)].perf, x.part)[11] == 1) v.detune = float(nextRandom() < 0 ? int(rng & 7) - 8 : int(rng & 7)) / 128;       // random pitch scale: a new value for every voice
    for (int l = 0; l < 2; ++l) {
        const auto s = size_t(l ? wf::Lfo2Rate : wf::Lfo1Rate); auto& o = v.lfo[l]; const bool sync = q[s + 4] & 128; const Chip& c = chip[size_t(v.hw)];                      // without key sync the phase goes on from the last note that this hardware voice played
        o.phase = sync ? 0 : c.phase[l]; o.rnd = c.rnd[l]; o.delay = q[s + 2] ? ticks(q[s + 2]) : 0; o.fade = q[s + 3] ? ticks(q[s + 3]) : o.delay ? 1 : 0; o.inc = x.p.lfoStep[size_t(w)][size_t(l)]; o.depth = o.fade ? 0 : o.inc;
    }
    { const int a = q[wf::VelPegA]; const int k = (16383 - std::abs(a) * (a < 0 ? x.vel : 127 - x.vel)) >> 8; v.rampAmt = float((q[wf::PegAmt] * k) >> 2) / 128; v.rampStep = q[wf::PegRate] >= 100 ? 0 : q[wf::PegRate] == 0 ? 65535 : law::envStep(q[wf::PegRate]); }
    const int num = x.p.num[size_t(w)];
    if (num < kFirstWave) {
        const int bank = x.p.bank[size_t(w)]; v.isSeq = true; v.seqBank = bank; v.seq = num; const auto& bk = lib->bank[bank]; const int count = bk.index.count[size_t(num)];
        if (!count || !((modelInfo(g.model).bankMask >> bank) & 1)) { v.seqEnd = true; return; }
        if (bk.ws[16 * num + 8] & 128) { takeVoice(x, w); v.hw = first; }                                          // set when any step crossfades
        v.dynamic = readSeqHeader(bk.ws, num).modSrc > 3; float s[13]; sources(x, v, s); startStep(x, w, seqStepFromMod(v, s), 0);
    } else setOsc(x, w, v.osc, num, 0, 1);
}
int Engine::seqStepFromMod(const Voice& v, const float* s) const { const auto& b = lib->bank[v.seqBank]; const uint8_t* h = b.ws + 16 * v.seq; return seqStartStep(h, b.ws, &b.index.order[size_t(b.index.first[size_t(v.seq)])], b.index.count[size_t(v.seq)], s[std::min(h[8] & 127, 12)]); }
void Engine::startStep(Group& x, int w, int step, float xf) {
    auto& v = x.v[w]; const auto& bk = lib->bank[v.seqBank]; const int count = bk.index.count[size_t(v.seq)]; if (step < 0 || step >= count) { v.seqEnd = true; return; }
    if (soloStep >= 0) step = std::min(soloStep, count - 1);
    const auto st = readStep(bk.ws, bk.index.order[size_t(bk.index.first[size_t(v.seq)] + step)]);
    const float f = v.fade; v.old = v.osc; v.old.gain *= f;                                   // the third voice of a very fast crossfade is dropped
    setOsc(x, w, v.osc, st.wave, float(st.coarse) + float(st.fine) / 100, float(st.level) / 99);
    const float tick = g.seqMidiSync ? 60 / (bpm * 24) : law::kSeqMs * 0.001f, sec = xf * tick;
    v.fade = 0; v.fadeInc = 1 / std::max(1.0f, sec * kFs); if (v.oscStep < 0) v.fade = 1;       // no fade-in on the first step
    v.oscStep = v.step = step; v.stepLeft += st.duration >= kGate ? 1e9 : st.duration;
}
void Engine::tickSequence(Group& x, int w, float dt) {
    auto& v = x.v[w]; if (v.seqEnd) return; const auto& bk = lib->bank[v.seqBank]; const int count = bk.index.count[size_t(v.seq)]; if (!count || v.oscStep >= count) { v.seqEnd = true; v.osc.done = true; return; }
    const auto h = readSeqHeader(bk.ws, v.seq); auto read = [&](int i) { return readStep(bk.ws, bk.index.order[size_t(bk.index.first[size_t(v.seq)] + i)]); };
    if (soloStep >= 0) { if (v.oscStep != std::min(soloStep, count - 1)) startStep(x, w, soloStep, 1); return; }
    if (v.dynamic) { float s[13]; sources(x, v, s); const int t = seqStepFromMod(v, s); if (t != v.oscStep) startStep(x, w, t, float(read(v.oscStep).xfade)); return; }
    v.stepLeft -= double(dt) * (g.seqMidiSync ? double(bpm) * 24 / 60 : 1000.0 / double(law::kSeqMs));
    if (v.stepLeft > 1e8 && x.released) v.stepLeft = 0;                                       // GATE ends with the key
    // A crossfade is centred on the step boundary (SR Reference Guide, page 137; the stored total times agree), so the next wave starts half of it earlier.
    for (int guard = 0; !v.seqEnd && guard < 64; ++guard) {
        const int cur = v.step; const auto now = read(cur); const int xf = std::min(now.xfade, 2 * now.duration); if (v.stepLeft > 0.5 * xf) break; int next = cur + v.dir; const int ls = std::min(h.loopStart, count - 1), le = std::clamp(h.loopEnd, ls, count - 1);
        const bool more = h.loopCount == 127 || v.loops < h.loopCount;
        if (h.loopCount && more) {
            if (v.dir > 0 && cur == le) { if (h.backForth && le > ls) { v.dir = -1; next = cur - 1; } else { ++v.loops; next = ls; } }
            else if (v.dir < 0 && cur == ls) { ++v.loops; v.dir = 1; next = ls + 1; }
        } else if (v.dir < 0) { v.dir = 1; next = cur + 1; }
        if (next >= count) { v.seqEnd = true; v.old = v.osc; v.old.gain *= v.fade; v.osc = Osc{}; v.fade = 0; const float tick = g.seqMidiSync ? 60 / (bpm * 24) : law::kSeqMs * 0.001f; v.fadeInc = 1 / std::max(16.0f, float(xf) * tick * kFs); break; }
        startStep(x, w, next, float(std::min(xf, 2 * read(next).duration)));
    }
}

void Engine::sources(const Group& x, const Voice& v, float* s) const {   // 1 = 127
    const auto& c = chan(x.ch); const float at = std::max(c.at, c.poly[size_t(x.note)]); const int vel = int(std::lround(velocity(x.vel) * 127));
    s[0] = float(x.note) / 127; s[1] = float(std::clamp((x.note - 64) * 2, -128, 127)) / 127; s[2] = float(vel) / 127; s[3] = law::expoVelocity(vel); s[4] = v.lfo[0].value; s[5] = v.lfo[1].value; // the OS keeps its sources in 7 bits
    { const int a = x.p.w[size_t(&v - x.v)][wf::VelEgA], k = (65535 - 4 * std::abs(a) * (a < 0 ? vel : 127 - vel)) >> 8; s[6] = float((int(v.eg.level * 32767) >> 8) * k >> 8) / 127; }
    s[7] = at; s[8] = std::min(1.0f, at + c.wheel); s[9] = c.wheel; s[10] = c.midi1; s[11] = c.midi2; s[12] = c.pedal;
}
void Engine::startEnv(Env& e, const std::array<int16_t, wf::Count>& q, bool amp, const Group& x) {
    const auto r = size_t(amp ? wf::AegRate1 : wf::EgRate1), l = size_t(amp ? wf::AegLevel0 : wf::EgLevel0); const int vel = int(std::lround(velocity(x.vel) * 127));
    const int kv = law::modIndex(law::expoVelocity(vel), -q[amp ? wf::VelAegR : wf::VelEgR]), kk = law::modIndex(float(std::clamp((x.note - 64) * 2, -128, 127)) / 127, -q[amp ? wf::KeyAegR : wf::KeyEgR]);
    const int attack = std::clamp(q[r] + kv, 0, 99); e = Env{}; e.rate[1] = law::envStep(q[r + 1] + kk); e.rate[2] = law::envStep(q[r + 2]); e.rate[4] = law::envStep(q[r + 3] + kk); if (e.rate[4] == 0) e.rate[4] = 65535;
    e.stage = attack ? 0 : 1; e.step = attack ? law::envStep(attack) : e.rate[1]; e.from = e.level = float(q[l + size_t(e.stage)]) / 99; e.to = float(q[l + size_t(e.stage) + 1]) / 99;   // attack 0 starts at level 1
}
void Engine::nextStage(Env& e, const std::array<int16_t, wf::Count>& q, bool amp) {
    if (e.stage == 4) { e.stage = 5; e.level = e.to; return; }
    const auto l = size_t(amp ? wf::AegLevel0 : wf::EgLevel0); ++e.stage; e.phase = 0; e.from = e.level = float(q[l + size_t(e.stage)]) / 99; if (e.stage < 3) { e.to = float(q[l + size_t(e.stage) + 1]) / 99; e.step = e.rate[e.stage]; }
}
void Engine::tickEnv(Env& e, const std::array<int16_t, wf::Count>& q, bool amp) {
    if (e.stage == 3) { e.level = float(q[size_t((amp ? wf::AegLevel0 : wf::EgLevel0) + 3)]) / 99; return; } if (e.stage > 4) return;
    e.phase += e.step; if (e.phase <= 0 || e.phase >= 65536) { nextStage(e, q, amp); return; }
    const float p = e.phase / 65536, d = e.to - e.from; e.level = d >= 0 ? e.from + d * p : e.from + d * law::fall(std::floor(p * 256) / 255);
}
void Engine::tickLfo(Lfo& l, const std::array<int16_t, wf::Count>& q, int which, const float* s, int steps) {
    const auto b = size_t(which ? wf::Lfo2Rate : wf::Lfo1Rate); const float step = law::lfoStep(q[b] + law::modIndex(s[q[b + 5]], q[b + 6])) * float(steps); const int shape = q[b + 4] & 127;
    for (int i = 0; i < steps; ++i) { if (l.delay > 0) --l.delay; else if (l.fade > 0) { --l.fade; l.depth += l.inc; } }
    bool wrap = false; l.phase += shape == 3 ? -step : step; if (l.phase >= 65536) { l.phase -= 65536; wrap = true; } else if (l.phase < 0) l.phase += 65536;
    const int ph = int(l.phase / 256) & 255; float y;
    switch (shape) { case 0: y = float(((ph < 128 ? ph : 255 - ph) - 64) * 2); break; case 1: y = ph < 128 ? 127.0f : 0.0f; break; case 2: case 3: y = float(ph >> 1); break; default: if (wrap) l.rnd = float(nextRandom()); y = l.rnd; }   // square and saws are one-sided
    l.value = std::floor(y * std::clamp(std::floor(l.depth) + float(law::modIndex(s[q[b + 7]], q[b + 8])), -128.0f, 127.0f) / 128) / 127;
}
void Engine::mixSegment(Group& x, int seg) {
    const auto& p = x.p.g; static constexpr int from[7] = { 0, 1, 2, 3, 2, 1, 3 };
    if (seg == 0 && x.mixSeg == 0) x.mixLoops = p[pf::MixLoop] ? p[pf::MixRepeats] : 0;
    x.mixSeg = seg; if (seg < 0) return; const auto a = size_t(from[seg]); x.mixCount = std::max<int>(1, x.p.mixTicks[size_t(seg)]);
    x.mx = float(p[pf::MixX0 + a]) / 256; x.my = float(p[pf::MixY0 + a]) / 256;
    const auto& d = x.p.mixStep[size_t(seg == 6 ? 3 : seg < 3 ? seg : 5 - seg)]; const float dir = seg >= 3 && seg < 6 ? -1.0f : 1.0f; x.dx = dir * d[0]; x.dy = dir * d[1];
}
void Engine::tickMix(Group& x) {
    if (x.mixSeg < 0) return; x.mx += x.dx; x.my += x.dy; if (--x.mixCount > 0) return;
    int s = x.mixSeg + 1; if (s > 6) { x.mixSeg = -1; return; }
    const int loop = x.p.g[pf::MixLoop]; const bool turn = s == 3; if (turn && loop >= 1 && loop <= 3) s = loop - 1; if (loop > 3 && s == 10 - loop) s = loop - 4;   // 0>3, 1>3, 2>3; then the same to and fro
    if (turn && x.mixLoops < 127 && --x.mixLoops < 0) s = x.released ? 6 : -1;
    mixSegment(x, s);
}
// Every 42 ms: LFOs, mix, and the pitch and level that the fast task then approaches
void Engine::slowTick(Group& x, int steps, bool start) {
    const auto& pg = x.p.g; const auto& ch = chan(x.ch); float s[13];
    for (int w = 0; w < x.waves; ++w) { if (!x.v[w].on) continue; sources(x, x.v[w], s); if (start) { for (auto& l : x.v[w].lfo) l.value = 0; } else for (int l = 0; l < 2; ++l) { auto& o = x.v[w].lfo[l]; tickLfo(o, x.p.w[size_t(w)], l, s, steps); auto& c = chip[size_t(x.v[w].hw)]; if (c.group == index(x) && c.wave == w) { c.phase[l] = o.phase; c.rnd[l] = o.rnd; } } }
    if (x.waves > 1) {
        if (!start) for (int i = 0; i < steps; ++i) tickMix(x);
        sources(x, x.v[0], s); auto bent = [](float p, float m) { m = std::clamp(m, -1.0f, 1.0f); return m >= 0 ? p + (1 - p) * m : p * (1 + m); };   // the joystick pulls the point towards the end of its axis
        const float X = bent(x.mx, ch.jx + law::mod(s[pg[pf::S1Ac]], pg[pf::S1AcAmt]) + law::mod(s[pg[pf::S2Ac]], pg[pf::S2AcAmt])), Y = bent(x.my, -ch.jy + law::mod(s[pg[pf::S1Bd]], pg[pf::S1BdAmt]) + law::mod(s[pg[pf::S2Bd]], pg[pf::S2BdAmt]));
        if (x.waves == 2) { x.mixGain[0] = 1 - X; x.mixGain[1] = X; } else { const float u = std::clamp(X + Y - 0.5f, 0.0f, 1.0f), d = std::clamp(Y - X + 0.5f, 0.0f, 1.0f); x.mixGain[0] = (1 - u) * d; x.mixGain[1] = (1 - u) * (1 - d); x.mixGain[2] = u * (1 - d); x.mixGain[3] = u * d; }
        x.fx = X; x.fy = Y;
    }
    const uint8_t* pb = partBlock(slot[size_t(x.slotIx)].perf, x.part); const float level = float(std::min<int>(pb[2], 99)) / 99 * slot[size_t(x.slotIx)].level * ch.volume;
    for (int w = 0; w < x.waves; ++w) {
        auto& v = x.v[w]; const auto& q = x.p.w[size_t(w)]; sources(x, v, s); v.slope = slopePitch(x, w);
        const float pitch = basePitch(x, w) + v.slope + law::kPitchMod * (float(q[wf::S1PitchAmt]) * s[q[wf::S1Pitch]] + float(q[wf::S2PitchAmt]) * s[q[wf::S2Pitch]]);
        const int va = q[wf::VelAegA]; const float vel = 1 - float(std::abs(va)) * (va < 0 ? s[2] : 1 - s[2]) * 254 / 32767;
        const float index = (127 - float(std::min(127, std::abs(q[wf::S1AmpAmt]) + std::abs(q[wf::S2AmpAmt]))) + v.osc.level) / 128 + law::mod(s[q[wf::S1Amp]], q[wf::S1AmpAmt]) + law::mod(s[q[wf::S2Amp]], q[wf::S2AmpAmt]);
        const float gain = law::square(index) * vel * float(q[wf::Level]) / 99 * level * x.mixGain[w];
        if (start) { v.pitch = v.pitchFrom = v.pitchTo = pitch; v.gain = v.gainFrom = v.gainTo = gain; } else { v.pitch = v.pitchFrom = v.pitchTo; v.pitchTo = pitch; v.gain = v.gainFrom = v.gainTo; v.gainTo = gain; }
    }
}
// Every 14 ms: envelopes, cutoff, amplitude, pitch
void Engine::fastTick(Group& x, int w, bool start) {
    auto& v = x.v[w]; const auto& q = x.p.w[size_t(w)]; const uint8_t* pb = partBlock(slot[size_t(x.slotIx)].perf, x.part);
    if (!start) { tickEnv(v.eg, q, false); tickEnv(v.amp, q, true); const float k = busy ? 0.125f : 0.25f; v.gain = std::max(0.0f, v.gain + (v.gainTo - v.gainFrom) * k); v.pitch += (v.pitchTo - v.pitchFrom) * k; if (v.ramp < 65536 && v.rampStep > 0) v.ramp += v.rampStep; }
    float s[13]; sources(x, v, s);
    const float key = float(std::clamp((x.note - 64) * 2 + int8_t(pb[9]), -128, 127)) / 127;
    v.cutTarget = std::clamp(std::clamp(float(q[wf::Cutoff]) / 99 + law::mod(key, q[wf::KeyFilter]), 0.0f, 1.0f) + v.osc.cutoff / 32767 + law::mod(s[q[wf::S1Filter]], q[wf::S1FilterAmt]) + law::mod(s[q[wf::S2Filter]], q[wf::S2FilterAmt]), 0.0f, 1.0f);
    v.ampTarget = v.gain * v.amp.level;
    if (start) { v.cut = v.cutTarget; v.ampOut = v.ampTarget; v.cutStep = v.ampStep = 0; } else { v.cutStep = (v.cutTarget - v.cut) / law::kRampSamples; v.ampStep = (v.ampTarget - v.ampOut) / law::kRampSamples; }
}

void Engine::renderVoice(Group& x, int w, const float* const* in, float* const* bus, int n, float* sync, bool master, bool slave, float gainNow) {
    auto& v = x.v[w]; const auto& q = x.p.w[size_t(w)]; float s[13]; sources(x, v, s); const auto& c = chan(x.ch);
    const int pr = q[wf::PwRange], bend8 = int(std::floor(c.bend * 128)); float semis = v.pitch + float(bend8 >= 127 ? 128 : bend8) / 128 * float(pr < 0 ? g.bendRange : pr);
    if (v.rampAmt != 0 && v.ramp < 65536) semis += v.rampAmt * (1 - law::fall(std::floor(v.ramp / 256) / 255));
    semis = std::floor(semis * 128 + 0.01f) / 128;                                              // the OS counts in 1/128 semitones
    float a[kBlock], b[kBlock]; bool two = v.fade < 1;
    auto osc = [&](Osc& o, float* d) {
        if (o.done) { std::fill(d, d + n, 0.0f); return; }
        if (o.input) { for (int i = 0; i < n; ++i) d[i] = in ? in[o.input - 1][i] * o.gain : 0; return; }
        const Sample& sm = *o.s; const double inc = std::min(65535.0, std::floor(8192 * sm.rate / kEngineRate * std::exp2((double(semis + o.semis - (o.fixed ? v.slope : 0)) - sm.root) / 12) + 0.5)) / 8192; const float* data = sm.d.data(); const double len = sm.loopEnd - sm.loopStart, end = sm.loop ? sm.loopEnd : double(sm.d.size()) - 5; const int size = int(sm.d.size());
        for (int i = 0; i < n; ++i) {
            if (slave && sync[i] > 0) o.pos = 0;
            const int ip = int(o.pos); const float ph = float(o.pos - ip) * kPhasesI; const float* k = &interp[size_t(int(ph) * kTaps)]; float y = 0;
            if (ip >= 3 && ip + 4 < size) { const float* z = data + ip - 3; for (int t = 0; t < kTaps; ++t) y += z[t] * k[t]; }
            else for (int t = 0; t < kTaps; ++t) { const int j = ip + t - 3; if (j >= 0 && j < size) y += data[j] * k[t]; }
            d[i] = y * o.gain; o.pos += inc;
            if (o.pos >= end) { if (!sm.loop) { o.done = true; std::fill(d + i + 1, d + n, 0.0f); break; } do o.pos -= len; while (o.pos >= end); if (master) sync[i] = 1; }
        }
    };
    osc(v.osc, a);
    if (two) { osc(v.old, b); for (int i = 0; i < n; ++i) { v.fade = std::min(1.0f, v.fade + v.fadeInc); a[i] = a[i] * v.fade + b[i] * (1 - v.fade); } if (v.fade >= 1) v.old.done = true; }
    // filter
    auto approach = [n](float& now, float to, float step) { const float d = step * float(n); now = std::abs(to - now) <= std::abs(d) || step == 0 ? to : now + d; };
    approach(v.cut, v.cutTarget, v.cutStep); const float hz = cal.cutoffLowHz * std::exp2(std::log2(cal.cutoffHighHz / cal.cutoffLowHz) * v.cut); const float ti = std::clamp(std::log2(hz / 20) / std::log2(15600.0f / 20) * 4096, 0.0f, 4095.0f); const int t0 = int(ti); const float p = poleTab[size_t(t0)] + (ti - float(t0)) * (poleTab[size_t(t0 + 1)] - poleTab[size_t(t0)]);
    if (v.pole > 1) v.pole = p; float pole = v.pole; const float dp = (p - pole) / float(n); v.pole = p;   // the coefficient moves in a straight line to the value of the new tick
    for (int i = 0; i < n; ++i) {
        pole += dp; const float k = (1 + pole) * 0.5f;
        float y = a[i] + 1e-20f, px = v.fx1; v.fx1 = y;
        for (int f = 0; f < 4; ++f) { const float o = k * (y + px) - pole * v.f[f]; px = v.f[f]; v.f[f] = o; y = o; }
        a[i] = y;
    }
    if (const float e = float(q[wf::Exciter]) / 99; e > 0) for (int i = 0; i < n; ++i) { v.hp += 0.35f * (a[i] - v.hp); const float h = a[i] - v.hp; a[i] += e * (1.5f * h + 1.5f * h * std::abs(a[i])); }   // treble lift plus even harmonics: a guess at the DF88's exciter
    // buses
    const uint8_t* pb = partBlock(slot[size_t(x.slotIx)].perf, x.part); int route = int8_t(pb[3]); if (route < 0) route = 50; float bt[4] = {};
    if (route <= 100) { const float pan = float(std::clamp(route + law::modIndex(s[2], q[wf::VelPan]) + law::modIndex(s[1], q[wf::KeyPan]), 0, 100)) / 100; bt[0] = std::sqrt(1 - pan); bt[1] = std::sqrt(pan); }
    else if (route == 101) bt[2] = 1; else if (route == 102) bt[2] = bt[3] = 1; else if (route == 103) bt[3] = 1; else if (route == 104) bt[0] = bt[1] = bt[2] = bt[3] = 1;
    else for (int i = 0; i < 4; ++i) bt[i] = (q[wf::Output] >> i) & 1 ? 1.0f : 0.0f;
    { const float from = v.ampOut; approach(v.ampOut, v.ampTarget, v.ampStep); const float ai = (v.ampOut - from) / float(n); float am = from; for (int i = 0; i < n; ++i) { am += ai; a[i] *= am * gainNow; } }
    for (int o = 0; o < 4; ++o) { if (v.busTarget[o] == 0 && bt[o] == 0) { v.busGain[o] = 0; continue; } const float st = (bt[o] - v.busGain[o]) / float(n); float gn = v.busGain[o]; for (int i = 0; i < n; ++i) { gn += st; bus[o][i] += a[i] * gn; } v.busGain[o] = v.busTarget[o] = bt[o]; }
}

void Engine::render(float* const* out, const float* const* in, int n) {
    float busMem[4][kBlock]{}; float* bus[4] = { busMem[0], busMem[1], busMem[2], busMem[3] }; const float dt = float(n) / kFs;
    fastAt += float(n); const bool fast = fastAt >= law::kFastMs * 31.25f; if (fast) { fastAt -= law::kFastMs * 31.25f; ++fastCount; }
    seqAt += float(n); const bool seq = seqAt >= law::kSeqMs * 31.25f; if (seq) seqAt -= law::kSeqMs * 31.25f;
    const bool slow = fast && fastCount % (busy ? 6 : 3) == 0; const int steps = busy ? 2 : 1;
    float envSum = 0; const Group* newest = nullptr;
    for (auto& x : group) {
        if (!x.on) continue;
        if (x.fresh) { x.delay -= dt; if (x.dying) { x.on = false; continue; } if (x.offDelay >= 0) x.offDelay -= dt; if (x.delay > 0) continue; begin(x); }
        else if (x.offDelay >= 0) { x.offDelay -= dt; if (x.offDelay < 0) releaseGroup(x); }
        if (slow) slowTick(x, steps, false);
        float sync[kBlock]{}; bool any = false; const bool hs = x.p.g[pf::HardSync] && x.waves > 1 && x.v[0].osc.s && x.v[0].osc.s->loop;
        if (x.dying) x.kill = std::max(0.0f, x.kill - dt / 0.003f);
        for (int w = 0; w < x.waves; ++w) {
            auto& v = x.v[w]; if (!v.on) continue; const int pw = x.waves == 2 && w == 1 ? 2 : w;                      // its letter on the panel
            if (v.isSeq && (g.seqMidiSync || seq)) tickSequence(x, w, g.seqMidiSync ? dt : law::kSeqMs * 0.001f);
            if (fast) fastTick(x, w, false);
            if (v.stolen && (v.kill = std::max(0.0f, v.kill - dt / 0.003f)) <= 0) { v.on = false; continue; }
            const float gain = ((muteMask >> pw) & 1) ? 0 : x.kill * v.kill * cal.voiceGain; envSum += v.ampOut;
            if (v.ampTarget > 0 || v.ampOut > 1e-6f || hs || !v.osc.done) renderVoice(x, w, in, bus, n, sync, hs && w == 0, hs && w > 0, gain);
            const bool silent = (v.amp.stage == 5 && v.ampOut < 1e-5f) || (x.waves == 1 && !v.isSeq && v.amp.stage == 3 && v.amp.level == 0 && v.ampOut < 1e-5f) || (v.osc.done && (v.old.done || v.fade >= 1) && (!v.isSeq || v.seqEnd) && std::abs(v.f[3]) < 1e-5f && v.osc.input == 0);
            if (silent && !hs) endVoice(x, w); any |= !silent;
        }
        if (x.dying ? x.kill <= 0 : !any) { for (int w = 0; w < 4; ++w) endVoice(x, w); x.on = false; continue; }
        if (!x.dying && (!newest || x.age > newest->age)) { newest = &x; float X = 2 * x.fx - 1, Y = 1 - 2 * x.fy; if (x.waves == 1) X = Y = 0; if (const float m = std::abs(X) + std::abs(Y); m > 1) { X /= m; Y /= m; } disp.x = X; disp.y = Y; disp.step = x.v[0].isSeq ? x.v[0].oscStep : -1; }
    }
    busy = activeVoices() > 16;
    if (!newest) disp.step = -1;
    if (in && modelInfo(g.model).analogIn) for (int i = 0; i < 2; ++i) if (const auto& a = g.analog[i]; a.level > 0) {
        float t[4] = {};
        if (a.bus <= 100) { t[0] = std::min(1.0f, 2 - float(a.bus) / 50); t[1] = std::min(1.0f, float(a.bus) / 50); } else if (a.bus == 101) t[2] = 1; else if (a.bus == 102) t[2] = t[3] = 1; else if (a.bus == 103) t[3] = 1; else t[0] = t[1] = t[2] = t[3] = 1;
        for (int o = 0; o < 4; ++o) if (t[o] > 0) for (int k = 0; k < n; ++k) bus[o][k] += in[i][k] * a.level * t[o];
    }
    const auto& c = channel[size_t(g.midiMode >= MidiMode::Multi ? fxChannel : 0)]; int hi = -1; for (int i = 127; i >= 0; --i) if (c.held[size_t(i)]) { hi = i; break; }
    if (hi >= 0) lastKey = float(hi) / 127;
    const FxMods m = { 0, c.wheel, c.at, lastVel, lastKey, std::min(1.0f, envSum * 0.126f), hi >= 0 ? 1.0f : 0.0f, fxSwitch ? 1.0f : 0.0f, fxToggle ? 1.0f : 0.0f, c.pedal, c.midi1, c.midi2, std::min(1.0f, c.wheel + c.at), 0.5f + 0.5f * c.jx, 0.5f - 0.5f * c.jy };
    if (chipFx && chipFx->ok()) chipFx->process(bus, m, out, n, g.fxBypass); else fx.process(bus, m, out, n, g.fxBypass);
}

// ---------------------------------------------------------------------------------------------- resampling
void Resampler::design(double from, double to, bool hold) {
    const double nyq = 0.5 * std::min(from, to); n = std::max(32, int(std::ceil(32 * std::max(1.0, from / to)))); if (n & 1) ++n;
    const double hiEdge = hold ? 0.5 * to * 0.98 : nyq * 0.99, loEdge = hold ? std::min(0.5 * to * 0.88, 40000.0) : nyq * 0.90, top = hold ? std::min(hiEdge, 60000.0) : hiEdge; constexpr int bins = 400;
    // Response wanted: flat to the edge, or the zero-order hold times two 23.2 kHz Sallen-Key low-passes (Q 0.73), the values of the
    // Korg M1's DAC board (Lemus). The Wavestation's service notes show the same PCM54 / 4053 / sample-hold arrangement.
    std::vector<double> H(bins), F(bins);
    for (int i = 0; i < bins; ++i) {
        const double f = (i + 0.5) * top / bins; F[size_t(i)] = f; double h = f < loEdge ? 1 : f > hiEdge ? 0 : 0.5 + 0.5 * std::cos(kPi * (f - loEdge) / (hiEdge - loEdge));
        if (hold) { const double x = kPi * f / from, r = f / 23200; h *= std::sin(x) / x / ((1 - r * r) * (1 - r * r) + r * r / (0.73 * 0.73)); }
        H[size_t(i)] = h;
    }
    tab.assign(size_t((kPhases + 2) * n), 0.0f);
    for (int p = 0; p <= kPhases; ++p) {
        double dc = 0; for (int k = 0; k < n; ++k) {
            // newest[-k] lies (n/2 - 1 - k) + ... samples from the output instant
            const double t = (double(k) - n / 2.0 + double(p) / kPhases) / from, w = std::cos(kPi * std::clamp(t * from / (n / 2.0 + 0.5), -1.0, 1.0) / 2); double s = 0;
            const double d = 2 * kPi * top / bins * t, c2 = 2 * std::cos(d); double y0 = std::cos(0.5 * d), y1 = std::cos(-0.5 * d); for (int i = 0; i < bins; ++i) { s += H[size_t(i)] * y0; const double y = c2 * y0 - y1; y1 = y0; y0 = y; }
            const double v = s * w * w; tab[size_t(p * n + k)] = float(v); dc += v;
        }
        for (int k = 0; k < n; ++k) tab[size_t(p * n + k)] = float(tab[size_t(p * n + k)] / dc);
    }
    std::copy_n(&tab[size_t(kPhases * n)], n, &tab[size_t((kPhases + 1) * n)]);
}

// One PCM54 for all outputs: a 16-bit mantissa and three gain taps (1, 998/1998, 499/1998) switched by a 4053, so small signals get finer steps.
// Values of the Korg M1's DAC board (Lemus); the Wavestation has the same parts, and its specification of a "19-bit DAC" fits a ranging converter.
float Synth::dacWord(float x) {
    static constexpr float tap[3] = { 1.0f, 998.0f / 1998.0f, 499.0f / 1998.0f }; const float a = std::abs(x); if (a < 0x1p-24f) return 0;   // below the 24-bit words that reach it: else a filter's 1e-20 would become a whole step down
    const int range = a < 0.25f ? 2 : a < 0.5f ? 1 : 0;
    return std::clamp(std::floor(x * float(32768 << range)), -32768.0f, 32767.0f) * (tap[range] / 32768.0f);
}
void Synth::prepare(double r, bool vintage) {
    dac = vintage; rate = r; step = kEngineRate / r; up.design(kEngineRate, r, vintage); down.design(r, kEngineRate, false); latency = int(std::lround((up.taps() / 2.0 + (vintage ? 0.625 : 0)) * r / kEngineRate));
    const int inner = int(std::ceil(kSlice * step)) + 4; for (auto& h : hist) h.assign(size_t(up.taps() + 2 + inner), 0.0f); inTaps = down.taps();
    for (auto& h : inHist) h.assign(size_t(inTaps + 1 + kSlice), 0.0f);
    for (auto& h : inRate) h.assign(size_t(inner + 4), 0.0f);
    pos = inPos = 0; queued = 0; blockPos = kTick; glide = float(1 - std::exp(-1 / (0.005 * r))); gain = volume;
}
void Synth::reset() { for (auto& h : hist) std::fill(h.begin(), h.end(), 0.0f); for (auto& h : inHist) std::fill(h.begin(), h.end(), 0.0f); for (auto& b : inBlock) b.fill(0); engine.reset(); pos = inPos = 0; queued = 0; blockPos = kTick; }
void Synth::deliver(double t) { int k = 0; while (k < queued && queue[size_t(k)].t <= t) { const auto& e = queue[size_t(k++)]; engine.midi(e.s, e.d1, e.d2); } if (k) { std::move(queue.begin() + k, queue.begin() + queued, queue.begin()); queued -= k; } }
void Synth::process(float* const* out, const float* const* in, int total, const MidiEvent* ev, int ne) {
    int e = 0;
    for (int off = 0; off < total; off += kSlice) {
        const int n = std::min(kSlice, total - off), keep = up.taps() + 1; const double endPos = pos + n * step; const int make = int(endPos);  // engine samples that this slice consumes
        if (in) {
            for (int c = 0; c < 2; ++c) { auto& h = inHist[size_t(c)]; std::copy_n(in[c] + off, n, h.begin() + inTaps); }
            for (int i = 0; i < make; ++i) { const double hp = std::clamp((i + 1 - pos) / step, 0.0, double(n)); const int j = std::min(int(hp), n - 1); for (int c = 0; c < 2; ++c) inRate[size_t(c)][size_t(i)] = down.read(inHist[size_t(c)].data() + inTaps + j, hp - j > 1 ? 1 : hp - j); }
            for (auto& h : inHist) std::move(h.begin() + n, h.begin() + n + inTaps, h.begin());
        }
        for (; e < ne && (ev[e].offset < off + n || off + n >= total); ++e) { if (queued == kQueue) deliver(1e30); queue[size_t(queued++)] = { pos + std::max(0, ev[e].offset - off) * step, ev[e].s, ev[e].d1, ev[e].d2 }; }
        for (int i = 0; i < make; ++i) {
            if (blockPos == kTick) { deliver(double(i)); float* o[4] = { block[0].data(), block[1].data(), block[2].data(), block[3].data() }; const float* i2[2] = { inBlock[0].data(), inBlock[1].data() }; engine.render(o, in ? i2 : nullptr, kTick); blockPos = 0; }
            for (size_t c = 0; c < 4; ++c) { const float y = block[c][size_t(blockPos)]; hist[c][size_t(keep + i)] = dac ? dacWord(y) : y; }
            if (in) for (size_t c = 0; c < 2; ++c) inBlock[c][size_t(blockPos)] = inRate[c][size_t(i)];
            ++blockPos;
        }
        for (int i = 0; i < queued; ++i) queue[size_t(i)].t -= make;
        // hist[keep - 1] is the newest sample of the previous slice
        for (int i = 0; i < n; ++i) { const double p = pos + i * step; if (!dac) { const int j = int(p); for (int c = 0; c < 4; ++c) out[c][off + i] = up.read(hist[size_t(c)].data() + keep - 1 + j, p - j); continue; }
            // the converter serves output 4 first and output 1 last, a quarter of a sample apart (measured on the M1)
            for (int c = 0; c < 4; ++c) { const double q = p - 0.25 * (3 - c); const int j = int(std::floor(q)); out[c][off + i] = up.read(hist[size_t(c)].data() + keep - 1 + j, q - j); } }
        for (int i = 0; i < n; ++i) { gain += (volume - gain) * glide; out[0][off + i] *= gain; out[1][off + i] *= gain; }        // the Master Volume knob: after the converter, only outputs 1 and 2 (Player's Guide)
        for (auto& h : hist) std::move(h.begin() + make, h.begin() + make + keep, h.begin());
        pos = endPos - make;
    }
}
}
