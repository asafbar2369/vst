#pragma once
// The colours and shapes that all pages share.
#include <juce_gui_basics/juce_gui_basics.h>

#include "Lettering.h"

namespace theme {

using juce::Colour;
const Colour chassis(0xff0b0b0b), panel(0xff1b1b1b), raised(0xff2a2a2a), rim(0xff3e3e3e), well(0xff0a0a0a);
const Colour ivory(0xfff2f2f2), dim(0xffa3a3a3), faint(0xff6d6d6d);
const Colour accent(0xffa6e43a), second(0xff74c23a), red(0xffff5240);

inline void section(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name = {}, const Lettering* letters = nullptr) {
    g.setGradientFill(juce::ColourGradient::vertical(panel.brighter(.05f), r.getY(), panel.darker(.12f), r.getBottom()));
    g.fillRoundedRectangle(r, 7);
    g.setColour(rim);
    g.drawRoundedRectangle(r.reduced(.5f), 7, 1);
    if (name.isEmpty() || !letters) return;
    g.setColour(dim);
    g.setFont(letters->regular(11.5f));
    g.drawSingleLineText(name.toUpperCase(), juce::roundToInt(r.getX() + 12), juce::roundToInt(r.getY() + 16));
}

struct Look : juce::LookAndFeel_V4 {
    Look() {
        setColour(juce::PopupMenu::backgroundColourId, raised);
        setColour(juce::PopupMenu::textColourId, ivory);
        setColour(juce::PopupMenu::headerTextColourId, accent);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha(.9f));
        setColour(juce::PopupMenu::highlightedTextColourId, chassis);
        setColour(juce::TextButton::textColourOffId, ivory);
        setColour(juce::TextButton::textColourOnId, chassis);
        setColour(juce::TextEditor::backgroundColourId, well);
        setColour(juce::TextEditor::textColourId, ivory);
        setColour(juce::TextEditor::outlineColourId, rim);
        setColour(juce::TextEditor::focusedOutlineColourId, accent);
        setColour(juce::TextEditor::highlightColourId, accent.withAlpha(.4f));
        setColour(juce::CaretComponent::caretColourId, accent);
        setColour(juce::ListBox::backgroundColourId, well);
        setColour(juce::ScrollBar::thumbColourId, faint);
        setColour(juce::AlertWindow::backgroundColourId, panel);
        setColour(juce::AlertWindow::textColourId, ivory);
        setColour(juce::AlertWindow::outlineColourId, rim);
    }
    juce::Font getTextButtonFont(juce::TextButton&, int height) override { return letters->regular(juce::jmin(14.f, float(height) * .6f)); }
    juce::Font getPopupMenuFont() override { return letters->regular(15); }
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const Colour&, bool over, bool down) override {
        const auto r = b.getLocalBounds().toFloat().reduced(.5f);
        auto face = b.getToggleState() ? accent : raised;
        if (!b.isEnabled()) face = face.withMultipliedAlpha(.45f);
        else if (down) face = face.darker(.25f);
        else if (over) face = face.brighter(.12f);
        g.setGradientFill(juce::ColourGradient::vertical(face.brighter(.08f), r.getY(), face.darker(.1f), r.getBottom()));
        g.fillRoundedRectangle(r, 4);
        g.setColour(b.getToggleState() ? accent.brighter(.3f) : rim.brighter(.1f));
        g.drawRoundedRectangle(r, 4, 1);
    }
    juce::SharedResourcePointer<Lettering> letters;
};

// A knob: how far it is turned, from its middle when that is 0.
inline void knob(juce::Graphics& g, juce::Rectangle<float> r, float at, float zero, bool lit) {
    constexpr float from = -2.4f, to = 2.4f;
    const auto c = r.getCentre();
    const float radius = r.getWidth() / 2, a = from + at * (to - from), z = from + zero * (to - from);
    juce::Path track, value;
    track.addCentredArc(c.x, c.y, radius - 1.5f, radius - 1.5f, 0, from, to, true);
    g.setColour(well.brighter(.05f));
    g.strokePath(track, juce::PathStrokeType(3, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    value.addCentredArc(c.x, c.y, radius - 1.5f, radius - 1.5f, 0, juce::jmin(a, z), juce::jmax(a, z) + .001f, true);
    g.setColour(lit ? accent : accent.withAlpha(.8f));
    g.strokePath(value, juce::PathStrokeType(3, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const auto cap = r.reduced(radius * .28f);
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff4a4a4a), cap.getY(), Colour(0xff1a1a1a), cap.getBottom()));
    g.fillEllipse(cap);
    g.setColour(Colour(0xff050505));
    g.drawEllipse(cap, 1);
    g.setColour(ivory);
    g.drawLine({c.getPointOnCircumference(cap.getWidth() * .22f, a), c.getPointOnCircumference(cap.getWidth() * .46f, a)}, 2);
}

}  // namespace theme
