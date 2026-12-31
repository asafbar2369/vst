#pragma once
// The front panel, drawn 1200 x 560 as in docs/2026-12-24-panel.svg and scaled to the window.
#include <functional>
#include <vector>

#include "Processor.h"
#include "Settings.h"

struct PanelItem {
    const char* id;  // a name of src/k2/buttons.h, a parameter, "settings", or a drive
    float x, y, w, h;
    juce::Rectangle<float> area() const { return {x, y, w, h}; }
};

class Panel : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    static constexpr float kWidth = 1200, kHeight = 560;
    explicit Panel(K2Processor&);
    ~Panel() override;

    static const std::vector<PanelItem>& items();
    static juce::Rectangle<float> display() { return {122, 62, 540, 144}; }
    static juce::Rectangle<float> keys() { return {346, 330, 830, 190}; }
    static juce::Rectangle<float> wheel() { return {880, 62, 100, 100}; }
    std::function<void(const k2::app::PanelEvent&)> post;  // to the engine; the checks listen here
    SettingsPage& settingsPage() { return settings_; }
    void timerCallback() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
    void filesDropped(const juce::StringArray&, int x, int y) override;

private:
    // Without the keyboard this strip of the drawing is left out, and what is below it moves up.
    static constexpr float kCutTop = 310, kCutEnd = 522;
    bool cut() const { return hidden_ && !settings_.isVisible(); }  // the settings page needs the whole height
    float height() const { return cut() ? kHeight - (kCutEnd - kCutTop) : kHeight; }
    void fit(int width);  // the window's shape to that
    juce::Point<float> at(const juce::MouseEvent& e) const { return e.position / (float(getWidth()) / kWidth); }
    juce::Point<float> uncut(juce::Point<float> p) const { return cut() && p.y >= kCutTop ? p.translated(0, kCutEnd - kCutTop) : p; }
    juce::Rectangle<float> onScreen(juce::Rectangle<float> r) const {
        return (cut() && r.getY() >= kCutEnd ? r.translated(0, kCutTop - kCutEnd) : r) * (float(getWidth()) / kWidth);
    }
    void paintDrawing(juce::Graphics&);
    juce::Rectangle<float> handle(const PanelItem&) const;  // where the slider or wheel is now
    juce::RangedAudioParameter* parameter(const juce::String& id) const { return processor_.params().getParameter(id); }
    void redraw(juce::Rectangle<float>);
    void playKey(juce::Point<float>);  // the key under the mouse, if there is one
    void release();
    void diskMenu(const PanelItem&, k2::Drive);
    void choose(const juce::String& title, const juce::String& pattern, int flags, std::function<bool(const juce::Array<juce::File>&, juce::String&)>);
    void tell(const juce::String& text);

    K2Processor& processor_;
    juce::SharedResourcePointer<Lettering> letters_;
    SettingsPage settings_;
    k2::app::Picture picture_;
    juce::Image image_;
    bool dark_ = false;  // the display: light on blue
    bool indigo_ = false;  // the case, as the K2VX's
    bool hidden_ = false;  // the keyboard, with the sliders, wheels and pedals
    juce::String message_;
    bool on_ = false;  // there is an engine
    juce::String os_;
    std::array<juce::String, 3> disks_;  // as the slots show them
    std::unique_ptr<juce::FileChooser> chooser_;
    std::array<float, 10> shown_{};  // of the parameters

    // What the mouse holds:
    std::vector<int> pressed_;  // codes of the buttons drawn as pressed
    int code_ = -1;             // the button's code, or the pair's
    int key_ = -1;
    juce::RangedAudioParameter* held_ = nullptr;
    float from_ = 0, fromY_ = 0;  // of a key too: what the pressure was, and where it was struck
    bool turning_ = false;
    float angle_ = 0, turned_ = 0, dial_ = 2.4f;  // the wheel: of the mouse, not yet sent, as drawn
};
