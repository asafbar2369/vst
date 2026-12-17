#include "PhotoPanels.h"
#include <BinaryData.h>

struct PhotoPanel::Control : juce::Component, juce::SettableTooltipClient
{
    PhotoPanel& panel;
    juce::Rectangle<float> reference;
    juce::Slider* slider = nullptr;
    std::function<void()> action;
    std::function<bool()> isOn;
    std::function<void(juce::Point<float>)> dragHandler;
    juce::String label;
    Control (PhotoPanel& p, juce::Rectangle<float> r, juce::String name)
        : panel (p), reference (r), label (std::move (name))
    {
        setName (label);
        setTitle (label);
        setTooltip (label);
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paint (juce::Graphics& g) override
    {
        if (isOn)
        {
            const float x = getWidth() * .5f - 2.5f;
            g.setColour (juce::Colour (0xff1b1712));
            g.fillEllipse (x - 1, 1, 7, 7);
            g.setColour (isOn() ? juce::Colour (0xffff9d31) : juce::Colour (0xff49301b));
            g.fillEllipse (x, 2, 5, 5);
        }
        if (slider != nullptr)
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (juce::Colour (0xff161616));
            g.fillRect (r);
            g.setColour (juce::Colour (0xff777777));
            for (int i = 0; i <= 10; ++i)
            {
                const float y = 4 + (r.getHeight() - 8) * float (i) / 10.0f;
                g.drawHorizontalLine ((int) y, 1, r.getWidth() * .25f);
            }
            const float p = (float) slider->valueToProportionOfLength (slider->getValue());
            const float y = 4 + (1 - p) * (r.getHeight() - 8);
            g.setColour (juce::Colour (0xff444548));
            g.fillRoundedRectangle (1, y - 4, r.getWidth() - 2, 8, 1);
            g.setColour (juce::Colour (0xffc8cacd));
            g.drawHorizontalLine ((int) y, 2, r.getWidth() - 2);
        }
        if (isMouseOverOrDragging() || hasKeyboardFocus (false))
        {
            g.setColour (juce::Colour (0xff69c9ef));
            g.drawRect (getLocalBounds(), 1);
        }
    }
    void announce()
    {
        panel.status = label + (slider ? ": " + juce::String (slider->getValue(), 0) : "");
        panel.repaint();
    }
    void mouseEnter (const juce::MouseEvent&) override { announce(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        if (slider || dragHandler) mouseDrag (e);
        else if (action) action();
        announce();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragHandler)
        {
            dragHandler ({ juce::jlimit (-1.0f, 1.0f, 2 * e.position.x / std::max (1, getWidth()) - 1),
                           juce::jlimit (-1.0f, 1.0f, 1 - 2 * e.position.y / std::max (1, getHeight())) });
            announce(); return;
        }
        if (! slider) return;
        const double p = juce::jlimit (0.0, 1.0, 1.0 - (e.position.y - 4) / std::max (1, getHeight() - 8));
        slider->setValue (slider->proportionOfLengthToValue (p), juce::sendNotificationSync);
        announce();
        repaint();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (slider && (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey))
        {
            slider->setValue (slider->getValue() + (k == juce::KeyPress::upKey ? 1 : -1), juce::sendNotificationSync);
            announce(); return true;
        }
        if (! slider && (k == juce::KeyPress::returnKey || k.getTextCharacter() == ' '))
        {
            if (action) action();
            announce(); return true;
        }
        return false;
    }
};

