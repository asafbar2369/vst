// Voices, performances and MIDI. Runs at the hardware's 31.25 kHz; Synth resamples to the host rate.
#pragma once
#include "Calibration.h"
#include "Laws.h"
#include "Effects.h"
#include "ChipEffects.h"
#include "Waves.h"
namespace ws {
constexpr int kMaxVoices = 32;

enum class MidiMode : uint8_t { Omni, Poly, Multi, Mono };
struct Globals {
    Model model = Model::SR; MidiMode midiMode = MidiMode::Omni; int basicChannel = 0, multiset = 0;
    float masterTuneCents = 0; int transpose = 0, bendRange = 2, velocityCurve = 3; bool seqMidiSync = false;
    int midi1Cc = 2, midi2Cc = 3; bool fxBypass = false, fxSwitchIsMod = true;
    struct Analog { float level = 0; int bus = 0; bool operator==(const Analog&) const = default; } analog[2];
    bool operator==(const Globals&) const = default;
};

class Engine {
public:
    Engine();
    void reset();
    void setLibrary(Library* l);                      // not owned; the caller keeps it alive until it is replaced
    void setChipEffects(ChipEffects* e) { chipFx = e; loadFx(); } const ChipEffects* chipEffects() const { return chipFx; }   // likewise; null: the behavioural effects
    void setWaves(const WaveSet* w);                  // likewise; sounding voices stop
    Library* library() const { return lib; }
    void setGlobals(const Globals&); const Globals& globals() const { return g; }
    void setTempo(float t) { bpm = std::clamp(t, 10.0f, 999.0f); }
    void setCalibration(const Calibration& c) { cal = c; }
    // Programs
    void selectPerformance(int bank, int num, int channel = 0);
    void selectFromHost(int bank, int num) { selectPerformance(bank, num); ++pcCount; }
    void setPerformanceBuffer(const uint8_t* perf181); const uint8_t* performanceBuffer() const { return slot[0].perf; }
    void setPatchBuffer(int bank, int num, const uint8_t* patch426);   // edited patch; bank < 0 leaves edit mode
    void patchChanged(int bank, int num);             // refreshes sounding voices
    int currentBank() const { return slot[0].bank; } int currentNumber() const { return slot[0].num; }
    int programChanges() const { return pcCount; }    // counts selections that did not come from the control layer
    void setMuteMask(int m) { muteMask = m; } void setSoloPart(int p) { soloPart = p; } void setSoloStep(int s) { soloStep = s; }
    // MIDI
    void midi(uint8_t status, uint8_t d1, uint8_t d2);
    void noteOn(int ch, int note, int vel); void noteOff(int ch, int note); void allNotesOff(bool hard);
    void setJoystick(float x, float y);               // -1..1, right = C, up = B
    // Audio, n <= kBlock internal samples. in may be null.
    void render(float* const* out4, const float* const* in2, int n);
    float bend() const { return channel[size_t(uiChannel())].bend; } float wheel() const { return channel[size_t(uiChannel())].wheel; } int uiChannel() const { return g.midiMode >= MidiMode::Multi ? g.basicChannel : 0; }
    uint32_t heldKeys(int word) const { uint32_t m = 0; for (const auto& c : channel) for (int i = 0; i < 32; ++i) if (c.held[size_t(word * 32 + i)]) m |= 1u << i; return m; }
    int activeVoices() const;
    struct Display { float x = 0, y = 0; int step = -1; };
    Display display() const { return disp; }
private:
    struct Params { std::array<int16_t, pf::Count> g; std::array<std::array<int16_t, wf::Count>, 4> w; std::array<int16_t, 4> num, bank; std::array<uint16_t, 7> mixTicks; std::array<std::array<float, 2>, 4> mixStep, lfoStep; };
    struct Channel { float wheel = 0, at = 0, bend = 0, volume = 1, pedal = 0, midi1 = 0, midi2 = 0, jx = 0, jy = 0; bool sustain = false; int bankLsb = 0; std::array<uint8_t, 128> held{}; std::array<float, 128> poly{}; std::array<uint32_t, 128> order{}; };
    struct Slot { uint8_t perf[kPerfSize]{}; int bank = 0, num = 0; bool on = true; float level = 1; };
    struct Env { int stage = 0; float level = 0, from = 0, to = 0, phase = 0, step = 0; float rate[5]{}; };   // stages 0..2, 3 sustain, 4 release, 5 done
    struct Lfo { float inc = 0, phase = 0, depth = 0, value = 0, rnd = 0; int delay = 0, fade = 0; };
    struct Osc { const Sample* s = nullptr; double pos = 0; double inc = 0; float gain = 1, semis = 0; int input = 0; bool done = true, fixed = false; float level = 0, cutoff = 0; };
    struct Voice {
        bool on = false, stolen = false; int hw = 0; float kill = 1; Osc osc, old; float fade = 1, fadeInc = 0;                         // crossfade from old to osc
        bool isSeq = false; int seqBank = 0, seq = 0, step = 0, dir = 1, loops = 0; double stepLeft = 0; bool seqEnd = false, dynamic = false; int oscStep = -1;
        Env amp, eg; Lfo lfo[2]; float ramp = 0, rampStep = 0, rampAmt = 0, slope = 0; float gain = 0, gainFrom = 0, gainTo = 0, pitch = 60, pitchFrom = 60, pitchTo = 60;   // stepped from slow tick to slow tick
        float detune = 0, ampOut = 0, ampTarget = 0, ampStep = 0, cut = 1, cutTarget = 1, cutStep = 0;                                        // the chip's ramps
        float f[4]{}, fx1 = 0, hp = 0, pole = 2; float busGain[4]{}, busTarget[4]{};
    };
    struct Chip { uint32_t stamp = 0; int group = -1, wave = 0; bool active = false, pedal = false; float phase[2]{}, rnd[2]{}; };                          // one of the 32 voices of the tone generator
    struct Group {
        bool on = false, held = false, dying = false, released = false, legato = false; int ch = 0, slotIx = 0, part = 0, note = 60, vel = 100; uint32_t age = 0;
        float delay = 0, offDelay = -1, kill = 1; Params p; int patchBank = 0, patchNum = 0;
        bool fresh = true; int mixSeg = 0, mixCount = 0, mixLoops = 0; float mx = 0.5f, my = 0.5f, dx = 0, dy = 0, fx = 0.5f, fy = 0.5f; float mixGain[4] = { 1, 0, 0, 0 }; Voice v[4]; int waves = 1;   // mixSeg: 0..2 forward, 3..5 back, 6 release, -1 at rest
    };
    // The operating system's random source: one 16-bit shift register for all voices that moves by one bit per draw, so successive values are related
    int nextRandom() { rng = uint16_t(rng << 1 | ((rng >> 15 ^ rng >> 14 ^ rng >> 11 ^ rng >> 3) & 1)); return int8_t(rng >> 8); }
    friend struct EngineProbe;                                  // tests: control values of the sounding voices
    const uint8_t* patchData(int bank, int num) const;
    void decode(const uint8_t* patch, Params&) const;
    void startNote(int slotIx, int ch, int note, int vel);
    void startPart(int slotIx, int part, int ch, int note, int vel);
    void startVoice(Group&, int w);
    void setOsc(Group&, int w, Osc&, int waveNum, float semis, float gain);
    void startStep(Group&, int w, int step, float xfadeTicks);
    void tickSequence(Group&, int w, float dt);
    void releaseGroup(Group&); void killGroup(Group&); void freeVoice(Group&, int w); void endVoice(Group&, int w); void takeVoice(Group&, int w); int index(const Group& x) const { return int(&x - group.data()); }
    void monoRelease(int slotIx, int ch, int note);
    int  pickHeld(const uint8_t* part, int ch) const;
    void begin(Group&); void fastTick(Group&, int w, bool start); void slowTick(Group&, int steps, bool start);
    void mixSegment(Group&, int seg); void tickMix(Group&);
    void startEnv(Env&, const std::array<int16_t, wf::Count>&, bool amp, const Group&); void nextStage(Env&, const std::array<int16_t, wf::Count>&, bool amp); void tickEnv(Env&, const std::array<int16_t, wf::Count>&, bool amp);
    void tickLfo(Lfo&, const std::array<int16_t, wf::Count>&, int which, const float* src, int steps);
    int seqStepFromMod(const Voice&, const float* src) const;
    void sources(const Group&, const Voice&, float* s) const;
    void renderVoice(Group&, int w, const float* const* in, float* const* bus, int n, float* sync, bool master, bool slave, float gainNow);
    float slopePitch(const Group&, int w) const; float basePitch(const Group&, int w) const; static int ticks(int index) { return kRateTab[size_t(std::clamp(index, 0, 99))]; }
    const Channel& chan(int ch) const { return channel[size_t(ch)]; }
    int route(int ch) const;
    void loadFx(); void loadMultiset();
    float velocity(int v) const;

