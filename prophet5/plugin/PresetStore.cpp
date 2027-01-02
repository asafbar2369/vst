// SPDX-License-Identifier: AGPL-3.0-only
#include "PresetStore.h"
#include "RomLibrary.h"

using juce::String;
using juce::StringArray;
using juce::var;

namespace {
const char* const kFormat = "Prophet-5 Rev 3.0 presets";

StringArray strings (const var& v) { StringArray s; if (const auto* a = v.getArray()) for (const auto& x : *a) s.add (x.toString()); return s; }
var array (const StringArray& s) { juce::Array<var> a; for (const auto& x : s) a.add (x); return a; }
String hex (const p5::Board::Program& p) { return String::toHexString (p.data(), int (p.size()), 0); }

var toVar (const Preset& p)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", p.name);
    o->setProperty ("program", hex (p.data));
    o->setProperty ("uid", p.uid);
    const auto text = [o] (const char* id, const String& s) { if (s.isNotEmpty()) o->setProperty (id, s); };
    text ("category", p.category); text ("designer", p.designer); text ("comment", p.comment); text ("source", p.source);
    if (! p.tags.isEmpty())  o->setProperty ("characteristics", array (p.tags));
    if (! p.notes.isEmpty()) o->setProperty ("notes", array (p.notes));
    if (p.filterCv != 0) o->setProperty ("filterCv", p.filterCv);
    if (p.transpose != 0) o->setProperty ("transpose", p.transpose);
    if (p.transposeCents != 0) o->setProperty ("transposeCents", p.transposeCents);
    if (p.tuneCents != 0) o->setProperty ("tuneCents", p.tuneCents);
    o->setProperty ("date", juce::Time (p.date).toISO8601 (true));
    return var (o);
}
bool fromVar (const var& v, Preset& p)
{
    juce::MemoryBlock m;
    m.loadFromHexString (v["program"].toString());
    if (m.getSize() != p.data.size()) return false;
    std::copy_n (static_cast<const uint8_t*> (m.getData()), p.data.size(), p.data.begin());
    p.name = v["name"].toString().substring (0, 200); p.uid = v["uid"].toString();
    p.category = v["category"].toString(); p.designer = v["designer"].toString(); p.comment = v["comment"].toString(); p.source = v["source"].toString();
    p.tags = strings (v["characteristics"]); p.notes = strings (v["notes"]);
    p.filterCv = juce::jlimit (-2.0, 2.0, double (v["filterCv"]));
    p.transpose = juce::jlimit (-24, 24, int (v["transpose"]));
    p.transposeCents = juce::jlimit (-100.0, 100.0, double (v["transposeCents"]));
    p.tuneCents = juce::jlimit (-100.0, 100.0, double (v["tuneCents"]));
    p.date = juce::Time::fromISO8601 (v["date"].toString()).toMilliseconds();
    return true;
}
}

StringArray Preset::allTags() const
{
    StringArray t (tags);
    const auto p = Patch::from (data);
    const auto add = [&t] (bool yes, const char* s) { if (yes) t.addIfNotAlreadyThere (s, true); };
    add ((p.step[Patch::pmodB] > 0 || p.step[Patch::pmodEnv] > 0) && (p.on[Patch::pmodFreqA] || p.on[Patch::pmodPwA] || p.on[Patch::pmodFilt]), "Poly-Mod");
    add (p.on[Patch::aSync], "Sync");
    add (p.on[Patch::unison], "Unison");
    add (p.step[Patch::noise] > 0, "Noise");
    add (p.step[Patch::resonance] >= 84, "Resonant");
    add (p.step[Patch::ampA] >= 72, "Slow attack");
    add (p.on[Patch::bLow], "Low Osc B");
    return t;
}

