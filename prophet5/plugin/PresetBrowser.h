// The preset browser: folders, banks and playlists on the left, the list in the middle, everything about the
// selected preset on the right. It lies over the panel while it is open; the keyboard stays in reach.
// Selecting only shows a preset. Enter, a double click or LOAD plays it.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PanelArt.h"
#include "Processor.h"
#include <juce_gui_basics/juce_gui_basics.h>

class PresetBrowser : public juce::Component, public juce::KeyListener, private juce::TableListBoxModel
{
public:
    PresetBrowser (Processor&, const panel::Art&);
    ~PresetBrowser() override;

    std::function<void (int id)> editInfo;                              // asks for the texts of a preset
    std::function<void (std::vector<int>)> removePresets;
    std::function<void (juce::String title, juce::String start, std::function<void (juce::String)>)> askName;
    std::function<void()> close, focusSearch;
    std::function<void (juce::String)> showError;

    void setText (const juce::String&);                                 // what Search looks for
    void open (int place, const juce::String& bank = {});               // a folder, or kFavorites, kPlaylists + n, kEverything
    void clearFilters();
    const PresetStore::Query& query() const { return q; }
    const std::vector<int>& list() const { return found; }
    std::vector<int> selection() const;
    int  selected() const;                                              // id, or -1
    void select (int id);
    void loadSelected();
    void step (int by);                                                 // previous or next in the present list, and load it
    juce::String placeName() const;
    juce::String nameOf (int id) const;
    juce::String infoText() const { return info.getText(); }
    void toggleFavorite (const std::vector<int>&);
    juce::PopupMenu playlistMenu();                                     // adds the selection to a playlist

    bool keyPressed (const juce::KeyPress&, juce::Component*) override; // the whole window's keys
    using juce::Component::keyPressed;
    void refresh();                                                     // called by the window's timer
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Places : juce::ListBoxModel
    {
        explicit Places (PresetBrowser& b) : br (b) {}
        int  getNumRows() override { return int (rows.size()); }
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
        void listBoxItemClicked (int, const juce::MouseEvent&) override;
        void selectedRowsChanged (int) override;
        juce::String getNameForRow (int r) override { return juce::isPositiveAndBelow (r, int (rows.size())) ? rows[size_t (r)].label : juce::String(); }
        struct Row { enum Kind { place, bank, heading } kind; int where; juce::String label; int count; };
        std::vector<Row> rows;
        PresetBrowser& br;
    };
    enum Columns { colStar = 1, colNumber, colName, colCategory, colBank, colDesigner, colTags };

    int  getNumRows() override { return int (found.size()); }
    void paintRowBackground (juce::Graphics&, int, int, int, bool) override;
    void paintCell (juce::Graphics&, int, int, int, int, bool) override;
    void cellClicked (int, int, const juce::MouseEvent&) override;
    void cellDoubleClicked (int, int, const juce::MouseEvent&) override { loadSelected(); }
    void returnKeyPressed (int) override { loadSelected(); }
    void sortOrderChanged (int, bool) override;
    void selectedRowsChanged (int) override { fillInfo(); }
    juce::String getCellTooltip (int, int) override;

    void search();
    void fillPlaces();
    void fillFilters();
    void fillInfo();
    void rowMenu();

    Processor& proc;
    PresetStore& store;
    const panel::Art& art;
    PresetStore::Query q;
    std::vector<int> found;
    int seen = -1, active = -2;
    bool filling = false, auditioning = false;
    uint64_t changed = 0;

    Places placesModel { *this };
    juce::ListBox places { "Folders and playlists", &placesModel };
    juce::TableListBox table { "Presets", this };
    juce::ComboBox category, tag, designer;
    juce::TextButton clear { "CLEAR" }, load { "LOAD" }, favorite { "FAVORITE" }, playlist { "PLAYLIST +" }, edit { "EDIT INFO" }, remove { "DELETE" }, audition { "AUDITION C5" }, closing { "CLOSE" };
    juce::TextEditor info;
};
