#pragma once
// What the browser and the editors work on: the programs and effects in the K2000's own memory, read and written over its SysEx while
// it plays (src/app/object_link.h). The original OS checks and keeps every change; it is heard from the next note on.
// The message thread only.
#include <juce_core/juce_core.h>

#include <deque>
#include <functional>
#include <map>
#include <optional>

#include "app/engine.h"
#include "objects/effect_edit.h"
#include "objects/program.h"
#include "objects/sysex.h"

class K2Processor;

class Librarian {
public:
    using Bytes = std::vector<uint8_t>;
    using Program = kv::prog::Ptr;
    using Effect = kv::effect::Ptr;
    struct Entry {
        juce::String name;
        bool ram = false;  // in the user's memory: made or changed there
    };
    explicit Librarian(K2Processor& p) : processor_(p) {}

    void tick();                                // about 30 times a second
    void screen(const k2::app::Picture& p);     // what the display says: which program is selected
    int changes() const { return changes_; }    // counts up when anything below is new

    const std::map<int, Entry>& programs() const { return programs_; }
    int selected() const { return selected_; }  // the number of the program on the program page; 0: not known yet
    juce::String nameOf(int id) const;
    void select(int id);
    void step(int by);                          // to the next program that there is
    void refresh();                             // asks for the user's memory again

    Program program() const { return program_; }  // the selected one; null: being read, or it can't be edited
    juce::String trouble() const { return trouble_; }
    void edit(const Program& next, const juce::String& what = {});  // what: moves of the same control are one step of undo
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    void undo() { swap(undo_, redo_); }
    void redo() { swap(redo_, undo_); }

    // The effect of the selected program. ROM effects are copied into the user's memory at the first change.
    Effect effect() const { return effect_; }
    int effectStored() const;  // the byte in the program
    void useEffect(int stored);
    void editEffect(const Effect& next);
    void createEffect();                        // a copy of it, or a new one, as an effect of the user's that this program uses

    int freeId() const;                         // from 200 on
    void saveAs(int id, const juce::String& name);
    void rename(const juce::String& name);
    void remove(int id);                        // from the user's memory. A ROM program with this number is then back
    void create();                              // a new program at freeId()
    juce::String exportProgram(const juce::File&);
    juce::String importFile(const juce::File&);  // programs, keymaps and effects of a .krz file without samples

    void reset();                               // another machine runs now
    bool idle() const { return queue_.empty() && !waiting_ && !dirty_ && !dirtyEffect_; }

private:
    struct Job {
        Bytes question;
        std::vector<int> last;
        std::function<void(const std::vector<kv::sysex::Answer>&)> done;
    };
    void ask(Bytes question, std::initializer_list<int> last, std::function<void(const std::vector<kv::sysex::Answer>&)> done = {});
    void write(const kv::Object&, std::function<void(bool)> done = {});
    void readProgram();
    void readEffect();
    void swap(std::vector<Program>& from, std::vector<Program>& to);

    K2Processor& processor_;
    std::deque<Job> queue_;
    std::optional<Job> waiting_;
    juce::uint32 since_ = 0;
    std::map<int, Entry> programs_;
    int selected_ = 0, wanted_ = 0, loaded_ = 0, changes_ = 1;
    Program program_;
    Effect effect_;
    int effectLoaded_ = -1;
    bool dirty_ = false, dirtyEffect_ = false, listed_ = false;
    juce::String trouble_, last_;
    juce::uint32 lastEdit_ = 0;
    std::vector<Program> undo_, redo_;
};