const char* PresetStore::folderName (int f)
{
    static const char* const n[] = { "FACTORY", "VINTAGE 70s-80s", "PATCH SHEETS", "USER" };
    return f >= 0 && f < kFolders ? n[f] : "";
}
const StringArray& PresetStore::categories()
{
    static const StringArray c { "Bass", "Brass", "Effects and Atmospheres", "Keys", "Leads", "Organs", "Pads", "Percussion", "Plucks and Sequences", "Poly Synths", "Strings", "Voices", "Template" };
    return c;
}
juce::File PresetStore::root() { return RomLibrary::userFolder().getChildFile ("Presets"); }

PresetStore::PresetStore() { reload(); }

void PresetStore::finish (Preset& p)
{
    if (p.id < 0)
    {
        if (p.uid.isEmpty()) p.uid = juce::Uuid().toString();
        auto& known = ids[p.uid];
        if (known == 0) known = nextId++;
        p.id = known;
    }
    p.shownTags = p.allTags();
    p.key = (p.name + "\n" + p.bank + "\n" + p.category + "\n" + p.designer + "\n" + p.shownTags.joinIntoString ("\n") + "\n" + folderName (p.folder)).toLowerCase();
    if (library::isSlot (p.id)) p.key = library::number (p.id) + "\n" + p.key;
}

void PresetStore::index()
{
    byId.clear(); byUid.clear();
    for (size_t i = 0; i < presets.size(); ++i) { byId[presets[i].id] = i; byUid[presets[i].uid] = i; }
    ++changes;
}

void PresetStore::addBuiltIn()
{
    for (int i = 0; i < library::kItems; ++i)
    {
        Preset p;
        p.id = i;
        if (library::isSlot (i))
        {
            p.folder = factory; p.uid = "slot " + library::number (i); p.bank = "Bank " + String (i / 8 + 1); p.name = library::kFactory[i].name; p.category = library::kFactory[i].category;
            p.designer = "Sequential Circuits";
            if (const auto s = slotTexts.find (p.uid); s != slotTexts.end()) { p.name = s->second.name; p.category = s->second.category; p.designer = s->second.designer; p.comment = s->second.comment; p.tags = s->second.tags; }
        }
        else if (library::isVintage (i))
        {
            const auto& v = kVintagePresets[i - library::kSlots];
            p.folder = vintage; p.uid = "vintage " + library::number (i); p.name = v.name; p.bank = v.group; p.category = v.category; p.comment = v.comment; p.designer = v.designer;
            p.data = library::program (i);
        }
        else if (library::isSheet (i))
        {
            const auto& s = library::kSheetPrograms[i - library::kFirstSheet]; const auto& f = library::kFactory[s.slot];
            p.folder = sheets; p.uid = "sheet " + library::number (s.slot); p.bank = "Owner's Manual"; p.name = f.name; p.category = f.category; p.designer = "Sequential Circuits";
            p.comment = "Program " + library::number (s.slot) + " with the oscillator pitches of its patch sheet in the Owner's Manual. In FACTORY it is as the program memory has it: " + f.why + ".";
        }
        else { p.folder = -1; p.uid = "INIT"; p.name = "INIT"; p.category = "Template"; p.comment = "A plain sawtooth voice to start from."; p.data = library::program (i); }
        finish (p);
        presets.push_back (std::move (p));
    }
}

// Two instances, perhaps in two programs, must not write over each other between reading and writing.
static const char* const kBusy = "Another instance is saving presets at the moment. Nothing was changed; please try again.";
namespace { struct Alone { juce::InterProcessLock lock { "Prophet-5 presets " + String::toHexString (PresetStore::root().getFullPathName().hashCode64()) }; const bool held = lock.enter (5000); }; }

