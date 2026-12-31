#include "Settings.h"

#include "Processor.h"

SettingsPage::SettingsPage(K2Processor& p) : processor_(p) {
    setLookAndFeel(&look_);
    for (auto* b : {&folder_, &restart_, &erase_, &close_}) addAndMakeVisible(b);
    folder_.onClick = [this] { chooseFolder(); };
    restart_.onClick = [this] {
        processor_.restartMachine();
        setVisible(false);
    };
    erase_.onClick = [this] {
        const juce::Component::SafePointer<SettingsPage> self(this);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Erase memory",
                                           "Your own programs, setups and songs in the K2000's memory will be lost. This cannot be undone.",
                                           "Erase", "Cancel", this, juce::ModalCallbackFunction::create([self](int ok) {
                                               if (!ok || !self) return;
                                               self->processor_.eraseMemory();
                                               self->setVisible(false);
                                           }));
    };
    close_.onClick = [this] { setVisible(false); };
    for (size_t i = 0; i < os_.size(); ++i) {
        addAndMakeVisible(os_[i]);
        os_[i].setButtonText(std::array{"VP + ROM", "v1.0", "K2000 + ROM", "v6.0", "OS v1.0C"}[i]);
        os_[i].setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffa8691a));
        os_[i].onClick = [this, i] {
            processor_.setOs(kOsVersions[i]);
            setVisible(false);
        };
    }
    for (size_t i = 0; i < looks_.size(); ++i) {
        looks_[i].setButtonText(i ? "Dark" : "Light");
        looks_[i].onClick = [this, i] {
            auto& s = processor_.settings();
            processor_.reloadSettings();
            s.setValue("darkDisplay", i > 0);
            showChoices();
        };
    }
    for (size_t i = 0; i < colours_.size(); ++i) {
        colours_[i].setButtonText(i ? "Indigo" : "Slate");
        colours_[i].onClick = [this, i] {
            auto& s = processor_.settings();
            processor_.reloadSettings();
            s.setValue("indigo", i > 0);
            showChoices();
            repaint();
        };
    }
    auto* boost = processor_.params().getParameter("boost");
    for (size_t i = 0; i < boosts_.size(); ++i) {
        boosts_[i].setButtonText(boost->getAllValueStrings()[int(i)]);
        boosts_[i].onClick = [this, i, boost] {
            boost->beginChangeGesture();
            boost->setValueNotifyingHost(boost->convertTo0to1(float(i)));
            boost->endChangeGesture();
            showChoices();
        };
    }
    auto* converters = processor_.params().getParameter("converters");
    for (size_t i = 0; i < converters_.size(); ++i) {
        converters_[i].setButtonText(converters->getAllValueStrings()[int(i)]);
        converters_[i].onClick = [this, i, converters] {
            converters->beginChangeGesture();
            converters->setValueNotifyingHost(converters->convertTo0to1(float(i)));
            converters->endChangeGesture();
            showChoices();
        };
    }
    const auto add = [this](auto& buttons) {
        for (auto& b : buttons) {
            addAndMakeVisible(b);
            b.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffa8691a));
        }
    };
    add(looks_);
    add(colours_);
    add(boosts_);
    add(converters_);
}

SettingsPage::~SettingsPage() { setLookAndFeel(nullptr); }

void SettingsPage::showChoices() {
    for (size_t i = 0; i < looks_.size(); ++i) looks_[i].setToggleState(processor_.settings().getBoolValue("darkDisplay") == (i > 0), juce::dontSendNotification);
    for (size_t i = 0; i < colours_.size(); ++i) colours_[i].setToggleState(processor_.settings().getBoolValue("indigo") == (i > 0), juce::dontSendNotification);
    const auto* converters = processor_.params().getRawParameterValue("converters");
    for (size_t i = 0; i < converters_.size(); ++i) converters_[i].setToggleState(juce::roundToInt(converters->load()) == int(i), juce::dontSendNotification);
    const auto* boost = processor_.params().getRawParameterValue("boost");
    for (size_t i = 0; i < boosts_.size(); ++i) boosts_[i].setToggleState(juce::roundToInt(boost->load()) == int(i), juce::dontSendNotification);
}

void SettingsPage::open() {
    error_ = {};
    const bool on = processor_.withEngine([](k2::app::Engine&) {});
    restart_.setEnabled(on);
    erase_.setEnabled(on);
    for (size_t i = 0; i < os_.size(); ++i) {
        os_[i].setEnabled(on && processor_.hasOs(kOsVersions[i]));
        os_[i].setToggleState(processor_.os() == kOsVersions[i], juce::dontSendNotification);
    }
    showChoices();
    setVisible(true);
    repaint();
}

