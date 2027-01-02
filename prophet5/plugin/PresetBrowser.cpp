// SPDX-License-Identifier: AGPL-3.0-only
#include "PresetBrowser.h"
#include "Tuning.h"

using namespace juce;

namespace {
const Colour back (0xf7141619), box (0xff1b1e22), line (0xff2c2f34), text (0xffd5d8dd), dim (0xff9aa1ab), amber (0xffffb000), red (0xffff4a38);
constexpr int kSide = 232, kInfo = 336, kPad = 12, kRow = 27, kTop = 42;

void star (Graphics& g, Rectangle<float> r, bool on)
{
    Path p; p.addStar (r.getCentre(), 5, 3.4f, 7.6f);
    g.setColour (on ? amber : Colour (0xff4a505a)); if (on) g.fillPath (p); else g.strokePath (p, PathStrokeType (1.1f));
}
}

PresetBrowser::PresetBrowser (Processor& p, const panel::Art& a) : proc (p), store (p.store()), art (a)
{
    setTitle ("Preset browser");
    setWantsKeyboardFocus (true);
    places.setRowHeight (kRow - 2);
    places.setColour (ListBox::backgroundColourId, box);
    table.setColour (ListBox::backgroundColourId, box);
    table.setRowHeight (kRow);
    table.setHeaderHeight (28);
    table.setMultipleSelectionEnabled (true);
    auto& h = table.getHeader();
    const int fixed = TableHeaderComponent::visible | TableHeaderComponent::resizable | TableHeaderComponent::sortable;
    h.addColumn (" ", colStar, 30, 30, 30, TableHeaderComponent::visible | TableHeaderComponent::sortable);
    h.addColumn ("NO.", colNumber, 52, 46, 80, fixed);
    h.addColumn ("NAME", colName, 262, 120, 600, fixed);
    h.addColumn ("CATEGORY", colCategory, 176, 80, 300, fixed);
    h.addColumn ("BANK", colBank, 154, 70, 400, fixed);
    h.addColumn ("DESIGNER", colDesigner, 160, 70, 300, fixed);
    h.addColumn ("CHARACTERISTICS", colTags, 150, 80, 600, TableHeaderComponent::visible | TableHeaderComponent::resizable);
    h.setStretchToFitActive (true);
    h.setSortColumnId (colNumber, true);
    h.setPopupMenuActive (false);

    const auto filter = [this] (ComboBox& c, const char* title, String PresetStore::Query::* field)
    {
        c.setTitle (title);
        c.onChange = [this, &c, field] { if (filling) return; q.*field = c.getSelectedId() <= 1 ? String() : c.getText(); search(); };
    };
    filter (category, "Category", &PresetStore::Query::category);
    filter (tag, "Characteristic", &PresetStore::Query::tag);
    filter (designer, "Sound designer", &PresetStore::Query::designer);
    clear.onClick = [this] { clearFilters(); };
    closing.onClick = [this] { if (close) close(); };

    load.onClick = [this] { loadSelected(); };
    favorite.onClick = [this] { toggleFavorite (selection()); };
    playlist.onClick = [this] { playlistMenu().showMenuAsync (PopupMenu::Options().withTargetComponent (playlist)); };
    edit.onClick = [this] { if (selected() >= 0 && editInfo) editInfo (selected()); };
    remove.onClick = [this] { if (removePresets) removePresets (selection()); };
    audition.setTitle ("Audition: hold to hear C5, MIDI note 60, with the loaded preset");
    audition.onStateChange = [this]
    {
        if (audition.isDown() == auditioning) return;
        auditioning = audition.isDown();
        if (auditioning) proc.keyboard.noteOn (1, Processor::kAuditionNote, 0.8f); else proc.keyboard.noteOff (1, Processor::kAuditionNote, 0);
    };
    load.setColour (TextButton::textColourOffId, amber);
    info.setMultiLine (true); info.setReadOnly (true); info.setCaretVisible (false); info.setTitle ("Preset information");
    info.setColour (TextEditor::backgroundColourId, box); info.setColour (TextEditor::outlineColourId, Colours::transparentBlack); info.setBorder ({ 8, 10, 8, 6 });
    for (auto* c : std::initializer_list<Component*> { &places, &table, &category, &tag, &designer, &clear, &closing, &info, &load, &favorite, &playlist, &edit, &remove, &audition }) addAndMakeVisible (c);
    search();
}

