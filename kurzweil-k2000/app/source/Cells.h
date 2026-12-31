#pragma once
// The settings of a page as knobs and choices. What a setting is called, its range and how its values read come from the K2000's own
// definitions (src/objects), so a page here says what the page on the display says.
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "Theme.h"

struct Setting {
    enum Kind { Knob, Choice, Switch, Heading };
    juce::String key, label;  // key: which setting it is, whatever its value
    Kind kind = Knob;
    int value = 0, min = 0, max = 1, on = 1;
    juce::String hint;
    bool control = false;  // a control source
    std::function<juce::String(int)> text;
    std::function<std::optional<int>(const juce::String&)> parse;
    std::function<void(juce::PopupMenu&, std::function<void(int)>)> choices;
    std::function<void(int)> change;
};

class Cell : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kWidth = 104, kHeight = 78;
    void show(Setting s);
    const Setting& setting() const { return s_; }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

private:
    void to(int value);
    void type();
    Setting s_;
    int from_ = 0;
    float turned_ = 0;
    juce::SharedResourcePointer<Lettering> letters_;
    std::unique_ptr<juce::TextEditor> editor_;
};

class CellGrid : public juce::Component {
public:
    CellGrid();
    void show(std::vector<Setting>);  // the same settings with other values: the cells stay, also the one that is being turned
    void resized() override;
    Cell* find(const juce::String& key) const;
    int count() const { return int(cells_.size()); }

private:
    void lay();
    juce::Viewport view_;
    juce::Component inside_;
    std::vector<std::unique_ptr<Cell>> cells_;
};
