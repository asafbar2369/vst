// The 40 programs as the hardware orders them, one column per bank, with computer keyboard
// navigation: arrows move a selection, Enter loads it. Nothing changes in the instrument until then.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PanelArt.h"
#include "Processor.h"
#include <juce_gui_basics/juce_gui_basics.h>

class PresetBrowser : public juce::Component, public juce::KeyListener
{
public:
    PresetBrowser (Processor& p, const panel::Art& a) : proc (p), art (a)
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
    void step (int by) { chosen = active(); move (by); loadSelected(); } // the bar's two arrows load at once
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
        const auto amber = Colour (0xffffb000), red = Colour (0xffd8281c), text = Colour (0xffb9bec6), dim = Colour (0xff8f959e);
        for (int p = 0; p < 40; ++p)
        {
            const auto c = cell (p).toFloat().reduced (2.0f, 1.0f);
            const bool on = p == active(), pick = p == chosen && ! on;
            g.setColour (on ? red : pick ? amber.withAlpha (0.14f) : Colour (0xff202327)); g.fillRoundedRectangle (c, 2.5f);
            if (pick) { g.setColour (amber); g.drawRoundedRectangle (c.reduced (0.6f), 2.5f, 1.2f); }
            g.setColour (on ? Colours::white : pick ? amber : text);
            g.setFont (art.font (16));
            g.drawText (name (p), c, Justification::centred, false);
        }
        const auto box = [&] (int x, const String& title, int p, Colour col)
        {
            g.setColour (dim); g.setFont (art.font (16)); g.drawText (title, x, 6, 130, 18, Justification::centredLeft, false);
            g.setColour (col); g.setFont (Font (FontOptions (art.wide).withHeight (56))); g.drawText (name (p), x, 24, 130, 54, Justification::centredLeft, false);
        };
        box (kGridW + 34, "ACTIVE", active(), Colour (0xffff4332));
        box (kGridW + 184, "SELECTED", chosen, chosen == active() ? dim : amber);
        g.setColour (keys ? text : dim); g.setFont (art.font (17));
        g.drawText (! keys ? "Click a program to use the arrow keys" : chosen == active() ? "Up / Down: program    Left / Right: bank" : "Enter loads the selected program    Esc cancels", kGridW + 34, 94, 330, 22, Justification::centredLeft, false);
    }

private:
    static constexpr int kGridW = 840, kCellW = kGridW / 5;
    juce::Rectangle<int> cell (int p) const { const int h = getHeight() / 8; return { (p / 8) * kCellW, (p % 8) * h, kCellW, h }; }
    int at (juce::Point<int> q) const { for (int p = 0; p < 40; ++p) if (cell (p).contains (q)) return p; return -1; }

    Processor& proc;
    const panel::Art& art;
    int chosen = 0, settle = 0, drawn = -1;
    bool moved = false, keys = false;
public:
    bool testing = false; // lets the tests check the keys without ROM files
};