PresetBrowser::~PresetBrowser() { if (auditioning) proc.keyboard.noteOff (1, Processor::kAuditionNote, 0); }

// ------------------------------------------------------------------------------------ what is shown

String PresetBrowser::nameOf (int id) const
{
    const auto* p = store.find (id);
    if (p == nullptr) return proc.nameOf (id);
    return library::isSlot (id) && (proc.slotChanged (id) || ! proc.running()) && p->name == library::kFactory[id].name ? (proc.running() ? String ("(own program)") : p->name) : p->name;
}

String PresetBrowser::placeName() const
{
    String s = q.place == PresetStore::kEverything ? String ("All Presets") : q.place == PresetStore::kFavorites ? String ("Favorites") : String (PresetStore::folderName (q.place));
    if (q.place >= PresetStore::kPlaylists) { const size_t i = size_t (q.place - PresetStore::kPlaylists); s = i < store.playlists().size() ? store.playlists()[i].name : String(); }
    return q.bank.isNotEmpty() ? q.bank : s;
}

void PresetBrowser::search()
{
    const int keep = selected();
    found = store.search (q);
    table.updateContent();
    table.deselectAllRows();
    if (keep >= 0) select (keep);
    fillFilters();
    fillInfo();
    clear.setEnabled (q.text.isNotEmpty() || q.category.isNotEmpty() || q.tag.isNotEmpty() || q.designer.isNotEmpty());
    seen = store.generation();
    repaint(); table.repaint();
}

void PresetBrowser::setText (const String& t) { if (t != q.text) { q.text = t; search(); if (table.getNumSelectedRows() == 0 && ! found.empty()) table.selectRow (0); } }
void PresetBrowser::open (int place, const String& bank) { q.place = place; q.bank = bank; search(); fillPlaces(); }
void PresetBrowser::clearFilters()
{
    q.text = q.category = q.tag = q.designer = {};
    search();
    if (focusSearch) focusSearch(); // the window empties its field
}

void PresetBrowser::fillFilters()
{
    const ScopedValueSetter<bool> busy (filling, true);
    const auto fill = [this] (ComboBox& c, const char* all, int what, const String& now)
    {
        c.clear (dontSendNotification);
        c.addItem (all, 1);
        int id = 2, on = 1;
        auto values = store.valuesOf (q, what);
        if (now.isNotEmpty()) values.addIfNotAlreadyThere (now, true);
        for (const auto& v : values) { if (v.equalsIgnoreCase (now)) on = id; c.addItem (v, id++); }
        c.setSelectedId (on, dontSendNotification);
    };
    fill (category, "All categories", 0, q.category);
    fill (tag, "All characteristics", 1, q.tag);
    fill (designer, "All designers", 2, q.designer);
}

void PresetBrowser::fillPlaces()
{
    const ScopedValueSetter<bool> busy (filling, true);
    auto& r = placesModel.rows;
    using R = Places::Row;
    r.clear();
    r.push_back ({ R::place, PresetStore::kEverything, "ALL PRESETS", int (store.all().size()) });
    for (int f = 0; f < PresetStore::kFolders; ++f)
    {
        r.push_back ({ R::place, f, PresetStore::folderName (f), store.count (f) });
        if (q.place == f) for (const auto& b : store.banks (f)) { PresetStore::Query one; one.place = f; one.bank = b; r.push_back ({ R::bank, f, b, int (store.search (one).size()) }); }
    }
    PresetStore::Query fav; fav.place = PresetStore::kFavorites;
    r.push_back ({ R::place, PresetStore::kFavorites, "FAVORITES", int (store.search (fav).size()) });
    r.push_back ({ R::heading, 0, "PLAYLISTS", 0 });
    for (size_t i = 0; i < store.playlists().size(); ++i) { PresetStore::Query one; one.place = PresetStore::kPlaylists + int (i); r.push_back ({ R::place, one.place, store.playlists()[i].name, int (store.search (one).size()) }); }
    places.updateContent();
    for (size_t i = 0; i < r.size(); ++i)
        if (r[i].kind != R::heading && r[i].where == q.place && (r[i].kind == R::bank ? r[i].label == q.bank : q.bank.isEmpty())) { places.selectRow (int (i)); break; }
    places.repaint();
}

