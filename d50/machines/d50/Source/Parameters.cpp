#include "Parameters.h"
#include "ReverbNames.h"
#include <cstring>

namespace params
{

static juce::String noteName (int midiNote)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (n[((midiNote % 12) + 12) % 12]) + juce::String (midiNote / 12 - 1); // C4 = 60
}
static juce::String signedText (int v) { return v > 0 ? "+" + juce::String (v) : juce::String (v); }

// ---------------------------------------------------------------------------
const std::vector<D50Binding>& d50Bindings()
{
    static const std::vector<D50Binding> list = []
    {
        using namespace d50;
        std::vector<D50Binding> b;
        struct P { int off; const char* suffix; };
        static const P partialParams[] = {
            { partial::Coarse, "coarse" }, { partial::Fine, "fine" }, { partial::Keyfollow, "keyfollow" },
            { partial::Waveform, "wave" }, { partial::PcmWave, "pcm" }, { partial::PulseWidth, "pw" },
            { partial::TvfCutoff, "cutoff" }, { partial::TvfResonance, "reso" }, { partial::TvfKeyfollow, "tvfKf" },
            { partial::TvfEnvDepth, "tvfDepth" }, { partial::TvfT1, "tvfT1" }, { partial::TvfT2, "tvfT2" },
            { partial::TvfSustain, "tvfSus" }, { partial::TvfT5, "tvfT5" },
            { partial::TvaLevel, "level" }, { partial::TvaVelocity, "velo" }, { partial::TvaT1, "tvaT1" },
            { partial::TvaT2, "tvaT2" }, { partial::TvaSustain, "tvaSus" }, { partial::TvaT5, "tvaT5" },
        };
        for (int p = 0; p < 2; ++p)
            for (auto& pp : partialParams)
            {
                const int base = p == 0 ? (int) kUpperPartial1 : (int) kUpperPartial2;
                b.push_back ({ "d50_up" + juce::String (p + 1) + "_" + pp.suffix,
                               "D-50 Upper P" + juce::String (p + 1) + " " + partialParam (pp.off).name,
                               base + pp.off });
            }
        static const P commonParams[] = {
            { common::Structure, "structure" }, { common::PModLever, "lever" }, { common::Lfo1Wave, "lfo1Wave" },
            { common::Lfo1Rate, "lfo1Rate" }, { common::LowEqGain, "lowEq" }, { common::HighEqGain, "highEq" },
            { common::ChorusType, "chorusType" }, { common::ChorusRate, "chorusRate" },
            { common::ChorusDepth, "chorusDepth" }, { common::ChorusBalance, "chorusBal" },
            { common::PartialMute, "mute" }, { common::PartialBalance, "balance" },
        };
        for (auto& cp : commonParams)
            b.push_back ({ juce::String ("d50_uc_") + cp.suffix,
                           juce::String ("D-50 Upper ") + commonParam (cp.off).name,
                           (int) kUpperCommon + cp.off });
        const auto upperCount = b.size();
        for (size_t i = 0; i < upperCount; ++i)
        {
            const auto upper = b[i];
            b.push_back ({ upper.id.replace ("d50_u", "d50_l"), upper.name.replace ("Upper", "Lower"),
                           upper.tempOffset + int (kLowerPartial1) });
        }
        static const P patchParams[] = {
            { patch::KeyMode, "keyMode" }, { patch::SplitPoint, "split" }, { patch::UpperKeyShift, "upperShift" },
            { patch::LowerKeyShift, "lowerShift" }, { patch::BenderRange, "bender" }, { patch::ReverbType, "revType" },
            { patch::ReverbBalance, "revBal" }, { patch::TotalVolume, "volume" }, { patch::ToneBalance, "toneBal" },
        };
        for (auto& pp : patchParams)
            b.push_back ({ juce::String ("d50_pt_") + pp.suffix,
                           juce::String ("D-50 ") + patchParam (pp.off).name,
                           (int) kPatchFactors + pp.off });
        return b;
    }();
    return list;
}

