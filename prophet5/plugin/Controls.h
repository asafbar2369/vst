// The parts of the panel that move or light up. All sizes are the units of PanelArt.h; the window
// scales the whole stage, so everything is drawn from vectors at the screen's own resolution.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PanelArt.h"
#include "Processor.h"
#include <juce_audio_utils/juce_audio_utils.h>

// Knobs and wheels: a Slider for its parameter, accessibility and double-click, with the
// instrument's own mouse handling. Shift is ten times finer; right-click opens the MIDI menu.
class Turner : public juce::Slider
{
public:
    std::function<void()> menu;
    std::function<void()> touched;                 // mouse over, or value moved by hand

    void mouseEnter (const juce::MouseEvent&) override { if (touched) touched(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (menu) menu(); return; }
        begin(); lastY = e.position.y; position = valueToProportionOfLength (getValue());
        if (touched) touched();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag == nullptr) return;
        const double step = double (lastY - e.position.y) / travel() * (e.mods.isShiftDown() ? 0.1 : 1.0);
        lastY = e.position.y;
        position = juce::jlimit (0.0, 1.0, position + step);
        setValue (proportionOfLengthToValue (position), juce::sendNotificationSync);
        if (touched) touched();
    }
    void mouseUp (const juce::MouseEvent&) override { released(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.mods.isAnyMouseButtonDown()) return;
        float d = std::fabs (w.deltaX) > std::fabs (w.deltaY) ? -w.deltaX : w.deltaY; // Shift turns some wheels sideways
        if (d == 0) return;
        if (w.isReversed) d = -d;
        const double unit = e.mods.isShiftDown() ? 0.002 : 0.02;          // a fiftieth or a fifth of a mark a notch
        const double step = w.isSmooth ? d * unit * 8 : std::copysign (unit, double (d));
        juce::Slider::ScopedDragNotification g (*this);
        setValue (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, valueToProportionOfLength (getValue()) + step)), juce::sendNotificationSync);
        if (touched) touched();
    }

protected:
    virtual double travel() const { return 170; }  // units of mouse travel for the whole range
    virtual void released() { drag.reset(); }
    void begin() { if (drag == nullptr) drag = std::make_unique<juce::Slider::ScopedDragNotification> (*this); }
    std::unique_ptr<juce::Slider::ScopedDragNotification> drag;

private:
    float lastY = 0;
    double position = 0;
};

class Knob : public Turner
{
public:
    explicit Knob (const panel::KnobPlace& k) : place (k)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        constexpr float r = 24;
        setBounds (juce::Rectangle<float> (k.x - r, k.y - r, 2 * r, 2 * r).getSmallestIntegerContainer());
    }
    bool hitTest (int x, int y) override { return centre().getDistanceFrom ({ float (x), float (y) }) < 22; }
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto c = centre();
        const auto turn = AffineTransform::rotation (panel::knobAngle (float (valueToProportionOfLength (getValue())))).translated (c);
        if (place.silver)
        {
            Path p; p.addRoundedRectangle (-0.95f, -13.6f, 1.9f, 9.6f, 0.6f);
            g.setColour (Colour (0xff1a1917)); g.fillPath (p, turn);
        }
        else
        {
            // The ribs of the skirt turn with the knob, lit from the upper left.
            for (int i = 0; i < 36; ++i)
            {
                const auto a = Point<float> (0, -14.5f).transformedBy (AffineTransform::rotation (MathConstants<float>::twoPi * float (i) / 36).followedBy (turn));
                const auto b = c + (a - c) * (16.0f / 14.5f);
                const float lit = 0.5f - 0.5f * ((a.x - c.x) * 0.6f + (a.y - c.y) * 0.8f) / 14.5f;
                g.setColour (Colours::white.withAlpha (0.03f + 0.20f * lit)); g.drawLine ({ a, b }, 0.8f);
            }
            Path p; p.addRoundedRectangle (-0.9f, -13.8f, 1.8f, 11.6f, 0.7f);
            g.setColour (Colour (0xfff7f5ee)); g.fillPath (p, turn);
        }
        if (isMouseOverOrDragging()) { g.setColour (Colours::white.withAlpha (0.16f)); g.drawEllipse (Rectangle<float> (34.4f, 34.4f).withCentre (c), 0.8f); }
    }
    void mouseEnter (const juce::MouseEvent& e) override { Turner::mouseEnter (e); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { Turner::mouseUp (e); repaint(); }
    const panel::KnobPlace place;
    void setPlaceOffset (juce::Point<int> o) { offset = o; setTopLeftPosition (int (std::floor (place.x - 24)) + o.x, int (std::floor (place.y - 24)) + o.y); }

private:
    juce::Point<int> offset;
    juce::Point<float> centre() const { return { place.x + float (offset.x - getX()), place.y + float (offset.y - getY()) }; }
};

