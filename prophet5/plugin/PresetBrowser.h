// The 40 programs as the hardware orders them, one column per bank, with computer keyboard
// navigation: arrows move a selection, Enter loads it. Nothing changes in the instrument until then.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Processor.h"
#include <juce_gui_basics/juce_gui_basics.h>

class PresetBrowser : public juce::Component, public juce::KeyListener
{
public:
    explicit PresetBrowser (Processor& p) : proc (p)
    {
        setWantsKeyboardFocus (true);
        setTitle ("Presets");
        setDescription ("Up and down: preset. Left and right: bank. Enter: load.");
    }

    int active() const   { return proc.shownProgram(); }
    int selected() const { return chosen; }
    static juce::String name (int p) { return juce::String (p / 8 + 1) + "-" + juce::String (p % 8 + 1); }

    void move (int step) { select ((chosen + step + 40) % 40); }
    void select (int p)  { chosen = p; moved = true; repaint(); }
    void loadSelected()
    {
        proc.requestProgram (chosen);
        moved = false;
        settle = 24; // 1.2 s: the firmware steps through the banks on its way
        repaint();
    }

    // Plain arrows, Enter and (only while a selection is pending) Escape. Anything else, and
    // anything with a modifier, is left to the focused control and then to the host.
    bool keyPressed (const juce::KeyPress& k, juce::Component*) override
    {
        using K = juce::KeyPress;
        if (! (proc.running() || testing) || k.getModifiers().isAnyModifierKeyDown()) return false;
        if (dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr) return false;
        if (k.isKeyCode (K::upKey))          move (-1);
        else if (k.isKeyCode (K::downKey))   move (1);
        else if (k.isKeyCode (K::leftKey))   move (-8);
        else if (k.isKeyCode (K::rightKey))  move (8);
        else if (k.isKeyCode (K::returnKey)) loadSelected();
        else if (k.isKeyCode (K::escapeKey) && moved) { moved = false; chosen = active(); repaint(); }
        else return false;
        return true;
    }
    using juce::Component::keyPressed;

    // Called by the window's timer. The selection follows program changes made elsewhere (MIDI,
    // panel buttons, project) unless one is pending.
    void refresh (bool keysArrive)
    {
        if (settle > 0) --settle;
        if (! moved && (settle == 0 || active() == chosen)) { settle = 0; chosen = active(); }
        const int now = active() * 100 + chosen * 2 + int (keysArrive);
        if (now != drawn) { drawn = now; keys = keysArrive; repaint(); }
    }

    void mouseDown (const juce::MouseEvent& e) override        { if (const int p = at (e.getPosition()); p >= 0) select (p); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (at (e.getPosition()) >= 0) loadSelected(); }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto amber = Colour (0xffffb000);
        for (int p = 0; p < 40; ++p)
        {
            const auto c = cell (p).toFloat().reduced (1.0f);
            g.setColour (p == active() ? Colours::red.darker (0.2f) : Colours::black.withAlpha (0.25f));
            g.fillRect (c);
            if (p == chosen && chosen != active()) { g.setColour (amber); g.drawRect (c, 1.5f); }
            g.setColour (p == active() ? Colours::white : p == chosen ? amber : Colours::lightgrey);
            g.setFont (FontOptions (11.0f, p == active() || p == chosen ? Font::bold : Font::plain));
            g.drawText (name (p), c, Justification::centred, false);
        }
        auto side = getLocalBounds().withTrimmedLeft (5 * kCellW + 8);
        const auto line = [&] (const String& t, float size, Colour col, int h) { g.setColour (col); g.setFont (FontOptions (size, size > 12 ? Font::bold : Font::plain)); g.drawFittedText (t, side.removeFromTop (h), Justification::centredLeft, 2, 1.0f); };
        line ("Active", 11, Colours::lightgrey, 13);
        line (name (active()), 20, Colours::red.brighter (0.3f), 22);
        line ("Selected", 11, Colours::lightgrey, 13);
        line (name (chosen), 20, chosen == active() ? Colours::lightgrey : amber, 22);
        line (! keys ? "Click for arrow keys" : chosen == active() ? "Arrows select" : "Enter loads", 11, keys ? Colours::white : Colours::grey, 30);
    }

private:
    static constexpr int kCellW = 38;
    juce::Rectangle<int> cell (int p) const { const int h = getHeight() / 8; return { (p / 8) * kCellW, (p % 8) * h, kCellW, h }; }
    int at (juce::Point<int> q) const { for (int p = 0; p < 40; ++p) if (cell (p).contains (q)) return p; return -1; }

    Processor& proc;
    int chosen = 0, settle = 0, drawn = -1;
    bool moved = false, keys = false;
public:
    bool testing = false; // lets the tests check the keys without ROM files
};
