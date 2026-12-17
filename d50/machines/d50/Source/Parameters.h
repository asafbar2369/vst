#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "D50SysEx.h"

namespace params
{
// A host-automatable parameter that is stored inside the D-50 temporary area.
struct D50Binding
{
    juce::String id;
    juce::String name;
    int tempOffset;   // 0..447, linear offset inside the temporary area
};
const std::vector<D50Binding>& d50Bindings();
juce::String formatD50Value (int tempOffset, int value);
void writeInitD50Tone (uint8_t* raw448) noexcept;   // our own neutral tone (not a Roland factory sound)

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

namespace id
{
    inline const juce::String performanceMod { "performanceMod" }, performanceBend { "performanceBend" };
    inline const juce::String masterVolume{"masterVolume"}, sysexRx{"sysexRx"}, sysexChannel{"sysexChannel"},
        d50Level{"d50Level"}, d50Pan{"d50Pan"}, d50Transpose{"d50Transpose"}, d50KeyLow{"d50KeyLow"}, d50KeyHigh{"d50KeyHigh"},
        // MIDI function "Receive Channel in Mono Mode" (D-50 Advanced p.53): the Upper tone's channel in
        // SEPARATE when the patch's own Separate Rx channel is OFF. Appended last: host slots are by index.
        sepRxChannel{"d50SepRxChannel"};
}

// Built-in presets: original sounds made for this project.
struct Preset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values; // param id -> plain (denormalised) value
};
const std::vector<Preset>& presets();
} // namespace params
