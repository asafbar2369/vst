// SPDX-License-Identifier: AGPL-3.0-only
#include "Editor.h"

using namespace juce;

namespace {
struct Group { const char* title; std::initializer_list<int> knobs; const char* buttons; };
const Group rows[3][5] = {
    { { "Poly-Mod", { 0, 1 }, "Poly-Mod" }, { "LFO", { 2 }, "LFO" }, { "Wheel-Mod", { 3 }, "Wheel-Mod" }, { "Mixer", { 9, 10, 11 }, "" }, { "Performance", { 23, Processor::kTune, Processor::kVolume }, "Performance" } },
    { { "Oscillator A", { 4, 5 }, "Osc A" }, { "Oscillator B", { 6, 7, 8 }, "Osc B" }, { "Filter", { 12, 13, 14 }, "Filter" }, { "", {}, "" }, { "", {}, "" } },
    { { "Filter envelope", { 15, 16, 17, 18 }, "" }, { "Amplifier envelope", { 19, 20, 21, 22 }, "" }, { "Programmer", {}, "Programmer" }, { "Cassette", {}, "Cassette" }, { "", {}, "" } },
};
constexpr int kKnobW = 74, kRowH = 156;
}

Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), keys (p.keyboard, MidiKeyboardComponent::horizontalKeyboard), presets (p),
      focusAtStart (p.wrapperType == AudioProcessor::wrapperType_Standalone)
{
    for (int i = 0; i < Processor::kControls; ++i)
    {
        auto* k = knobs.add (new Knob);
        const bool wheel = i >= Processor::kPitch;
        k->setSliderStyle (wheel ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (wheel ? Slider::NoTextBox : Slider::TextBoxBelow, false, 46, 16);
        attachments.add (new AudioProcessorValueTreeState::SliderAttachment (p.params, p.control (i)->getParameterID(), *k));
        k->setTooltip (p.control (i)->getName (40) + ". Right-click: MIDI learn.");
        k->setTitle (p.control (i)->getName (40));
        k->menu = [this, i] { knobMenu (i); };
        if (i == Processor::kPitch) k->onDragEnd = [k] { k->setValue (0, sendNotificationSync); }; // the spring
        addAndMakeVisible (k);
        auto* l = labels.add (new Label ({}, wheel ? (i == Processor::kPitch ? "Pitch" : "Mod") : p.control (i)->getName (40).replace ("Poly-Mod ", "").replace ("Wheel-Mod ", "").replace ("LFO ", "").replace ("Mixer ", "").replace ("Filter ", "").replace ("Amplifier ", "").replace ("Osc A ", "").replace ("Osc B ", "").replace ("Envelope Amount", "Env Amount")));
        l->setJustificationType (Justification::centred);
        l->setFont (FontOptions (12.0f));
        addAndMakeVisible (l);
    }
    for (int i = 0; i < kNumButtons; ++i)
    {
        auto* b = buttons.add (new TextButton (kButtons[i].name));
        b->setTitle (String (kButtons[i].group) + " " + kButtons[i].name);
        b->onStateChange = [this, b, i, down = false]() mutable
        {
            if (b->isDown() == down) return;
            down = b->isDown();
            if (down) proc.click (i);
            if (auto* par = proc.params.getParameter (kButtons[i].id)) par->setValueNotifyingHost (down ? 1.0f : 0.0f); // held as long as the mouse is
        };
        addAndMakeVisible (b);
    }
    for (int i = 0; i < 40; ++i) programs.addItem ("Program " + String (i / 8 + 1) + "-" + String (i % 8 + 1), i + 1);
    programs.onChange = [this] { proc.requestProgram (programs.getSelectedId() - 1); };
    for (int i = 1; i <= 16; ++i) unit.addItem ("Unit " + String (i), i);
    unit.setTooltip ("Each unit has its own parts tolerances. Changing it runs Auto-Tune.");
    unit.onChange = [this] { proc.setUnitNumber (unit.getSelectedId()); };
    load.onClick = [this] { chooser = std::make_unique<FileChooser> ("Load a 1024 byte program memory", File(), "*.bin"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult().existsAsFile() && ! proc.loadPrograms (c.getResult())) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Programs", "That file isn't a 1024 byte program memory."); }); };
    save.onClick = [this] { chooser = std::make_unique<FileChooser> ("Save the program memory", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Programs.bin"), "*.bin"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { if (c.getResult() != File()) proc.savePrograms (c.getResult()); }); };
    power.setTooltip ("Restarts the instrument: firmware start and Auto-Tune. Programs are kept.");
    power.onClick = [this] { proc.restart(); };
    display.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 28.0f, Font::bold));
    display.setColour (Label::textColourId, Colours::red);
    display.setColour (Label::backgroundColourId, Colours::black);
    display.setJustificationType (Justification::centred);
    for (auto* c : std::initializer_list<Component*> { &programs, &unit, &load, &save, &power, &display, &status, &keys, &presets }) addAndMakeVisible (c);
    keys.setAvailableRange (p5::kLowestNote, p5::kLowestNote + p5::kKeys - 1);
    missing.setMultiLine (true);
    missing.setReadOnly (true);
    missing.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 14.0f, Font::plain));
    addChildComponent (missing);
    addChildComponent (search);
    search.onClick = [this] { proc.searchForRoms(); timerCallback(); };
    // Arrows and Enter work from wherever the focus is in this window; a listener comes before the
    // control's own use of the key. In a host the window never takes the focus by itself.
    setWantsKeyboardFocus (true);
    addKeyListener (&presets);
    for (auto* c : getChildren()) if (c != &missing) c->addKeyListener (&presets);
    setSize (1215, 3 * kRowH + 150);
    startTimerHz (20);
    timerCallback();
}