bool PresetStore::readWhole (const juce::File& f, juce::MemoryBlock& out)
{
    // Windows may refuse to open a file for a moment: while it is being replaced, or while a virus scanner
    // has it. That is not the same as an empty file, and whoever asks must be told.
    for (int i = 0; i < 40; ++i)
    {
        {
            // Up to the end of what was opened. getTotalLength(), and JUCE's functions that read everything, ask for
            // the length by the file's name: if it has just been replaced, that is the length of another file.
            juce::FileInputStream in (f);
            if (in.openedOk())
            {
                out.reset();
                std::array<char, 16384> part;
                for (int n; (n = in.read (part.data(), int (part.size()))) > 0; ) out.append (part.data(), size_t (n));
                if (in.getStatus().wasOk() && (out.getSize() > 0 || i > 3)) return true;
            }
        }
        if (i > 3 && ! f.exists()) return false;
        juce::Thread::sleep (25);
    }
    return false;
}
static bool readText (const juce::File& f, String& text) { juce::MemoryBlock m; if (! PresetStore::readWhole (f, m)) return false; text = m.toString(); return true; }
static String unreadable (const juce::File& f) { return f.getFullPathName() + " can't be read at the moment, or is damaged. It was left as it is, and nothing was saved. Try again, or choose another bank."; }

void PresetStore::reload()
{
    const Alone alone; // nobody replaces a file while this reads
    presets.clear(); files.clear();
    clearUnfinished();
    readLibrary();
    addBuiltIn();
    for (int f = user; f < kFolders; ++f)
    {
        auto found = root().getChildFile (folderName (f)).findChildFiles (juce::File::findFiles, false, "*.p5bank");
        found.sort();
        for (const auto& x : found) { files.push_back ({ f, {}, x, {} }); readBank (files.back()); }
    }
    index();
}

void PresetStore::readBank (BankFile& b)
{
    std::vector<Preset> in;
    String bank;
    String text;
    readText (b.file, text);
    b.read = text.hashCode64();
    if (! fromJson (text, bank, in)) { if (b.bank.isEmpty()) b.bank = b.file.getFileNameWithoutExtension(); return; }
    b.bank = bank.isNotEmpty() ? bank : b.file.getFileNameWithoutExtension();
    for (auto& p : in) { p.folder = b.folder; p.bank = b.bank; finish (p); presets.push_back (std::move (p)); }
}

PresetStore::BankFile& PresetStore::bankFile (int folder, const String& bank)
{
    for (auto& b : files) if (b.folder == folder && b.bank.equalsIgnoreCase (bank)) return b;
    auto name = juce::File::createLegalFileName (bank).trim().trimCharactersAtEnd (".").substring (0, 80);
    if (name.isEmpty()) name = "Bank";
    const auto dir = root().getChildFile (folderName (folder));
    auto f = dir.getChildFile (name + ".p5bank");
    if (f.existsAsFile())
    {
        // Another process may have made it since; take it if it is this bank.
        BankFile other { folder, {}, f, {} };
        String there; std::vector<Preset> in;
        String text;
        if (readText (f, text) && fromJson (text, there, in) && there.equalsIgnoreCase (bank)) { files.push_back (other); readBank (files.back()); index(); return files.back(); }
        f = f.getNonexistentSibling();
    }
    files.push_back ({ folder, bank, f, {} });
    return files.back();
}

bool PresetStore::refresh (BankFile& b)
{
    // Another instance may have written the file a moment ago: its time stamp is too coarse to tell.
    // False: there is a file, but what it holds is not known. Then it must not be written either.
    if (! b.file.existsAsFile()) return true;
    String text, bank; std::vector<Preset> in;
    if (! readText (b.file, text) || ! fromJson (text, bank, in)) return false;
    if (text.hashCode64() == b.read) return true;
    presets.erase (std::remove_if (presets.begin(), presets.end(), [&] (const Preset& p) { return p.folder == b.folder && p.bank == b.bank; }), presets.end());
    readBank (b);
    index();
    return true;
}