// A wheel seen from above: a rubbed black cylinder in its slot, with a groove for the finger.
class Wheel : public Turner
{
public:
    Wheel (juce::Point<float> at, bool springs) : spring (springs)
    {
        setSliderStyle (juce::Slider::LinearVertical);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setBounds (juce::Rectangle<float> (panel::kWheelW, panel::kWheelH).withCentre (at).expanded (4, 2).toNearestInt());
        home = getPosition();
    }
    juce::Point<int> home;
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto r = Rectangle<float> (panel::kWheelW, panel::kWheelH).withCentre (getLocalBounds().toFloat().getCentre());
        ColourGradient body (Colour (0xff050506), 0, r.getY(), Colour (0xff050506), 0, r.getBottom(), false);
        body.addColour (0.10, Colour (0xff1a1b1f)); body.addColour (0.30, Colour (0xff43454e)); body.addColour (0.42, Colour (0xff34353c)); body.addColour (0.75, Colour (0xff17181b));
        g.setGradientFill (body); g.fillRoundedRectangle (r, 2);
        const float R = r.getHeight() / 2, turn = float (valueToProportionOfLength (getValue()) - 0.5) * 1.5f;
        for (int i = -16; i <= 16; ++i) // fine milling; it shows the turning
        {
            const float a = turn + float (i) * 0.115f;
            if (std::fabs (a) > 1.45f) continue;
            g.setColour (Colours::black.withAlpha (0.34f * std::cos (a))); g.fillRect (r.getX() + 0.6f, r.getCentreY() - R * std::sin (a), r.getWidth() - 1.2f, 0.9f);
            g.setColour (Colours::white.withAlpha (0.07f * std::cos (a))); g.fillRect (r.getX() + 0.6f, r.getCentreY() - R * std::sin (a) + 0.9f, r.getWidth() - 1.2f, 0.6f);
        }
        const float y = r.getCentreY() - R * std::sin (turn), h = 6.5f * std::cos (turn);
        const Rectangle<float> groove (r.getX() + 0.5f, y - h / 2, r.getWidth() - 1, h);
        g.setGradientFill (ColourGradient (Colour (0xff000000), 0, groove.getY(), Colour (0xff6e717c), 0, groove.getBottom(), false));
        g.fillRoundedRectangle (groove, 1.2f);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), r.getX(), 0, Colours::black.withAlpha (0.45f), r.getRight(), 0, false));
        g.fillRoundedRectangle (r, 2);
    }
    // The pitch wheel's spring: back to the middle in about a tenth of a second.
    void animate()
    {
        if (! returning) return;
        const double v = getValue() * 0.55;
        const bool done = std::fabs (v) < 0.01;
        setValue (done ? 0.0 : v, juce::sendNotificationSync);
        if (done) { returning = false; drag.reset(); }
    }
    bool isReturning() const { return returning; }

protected:
    double travel() const override { return 88; }
    void released() override { if (spring && drag != nullptr) returning = true; else drag.reset(); }

private:
    const bool spring;
    bool returning = false;
};

