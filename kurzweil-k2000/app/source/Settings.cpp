#include "Settings.h"

#include "Processor.h"

SettingsPage::SettingsPage(K2Processor& p) : processor_(p) {
    for (auto* b : {&roms_, &restart_, &erase_}) addAndMakeVisible(b);
    roms_.onClick = [this] { chooseRoms(); };
    if (p.isStandalone()) addAndMakeVisible(devices_);
    devices_.onClick = [this] {  // JUCE's window has them behind a button of its title bar, which the panel hides
        auto* window = getTopLevelComponent();
        for (auto* child : window->getChildren())
            if (auto* b = dynamic_cast<juce::Button*>(child); b && b->getButtonText() == "Options") {
                b->setBounds(window->getLocalArea(&devices_, devices_.getLocalBounds()).withHeight(0).translated(0, devices_.getHeight()));  // its menu opens there
                b->triggerClick();
            }
    };
    restart_.onClick = [this] { processor_.restartMachine(); };
    erase_.onClick = [this] {
        const juce::Component::SafePointer<SettingsPage> self(this);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Erase memory",
                                           "Your own programs, setups and songs in the K2000's memory will be lost. This cannot be undone.", "Erase", "Cancel", this,
                                           juce::ModalCallbackFunction::create([self](int ok) {
                                               if (ok && self) self->processor_.eraseMemory();
                                           }));
    };
    constexpr const char* kNames[] = {"v1.2TS (original)", "K2VX v5.00", "v1.0", "v6.0", "None"};
    for (size_t i = 0; i < os_.size(); ++i) {
        os_[i].setButtonText(kNames[i]);
        os_[i].onClick = [this, i] { processor_.setOs(kOsVersions[i]); };
        addAndMakeVisible(os_[i]);
    }
    for (size_t i = 0; i < looks_.size(); ++i) {
        looks_[i].setButtonText(i ? "Dark" : "Light");
        looks_[i].onClick = [this, i] {
            processor_.reloadSettings();
            processor_.settings().setValue("darkDisplay", i > 0);
            showChoices();
        };
        addAndMakeVisible(looks_[i]);
    }
    const auto choices = [this](auto& buttons, const char* id) {
        auto* parameter = processor_.params().getParameter(id);
        for (size_t i = 0; i < buttons.size(); ++i) {
            buttons[i].setButtonText(parameter->getAllValueStrings()[int(i)]);
            buttons[i].onClick = [this, i, parameter] {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost(parameter->convertTo0to1(float(i)));
                parameter->endChangeGesture();
                showChoices();
            };
            addAndMakeVisible(buttons[i]);
        }
    };
    choices(boosts_, "boost");
    choices(converters_, "converters");
}

void SettingsPage::showChoices() {
    const bool on = processor_.withEngine([](k2::app::Engine&) {});
    restart_.setEnabled(on);
    erase_.setEnabled(on);
    const auto os = processor_.os();
    for (size_t i = 0; i < os_.size(); ++i) {
        os_[i].setEnabled(on && processor_.hasOs(kOsVersions[i]));
        os_[i].setToggleState(os == kOsVersions[i], juce::dontSendNotification);
    }
    const auto show = [this](auto& buttons, const char* id) {
        const int now = juce::roundToInt(processor_.params().getRawParameterValue(id)->load());
        for (size_t i = 0; i < buttons.size(); ++i) buttons[i].setToggleState(now == int(i), juce::dontSendNotification);
    };
    show(boosts_, "boost");
    show(converters_, "converters");
    for (size_t i = 0; i < looks_.size(); ++i) looks_[i].setToggleState(processor_.settings().getBoolValue("darkDisplay", false) == (i > 0), juce::dontSendNotification);
    if (const auto missing = processor_.missing(); missing != missing_) {
        missing_ = missing;
        repaint();
    }
}

void SettingsPage::open() {
    report_ = {};
    missing_ = processor_.missing();
    showChoices();
    startTimer(300);
    repaint();
}

void SettingsPage::timerCallback() {
    if (!isVisible()) return stopTimer();
    showChoices();
}

void SettingsPage::importRoms(const juce::Array<juce::File>& files) {
    processor_.importRoms(files, report_);
    showChoices();
    repaint();
}

void SettingsPage::chooseRoms() {
    chooser_ = std::make_unique<juce::FileChooser>("The K2000's ROM files, or a .zip with them", juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("Downloads"));
    using Browser = juce::FileBrowserComponent;
    chooser_->launchAsync(Browser::openMode | Browser::canSelectFiles | Browser::canSelectMultipleItems, [this](const juce::FileChooser& c) {
        if (!c.getResults().isEmpty()) importRoms(c.getResults());
    });
}