#if JUCE_WINDOWS
extern "C" __declspec (dllimport) int __stdcall MoveFileExW (const wchar_t*, const wchar_t*, unsigned long);
#endif
static bool moveOver (const juce::File& from, const juce::File& to)
{
   #if JUCE_WINDOWS
    // Not ReplaceFile, which JUCE's replaceFileIn calls: that works in several steps, and a reader can come in between.
    return MoveFileExW (from.getFullPathName().toWideCharPointer(), to.getFullPathName().toWideCharPointer(), 1 | 8) != 0; // replace existing, write through
   #else
    return from.replaceFileIn (to);
   #endif
}

bool PresetStore::writeWhole (const juce::File& f, const void* data, size_t size)
{
    // A file beside it, under a name that nobody looks for, takes its place in one step: whoever reads
    // finds the old contents or the new ones, also after a crash or a power cut in between.
    const auto part = f.getSiblingFile (f.getFileName() + "." + juce::Uuid().toString() + ".part");
    {
        juce::FileOutputStream out (part);
        if (! out.openedOk() || ! out.write (data, size)) { part.deleteFile(); return false; }
        out.flush();
        if (out.getStatus().failed()) { part.deleteFile(); return false; }
    }
    for (int i = 0; i < 40; ++i) // Windows refuses while another program has the file open, a virus scanner for one
    {
        if (moveOver (part, f)) return true;
        juce::Thread::sleep (25);
    }
    if (f.exists()) part.deleteFile(); // else Windows gave up half way and this is the only copy: clearUnfinished brings it back
    return false;
}

// What a program left behind that was ended while it saved. Nobody works on a file that is ten minutes old.
void PresetStore::clearUnfinished()
{
    for (const auto& x : root().findChildFiles (juce::File::findFiles, true, "*.part"))
    {
        if (juce::Time::getCurrentTime() - x.getLastModificationTime() < juce::RelativeTime::minutes (10)) continue;
        const auto whole = x.getSiblingFile (x.getFileNameWithoutExtension().upToLastOccurrenceOf (".", false, false));
        if (! whole.exists() && juce::JSON::parse (x).isObject() && x.moveFileTo (whole)) continue;
        x.deleteFile();
    }
}

String PresetStore::write (BankFile& b)
{
    std::vector<const Preset*> out;
    for (const auto& p : presets) if (p.folder == b.folder && p.bank == b.bank) out.push_back (&p);
    if (out.empty()) return ! b.file.existsAsFile() || b.file.deleteFile() ? String() : "Could not delete " + b.file.getFullPathName();
    b.file.getParentDirectory().createDirectory();
    const auto text = toJson (b.bank, out);
    if (! writeWhole (b.file, text.toRawUTF8(), text.getNumBytesAsUTF8())) return "Could not write " + b.file.getFullPathName();
    b.read = text.hashCode64();
    return {};
}

String PresetStore::add (std::vector<Preset>& in, int* added, int* known)
{
    const Alone alone;
    if (! alone.held) return kBusy;
    String error;
    std::map<std::pair<int, String>, std::vector<Preset*>> groups;
    for (auto& p : in) { if (p.bank.trim().isEmpty()) p.bank = "Imported"; p.bank = p.bank.trim(); groups[{ p.folder, p.bank.toLowerCase() }].push_back (&p); }
    for (auto& [where, list] : groups)
    {
        // By index: bankFile() and refresh() may move the vector's contents.
        auto& b = bankFile (where.first, list.front()->bank);
        if (! refresh (b)) { error = unreadable (b.file); continue; }
        std::map<String, int> names; // lower case -> index in presets
        for (size_t i = 0; i < presets.size(); ++i) if (presets[i].folder == b.folder && presets[i].bank == b.bank) names[presets[i].name.toLowerCase()] = int (i);
        for (auto* p : list)
        {
            p->bank = b.bank;
            const auto wanted = p->name.trim().isEmpty() ? String ("Untitled") : p->name.trim();
            p->name = wanted;
            bool same = false;
            for (int n = 2; ; ++n)
            {
                const auto at = names.find (p->name.toLowerCase());
                if (at == names.end()) break;
                if (presets[size_t (at->second)].data == p->data) { p->id = presets[size_t (at->second)].id; p->uid = presets[size_t (at->second)].uid; same = true; break; }
                p->name = wanted + " (" + String (n) + ")";
            }
            if (same) { if (known != nullptr) ++*known; continue; }
            if (p->uid.isEmpty() || byUid.count (p->uid) > 0) p->uid = juce::Uuid().toString();
            p->id = -1;
            if (p->date == 0) p->date = juce::Time::currentTimeMillis();
            finish (*p);
            names[p->name.toLowerCase()] = int (presets.size());
            byUid[p->uid] = presets.size();
            presets.push_back (*p);
            if (added != nullptr) ++*added;
        }
        if (const auto e = write (b); e.isNotEmpty()) error = e;
    }
    index();
    return error;
}