void SettingsPage::chooseFolder() {
    chooser_ = std::make_unique<juce::FileChooser>("The folder with the K2000's ROM files", processor_.romFolder());
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this](const juce::FileChooser& c) {
        if (c.getResult() == juce::File()) return;
        error_ = {};
        if (processor_.setRomFolder(c.getResult(), error_)) setVisible(false);
        repaint();
    });
}

void SettingsPage::resized() {
    folder_.setBounds(80, 100, 220, 32);
    for (size_t i = 0; i < os_.size(); ++i) os_[i].setBounds(std::array{453, 387, 218, 321, 554}[i], 210, std::array{95, 60, 97, 60, 85}[i], 32);
    for (size_t i = 0; i < looks_.size(); ++i) looks_[i].setBounds(740 + 95 * int(i), 210, 85, 32);
    for (size_t i = 0; i < boosts_.size(); ++i) boosts_[i].setBounds(740 + 95 * int(i), 255, 85, 32);
    for (size_t i = 0; i < colours_.size(); ++i) colours_[i].setBounds(740 + 95 * int(i), 318, 85, 32);
    for (size_t i = 0; i < converters_.size(); ++i) converters_[i].setBounds(740 + 95 * int(i), 360, 85, 32);
    restart_.setBounds(80, 272, 220, 32);
    erase_.setBounds(80, 312, 220, 32);
    close_.setBounds(1000, 512, 120, 32);
}

void SettingsPage::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(processor_.settings().getBoolValue("indigo") ? 0xf81f2446 : 0xf8202328));
    const auto line = [&](const juce::String& text, int x, int y, int size, juce::uint32 colour) {
        g.setColour(juce::Colour(colour));
        g.setFont(look_.letters->regular(float(size)));
        g.drawFittedText(text, x, y, 1120 - x, 40, juce::Justification::topLeft, 2, 1);
    };
    const auto folder = processor_.romFolder();
    g.setColour(juce::Colour(0xfff2eddc));
    look_.letters->draw(g, "Settings", 80, 74, 28, false);
    line(folder == juce::File() ? "None chosen yet. The files of one OS version are enough, v3.87C or v1.0C; their names don't matter, and .zip files are fine." : folder.getFullPathName(), 80, 142, 15, 0xfff2eddc);
    if (error_.isNotEmpty()) line(error_, 80, 170, 15, 0xffffc060);
    else line(processor_.addForOther(), 80, 170, 15, 0xfff2eddc);
    line("OS v3.87C, setup ROM", 80, 219, 15, 0xfff2eddc);
    line("Each of these five has its own memory.", 80, 248, 15, 0xfff2eddc);
    line("Power off and on. The memory stays.", 320, 281, 15, 0xfff2eddc);
    line("Back to the factory's memory.", 320, 321, 15, 0xfff2eddc);
    line("Display", 660, 219, 15, 0xfff2eddc);
    line("Level", 660, 264, 15, 0xfff2eddc);
    line("Of the mix. The peaks are held below full scale, except at 0 dB.", 740, 294, 15, 0xfff2eddc);
    line("Color", 660, 327, 15, 0xfff2eddc);
    line("Indigo as on the K2VX.", 940, 327, 15, 0xfff2eddc);
    line("Output", 660, 369, 15, 0xfff2eddc);
    line("Converters, see the guide.", 940, 369, 15, 0xfff2eddc);
    line(processor_.isStandalone() ? "Audio and MIDI devices: the Options button at the top of the window. The memory is saved every minute and on closing."
                                   : "The K2000's memory and samples are saved in the DAW's project, and which disks are in the drives.", 80, 400, 15, 0xfff2eddc);
    line("On the panel: drag a held key downward to press it harder. A right click presses a button together with its neighbour (arrows, Chan/Bank, plus and minus, soft 1+2, 3+4, 5+6), "
         "or holds a foot switch. The mouse wheel over the display turns the Alpha Wheel. "
         "Disks: click a drive below the keyboard, or drop files on the window; then load on the Disk page.", 80, 422, 15, 0xfff2eddc);
    line("K2000 Unofficial " K2_VERSION ", an unofficial emulator. Not made by, affiliated with or endorsed by Kurzweil or Young Chang; the names belong to their owners. "
         "Based on K2000 Reborn 1.3.0, Copyright (C) 2026 Anthony C. Bartman. Free software under the AGPLv3, without any warranty.", 80, 466, 14, 0xff9aa0aa);
}