void SettingsPage::resized() {
    roms_.setBounds(20, 226, 150, 28);
    for (size_t i = 0; i < os_.size(); ++i) os_[i].setBounds(20 + 118 * int(i), 290, 114, 26);
    restart_.setBounds(660, 40, 150, 28);
    erase_.setBounds(660, 76, 150, 28);
    devices_.setBounds(660, 262, 150, 28);
    for (size_t i = 0; i < looks_.size(); ++i) looks_[i].setBounds(760 + 90 * int(i), 130, 86, 26);
    for (size_t i = 0; i < boosts_.size(); ++i) boosts_[i].setBounds(760 + 90 * int(i), 166, 86, 26);
    for (size_t i = 0; i < converters_.size(); ++i) converters_[i].setBounds(760 + 90 * int(i), 202, 86, 26);
}

void SettingsPage::paint(juce::Graphics& g) {
    using namespace theme;
    section(g, getLocalBounds().toFloat());
    const auto line = [&](const juce::String& text, int x, int y, int width, int height, Colour colour, float size = 15) {
        g.setColour(colour);
        g.setFont(letters_->regular(size));
        g.drawFittedText(text, x, y, width, height, juce::Justification::topLeft, juce::jmax(1, height / 17), 1);
    };
    const auto title = [&](const char* text, int x, int y) {
        g.setColour(accent);
        g.setFont(letters_->bold(17));
        g.drawText(text, x, y, 500, 22, juce::Justification::centredLeft);
    };
    title("Original ROMs", 20, 10);
    const struct { const char* name; const char* start; const char* without; } sockets[] = {
        {"Operating system v3.87C (Calvin)", "eng387", "nothing runs without it"},
        {"Setup ROM (the factory programs)", "su", "no factory sounds; three Init programs to start from"},
        {"Sample ROMs, 8 MB in eight files", "pcm", "keymaps are silent; oscillators and your own samples play"},
        {"Effects unit (DigiTech DSP-256XL)", "fx", "no effects; the mix is dry"},
        {"Display characters", "lcd_font", "shown in this program's own plain letters"}};
    int y = 38;
    for (const auto& s : sockets) {
        int gone = 0;
        for (const auto& m : missing_) gone += m.startsWith(s.start);
        g.setColour(gone ? red : second);
        g.fillEllipse(22, float(y + 6), 8, 8);
        line(s.name, 38, y, 300, 20, ivory);
        line(gone ? "missing: " + juce::String(s.without) : juce::String("original, checked"), 342, y, 300, 34, gone ? Colour(0xffffb454) : dim, 14);
        y += 36;
    }
    line(report_.isNotEmpty() ? report_ : "Files, folders and .zip files, also dropped on the window. Once is enough: the ROMs are kept for all instances.", 180, 224, 440, 34, report_.isNotEmpty() ? accent : dim, 14);
    line("Setup ROM in the machine. Each has a memory of its own.", 20, 266, 600, 20, dim, 14);

    title("Machine", 660, 10);
    line("Power off and on. The memory stays.", 824, 45, 400, 20, dim);
    line("Back to the factory's memory.", 824, 81, 400, 20, dim);
    line("Display", 660, 134, 90, 20, ivory);
    line("Level", 660, 170, 90, 20, ivory);
    line("Converters", 660, 206, 90, 20, ivory);
    line("Boost of the mix; peaks are held below full scale. Converters at 18 bit: as the K2000's own.", 660, 236, 570, 20, dim, 14);
    line(processor_.isStandalone() ? "The audio interface and the MIDI inputs. The K2000's memory is saved every minute and on closing."
                                   : "The K2000's memory, samples and disks are saved in the DAW's project.", processor_.isStandalone() ? 824 : 660, 258, 560, 34, dim, 14);
    line("Drag a held key downward to press it harder. A right click presses a button together with its neighbour, or holds a foot switch. The mouse wheel over the display turns the data wheel. "
         "Macros 1 to 8 are the control sources MIDI 22 to 29. The floppy slot and LOAD hold the disks; files can also be dropped on the window.", 20, 332, 1380, 40, dim, 14);
    line("KURZWEIL K2000 " K2_VERSION ": an unofficial emulator, not made by, affiliated with or endorsed by Kurzweil or Young Chang; the names belong to their owners. Based on K2000 Reborn, (C) 2026 Anthony C. Bartman. "
         "Program, effect and file formats from K2VAST and KurzFiler, (C) Marc Halbr" + juce::String(juce::CharPointer_UTF8("\xc3\xbc")) + "gge, Sven Thoennissen, leonardolopezchavira. Free software under the AGPLv3, without any warranty. No ROM is part of it.", 20, 380, 1380, 40, dim, 13);
}