String PresetStore::update (const Preset& changed)
{
    const Alone alone;
    if (! alone.held) return kBusy;
    if (library::isSlot (changed.id))
    {
        if (! readLibrary()) return kBusy;
        slotTexts[changed.uid] = changed;
        for (auto& p : presets) if (p.id == changed.id) { p.name = changed.name; p.category = changed.category; p.designer = changed.designer; p.comment = changed.comment; p.tags = changed.tags; finish (p); }
        ++changes;
        return writeLibrary();
    }
    const auto at = byId.find (changed.id);
    if (at == byId.end() || ! isOwn (changed.id)) return "This preset is part of the instrument and can't be changed.";
    const int folder = presets[at->second].folder;
    const auto from = presets[at->second].bank;
    auto next = changed;
    next.folder = folder;
    next.bank = next.bank.trim().isEmpty() ? from : next.bank.trim();
    next.name = next.name.trim().isEmpty() ? String ("Untitled") : next.name.trim();
    if (auto& b = bankFile (folder, from); ! refresh (b)) return unreadable (b.file);
    if (! next.bank.equalsIgnoreCase (from)) { auto& to = bankFile (folder, next.bank); if (! refresh (to)) return unreadable (to.file); next.bank = to.bank; }
    finish (next);
    const auto now = byId.find (changed.id);
    if (now == byId.end()) return "The preset has been deleted elsewhere.";
    presets[now->second] = next;
    index();
    String error = write (bankFile (folder, next.bank));
    if (next.bank != from) if (const auto e = write (bankFile (folder, from)); e.isNotEmpty()) error = e;
    return error;
}

String PresetStore::remove (const std::vector<int>& which)
{
    const Alone alone;
    if (! alone.held) return kBusy;
    std::map<std::pair<int, String>, StringArray> banksOf;
    for (const int id : which) if (const auto* p = find (id); p != nullptr && isOwn (id)) banksOf[{ p->folder, p->bank }].add (p->uid);
    String error;
    for (const auto& [where, uids] : banksOf)
    {
        if (auto& there = bankFile (where.first, where.second); ! refresh (there)) { error = unreadable (there.file); continue; }
        presets.erase (std::remove_if (presets.begin(), presets.end(), [&uids = uids] (const Preset& p) { return uids.contains (p.uid); }), presets.end());
        index();
        auto& b = bankFile (where.first, where.second);
        if (const auto e = write (b); e.isNotEmpty()) error = e;
        if (! b.file.existsAsFile()) files.erase (files.begin() + (&b - files.data()));
    }
    return error;
}

const Preset* PresetStore::find (int id) const { const auto i = byId.find (id); return i == byId.end() ? nullptr : &presets[i->second]; }
const Preset* PresetStore::findUid (const String& u) const { const auto i = byUid.find (u); return i == byUid.end() ? nullptr : &presets[i->second]; }

StringArray PresetStore::banks (int folder) const
{
    StringArray b;
    for (const auto& p : presets) if (p.folder == folder && (b.isEmpty() || b[b.size() - 1] != p.bank)) b.addIfNotAlreadyThere (p.bank);
    if (folder >= user) b.sortNatural();
    return b;
}
int PresetStore::count (int folder) const { int n = 0; for (const auto& p : presets) n += folder == kEverything || p.folder == folder; return n; }

