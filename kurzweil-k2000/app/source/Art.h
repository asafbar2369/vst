#pragma once
// The front panel's artwork: the design picture at twice its size without its moving parts (tools/gui makes it), those parts, and the
// printing, which is drawn with fonts and paths so that it is sharp at any size. Coordinates are those of the picture, 1774 x 887.
#include <juce_gui_basics/juce_gui_basics.h>

class Art {  // use it through a juce::SharedResourcePointer
public:
    Art();
    static constexpr float kWidth = 1774, kHeight = 887;

    // The panel without its moving parts, for a component of this size: made once for each size, with exactly the screen's pixels.
    void panel(juce::Graphics&, int width, int height);
    void part(juce::Graphics&, const char* name, juce::Point<float> at, juce::Rectangle<float> clip = {}) const;  // clip: only this much of it
    // A piece of the panel at another place.
    void piece(juce::Graphics&, juce::Rectangle<float> from, juce::Rectangle<float> to) const;

    // One of the two wheels in its slot (at twice its size), turned by an angle: its ridges move, the light stays.
    void wheel(juce::Graphics&, juce::Rectangle<float> slot, float angle) const;
    void keyNames(juce::Graphics&, juce::Rectangle<float> key, juce::Point<float> moved) const;  // what is printed on this key, again
    juce::Font name(float size) const;
    juce::Font readout(float size) const;

private:
    void printing(juce::Graphics&) const;
    struct Print {
        enum Kind { Title, Label, Small, Button, Enter, Key, Tab, Vast, Logo, Thin, Heavy, Count };
        Kind kind;
        const char* text;
        float size, wide, base;
        juce::uint32 colour;
        std::vector<float> x;
    };
    struct Symbol {
        juce::Rectangle<float> area;
        juce::Path path;
        juce::uint32 colour;
    };
    static const std::vector<Print>& prints();
    void draw(juce::Graphics&, const Print&) const;
    void draw(juce::Graphics&, const Symbol&) const;
    // A piece of one of the images at this place, with exactly the screen's pixels.
    void place(juce::Graphics&, const juce::Image& from, juce::Rectangle<int> piece, juce::Rectangle<float> to) const;
    struct Scaled {
        const juce::Image* from;
        juce::Rectangle<int> piece;
        juce::Image image;
    };
    mutable std::vector<Scaled> pieces_;
    juce::Image panel_, parts_, scaled_;
    std::array<juce::Typeface::Ptr, Print::Count> faces_;
    std::vector<Symbol> symbols_;
};