juce::String formatD50Value (int offset, int v)
{
    using namespace d50;
    const int local = offset % kBlockSize;
    const auto block = blockForTempOffset (offset);
    // Value names as printed in "D-50 MIDI Implementation" *4-4 .. *4-6
    static const char* kf17[] = { "-1", "-1/2", "-1/4", "0", "1/8", "1/4", "3/8", "1/2", "5/8", "3/4", "7/8", "1",
                                  "5/4", "3/2", "2", "s1", "s2" };
    static const char* lfoSel[] = { "+1", "-1", "+2", "-2", "+3", "-3" };
    static const char* uLul[] = { "U", "L", "UL" };
    auto biasText = [] (int b) { return juce::String (b < 64 ? "<" : ">") + noteName (33 + (b & 63)); };
    auto noteChar = [] (int ch) { return "'" + juce::String::charToString (decodeChar ((uint8_t) ch)) + "'"; };
    auto offOr = [] (int x, const char* zero) { return x == 0 ? juce::String (zero) : juce::String (x); };

    if (block == Block::Patch)
    {
        static const char* keyModes[] = { "Whole", "Dual", "Split", "Separate", "Whole-S", "Dual-S",
                                           "Split-US", "Split-LS", "Separate-S" };
        static const char* chase[] = { "UL", "ULL", "ULU" };
        if (local <= 17) return noteChar (v);
        switch (local)
        {
            case patch::KeyMode: return keyModes[juce::jlimit (0, 8, v)];
            case patch::SplitPoint: return noteName (36 + v);
            case patch::PortamentoMode: case patch::HoldMode: return uLul[juce::jlimit (0, 2, v)];
            case patch::UpperKeyShift: case patch::LowerKeyShift: return signedText (v - 24);
            case patch::UpperFineTune: case patch::LowerFineTune: return signedText (v - 50);
            case patch::AftertouchBendRange: return signedText (v - 12);
            case patch::OutputMode: return juce::String (v + 1);
            case patch::ReverbType: return juce::String (v + 1) + " " + dc::kReverbNames[std::clamp (v,0,31)];
            case patch::ChaseMode: return chase[juce::jlimit (0, 2, v)];
            case 40: case 41: case 42: return v != 0 ? "ON" : "OFF";   // D-550 chase / portamento switches
            case patch::MidiTxChannel: return v == 0 ? juce::String ("Basic") : juce::String (v);
            case patch::MidiSepRxChannel: return offOr (v, "OFF");
            case patch::MidiTxProgramChange: return offOr (v, "OFF");
            default: return juce::String (v);
        }
    }
    if (block == Block::UpperCommon || block == Block::LowerCommon)
    {
        static const char* lfoWaves[] = { "TRI", "SAW", "SQU", "RND" };
        static const char* structures[] = { "1 S+S", "2 S+RM", "3 P+S", "4 P+RM", "5 S+RM(P)", "6 P+P", "7 P+RM" };
        static const char* mutes[] = { "00", "01", "10", "11" };
        static const char* sync3[] = { "OFF", "ON", "KEY" };
        if (local <= 9) return noteChar (v);
        switch (local)
        {
            case common::Structure: return structures[juce::jlimit (0, 6, v)];
            case common::PEnvL0: case common::PEnvL1: case common::PEnvL2: case common::PEnvSustain: case common::PEnvEnd:
                return signedText (v - 50);
            case common::Lfo1Wave: case common::Lfo2Wave: case common::Lfo3Wave: return lfoWaves[juce::jlimit (0, 3, v)];
            case common::Lfo1Sync: return sync3[juce::jlimit (0, 2, v)];
            case common::Lfo2Sync: case common::Lfo3Sync: return sync3[juce::jlimit (0, 1, v)];
            case common::LowEqFreq: return juce::String ((int) kLowEqFreqHz[juce::jlimit (0, 15, v)]) + " Hz";
            case common::HighEqFreq:
            {
                const float hz = kHighEqFreqHz[juce::jlimit (0, 21, v)];
                return hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz" : juce::String ((int) hz) + " Hz";
            }
            case common::HighEqQ: return juce::String (kHighEqQ[juce::jlimit (0, 8, v)], 1);
            case common::LowEqGain: case common::HighEqGain: return signedText (v - 12) + " dB";
            case common::ChorusType: {
                static const char* effects[] = { "Chorus 1", "Chorus 2", "Flanger 1", "Flanger 2", "FB Chorus", "Tremolo", "Chorus Trem", "Dimension" };
                return effects[std::clamp (v,0,7)];
            }
            case common::PartialMute: return mutes[juce::jlimit (0, 3, v)];
            default: return juce::String (v);
        }
    }
    switch (local)
    {
        case partial::Coarse: return noteName (24 + v);  // 0..72 = C1..C7, 36 = C4
        case partial::Fine: return signedText (v - 50);
        case partial::Keyfollow: return kf17[juce::jlimit (0, 16, v)];
        case partial::TvfKeyfollow: return kf17[juce::jlimit (0, 14, v)];
        case partial::LfoMode: { static const char* m[] = { "OFF", "(+)", "(-)", "A&L" }; return m[juce::jlimit (0, 3, v)]; }
        case partial::PEnvMode: { static const char* m[] = { "OFF", "(+)", "(-)" }; return m[juce::jlimit (0, 2, v)]; }
        case partial::BendMode: { static const char* m[] = { "OFF", "Keyfollow", "Normal" }; return m[juce::jlimit (0, 2, v)]; }
        case partial::Waveform: return v == 0 ? "SQU" : "SAW";
        case partial::PcmWave: return juce::String (v + 1) + " " + kPcmDisplay[juce::jlimit (0, 99, v)] + " *";
        case partial::PwVelocity: case partial::PwAftertouch: case partial::TvfBiasLevel:
        case partial::TvfAftertouch: case partial::TvaAftertouch:
            return signedText (v - 7);
        case partial::PwLfoSelect: case partial::TvfLfoSelect: case partial::TvaLfoSelect: return lfoSel[juce::jlimit (0, 5, v)];
        case partial::TvfBiasPoint: case partial::TvaBiasPoint: return biasText (v);
        case partial::TvfEnd: case partial::TvaEnd: return v == 0 ? "0" : "100";
        case partial::TvaVelocity: return signedText (v - 50);
        case partial::TvaBiasLevel: return signedText (v - 12);
        default: return juce::String (v);
    }
}

