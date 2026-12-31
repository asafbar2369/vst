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
void Engine::reset() { for (auto& x : group) x.on = false; voiceCount = 0; const auto ch = channel; for (size_t i = 0; i < 16; ++i) { channel[i] = {}; channel[i].jx = ch[i].jx; channel[i].jy = ch[i].jy; } fx.reset(); fxSwitch = fxToggle = false; loadFx(); }
void Engine::setLibrary(Library* l) { lib = l; if (lib && g.midiMode >= MidiMode::Multi) { loadMultiset(); loadFx(); } }
void Engine::setWaves(const WaveSet* w) { waves = w; for (auto& x : group) x.on = false; voiceCount = 0; }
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
    if (o.g[pf::NumWaves] == 1) { o.w[1] = o.w[2]; o.num[1] = o.num[2]; o.bank[1] = o.bank[2]; }   // two oscillators: waves A and C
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
                case 17: for (auto& x : channel) if (&x == &ch || g.midiMode < MidiMode::Multi) x.jy = std::clamp((float(d2) - 64) / 63, -1.0f, 1.0f); break;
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
        if (ch.sustain && b[15]) continue;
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
void Engine::killGroup(Group& x) { if (!x.dying) { x.dying = true; voiceCount -= x.waves; } }
void Engine::releaseGroup(Group& x) {
    if (x.released) return;
    x.released = true; x.mixStage = 4; x.mixPos = 0; x.fx = x.mx; x.fy = x.my;
    for (int w = 0; w < x.waves; ++w) { auto& v = x.v[w]; for (Env* e : { &v.amp, &v.eg }) { e->stage = 4; e->from = e->level; e->pos = 0; } }
}
void Engine::freeVoices(int needed) {
    while (voiceCount + needed > kMaxVoices) {       // released first, then the oldest: the hardware's order is not documented
        Group* best = nullptr; for (auto& x : group) if (x.on && !x.dying && (!best || std::pair(!x.released, x.age) < std::pair(!best->released, best->age))) best = &x;
        if (!best) break;
        killGroup(*best);
    }
}
void Engine::startPart(int si, int part, int c, int note, int vel) {
    const uint8_t* b = partBlock(slot[size_t(si)].perf, part); const int bank = partBank(b), num = b[1];
    Params p; decode(patchData(bank, num), p); const int nw = 1 << p.g[pf::NumWaves];
    freeVoices(nw);
    Group* x = nullptr; for (auto& q : group) if (!q.on) { x = &q; break; }
    if (!x) { for (auto& q : group) if (q.dying && (!x || q.kill < x->kill)) x = &q; if (!x) return; }
    *x = Group{}; x->on = x->held = true; x->ch = c; x->slotIx = si; x->part = part; x->note = note; x->vel = vel; x->age = ++clock; x->p = p; x->patchBank = bank; x->patchNum = num; x->waves = nw; voiceCount += nw;
    x->delay = float(getRaw(b, kPartFields[ppf::Delay])) * 0.001f; rng = rng * 1664525u + 1013904223u; x->detune = b[11] == 1 ? float(int32_t(rng)) / 2147483648.0f * 0.05f : 0;
    x->mx = float(p.g[pf::MixX0] - 127) / 127; x->my = float(p.g[pf::MixY0] - 127) / 127; x->fx = x->mx; x->fy = x->my;
    for (int w = 0; w < nw; ++w) startVoice(*x, w);
}
float Engine::keySemis(const Group& x, int w) const {
    const uint8_t* b = partBlock(slot[size_t(x.slotIx)].perf, x.part); const auto& q = x.p.w[size_t(w)];
    const int key = x.note + g.transpose + int8_t(b[9]); float tune = 0; const int sc = std::min<int>(b[11], 15), pc = ((key - b[12]) % 12 + 12) % 12;
    // just intonation, cents from equal temperament
    static const float maj[12] = { 0, -29.3f, 3.9f, 15.6f, -13.7f, -2.0f, -9.8f, 2.0f, -27.4f, -15.6f, 17.6f, -11.7f }, mnr[12] = { 0, 11.7f, 3.9f, 15.6f, -13.7f, -2.0f, -9.8f, 2.0f, 13.7f, -15.6f, 17.6f, -11.7f };
    if (sc == 2) tune = maj[pc] / 100; else if (sc == 3) tune = mnr[pc] / 100; else if (sc >= 4 && lib) tune = float(int8_t(lib->mtune[(sc - 4) * 12 + pc])) / 100;
    return 60 + float(key - 60) * float(q[wf::Slope]) / 50 + float(q[wf::Coarse]) + float(q[wf::Fine]) / 100 + float(int8_t(b[10])) / 100 + tune + x.detune + g.masterTuneCents / 100;
}
void Engine::setOsc(Group& x, int w, Osc& o, int num, float semis, float gain) {
    o = Osc{}; o.semis = semis; o.gain = gain;
    if (num == kInput1Wave || num == kInput2Wave) { if (modelInfo(g.model).analogIn) { o.input = num - kInput1Wave + 1; o.done = false; } return; }
    if (!modelInfo(g.model).expandedWaves && num > kLastOriginalWave) return;
    float gn = 1; o.s = waves->find(num, std::clamp(int(std::lround(keySemis(x, w) + semis)), 0, 127), gn); o.gain *= gn; o.done = !o.s;
}
void Engine::startVoice(Group& x, int w) {
    auto& v = x.v[w]; v = Voice{}; v.on = true; const auto& q = x.p.w[size_t(w)];
    v.amp.level = v.amp.from = float(q[wf::AegLevel0]) / 99; v.eg.level = v.eg.from = float(q[wf::EgLevel0]) / 99; v.ramp = 0;
    for (int l = 0; l < 2; ++l) {
        const int s = l ? wf::Lfo2Rate : wf::Lfo1Rate; const bool sync = q[size_t(s + 4)] & 128; const float hz = cal.lfoMinHz * std::pow(cal.lfoMaxHz / cal.lfoMinHz, float(q[size_t(s)]) / 99);
        double p = lfoClock * double(hz) + l * 0.37; v.lfo[l].phase = sync ? 0 : p - std::floor(p); v.lfo[l].delay = q[size_t(s + 2)] ? ticks(q[size_t(s + 2)]) * cal.envTickMs * 0.001f : 0; v.lfo[l].fade = q[size_t(s + 3)] ? 0.0f : 1.0f; rng = rng * 1664525u + 1013904223u; v.lfo[l].rnd = float(int32_t(rng)) / 2147483648.0f;
    }
    const int num = x.p.num[size_t(w)];
    if (num < kFirstWave) {
        const int bank = x.p.bank[size_t(w)]; v.isSeq = true; v.seqBank = bank; v.seq = num; const auto& bk = lib->bank[bank]; const int count = bk.index.count[size_t(num)];
        if (!count || !((modelInfo(g.model).bankMask >> bank) & 1)) { v.seqEnd = true; return; }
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
    const float tick = g.seqMidiSync ? 60 / (bpm * 24) : cal.seqTickMs * 0.001f, sec = xf * tick;
    v.fade = 0; v.fadeInc = 1 / std::max(1.0f, sec * kFs); if (v.oscStep < 0) v.fade = 1;       // no fade-in on the first step
    v.oscStep = v.step = step; v.stepLeft += st.duration >= kGate ? 1e9 : st.duration;
}
void Engine::tickSequence(Group& x, int w, float dt) {
    auto& v = x.v[w]; if (v.seqEnd) return; const auto& bk = lib->bank[v.seqBank]; const int count = bk.index.count[size_t(v.seq)]; if (!count || v.oscStep >= count) { v.seqEnd = true; v.osc.done = true; return; }
    const auto h = readSeqHeader(bk.ws, v.seq); auto read = [&](int i) { return readStep(bk.ws, bk.index.order[size_t(bk.index.first[size_t(v.seq)] + i)]); };
    if (soloStep >= 0) { if (v.oscStep != std::min(soloStep, count - 1)) startStep(x, w, soloStep, 1); return; }
    if (v.dynamic) { float s[13]; sources(x, v, s); const int t = seqStepFromMod(v, s); if (t != v.oscStep) startStep(x, w, t, float(read(v.oscStep).xfade)); return; }
    v.stepLeft -= double(dt) * (g.seqMidiSync ? double(bpm) * 24 / 60 : 1000.0 / double(cal.seqTickMs));
    if (v.stepLeft > 1e8 && x.released) v.stepLeft = 0;                                       // GATE ends with the key
    // A crossfade is centred on the step boundary (SR Reference Guide, page 137; the stored total times agree), so the next wave starts half of it earlier.
    for (int guard = 0; !v.seqEnd && guard < 64; ++guard) {
        const int cur = v.step; const auto now = read(cur); const int xf = std::min(now.xfade, 2 * now.duration); if (v.stepLeft > 0.5 * xf) break; int next = cur + v.dir; const int ls = std::min(h.loopStart, count - 1), le = std::clamp(h.loopEnd, ls, count - 1);
        const bool more = h.loopCount == 127 || v.loops < h.loopCount;
        if (h.loopCount && more) {
            if (v.dir > 0 && cur == le) { if (h.backForth && le > ls) { v.dir = -1; next = cur - 1; } else { ++v.loops; next = ls; } }
            else if (v.dir < 0 && cur == ls) { ++v.loops; v.dir = 1; next = ls + 1; }
        } else if (v.dir < 0) { v.dir = 1; next = cur + 1; }
        if (next >= count) { v.seqEnd = true; v.old = v.osc; v.old.gain *= v.fade; v.osc = Osc{}; v.fade = 0; const float tick = g.seqMidiSync ? 60 / (bpm * 24) : cal.seqTickMs * 0.001f; v.fadeInc = 1 / std::max(16.0f, float(xf) * tick * kFs); break; }
        startStep(x, w, next, float(std::min(xf, 2 * read(next).duration)));
    }
}

void Engine::sources(const Group& x, const Voice& v, float* s) const {
    const auto& c = chan(x.ch); const float at = std::max(c.at, c.poly[size_t(x.note)]), vel = velocity(x.vel);
    s[0] = float(x.note) / 127; s[1] = std::clamp(float(x.note - 60) / 60, -1.0f, 1.0f); s[2] = vel; s[3] = vel * vel; s[4] = v.lfo[0].value; s[5] = v.lfo[1].value; s[6] = v.eg.level;
    s[7] = at; s[8] = std::min(1.0f, at + c.wheel); s[9] = c.wheel; s[10] = c.midi1; s[11] = c.midi2; s[12] = c.pedal;
}
float Engine::tickEnv(Env& e, const std::array<int16_t, wf::Count>& q, bool amp, const Group& x, float dt) {
    const int r0 = amp ? wf::AegRate1 : wf::EgRate1, l0 = amp ? wf::AegLevel0 : wf::EgLevel0;
    if (e.stage == 3) { const float t = float(q[size_t(l0 + 3)]) / 99; e.level += std::clamp(t - e.level, -dt * 8, dt * 8); return e.level; }
    if (e.stage > 4) return e.level;
    while (dt > 0 && (e.stage < 3 || e.stage == 4)) {
        const int st = e.stage; float target = st == 4 ? (amp ? 0.0f : float(q[size_t(wf::EgLevel4)]) / 99) : float(q[size_t(l0 + st + 1)]) / 99; float idx = float(q[size_t(r0 + (st == 4 ? 3 : st))]);
        if (st == 0) idx -= float(q[size_t(amp ? wf::VelAegR : wf::VelEgR)]) / 127 * float(x.vel) / 127 * 99;
        if (st == 1 || st == 4) idx -= float(q[size_t(amp ? wf::KeyAegR : wf::KeyEgR)]) / 127 * float(x.note - 60) / 60 * 50;
        const float sec = idx < 0.5f ? 0.0015f : ticks(int(idx + 0.5f)) * cal.envTickMs * 0.001f, need = (1 - e.pos) * sec;
        if (dt < need) { e.pos += dt / sec; e.level = e.from + (target - e.from) * e.pos; dt = 0; } else { dt -= need; e.level = e.from = target; e.pos = 0; e.stage = st == 4 ? 5 : st + 1; }
    }
    return e.level;
}
void Engine::tickLfo(Lfo& l, const std::array<int16_t, wf::Count>& q, int which, const float* s, float dt) {
    const size_t b = size_t(which ? wf::Lfo2Rate : wf::Lfo1Rate);
    const float idx = std::clamp(float(q[b]) + float(q[b + 6]) / 127 * s[q[b + 5]] * 99, 0.0f, 120.0f), hz = cal.lfoMinHz * std::pow(cal.lfoMaxHz / cal.lfoMinHz, idx / 99);
    l.phase += double(hz * dt); if (l.phase >= 1) { l.phase -= std::floor(l.phase); rng = rng * 1664525u + 1013904223u; l.rnd = float(int32_t(rng)) / 2147483648.0f; }
    if (l.delay > 0) l.delay -= dt; else if (l.fade < 1) l.fade = std::min(1.0f, l.fade + dt / (ticks(q[b + 3]) * cal.envTickMs * 0.001f));
    const float p = float(l.phase); float y = 0;
    switch (q[b + 4] & 127) { case 0: y = p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4; break; case 1: y = p < 0.5f ? 1.0f : -1.0f; break; case 2: y = 1 - 2 * p; break; case 3: y = 2 * p - 1; break; default: y = l.rnd; }
    l.value = y * std::clamp(float(q[b + 1]) / 127 * l.fade + float(q[b + 8]) / 127 * s[q[b + 7]], -1.0f, 1.0f);
}
void Engine::tickMix(Group& x, float dt) {
    const auto& p = x.p.g; auto pt = [&](int i) { return std::pair(float(p[size_t(pf::MixX0 + i)] - 127) / 127, float(p[size_t(pf::MixY0 + i)] - 127) / 127); };
    const int loop = p[pf::MixLoop], start = loop ? (loop - 1) % 3 : 0; const bool bf = loop > 3;
    for (int guard = 0; dt > 0 && guard < 32; ++guard) {
        const int st = x.mixStage; if (st == 3 || st > 4) return;                             // stages 0..2: segment to point st+1; 4: release
        const bool back = x.mixDir < 0; const int seg = st == 4 ? 3 : st, dest = st == 4 ? 4 : back ? st : st + 1; const auto [tx, ty] = pt(dest);
        const float sec = p[size_t(pf::MixRate1 + seg)] ? ticks(p[size_t(pf::MixRate1 + seg)]) * cal.envTickMs * 0.001f : 0.0015f, need = (1 - x.mixPos) * sec;
        if (dt < need) { x.mixPos += dt / sec; x.mx = x.fx + (tx - x.fx) * x.mixPos; x.my = x.fy + (ty - x.fy) * x.mixPos; return; }
        dt -= need; x.mx = x.fx = tx; x.my = x.fy = ty; x.mixPos = 0;
        if (st == 4) { x.mixStage = 5; return; }
        const bool more = loop && p[pf::MixRepeats] && (p[pf::MixRepeats] == 127 || x.mixLoops < p[pf::MixRepeats]);
        if (!back) { if (st < 2) x.mixStage = st + 1; else if (!more) { x.mixStage = 3; return; } else if (bf) x.mixDir = -1; else { ++x.mixLoops; x.mixStage = start; const auto [sx, sy] = pt(start); x.mx = x.fx = sx; x.my = x.fy = sy; } }
        else if (st > start) x.mixStage = st - 1; else { x.mixDir = 1; ++x.mixLoops; x.mixStage = start; }
    }
}

void Engine::renderVoice(Group& x, int w, const float* const* in, float* const* bus, int n, float* sync, bool master, bool slave, float ampTarget) {
    auto& v = x.v[w]; const auto& q = x.p.w[size_t(w)]; float s[13]; sources(x, v, s); const auto& c = chan(x.ch);
    const float dt = float(n) / kFs;
    // pitch
    const int pr = q[wf::PwRange]; float semis = keySemis(x, w) + c.bend * float(pr < 0 ? g.bendRange : pr) + cal.pitchModSemis / 127 * (float(q[wf::S1PitchAmt]) * s[q[wf::S1Pitch]] + float(q[wf::S2PitchAmt]) * s[q[wf::S2Pitch]]);
    const float ra = std::clamp(float(q[wf::PegAmt]) + float(q[wf::VelPegA]) * s[2], -127.0f, 127.0f) / 127 * cal.pitchRampSemis;
    if (ra != 0) { semis += ra * (1 - v.ramp); if (q[wf::PegRate] < 100) v.ramp = std::min(1.0f, v.ramp + dt / (ticks(q[wf::PegRate]) * cal.envTickMs * 0.001f)); }
    float a[kBlock], b[kBlock]; bool two = v.fade < 1;
    auto osc = [&](Osc& o, float* d) {
        if (o.done) { std::fill(d, d + n, 0.0f); return; }
        if (o.input) { for (int i = 0; i < n; ++i) d[i] = in ? in[o.input - 1][i] * o.gain : 0; return; }
        const Sample& sm = *o.s; const double inc = std::min(16.0, sm.rate / kEngineRate * std::exp2((double(semis + o.semis) - sm.root) / 12)); const float* data = sm.d.data(); const double len = sm.loopEnd - sm.loopStart, end = sm.loop ? sm.loopEnd : double(sm.d.size()) - 5; const int size = int(sm.d.size());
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
    const float cu = std::clamp(float(q[wf::Cutoff]) + float(q[wf::KeyFilter]) / 127 * float(x.note - 60) * 0.92f + cal.filterModUnits / 127 * (float(q[wf::S1FilterAmt]) * s[q[wf::S1Filter]] + float(q[wf::S2FilterAmt]) * s[q[wf::S2Filter]]), 0.0f, 99.0f);
    const float hz = cal.cutoffLowHz * std::exp2(std::log2(cal.cutoffHighHz / cal.cutoffLowHz) * cu / 99); const float ti = std::clamp(std::log2(hz / 20) / std::log2(15600.0f / 20) * 4096, 0.0f, 4095.0f); const int t0 = int(ti); const float p = poleTab[size_t(t0)] + (ti - float(t0)) * (poleTab[size_t(t0 + 1)] - poleTab[size_t(t0)]);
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
    if (route <= 100) { const float pan = std::clamp(float(route) / 100 + (float(q[wf::KeyPan]) * s[1] + float(q[wf::VelPan]) * (s[2] * 2 - 1)) / 254, 0.0f, 1.0f); bt[0] = std::min(1.0f, 2 - 2 * pan); bt[1] = std::min(1.0f, 2 * pan); }
    else if (route == 101) bt[2] = 1; else if (route == 102) bt[2] = bt[3] = 1; else if (route == 103) bt[3] = 1; else if (route == 104) bt[0] = bt[1] = bt[2] = bt[3] = 1;
    else for (int i = 0; i < 4; ++i) bt[i] = (q[wf::Output] >> i) & 1 ? 1.0f : 0.0f;
    const float ai = (ampTarget - v.ampOut) / float(n); float am = v.ampOut;
    for (int i = 0; i < n; ++i) { am += ai; a[i] *= am; }
    v.ampOut = ampTarget;
    for (int o = 0; o < 4; ++o) { if (v.busTarget[o] == 0 && bt[o] == 0) { v.busGain[o] = 0; continue; } const float st = (bt[o] - v.busGain[o]) / float(n); float gn = v.busGain[o]; for (int i = 0; i < n; ++i) { gn += st; bus[o][i] += a[i] * gn; } v.busGain[o] = v.busTarget[o] = bt[o]; }
}

void Engine::render(float* const* out, const float* const* in, int n) {
    float busMem[4][kBlock]{}; float* bus[4] = { busMem[0], busMem[1], busMem[2], busMem[3] }; const float dt = float(n) / kFs; lfoClock += double(dt); if (lfoClock > 3600) lfoClock -= 3600;
    float envSum = 0; const Group* newest = nullptr;
    for (auto& x : group) {
        if (!x.on) continue;
        if (x.delay > 0) { x.delay -= dt; if (x.dying) x.on = false; if (!x.dying && x.offDelay >= 0) x.offDelay -= dt; continue; }
        if (x.offDelay >= 0) { x.offDelay -= dt; if (x.offDelay < 0) releaseGroup(x); }
        tickMix(x, dt); const auto& pg = x.p.g; const auto& ch = chan(x.ch); float s[13];
        sources(x, x.v[0], s); float X = std::clamp(x.mx + ch.jx + (float(pg[pf::S1AcAmt]) * s[pg[pf::S1Ac]] + float(pg[pf::S2AcAmt]) * s[pg[pf::S2Ac]]) / 127, -1.0f, 1.0f), Y = std::clamp(x.my + ch.jy + (float(pg[pf::S1BdAmt]) * s[pg[pf::S1Bd]] + float(pg[pf::S2BdAmt]) * s[pg[pf::S2Bd]]) / 127, -1.0f, 1.0f);
        if (const float m = std::abs(X) + std::abs(Y); m > 1) { X /= m; Y /= m; }                 // the pad is a diamond
        // the four levels always add up to 100 %; a linear law over the diamond (the hardware's is not documented)
        float mix[4] = { 1, 0, 0, 0 }; const float u = X + Y, d = X - Y;
        if (x.waves == 4) { mix[0] = (1 - u) * (1 - d) / 4; mix[1] = (1 + u) * (1 - d) / 4; mix[2] = (1 + u) * (1 + d) / 4; mix[3] = (1 - u) * (1 + d) / 4; } else if (x.waves == 2) { mix[0] = (1 - X) / 2; mix[1] = (1 + X) / 2; }
        const uint8_t* pb = partBlock(slot[size_t(x.slotIx)].perf, x.part); const float level = float(std::min<int>(pb[2], 99)) / 99 * slot[size_t(x.slotIx)].level * ch.volume * cal.voiceGain * (x.waves == 1 ? 1.0f : 1.6f);
        float sync[kBlock]{}; bool any = false; const bool hs = pg[pf::HardSync] && x.waves > 1 && x.v[0].osc.s && x.v[0].osc.s->loop;
        if (x.dying) x.kill = std::max(0.0f, x.kill - dt / 0.003f);
        for (int w = 0; w < x.waves; ++w) {
            auto& v = x.v[w]; const int pw = x.waves == 2 && w == 1 ? 2 : w;                      // its letter on the panel
            const auto& q = x.p.w[size_t(w)]; if (v.isSeq) tickSequence(x, w, dt);
            float sv[13]; sources(x, v, sv); tickLfo(v.lfo[0], q, 0, sv, dt); tickLfo(v.lfo[1], q, 1, sv, dt); const float e1 = tickEnv(v.eg, q, false, x, dt), e2 = tickEnv(v.amp, q, true, x, dt);
            auto velScale = [&](int amt) { const float a = float(amt) / 127; return a >= 0 ? 1 - a * (1 - s[2]) : 1 + a * s[2]; }; (void) e1;
            sources(x, v, sv); const float lv = std::clamp(float(q[wf::Level]) / 99 + (float(q[wf::S1AmpAmt]) * sv[q[wf::S1Amp]] + float(q[wf::S2AmpAmt]) * sv[q[wf::S2Amp]]) / 127, 0.0f, 1.0f);
            const float env = std::pow(std::max(0.0f, e2 * velScale(q[wf::VelAegA])), cal.ampCurve); const float t = ((muteMask >> pw) & 1) ? 0 : env * lv * mix[w] * level * x.kill; envSum += env * mix[w];
            if (t > 0 || v.ampOut > 1e-6f || hs || !v.osc.done) renderVoice(x, w, in, bus, n, sync, hs && w == 0, hs && w > 0, t);
            const bool silent = (v.amp.stage == 5 && v.ampOut < 1e-5f) || (v.osc.done && (v.old.done || v.fade >= 1) && (!v.isSeq || v.seqEnd) && std::abs(v.f[3]) < 1e-5f && v.osc.input == 0);
            any |= !silent;
        }
        if (x.dying ? x.kill <= 0 : !any) { if (!x.dying) voiceCount -= x.waves; x.on = false; continue; }
        if (!x.dying && (!newest || x.age > newest->age)) { newest = &x; disp.x = X; disp.y = Y; disp.step = x.v[0].isSeq ? x.v[0].oscStep : -1; }
    }
    if (!newest) disp.step = -1;
    if (in && modelInfo(g.model).analogIn) for (int i = 0; i < 2; ++i) if (const auto& a = g.analog[i]; a.level > 0) {
        float t[4] = {};
        if (a.bus <= 100) { t[0] = std::min(1.0f, 2 - float(a.bus) / 50); t[1] = std::min(1.0f, float(a.bus) / 50); } else if (a.bus == 101) t[2] = 1; else if (a.bus == 102) t[2] = t[3] = 1; else if (a.bus == 103) t[3] = 1; else t[0] = t[1] = t[2] = t[3] = 1;
        for (int o = 0; o < 4; ++o) if (t[o] > 0) for (int k = 0; k < n; ++k) bus[o][k] += in[i][k] * a.level * t[o];
    }
    const auto& c = channel[size_t(g.midiMode >= MidiMode::Multi ? fxChannel : 0)]; int hi = -1; for (int i = 127; i >= 0; --i) if (c.held[size_t(i)]) { hi = i; break; }
    if (hi >= 0) lastKey = float(hi) / 127;
    const FxMods m = { 0, c.wheel, c.at, lastVel, lastKey, std::min(1.0f, envSum), hi >= 0 ? 1.0f : 0.0f, fxSwitch ? 1.0f : 0.0f, fxToggle ? 1.0f : 0.0f, c.pedal, c.midi1, c.midi2, std::min(1.0f, c.wheel + c.at), c.jx, c.jy };
    fx.process(bus, m, out, n, g.fxBypass);
    const float vs = (volume - smoothVol) / float(n); for (int i = 0; i < n; ++i) { smoothVol += vs; for (int o = 0; o < 4; ++o) out[o][i] *= smoothVol; }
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
    static constexpr float tap[3] = { 1.0f, 998.0f / 1998.0f, 499.0f / 1998.0f }; const float a = std::abs(x); const int range = a < 0.25f ? 2 : a < 0.5f ? 1 : 0;
    return std::clamp(std::floor(x * float(32768 << range)), -32768.0f, 32767.0f) * (tap[range] / 32768.0f);
}
void Synth::prepare(double r, bool vintage) {
    dac = vintage; rate = r; step = kEngineRate / r; up.design(kEngineRate, r, vintage); down.design(r, kEngineRate, false); latency = int(std::lround((up.taps() / 2.0 + (vintage ? 0.625 : 0)) * r / kEngineRate));
    const int inner = int(std::ceil(kSlice * step)) + 4; for (auto& h : hist) h.assign(size_t(up.taps() + 2 + inner), 0.0f); inTaps = down.taps();
    for (auto& h : inHist) h.assign(size_t(inTaps + 1 + kSlice), 0.0f);
    for (auto& h : inRate) h.assign(size_t(inner + 4), 0.0f);
    pos = inPos = 0; queued = 0; blockPos = kTick;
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
        for (auto& h : hist) std::move(h.begin() + make, h.begin() + make + keep, h.begin());
        pos = endPos - make;
    }
}
}