void PresetBrowser::fillInfo()
{
    const auto which = selection();
    const auto* p = store.find (selected());
    const bool one = p != nullptr && which.size() == 1;
    bool own = ! which.empty(), fav = own;
    for (const int id : which) { own = own && store.isOwn (id); if (const auto* x = store.find (id)) fav = fav && store.isFavorite (x->uid); }
    load.setEnabled (one); favorite.setEnabled (! which.empty()); playlist.setEnabled (! which.empty());
    edit.setEnabled (one && (own || library::isSlot (p->id))); remove.setEnabled (own || (! which.empty() && q.place >= PresetStore::kPlaylists));
    remove.setButtonText (q.place >= PresetStore::kPlaylists ? "TAKE OUT" : "DELETE");
    favorite.setToggleState (fav, dontSendNotification);
    info.clear();
    const auto say = [this] (const String& s, float size, Colour c) { info.setFont (size > 20 ? Font (FontOptions (art.wide).withHeight (size)) : art.font (size)); info.setColour (TextEditor::textColourId, c); info.insertTextAtCaret (s); };
    if (which.size() > 1) { say (String (which.size()) + " presets selected", 22, text); return; }
    if (! one) { say (found.empty() ? "Nothing found" : "No preset selected", 22, dim); if (found.empty() && q.place >= PresetStore::arturia && q.place < PresetStore::kFolders) say ("\n\nIMPORT in the toolbar reads presets and banks, or drop files and folders on this window.", 17, text); return; }
    say (nameOf (p->id) + "\n", 24, Colours::white);
    say (String (p->folder >= 0 ? PresetStore::folderName (p->folder) : "") + (p->bank.isNotEmpty() ? " / " + p->bank : String()) + (p->id < PresetStore::kFirstId ? "   " + library::number (p->id) : String()) + "\n\n", 16, dim);
    const auto entry = [&] (const char* name, const String& v) { if (v.isNotEmpty()) { say (String (name) + "  ", 16, dim); say (v + "\n", 17, text); } };
    entry ("Category", p->category); entry ("Designer", p->designer);
    entry ("Characteristics", p->shownTags.joinIntoString (", "));
    if (p->comment.isNotEmpty()) say ("\n" + p->comment + "\n", 17, text);
    if (p->quality != Preset::native) say (p->quality == Preset::converted ? "\nCONVERTED from the same instrument\n" : "\nAPPROXIMATION of another instrument or mode\n", 17, p->quality == Preset::converted ? Colour (0xff8fd18a) : amber);
    entry ("From", p->source);
    if (! p->notes.isEmpty()) { say ("\nWhat changed or was left out\n", 16, dim); for (const auto& n : p->notes) say ("- " + n + "\n", 16, text); }
    if (library::isSlot (p->id))
    {
        const auto& f = library::kFactory[p->id];
        if (proc.slotChanged (p->id)) say ("\nThis slot holds your own program. Menu / Settings / Restore factory program brings " + String (f.name) + " back.\n", 16, amber);
        else
        {
            say ("\nName from the factory reference list. ", 16, dim);
            say (f.check == library::FactoryInfo::agrees ? String ("The program fits it: ") + f.why + ".\n" : f.check == library::FactoryInfo::differs ? String ("Differs from it: ") + f.why + ".\n" : String ("Nothing in the program proves or contradicts it.\n"), 16, f.check == library::FactoryInfo::differs ? amber : text);
            const auto r = pitch::find (Patch::from (proc.slotData (p->id)));
            if (r.shift != 0) say ("\nStored " + String (r.semitones) + " semitones from C. Corrected by " + String (r.shift) + (r.ambiguous ? ", going by the lower oscillator, as the two are " + String (std::abs (r.interval)) + " semitones apart" : String()) + ". Original Tuning plays it as stored.\n", 16, text);
            else if (r.why != pitch::Root::pitched) say (r.why == pitch::Root::sweeping ? "\nIts pitch sweeps: left as stored.\n" : "\nNo pitch of its own: left as stored.\n", 16, text);
        }
    }
    info.moveCaretToTop (false);
}

// -------------------------------------------------------------------------------- selecting, loading