// ---------------------------------------------------------------------------
static void writeName (uint8_t* dst, int len, const char* text)
{
    for (int i = 0; i < len; ++i)
        dst[i] = (text != nullptr && i < (int) std::strlen (text)) ? d50::encodeChar (text[i]) : 0;
}

void writeInitD50Tone (uint8_t* raw) noexcept
{
    using namespace d50;
    std::fill (raw, raw + kTempSize, uint8_t (0));

    auto writePartial = [] (uint8_t* p, int waveform, int fine, int level)
    {
        using namespace partial;
        p[Coarse] = 36; p[Fine] = (uint8_t) fine; p[Keyfollow] = 11; p[LfoMode] = 1; p[PEnvMode] = 0; p[BendMode] = 2;
        p[Waveform] = (uint8_t) waveform; p[PcmWave] = 7; p[PulseWidth] = 30; p[PwVelocity] = 7; p[PwLfoSelect] = 0;
        p[PwLfoDepth] = 0; p[PwAftertouch] = 7;
        p[TvfCutoff] = 60; p[TvfResonance] = 5; p[TvfKeyfollow] = 7; p[TvfBiasPoint] = 64; p[TvfBiasLevel] = 7;
        p[TvfEnvDepth] = 40; p[TvfEnvVelocity] = 50; p[TvfEnvDepthKf] = 0; p[TvfEnvTimeKf] = 0;
        const uint8_t tvfT[5] = { 10, 40, 50, 50, 40 }, tvfL[3] = { 100, 70, 60 };
        for (int i = 0; i < 5; ++i) p[TvfT1 + i] = tvfT[i];
        for (int i = 0; i < 3; ++i) p[TvfL1 + i] = tvfL[i];
        p[TvfSustain] = 50; p[TvfEnd] = 0; p[TvfLfoSelect] = 0; p[TvfLfoDepth] = 0; p[TvfAftertouch] = 7;
        p[TvaLevel] = (uint8_t) level; p[TvaVelocity] = 70; p[TvaBiasPoint] = 64; p[TvaBiasLevel] = 12;
        const uint8_t tvaT[5] = { 5, 30, 40, 50, 45 }, tvaL[3] = { 100, 90, 85 };
        for (int i = 0; i < 5; ++i) p[TvaT1 + i] = tvaT[i];
        for (int i = 0; i < 3; ++i) p[TvaL1 + i] = tvaL[i];
        p[TvaSustain] = 80; p[TvaEnd] = 0; p[TvaVelocityFollow] = 0; p[TvaTimeKf] = 0;
        p[TvaLfoSelect] = 0; p[TvaLfoDepth] = 0; p[TvaAftertouch] = 7;
    };
    auto writeCommon = [] (uint8_t* c, const char* name, int structure)
    {
        using namespace common;
        writeName (c + Name, 10, name);
        c[Structure] = (uint8_t) structure; c[PEnvVelocity] = 0; c[PEnvTimeKf] = 0;
        c[PEnvT1] = 0; c[PEnvT2] = 10; c[PEnvT3] = 10; c[PEnvT4] = 20;
        for (int i = PEnvL0; i <= PEnvEnd; ++i) c[i] = 50;
        c[PModLfoDepth] = 0; c[PModLever] = 30; c[PModAftertouch] = 0;
        c[Lfo1Wave] = 0; c[Lfo1Rate] = 55; c[Lfo1Delay] = 30; c[Lfo1Sync] = 0;
        c[Lfo2Wave] = 0; c[Lfo2Rate] = 40; c[Lfo2Delay] = 0; c[Lfo2Sync] = 0;
        c[Lfo3Wave] = 0; c[Lfo3Rate] = 30; c[Lfo3Delay] = 0; c[Lfo3Sync] = 0;
        c[LowEqFreq] = 4; c[LowEqGain] = 12; c[HighEqFreq] = 14; c[HighEqQ] = 3; c[HighEqGain] = 12;
        c[ChorusType] = 0; c[ChorusRate] = 40; c[ChorusDepth] = 50; c[ChorusBalance] = 40;
        c[PartialMute] = 3; c[PartialBalance] = 50;
    };

    writePartial (raw + kUpperPartial1, 1, 50, 90);
    writePartial (raw + kUpperPartial2, 0, 53, 70);
    writeCommon (raw + kUpperCommon, "INIT UPPER", 0);
    writePartial (raw + kLowerPartial1, 1, 50, 90);
    writePartial (raw + kLowerPartial2, 0, 47, 80);
    writeCommon (raw + kLowerCommon, "INIT LOWER", 2);

    using namespace patch;
    uint8_t* p = raw + kPatchFactors;
    writeName (p + Name, 18, "LA INIT");
    p[KeyMode] = 0; p[SplitPoint] = 24; p[PortamentoMode] = 0; p[HoldMode] = 2;
    p[UpperKeyShift] = 24; p[LowerKeyShift] = 24; p[UpperFineTune] = 50; p[LowerFineTune] = 50;
    p[BenderRange] = 2; p[AftertouchBendRange] = 12; p[PortamentoTime] = 0; p[OutputMode] = 0;
    p[ReverbType] = 2; p[ReverbBalance] = 30; p[TotalVolume] = 85; p[ToneBalance] = 50;
    p[ChaseMode] = 0; p[ChaseLevel] = 50; p[ChaseTime] = 50;
    p[MidiTxChannel] = 0; p[MidiSepRxChannel] = 0; p[MidiTxProgramChange] = 0;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    constexpr int version = 1;

    // Switches are two-option choice parameters: JUCE's bool parameter keeps the raw float a host
    // writes (e.g. 0.54), which then fails state-restore checks in pluginval.
    auto switchParam = [&] (const String& pid, const String& name, bool def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid, version }, name, StringArray { "Off", "On" }, def ? 1 : 0));
    };
    auto intParam = [&] (const String& pid, const String& name, int lo, int hi, int def,
                         std::function<String (int, int)> fmt = nullptr)
    {
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { pid, version }, name, lo, hi, def,
                                                         AudioParameterIntAttributes().withStringFromValueFunction (fmt)));
    };

    // ---- Global ----
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id::masterVolume, version }, "Master Volume",
                                                       NormalisableRange<float> (-60.0f, 6.0f, 0.1f), -10.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    switchParam (id::sysexRx, "SysEx Receive (D-50)", true);
    intParam (id::sysexChannel, "D-50 SysEx Channel", 1, 16, 1);

    // ---- Per-engine mixer and keyboard zones (all play modes) ----
    auto panText = [] (int v, int) { return v == 0 ? String ("C") : (v < 0 ? "L" + String (-v) : "R" + String (v)); };
    auto noteText = [] (int v, int) { return noteName (v); };
    
    {
        const String pre =  "D-50 ";
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id::d50Level, version }, pre + "Engine Level",
                                                           NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f,
                                                           AudioParameterFloatAttributes().withLabel ("dB")));
        intParam (id::d50Pan, pre + "Engine Pan", -50, 50, 0, panText);
        intParam (id::d50Transpose, pre + "Engine Transpose", -24, 24, 0,
                  [] (int v, int) { return signedText (v); });
        intParam (id::d50KeyLow, pre + "Zone Low Key", 0, 127, 0, noteText);
        intParam (id::d50KeyHigh, pre + "Zone High Key", 0, 127, 127, noteText);
    }

    // ---- D-50 (stored in the temporary area) ----
    uint8_t init[d50::kTempSize];
    writeInitD50Tone (init);
    for (auto& b : d50Bindings())
    {
        const int off = b.tempOffset;
        intParam (b.id, b.name, 0, d50::maxValueForTempOffset (off), init[off],
                  [off] (int v, int) { return formatD50Value (off, v); });
    }

    intParam (id::performanceMod, "Mod Wheel (CC1)", 0, 127, 0);
    intParam (id::performanceBend, "Pitch Bend (14 bit)", 0, 16383, 8192);
    intParam (id::sepRxChannel, "D-50 Separate Rx Channel", 1, 16, 2);
    return layout;
}

