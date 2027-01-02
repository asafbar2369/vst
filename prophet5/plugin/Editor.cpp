// SPDX-License-Identifier: AGPL-3.0-only
#include "Editor.h"

using namespace juce;

namespace {
const Colour barBack (0xff17191c), barLine (0xff2c2f34), barText (0xffd5d8dd), barDim (0xff8f959e), amber (0xffffb000), lit (0xffff4332);
constexpr int kZooms[] = { 50, 60, 70, 80, 90, 100, 110, 125, 150, 175, 200, 235 };
const Identifier zoomId ("windowZoom"), drawerId ("windowBrowser");
}

// ------------------------------------------------------------------------------------ the bar's look

BarLook::BarLook (const panel::Art& a) : art (a)
{
    setColour (ComboBox::textColourId, barText);
    setColour (ComboBox::arrowColourId, barDim);
    setColour (TextButton::textColourOffId, barText);
    setColour (TextButton::textColourOnId, amber);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1e2125));
    setColour (PopupMenu::textColourId, barText);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff3a3f47));
    setColour (TextEditor::backgroundColourId, Colour (0xff101113));
    setColour (TextEditor::textColourId, barText);
    setColour (TextEditor::outlineColourId, barLine);
}
void BarLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xff23262b).brighter (down ? 0.30f : over ? 0.14f : 0.0f)); g.fillRoundedRectangle (r, 4);
    g.setColour (b.getToggleState() ? amber.withAlpha (0.7f) : Colour (0xff3a3e45)); g.drawRoundedRectangle (r, 4, 1);
}
void BarLook::drawComboBox (Graphics& g, int w, int h, bool down, int, int, int, int, ComboBox& b)
{
    const auto r = Rectangle<float> (0, 0, float (w), float (h)).reduced (0.5f);
    g.setColour (Colour (0xff23262b).brighter (down ? 0.3f : b.isMouseOver (true) ? 0.14f : 0.0f)); g.fillRoundedRectangle (r, 4);
    g.setColour (Colour (0xff3a3e45)); g.drawRoundedRectangle (r, 4, 1);
    Path p; const float x = float (w) - 13, y = float (h) / 2; p.addTriangle (x - 4, y - 2.5f, x + 4, y - 2.5f, x, y + 3);
    g.setColour (barDim); g.fillPath (p);
}
void BarLook::positionComboBoxText (ComboBox& b, Label& l) { l.setBounds (4, 1, b.getWidth() - 24, b.getHeight() - 2); l.setFont (getComboBoxFont (b)); }

// ------------------------------------------------------------------------------------ fixed picture

