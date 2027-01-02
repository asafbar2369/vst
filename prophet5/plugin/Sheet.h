// A small form or message inside the window: no separate windows, which hosts handle badly.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PanelArt.h"
#include <juce_gui_basics/juce_gui_basics.h>

class Sheet : public juce::Component
{
public:
    explicit Sheet (const panel::Art& a) : art (a)
    {
        setVisible (false);
        message.setMultiLine (true); message.setReadOnly (true); message.setCaretVisible (false); message.setFont (art.font (18)); message.setBorder ({ 8, 10, 8, 8 });
        addAndMakeVisible (ok); addAndMakeVisible (cancel); addChildComponent (message);
        cancel.onClick = [this] { dismiss(); };
        ok.onClick = [this] { accept(); };
        setWantsKeyboardFocus (true);
    }

    struct Field { juce::String label, value; juce::StringArray choices; bool tall = false; };
    // `done` gets the values when the first button is pressed, and returns an error to show or nothing.
    void ask (const juce::String& titleText, const std::vector<Field>& f, const juce::String& button, std::function<juce::String (juce::StringArray)> then)
    {
        begin (titleText, button, true);
        done = std::move (then);
        for (const auto& x : f)
        {
            auto* l = labels.add (new juce::Label ({}, x.label)); l->setFont (art.font (17)); l->setColour (juce::Label::textColourId, juce::Colour (0xff9aa1ab)); l->setJustificationType (juce::Justification::centredRight); addAndMakeVisible (l);
            if (x.choices.isEmpty())
            {
                auto* e = new juce::TextEditor(); inputs.add (e); e->setFont (art.font (19)); e->setText (x.value, false); e->setTitle (x.label); e->setIndents (8, 4);
                if (x.tall) { e->setMultiLine (true); e->setReturnKeyStartsNewLine (false); }
                e->onReturnKey = [this] { accept(); }; e->onEscapeKey = [this] { dismiss(); };
                e->setSelectAllWhenFocused (true);
            }
            else
            {
                auto* c = new juce::ComboBox(); inputs.add (c); c->setEditableText (true); c->setTitle (x.label);
                int id = 1; for (const auto& o : x.choices) if (o.isNotEmpty()) c->addItem (o, id++);
                c->setText (x.value, juce::dontSendNotification);
            }
            tall.push_back (x.tall);
            addAndMakeVisible (inputs.getLast());
        }
        int h = 64 + 60; for (const bool t : tall) h += t ? 84 : 40;
        place (620, h);
        if (! inputs.isEmpty()) inputs[0]->grabKeyboardFocus();
    }
    void tell (const juce::String& titleText, const juce::String& text, const juce::String& button = "OK", std::function<void()> then = {}, bool withCancel = false)
    {
        begin (titleText, button, withCancel);
        if (then) done = [then] (juce::StringArray) { then(); return juce::String(); };
        message.setText (text, false); message.setVisible (true);
        const int lines = juce::StringArray::fromLines (text).size() + text.length() / 110;
        place (760, juce::jlimit (190, 440, 130 + lines * 22));
        grabKeyboardFocus();
    }
    void dismiss() { setVisible (false); done = nullptr; working = false; if (closed) closed(); }
    void accept()
    {
        if (! done) { dismiss(); return; }
        juce::StringArray v;
        for (auto* i : inputs) v.add (dynamic_cast<juce::TextEditor*> (i) != nullptr ? static_cast<juce::TextEditor*> (i)->getText() : static_cast<juce::ComboBox*> (i)->getText());
        auto f = done; // may open another sheet
        ++round; const int now = round;
        error = f (v);
        if (now == round) { if (error.isEmpty()) dismiss(); else repaint(); }
    }
    // A bar that goes on until `dismiss`; the button stops the work.
    void progress (const juce::String& titleText, std::function<void()> stop) { begin (titleText, "STOP", false); working = true; done = [stop] (juce::StringArray) { stop(); return juce::String ("Stopping..."); }; place (460, 150); }
    void setProgress (float p) { if (working && std::fabs (p - amount) > 0.004f) { amount = p; repaint(); } }

    std::function<void()> closed;
    juce::String titleShown() const { return title; }
    juce::String messageShown() const { return message.getText(); }
    juce::Component* input (int i) { return inputs[i]; }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.isKeyCode (juce::KeyPress::escapeKey) && cancel.isVisible()) { dismiss(); return true; }
        if (k.isKeyCode (juce::KeyPress::returnKey) || k.isKeyCode (juce::KeyPress::escapeKey)) { if (! working) accept(); return true; }
        return false;
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.62f));
        const auto r = card.toFloat();
        g.setColour (juce::Colour (0xff1e2125)); g.fillRoundedRectangle (r, 6);
        g.setColour (juce::Colour (0xffffb000).withAlpha (0.7f)); g.drawRoundedRectangle (r.reduced (0.5f), 6, 1);
        g.setColour (juce::Colours::white); g.setFont (juce::Font (juce::FontOptions (art.wide).withHeight (24)));
        g.drawText (title, card.reduced (22, 0).withHeight (54), juce::Justification::centredLeft, true);
        if (working)
        {
            const auto b = juce::Rectangle<float> (r.getX() + 22, r.getY() + 62, r.getWidth() - 44, 10);
            g.setColour (juce::Colour (0xff101113)); g.fillRoundedRectangle (b, 4); g.setColour (juce::Colour (0xffffb000)); g.fillRoundedRectangle (b.withWidth (juce::jmax (8.0f, b.getWidth() * amount)), 4);
        }
        g.setColour (juce::Colour (0xffff6a58)); g.setFont (art.font (17));
        g.drawFittedText (error, card.getX() + 22, card.getBottom() - 48, card.getWidth() - 270, 34, juce::Justification::centredLeft, 2, 0.8f);
    }
    void resized() override { place (card.getWidth(), card.getHeight()); }

private:
    void begin (const juce::String& t, const juce::String& button, bool withCancel)
    {
        ++round;
        labels.clear(); inputs.clear(); tall.clear(); error = {}; done = nullptr; working = false; amount = 0;
        message.setVisible (false); title = t; ok.setButtonText (button); cancel.setVisible (withCancel);
        setVisible (true); toFront (false); repaint();
    }
    void place (int w, int h)
    {
        card = juce::Rectangle<int> (w, h).withCentre (getLocalBounds().getCentre());
        int y = card.getY() + 58;
        for (int i = 0; i < inputs.size(); ++i) { const int t = tall[size_t (i)] ? 76 : 32; labels[i]->setBounds (card.getX() + 12, y, 138, 32); inputs[i]->setBounds (card.getX() + 156, y, w - 180, t); y += t + 8; }
        message.setBounds (card.getX() + 22, y - 2, w - 44, h - 58 - 62);
        ok.setBounds (card.getRight() - 22 - 110, card.getBottom() - 46, 110, 30);
        cancel.setBounds (card.getRight() - 22 - 110 - 118, card.getBottom() - 46, 110, 30);
        repaint();
    }
    const panel::Art& art;
    juce::Rectangle<int> card;
    juce::String title, error;
    juce::OwnedArray<juce::Label> labels;
    juce::OwnedArray<juce::Component> inputs;
    std::vector<bool> tall;
    juce::TextEditor message;
    juce::TextButton ok { "OK" }, cancel { "CANCEL" };
    std::function<juce::String (juce::StringArray)> done;
    bool working = false; float amount = 0; int round = 0;
};
