#pragma once
// The panel's lettering, as on the real one: a condensed Helvetica. The fonts are in the program, so it looks the same everywhere.
#include <juce_gui_basics/juce_gui_basics.h>

#include "Fonts.h"

struct Lettering {  // use it through a juce::SharedResourcePointer
    juce::Font regular(float size) const { return make(regular_, size); }
    juce::Font slanted(float size) const { return make(slanted_, size); }
    juce::Font bold(float size) const { return make(bold_, size); }  // slanted too

    // The first letter bold, the rest not. x: the middle, or the left end.
    void draw(juce::Graphics& g, const juce::String& text, float x, float y, float size, bool centred = true) const {
        const auto first = text.substring(0, 1), rest = text.substring(1);
        const float gap = size * .03f, width = juce::GlyphArrangement::getStringWidth(bold(size), first) + gap;
        if (centred) x -= (width + juce::GlyphArrangement::getStringWidth(slanted(size), rest)) / 2;
        juce::GlyphArrangement line;
        line.addLineOfText(bold(size), first, x, y);
        line.addLineOfText(slanted(size), rest, x + width, y);
        line.draw(g);
    }

private:
    static juce::Typeface::Ptr load(const char* data, int size) { return juce::Typeface::createSystemTypefaceFor(data, size_t(size)); }
    static juce::Font make(const juce::Typeface::Ptr& face, float size) { return juce::Font(juce::FontOptions(face).withPointHeight(size)); }
    juce::Typeface::Ptr regular_ = load(Fonts::NimbusSansNarrowRegular_otf, Fonts::NimbusSansNarrowRegular_otfSize),
                        slanted_ = load(Fonts::NimbusSansNarrowOblique_otf, Fonts::NimbusSansNarrowOblique_otfSize),
                        bold_ = load(Fonts::NimbusSansNarrowBoldOblique_otf, Fonts::NimbusSansNarrowBoldOblique_otfSize);
};