int PresetBrowser::selected() const { const int r = table.getSelectedRow(); return isPositiveAndBelow (r, int (found.size())) ? found[size_t (r)] : -1; }
std::vector<int> PresetBrowser::selection() const
{
    std::vector<int> ids;
    const auto rows = table.getSelectedRows();
    for (int i = 0; i < rows.size(); ++i) if (isPositiveAndBelow (rows[i], int (found.size()))) ids.push_back (found[size_t (rows[i])]);
    return ids;
}
void PresetBrowser::select (int id)
{
    const auto i = std::find (found.begin(), found.end(), id);
    if (i != found.end()) table.selectRow (int (i - found.begin()));
}
void PresetBrowser::loadSelected() { if (const int id = selected(); id >= 0) proc.requestProgram (id); }
void PresetBrowser::step (int by)
{
    if (found.empty()) return;
    const int n = int (found.size()), now = proc.shownProgram();
    auto i = std::find (found.begin(), found.end(), now);
    if (i == found.end()) if (const int s = selected(); s >= 0) i = std::find (found.begin(), found.end(), s);
    const int at = i == found.end() ? (by > 0 ? 0 : n - 1) : (int (i - found.begin()) + by % n + n) % n;
    table.selectRow (at);
    loadSelected();
}

void PresetBrowser::refresh()
{
    uint64_t now = proc.running();
    for (int i = 0; i < library::kSlots; ++i) now = now * 2 + uint64_t (proc.slotChanged (i));
    const bool other = store.generation() != seen || now != changed;
    changed = now;
    if (other) { search(); fillPlaces(); }
    if (const int a = proc.shownProgram(); a != active) { active = a; if (! hasKeyboardFocus (true)) select (a); table.repaint(); }
}

bool PresetBrowser::keyPressed (const KeyPress& k, Component*)
{
    using K = KeyPress;
    if (k == K ('f', ModifierKeys::commandModifier, 0)) { if (focusSearch) focusSearch(); return true; }
    if (! isShowing()) return false;
    const bool typing = dynamic_cast<TextEditor*> (Component::getCurrentlyFocusedComponent()) != nullptr;
    if (k.isKeyCode (K::escapeKey)) { if (close) close(); return true; }
    if (k.getModifiers().isCommandDown() || k.getModifiers().isAltDown()) return false;
    if (k.isKeyCode (K::returnKey)) { loadSelected(); return true; }
    if (typing && (k.isKeyCode (K::homeKey) || k.isKeyCode (K::endKey))) return false;
    for (const int code : { K::upKey, K::downKey, K::pageUpKey, K::pageDownKey, K::homeKey, K::endKey }) if (k.isKeyCode (code)) return table.keyPressed (k);
    if (k.isKeyCode (K::deleteKey) && ! typing && remove.isEnabled() && removePresets) { removePresets (selection()); return true; }
    if (k.getTextCharacter() == '*' && ! typing) { toggleFavorite (selection()); return true; }
    return false;
}

// ------------------------------------------------------------------------------ favorites, playlists

void PresetBrowser::toggleFavorite (const std::vector<int>& ids)
{
    bool all = ! ids.empty();
    for (const int id : ids) if (const auto* p = store.find (id)) all = all && store.isFavorite (p->uid);
    String e;
    for (const int id : ids) if (const auto* p = store.find (id)) e = store.setFavorite (p->uid, ! all);
    if (e.isNotEmpty() && showError) showError (e);
    refresh();
}

PopupMenu PresetBrowser::playlistMenu()
{
    PopupMenu m;
    StringArray uids;
    for (const int id : selection()) if (const auto* p = store.find (id)) uids.add (p->uid);
    const auto add = [this, uids] (int list)
    {
        if (! isPositiveAndBelow (list, int (store.playlists().size()))) return;
        auto now = store.playlists()[size_t (list)].uids;
        for (const auto& u : uids) now.addIfNotAlreadyThere (u);
        if (const auto e = store.setPlaylist (list, now); e.isNotEmpty() && showError) showError (e);
        refresh();
    };
    for (size_t i = 0; i < store.playlists().size(); ++i) m.addItem (store.playlists()[i].name, [add, i] { add (int (i)); });
    m.addSeparator();
    m.addItem ("New playlist...", [this, add] { if (askName) askName ("New playlist", {}, [this, add] (String n) { store.newPlaylist (n); add (int (store.playlists().size()) - 1); }); });
    m.setLookAndFeel (&getLookAndFeel());
    return m;
}

