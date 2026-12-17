#pragma once
#include "HardwarePanels.h"

// User-supplied reference artwork with live controls. Detailed editors remain
// available for parameters that have no dedicated physical control.
class PhotoPanel final : public juce::Component, private juce::Timer
{
public:
    PhotoPanel (La50Processor&, D50Panel&);
    ~PhotoPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void visibilityChanged() override;
    int keyAt (juce::Point<float> referencePoint) const;
    void playKey (int note);
    void stopKey();
    int controlCount() const noexcept { return (int) controls.size(); }
    bool artworkLoaded() const noexcept { return artwork.isValid(); }

private:
    struct Control;
    void timerCallback() override;
    void addButton (juce::Rectangle<float>, const juce::String&, std::function<void()>);
    void addFader (juce::Rectangle<float>, juce::Slider&, const juce::String&);
    juce::Point<float> toReference (juce::Point<float>) const;
    juce::Rectangle<float> toScreen (juce::Rectangle<float>) const;
    La50Processor& proc;
    D50Panel& d50;
    juce::Image artwork;
    juce::Rectangle<float> source, picture;
    std::vector<std::unique_ptr<Control>> controls;
    std::array<float,128> glow {};
    double lastGlow = juce::Time::getMillisecondCounterHiRes();
    int heldNote = -1;
    juce::String status;
    juce::TooltipWindow tooltips { this, 500 };
};