// A push button with its light. It acts while it is held, like the contact in the matrix.
class PanelSwitch : public juce::Button
{
public:
    PanelSwitch (const juce::String& name, const panel::SwitchPlace& p, bool hasLight) : juce::Button (name), place (p), lamp (hasLight)
    {
        setBounds (juce::Rectangle<float> (panel::kCapW, panel::kCapH).withCentre ({ p.x, p.y }).expanded (9).getSmallestIntegerContainer());
    }
    std::function<void()> touched;
    void mouseEnter (const juce::MouseEvent& e) override { juce::Button::mouseEnter (e); if (touched) touched(); }
    bool hitTest (int x, int y) override { return cap().expanded (4).contains (float (x), float (y)); }
    void update (float brightness, bool heldByHost)
    {
        const float to = isDown() || heldByHost ? 1.0f : 0.0f;
        const float d = depth + (to - depth) * (to > depth ? 0.6f : 0.35f), l = std::fabs (brightness - light) < 0.02f ? brightness : light + (brightness - light) * 0.6f;
        const float nd = std::fabs (to - d) < 0.02f ? to : d;
        if (nd != depth || l != light) { depth = nd; light = l; repaint(); }
    }
    void setPlaceOffset (juce::Point<int> o)
    {
        const auto r = juce::Rectangle<float> (panel::kCapW, panel::kCapH).withCentre ({ place.x, place.y }).expanded (9).getSmallestIntegerContainer();
        offset = o; setTopLeftPosition (r.getPosition() + o);
    }
    float shownLight() const { return light; }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        using namespace juce;
        const auto full = cap();
        const auto c = full.reduced (0.5f * depth, 0.6f * depth).translated (0, 0.9f * depth);
        const Colour base = place.cap == panel::Cap::black ? Colour (0xff27272a) : place.cap == panel::Cap::grey ? Colour (0xff85888d) : Colour (0xffe4622f);
        const float dim = 1.0f - 0.20f * depth;
        const auto tone = [&] (float k) { return Colour::fromFloatRGBA (jmin (1.0f, base.getFloatRed() * k * dim), jmin (1.0f, base.getFloatGreen() * k * dim), jmin (1.0f, base.getFloatBlue() * k * dim), 1.0f); };
        const float step = c.getY() + c.getHeight() * 0.42f;
        // the shelf that carries the light, then the sloping part for the finger
        g.setGradientFill (ColourGradient::vertical (tone (0.98f), c.getY(), tone (0.66f), step)); g.fillRoundedRectangle (c, 1.6f);
        const auto slope = c.withTop (step);
        g.setGradientFill (ColourGradient::vertical (tone (1.28f), step, tone (0.80f), slope.getBottom())); g.fillRoundedRectangle (slope, 1.4f);
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillRect (c.getX(), step - 0.9f, c.getWidth(), 0.9f);
        g.setColour (Colours::white.withAlpha (place.cap == panel::Cap::black ? 0.22f : 0.38f)); g.fillRect (c.getX() + 0.6f, step, c.getWidth() - 1.2f, 0.7f);
        g.setColour (Colours::white.withAlpha (0.16f)); g.fillRect (c.getX(), c.getY() + 1, 0.8f, c.getHeight() - 2); g.fillRect (c.getX() + 1, c.getY(), c.getWidth() - 2, 0.7f);
        g.setColour (Colours::black.withAlpha (0.38f)); g.fillRect (c.getRight() - 0.9f, c.getY() + 1, 0.9f, c.getHeight() - 2); g.fillRect (c.getX() + 1, c.getBottom() - 1, c.getWidth() - 2, 1.0f);
        if (lamp)
        {
            const Point<float> at (c.getCentreX(), c.getY() + c.getHeight() * 0.215f);
            const auto disc = [&] (float r) { return Rectangle<float> (2 * r, 2 * r).withCentre (at); };
            g.setColour (Colour (0xff090404)); g.fillEllipse (disc (3.3f));
            g.setGradientFill (ColourGradient (Colour (0xff5a1410), at.x - 1, at.y - 1.2f, Colour (0xff1d0504), at.x + 1.5f, at.y + 2, true)); g.fillEllipse (disc (2.6f));
            g.setColour (Colours::white.withAlpha (0.35f)); g.fillEllipse (Rectangle<float> (1.1f, 0.8f).withCentre ({ at.x - 0.8f, at.y - 1.0f }));
            if (light > 0.01f)
            {
                ColourGradient halo (Colour (0xffff2418).withAlpha (0.62f * light), at.x, at.y, Colour (0xffff1008).withAlpha (0.0f), at.x + 12.5f, at.y, true);
                halo.addColour (0.35, Colour (0xffff1a10).withAlpha (0.20f * light));
                g.setGradientFill (halo); g.fillEllipse (disc (12.5f));
                g.setGradientFill (ColourGradient (Colour (0xffffe3d8).withAlpha (light), at.x, at.y, Colour (0xffff2a1c).withAlpha (light), at.x + 2.7f, at.y, true)); g.fillEllipse (disc (2.9f));
            }
        }
        if (over && depth < 0.5f) { g.setColour (Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (c, 1.6f); }
    }
    const panel::SwitchPlace place;

private:
    juce::Rectangle<float> cap() const { return juce::Rectangle<float> (panel::kCapW, panel::kCapH).withCentre ({ place.x + float (offset.x - getX()), place.y + float (offset.y - getY()) }); }
    juce::Point<int> offset;
    const bool lamp;
    float depth = 0, light = 0;
};

