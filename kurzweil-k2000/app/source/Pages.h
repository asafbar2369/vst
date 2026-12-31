#pragma once
// The pages over the front panel: the VAST editor, the effects editor and the preset browser. They show and change what is in the
// K2000's memory, through the Librarian.
#include "Cells.h"
#include "Librarian.h"

class Page : public juce::Component {
public:
    explicit Page(Librarian& l) : librarian_(l) {}
    virtual void refresh() = 0;  // something in the Librarian is new
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}  // else the panel below gets it
protected:
    Librarian& librarian_;
    juce::SharedResourcePointer<Lettering> letters_;
};

// The algorithm of a layer: its blocks and wires. A click on a block shows its page, one on its name chooses another function.
class AlgorithmView : public juce::Component {
public:
    std::function<void(int block)> onBlock;
    std::function<void(int block, int code)> onFunction;
    void show(const Librarian::Program&, int layer, int block);
    juce::Rectangle<float> area(int block) const;  // 0: pitch, 1 to 4
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    Librarian::Program program_;
    int layer_ = 0, block_ = 0;
    std::vector<kv::prog::Block> blocks_;
    juce::SharedResourcePointer<Lettering> letters_;
};

// An envelope as a line. Its points can be dragged: up and down for the level, to the side for the time.
class EnvelopeView : public juce::Component {
public:
    std::function<void(const kv::prog::Field&, int)> onChange;
    void show(const Librarian::Program&, int layer, int tag);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    juce::Point<float> point(int i) const;  // -1: the start

private:
    int level(int i) const;
    int time(int i) const;
    Librarian::Program program_;
    int layer_ = 0, tag_ = 0, held_ = -1, fromLevel_ = 0, fromTime_ = 0;
    juce::SharedResourcePointer<Lettering> letters_;
};

class VastPage : public Page {
public:
    explicit VastPage(Librarian&);
    void refresh() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void open(const juce::String& section);  // "Pitch", "F1", ..., "Keymap", "Layer", "Amp Env", ...
    const juce::String& shownSection() const { return section_; }
    int layer() const { return layer_; }
    void showLayer(int);
    CellGrid& grid() { return grid_; }
    AlgorithmView& algorithm() { return algorithm_; }
    EnvelopeView& envelope() { return envelope_; }

private:
    void change(int layer, const kv::prog::Field&, int value);
    void add(std::vector<Setting>&, int layer, const kv::prog::Fields&, const juce::String& prefix);
    void layerMenu();
    juce::OwnedArray<juce::TextButton> layers_, sections_;
    juce::TextButton layerMenu_{"Layer..."}, undo_{"Undo"}, redo_{"Redo"}, less_{"<"}, more_{">"};
    AlgorithmView algorithm_;
    EnvelopeView envelope_;
    CellGrid grid_;
    juce::String section_ = "F1";
    int layer_ = 0, envelopeTag_ = 0;
};

class EffectsPage : public Page {
public:
    explicit EffectsPage(Librarian&);
    void refresh() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    CellGrid& program() { return program_; }
    CellGrid& effect() { return effect_; }

private:
    CellGrid program_, effect_;
    juce::TextButton type_, copy_{"Copy to edit"};
};

class BrowserPage : public Page, private juce::ListBoxModel {
public:
    explicit BrowserPage(Librarian&, juce::PropertiesFile&);
    void refresh() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void choose(int bank);  // -1: all, -2: the user's, -3: the favourites
    juce::TextEditor& search() { return search_; }
    const std::vector<int>& shown() const { return shown_; }
    void saveAs() { copy_.onClick(); }
    void load() { import_.onClick(); }

private:
    int getNumRows() override { return (int(shown_.size()) + kColumns - 1) / kColumns; }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow(int row, bool, juce::Component*) override;
    void filter();
    void filed(const juce::String& err);
    bool favourite(int id) const;
    static constexpr int kColumns = 4;
    struct Row;
    juce::PropertiesFile& settings_;
    juce::TextEditor search_;
    juce::OwnedArray<juce::TextButton> banks_;
    juce::TextButton create_{"New"}, copy_{"Save as..."}, rename_{"Rename..."}, remove_{"Delete..."}, import_{"Import .krz..."}, export_{"Export .krz..."};
    juce::ListBox list_;
    std::vector<int> shown_;
    int bank_ = -1;
    std::unique_ptr<juce::FileChooser> chooser_;
    std::unique_ptr<juce::AlertWindow> ask_;
};