PhotoPanel::PhotoPanel (La50Processor& p, D50Panel& d)
    : proc (p), d50 (d)
{
    artwork = juce::ImageCache::getFromMemory (BinaryData::D50Reference_png, BinaryData::D50Reference_pngSize);
    source = juce::Rectangle<float> (30, 85, 1960, 655);
    status = "Hover for control names. Drag the joystick to balance tones and partials. Click the keys to play.";
    {
        for (int i = 0; i < 7; ++i)
            addButton ({ 637.0f + i * 46, 356, 39, 23 }, "Edit " + juce::StringArray { "Upper partial 1", "Upper partial 2", "Upper common", "Lower partial 1", "Lower partial 2", "Lower common", "Patch" }[i],
                [this, i] { d50.selectBlock (i); });
        for (int i = 0; i < 8; ++i)
            addButton ({ 617.0f + i * 58, 315, 41, 18 }, "Parameter group " + juce::String (i + 1),
                [this, i] { d50.selectGroup (i % std::max (1, d50.getNumGroups())); });
        for (int i = 0; i < 8; ++i)
            addButton ({ 1031.0f + i * 47, 355, 40, 24 }, "Parameter " + juce::String (i + 1),
                [this, i] { d50.selectParam (i); });
        addButton ({ 1151, 280, 41, 24 }, "Increment selected parameter", [this] { d50.increment (1); });
        addButton ({ 1151, 309, 41, 23 }, "Decrement selected parameter", [this] { d50.increment (-1); });
        addButton ({ 1054, 237, 47, 18 }, "Patch edit", [this] { d50.selectBlock (6); });
        addButton ({ 1054, 264, 47, 18 }, "Upper tone common", [this] { d50.selectBlock (2); });
        addButton ({ 1054, 292, 47, 18 }, "Lower tone common", [this] { d50.selectBlock (5); });
        addButton ({ 406, 249, 85, 74 }, "Joystick: partial and tone balance", {});
        controls.back()->dragHandler = [this] (juce::Point<float> p)
        {
            d50.setJoystickMode (false);
            d50.getJoystick().setPosition (p.x, p.y, true);
        };
    }
    setWantsKeyboardFocus (true);
    startTimerHz (40);
}

