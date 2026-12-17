#include "D50Engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// The vendored engine keeps its PCM as float here (see d5_pcm_voice.h). These two macros must be
// identical in every translation unit that includes the engine; only this one does.
#define D5_PCM_WORD float
#define D5_PCM_SCALE 1.0f
#include "d5_engine/d5_patch_map.h"

#include "OutputStage.h"

namespace dc
{
// ---- Key Mode (patch factor 18) ---------------------------------------------------------------
// The D-50 Owner's Manual's MIDI Implementation lists the nine modes as
//   0 WHOLE, 1 DUAL, 2 SPLIT, 3 SEPARATE, 4 WHOLE-S, 5 DUAL-S, 6 SPLIT-US, 7 SPLIT-LS, 8 SEPARATE-S.
// The factory and library banks agree with that order where they can tell: the two "Solo" leads
// with an unused (unnamed) Lower tone store 4, and the monophonic octave basses store 5.
// PicoFaceD5 reads the byte from probes of Roland's D-50 VST in a different order (3 WHOL-S,
// 4 DUAL-S, 5 SPL-US, 6 SPL-LS, 7 SEP, 8 SEP-S); ENGINE.md records the conflict.
KeyMode KeyMode::decode (int value) noexcept
{
    KeyMode m;
    switch (value)
    {
        case 1: m.kind = Dual; break;
        case 2: m.kind = Split; break;
        case 3: m.kind = Separate; break;
        case 4: m.kind = Whole; m.soloUpper = true; break;
        case 5: m.kind = Dual; m.soloUpper = m.soloLower = true; break;
        case 6: m.kind = Split; m.soloUpper = true; break;
        case 7: m.kind = Split; m.soloLower = true; break;
        case 8: m.kind = Separate; m.soloUpper = m.soloLower = true; break;
        default: m.kind = Whole; break;
    }
    return m;
}

namespace
{
constexpr int kPatchBytes = 448;
constexpr int kUpper = 0, kLower = 1;
// Blocks of the temporary area (64 bytes each): U-P1, U-P2, U-common, L-P1, L-P2, L-common, patch.
constexpr int kPatchBlock = 384;
constexpr int kPartialBlock[2][2] = { { 0, 64 }, { 192, 256 } };
// Patch factor offsets (MIDI Implementation *4-6)
constexpr int kKeyMode = 18, kHoldMode = 21, kSepRxChannel = 38;
} // namespace

struct D50Engine::Impl
{
    d5::Patch patch;
    OutputStage out;
    const PcmSpace* pcm = nullptr;
    const UserWaveSet* userWaves = nullptr;
    uint8_t raw[kPatchBytes] {};
    bool haveRaw = false, configured = false;
    bool pristine = true;      // nothing rendered since reset(): a new patch loads as if fresh
    d5::PatchSpec spec {};

    // Key state per tone: bit 0 the key is down, bit 1 it was released under the hold pedal.
    uint8_t keys[2][128] {};
    bool sustain = false;
    int holdMode = 2;          // 0 U, 1 L, 2 UL
    int sepRxChannel = 0;      // 0 off, 1..16
    float bend = 0.0f, wheel = 0.0f, pressure = 0.0f;
    int portaOverride = -1;    // CC65: -1 patch setting, 0 off, 1 on

    void applyLiveControls()
    {
        patch.set_bend_semis (bend * (float) spec.bend_range);
        patch.set_mod_wheel (wheel);
        patch.set_aftertouch (pressure);
        if (portaOverride >= 0)
            patch.set_porta (portaOverride != 0, spec.upper.voice.porta_time);
    }

    // A user wave replaces one PCM number for this patch's partials. It plays at the ROM's rule
    // (f/250 words per sample at 32 kHz) scaled by its own rate and natural pitch.
    void applyUserWaves (d5::PatchSpec& s, const uint8_t* bytes) const
    {
        if (userWaves == nullptr) return;
        d5::VoiceSpec* tones[2] = { &s.upper.voice, &s.lower.voice };
        for (int t = 0; t < 2; ++t)
            for (int p = 0; p < 2; ++p)
            {
                const int wave = bytes[kPartialBlock[t][p] + 7];
                const SampleWave* w = userWaves->d50Wave (wave);
                if (w == nullptr) continue;
                d5::PcmSampleRef& r = tones[t]->pcm[p];
                r.data = w->data.data();
                r.start = 0;
                r.length = (uint32_t) w->end();
                r.looped = w->loop;
                const float root = w->rootHz > 0.0f ? w->rootHz : 261.6256f;
                r.rate_scale = (d5::kPcmPitchRefHz / root) * (w->rate / (float) kChipRate);
            }
    }

