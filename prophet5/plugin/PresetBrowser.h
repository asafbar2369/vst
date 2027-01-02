// The preset folders: FACTORY, the instrument's 40 programs as the hardware orders them, and VINTAGE
// 70s-80s. One column per eight presets, with computer keyboard navigation: arrows move a selection,
// Enter loads it. Nothing changes in the instrument until then.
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
        setDescription ("Up and down: preset. Left and right: column. Page up and down: folder. Enter: load.");
    }

    int active() const   { return proc.shownProgram(); }
    int selected() const { return chosen; }
    int folder() const   { return view; }
    static juce::String name (int p) { return library::number (p); }

    // One step is a preset, eight a column. Both wrap around inside the folder.
    void move (int step)
    {
        if (library::folderOf (chosen) != view) { select (library::firstOf (view) + first * 8); return; }
        const int base = library::firstOf (view), n = library::countOf (view), columns = (n + 7) / 8;
        int i = chosen - base;
        if (std::abs (step) < 8) i = (i + step + n) % n;
        else i = juce::jmin (n - 1, (i / 8 + step / 8 + columns) % columns * 8 + i % 8);
        select (base + i);
    }
    void select (int p)
    {
        chosen = p; moved = true;
        if (const int f = library::folderOf (p); f >= 0) { view = f; const int c = (p - library::firstOf (f)) / 8; scroll (juce::jlimit (c - kColumns + 1, c, f == view ? first : 0)); }
        repaint();
    }
    void show (int folderToShow)
    {
        if (library::countOf (folderToShow) == 0) return;
        view = folderToShow; first = 0;
        if (library::folderOf (chosen) == view) select (chosen);
        repaint();
    }
    void step (int by) // the bar's two arrows load at once
    {
        if (library::folderOf (active()) >= 0) { chosen = active(); view = library::folderOf (chosen); }
        move (by); loadSelected();
    }
    void loadSelected()
    {
        proc.requestProgram (chosen);
        moved = false;
        settle = 24; // 1.2 s: the firmware steps through the banks on its way
        repaint();
    }

    // Plain arrows, Page Up and Down, Enter and (only while a selection is pending) Escape. Anything
    // else, and anything with a modifier, is left to the focused control and then to the host.
    bool keyPressed (const juce::KeyPress& k, juce::Component*) override
    {
        using K = juce::KeyPress;
        if (! (proc.running() || testing) || k.getModifiers().isAnyModifierKeyDown()) return false;
        if (dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr) return false;
        if (k.isKeyCode (K::upKey))          move (-1);
        else if (k.isKeyCode (K::downKey))   move (1);
        else if (k.isKeyCode (K::leftKey))   move (-8);
        else if (k.isKeyCode (K::rightKey))  move (8);
        else if (k.isKeyCode (K::pageUpKey) || k.isKeyCode (K::pageDownKey)) { const int f = 1 - view; if (library::countOf (f) > 0) { show (f); select (library::firstOf (f)); } }
        else if (k.isKeyCode (K::returnKey)) loadSelected();
        else if (k.isKeyCode (K::escapeKey) && moved) { moved = false; follow(); repaint(); }
        else return false;
        return true;
    }
    using juce::Component::keyPressed;

    // Called by the window's timer. The selection follows program changes made elsewhere (MIDI,
    // panel buttons, project) unless one is pending.
    void refresh (bool keysArrive)
    {
        if (settle > 0) --settle;
        if (! moved && (settle == 0 || active() == chosen)) { settle = 0; if (active() != followed) follow(); }
        juce::String now; now << active() << "/" << chosen << "/" << int (keysArrive) << "/" << proc.nameOf (active());
        for (int i = 0; i < library::kSlots; ++i) now << int (proc.slotChanged (i));
        if (now != drawn) { drawn = now; keys = keysArrive; repaint(); }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int f = 0; f < 2; ++f) if (tab (f).contains (e.getPosition())) { show (f); return; }
        dragging = bar().expanded (0, 4).contains (e.getPosition());
        if (dragging) { mouseDrag (e); return; }
        if (const int p = at (e.getPosition()); p >= 0) select (p);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (dragging) { const auto b = bar(); scroll (juce::roundToInt (double (e.x - b.getX()) / b.getWidth() * columns() - kColumns * 0.5)); } }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (at (e.getPosition()) >= 0) loadSelected(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        turned += std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : w.deltaY;
        if (std::abs (turned) >= 0.1f) { scroll (first - (turned > 0 ? 1 : -1)); turned = 0; }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const auto amber = Colour (0xffffb000), red = Colour (0xffd8281c), text = Colour (0xffc6cad1), dim = Colour (0xff8f959e);
        for (int f = 0; f < 2; ++f)
        {
            const auto r = tab (f).toFloat(); const bool on = f == view; const int n = library::countOf (f);
            g.setColour (on ? Colour (0xff33373e) : Colour (0xff202327)); g.fillRoundedRectangle (r, 3);
            if (on) { g.setColour (amber); g.fillRect (r.withWidth (3)); }
            g.setColour (on ? Colours::white : text); g.setFont (art.font (18));
            g.drawText (f == 0 ? "FACTORY" : "VINTAGE 70s-80s", r.withTrimmedLeft (12).withTrimmedBottom (r.getHeight() * 0.42f), Justification::bottomLeft, false);
            g.setColour (dim); g.setFont (art.font (15));
            g.drawText (f == 0 ? "40 programs" : String (n) + " presets", r.withTrimmedLeft (12).withTrimmedTop (r.getHeight() * 0.58f), Justification::topLeft, false);
        }
        for (int c = first; c < jmin (columns(), first + kColumns); ++c)
            for (int i = c * 8; i < jmin (library::countOf (view), c * 8 + 8); ++i)
            {
                const int p = library::firstOf (view) + i;
                const auto r = cell (p).toFloat().reduced (2.0f, 1.0f);
                const bool on = p == active(), pick = p == chosen && ! on;
                g.setColour (on ? red : pick ? amber.withAlpha (0.14f) : Colour (0xff202327)); g.fillRoundedRectangle (r, 2.5f);
                if (pick) { g.setColour (amber); g.drawRoundedRectangle (r.reduced (0.6f), 2.5f, 1.2f); }
                g.setFont (art.font (16));
                g.setColour (on ? Colours::white : pick ? amber : dim);
                g.drawText (name (p), r.withTrimmedLeft (6).withWidth (28), Justification::centredLeft, false);
                g.setColour (on ? Colours::white : pick ? amber : text);
                g.drawText (proc.nameOf (p), r.withTrimmedLeft (36).withTrimmedRight (3), Justification::centredLeft, true);
            }
        if (columns() > kColumns)
        {
            const auto b = bar().toFloat(); const float w = b.getWidth() / float (columns());
            g.setColour (Colour (0xff202327)); g.fillRoundedRectangle (b, 3);
            g.setColour (Colour (0xff6a717c)); g.fillRoundedRectangle (b.withX (b.getX() + w * float (first)).withWidth (w * kColumns), 3);
        }
        const auto box = [&] (int y, const String& title, int p, Colour col)
        {
            const int x = kInfoX, w = getWidth() - kInfoX;
            g.setColour (dim); g.setFont (art.font (15)); g.drawText (title, x, y, w, 16, Justification::centredLeft, false);
            g.setColour (col); g.setFont (Font (FontOptions (art.wide).withHeight (32))); g.drawText (name (p), x, y + 15, 76, 32, Justification::centredLeft, false);
            g.setFont (art.font (17)); if (p != library::kInit) g.drawFittedText (proc.nameOf (p), x + 76, y + 15, w - 76, 32, Justification::centredLeft, 2, 0.8f);
        };
        box (0, "ACTIVE", active(), Colour (0xffff4332));
        box (56, "SELECTED", chosen, chosen == active() || ! moved ? dim : amber);
        g.setColour (keys ? text : dim); g.setFont (art.font (16));
        g.drawFittedText (! keys ? "Click a preset to use the arrow keys" : moved && chosen != active() ? "Enter loads the selected preset\nEsc cancels" : "Arrows: preset    Page Up / Down: folder", kInfoX, 112, getWidth() - kInfoX, 40, Justification::topLeft, 2, 0.8f);
    }