void Editor::Backdrop::draw (Graphics& g)
{
    const float w = float (getWidth()), h = float (getHeight());
    const auto at = ed.caseAt().toFloat();
    // A grey studio background with the case's shadow on it.
    g.setGradientFill (ColourGradient (Colour (0xff3b3c40), w * 0.35f, at.y, Colour (0xff1f2023), w, h, true)); g.fillAll();
    for (int i = 9; i >= 0; --i)
    {
        g.setColour (Colours::black.withAlpha (0.085f));
        g.fillRoundedRectangle (Rectangle<float> (at.x, at.y, panel::kWidth, panel::kHeight).translated (1.5f, 6).expanded (float (i) * 1.7f), 3 + float (i) * 1.7f);
    }
    {
        Graphics::ScopedSaveState s (g);
        g.addTransform (AffineTransform::translation (at));
        g.reduceClipRegion (0, 0, int (panel::kWidth), int (panel::kHeight));
        ed.art->paint (g);
    }
    // The modern part.
    const float bottom = float (kBar + (ed.drawer ? kDrawer : 0));
    g.setColour (barBack); g.fillRect (0.0f, 0.0f, w, bottom);
    g.setColour (barLine); g.fillRect (0.0f, bottom - 1, w, 1.0f); if (ed.drawer) g.fillRect (0.0f, float (kBar) - 1, w, 1.0f);
    const auto& a = *ed.art;
    g.setColour (barText); g.setFont (Font (FontOptions (a.wide).withHeight (25)).withExtraKerningFactor (0.04f));
    g.drawText ("PROPHET-5", 18, 0, 130, kBar, Justification::centredLeft, false);
    g.setColour (barDim); g.setFont (a.font (17)); g.drawText ("REV 3.0", 138, 1, 70, kBar, Justification::centredLeft, false);
}
void Editor::Backdrop::paint (Graphics& g)
{
    const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (image.isNull() || std::fabs (s - scale) > 1e-5f || open != ed.drawer)
    {
        scale = s; open = ed.drawer;
        image = Image (Image::RGB, roundToInt (std::ceil (float (getWidth()) * s)), roundToInt (std::ceil (float (getHeight()) * s)), false);
        Graphics ig (image);
        ig.addTransform (AffineTransform::scale (s));
        draw (ig);
    }
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImageTransformed (image, AffineTransform::scale (1 / s));
}
void Editor::Info::paint (Graphics& g)
{
    auto r = getLocalBounds();
    g.setFont (art.font (18));
    g.setColour (barDim); g.drawText (name, r.removeFromLeft (212), Justification::centredRight, true);
    r.removeFromLeft (10);
    g.setFont (Font (FontOptions (art.wide).withHeight (23)));
    g.setColour (barText); g.drawText (value, r.removeFromLeft (64), Justification::centredLeft, false);
    g.setFont (art.font (16));
    g.setColour (barDim); g.drawText (hint, r, Justification::centredLeft, true);
}

