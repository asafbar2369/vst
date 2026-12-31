#pragma once
// The settings page, over the panel: the ROM folder, the machine's memory, licence.
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

#include "Lettering.h"

class K2Processor;

class SettingsPage : public juce::Component {
public:
    explicit SettingsPage(K2Processor&);
    ~SettingsPage() override;
    void open();
    std::function<void()> onVisibility;
    void visibilityChanged() override { if (onVisibility) onVisibility(); }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}  // else the panel below gets it

private:
    void showChoices();
    void chooseFolder();
    struct Look : juce::LookAndFeel_V4 {
        juce::Font getTextButtonFont(juce::TextButton&, int) override { return letters->slanted(15); }
        juce::SharedResourcePointer<Lettering> letters;
    } look_;
    K2Processor& processor_;
    juce::TextButton folder_{"Choose the ROM folder..."}, restart_{"Restart machine"}, erase_{"Erase memory..."}, close_{"Close"};
    std::array<juce::TextButton, 5> os_;  // as in kOsVersions
    std::array<juce::TextButton, 2> looks_;   // of the display: light, dark
    std::array<juce::TextButton, 2> colours_;  // of the case: black, indigo
    std::array<juce::TextButton, 4> boosts_;  // as the parameter's choices
    std::array<juce::TextButton, 2> converters_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::String error_;
};