PhotoPanel::~PhotoPanel() { stopTimer(); stopKey(); }
void PhotoPanel::addButton (juce::Rectangle<float> r, const juce::String& name, std::function<void()> fn)
{
    auto c = std::make_unique<Control> (*this, r, name);
    c->action = std::move (fn);
    addAndMakeVisible (*c); controls.push_back (std::move (c));
}
void PhotoPanel::addFader (juce::Rectangle<float> r, juce::Slider& s, const juce::String& name)
{
    auto c = std::make_unique<Control> (*this, r, name);
    c->slider = &s;
    addAndMakeVisible (*c); controls.push_back (std::move (c));
}
juce::Rectangle<float> PhotoPanel::toScreen (juce::Rectangle<float> r) const
{
    const float scale = picture.getWidth() / source.getWidth();
    return { picture.getX() + (r.getX() - source.getX()) * scale,
             picture.getY() + (r.getY() - source.getY()) * scale, r.getWidth() * scale, r.getHeight() * scale };
}
juce::Point<float> PhotoPanel::toReference (juce::Point<float> p) const
{
    const float scale = source.getWidth() / std::max (1.0f, picture.getWidth());
    return { source.getX() + (p.x - picture.getX()) * scale, source.getY() + (p.y - picture.getY()) * scale };
}
void PhotoPanel::resized()
{
    auto area = getLocalBounds().toFloat().reduced (10).withTrimmedBottom (48);
    const float scale = std::min (area.getWidth() / source.getWidth(), area.getHeight() / source.getHeight());
    picture = area.withSizeKeepingCentre (source.getWidth() * scale, source.getHeight() * scale);
    for (auto& c : controls) c->setBounds (toScreen (c->reference).getSmallestIntegerContainer());
}
void PhotoPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0d10));
    g.drawImage (artwork, (int) picture.getX(), (int) picture.getY(), (int) picture.getWidth(), (int) picture.getHeight(),
                 (int) source.getX(), (int) source.getY(), (int) source.getWidth(), (int) source.getHeight());
    const auto lcd = toScreen (juce::Rectangle<float> (659, 256, 306, 31));
    g.setColour (juce::Colour (0xff7a805e)); g.fillRect (lcd);
    g.setColour (juce::Colour (0xff1f312a));
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), std::max (8.0f, lcd.getHeight() * .43f), juce::Font::plain));
    auto lines = lcd.reduced (2).toNearestInt();
    g.drawFittedText (d50.getLcdLine (0), lines.removeFromTop (lines.getHeight() / 2), juce::Justification::centredLeft, 1);
    g.drawFittedText (d50.getLcdLine (1), lines, juce::Justification::centredLeft, 1);
    const float x0 = 215.0f, x1 = 1891.0f;
    int white = 0;
    for (int note = 36; note <= 96; ++note)
    {
        const int pitch = note % 12;
        const bool black = pitch == 1 || pitch == 3 || pitch == 6 || pitch == 8 || pitch == 10;
        const float w = (x1 - x0) / 36;
        const auto strength = proc.keyboardState.isNoteOnForChannels (0xffff, note) ? 1.0f : glow[size_t(note)];
        if (strength > 0)
        {
            const auto key = black ? juce::Rectangle<float> (x0 + white * w - w * .3f, 609.0f, w * .6f, 16)
                                   : juce::Rectangle<float> (x0 + white * w + 1, 710.0f, w - 2, 16);
            g.setColour (juce::Colour (0xff69c9ef).withAlpha (.85f * strength));
            g.fillRect (toScreen (key));
        }
        if (! black) ++white;
    }
    auto footer = getLocalBounds().reduced (16, 8).removeFromBottom (40);
    g.setFont (juce::FontOptions (12.0f)); g.setColour (juce::Colour (0xffe7e9ec));
    g.drawFittedText (status, footer.removeFromTop (20), juce::Justification::centredLeft, 1);
    g.setFont (juce::FontOptions (10.0f)); g.setColour (juce::Colour (0xff929aa5));
    g.drawText ("USER REFERENCE PANEL  |  Highlighted controls are interactive; other photographed markings are reference only. Choose FULL EDIT for all parameters.", footer, juce::Justification::centredLeft);
}
int PhotoPanel::keyAt (juce::Point<float> p) const
{
    const float x0 = 215.0f, x1 = 1891.0f;
    const float y0 = 451.0f, y1 = 730.0f;
    const float w = (x1 - x0) / 36;
    int white = 0;
    for (int note = 36; note <= 96; ++note)
    {
        const int pitch = note % 12;
        const bool black = pitch == 1 || pitch == 3 || pitch == 6 || pitch == 8 || pitch == 10;
        if (black && juce::Rectangle<float> (x0 + white * w - w * .3f, y0, w * .6f, (y1 - y0) * .64f).contains (p)) return note;
        if (! black) ++white;
    }
    if (! juce::Rectangle<float> (x0, y0, x1 - x0, y1 - y0).contains (p)) return -1;
    white = 0;
    for (int note = 36; note <= 96; ++note)
    {
        const int pitch = note % 12;
        if (pitch == 1 || pitch == 3 || pitch == 6 || pitch == 8 || pitch == 10) continue;
        if ((int) ((p.x - x0) / w) == white++) return note;
    }
    return -1;
}
void PhotoPanel::playKey (int note)
{
    if (note == heldNote) return;
    stopKey();
    if (note >= 36 && note <= 96) { heldNote = note; proc.keyboardState.noteOn (1, note, .8f); }
}
void PhotoPanel::stopKey() { if (heldNote >= 0) proc.keyboardState.noteOff (1, heldNote, 0); heldNote = -1; }
void PhotoPanel::mouseDown (const juce::MouseEvent& e) { playKey (keyAt (toReference (e.position))); }
void PhotoPanel::mouseDrag (const juce::MouseEvent& e) { playKey (keyAt (toReference (e.position))); }
void PhotoPanel::mouseUp (const juce::MouseEvent&) { stopKey(); }
void PhotoPanel::visibilityChanged() { if (! isShowing()) stopKey(); }
void PhotoPanel::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto decay = float ((now - lastGlow) / 180.0);
    lastGlow = now;
    for (int i = 36; i <= 96; ++i)
        glow[size_t(i)] = proc.keyboardState.isNoteOnForChannels (0xffff, i) ? 1.0f : std::max (0.0f, glow[size_t(i)] - decay);
    if (isShowing()) repaint();
}
