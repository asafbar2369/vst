#pragma once
// The lettering of the pages: that of the panel's buttons. The fonts are in the program, so it looks the same everywhere.
#include <juce_gui_basics/juce_gui_basics.h>

#include "Fonts.h"

struct Lettering {  // use it through a juce::SharedResourcePointer
    juce::Font regular(float size) const { return make(regular_, size); }
    juce::Font bold(float size) const { return make(bold_, size); }

private:
    static juce::Typeface::Ptr load(const char* data, int size) { return juce::Typeface::createSystemTypefaceFor(data, size_t(size)); }
    static juce::Font make(const juce::Typeface::Ptr& face, float size) { return juce::Font(juce::FontOptions(face).withPointHeight(size * 1.06f)); }
    juce::Typeface::Ptr regular_ = load(Fonts::SofiaSansSemiCondensedMedium_ttf, Fonts::SofiaSansSemiCondensedMedium_ttfSize),
                        bold_ = load(Fonts::SofiaSansSemiCondensedSemiBold_ttf, Fonts::SofiaSansSemiCondensedSemiBold_ttfSize);
};
