// The window: the instrument, a toolbar above and one below it, and the preset browser over the panel.
// Everything sits on one stage laid out in fixed units and scaled as a whole.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Controls.h"
#include "Importer.h"
#include "PresetBrowser.h"
#include "Sheet.h"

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
    void drawTableHeaderBackground (juce::Graphics&, juce::TableHeaderComponent&) override;
    void drawTableHeaderColumn (juce::Graphics&, juce::TableHeaderComponent&, const juce::String&, int, int, int, bool, bool, int) override;
    juce::Font getLabelFont (juce::Label& l) override { return art.font (l.getFont().getHeight()); }
    juce::Rectangle<int> getTooltipBounds (const juce::String& t, juce::Point<int> p, juce::Rectangle<int> a) override { return LookAndFeel_V4::getTooltipBounds (t, p, a); }
    const panel::Art& art;
};

class Editor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    PresetBrowser& presetBrowser() { return presets; }
    Sheet& sheetShown() { return sheet; }
    juce::Component& controls() { return stage; }         // the parent of every knob, button and key
    const panel::Art& artwork() const { return *art; }
    void setZoom (double);
    void showBrowser (bool);
    bool browserOpen() const { return presets.isVisible(); }
    static constexpr int kMargin = 18, kStageW = int (panel::kWidth) + 2 * kMargin, kBar = 48, kFoot = 36;
    static constexpr int kStageH = kBar + kMargin - 4 + int (panel::kHeight) + kMargin + 2 + kFoot;
    int stageHeight() const { return kStageH; }
    juce::Point<int> caseAt() const { return { kMargin, kBar + kMargin - 4 }; }

    // What the menus do, callable on their own.
    juce::PopupMenu mainMenu();
    void newPreset();
    void savePreset();
    void savePresetAs();
    void editInfo (int id);
    void importFiles (const juce::Array<juce::File>&);      // files and folders, on a thread of its own
    bool importing() const { return job != nullptr; }
    juce::Slider& knob (int control) { return *turners[control]; }
    float lightShown (int button) const { return buttons[button]->shownLight(); }
    void refresh() { timerCallback(); }
    juce::String exportTo (const juce::File&, const std::vector<int>& ids, const juce::String& bank); // an error, or empty
    std::vector<int> exportable() const;                    // the selection, or the loaded preset
    void startLearning (bool);

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    // What never changes is drawn once for the screen's resolution and then only copied.
    struct Backdrop : juce::Component
    {
        explicit Backdrop (Editor& e) : ed (e) { setInterceptsMouseClicks (false, false); setOpaque (true); }
        void paint (juce::Graphics&) override;
        void draw (juce::Graphics&);
        Editor& ed; juce::Image image; float scale = 0;
    };
    struct Info : juce::Component
    {
        explicit Info (const panel::Art& a) : art (a) { setInterceptsMouseClicks (false, false); }
        void set (const juce::String& n, const juce::String& v, const juce::String& h) { if (n == name && v == value && h == hint) return; name = n; value = v; hint = h; repaint(); }
        void paint (juce::Graphics&) override;
        const panel::Art& art; juce::String name, value, hint;
    };
    // The loaded preset's number, name and folder. A click opens the browser.
    struct NameField : juce::Button
    {
        explicit NameField (const panel::Art& a) : juce::Button ("Current preset"), art (a) {}
        void set (const juce::String& n, const juce::String& t, const juce::String& w) { if (n == number && t == name && w == where) return; number = n; name = t; where = w; setTitle ("Current preset: " + n + " " + t); repaint(); }
        void paintButton (juce::Graphics&, bool, bool) override;
        const panel::Art& art; juce::String number, name, where;
    };
    struct Meter : juce::Component, juce::SettableTooltipClient
    {
        explicit Meter (const panel::Art& a) : art (a) {}
        void set (const juce::String& l, const juce::String& t, float f) { if (l == label && t == value && std::fabs (f - fill) < 0.004f) return; label = l; value = t; fill = f; repaint(); }
        void paint (juce::Graphics&) override;
        const panel::Art& art; juce::String label, value; float fill = 0;
    };
    struct Job { std::atomic<bool> cancel { false }, done { false }; std::atomic<float> progress { 0 }; importer::Result result; };

    void timerCallback() override;
    void knobMenu (int);
    void describe (int control);
    void layout();
    void applySize (double zoom);
    void finishImport();
    void showMenu (juce::PopupMenu, juce::Component&);
    juce::PopupMenu importMenu(), exportMenu();
    void chooseImport (bool folder, bool banks);
    void chooseExport (std::vector<int>, juce::String bank, bool asBank);
    void removePresets (std::vector<int>);
    void fail (const juce::String& e) { if (e.isNotEmpty()) sheet.tell ("That did not work", e); }

    Processor& proc;
    PresetStore& store;
    juce::SharedResourcePointer<panel::Art> art;
    BarLook look { *art };
    juce::Component stage;
    Backdrop backdrop { *this };
    Info info { *art };
    juce::OwnedArray<Turner> turners;                       // by Processor's control index
    juce::OwnedArray<PanelSwitch> buttons;
    Wheel* pitch = nullptr;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    std::array<float, Processor::kTune> hand {}; // where a hand last put each knob
    std::array<int, Processor::kTune> keep {}; // ticks for which a knob stays where a hand put it
    DigitDisplay digits;
    Keys keys;
    PresetBrowser presets;
    Sheet sheet { *art };
    NameField current { *art };
    Meter cpu { *art }, voices { *art };
    juce::TextButton menu { "MENU" }, browse { "PRESETS" }, previous { "<" }, next { ">" }, init { "INIT" }, save { "SAVE" }, saveAs { "SAVE AS" }, import { "IMPORT" }, exporting { "EXPORT" }, learn { "MIDI LEARN" };
    juce::TextButton panicButton { "PANIC" }, tuning { "PITCH: CORRECTED" };
    juce::ComboBox zoom, channel;
    juce::TextEditor find;
    juce::Component missingPage;
    juce::TextEditor missing;
    juce::TextButton search { "Search again" };
    bool focusAtStart, dropping = false, learnMode = false, wasLearning = false;
    int ticks = 0, described = -1, idle = 0;
    juce::ComponentBoundsConstrainer shape;
    std::unique_ptr<juce::FileChooser> chooser;
    std::shared_ptr<Job> job;
    juce::TooltipWindow tips { this, 600 };
};
