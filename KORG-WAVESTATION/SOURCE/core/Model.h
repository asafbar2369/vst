// Program memory in Korg's own byte layout (Wavestation A/D Reference Guide, appendix A4), with typed access.
// Keeping the raw blocks makes SysEx round trips bit exact, unknown and reserved fields included.
#pragma once
#include "Tables.h"
#include <cstring>
#include <memory>
#include <string>
#include <vector>
namespace ws {

enum class Model : uint8_t { WAVESTATION, EX, AD, SR };
inline constexpr const char* kModelNames[4] = { "WAVESTATION", "WAVESTATION EX", "WAVESTATION A/D", "WAVESTATION SR" };
struct ModelInfo { uint32_t bankMask; bool expandedWaves, extendedFx, analogIn, joystick, keyboard; int romBankSlot; };
const ModelInfo& modelInfo(Model);

constexpr int kNumBanks = 12, kCardBank = 11;        // RAM1..3, ROM4..11, CARD
constexpr int kPerfs = 50, kPatches = 35, kSeqs = 32, kSteps = 501;
constexpr int kPerfSize = 181, kPatchSize = 426, kWsBlockSize = 8784, kFxBlockSize = 21;
constexpr int kMultisetSize = 86, kMultisetBlockSize = 1377, kMtuneBlockSize = 145;

enum class FT : uint8_t { U8, S8, U16, S16, U32 };
enum class Disp : uint8_t { Num, Signed, OnOff, ModSrc, LfoShape, Loop, Repeats, Note, Bank, Wave, FxBus, Scale, PwRange, Slope, Mix, MixY, PlayMode, VoiceMode, KeyPrio, RampTime, NumWaves, RootKey };
struct Field { const char* id; const char* label; uint16_t off; FT type; int lo, hi; Disp disp; };

int  getRaw(const uint8_t* d, const Field&);
void setRaw(uint8_t* d, const Field&, int v);

// ---- patch
namespace pf {   // patch-global field indices
enum : int { MixRate1, MixRate2, MixRate3, MixRate4, MixX0, MixX1, MixX2, MixX3, MixX4, MixY0, MixY1, MixY2, MixY3, MixY4, MixRepeats, MixLoop,
    S1Ac, S1AcAmt, S2Ac, S2AcAmt, S1Bd, S1BdAmt, S2Bd, S2BdAmt, NumWaves, HardSync, Count };
}
namespace wf {   // per-wave field indices
enum : int { Coarse, Fine, Slope, Lfo1Rate, Lfo1Amt, Lfo1Delay, Lfo1Fade, Lfo1Shape, Lfo1RateSrc, Lfo1RateAmt, Lfo1DepthSrc, Lfo1DepthAmt,
    Lfo2Rate, Lfo2Amt, Lfo2Delay, Lfo2Fade, Lfo2Shape, Lfo2RateSrc, Lfo2RateAmt, Lfo2DepthSrc, Lfo2DepthAmt,
    EgRate1, EgRate2, EgRate3, EgRate4, EgLevel0, EgLevel1, EgLevel2, EgLevel3, EgLevel4, VelEgA,
    AegRate1, AegRate2, AegRate3, AegRate4, AegLevel0, AegLevel1, AegLevel2, AegLevel3,
    PwRange, S1Pitch, S1PitchAmt, S2Pitch, S2PitchAmt, KeyFilter, S1Filter, S1FilterAmt, S2Filter, S2FilterAmt,
    VelAegA, VelAegR, KeyAegR, S1Amp, S1AmpAmt, S2Amp, S2AmpAmt, KeyPan, VelPan, Cutoff, Exciter, VelEgR, KeyEgR,
    PegAmt, PegRate, VelPegA, Level, Output, Count };
}
extern const std::array<Field, pf::Count> kPatchFields;
extern const std::array<Field, wf::Count> kWaveFields;
constexpr int kWaveOffset = 90, kWaveStride = 84;
inline const uint8_t* waveBlock(const uint8_t* patch, int w) { return patch + kWaveOffset + kWaveStride * w; }
inline uint8_t* waveBlock(uint8_t* patch, int w) { return patch + kWaveOffset + kWaveStride * w; }
inline int patchWaves(const uint8_t* patch) { return patch[86] >= 2 ? 4 : patch[86] == 1 ? 2 : 1; }   // stored as 0, 1, 2 (factory data); two waves are A and C
int  patchWaveNumber(const uint8_t* patch, int w);         // < 32: wave sequence of patchWaveBank, else PCM wave
void setPatchWaveNumber(uint8_t* patch, int w, int number);
int  patchWaveBank(const uint8_t* patch, int w);           // 0..11 in kBankNames order
void setPatchWaveBank(uint8_t* patch, int w, int bank);
void refreshDerived(uint8_t* patch, const uint8_t* saved = nullptr);   // mix slopes / counts and LFO increments, as the OS stores them.
    // With the saved patch only what depends on a changed value: some factory patches hold slopes that differ from their settings.

// ---- performance
namespace ppf { enum : int { Level, Output, LoKey, HiKey, LoVel, HiVel, Trans, Detune, Scale, ScaleKey, MidiChan, MidiProg, Sustain, Delay, Count }; }
extern const std::array<Field, ppf::Count> kPartFields;
constexpr int kPartOffset = 37, kPartStride = 18, kFxOffset = 16;
inline const uint8_t* partBlock(const uint8_t* perf, int p) { return perf + kPartOffset + kPartStride * p; }
inline uint8_t* partBlock(uint8_t* perf, int p) { return perf + kPartOffset + kPartStride * p; }
bool partUsed(const uint8_t* part);
int  partBank(const uint8_t* part);                        // 0..11
void setPartPatch(uint8_t* part, int bank, int patch);     // patch < 0 clears the part
int  partPlayMode(const uint8_t* part);                    // 1 local, 2 midi, 3 both
int  partVoiceMode(const uint8_t* part);                   // 0 poly, 1 unison retrigger, 2 unison legato
int  partKeyPriority(const uint8_t* part);                 // 0 low, 1 high, 2 last
void setPartModes(uint8_t* part, int play, int voice, int prio);

std::string getName(const uint8_t* p, int len = 16);
void setName(uint8_t* p, const std::string& s, int len = 16);

// ---- effects block
struct FxSlot { int type = 0; std::array<int, kMaxFxParams> p{}; bool operator==(const FxSlot&) const = default; };
struct FxConfig { bool series = false; int mix3 = 1, mix4 = 11, mod3 = 0, mod4 = 0, amt3 = 0, amt4 = 0; FxSlot fx[2]; bool operator==(const FxConfig&) const = default; };
void decodeFx(const uint8_t* block21, FxConfig& out);
void encodeFx(const FxConfig& in, uint8_t* block21);       // touches only bits that carry parameters
void setFxType(FxSlot& s, int type);                       // loads Korg's preset values

// ---- wave sequences
struct SeqStep { int wave = kFirstWave, coarse = 0, fine = 0, level = 99, duration = 24, xfade = 0, threshold = 127; };   // duration 500 = GATE; threshold: see seqThresholds
constexpr int kGate = 500;
struct Sequence {
    std::string name; std::vector<SeqStep> steps;
    int loopStart = 0, loopEnd = 0, loopCount = 0; bool backForth = false; int startStep = 0, modSrc = 0, modAmt = 0; bool sourceFlag = true;   // steps 0-based. sourceFlag: bit 7 of the source byte, set in most factory sequences, meaning unknown
};
// The value (0..127) of the modulation source from which a step is played: |step - start step| * floor(8192 / |amount|) / (steps on that side of
// the start step). Derived from the factory sequences, which it reproduces exactly for the static sources.
void seqThresholds(Sequence&);
int seqStartStep(const uint8_t* header, const uint8_t* wsBlock, const uint16_t* order, int count, float source);   // source -1..1
Sequence readSequence(const uint8_t* wsBlock, int seq);
int  countSteps(const uint8_t* wsBlock);
bool writeSequence(uint8_t* wsBlock, int seq, const Sequence&);   // false: more than 500 steps in the bank
// Real-time view over a block: order[] lists step indices per sequence. Rebuilding never allocates.
struct SeqIndex { std::array<uint16_t, kSteps> order{}; std::array<uint16_t, kSeqs> first{}, count{}; void rebuild(const uint8_t* wsBlock); };
struct SeqHeader { int loopStart, loopEnd, loopCount, startStep, modSrc, modAmt; bool backForth; };
SeqHeader readSeqHeader(const uint8_t* wsBlock, int seq);
SeqStep readStep(const uint8_t* wsBlock, int stepIndex);

// ---- library
struct Bank {
    bool present = false, demo = false;                     // demo: holds only this project's demonstration performances (Substitutes.h)
    uint8_t perf[kPerfs][kPerfSize]{};
    uint8_t patch[kPatches][kPatchSize]{};
    uint8_t ws[kWsBlockSize]{};
    SeqIndex index;
};
struct Library {
    Bank bank[kNumBanks];
    uint8_t multiset[kMultisetBlockSize]{};
    uint8_t mtune[kMtuneBlockSize]{};
    Library();
    void initBank(int b);
};
void initPatch(uint8_t* patch);
void initPerformance(uint8_t* perf);
void initWsBlock(uint8_t* ws);
std::string formatValue(Disp, int v);
std::string formatFx(const FxParam&, int v);
std::string waveName(int number);
}