void PresetBrowser::rowMenu()
{
    PopupMenu m;
    m.addItem ("Load", load.isEnabled(), false, [this] { loadSelected(); });
    m.addItem ("Favorite", favorite.isEnabled(), favorite.getToggleState(), [this] { toggleFavorite (selection()); });
    m.addSubMenu ("Add to playlist", playlistMenu(), playlist.isEnabled());
    m.addItem ("Edit info...", edit.isEnabled(), false, [this] { edit.triggerClick(); });
    m.addItem (q.place >= PresetStore::kPlaylists ? "Take out of this playlist" : "Delete...", remove.isEnabled(), false, [this] { if (removePresets) removePresets (selection()); });
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (PopupMenu::Options().withMousePosition());
}

// ------------------------------------------------------------------------------------ the left column

void PresetBrowser::Places::paintListBoxItem (int i, Graphics& g, int w, int h, bool on)
{
    if (! isPositiveAndBelow (i, int (rows.size()))) return;
    const auto& r = rows[size_t (i)];
    auto a = Rectangle<int> (w, h).reduced (2, 1);
    if (on && r.kind != Row::heading) { g.setColour (Colour (0xff33373e)); g.fillRoundedRectangle (a.toFloat(), 3); g.setColour (amber); g.fillRect (a.withWidth (3)); }
    a.removeFromLeft (r.kind == Row::bank ? 26 : 12);
    g.setFont (br.art.font (r.kind == Row::bank ? 16.5f : 17.5f));
    if (r.kind == Row::heading)
    {
        g.setColour (dim); g.drawText (r.label, a, Justification::centredLeft, false);
        g.setColour (amber); g.drawText ("+ NEW", a.withTrimmedRight (8), Justification::centredRight, false);
        return;
    }
    const auto n = a.removeFromRight (48).withTrimmedRight (8);
    g.setColour (on ? Colours::white : r.kind == Row::bank ? dim.brighter (0.15f) : text); g.drawText (r.label, a, Justification::centredLeft, true);
    g.setColour (dim); g.setFont (br.art.font (15.5f)); g.drawText (String (r.count), n, Justification::centredRight, false);
}
void PresetBrowser::Places::selectedRowsChanged (int i)
{
    if (br.filling || ! isPositiveAndBelow (i, int (rows.size()))) return;
    const auto r = rows[size_t (i)];
    if (r.kind != Row::heading) br.open (r.where, r.kind == Row::bank ? r.label : String());
}
void PresetBrowser::Places::listBoxItemClicked (int i, const MouseEvent& e)
{
    if (! isPositiveAndBelow (i, int (rows.size()))) return;
    const auto r = rows[size_t (i)];
    if (r.kind == Row::heading) { if (br.askName) br.askName ("New playlist", {}, [&b = br] (String n) { b.store.newPlaylist (n); b.open (PresetStore::kPlaylists + int (b.store.playlists().size()) - 1); }); return; }
    if (! e.mods.isPopupMenu() || r.where < PresetStore::kPlaylists) return;
    const int list = r.where - PresetStore::kPlaylists;
    PopupMenu m;
    m.addItem ("Rename...", [&b = br, list, name = r.label] { if (b.askName) b.askName ("Rename playlist", name, [&b, list] (String n) { b.store.renamePlaylist (list, n); b.refresh(); }); });
    m.addItem ("Delete playlist (its presets stay)", [&b = br, list] { b.store.deletePlaylist (list); b.open (PresetStore::kEverything); });
    m.setLookAndFeel (&br.getLookAndFeel());
    m.showMenuAsync (PopupMenu::Options().withMousePosition());
}

// ------------------------------------------------------------------------------------------ the list