// ------------------------------------------------------------------------ favorites and playlists

bool PresetStore::readLibrary()
{
    const auto f = root().getChildFile ("Library.json");
    if (! f.existsAsFile()) return true;
    String text;
    if (! readText (f, text)) return false;
    const auto v = juce::JSON::parse (text);
    if (! v.isObject()) return f.moveFileTo (f.getNonexistentSibling().withFileExtension ("damaged")); // kept aside; what is in memory is written anew
    favorites = strings (v["favorites"]);
    lists.clear();
    if (const auto* a = v["playlists"].getArray()) for (const auto& x : *a) lists.push_back ({ x["name"].toString(), strings (x["presets"]) });
    slotTexts.clear();
    if (const auto* a = v["slots"].getArray())
        for (const auto& x : *a)
        {
            Preset p; p.uid = x["uid"].toString(); p.name = x["name"].toString(); p.category = x["category"].toString(); p.designer = x["designer"].toString(); p.comment = x["comment"].toString(); p.tags = strings (x["characteristics"]);
            slotTexts[p.uid] = p;
        }
    return true;
}

String PresetStore::writeLibrary()
{
    auto* o = new juce::DynamicObject();
    const var all (o);
    o->setProperty ("format", "Prophet-5 Rev 3.0 library");
    o->setProperty ("version", 1);
    o->setProperty ("favorites", array (favorites));
    juce::Array<var> l, s;
    for (const auto& x : lists) { auto* e = new juce::DynamicObject(); e->setProperty ("name", x.name); e->setProperty ("presets", array (x.uids)); l.add (var (e)); }
    for (const auto& [uid, p] : slotTexts)
    {
        auto* e = new juce::DynamicObject();
        e->setProperty ("uid", uid); e->setProperty ("name", p.name); e->setProperty ("category", p.category); e->setProperty ("designer", p.designer); e->setProperty ("comment", p.comment); e->setProperty ("characteristics", array (p.tags));
        s.add (var (e));
    }
    o->setProperty ("playlists", l);
    o->setProperty ("slots", s);
    root().createDirectory();
    const auto f = root().getChildFile ("Library.json");
    ++changes;
    const auto text = juce::JSON::toString (all);
    return writeWhole (f, text.toRawUTF8(), text.getNumBytesAsUTF8()) ? String() : "Could not write " + f.getFullPathName();
}

String PresetStore::setFavorite (const String& uid, bool yes)
{
    const Alone alone;
    if (! alone.held || ! readLibrary()) return kBusy;
    if (yes) favorites.addIfNotAlreadyThere (uid); else favorites.removeString (uid);
    return writeLibrary();
}
String PresetStore::newPlaylist (const String& name) { const Alone alone; if (! alone.held) return kBusy; if (! readLibrary()) return kBusy; lists.push_back ({ name.trim().isEmpty() ? "Playlist " + String (lists.size() + 1) : name.trim(), {} }); return writeLibrary(); }
String PresetStore::renamePlaylist (int i, const String& name) { const Alone alone; if (! alone.held) return kBusy; if (! readLibrary()) return kBusy; if (i < 0 || i >= int (lists.size()) || name.trim().isEmpty()) return {}; lists[size_t (i)].name = name.trim(); return writeLibrary(); }
String PresetStore::deletePlaylist (int i) { const Alone alone; if (! alone.held) return kBusy; if (! readLibrary()) return kBusy; if (i < 0 || i >= int (lists.size())) return {}; lists.erase (lists.begin() + i); return writeLibrary(); }
String PresetStore::setPlaylist (int i, const StringArray& uids) { const Alone alone; if (! alone.held) return kBusy; if (! readLibrary()) return kBusy; if (i < 0 || i >= int (lists.size())) return {}; lists[size_t (i)].uids = uids; return writeLibrary(); }

