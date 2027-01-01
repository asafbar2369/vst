// A plain control window made of JUCE's stock components: every knob, button and light of the
// instrument, its keyboard and wheels. It is not a faceplate; a designed one attaches to the same
// parameters and to Processor's public functions.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PresetBrowser.h"
#include "Processor.h"
#include <juce_audio_utils/juce_audio_utils.h>

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    PresetBrowser& presetBrowser() { return presets; }

private:
    struct Knob : juce::Slider { std::function<void()> menu; void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (menu) menu(); } else juce::Slider::mouseDown (e); } };
    void timerCallback() override;
    void knobMenu (int);

    Processor& proc;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::Label> labels;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::ComboBox programs, unit;
    juce::TextButton load { "Load programs..." }, save { "Save programs..." }, power { "Power off/on" };
    juce::Label display, status;
    juce::TextEditor missing;
    juce::TextButton search { "Search again" };
    juce::MidiKeyboardComponent keys;
    PresetBrowser presets;
    bool focusAtStart;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this };
    struct Title { juce::String text; juce::Rectangle<int> area; };
    juce::Array<Title> titles;
};