void PresetBrowser::paintRowBackground (Graphics& g, int row, int w, int h, bool on)
{
    if (! isPositiveAndBelow (row, int (found.size()))) return;
    g.fillAll (on ? Colour (0xff3a3324) : row % 2 ? Colour (0xff1e2125) : box);
    if (found[size_t (row)] == active) { g.setColour (red); g.fillRect (0, 0, 3, h); }
    if (on) { g.setColour (amber.withAlpha (0.7f)); g.drawRect (0, 0, w, h, 1); }
}
void PresetBrowser::paintCell (Graphics& g, int row, int col, int w, int h, bool)
{
    if (! isPositiveAndBelow (row, int (found.size()))) return;
    const auto* p = store.find (found[size_t (row)]);
    if (p == nullptr) return;
    if (col == colStar) { star (g, Rectangle<float> (float (w), float (h)), store.isFavorite (p->uid)); return; }
    const bool playing = p->id == active;
    String s;
    switch (col)
    {
        case colNumber:   s = p->id < PresetStore::kFirstId ? library::number (p->id) : String (row + 1); break;
        case colName:     s = nameOf (p->id); break;
        case colCategory: s = p->category; break;
        case colBank:     s = p->bank; break;
        case colDesigner: s = p->designer; break;
        case colTags:     s = p->shownTags.joinIntoString (", "); break;
        default: break;
    }
    g.setColour (playing && col <= colName ? red.brighter (0.25f) : col == colName ? Colours::white : col == colNumber ? dim : text.withAlpha (0.86f));
    g.setFont (art.font (col == colName ? 18.5f : 16.5f));
    auto r = Rectangle<int> (w, h).withTrimmedLeft (6).withTrimmedRight (4);
    if (col == colName && p->quality == Preset::approximation) { g.saveState(); g.setColour (amber); g.setFont (art.font (14)); g.drawText ("APPROX.", r.removeFromRight (54), Justification::centredRight, false); g.restoreState(); }
    g.drawText (s, r, Justification::centredLeft, true);
}
String PresetBrowser::getCellTooltip (int row, int col)
{
    const auto* p = isPositiveAndBelow (row, int (found.size())) ? store.find (found[size_t (row)]) : nullptr;
    return p == nullptr ? String() : col == colTags ? p->shownTags.joinIntoString (", ") : col == colStar ? String ("Favorite") : String();
}
void PresetBrowser::cellClicked (int row, int col, const MouseEvent& e)
{
    if (! isPositiveAndBelow (row, int (found.size()))) return;
    if (e.mods.isPopupMenu()) rowMenu();
    else if (col == colStar) toggleFavorite ({ found[size_t (row)] });
}
void PresetBrowser::sortOrderChanged (int col, bool forwards)
{
    q.sort = col == colStar ? PresetStore::byFavorite : col == colName ? PresetStore::byName : col == colCategory ? PresetStore::byCategory : col == colBank ? PresetStore::byBank : col == colDesigner ? PresetStore::byDesigner : PresetStore::byNumber;
    q.descending = ! forwards;
    search();
}

// ------------------------------------------------------------------------------------------- layout

void PresetBrowser::paint (Graphics& g)
{
    g.fillAll (back);
    g.setColour (line); g.drawRect (getLocalBounds(), 1);
    g.setFont (Font (FontOptions (art.wide).withHeight (22))); g.setColour (text);
    g.drawText (placeName().toUpperCase(), kPad + 2, 0, kSide + 40, kTop, Justification::centredLeft, true);
    g.setFont (art.font (17)); g.setColour (dim);
    g.drawText (String (found.size()) + (found.size() == 1 ? " preset" : " presets"), table.getX() + 672, 0, 120, kTop, Justification::centredLeft, false);
}
void PresetBrowser::resized()
{
    const int w = getWidth(), h = getHeight(), y = kTop, left = kPad + kSide + kPad;
    places.setBounds (kPad, y, kSide, h - y - kPad);
    const int infoX = w - kPad - kInfo;
    table.setBounds (left, y, infoX - kPad - left, h - y - kPad);
    int x = left;
    for (auto* c : { &category, &tag, &designer }) { c->setBounds (x, 7, 190, 28); x += 196; }
    clear.setBounds (x, 7, 70, 28);
    closing.setBounds (w - kPad - 80, 7, 80, 28);
    const int b = 30, gap = 6, cw = (kInfo - 2 * gap) / 3, by = h - kPad - 2 * b - gap;
    info.setBounds (infoX, y, kInfo, by - y - gap);
    load.setBounds (infoX, by, cw, b); favorite.setBounds (infoX + cw + gap, by, cw, b); playlist.setBounds (infoX + 2 * (cw + gap), by, cw, b);
    audition.setBounds (infoX, by + b + gap, cw, b); edit.setBounds (infoX + cw + gap, by + b + gap, cw, b); remove.setBounds (infoX + 2 * (cw + gap), by + b + gap, cw, b);
    fillPlaces();
}
