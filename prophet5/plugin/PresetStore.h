// The preset library: the instrument's 40 programs, the built-in collection, and everything imported or
// saved by the user, with favorites and playlists. One store serves all instances in a process; it is
// used on the message thread only.
//
// On disk (RomLibrary::userFolder()/Presets): one JSON file per bank, <folder>/<bank>.p5bank, and
// Library.json for favorites, playlists and notes on the 40 slots. Another process may write them too, so
// a file is read again before it is changed.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Library.h"
#include "Patch.h"
#include <juce_events/juce_events.h>
#include <map>
#include <vector>

struct Preset
{
    int id = -1, folder = -1;                   // id: library:: item, or a number of its own from kFirstId on
    juce::String uid, name, bank, category, designer, comment, source;
    juce::StringArray tags, notes;              // characteristics; what an import could not carry over
    double filterCv = 0;                        // volts at FILTER CV IN, where a saved sound needs more than the CUTOFF knob's range
    int transpose = 0;                          // semitones to concert pitch, added when it is recalled (Tuning.h)
    double transposeCents = 0;                  // and what whole semitones leave over (Tuning.h)
    double tuneCents = 0;                       // the tuning offset a saved sound was heard with
    juce::int64 date = 0;
    p5::Board::Program data {};

    juce::StringArray allTags() const;          // with those that follow from the sound itself
    juce::String key;                           // what Search looks through
    juce::StringArray shownTags;                // allTags(), kept
};

class PresetStore
{
public:
    enum Folder : int { factory, vintage, sheets, user, kFolders }; // on disk only user has files, under its name
    static constexpr int kFirstId = 1000;
    static const char* folderName (int);
    static const juce::StringArray& categories();

    PresetStore();

    const std::vector<Preset>& all() const { return presets; }
    const Preset* find (int id) const;
    const Preset* findUid (const juce::String&) const;
    int  generation() const { return changes; } // goes up with every change
    juce::StringArray banks (int folder) const;
    int  count (int folder) const;
    bool isOwn (int id) const { const auto* p = find (id); return p != nullptr && p->folder >= user; }

    // All return an error message, empty when it worked.
    juce::String add (std::vector<Preset>&, int* added = nullptr, int* known = nullptr); // sets ids and uids
    juce::String update (const Preset&);         // one of isOwn(), or the texts of a slot
    juce::String remove (const std::vector<int>& ids);

    bool isFavorite (const juce::String& uid) const { return favorites.contains (uid); }
    juce::String setFavorite (const juce::String& uid, bool);
    struct Playlist { juce::String name; juce::StringArray uids; };
    const std::vector<Playlist>& playlists() const { return lists; }
    juce::String newPlaylist (const juce::String& name);
    juce::String renamePlaylist (int, const juce::String&);
    juce::String deletePlaylist (int);
    juce::String setPlaylist (int, const juce::StringArray& uids);

    enum Column : int { byNumber, byName, byCategory, byBank, byDesigner, byFavorite };
    static constexpr int kEverything = -1, kFavorites = 100, kPlaylists = 200; // besides the folders
    struct Query
    {
        int place = kEverything;
        juce::String bank, text, category, tag, designer;
        int sort = byNumber; bool descending = false;
        bool operator== (const Query&) const = default;
    };
    std::vector<int> search (const Query&) const;
    juce::StringArray valuesOf (const Query&, int what) const;  // 0 categories, 1 characteristics, 2 designers found with the rest of the query

    // Native files: .p5preset and .p5bank are the same JSON.
    static juce::String toJson (const juce::String& bank, const std::vector<const Preset*>&);
    static bool fromJson (const juce::String&, juce::String& bank, std::vector<Preset>&);
    static juce::File root();
    void reload();

    static bool writeWhole (const juce::File&, const void* data, size_t size); // atomically
    static bool readWhole (const juce::File&, juce::MemoryBlock&); // false if it can't be read, which doesn't mean that it is empty
    static void clearUnfinished();

private:
    struct BankFile { int folder; juce::String bank; juce::File file; juce::int64 read = 0; }; // read: a hash of what the file held when it was last read or written
    void finish (Preset&);
    void index();
    void addBuiltIn();
    void readBank (BankFile&);
    BankFile& bankFile (int folder, const juce::String& bank);
    bool refresh (BankFile&);                   // when another process has written it
    juce::String write (BankFile&);
    bool readLibrary();
    juce::String writeLibrary();

    std::vector<Preset> presets;
    std::map<int, size_t> byId;
    std::map<juce::String, size_t> byUid;
    std::map<juce::String, int> ids;            // stay the same while the process lives
    std::vector<BankFile> files;
    juce::StringArray favorites;
    std::vector<Playlist> lists;
    std::map<juce::String, Preset> slotTexts;
    int nextId = kFirstId, changes = 0;
};