// ------------------------------------------------------------------------------------- searching

std::vector<int> PresetStore::search (const Query& q) const
{
    const auto words = StringArray::fromTokens (q.text.toLowerCase(), " ", "\"");
    std::vector<const Preset*> hit;
    const auto wanted = [&] (const Preset& p)
    {
        if (q.bank.isNotEmpty() && p.bank != q.bank) return false;
        if (q.category.isNotEmpty() && ! p.category.equalsIgnoreCase (q.category)) return false;
        if (q.designer.isNotEmpty() && p.designer != q.designer) return false;
        if (q.tag.isNotEmpty() && ! p.shownTags.contains (q.tag, true)) return false;
        for (const auto& w : words) if (w.isNotEmpty() && ! p.key.contains (w.unquoted())) return false;
        return true;
    };
    if (q.place >= kPlaylists)
    {
        if (const size_t i = size_t (q.place - kPlaylists); i < lists.size())
            for (const auto& u : lists[i].uids) if (const auto* p = findUid (u); p != nullptr && wanted (*p)) hit.push_back (p);
    }
    else
        for (const auto& p : presets)
            if ((q.place == kEverything || (q.place == kFavorites ? favorites.contains (p.uid) : p.folder == q.place)) && wanted (p)) hit.push_back (&p);

    if (q.sort != byNumber)
    {
        const auto text = [&q] (const Preset& p) -> const String& { return q.sort == byCategory ? p.category : q.sort == byBank ? p.bank : q.sort == byDesigner ? p.designer : p.name; };
        std::stable_sort (hit.begin(), hit.end(), [&] (const Preset* a, const Preset* b)
        {
            if (q.sort == byFavorite) return int (favorites.contains (a->uid)) > int (favorites.contains (b->uid));
            const auto& x = text (*a); const auto& y = text (*b);
            if (x.isEmpty() != y.isEmpty()) return y.isEmpty() != q.descending; // empty ones last, both ways
            const int c = x.compareNatural (y);
            return c != 0 ? c < 0 : a->name.compareNatural (b->name) < 0;
        });
    }
    if (q.descending) std::reverse (hit.begin(), hit.end());
    std::vector<int> out;
    out.reserve (hit.size());
    for (const auto* p : hit) out.push_back (p->id);
    return out;
}

StringArray PresetStore::valuesOf (const Query& query, int what) const
{
    auto q = query;
    (what == 0 ? q.category : what == 1 ? q.tag : q.designer) = {};
    q.sort = byNumber;
    StringArray v;
    for (const int id : search (q))
    {
        const auto* p = find (id);
        if (what == 1) for (const auto& t : p->shownTags) v.addIfNotAlreadyThere (t, true);
        else if (const auto& s = what == 0 ? p->category : p->designer; s.isNotEmpty()) v.addIfNotAlreadyThere (s, what == 0);
    }
    v.sortNatural();
    return v;
}

// ------------------------------------------------------------------------------------ native files

String PresetStore::toJson (const String& bank, const std::vector<const Preset*>& list)
{
    auto* o = new juce::DynamicObject();
    const var all (o);
    o->setProperty ("format", kFormat);
    o->setProperty ("version", 1);
    o->setProperty ("bank", bank);
    juce::Array<var> a;
    for (const auto* p : list) a.add (toVar (*p));
    o->setProperty ("presets", a);
    return juce::JSON::toString (all);
}

bool PresetStore::fromJson (const String& text, String& bank, std::vector<Preset>& out)
{
    var v;
    if (juce::JSON::parse (text, v).failed() || v["format"].toString() != kFormat || int (v["version"]) != 1) return false;
    bank = v["bank"].toString().trim();
    if (const auto* a = v["presets"].getArray()) for (const auto& x : *a) { Preset p; if (fromVar (x, p)) { p.bank = bank; out.push_back (std::move (p)); } }
    return true;
}
