// The instrument's case, panel, lettering and keyboard bed, drawn from vectors at whatever
// resolution the screen has. Units: the case is 1600 x 687, which is its 37.25 x 16 inches.
// Positions of the panel's outlines, controls and words were measured in the line drawing of the
// panel in Sequential's technical manual TM1000D (figure 4-1); the case, keyboard and wheels in the
// photograph on its cover; colours and materials in the owner's photograph of a Rev 3.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PanelMap.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace panel {

constexpr float kWidth = 1600, kHeight = 687;
constexpr float kScale = 0.8934f;                                        // units per pixel of the drawing
constexpr float X (float d) { return 32.4f + (d - 1277) * kScale; }      // figure 4-1 to units
constexpr float Y (float d) { return 49.2f + (d - 298) * kScale; }

constexpr float kPanelTop = 17, kPanelBottom = 322, kCheek = 20, kKeysTop = 433, kKeysBottom = 661;
constexpr float kKeysLeft = 158, kKeysRight = 1576;
constexpr float kCapW = 20.5f, kCapH = 28;                               // a push button's cap
constexpr float kKnobR = 16.2f, kDigitR = 27.6f;                         // knob skirt; circle of the numerals

enum class Scale { zeroToTen, centreZero };
struct KnobPlace { int control; float x, y; Scale scale; bool silver; }; // control: Processor's index
enum class Cap { black, grey, orange };
struct SwitchPlace { const char* id; float x, y; Cap cap; };
struct Outline { juce::Rectangle<float> box; float gapFrom, gapTo; };    // the gap in the top line holds the title
struct Line { float x1, y1, x2, y2; };
struct Print { juce::String text; juce::Path path; juce::Rectangle<float> ink; };

extern const KnobPlace kKnobPlaces[26];
extern const SwitchPlace kSwitchPlaces[37];
constexpr juce::Point<float> kPitchWheel { 70, 545 }, kModWheel { 126, 545 };
constexpr float kWheelW = 15, kWheelH = 104;
const juce::Rectangle<float> kDisplay { X (2202.5f) - 20, Y (529.5f) - 14, 40, 28 };

constexpr float knobAngle (float v) { return juce::degreesToRadians (-150.0f + 300.0f * v); } // 30 degrees a mark

class Art
{
public:
    Art();
    void paint (juce::Graphics&) const;          // everything that doesn't move, in units
    const std::vector<Print>& prints() const { return words; }
    const std::vector<Outline>& outlines() const { return boxes; }
    const std::vector<Line>& lines() const { return rules; }

    juce::Typeface::Ptr wide, narrow, uncial;
    juce::Font font (float height) const { return juce::Font (juce::FontOptions (narrow).withHeight (height)); }

private:
    // capitals of the given height, centred on x and on the line y
    Print word (const juce::String&, float x, float y, float cap, const juce::Typeface::Ptr&, float tracking = 0.03f) const;
    void add (const juce::String&, float x, float y, float cap = 6.9f, float tracking = 0.03f);
    void box (float x, float y, float w, float h, const char* title, float titleX = 0);
    void ruled (const char* text, float from, float to, float y);
    void wave (int shape, float x, float y);

    void paintWood (juce::Graphics&) const;
    void paintPanel (juce::Graphics&) const;
    void paintKnob (juce::Graphics&, float x, float y, bool silver) const;

    std::vector<Print> words;
    std::vector<Outline> boxes;
    std::vector<Line> rules, ticks;
    juce::Path waves;
    juce::Image walnut, grain;
    Print badge;
};

} // namespace panel