    void remap()
    {
        const float* words = pcm != nullptr && pcm->valid() ? pcm->words.data() : nullptr;
        d5::PatchSpec s = d5::patch_from_bytes (raw, words);
        applyUserWaves (s, raw);
        const uint8_t* pb = raw + kPatchBlock;
        const KeyMode m = KeyMode::decode (pb[kKeyMode]);
        // The engine's patch layer knows WHOLE / DUAL / SPLIT and their solo flags. SEPARATE
        // takes the split's 8 + 8 voice pool and is routed by channel in noteOn().
        s.solo = s.solo_upper = s.solo_lower = false;
        switch (m.kind)
        {
            case KeyMode::Whole: s.key_mode = d5::KeyMode::kWhole; s.solo = m.soloUpper; break;
            case KeyMode::Dual:  s.key_mode = d5::KeyMode::kDual;  s.solo = m.soloUpper; break;
            case KeyMode::Split:
                s.key_mode = d5::KeyMode::kSplit;
                s.solo_upper = m.soloUpper;
                s.solo_lower = m.soloLower;
                break;
            case KeyMode::Separate:
                s.key_mode = d5::KeyMode::kSplit;
                s.solo_upper = m.soloUpper;   // SEPARATE-S: each tone one voice
                s.solo_lower = m.soloLower;
                break;
        }
        holdMode = std::min<int> (pb[kHoldMode], 2);
        sepRxChannel = pb[kSepRxChannel] <= 16 ? pb[kSepRxChannel] : 0;
        spec = s;
        if (! configured || pristine)
        {
            patch.configure (spec, (float) kChipRate);
            configured = true;
        }
        else
            patch.reconfigure (spec);
        applyLiveControls();
    }
};

D50Engine::D50Engine() : impl (std::make_unique<Impl>()) {}
D50Engine::~D50Engine() = default;

void D50Engine::prepare (double sampleRate, int)
{
    impl->out.prepare (sampleRate);
    impl->configured = false;
    if (impl->haveRaw) impl->remap();
    reset();
}

void D50Engine::setPcm (const PcmSpace* p) noexcept
{
    if (p == impl->pcm) return;
    impl->pcm = p;
    if (impl->haveRaw) impl->remap();
}

void D50Engine::setUserWaves (const UserWaveSet* s) noexcept
{
    if (s == impl->userWaves) return;
    impl->userWaves = s;
    if (impl->haveRaw) impl->remap();
}

void D50Engine::reset() noexcept
{
    auto& d = *impl;
    // A freshly configured patch: LFO phases, envelopes, effect lines and the voice pool all start
    // from the same state every time, so a render after prepare() is reproducible.
    if (d.haveRaw)
    {
        d.configured = false;
        d.remap();
    }
    d.patch.silence();
    d.out.reset();
    std::memset (d.keys, 0, sizeof (d.keys));
    d.sustain = false;
    d.pristine = true;
    // silence() returns the voices to their power-on state; the wheel, bender and aftertouch keep
    // the positions the host last sent, so they are handed to the voices again.
    if (d.configured) d.applyLiveControls();
}

void D50Engine::setPatch (const uint8_t* raw448) noexcept
{
    auto& d = *impl;
    if (d.haveRaw && std::memcmp (d.raw, raw448, kPatchBytes) == 0) return;
    std::memcpy (d.raw, raw448, kPatchBytes);
    d.haveRaw = true;
    mode = KeyMode::decode (raw448[kPatchBlock + kKeyMode]);
    d.remap();
}

void D50Engine::noteOn (int note, float velocity, int midiChannel) noexcept
{
    auto& d = *impl;
    if (note < 0 || note > 127 || ! d.haveRaw) return;
    velocity = std::clamp (velocity, 0.0f, 1.0f);

    if (mode.kind == KeyMode::Separate)
    {
        // SEPARATE: the Lower tone answers the basic channel, the Upper tone the patch's
        // MIDI Separate Rx channel (patch factor 38; 0 = off).
        int side = -1;
        if (d.sepRxChannel != 0 && midiChannel == d.sepRxChannel) side = kUpper;
        else if (midiChannel == basicChannel) side = kLower;
        if (side < 0) return;
        if (d.keys[side][note] & 2) d.patch.note_off_tone (side, note);
        d.keys[side][note] = 1;
        d.patch.note_on_tone (side, note, velocity, side == kUpper ? mode.soloUpper : mode.soloLower);
        return;
    }
    // A key struck again while the pedal holds its previous strike: that one goes to release.
    for (int side : { kUpper, kLower })
        if (d.keys[side][note] & 2) d.patch.note_off_tone (side, note);
    d.keys[kUpper][note] = d.keys[kLower][note] = 1;
    d.patch.note_on (note, velocity);
}

void D50Engine::noteOff (int note, int midiChannel) noexcept
{
    auto& d = *impl;
    if (note < 0 || note > 127) return;
    auto release = [&] (int side)
    {
        if (! (d.keys[side][note] & 1)) return;
        const bool held = d.sustain && (d.holdMode == 2 || d.holdMode == side);
        if (held) d.keys[side][note] = 2;
        else
        {
            d.keys[side][note] = 0;
            d.patch.note_off_tone (side, note);
        }
    };
    if (mode.kind == KeyMode::Separate)
    {
        if (d.sepRxChannel != 0 && midiChannel == d.sepRxChannel) release (kUpper);
        else if (midiChannel == basicChannel) release (kLower);
        return;
    }
    release (kUpper);
    release (kLower);
}

void D50Engine::setSustain (bool down) noexcept
{
    auto& d = *impl;
    d.sustain = down;
    if (down) return;
    for (int side : { kUpper, kLower })
        for (int n = 0; n < 128; ++n)
            if (d.keys[side][n] == 2)
            {
                d.keys[side][n] = 0;
                d.patch.note_off_tone (side, n);
            }
}

void D50Engine::allNotesOff() noexcept
{
    auto& d = *impl;
    d.sustain = false;
    for (int side : { kUpper, kLower })
        for (int n = 0; n < 128; ++n)
            if (d.keys[side][n] != 0)
            {
                d.keys[side][n] = 0;
                d.patch.note_off_tone (side, n);
            }
}

void D50Engine::allSoundOff() noexcept
{
    auto& d = *impl;
    d.patch.silence();
    d.out.reset();
    std::memset (d.keys, 0, sizeof (d.keys));
    d.sustain = false;
}

void D50Engine::setPitchBend (float b) noexcept
{
    impl->bend = std::clamp (b, -1.0f, 1.0f);
    impl->patch.set_bend_semis (impl->bend * (float) impl->spec.bend_range);
}

void D50Engine::setModWheel (float w) noexcept
{
    impl->wheel = std::clamp (w, 0.0f, 1.0f);
    impl->patch.set_mod_wheel (impl->wheel);
}

void D50Engine::setAftertouch (float a) noexcept
{
    impl->pressure = std::clamp (a, 0.0f, 1.0f);
    impl->patch.set_aftertouch (impl->pressure);
}

void D50Engine::setPortamento (bool on) noexcept
{
    // CC65 switches portamento for the tones the patch's Portamento Mode names; time stays the
    // patch's (CC5 writes it into the patch area).
    impl->portaOverride = on ? 1 : 0;
    impl->patch.set_porta (on, impl->spec.upper.voice.porta_time);
}

void D50Engine::resetPortamento() noexcept
{
    impl->portaOverride = -1;
    const auto& v = impl->spec.upper.voice;
    impl->patch.set_porta (v.porta_switch, v.porta_time);
}

void D50Engine::render (float* L, float* R, int n) noexcept
{
    auto& d = *impl;
    if (n <= 0) return;
    d.pristine = false;
    float tl[256], tr[256];
    int done = 0;
    while (done < n)
    {
        const int len = std::min (256, n - done);
        d.out.process (tl, tr, len, [&d] (float& l, float& r)
        {
            if (! d.configured) { l = r = 0.0f; return; }
            d.patch.next_stereo (l, r);
        });
        for (int i = 0; i < len; ++i)
        {
            L[done + i] += tl[i];
            R[done + i] += tr[i];
        }
        done += len;
    }
}

int D50Engine::activeVoiceCount() const noexcept
{
    const int u = impl->patch.tone_voices_sounding (kUpper);
    const int l = impl->patch.tone_voices_sounding (kLower);
    switch (mode.kind)
    {
        case KeyMode::Whole: return u;
        case KeyMode::Dual: return std::max (u, l);
        default: return u + l;
    }
}

int D50Engine::activeToneCount (bool upper) const noexcept
{
    return impl->patch.tone_voices_sounding (upper ? kUpper : kLower);
}
} // namespace dc