private:
    static constexpr int kColumns = 5, kTabW = 146, kCellW = 166, kGridX = kTabW + 8, kInfoX = kGridX + kColumns * kCellW + 18, kRowH = 18;
    int columns() const { return (library::countOf (view) + 7) / 8; }
    void scroll (int c) { c = juce::jlimit (0, juce::jmax (0, columns() - kColumns), c); if (c != first) { first = c; repaint(); } }
    juce::Rectangle<int> tab (int f) const { return { 0, f * 50, kTabW, 44 }; }
    juce::Rectangle<int> bar() const { return { kGridX + 2, 8 * kRowH + 6, kColumns * kCellW - 4, 7 }; }
    juce::Rectangle<int> cell (int p) const { const int i = p - library::firstOf (view); return { kGridX + (i / 8 - first) * kCellW, (i % 8) * kRowH, kCellW, kRowH }; }
    int at (juce::Point<int> q) const
    {
        for (int i = first * 8; i < juce::jmin (library::countOf (view), (first + kColumns) * 8); ++i)
            if (cell (library::firstOf (view) + i).contains (q)) return library::firstOf (view) + i;
        return -1;
    }
    void follow()
    {
        followed = active();
        if (library::folderOf (followed) >= 0) { select (followed); moved = false; } // INIT is in no folder: the list stays
    }

    Processor& proc;
    const panel::Art& art;
    int chosen = 0, settle = 0, view = 0, first = 0, followed = 0;
    float turned = 0;
    juce::String drawn;
    bool moved = false, keys = false, dragging = false;
public:
    bool testing = false; // lets the tests check the keys without ROM files
};