// ---------------------------------------------------------------------------
const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list {
        { "LA Init", {} },
        { "Glass Choir", {{ "d50_pt_keyMode", 1 }, { "d50_uc_structure", 2 }, { "d50_up1_pcm", 12 }, { "d50_up2_cutoff", 55 }, { "d50_uc_chorusBal", 70 }, { "d50_pt_revBal", 55 }, { "d50_lc_structure", 0 }, { "d50_lp1_tvaT1", 58 }, { "d50_lp2_tvaT1", 62 }} },
        { "Night Brass", {{ "d50_up1_tvfT1", 35 }, { "d50_up1_tvfDepth", 60 }, { "d50_up2_wave", 1 }, { "d50_up1_cutoff", 48 }, { "d50_up2_cutoff", 54 }} },
        { "Ring Bells", {{ "d50_uc_structure", 1 }, { "d50_up2_coarse", 43 }, { "d50_up2_fine", 57 }, { "d50_up1_tvaSus", 0 }, { "d50_up2_tvaSus", 0 }, { "d50_up1_tvaT2", 70 }, { "d50_up2_tvaT2", 65 }, { "d50_pt_revBal", 50 }} },
        { "Polar Pad", {{ "d50_pt_keyMode", 1 }, { "d50_lc_structure", 0 }, { "d50_pt_lowerShift", 12 }, { "d50_up1_tvaT1", 49 }, { "d50_up2_tvaT1", 53 }, { "d50_lp1_tvaT1", 44 }, { "d50_lp2_tvaT1", 60 }, { "d50_uc_chorusBal", 72 }, { "d50_pt_revBal", 55 }} }
    };
    return list;
}
} // namespace params