// ------------------------------------------------------------------------------------ window

Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), keys (p.keyboard), presets (p, *art),
      focusAtStart (p.wrapperType == AudioProcessor::wrapperType_Standalone)
{
    setLookAndFeel (&look);
    drawer = bool (proc.params.state.getProperty (drawerId, true));
    addAndMakeVisible (stage);
    stage.setInterceptsMouseClicks (false, true);
    stage.addAndMakeVisible (backdrop);

    for (int i = 0; i < Processor::kControls; ++i)
    {
        Turner* k = nullptr;
        if (i == Processor::kPitch)    k = pitch = new Wheel (panel::kPitchWheel, true);
        else if (i == Processor::kMod) k = new Wheel (panel::kModWheel, false);
        else for (const auto& place : panel::kKnobPlaces) if (place.control == i) k = new Knob (place);
        turners.add (k);
        attachments.add (new AudioProcessorValueTreeState::SliderAttachment (proc.params, proc.control (i)->getParameterID(), *k));
        k->setTitle (proc.control (i)->getName (40));
        k->menu = [this, i] { knobMenu (i); };
        k->touched = [this, i] { describe (i); };
        stage.addAndMakeVisible (k);
    }
    for (int i = 0; i < kNumButtons; ++i)
        for (const auto& place : panel::kSwitchPlaces)
            if (String (place.id) == kButtons[i].id)
            {
                const String title = String (kButtons[i].group) + " " + kButtons[i].name;
                auto* b = buttons.add (new PanelSwitch (kButtons[i].name, place, kButtons[i].led >= 0));
                b->setTitle (title);
                b->touched = [this, title] { described = -1; idle = 0; info.set (title.toUpperCase(), {}, {}); };
                b->onStateChange = [this, b, i, down = false]() mutable
                {
                    if (b->isDown() == down) return;
                    down = b->isDown();
                    if (down) proc.click (i);
                    if (auto* par = proc.params.getParameter (kButtons[i].id)) par->setValueNotifyingHost (down ? 1.0f : 0.0f); // held as long as the mouse is
                };
                stage.addAndMakeVisible (b);
            }

    browse.setClickingTogglesState (false);
    browse.onClick = [this] { showBrowser (! drawer); };
    previous.setTitle ("Previous program"); next.setTitle ("Next program");
    previous.onClick = [this] { presets.step (-1); };
    next.onClick = [this] { presets.step (1); };
    programs.setTitle ("Program");
    programs.onChange = [this] { if (programs.getSelectedId() > 0) proc.requestProgram (programs.getSelectedId() - 1); };
    fillProgramList();
    init.setTitle ("INIT: a plain starting sound");
    init.setDescription ("Loads a plain sawtooth voice into the edit buffer. No stored program changes.");
    init.setColour (TextButton::textColourOffId, amber);
    init.onClick = [this] { proc.requestProgram (library::kInit); };
    audition.setTitle ("Audition: hold to hear C5, MIDI note 60");
    audition.onStateChange = [this]
    {
        if (audition.isDown() == auditioning) return;
        auditioning = audition.isDown();
        if (auditioning) proc.keyboard.noteOn (1, Processor::kAuditionNote, 0.8f); else proc.keyboard.noteOff (1, Processor::kAuditionNote, 0);
    };
    factory.onClick = [this] { factoryMenu(); };
    for (int i = 1; i <= 16; ++i) unit.addItem ("Unit " + String (i), i);
    unit.setTitle ("Unit: its own parts tolerances");
    unit.onChange = [this] { proc.setUnitNumber (unit.getSelectedId()); };
    for (int z : kZooms) zoom.addItem (String (z) + " %", z);
    zoom.setTitle ("Window size");
    zoom.onChange = [this] { if (zoom.getSelectedId() > 0) setZoom (zoom.getSelectedId() / 100.0); };
    load.onClick = [this] { chooser = std::make_unique<FileChooser> ("Load a 1024 byte program memory", File(), "*.bin"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult().existsAsFile() && ! proc.loadPrograms (c.getResult())) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Programs", "That file isn't a 1024 byte program memory."); }); };
    save.onClick = [this] { chooser = std::make_unique<FileChooser> ("Save the program memory", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Programs.bin"), "*.bin"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { if (c.getResult() != File()) proc.savePrograms (c.getResult()); }); };
    power.onClick = [this] { proc.restart(); };
    for (auto* c : std::initializer_list<Component*> { &digits, &keys, &presets, &browse, &previous, &next, &programs, &unit, &zoom, &load, &save, &power, &init, &audition, &factory, &info }) stage.addAndMakeVisible (c);

    missing.setMultiLine (true); missing.setReadOnly (true); missing.setFont (art->font (21)); missing.setBorder ({ 16, 18, 16, 18 });
    missingPage.addAndMakeVisible (missing); missingPage.addAndMakeVisible (search);
    stage.addChildComponent (missingPage);
    search.onClick = [this] { proc.searchForRoms(); timerCallback(); };

    // Arrows and Enter work from wherever the focus is in this window; a listener comes before the
    // control's own use of the key. In a host the window never takes the focus by itself.
    setWantsKeyboardFocus (true);
    addKeyListener (&presets);
    for (auto* c : stage.getChildren()) if (c != &missingPage) c->addKeyListener (&presets);

    setResizable (true, true);
    setConstrainer (&shape);
    double z = double (proc.params.state.getProperty (zoomId, 0.0));
    if (z <= 0) // as large as fits comfortably, at most 1:1
    {
        z = 1;
        if (const auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
            z = jlimit (0.5, 1.0, jmin (d->userBounds.getWidth() * 0.96 / kStageW, (d->userBounds.getHeight() - 70) / double (stageHeight())));
    }
    applySize (z);
    startTimerHz (60);
    timerCallback();
}

Editor::~Editor()
{
    stopTimer();
    if (auditioning) proc.keyboard.noteOff (1, Processor::kAuditionNote, 0);
    removeKeyListener (&presets);
    for (auto* c : stage.getChildren()) c->removeKeyListener (&presets);
    setLookAndFeel (nullptr);
}

void Editor::applySize (double z)
{
    shape.setFixedAspectRatio (double (kStageW) / stageHeight());
    shape.setMinimumSize (roundToInt (kStageW * 0.4), roundToInt (stageHeight() * 0.4));
    shape.setMaximumSize (kStageW * 4, stageHeight() * 4);
    setSize (roundToInt (kStageW * z), roundToInt (stageHeight() * z));
    layout(); // the size may not have changed
}
void Editor::setZoom (double z) { applySize (z); }
void Editor::showBrowser (bool show)
{
    if (show == drawer) return;
    drawer = show;
    proc.params.state.setProperty (drawerId, drawer, nullptr);
    applySize (getWidth() / double (kStageW));
}

void Editor::paint (Graphics& g) { g.fillAll (Colour (0xff1f2023)); }

void Editor::resized()
{
    layout();
    proc.params.state.setProperty (zoomId, getWidth() / double (kStageW), nullptr);
    const int percent = roundToInt (getWidth() * 100.0 / kStageW);
    zoom.setSelectedId (std::find (std::begin (kZooms), std::end (kZooms), percent) != std::end (kZooms) ? percent : 0, dontSendNotification);
    if (zoom.getSelectedId() == 0) zoom.setText (String (percent) + " %", dontSendNotification);
}

void Editor::layout()
{
    const int H = stageHeight();
    stage.setBounds (0, 0, kStageW, H);
    const float s = jmin (float (getWidth()) / float (kStageW), float (getHeight()) / float (H));
    stage.setTransform (AffineTransform::scale (s));
    backdrop.setBounds (0, 0, kStageW, H);
    const auto at = caseAt();
    const auto place = [&] (Component& c, juce::Point<float> centre) { c.setTopLeftPosition (at + centre.toInt()); };
    for (auto* t : turners)
        if (auto* k = dynamic_cast<Knob*> (t)) k->setPlaceOffset (at); else t->setTopLeftPosition (at + dynamic_cast<Wheel*> (t)->home);
    for (auto* b : buttons) b->setPlaceOffset (at);
    digits.setPlaceOffset (at);
    place (keys, { panel::kKeysLeft, panel::kKeysTop });

    const int h = 28, y = (kBar - h) / 2;
    browse.setBounds (238, y, 92, h); browse.setToggleState (drawer, dontSendNotification);
    previous.setBounds (340, y, 30, h); programs.setBounds (374, y, 236, h); next.setBounds (614, y, 30, h);
    init.setBounds (658, y, 70, h);
    info.setBounds (732, 0, 780, kBar);
    zoom.setBounds (kStageW - 18 - 92, y, 92, h);
    presets.setVisible (drawer);
    for (auto* c : std::initializer_list<Component*> { &unit, &load, &save, &power, &audition, &factory }) c->setVisible (drawer);
    presets.setBounds (18, kBar + 8, 1210, kDrawer - 16);
    const int x = kStageW - 18 - 340;
    audition.setBounds (x, kBar + 20, 164, 32); factory.setBounds (x + 176, kBar + 20, 164, 32);
    load.setBounds (x, kBar + 76, 164, 32); save.setBounds (x + 176, kBar + 76, 164, 32);
    unit.setBounds (x, kBar + 132, 164, 32); power.setBounds (x + 176, kBar + 132, 164, 32);

    missingPage.setBounds (at.x + 300, at.y + 60, 1000, 480);
    missing.setBounds (0, 0, 1000, 430); search.setBounds (0, 442, 180, 36);
}

// The list at the top: one submenu for each folder. Filled again only when a name has changed.
void Editor::fillProgramList()
{
    juce::int64 now = proc.running() ? 1 : 0;
    for (int i = 0; i < library::kSlots; ++i) now = now * 2 + int (proc.slotChanged (i));
    if (now == listed) return;
    listed = now;
    programs.clear (dontSendNotification);
    PopupMenu folders[2];
    for (int i = 0; i < library::kInit; ++i) folders[library::folderOf (i)].addItem (i + 1, proc.getProgramName (i));
    auto& root = *programs.getRootMenu();
    root.addItem (library::kInit + 1, "INIT");
    root.addSubMenu ("FACTORY", folders[0]);
    root.addSubMenu ("VINTAGE 70s-80s", folders[1], library::kVintage > 0);
}

void Editor::factoryMenu()
{
    PopupMenu m;
    m.addSectionHeader ("Replaces your own program in the slot");
    for (int i = 0; i < library::kSlots; ++i)
        if (proc.slotChanged (i)) m.addItem (library::number (i) + "  " + library::kFactoryNames[i], [this, i] { proc.restoreFactory (i); });
    m.addSeparator();
    m.addItem ("All of them", [this] { proc.restoreFactory (-1); });
    m.setLookAndFeel (&look);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (factory));
}

void Editor::knobMenu (int i)
{
    PopupMenu m;
    const int cc = proc.ccFor (i);
    m.addItem ("MIDI learn (move a controller)", [this, i] { proc.learn (i); });
    m.addItem (cc >= 0 ? "Forget CC " + String (cc) : String ("No controller assigned"), cc >= 0, false, [this, i] { proc.forget (i); });
    m.addSeparator();
    m.addItem ("Default position", [this, i] { if (auto* c = proc.control (i)) c->setValueNotifyingHost (c->getDefaultValue()); });
    m.setLookAndFeel (&look);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (turners[i]));
}

void Editor::describe (int i)
{
    described = i; idle = 0;
    const double v = turners[i]->getValue();
    const bool centred = i == Processor::kTune || i == 3;
    const String value = i == Processor::kPitch ? String (v * 100, 0) + " %" : centred ? (v > 0.50004 ? "+" : "") + String (std::fabs (v - 0.5) < 5e-5 ? 0.0 : v * 10 - 5, 2) : String (v * 10, 2);
    const int cc = proc.ccFor (i);
    info.set (proc.control (i)->getName (40).toUpperCase(), value, String ("Shift: fine    Double-click: default    Right-click: MIDI learn") + (cc >= 0 ? "    CC " + String (cc) : String()));
}

void Editor::timerCallback()
{
    const bool on = proc.running();
    missingPage.setVisible (! on);
    ++ticks;
    if (pitch != nullptr) pitch->animate();
    for (int i = 0; i < kNumButtons; ++i)
    {
        const float l = on ? jlimit (0.0f, 1.0f, proc.light (kButtons[i].led) * 8.0f) : 0.0f;
        const auto* held = proc.params.getRawParameterValue (kButtons[i].id);
        buttons[i]->update (l, held != nullptr && held->load() > 0.5f);
    }
    float seg[2][7];
    for (int d = 0; d < 2; ++d) for (int s = 0; s < 7; ++s) seg[d][s] = on ? jlimit (0.0f, 1.0f, proc.light (s * 8 + 5 + d) * 8.0f) : 0.0f;
    digits.update (seg);

    if (ticks % 3 != 0) return; // the rest at 20 Hz
    if (! on)
    {
        const auto text = "The original V8.1 firmware was not found, so the instrument stays off.\n\n" + proc.romReport();
        if (missing.getText() != text) missing.setText (text, false);
        return;
    }
    fillProgramList();
    programs.setSelectedId (proc.shownProgram() + 1, dontSendNotification);
    init.setToggleState (proc.shownProgram() == library::kInit, dontSendNotification);
    factory.setEnabled (proc.anySlotChanged());
    unit.setSelectedId (proc.unitNumber(), dontSendNotification);
    if (focusAtStart && isShowing()) { focusAtStart = false; presets.grabKeyboardFocus(); }
    presets.refresh (hasKeyboardFocus (true));
    if (const int k = proc.learningKnob(); k >= 0) info.set (proc.control (k)->getName (40).toUpperCase(), {}, "Move a MIDI controller to assign it");
    else if (proc.isTuning()) info.set ("AUTO-TUNE", {}, "is running");
    else if (described >= 0 && ! turners[described]->isMouseOver() && ! turners[described]->isMouseButtonDown() && ++idle > 40) { described = -1; info.set ({}, {}, {}); }
    else if (described >= 0) { const int keep = idle; describe (described); idle = keep; }
    else if (++idle > 40) info.set ({}, {}, {});
}
