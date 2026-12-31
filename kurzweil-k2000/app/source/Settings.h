#pragma once
// The setup page: which original ROMs are there, the machine's memory, the display, the level, licence.
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

#include "Theme.h"

class K2Processor;

class SettingsPage : public juce::Component, private juce::Timer {
public:
    explicit SettingsPage(K2Processor&);
    void open();
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}  // else the panel below gets it
    void importRoms(const juce::Array<juce::File>&);

private:
    void timerCallback() override;
    void showChoices();
    void chooseRoms();
    K2Processor& processor_;
    juce::TextButton roms_{"Add ROM files..."}, restart_{"Restart machine"}, erase_{"Erase memory..."}, devices_{"Audio and MIDI..."};
    std::array<juce::TextButton, 5> os_;  // as in kOsVersions
    std::array<juce::TextButton, 2> looks_;   // of the display: light, dark
    std::array<juce::TextButton, 4> boosts_;  // as the parameter's choices
    std::array<juce::TextButton, 2> converters_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::SharedResourcePointer<Lettering> letters_;
    juce::String report_;
    juce::StringArray missing_;
};