// BANK and PROGRAM: two seven-segment digits, lit by the firmware's own multiplexing.
class DigitDisplay : public juce::Component
{
public:
    DigitDisplay() { setBounds (panel::kDisplay.getSmallestIntegerContainer()); setInterceptsMouseClicks (false, false); setTitle ("Bank and program"); }
    void setPlaceOffset (juce::Point<int> o) { offset = o; setTopLeftPosition (panel::kDisplay.getSmallestIntegerContainer().getPosition() + o); }
    void update (const float (&now)[2][7])
    {
        bool same = true;
        for (int d = 0; d < 2; ++d) for (int s = 0; s < 7; ++s) { same &= std::fabs (seg[d][s] - now[d][s]) < 0.02f; }
        if (same) return;
        std::memcpy (seg, now, sizeof seg);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto all = panel::kDisplay.translated (float (offset.x - getX()), float (offset.y - getY()));
        g.setGradientFill (ColourGradient::vertical (Colour (0xff1c0605), all.getY(), Colour (0xff0c0202), all.getBottom())); g.fillRoundedRectangle (all, 1.5f);
        for (int d = 0; d < 2; ++d)
        {
            const float w = 9.6f, h = 18.0f, x = all.getX() + 5.4f + float (d) * 18.6f, y = all.getCentreY() - h / 2, t = 1.9f, q = 0.5f;
            const auto lean = AffineTransform::shear (-0.14f, 0).translated (0.14f * all.getCentreY(), 0);
            const Rectangle<float> bar[7] = {
                { x + q + 0.6f, y, w - 2 * q - 1.2f, t }, { x + w - t, y + q + 0.6f, t, h / 2 - 2 * q - 0.4f }, { x + w - t, y + h / 2 + q + 0.1f, t, h / 2 - 2 * q - 0.6f },
                { x + q + 0.6f, y + h - t, w - 2 * q - 1.2f, t }, { x, y + h / 2 + q + 0.1f, t, h / 2 - 2 * q - 0.6f }, { x, y + q + 0.6f, t, h / 2 - 2 * q - 0.4f }, { x + q + 0.9f, y + h / 2 - t / 2, w - 2 * q - 1.8f, t } };
            for (int s = 0; s < 7; ++s)
            {
                Path p; p.addRoundedRectangle (bar[s], 0.6f); p.applyTransform (lean);
                g.setColour (Colour (0xff3a0d0a)); g.fillPath (p);
                const float l = seg[d][s];
                if (l < 0.01f) continue;
                Path halo; halo.addRoundedRectangle (bar[s].expanded (1.7f), 2.0f); halo.applyTransform (lean);
                g.setColour (Colour (0xffff1a12).withAlpha (0.22f * l)); g.fillPath (halo);
                g.setColour (Colour (0xffff3a2c).withAlpha (l)); g.fillPath (p);
                Path core; core.addRoundedRectangle (bar[s].reduced (bar[s].getWidth() > t + 0.1f ? 1.0f : 0.55f, bar[s].getWidth() > t + 0.1f ? 0.55f : 1.0f), 0.3f); core.applyTransform (lean);
                g.setColour (Colour (0xffffb0a0).withAlpha (0.8f * l)); g.fillPath (core);
            }
        }
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), all.getX(), all.getY(), Colours::white.withAlpha (0.0f), all.getX() + 14, all.getBottom(), false)); g.fillRoundedRectangle (all, 1.5f);
    }

private:
    float seg[2][7] {};
    juce::Point<int> offset;
};

