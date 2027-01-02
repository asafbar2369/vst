// SPDX-License-Identifier: AGPL-3.0-only
#include "Editor.h"
#include "Tuning.h"

using namespace juce;

namespace {
const Colour barBack (0xff17191c), barLine (0xff2c2f34), barText (0xffd5d8dd), barDim (0xff8f959e), amber (0xffffb000), lit (0xffff4332);
constexpr int kZooms[] = { 50, 60, 70, 80, 90, 100, 110, 125, 150, 175, 200, 235 };
const Identifier zoomId ("windowZoom");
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
    setColour (TextEditor::focusedOutlineColourId, amber.withAlpha (0.7f));
    setColour (TextEditor::highlightColourId, amber.withAlpha (0.35f));
    setColour (TextEditor::highlightedTextColourId, Colours::white);
    setColour (PopupMenu::headerTextColourId, barDim);
    setColour (ScrollBar::thumbColourId, Colour (0xff5b626d));
    setColour (ComboBox::backgroundColourId, Colour (0xff23262b));
    setColour (TooltipWindow::backgroundColourId, Colour (0xff1e2125));
    setColour (TooltipWindow::textColourId, barText);
    setColour (TooltipWindow::outlineColourId, Colour (0xff3a3e45));
}
void BarLook::drawTableHeaderBackground (Graphics& g, TableHeaderComponent& h)
{
    g.fillAll (Colour (0xff25282d)); g.setColour (Colour (0xff3a3e45)); g.fillRect (0, h.getHeight() - 1, h.getWidth(), 1);
}
void BarLook::drawTableHeaderColumn (Graphics& g, TableHeaderComponent&, const String& name, int, int w, int h, bool over, bool, int flags)
{
    const bool up = flags & TableHeaderComponent::sortedForwards, down = flags & TableHeaderComponent::sortedBackwards;
    g.setColour (up || down ? amber : over ? Colours::white : barDim); g.setFont (art.font (15.5f));
    g.drawText (name, 6, 0, w - 18, h, Justification::centredLeft, true);
    if (up || down) { Path p; const float x = float (w) - 10, y = float (h) / 2, d = up ? 3.0f : -3.0f; p.addTriangle (x - 4, y + d, x + 4, y + d, x, y - d); g.fillPath (p); }
    g.setColour (Colour (0xff3a3e45)); g.fillRect (w - 1, 6, 1, h - 12);
}
void BarLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour ((b.getToggleState() ? Colour (0xff3a3324) : Colour (0xff23262b)).brighter (down ? 0.30f : over ? 0.14f : 0.0f)); g.fillRoundedRectangle (r, 4);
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
    g.setColour (barBack); g.fillRect (0.0f, 0.0f, w, float (kBar)); g.fillRect (0.0f, h - float (kFoot), w, float (kFoot));
    g.setColour (barLine); g.fillRect (0.0f, float (kBar) - 1, w, 1.0f); g.fillRect (0.0f, h - float (kFoot), w, 1.0f);
    const auto& a = *ed.art;
    g.setColour (barText); g.setFont (Font (FontOptions (a.wide).withHeight (25)).withExtraKerningFactor (0.04f));
    g.drawText ("PROPHET-5", 18, 0, 130, kBar, Justification::centredLeft, false);
    g.setColour (barDim); g.setFont (a.font (17)); g.drawText ("REV 3.0", 138, 1, 70, kBar, Justification::centredLeft, false);
}
void Editor::Backdrop::paint (Graphics& g)
{
    const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (image.isNull() || std::fabs (s - scale) > 1e-5f)
    {
        scale = s;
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
    g.setColour (barDim); g.drawText (name, r.removeFromLeft (200), Justification::centredRight, true);
    r.removeFromLeft (10);
    g.setFont (Font (FontOptions (art.wide).withHeight (21)));
    g.setColour (amber); g.drawText (value, r.removeFromLeft (66), Justification::centredLeft, false);
    g.setFont (art.font (16));
    g.setColour (barDim); g.drawText (hint, r, Justification::centredLeft, true);
}
void Editor::NameField::paintButton (Graphics& g, bool over, bool)
{
    auto r = getLocalBounds();
    g.setColour (Colour (over ? 0xff1c1f23 : 0xff101113)); g.fillRoundedRectangle (r.toFloat().reduced (0.5f), 4);
    g.setColour (Colour (0xff3a3e45)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4, 1);
    r = r.reduced (10, 0);
    g.setFont (Font (FontOptions (art.wide).withHeight (20))); g.setColour (lit);
    if (number.isNotEmpty()) g.drawText (number, r.removeFromLeft (52), Justification::centredLeft, false);
    g.setFont (art.font (15)); g.setColour (barDim);
    const int w = jmin (150, GlyphArrangement::getStringWidthInt (g.getCurrentFont(), where) + 8);
    g.drawText (where, r.removeFromRight (w), Justification::centredRight, true);
    g.setFont (art.font (20)); g.setColour (Colours::white); g.drawText (name, r, Justification::centredLeft, true);
}
void Editor::Meter::paint (Graphics& g)
{
    auto r = getLocalBounds();
    g.setFont (art.font (16)); g.setColour (barDim); g.drawText (label, r.removeFromLeft (GlyphArrangement::getStringWidthInt (g.getCurrentFont(), label) + 8), Justification::centredLeft, false);
    g.setColour (barText); g.setFont (art.font (17)); g.drawText (value, r.removeFromRight (46), Justification::centredRight, false);
    const auto b = r.reduced (2, 0).withSizeKeepingCentre (r.getWidth() - 4, 8).toFloat();
    g.setColour (Colour (0xff101113)); g.fillRoundedRectangle (b, 3);
    g.setColour (fill > 0.8f ? lit : amber); g.fillRoundedRectangle (b.withWidth (b.getWidth() * jlimit (0.0f, 1.0f, fill)), 3);
}

// ------------------------------------------------------------------------------------ window

Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), store (p.store()), keys (p.keyboard), presets (p, *art),
      focusAtStart (p.wrapperType == AudioProcessor::wrapperType_Standalone)
{
    setLookAndFeel (&look);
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
        if (i >= Processor::kTune) attachments.add (new AudioProcessorValueTreeState::SliderAttachment (proc.params, proc.control (i)->getParameterID(), *k));
        else
        {
            // These show what the instrument works with, Processor::shownKnob(). Only a hand on them sets the parameter.
            auto* par = proc.control (i);
            k->setRange (0, 1, 0);
            k->setDoubleClickReturnValue (true, double (kKnobs[i].def));
            k->setValue (proc.shownKnob (i), dontSendNotification);
            k->onValueChange = [this, i, k, par] { const bool held = k->isMouseButtonDown(); if (! held) par->beginChangeGesture(); proc.turn (i, float (k->getValue())); if (! held) par->endChangeGesture(); keep[size_t (i)] = 15; hand[size_t (i)] = par->getValue(); };
            k->onDragEnd = [this, i, par] { par->endChangeGesture(); keep[size_t (i)] = 15; hand[size_t (i)] = par->getValue(); };
        }
        k->setTitle (proc.control (i)->getName (40));
        k->menu = [this, i] { knobMenu (i); };
        k->touched = [this, i] { describe (i); };
        k->onDragStart = [this, i] { if (i < Processor::kTune) proc.control (i)->beginChangeGesture(); if (learnMode) proc.learn (i); };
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

    menu.onClick = [this] { showMenu (mainMenu(), menu); };
    browse.onClick = [this] { showBrowser (! browserOpen()); };
    current.onClick = [this] { showBrowser (! browserOpen()); };
    previous.setTitle ("Previous preset"); next.setTitle ("Next preset");
    previous.onClick = [this] { presets.step (-1); };
    next.onClick = [this] { presets.step (1); };
    init.setTitle ("INIT: a plain starting sound");
    init.setTooltip ("A plain sawtooth voice in the edit buffer. No stored program changes.");
    init.setColour (TextButton::textColourOffId, amber);
    init.onClick = [this] { newPreset(); };
    save.onClick = [this] { savePreset(); };
    saveAs.onClick = [this] { savePresetAs(); };
    import.onClick = [this] { showMenu (importMenu(), import); };
    exporting.onClick = [this] { showMenu (exportMenu(), exporting); };
    learn.onClick = [this] { startLearning (! learnMode); };
    learn.setTooltip ("Then move a knob or wheel with the mouse, and a controller on your keyboard.");
    find.setTitle ("Search presets"); find.setFont (art->font (18)); find.setIndents (10, 4); find.setTextToShowWhenEmpty ("Search", barDim);
    find.onTextChange = [this] { if (find.getText().isNotEmpty()) showBrowser (true); presets.setText (find.getText()); };
    find.onReturnKey = [this] { presets.loadSelected(); };
    find.onEscapeKey = [this] { if (find.isEmpty()) showBrowser (false); else { find.clear(); presets.setText ({}); } };
    for (int z : kZooms) zoom.addItem (String (z) + " %", z);
    zoom.setTitle ("Window size");
    zoom.onChange = [this] { if (zoom.getSelectedId() > 0) setZoom (zoom.getSelectedId() / 100.0); };

    channel.setTitle ("MIDI channel");
    channel.addItem ("MIDI: all", 17);
    for (int i = 1; i <= 16; ++i) channel.addItem ("MIDI: " + String (i), i);
    channel.onChange = [this] { proc.setMidiChannel (channel.getSelectedId() % 17); };
    panicButton.setTooltip ("Silences everything at once and lets go of all keys and pedals.");
    panicButton.setColour (TextButton::textColourOffId, lit);
    panicButton.onClick = [this] { proc.panic(); };
    tuning.setTooltip ("Corrected: C plays a C in every pitched preset. Original: the factory data as stored.");
    tuning.onClick = [this] { proc.setOriginalTuning (! proc.originalTuning()); };
    cpu.setTooltip ("Time this instrument needs, as a share of the time available for audio.");

    presets.close = [this] { showBrowser (false); };
    presets.focusSearch = [this] { if (find.getText() != presets.query().text) find.setText (presets.query().text, false); showBrowser (true); find.grabKeyboardFocus(); };
    presets.editInfo = [this] (int id) { editInfo (id); };
    presets.removePresets = [this] (std::vector<int> ids) { removePresets (std::move (ids)); };
    presets.askName = [this] (String title, String start, std::function<void (String)> then) { sheet.ask (title, { { "Name", start, {}, false } }, "OK", [then] (StringArray v) -> String { if (v[0].trim().isEmpty()) return "Please give it a name."; then (v[0].trim()); return {}; }); };
    presets.showError = [this] (String e) { fail (e); };
    for (auto* c : std::initializer_list<Component*> { &digits, &keys, &menu, &browse, &previous, &current, &next, &find, &init, &save, &saveAs, &import, &exporting, &learn, &zoom, &cpu, &voices, &channel, &panicButton, &tuning, &info }) stage.addAndMakeVisible (c);
    stage.addChildComponent (presets);

    missing.setMultiLine (true); missing.setReadOnly (true); missing.setFont (art->font (21)); missing.setBorder ({ 16, 18, 16, 18 });
    missingPage.addAndMakeVisible (missing); missingPage.addAndMakeVisible (search);
    stage.addChildComponent (missingPage);
    stage.addChildComponent (sheet);
    search.onClick = [this] { proc.searchForRoms(); timerCallback(); };

    // Arrows and Enter work from wherever the focus is in this window; a listener comes before the
    // control's own use of the key. In a host the window never takes the focus by itself.
    setWantsKeyboardFocus (true);
    addKeyListener (&presets);
    for (auto* c : stage.getChildren()) if (c != &missingPage && c != &sheet && c != &presets) c->addKeyListener (&presets);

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
    if (job != nullptr) job->cancel = true;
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
    if (show == browserOpen()) return;
    presets.setVisible (show);
    browse.setToggleState (show, dontSendNotification);
    if (show) { presets.refresh(); presets.select (proc.shownProgram()); presets.grabKeyboardFocus(); }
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

    const int h = 30, y = (kBar - h) / 2;
    int x = 212;
    const auto put = [&] (Component& c, int w, int gap = 6) { c.setBounds (x, y, w, h); x += w + gap; };
    put (menu, 70); put (browse, 84, 14);
    put (previous, 30, 4); put (current, 352, 4); put (next, 30, 14);
    put (find, 158, 14);
    put (init, 56); put (save, 60); put (saveAs, 76, 14);
    put (import, 72); put (exporting, 72, 14);
    put (learn, 100);
    zoom.setBounds (kStageW - 18 - 84, y, 84, h);

    const int fy = H - kFoot + 5, fh = kFoot - 9;
    cpu.setBounds (18, fy, 190, fh); channel.setBounds (222, fy, 112, fh); tuning.setBounds (344, fy, 148, fh);
    info.setBounds (500, fy, 830, fh);
    voices.setBounds (kStageW - 18 - 84 - 196, fy, 184, fh); panicButton.setBounds (kStageW - 18 - 84, fy, 84, fh);
    presets.setBounds (8, kBar + 4, kStageW - 16, at.y + int (panel::kKeysTop) - kBar - 10);
    sheet.setBounds (0, 0, kStageW, H);

    missingPage.setBounds (at.x + 300, at.y + 60, 1000, 480);
    missing.setBounds (0, 0, 1000, 430); search.setBounds (0, 442, 180, 36);
}