Editor::~Editor()
{
    stopTimer();
    removeKeyListener (&presets);
    for (auto* c : getChildren()) c->removeKeyListener (&presets);
}

void Editor::knobMenu (int i)
{
    PopupMenu m;
    const int cc = proc.ccFor (i);
    m.addItem ("MIDI learn (move a controller)", [this, i] { proc.learn (i); });
    m.addItem (cc >= 0 ? "Forget CC " + String (cc) : String ("No controller assigned"), cc >= 0, false, [this, i] { proc.forget (i); });
    m.showMenuAsync ({});
}

void Editor::timerCallback()
{
    const bool on = proc.running();
    missing.setVisible (! on);
    search.setVisible (! on);
    if (! on)
    {
        const auto text = "The original Prophet-5 V8.1 firmware was not found, so the instrument stays off.\n\n" + proc.romReport();
        if (missing.getText() != text) missing.setText (text, false);
        return;
    }
    for (int i = 0; i < kNumButtons; ++i)
    {
        const float l = jlimit (0.0f, 1.0f, proc.light (kButtons[i].led) * 8.0f);
        buttons[i]->setColour (TextButton::buttonColourId, findColour (TextButton::buttonColourId).interpolatedWith (Colours::red, 0.8f * l));
    }
    const int p = proc.shownProgram();
    programs.setSelectedId (p + 1, dontSendNotification);
    unit.setSelectedId (proc.unitNumber(), dontSendNotification);
    if (focusAtStart && isShowing()) { focusAtStart = false; presets.grabKeyboardFocus(); }
    presets.refresh (hasKeyboardFocus (true));
    display.setText (String (p / 8 + 1) + String (p % 8 + 1), dontSendNotification);
    const int k = proc.learningKnob();
    status.setText (k >= 0 ? "Move a controller for " + proc.control (k)->getName (40) : proc.isTuning() ? "Auto-Tune is running" : "", dontSendNotification);
}

void Editor::paint (Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (ResizableWindow::backgroundColourId));
    g.setColour (Colours::grey);
    for (const auto& t : titles) g.drawRect (t.area);
    g.setColour (Colours::white);
    g.setFont (FontOptions (13.0f, Font::bold));
    for (const auto& t : titles) g.drawText (t.text, t.area.withHeight (20).reduced (6, 0), Justification::centredLeft);
}

void Editor::resized()
{
    titles.clear();
    int y = 6;
    for (const auto& row : rows)
    {
        int x = 6;
        for (const auto& s : row)
        {
            if (s.title[0] == 0) continue;
            int count = 0;
            for (const auto& b : kButtons) count += String (b.group) == s.buttons;
            const int columns = (count + 4) / 5, nk = int (s.knobs.size());
            const int w = jmax (90, nk * kKnobW + columns * 84 + 10);
            titles.add ({ s.title, { x, y, w, kRowH - 6 } });
            int kx = x + 4;
            for (int i : s.knobs) { labels[i]->setBounds (kx, y + 22, kKnobW, 16); knobs[i]->setBounds (kx, y + 38, kKnobW, 84); kx += kKnobW; }
            int n = 0;
            for (int i = 0; i < kNumButtons; ++i)
                if (String (kButtons[i].group) == s.buttons) { buttons[i]->setBounds (kx + 2 + (n / 5) * 84, y + 22 + (n % 5) * 25, 80, 23); ++n; }
            x += w + 6;
        }
        y += kRowH;
    }
    const Rectangle<int> box { 898, 6 + kRowH, 308, kRowH - 6 };
    titles.add ({ "Presets", box });
    presets.setBounds (box.reduced (6, 4).withTrimmedTop (18));
    const int px = 1000;
    display.setBounds (px, 2 * kRowH + 12, 70, 36);
    programs.setBounds (px + 76, 2 * kRowH + 18, 130, 24);
    unit.setBounds (px + 76, 2 * kRowH + 46, 130, 24);
    load.setBounds (px, 2 * kRowH + 76, 101, 24);
    save.setBounds (px + 105, 2 * kRowH + 76, 101, 24);
    power.setBounds (px, 2 * kRowH + 104, 206, 24);
    status.setBounds (px, 2 * kRowH + 130, 250, 20);
    for (int i : { Processor::kPitch, Processor::kMod })
    {
        const int x = 10 + (i - Processor::kPitch) * 40;
        labels[i]->setBounds (x - 4, y, 46, 16);
        knobs[i]->setBounds (x, y + 16, 38, 110);
    }
    keys.setBounds (96, y + 4, getWidth() - 106, 124);
    keys.setKeyWidth (float (keys.getWidth()) / 36.0f);
    missing.setBounds (getLocalBounds().reduced (40).withTrimmedBottom (40));
    search.setBounds (missing.getX(), missing.getBottom() + 8, 140, 26);
}
