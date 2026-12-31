// Constant tables shared by the engine, the SysEx codec and the editors.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <vector>
#include <array>
#include <cstdint>
#include <initializer_list>
namespace ws {
enum class FxKind : uint8_t { Int, Mix100, MixSmall, ModSrc, Factor, Bus, Control, OnOff, LfoRate, LfoShape, Split, Freq, PhaseMix };
struct FxParam { const char* name; int16_t lo, hi; FxKind kind; };
struct FxBits { uint8_t byte, bit; int8_t len; int8_t index; uint8_t shift; };   // len < 0: sign extended
struct FxGroup { const FxParam* params; int numParams; const FxBits* bits; int numBits; };
constexpr int kMaxFxParams = 12;
struct FxType { const char* name; int group; std::array<int16_t, kMaxFxParams> defaults; };

extern const std::array<int, 100> kRateTab;          // envelope / LFO time index -> update ticks (Korg RATE_TAB)
extern const std::array<float, 100> kFxLfoHz;        // effect LFO rates as displayed
extern const std::array<float, 19> kSplitHz;
extern const std::array<float, 30> kEqHz;
extern const std::array<const char*, 43> kFactorNames;
extern const std::array<float, 43> kFactors;
extern const std::array<FxGroup, 31> kFxGroups;
extern const std::array<FxType, 56> kFxTypes;
constexpr int kNumWaveNames = 486;
extern const std::array<const char*, kNumWaveNames> kWaveNames;   // wave 32 + i; the last two are the analog inputs

constexpr int kFirstWave = 32;
constexpr int kLastOriginalWave = 396;               // the 1990 keyboard has 32..396 (365 waves)
constexpr int kInput1Wave = 516, kInput2Wave = 517, kPcmWaves = kInput1Wave - kFirstWave;

inline constexpr const char* kBankNames[12] = { "RAM1", "RAM2", "RAM3", "ROM4", "ROM5", "ROM6", "ROM7", "ROM8", "ROM9", "ROM10", "ROM11", "CARD" };
inline constexpr const char* kModSrcNames[13] = { "LINEAR KBD", "CENTERED KBD", "LINEAR VEL", "EXPO VEL", "LFO1", "LFO2", "ENV1", "AFTERTOUCH", "AT+MWHEEL", "MOD WHEEL", "MIDI1", "MIDI2", "MOD PEDAL" };
inline constexpr const char* kFxModNames[16] = { "NONE", "WHEEL", "AT", "VEL", "KEY", "ENV", "KEYDN", "FSW", "FSWTOG", "PEDAL", "MIDI1", "MIDI2", "WH+AT", "JOY-X", "JOY-Y", "-" };
inline constexpr const char* kLfoShapeNames[5] = { "TRI", "SQUARE", "SAW", "RAMP", "RANDOM" };
inline constexpr const char* kLoopNames[7] = { "OFF", "0->3", "1->3", "2->3", "0<->3", "1<->3", "2<->3" };
inline constexpr const char* kScaleNames[16] = { "EQUAL1", "EQUAL2", "PURE MAJ", "PURE MIN", "USER1", "USER2", "USER3", "USER4", "USER5", "USER6", "USER7", "USER8", "USER9", "USER10", "USER11", "USER12" };
inline constexpr const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}