// ------------------------------------------------------------------------------------ menus

void Editor::showMenu (PopupMenu m, Component& c) { m.setLookAndFeel (&look); m.showMenuAsync (PopupMenu::Options().withTargetComponent (c)); }

PopupMenu Editor::importMenu()
{
    PopupMenu m;
    m.addItem ("Import Preset...", [this] { chooseImport (false, false); });
    m.addItem ("Import Bank...", [this] { chooseImport (false, true); });
    m.addItem ("Import Folder...", [this] { chooseImport (true, true); });
    return m;
}
PopupMenu Editor::exportMenu()
{
    PopupMenu m;
    const auto ids = exportable();
    const auto* one = ids.size() == 1 ? store.find (ids[0]) : nullptr;
    m.addItem ("Export Preset..." + (one != nullptr ? "   " + presets.nameOf (ids[0]) : ids.size() > 1 ? "   " + String (ids.size()) + " selected" : String()), ! ids.empty(), false, [this, ids] { chooseExport (ids, {}, false); });
    m.addItem ("Export Bank...   " + presets.placeName() + ", " + String (presets.list().size()) + " presets", ! presets.list().empty(), false, [this] { chooseExport (presets.list(), presets.placeName(), true); });
    return m;
}

PopupMenu Editor::mainMenu()
{
    PopupMenu m, settings, midi, units, sizes, restore;
    m.addItem ("New Preset", [this] { newPreset(); });
    m.addSeparator();
    m.addItem ("Save Preset", [this] { savePreset(); });
    m.addItem ("Save Preset As...", [this] { savePresetAs(); });
    m.addSeparator();
    const auto in = importMenu(), out = exportMenu(); // the iterator only refers to them
    for (PopupMenu::MenuItemIterator i (in); i.next();) m.addItem (i.getItem());
    m.addSeparator();
    for (PopupMenu::MenuItemIterator i (out); i.next();) m.addItem (i.getItem());
    m.addSeparator();

    for (int c = 0; c <= 16; ++c) midi.addItem (c == 0 ? String ("All channels") : "Channel " + String (c), true, proc.midiChannel() == c, [this, c] { proc.setMidiChannel (c); });
    for (int u = 1; u <= 16; ++u) units.addItem ("Unit " + String (u), true, proc.unitNumber() == u, [this, u] { proc.setUnitNumber (u); });
    settings.addSectionHeader ("Pitch");
    settings.addItem ("Corrected pitch: C plays a C in every pitched preset", true, ! proc.originalTuning(), [this] { proc.setOriginalTuning (false); });
    settings.addItem ("Original tuning: the factory data as stored", true, proc.originalTuning(), [this] { proc.setOriginalTuning (true); });
    settings.addSectionHeader ("MIDI");
    settings.addSubMenu ("MIDI channel", midi);
    int assigned = 0; for (int i = 0; i < Processor::kControls; ++i) assigned += proc.ccFor (i) >= 0;
    settings.addItem ("Forget all learned controllers", assigned > 0, false, [this] { for (int i = 0; i < Processor::kControls; ++i) proc.forget (i); });
    settings.addSectionHeader ("Instrument");
    settings.addSubMenu ("Unit: its own parts tolerances", units);
    settings.addItem ("Power off / on", [this] { proc.restart(); });
    settings.addSectionHeader ("Program memory, the 40 FACTORY slots");
    settings.addItem ("Load program memory...", [this] { chooser = std::make_unique<FileChooser> ("Load a 1024 byte program memory", File(), "*.bin"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult().existsAsFile() && ! proc.loadPrograms (c.getResult())) fail ("That file isn't a 1024 byte program memory."); }); });
    settings.addItem ("Save program memory...", [this] { chooser = std::make_unique<FileChooser> ("Save the program memory", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Programs.bin"), "*.bin"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { if (c.getResult() != File() && ! proc.savePrograms (c.getResult())) fail ("Could not write " + c.getResult().getFullPathName()); }); });
    for (int i = 0; i < library::kSlots; ++i) if (proc.slotChanged (i)) restore.addItem (library::number (i) + "  " + library::kFactory[i].name, [this, i] { proc.restoreFactory (i); });
    restore.addSeparator();
    restore.addItem ("All of them", [this] { proc.restoreFactory (-1); });
    settings.addSubMenu ("Restore factory program", restore, proc.anySlotChanged());
    settings.addSectionHeader ("Files");
    settings.addItem ("Show the preset folder", [] { PresetStore::root().createDirectory(); PresetStore::root().revealToUser(); });
    m.addSubMenu ("Settings", settings);

    const int now = roundToInt (getWidth() * 100.0 / kStageW);
    for (int z : kZooms) sizes.addItem (String (z) + " %", true, z == now, [this, z] { setZoom (z / 100.0); });
    m.addSubMenu ("Resize Window", sizes);
    m.addSeparator();
    m.addItem ("About", [this] { sheet.tell ("PROPHET-5 REV 3.0", "Version " + String (JucePlugin_VersionString) + "\n\nRuns the original V8.1 firmware on an emulated processor board, with the analog voices modelled part by part.\n\nIndependent Audio Research. Free software under the AGPL 3.0.\nNot connected with Sequential. Prophet is a trademark of its owner."); });
    return m;
}

// ------------------------------------------------------------------------------------ files

void Editor::newPreset() { proc.requestProgram (library::kInit); }

void Editor::savePreset()
{
    const int id = proc.shownProgram();
    const auto* p = store.find (id);
    if (p == nullptr || ! store.isOwn (id)) { savePresetAs(); return; } // the built-in ones stay as they are
    auto x = *p;
    if (! proc.snapshot (x.data, &x.filterCv, &x.tuneCents)) { fail ("The instrument is busy (Auto-Tune, or a cassette transfer). Nothing was saved."); return; }
    x.transpose = 0; x.transposeCents = 0; x.date = Time::currentTimeMillis();
    if (const auto e = store.update (x); e.isNotEmpty()) { fail (e); return; }
    proc.showSaved (id, x.data);
    described = -1; idle = 0; info.set ("SAVED", {}, x.name + " in " + PresetStore::folderName (x.folder) + " / " + x.bank);
}

void Editor::savePresetAs()
{
    const auto* p = store.find (proc.shownProgram());
    const bool plain = p == nullptr || p->id == library::kInit;
    auto banks = store.banks (PresetStore::user);
    banks.insert (0, "My Presets"); banks.removeDuplicates (true);
    sheet.ask ("SAVE PRESET AS", {
        { "Name", plain ? String ("New Preset") : presets.nameOf (p->id), {}, false },
        { "Bank in USER", p != nullptr && p->folder == PresetStore::user ? p->bank : String ("My Presets"), banks, false },
        { "Category", plain ? String() : p->category, PresetStore::categories(), false },
        { "Characteristics", plain ? String() : p->tags.joinIntoString (", "), {}, false },
        { "Designer", p != nullptr && p->folder == PresetStore::user ? p->designer : String(), {}, false },
        { "Comment", plain || p->folder != PresetStore::user ? String() : p->comment, {}, true } }, "SAVE", [this] (StringArray v) -> String
    {
        Preset x;
        x.name = v[0].trim(); x.bank = v[1].trim(); x.category = v[2].trim(); x.designer = v[4].trim(); x.comment = v[5].trim();
        x.tags = StringArray::fromTokens (v[3], ",;", {}); x.tags.trim(); x.tags.removeEmptyStrings();
        x.folder = PresetStore::user;
        if (x.name.isEmpty()) return "Please give it a name.";
        if (! proc.snapshot (x.data, &x.filterCv, &x.tuneCents)) return "The instrument is busy (Auto-Tune, or a cassette transfer). Try again in a moment.";
        std::vector<Preset> one { x };
        if (const auto e = store.add (one); e.isNotEmpty()) return e;
        proc.showSaved (one[0].id, one[0].data);
        presets.open (PresetStore::user); presets.select (one[0].id);
        described = -1; idle = 0; info.set ("SAVED", {}, one[0].name + " in USER / " + one[0].bank);
        return {};
    });
}

void Editor::editInfo (int id)
{
    const auto* p = store.find (id);
    if (p == nullptr) return;
    const bool slot = library::isSlot (id);
    std::vector<Sheet::Field> f { { "Name", p->name, {}, false }, { "Category", p->category, PresetStore::categories(), false }, { "Characteristics", p->tags.joinIntoString (", "), {}, false }, { "Designer", p->designer, {}, false }, { "Comment", p->comment, {}, true } };
    if (! slot) f.push_back ({ "Bank", p->bank, store.banks (p->folder), false });
    sheet.ask (slot ? "TEXTS FOR SLOT " + library::number (id) : String ("EDIT INFO"), f, "SAVE", [this, id, slot] (StringArray v) -> String
    {
        const auto* now = store.find (id);
        if (now == nullptr) return "The preset has been deleted.";
        auto x = *now;
        if (v[0].trim().isEmpty()) return "Please give it a name.";
        x.name = v[0].trim(); x.category = v[1].trim(); x.designer = v[3].trim(); x.comment = v[4].trim();
        x.tags = StringArray::fromTokens (v[2], ",;", {}); x.tags.trim(); x.tags.removeEmptyStrings();
        if (! slot) x.bank = v[5].trim();
        const auto e = store.update (x);
        presets.refresh(); presets.select (id);
        return e;
    });
}

void Editor::removePresets (std::vector<int> ids)
{
    if (ids.empty()) return;
    const auto& q = presets.query();
    if (q.place >= PresetStore::kPlaylists)
    {
        const int list = q.place - PresetStore::kPlaylists;
        if (! isPositiveAndBelow (list, int (store.playlists().size()))) return;
        auto uids = store.playlists()[size_t (list)].uids;
        for (const int id : ids) if (const auto* p = store.find (id)) uids.removeString (p->uid);
        fail (store.setPlaylist (list, uids)); presets.refresh();
        return;
    }
    String names; int n = 0;
    for (const int id : ids) if (const auto* p = store.find (id); p != nullptr && store.isOwn (id) && ++n <= 8) names << p->name << "\n";
    if (n == 0) return;
    sheet.tell (n == 1 ? "DELETE THIS PRESET?" : "DELETE " + String (n) + " PRESETS?", names + (n > 8 ? "and " + String (n - 8) + " more\n" : String()) + "\nThis can't be undone.", "DELETE", [this, ids] { const auto e = store.remove (ids); presets.refresh(); if (e.isNotEmpty()) fail (e); }, true);
}

void Editor::chooseImport (bool folder, bool)
{
    chooser = std::make_unique<FileChooser> (folder ? "Import every preset in a folder" : "Import presets and banks", File(), folder ? String() : String (importer::kPatterns));
    chooser->launchAsync (FileBrowserComponent::openMode | (folder ? FileBrowserComponent::canSelectDirectories : FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems), [this] (const FileChooser& c) { if (! c.getResults().isEmpty()) importFiles (c.getResults()); });
}
void Editor::filesDropped (const StringArray& names, int, int)
{
    dropping = false; repaint();
    Array<File> f; for (const auto& n : names) f.add (File (n));
    importFiles (f);
}
void Editor::importFiles (const Array<File>& files)
{
    if (job != nullptr || files.isEmpty()) return;
    job = std::make_shared<Job>();
    sheet.progress ("IMPORTING...", [j = job] { j->cancel = true; });
    Thread::launch ([j = job, files] { j->result = importer::read (files, [j] (float p) { j->progress = p; }, &j->cancel); j->done = true; });
}
void Editor::finishImport()
{
    auto r = std::move (job->result);
    job = nullptr;
    int added = 0, known = 0;
    std::map<String, int> notes;
    int folder = -1; bool several = false; String bank;
    for (const auto& p : r.presets)
    {
        if (folder >= 0 && folder != p.folder) several = true;
        if (folder < 0) bank = p.bank; else if (bank != p.bank) bank = {};
        folder = jmax (folder, p.folder);
        for (const auto& n : p.notes) ++notes[n];
    }
    const auto error = r.presets.empty() ? String() : store.add (r.presets, &added, &known);
    if (! r.presets.empty())
    {
        find.clear(); presets.clearFilters();
        presets.open (several ? PresetStore::kEverything : folder, several ? String() : bank);
        showBrowser (true);
        presets.select (r.presets.front().id);
    }
    String t;
    t << added << (added == 1 ? " preset" : " presets") << " added from " << r.files << (r.files == 1 ? " file" : " files") << (several || folder < 0 ? String() : " to " + String (PresetStore::folderName (folder))) << ".";
    if (known > 0) t << "\n" << known << " of them were there already.";
    if (error.isNotEmpty()) t << "\n\n" << error;
    if (! notes.empty()) { t << "\n\nWhat changed or was left out (also in each preset's information):"; for (const auto& [n, c] : notes) t << "\n- " << n << (r.presets.size() > 1 ? "  (" + String (c) + ")" : String()); }
    if (! r.problems.isEmpty())
    {
        t << "\n\nNot imported:";
        for (int i = 0; i < jmin (200, r.problems.size()); ++i) t << "\n- " << r.problems[i];
        if (r.problems.size() > 200) t << "\n... and " << r.problems.size() - 200 << " more";
    }
    sheet.tell (added + known > 0 ? "IMPORT" : "NOTHING IMPORTED", t);
}

std::vector<int> Editor::exportable() const
{
    auto ids = presets.selection();
    if (! browserOpen() || ids.empty()) { ids.clear(); if (const int id = proc.shownProgram(); store.find (id) != nullptr) ids.push_back (id); }
    return ids;
}
String Editor::exportTo (const File& f, const std::vector<int>& ids, const String& bank)
{
    std::vector<Preset> copies;
    for (const int id : ids)
        if (const auto* p = store.find (id))
        {
            auto x = *p;
            if (library::isSlot (id)) { x.data = proc.slotData (id); x.name = presets.nameOf (id); const auto root = ::pitch::find (Patch::from (x.data)); x.transpose = proc.slotHeard (id) ? 0 : root.shift; x.transposeCents = proc.slotHeard (id) && root.shift != 0 ? 0 : root.cents; }
            if (library::isSheet (id)) { x.data = proc.dataOf (id); x.name << " (patch sheet)"; x.transpose = library::kSheetPrograms[id - library::kFirstSheet].shift; }
            if (library::isVintage (id)) x.transposeCents = Processor::builtInTune (id);
            if (! store.isOwn (id)) x.uid = {}; // it gets its own where it is imported
            copies.push_back (std::move (x));
        }
    std::vector<const Preset*> list;
    for (const auto& c : copies) list.push_back (&c);
    return f.replaceWithText (PresetStore::toJson (bank.isNotEmpty() ? bank : ids.size() == 1 && ! copies.empty() && copies[0].bank.isNotEmpty() ? copies[0].bank : String ("Exported"), list)) ? String() : "Could not write " + f.getFullPathName();
}
void Editor::chooseExport (std::vector<int> ids, String bank, bool asBank)
{
    const auto name = File::createLegalFileName (asBank || ids.size() != 1 ? (bank.isNotEmpty() ? bank : String ("Presets")) : presets.nameOf (ids[0]));
    const String ext = asBank || ids.size() != 1 ? ".p5bank" : ".p5preset";
    chooser = std::make_unique<FileChooser> (asBank ? "Export this list as a bank" : "Export", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (name + ext), "*" + ext);
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this, ids, bank, ext] (const FileChooser& c) { if (c.getResult() != File()) fail (exportTo (c.getResult().hasFileExtension (ext) ? c.getResult() : c.getResult().withFileExtension (ext), ids, bank)); });
}

