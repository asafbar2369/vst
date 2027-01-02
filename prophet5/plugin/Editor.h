// The window: a modern bar and preset browser on top, kept apart from the instrument below it.
// Everything sits on one stage laid out in fixed units and scaled as a whole.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Controls.h"
#include "PresetBrowser.h"

// Flat, dark controls for the bar, in the panel's typeface.
struct BarLook : juce::LookAndFeel_V4
{
    explicit BarLook (const panel::Art&);
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override { return art.narrow; }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return art.font (17); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return art.font (17); }
    juce::Font getPopupMenuFont() override { return art.font (18); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    const panel::Art& art;
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    PresetBrowser& presetBrowser() { return presets; }
    juce::Component& controls() { return stage; }         // the parent of every knob, button and key
    const panel::Art& artwork() const { return *art; }
    void setZoom (double);
    void showBrowser (bool);
    static constexpr int kMargin = 18, kStageW = int (panel::kWidth) + 2 * kMargin, kBar = 46, kDrawer = 184;
    int stageHeight() const { return kBar + (drawer ? kDrawer : 0) + kMargin - 4 + int (panel::kHeight) + kMargin + 6; }
    juce::Point<int> caseAt() const { return { kMargin, kBar + (drawer ? kDrawer : 0) + kMargin - 4 }; }

private:
    // What never changes is drawn once for the screen's resolution and then only copied.
    struct Backdrop : juce::Component
    {
        explicit Backdrop (Editor& e) : ed (e) { setInterceptsMouseClicks (false, false); setOpaque (true); }
        void paint (juce::Graphics&) override;
        void draw (juce::Graphics&);
        Editor& ed; juce::Image image; float scale = 0; bool open = false;
    };
    struct Info : juce::Component
    {
        explicit Info (const panel::Art& a) : art (a) { setInterceptsMouseClicks (false, false); }
        void set (const juce::String& n, const juce::String& v, const juce::String& h) { if (n == name && v == value && h == hint) return; name = n; value = v; hint = h; repaint(); }
        void paint (juce::Graphics&) override;
        const panel::Art& art; juce::String name, value, hint;
    };

    void timerCallback() override;
    void knobMenu (int);
    void describe (int control);
    void layout();
    void fillProgramList();
    void factoryMenu();
    void applySize (double zoom);

    Processor& proc;
    juce::SharedResourcePointer<panel::Art> art;
    BarLook look { *art };
    bool drawer = true;
    juce::Component stage;
    Backdrop backdrop { *this };
    Info info { *art };
    juce::OwnedArray<Turner> turners;                       // by Processor's control index
    juce::OwnedArray<PanelSwitch> buttons;
    Wheel* pitch = nullptr;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    DigitDisplay digits;
    Keys keys;
    PresetBrowser presets;
    juce::TextButton browse { "PRESETS" }, previous { "<" }, next { ">" }, init { "INIT" }, audition { "Audition C5" }, factory { "Restore factory..." };
    juce::TextButton load { "Load programs..." }, save { "Save programs..." }, power { "Power off / on" };
    juce::ComboBox programs, unit, zoom;
    juce::Component missingPage;
    juce::TextEditor missing;
    juce::TextButton search { "Search again" };
    bool focusAtStart;
    juce::int64 listed = -1;
    bool auditioning = false;
    int ticks = 0, described = -1, idle = 0;
    juce::ComponentBoundsConstrainer shape;
    std::unique_ptr<juce::FileChooser> chooser;
};
