#pragma once
#include "FrontPanel.h"
#include "PanelMap.h"
#include "Processor.h"
// The keyboard front panel after the user's reference images. Everything is drawn from vectors, so it stays sharp at any size.
class Gui final : public juce::AudioProcessorEditor, public juce::TooltipClient, private juce::Timer {
public:
    explicit Gui(WsProcessor&); ~Gui() override;
    void paint(juce::Graphics&) override; void resized() override; bool keyPressed(const juce::KeyPress&) override;
    void mouseDown(const juce::MouseEvent&) override; void mouseDrag(const juce::MouseEvent&) override; void mouseUp(const juce::MouseEvent&) override; void mouseDoubleClick(const juce::MouseEvent&) override; void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void mouseMove(const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    map::Id hit(map::P) const; float scale() const { return float(getWidth()) / map::W; } void showSettings(bool); void showZoom(bool); bool zoomShown() const { return zoom; } ws::FrontPanel panel;
    static juce::Font font(float size); static float textWidth(const char* s, float size); juce::String presetText() const; bool animate = true;
private:
    void timerCallback() override; void rp(map::R); void press(map::Id); void drawStatic(juce::Graphics&); void drawButton(juce::Graphics&, map::R, bool down); void drawKeys(juce::Graphics&, map::R clip); void drawLcd(juce::Graphics&, map::R dots); void drawBar(juce::Graphics&); void drawWheel(juce::Graphics&, map::R, float pos);
    void setParam(const char* id, float v); void gesture(const char* id, bool begin); float param(const char* id) const { return p.params.getRawParameterValue(id)->load(); } void midi(int status, int d1, int d2); void playKey(int note, float y); void bankMenu(); void performanceMenu(); void saveMenu(); void importFile(); void exportFile();
    void dragTo(map::P); map::R zoomR() const { return { 500, 384, 1138, 262 }; } map::R zoomDots() const { return zoomR().reduced(24, 12); }
    struct Look : juce::LookAndFeel_V4 { Look() { auto c = getDarkColourScheme(); using U = ColourScheme::UIColour; c.setUIColour(U::windowBackground, juce::Colour(0xff1b1b1d)); c.setUIColour(U::widgetBackground, juce::Colour(0xff262628)); c.setUIColour(U::menuBackground, juce::Colour(0xff1b1b1d)); c.setUIColour(U::outline, juce::Colour(0xff6a6a6c)); c.setUIColour(U::defaultFill, juce::Colour(0xff3c3c3f)); c.setUIColour(U::highlightedFill, juce::Colour(0xff4c5a30)); setColourScheme(c); } } look;
    WsProcessor& p; std::unique_ptr<juce::Component> settings; std::unique_ptr<juce::FileChooser> chooser; juce::TooltipWindow tips{ this, 900 }; juce::Image bg; float bgScale = 0;
    map::Id held = map::None; map::P last; int note = -1; float dialAngle = -2.2f, dialAcc = 0, wheelAcc = 0, bend = 0, mod = 0; bool zoom = false, editing = false; unsigned rev = 0; std::array<uint32_t, 4> keysOn{}; float sVol = -1, sX = 9, sY = 9; bool sLed = false; juce::String sName;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Gui)
};
std::unique_ptr<juce::Component> makeSettings(WsProcessor&, std::function<void()> close, std::function<void(int width)> resize);