void Editor::startLearning (bool on)
{
    learnMode = on;
    if (! on) proc.learn (-1);
    learn.setToggleState (on, dontSendNotification);
}

void Editor::paintOverChildren (Graphics& g)
{
    if (! dropping) return;
    g.fillAll (Colours::black.withAlpha (0.6f));
    g.setColour (amber); g.drawRect (getLocalBounds().reduced (8), 3);
    g.setFont (art->font (34)); g.drawText ("Drop presets, banks or folders to import them", getLocalBounds(), Justification::centred, false);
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
    const String value = i == Processor::kPitch ? String (roundToInt (v * 100)) + " %" : centred ? (v > 0.50004 ? "+" : "") + String (std::fabs (v - 0.5) < 5e-5 ? 0.0 : v * 10 - 5, 2) : String (v * 10, 2);
    const int cc = proc.ccFor (i);
    info.set (proc.control (i)->getName (40).toUpperCase(), value, String ("Shift: fine    Double-click: default    Right-click: MIDI learn") + (cc >= 0 ? "    CC " + String (cc) : String()));
}

void Editor::timerCallback()
{
    const bool on = proc.running();
    missingPage.setVisible (! on);
    ++ticks;
    if (pitch != nullptr) pitch->animate();
    for (int i = 0; i < Processor::kTune; ++i)
    {
        auto& wait = keep[size_t (i)];          // the firmware needs a moment to take over what a hand just set
        if (turners[i]->isMouseButtonDown()) continue;
        if (proc.control (i)->getValue() != hand[size_t (i)]) wait = 0; // the host moved it since
        if (wait > 0) { --wait; continue; }
        if (const double v = proc.shownKnob (i); std::fabs (turners[i]->getValue() - v) > 1e-6) turners[i]->setValue (v, dontSendNotification);
    }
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
    const int id = proc.shownProgram();
    {
        const auto* p = store.find (id);
        current.set (id < PresetStore::kFirstId && id != Processor::kForeign ? library::number (id) : String(), id == library::kInit ? String() : presets.nameOf (id),
                     p == nullptr ? String ("from the project") : p->folder < 0 ? String ("edit buffer") : String (PresetStore::folderName (p->folder)));
    }
    init.setToggleState (id == library::kInit, dontSendNotification);
    channel.setSelectedId (proc.midiChannel() == 0 ? 17 : proc.midiChannel(), dontSendNotification);
    tuning.setButtonText (proc.originalTuning() ? "PITCH: ORIGINAL" : "PITCH: CORRECTED");
    tuning.setToggleState (proc.originalTuning(), dontSendNotification);
    const int on5 = proc.activeVoices();
    voices.set ("VOICES", String (on5) + " / 5", float (on5) / 5);
    if (ticks % 12 == 0) { const double l = proc.cpuLoad(); cpu.set ("CPU", String (l * 100, 1) + " %", float (l)); }
    if (job != nullptr) { if (job->done) finishImport(); else sheet.setProgress (job->progress); }
    if (focusAtStart && isShowing()) { focusAtStart = false; grabKeyboardFocus(); }
    if (browserOpen()) presets.refresh();
    if (learnMode && wasLearning && proc.learningKnob() < 0) startLearning (false); // assigned
    wasLearning = proc.learningKnob() >= 0;
    if (const auto problem = proc.saveProblem(); problem.isNotEmpty())
    {
        info.set ("NOT SAVED YET", {}, "Trying again. " + problem);
        return;
    }
    if (const int k = proc.learningKnob(); k >= 0) info.set (proc.control (k)->getName (40).toUpperCase(), {}, "Move a MIDI controller to assign it");
    else if (learnMode) info.set ("MIDI LEARN", {}, "Move a knob or wheel with the mouse");
    else if (proc.isTuning()) info.set ("AUTO-TUNE", {}, "is running");
    else if (described >= 0 && ! turners[described]->isMouseOver() && ! turners[described]->isMouseButtonDown() && ++idle > 40) { described = -1; info.set ({}, {}, {}); }
    else if (described >= 0) { const int keep = idle; describe (described); idle = keep; }
    else if (++idle > 40) info.set ({}, {}, {});
}