// Five octaves, C to C. Keys light up whether they are played by mouse, by MIDI or from the host.
class Keys : public juce::MidiKeyboardComponent
{
public:
    explicit Keys (juce::MidiKeyboardState& s) : juce::MidiKeyboardComponent (s, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        setAvailableRange (p5::kLowestNote, p5::kLowestNote + p5::kKeys - 1);
        setScrollButtonsVisible (false);
        setBlackNoteLengthProportion (0.64f);
        setBlackNoteWidthProportion (0.60f);
        setBounds (int (panel::kKeysLeft), int (panel::kKeysTop), int (panel::kKeysRight - panel::kKeysLeft), int (panel::kKeysBottom - panel::kKeysTop));
        setKeyWidth (float (getWidth()) / 36.0f);
    }
    void drawWhiteNote (int, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour, juce::Colour) override
    {
        using namespace juce;
        g.setColour (Colour (0xff0a0a0a)); g.fillRect (a);
        auto k = a.reduced (0.55f, 0).withTrimmedBottom (down ? 0.5f : 2.5f);
        Path p; p.addRoundedRectangle (k.getX(), k.getY(), k.getWidth(), k.getHeight(), 2.4f, 2.4f, false, false, true, true);
        ColourGradient face (Colour (0xffe2e0da), 0, k.getY(), Colour (0xfffdfcf8), 0, k.getBottom(), false);
        face.addColour (0.35, Colour (0xfff7f5f0));
        g.setGradientFill (face); g.fillPath (p);
        g.setGradientFill (ColourGradient::horizontal (Colours::white.withAlpha (0.55f), k.getX(), Colours::white.withAlpha (0.0f), k.getX() + 4.0f)); g.fillPath (p);
        g.setColour (Colours::black.withAlpha (0.16f)); g.fillRect (k.getRight() - 0.8f, k.getY(), 0.8f, k.getHeight() - 2);
        g.setGradientFill (ColourGradient::vertical (Colours::black.withAlpha (0.0f), k.getBottom() - 7, Colours::black.withAlpha (0.14f), k.getBottom())); g.fillRect (k.withTop (k.getBottom() - 7).reduced (1.5f, 0.5f));
        if (down)
        {
            g.setGradientFill (ColourGradient::vertical (Colour (0xffff4a2a).withAlpha (0.10f), k.getY() + k.getHeight() * 0.35f, Colour (0xffff3a1c).withAlpha (0.66f), k.getBottom())); g.fillPath (p);
            g.setGradientFill (ColourGradient::horizontal (Colours::black.withAlpha (0.26f), k.getX(), Colours::black.withAlpha (0.0f), k.getX() + 7)); g.fillPath (p);
        }
        else if (over) { g.setColour (Colours::black.withAlpha (0.045f)); g.fillPath (p); }
    }
    void drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour) override
    {
        using namespace juce;
        g.setColour (Colours::black.withAlpha (0.30f)); g.fillRoundedRectangle (a.translated (2.4f, 0).withTrimmedBottom (down ? 3.0f : 0.0f), 1.5f);
        const auto k = a.withTrimmedBottom (1.5f);
        g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (k, 1.6f);
        const auto top = k.reduced (3.0f, 0).withTrimmedBottom (down ? 6.0f : 9.5f);
        g.setGradientFill (ColourGradient::horizontal (Colour (0xff4a4a4c), k.getX() + 0.6f, Colour (0xff131314), top.getX() + 0.8f)); g.fillRect (k.getX() + 0.6f, k.getY(), 3.0f, k.getHeight() - 3);
        g.setGradientFill (ColourGradient::vertical (Colour (0xff1a1a1b), top.getY(), Colour (0xff343436), top.getBottom())); g.fillRect (top);
        g.setColour (Colours::white.withAlpha (0.22f)); g.fillRect (top.getX(), top.getBottom() - 0.9f, top.getWidth(), 0.9f);
        g.setGradientFill (ColourGradient::vertical (Colour (0xff3b3b3d), top.getBottom(), Colour (0xff0d0d0e), k.getBottom())); g.fillRect (top.getX(), top.getBottom(), top.getWidth(), k.getBottom() - top.getBottom() - 1);
        if (down) { g.setGradientFill (ColourGradient::vertical (Colour (0xffff3a1c).withAlpha (0.12f), k.getY() + k.getHeight() * 0.3f, Colour (0xffff4020).withAlpha (0.85f), k.getBottom())); g.fillRoundedRectangle (k.reduced (1.2f, 0), 1.6f); }
        else if (over) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRect (top); }
    }
    void paintOverChildren (juce::Graphics& g) override // the front board's shadow
    {
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::black.withAlpha (0.62f), 0.0f, juce::Colours::black.withAlpha (0.0f), 13.0f));
        g.fillRect (0.0f, 0.0f, float (getWidth()), 13.0f);
    }
};
