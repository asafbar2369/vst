#pragma once
// The window: the front of a K2000 as in the design picture, and over it the pages of the editors. Laid out in the picture's own size,
// 1774 x 887, and scaled as a whole.
#include <functional>
#include <vector>

#include "Art.h"
#include "Librarian.h"
#include "Pages.h"
#include "Processor.h"
#include "Settings.h"

struct PanelItem {
    enum Where { Always, Front, Page };  // on the front only, or only below a page
    const char* id;  // a name of src/k2/buttons.h, a parameter, or what the title bar and the tabs do
    float x, y, w, h;
    Where where = Front;
    const char* tip = "";
    juce::Rectangle<float> area() const { return {x, y, w, h}; }
};

class Panel : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, public juce::TooltipClient, private juce::Timer {
public:
    static constexpr float kWidth = Art::kWidth, kHeight = Art::kHeight, kFolded = 58;
    explicit Panel(K2Processor&);
    ~Panel() override;

    static const std::vector<PanelItem>& items();
    static juce::Rectangle<float> display() { return {794, 245.5f, 310, 92.5f}; }  // the K2000's 240 x 64 pixels
    static juce::Rectangle<float> frontKeys() { return {260, 482.5f, 1481, 243}; }
    juce::Rectangle<float> keys() const { return frontKeys().transformedBy(keyboard()); }
    juce::Rectangle<float> keyArea(int key) const;  // 36 to 96, where it is now
    static juce::Rectangle<float> wheel() { return {1264, 221.7f, 130, 130}; }
    std::function<void(const k2::app::PanelEvent&)> post;  // to the engine; the checks listen here
    static const char* disclaimer();
    static juce::Rectangle<float> page() { return {12, 66, 1750, 534}; }
    static constexpr float kPageScale = 534 / 434.f;  // the pages are laid out 434 high
    enum Tab { Front, Vast, Effects, Browser, Setup };
    static bool isModulation(const juce::String& section);  // of the VAST page: the MOD tab
    void show(Tab);
    Tab shownTab() const { return tab_; }
    SettingsPage& settingsPage() { return settings_; }
    VastPage& vastPage() { return vast_; }
    EffectsPage& effectsPage() { return effects_; }
    BrowserPage& browserPage() { return browser_; }
    Librarian& librarian() { return librarian_; }
    void timerCallback() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
    void filesDropped(const juce::StringArray&, int x, int y) override;
    void parentHierarchyChanged() override;
    juce::String getTooltip() override;
    bool folded() const { return folded_; }

private:
    juce::Component* pageOf(Tab);
    juce::DocumentWindow* standalone() const;  // the program's window; null in a host
    void centre();       // the program's window on the screen
    void fit(int width);  // the window's shape to that
    float scale() const { return float(getWidth()) / kWidth; }
    juce::Point<float> at(const juce::MouseEvent& e) const { return e.position / scale(); }
    juce::Rectangle<float> onScreen(juce::Rectangle<float> r) const { return r * scale(); }
    juce::AffineTransform keyboard() const;  // from the front to where the keys are now
    bool shows(const PanelItem& i) const { return i.where == PanelItem::Always || (i.where == PanelItem::Front) == (tab_ == Front); }
    const PanelItem* itemAt(juce::Point<float>) const;
    int keyAt(juce::Point<float>) const;
    int litTab() const;
    void act(const PanelItem&);  // of the title bar and the tabs
    void mode(const char* button);  // to the front, and this mode of the K2000
    void window(const char* id);
    void paintFront(juce::Graphics&);
    void paintDisplay(juce::Graphics&);
    void paintKeys(juce::Graphics&);
    void paintStrip(juce::Graphics&);
    void paintKey(juce::Graphics&, juce::Rectangle<float>, bool down);  // of the panel: pressed, or under the mouse
    void setHover(const PanelItem*);
    void fileMenu();
    void openFiles();  // K2000 files as a disk
    juce::Rectangle<float> handle(const PanelItem&) const;  // where the slider or wheel is now
    juce::RangedAudioParameter* parameter(const juce::String& id) const { return processor_.params().getParameter(id); }
    void redraw(juce::Rectangle<float>);
    void playKey(juce::Point<float>);  // the key under the mouse, if there is one
    void release();
    void diskMenu(const PanelItem&);
    void addDrive(juce::PopupMenu&, k2::Drive);
    void choose(const juce::String& title, const juce::String& pattern, int flags, std::function<bool(const juce::Array<juce::File>&, juce::String&)>);
    void tell(const juce::String& text);

    K2Processor& processor_;
    juce::SharedResourcePointer<Lettering> letters_;
    juce::SharedResourcePointer<Art> art_;
    theme::Look look_;
    Librarian librarian_;
    VastPage vast_;
    EffectsPage effects_;
    BrowserPage browser_;
    SettingsPage settings_;
    juce::TooltipWindow tips_{this, 600};
    Tab tab_ = Front;
    int machine_ = -1, changes_ = 0;
    uint32_t voices_ = 0;
    float level_[2] = {};
    k2::app::Picture picture_;
    bool dark_ = false;  // the display: light on dark
    bool folded_ = false;  // only the title bar is left
    int first_ = 0;        // the width that it opened with
    int before_ = 0;       // the width before it was made as large as the screen
    juce::Component::SafePointer<juce::DocumentWindow> window_;
    juce::ComponentDragger dragger_;
    bool dragging_ = false;
    const PanelItem* hover_ = nullptr;
    const PanelItem* down_ = nullptr;  // of the title bar and the tabs
    juce::Image screen_;               // the display's ink, with the screen's own pixels
    juce::String message_;
    bool on_ = false;  // there is an engine
    juce::String os_;
    juce::StringArray missing_;
    std::array<juce::String, 3> disks_;  // as the slots show them
    std::unique_ptr<juce::FileChooser> chooser_;
    std::array<float, 32> shown_{};  // of the parameters

    // What the mouse holds:
    std::vector<int> pressed_;  // codes of the buttons drawn as pressed
    int code_ = -1;             // the button's code, or the pair's
    int key_ = -1;
    juce::RangedAudioParameter* held_ = nullptr;
    float from_ = 0, fromY_ = 0;  // of a key too: what the pressure was, and where it was struck
    bool turning_ = false;
    float angle_ = 0, turned_ = 0, dial_ = 1.427f;  // the wheel: of the mouse, not yet sent, as drawn
};