    Library* lib = nullptr; const WaveSet* waves = nullptr; Globals g; Calibration cal; std::array<Channel, 16> channel; std::array<Slot, 16> slot; std::array<Group, 64> group; std::array<Chip, kMaxVoices> chip;
    uint8_t editPatch[kPatchSize]{}; int editBank = -1, editNum = -1; EffectsUnit fx; ChipEffects* chipFx = nullptr; int fxChannel = 0;
    uint32_t clock = 0; uint16_t rng = 0x5555; int muteMask = 0, soloPart = -1, soloStep = -1; float lastVel = 0, lastKey = 0; int pcCount = 0; float bpm = 120; bool fxSwitch = true, fxToggle = true; float fastAt = 0, seqAt = 0; int fastCount = 0; bool busy = false; Display disp;
    std::array<float, 4097> poleTab; std::vector<float> interp;
};

struct MidiEvent { int offset; uint8_t s, d1, d2; };

// Band-limited conversion between the engine rate and the host rate.
class Resampler {
public:
    static constexpr int kPhases = 256;
    void design(double from, double to, bool holdImages);
    void reset() { std::fill(hist.begin(), hist.end(), 0.0f); }
    int taps() const { return n; }
    float read(const float* newest, double frac) const {   // newest[0], newest[-1], ...; frac in 0..1 past newest - taps/2
        const double p = frac * kPhases; const int i = int(p); const float f = float(p - i); const float* a = &tab[size_t(i * n)]; const float* b = a + n; float s = 0;
        for (int k = 0; k < n; ++k) s += newest[-k] * (a[k] + f * (b[k] - a[k]));
        return s;
    }
private:
    int n = 32; std::vector<float> tab, hist;
};

class Synth {
public:
    Engine engine;
    void prepare(double hostRate, bool vintageDac); void reset(); void setVolume(float v) { volume = std::clamp(v, 0.0f, 1.0f); }
    int latencySamples() const { return latency; }
    static float dacWord(float);                                // full scale 1
    // out: 4 channels, in: 2 channels or null. Never allocates. Events sorted by offset.
    // The engine always advances in ticks of 16 samples (0.5 ms), so the result does not depend on the host's block size.
    void process(float* const* out4, const float* const* in2, int n, const MidiEvent* ev, int numEv);
private:
    float volume = 1, gain = 1, glide = 1; double rate = 44100, step = 31250.0 / 44100, pos = 0, inPos = 0; int latency = 0; bool dac = true; Resampler up, down;
    void deliver(double time);
    static constexpr int kSlice = 256, kTick = 16, kQueue = 2048; struct Pending { double t; uint8_t s, d1, d2; }; std::array<Pending, size_t(kQueue)> queue; int queued = 0;
    std::array<std::array<float, size_t(kTick)>, 4> block{}; std::array<std::array<float, size_t(kTick)>, 2> inBlock{}; int blockPos = kTick;
    std::array<std::vector<float>, 4> hist; std::array<std::vector<float>, 2> inHist, inRate; int inTaps = 0;
};
}
