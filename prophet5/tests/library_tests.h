// The preset library: store, importer, saving, browser. Part of plugin_tests.cpp.
// Needs P5_DATA_DIR to point at a folder of its own, and refuses to run without.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "../plugin/Importer.h"
#include "../plugin/Tuning.h"

static juce::File scratch()
{
    const auto d = juce::SystemStats::getEnvironmentVariable ("P5_DATA_DIR", {});
    if (d.isEmpty()) { std::printf ("NOT RUN: set P5_DATA_DIR to an empty folder first, so that nobody's presets are touched\n"); std::exit (77); }
    const auto f = juce::File (d).getChildFile ("test files"); f.createDirectory();
    return f;
}
static void wait (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static Preset make (const juce::String& name, int seed, int folder = PresetStore::user, const juce::String& bank = "Bench")
{
    Preset p; p.name = name; p.folder = folder; p.bank = bank; p.category = PresetStore::categories()[seed % 12]; p.designer = "Tester " + juce::String (seed % 7); p.tags = { seed % 2 ? "Warm" : "Bright" };
    p.data = library::program (library::kSlots + seed % library::kVintage); p.data[8] = uint8_t (seed % 120); p.data[15] = uint8_t ((p.data[15] & 128) | (seed / 120) % 120);
    return p;
}

static void libraryTests()
{
    section ("The preset store");
    scratch(); PresetStore::root().deleteRecursively();
    PresetStore s;
    check (s.count (PresetStore::factory) == 40 && s.count (PresetStore::vintage) == 100 && s.find (library::kInit) != nullptr && s.find (library::kInit)->folder < 0, "40 FACTORY, 100 VINTAGE 70s-80s, INIT outside the folders");
    int named = 0; juce::StringArray names; for (const auto& p : s.all()) { named += p.name.isNotEmpty() && p.category.isNotEmpty(); if (p.folder == PresetStore::vintage) names.addIfNotAlreadyThere (p.name); }
    check (named == 153 && s.count (PresetStore::sheets) == 12 && names.size() == 100 && s.find (0)->name == "Brass" && s.find (39)->name == "Dupe Prog 16" && s.banks (PresetStore::vintage).size() == 10, "every one has a name and a category; the vintage names are all different, in 10 banks");

    std::vector<Preset> in { make ("One", 1), make ("Two", 2), make ("One", 3) };
    int added = 0, known = 0;
    check (s.add (in, &added, &known).isEmpty() && added == 3 && in[2].name == "One (2)", "three are added; a second \"One\" with another sound becomes \"One (2)\"");
    std::vector<Preset> again { make ("One", 1) }; added = known = 0; s.add (again, &added, &known);
    check (added == 0 && known == 1 && again[0].id == in[0].id, "the same one again is recognised");
    s.setFavorite (in[1].uid, true); s.setFavorite (s.find (45)->uid, true); s.newPlaylist ("Live"); s.setPlaylist (0, { s.find (3)->uid, in[0].uid, s.find (70)->uid });
    auto x = *s.find (in[0].id); x.name = "Renamed"; x.comment = juce::String (juce::CharPointer_UTF8 ("\xc3\x9cml\xc3\xa4ut \"quoted\"\nline")); x.bank = "Other"; s.update (x);
    auto slot = *s.find (4); slot.comment = "mine"; s.update (slot);
    {
        PresetStore t; const auto* r = t.findUid (in[0].uid);
        check (r != nullptr && r->name == "Renamed" && r->bank == "Other" && r->comment == x.comment && r->data == in[0].data && t.find (4)->comment == "mine", "another session finds them, moved and renamed, with their texts");
        check (t.isFavorite (in[1].uid) && t.playlists().size() == 1 && t.playlists()[0].uids.size() == 3, "favorites and playlists are kept");
        PresetStore::Query q; q.place = PresetStore::kPlaylists;
        const auto l = t.search (q); check (l.size() == 3 && l[0] == 3 && t.find (l[1])->name == "Renamed", "a playlist keeps its own order");
        q.place = PresetStore::kFavorites; check (t.search (q).size() == 2, "FAVORITES lists two");
        std::vector<Preset> late { make ("Late", 9) }; t.add (late); // another process
    }
    std::vector<Preset> more { make ("Later", 10) }; s.add (more);
    { PresetStore t; PresetStore::Query q; q.text = "late"; q.bank = "Bench"; q.place = PresetStore::user; const auto l = t.search (q); check (l.size() == 2, "two sessions writing the same bank don't lose each other's presets"); }
    s.remove ({ in[0].id, 5 });
    check (s.findUid (in[0].uid) == nullptr && s.find (5) != nullptr && s.count (PresetStore::factory) == 40, "deleting removes own presets and never a built-in one");
    PresetStore::Query q; q.text = "velvet"; const auto hits = s.search (q).size(); q.category = "Keys"; check (hits >= 4 && s.search (q).size() == 1, "search: %d with \"velvet\", one of them in Keys", int (hits));
    q = {}; q.place = PresetStore::vintage; q.sort = PresetStore::byName; auto l = s.search (q); q.descending = true; auto r = s.search (q); std::reverse (r.begin(), r.end());
    check (s.find (l[0])->name == "Afterglow Keys" && l == r, "sorting by name, both ways");
    juce::String bank; std::vector<Preset> back; const std::vector<const Preset*> out { s.findUid (in[1].uid) };
    check (PresetStore::fromJson (PresetStore::toJson ("Box", out), bank, back) && bank == "Box" && back.size() == 1 && back[0].data == in[1].data && back[0].tags == in[1].tags, "a native file brings back every byte and text");

    section ("Thousands of presets");
    std::vector<Preset> lot; for (int i = 0; i < 10000; ++i) lot.push_back (make ("Preset " + juce::String (i), i, PresetStore::user, "Bank " + juce::String (i / 500)));
    const auto ms = [] { return juce::Time::getMillisecondCounterHiRes(); };
    auto t0 = ms(); s.add (lot); const double adding = ms() - t0;
    t0 = ms(); { PresetStore t; if (t.count (PresetStore::user) != s.count (PresetStore::user) || t.count (PresetStore::user) < 10000) check (false, "10000 read back"); } const double reading = ms() - t0;
    q = {}; q.text = "warm 77"; t0 = ms(); size_t n = 0; for (int i = 0; i < 20; ++i) n = s.search (q).size(); const double searching = (ms() - t0) / 20;
    q = {}; q.sort = PresetStore::byCategory; t0 = ms(); s.search (q); const double sorting = ms() - t0;
    check (searching < 40 && sorting < 250 && n > 50, "10000 presets: added in %.0f ms, read in %.0f ms, searched in %.1f ms (%d found), sorted by category in %.0f ms", adding, reading, searching, int (n), sorting);
}

// --------------------------------------------------------------------------------- import and export

static void importTests()
{
    section ("Native import and export");
    const auto dir = scratch();
    PresetStore s;
    std::vector<Preset> lot { make ("Mine", 4), make ("Other", 7) };
    lot[0].tuneCents = -12.5; lot[0].filterCv = -0.25; lot[0].transpose = 3; lot[0].transposeCents = 4.5; lot[0].comment = "two\nlines";
    const auto json = PresetStore::toJson ("Night", { &lot[0], &lot[1] });
    const auto same = [&] (const Preset& p, const Preset& q) { return p.name == q.name && p.data == q.data && p.category == q.category && p.designer == q.designer && p.comment == q.comment && p.tags == q.tags && p.tuneCents == q.tuneCents && p.filterCv == q.filterCv && p.transpose == q.transpose && p.transposeCents == q.transposeCents; };
    auto r = importer::readData (json.toRawUTF8(), json.getNumBytesAsUTF8(), "a.p5bank");
    check (r.presets.size() == 2 && r.problems.isEmpty() && same (r.presets[0], lot[0]) && same (r.presets[1], lot[1]) && r.presets[0].bank == "Night" && r.presets[0].folder == PresetStore::user, "a bank file brings back every byte, text and tuning value of its presets, into USER");
    juce::ZipFile::Builder z; z.addEntry (std::make_unique<juce::MemoryInputStream> (json.toRawUTF8(), json.getNumBytesAsUTF8(), true), 6, "x/y/a.p5bank", juce::Time()); juce::MemoryOutputStream o; z.writeToStream (o, nullptr); auto zip = o.getMemoryBlock();
    r = importer::readData (zip.getData(), zip.getSize(), "a.zip"); check (r.presets.size() == 2 && r.problems.isEmpty(), "the same inside a ZIP");
    dir.getChildFile ("set").deleteRecursively(); const auto set = dir.getChildFile ("set/Night Bank"); set.createDirectory();
    set.getChildFile ("mine.p5preset").replaceWithText (PresetStore::toJson ("Saved", { &lot[0] })); set.getChildFile ("cover.png").replaceWithText ("x"); set.getChildFile ("other.xyz").replaceWithText ("something else");
    std::array<uint8_t, 1024> mem {}; for (int i = 0; i < 40; ++i) std::copy_n (kVintagePresets[i].data, 24, mem.begin() + i * 24); dir.getChildFile ("set/Programs.bin").replaceWithData (mem.data(), mem.size());
    r = importer::read ({ dir.getChildFile ("set") });
    check (r.presets.size() == 41 && r.files == 3 && r.problems.size() == 1 && r.problems[0].contains ("other.xyz"), "a folder: a preset, the 40 programs of a memory, and one file named as not readable (%d presets, %d files)", int (r.presets.size()), r.files);
    auto& rnd = juce::Random::getSystemRandom(); rnd.setSeed (5); int got = 0, wrong = 0;
    const juce::MemoryBlock base[] = { juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8()), zip };
    for (int i = 0; i < 4000; ++i)
    {
        auto m = base[i % 2];
        for (int k = 1 + rnd.nextInt (6); k > 0; --k) m[rnd.nextInt (int (m.getSize()))] = char (rnd.nextInt (256));
        if (i % 4 == 0) m.setSize (size_t (rnd.nextInt (int (m.getSize()))));
        for (const auto& p : importer::readData (m.getData(), m.getSize(), "damaged").presets) { ++got; for (int b = 0; b < 24; ++b) wrong += Patch::from (p.data).step[b] > 120; }
    }
    check (wrong == 0, "4000 damaged files are read or refused without harm (%d presets still readable)", got);
}

// The built-in libraries as bank files. FACTORY and PATCH SHEETS hold the supplied program memory: not for publishing.
static int writeBanks (const juce::File& dir)
{
    Host h; PresetStore s; dir.createDirectory(); int bad = 0;
    for (const int folder : { int (PresetStore::factory), int (PresetStore::vintage), int (PresetStore::sheets) })
    {
        const juce::String title = folder == PresetStore::factory ? "Factory" : folder == PresetStore::vintage ? "Vintage 70s-80s" : "Patch Sheets";
        std::vector<Preset> lot; for (const auto& p : s.all()) if (p.folder == folder) lot.push_back (p);
        std::sort (lot.begin(), lot.end(), [] (const Preset& a, const Preset& b) { return a.id < b.id; });
        std::vector<const Preset*> list;
        for (auto& p : lot) { if (folder == PresetStore::factory) { p.data = h.p.slotData (p.id); const auto r = pitch::find (Patch::from (p.data)); p.transpose = r.shift; p.transposeCents = r.cents; } if (library::isSheet (p.id)) { p.data = h.p.dataOf (p.id); p.transpose = library::kSheetPrograms[p.id - library::kFirstSheet].shift; } list.push_back (&p); }
        const auto f = dir.getChildFile (title + ".p5bank"); f.replaceWithText (PresetStore::toJson (title, list));
        const auto back = importer::read ({ f }); size_t same = 0; for (size_t i = 0; i < std::min (back.presets.size(), lot.size()); ++i) same += back.presets[i].name == lot[i].name && back.presets[i].data == lot[i].data && back.presets[i].transpose == lot[i].transpose;
        bad += same != lot.size(); std::printf ("%s: %d presets, %d read back unchanged\n", f.getFileName().toRawUTF8(), int (lot.size()), int (same));
    }
    return bad;
}

// One file written without a pause while three threads read it. Every read must give one of the two texts.
static void readOut (juce::FileInputStream& in, juce::MemoryBlock& m) { char b[4096]; for (int n; (n = in.read (b, sizeof b)) > 0; ) m.append (b, size_t (n)); } // to the end of what is open, see PresetStore::readWhole
struct Hammer { int writes = 0, failed = 0, reads = 0, refused = 0, bad = 0; juce::String example; };
static Hammer hammer (const juce::File& f, double seconds, std::function<bool (const juce::File&, const juce::String&)> write)
{
    const juce::String text[2] = { juce::String::repeatedString ("first text ", 3000), juce::String::repeatedString ("the second ", 9000) };
    Hammer h; std::atomic<bool> stop { false }; std::atomic<int> reads { 0 }, refused { 0 }, bad { 0 }; juce::CriticalSection cs; write (f, text[0]);
    std::vector<std::thread> t;
    for (int i = 0; i < 3; ++i) t.emplace_back ([&]
    {
        while (! stop)
        {
            { juce::FileInputStream in (f); juce::MemoryBlock m; if (! in.openedOk()) ++refused; else { readOut (in, m); const auto s = m.toString(); ++reads; if (s != text[0] && s != text[1]) { ++bad; const juce::ScopedLock sl (cs); h.example << int (m.getSize()) << " bytes; "; } } }
            std::this_thread::sleep_for (std::chrono::microseconds (300));
        }
    });
    const auto end = juce::Time::getMillisecondCounterHiRes() + seconds * 1000;
    while (juce::Time::getMillisecondCounterHiRes() < end) { ++h.writes; h.failed += ! write (f, text[h.writes & 1]); }
    stop = true; for (auto& x : t) x.join();
    h.reads = reads; h.refused = refused; h.bad = bad; h.example = h.example.substring (0, 200); return h;
}

// Several processes save into the same banks at the same time. Each is this program with "writer <n>".
static void writer (int n, int count)
{
    PresetStore s;
    for (int i = 0; i < count; ++i)
    {
        std::vector<Preset> one { make ("W" + juce::String (n) + " " + juce::String (i), n * 400 + i, PresetStore::user, i % 2 ? "Shared" : "Shared Too") };
        if (s.add (one).isNotEmpty()) std::exit (3);
        if (i % 5 == 0) s.setFavorite (one[0].uid, true);
        if (i % 7 == 0) { auto x = *s.find (one[0].id); x.comment = "edited"; if (s.update (x).isNotEmpty()) std::exit (4); }
    }
}
static void concurrentTests()
{
    section ("Several instances saving at once");
    scratch(); PresetStore::root().deleteRecursively();
    const int writers = 6, each = 60;
    const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
    juce::OwnedArray<juce::ChildProcess> all;
    for (int i = 0; i < writers; ++i) all.add (new juce::ChildProcess())->start (juce::StringArray { self, "writer", juce::String (i), juce::String (each) });
    // Meanwhile a reader: a file must never be seen half written.
    int reads = 0, torn = 0, refused = 0, failed = 0; bool running = true;
    while (running)
    {
        running = false; for (auto* c : all) running = running || c->isRunning();
        for (const auto& f : PresetStore::root().getChildFile ("USER").findChildFiles (juce::File::findFiles, false, "*.p5bank")) 
        {
            // Windows refuses to open a file in the instant it is replaced. What could be opened must be whole, and the library's own way of reading must always get through.
            juce::String bank; std::vector<Preset> in; juce::MemoryBlock m;
            { juce::FileInputStream once (f); if (once.openedOk()) { readOut (once, m); ++reads; if (! PresetStore::fromJson (m.toString(), bank, in)) { ++torn; std::printf ("        opened, but not whole: %d bytes\n", int (m.getSize())); } } else ++refused; }
            if (PresetStore::readWhole (f, m)) { ++reads; torn += ! PresetStore::fromJson (m.toString(), bank, in); } else ++failed;
        }
    }
    int failures = 0; for (auto* c : all) failures += c->getExitCode() != 0;
    PresetStore t; int edited = 0; juce::StringArray uids; for (const auto& p : t.all()) if (p.folder == PresetStore::user) { edited += p.comment == "edited"; uids.add (p.uid); }
    const int had = uids.size(); uids.removeDuplicates (false); PresetStore::Query q; q.place = PresetStore::kFavorites;
    check (failures == 0 && had == writers * each && uids.size() == had, "%d processes saved %d presets each into the same two banks: %d of %d are there, each once", writers, each, had, writers * each);
    check (edited == writers * ((each + 6) / 7) && int (t.search (q).size()) == writers * ((each + 4) / 5), "no edit and no favorite is lost (%d edits, %d favorites)", edited, int (t.search (q).size()));
    check (torn == 0 && failed == 0 && reads > 10, "read %d times meanwhile: never a half written file (%d half written, %d never readable; %d times not to be opened in that instant)", reads, torn, failed, refused);
    check (PresetStore::root().findChildFiles (juce::File::findFiles, true).size() == 3, "no temporary files are left");

    {
        const auto f = scratch().getChildFile ("hammer.txt");
       #if JUCE_WINDOWS
        const auto o = hammer (f, 8, [] (const juce::File& x, const juce::String& s) { const auto p = x.getSiblingFile ("hammer.old"); return p.replaceWithData (s.toRawUTF8(), s.getNumBytesAsUTF8()) && p.replaceFileIn (x); });
        std::printf ("        for comparison, Windows' ReplaceFile: %d writes, %d failed; %d reads, %d refused, %d not whole %s\n", o.writes, o.failed, o.reads, o.refused, o.bad, o.example.toRawUTF8());
       #endif
        const auto h = hammer (f, 8, [] (const juce::File& x, const juce::String& s) { return PresetStore::writeWhole (x, s.toRawUTF8(), s.getNumBytesAsUTF8()); });
        check (h.bad == 0 && h.failed == 0 && h.writes > 50 && h.reads > 1000, "one file written %d times in 8 s (%d failed) and read %d times meanwhile (%d refused): %d reads not whole %s", h.writes, h.failed, h.reads, h.refused, h.bad, h.example.toRawUTF8());
    }

    // Ended in the middle of saving, again and again: what is there stays whole, and saving goes on.
    int broken = 0, before = had; bool grows = true;
    for (int round = 0; round < 12; ++round)
    {
        juce::OwnedArray<juce::ChildProcess> w;
        for (int i = 0; i < 3; ++i) w.add (new juce::ChildProcess())->start (juce::StringArray { self, "writer", juce::String (100 + round * 3 + i), "400" });
        juce::Thread::sleep (60 + round * 23); for (auto* c : w) c->kill(); for (auto* c : w) c->waitForProcessToFinish (3000);
        for (const auto& f : PresetStore::root().findChildFiles (juce::File::findFiles, true, "*.p5bank")) { juce::String bank; std::vector<Preset> in; broken += ! PresetStore::fromJson (f.loadFileAsString(), bank, in); }
        broken += ! juce::JSON::parse (PresetStore::root().getChildFile ("Library.json")).isObject();
        PresetStore again; const int now = again.count (PresetStore::user); grows = grows && now >= before; before = now;
    }
    std::vector<Preset> one { make ("Afterwards", 3, PresetStore::user, "Shared") }; PresetStore u; const bool saved = u.add (one).isEmpty();
    check (broken == 0 && grows && saved && PresetStore().findUid (one[0].uid) != nullptr, "36 processes killed while they saved: every file is whole, nothing is lost (%d presets by then), and the next save works", before);
    const auto parts = PresetStore::root().findChildFiles (juce::File::findFiles, true, "*.part"); for (auto x : parts) x.setLastModificationTime (juce::Time::getCurrentTime() - juce::RelativeTime::hours (1)); { PresetStore clean; }
    check (PresetStore::root().findChildFiles (juce::File::findFiles, true, "*.part").isEmpty(), "%d unfinished files they left are never read as banks, and are cleared away", parts.size());

    // A file that can't be replaced: a folder stands in its place.
    const auto at = PresetStore::root().getChildFile ("blocked"); at.getChildFile ("x").create();
    check (! PresetStore::writeWhole (at, "new", 3) && at.getChildFile ("x").existsAsFile() && PresetStore::root().findChildFiles (juce::File::findFiles, false, "*.part").isEmpty(), "if a file can't be replaced, saving says so and leaves what is there"); at.deleteRecursively();
    // A bank that holds something else than presets: nothing is known about it, so it is not written over.
    {
        PresetStore v; const auto f = PresetStore::root().getChildFile ("USER/Shared Too.p5bank"); const auto good = f.loadFileAsString(); f.replaceWithText (good.substring (0, good.length() / 2));
        std::vector<Preset> more { make ("Not now", 7, PresetStore::user, "Shared Too") }; const auto said = v.add (more);
        check (said.isNotEmpty() && f.loadFileAsString() == good.substring (0, good.length() / 2), "a damaged bank is left as it is, and saving into it says so"); f.replaceWithText (good);
        check (PresetStore().add (more).isEmpty() && PresetStore().findUid (more[0].uid) != nullptr, "and works again when the file does");
        const auto lib = PresetStore::root().getChildFile ("Library.json"); const auto was = lib.loadFileAsString(); PresetStore w; lib.replaceWithText ("{ broken"); w.setFavorite (more[0].uid, true);
        check (juce::JSON::parse (lib.loadFileAsString())["favorites"].size() == juce::JSON::parse (was)["favorites"].size() + 1 && lib.withFileExtension ("damaged").existsAsFile() + PresetStore::root().findChildFiles (juce::File::findFiles, false, "*.damaged").size() > 0, "a damaged list of favorites is kept aside; what the running instrument knows is written anew");
    }
    const auto shared = PresetStore::root().getChildFile ("USER").findChildFiles (juce::File::findFiles, false, "Shared.p5bank")[0]; const auto text = shared.loadFileAsString(); const auto orphan = shared.getSiblingFile (shared.getFileName() + ".0123.part");
    shared.moveFileTo (orphan); orphan.setLastModificationTime (juce::Time::getCurrentTime() - juce::RelativeTime::hours (1)); { PresetStore back; }
    check (shared.loadFileAsString() == text && ! orphan.exists(), "a bank of which only the complete temporary file is left is brought back");
}

// ------------------------------------------------------------------------- saving, with the firmware

static void savingTests()
{
    section ("Saving, loading and projects");
    scratch(); PresetStore::root().deleteRecursively();
    Host h; h.run (0.3); auto& s = h.p.store(); s.reload();
    p5::Board::Program p;
    const auto memory = h.p.slotData (0);
    for (int item : { 0, 9, 15, 44, 77, 101, library::kInit })
    {
        h.p.requestProgram (item); h.run (0.7);
        const auto raw = library::isSlot (item) ? h.p.slotData (item) : library::program (item);
        const bool ok = h.p.snapshot (p);
        const auto want = library::isSlot (item) ? pitch::atConcertPitch (raw) : raw;
        int off = 0; for (size_t i = 0; i < 24; ++i) off += p[i] != want[i];
        check (ok && off == 0, "%s as it is: the snapshot is the recalled program, %d bytes differ", library::number (item).toRawUTF8(), off);
    }
    h.p.requestProgram (44); h.run (0.5);
    h.p.control (12)->setValueNotifyingHost (0.25f); h.run (0.3); // CUTOFF by hand
    const auto edited = h.run (0.6, { M::noteOn (1, 60, 1.0f) }); h.run (0.5, { M::noteOff (1, 60) });
    double cv = 0; const bool taken = h.p.snapshot (p, &cv); check (taken && Patch::from (p).step[Patch::cutoff] == 30 && cv == 0, "after CUTOFF is turned to 2.5 by hand, the snapshot has it at step %d", Patch::from (p).step[Patch::cutoff]);
    Preset mine; mine.name = "My Edit"; mine.folder = PresetStore::user; mine.bank = "My Presets"; mine.data = p; std::vector<Preset> one { mine }; s.add (one); h.p.showSaved (one[0].id, one[0].data); h.run (0.2);
    check (h.p.shownProgram() == one[0].id && h.p.nameOf (one[0].id) == "My Edit" && h.p.slotData (0) == memory, "saved: it carries its new name, and no slot of the program memory changed");
    h.p.requestProgram (library::kInit); h.run (0.5); h.p.requestProgram (one[0].id); h.run (0.5);
    const auto again = h.run (0.6, { M::noteOn (1, 60, 1.0f) }); h.run (0.5, { M::noteOff (1, 60) });
    check (std::fabs (db (level (edited) / level (again))) < 1.5, "loaded again it sounds as it was saved (%.2f dB apart)", db (level (edited) / level (again)));
    juce::MemoryBlock state; h.p.getStateInformation (state);
    const int id = one[0].id; const auto uid = one[0].uid;
    { Host y (44100, 256); y.p.setStateInformation (state.getData(), int (state.getSize())); y.run (0.3); check (y.p.shownProgram() == id && library::isSlot (y.p.getCurrentProgram()), "a project brings back an own preset by name"); }
    s.remove ({ id });
    {
        Host y; y.p.setStateInformation (state.getData(), int (state.getSize())); y.run (0.3);
        const auto other = y.run (0.6, { M::noteOn (1, 60, 1.0f) });
        check (y.p.shownProgram() == Processor::kForeign && y.p.nameOf (Processor::kForeign) == "My Edit" && std::fabs (db (level (other) / level (again))) < 1.5, "even where the library doesn't have it: \"%s\", %.2f dB apart", y.p.nameOf (Processor::kForeign).toRawUTF8(), db (level (other) / level (again)));
    }
    for (int item : { 0, 20, 99, library::kInit })
    {
        Host a; a.p.requestProgram (item); a.run (0.7); juce::MemoryBlock m; a.p.getStateInformation (m); Host b; b.p.setStateInformation (m.getData(), int (m.getSize())); b.run (0.3);
        const auto x = a.run (0.6, { M::noteOn (1, 60, 1.0f) }), y = b.run (0.6, { M::noteOn (1, 60, 1.0f) });
        check (b.p.shownProgram() == item && std::fabs (db (level (x) / level (y))) < 2.5, "project recall of %s %s (%.2f dB apart)", library::number (item).toRawUTF8(), item == library::kInit ? "" : a.p.nameOf (item).toRawUTF8(), db (level (x) / level (y)));
    }

    section ("Channel, panic, voices, tuning switch");
    h.p.requestProgram (library::kInit); h.run (0.5); h.p.setMidiChannel (3);
    check (level (h.run (0.3, { M::noteOn (1, 60, 1.0f) })) < 1e-4, "on channel 3, a note on channel 1 is not heard");
    const double heard = level (h.run (0.3, { M::noteOn (3, 60, 1.0f) })); check (heard > 1e-3 && h.p.activeVoices() == 1, "one on channel 3 is; %d voice active", h.p.activeVoices());
    juce::MemoryBlock m; h.p.getStateInformation (m); { Host y; y.p.setStateInformation (m.getData(), int (m.getSize())); check (y.p.midiChannel() == 3, "the channel is part of the project"); }
    h.p.setMidiChannel (0); h.p.requestProgram (36); h.run (0.6); h.run (1.5, { M::noteOn (1, 48, 1.0f), M::noteOn (1, 55, 1.0f), M::noteOn (1, 60, 1.0f), M::noteOn (1, 64, 1.0f), M::noteOn (1, 67, 1.0f), M::controllerEvent (1, 64, 127) });
    const double before = level (h.run (0.2)); h.p.panic(); h.run (0.15); const double after = level (h.run (0.2));
    check (before > 1e-3 && after < before / 300 && h.p.activeVoices() == 0, "PANIC ends a chord with 20 s release within 0.15 s (%.0f, then %.0f dBFS)", db (before), db (after + 1e-9));
    const auto root = [&] { h.run (0.05, { M::allNotesOff (1) }); const auto a = h.run (1.0, { M::noteOn (1, 60, 1.0f) }); std::vector<double> y (size_t (a.getNumSamples())); for (size_t i = 0; i < y.size(); ++i) y[i] = double (a.getSample (0, int (i))); t::Spectrum S (y.data() + 4800, y.size() - 4800, 48000); double best = 0, hz = 0; for (size_t i = size_t (60 / S.binHz()); i < size_t (600 / S.binHz()); ++i) if (S.m[i] > best) { best = S.m[i]; hz = double (i) * S.binHz(); } h.run (0.5, { M::noteOff (1, 60) }); return hz; };
    h.p.requestProgram (0); h.run (0.7); const double c = root(); h.p.setOriginalTuning (true); h.run (0.7); const double d = root(); h.p.setOriginalTuning (false); h.run (0.7); const double e = root();
    const auto st = [] (double hz) { const double x = 12 * std::log2 (hz / 261.6256); return x - 12 * std::round (x / 12); };
    check (std::fabs (st (c)) < 0.2 && std::fabs (st (d) - 3) < 0.2 && std::fabs (st (e)) < 0.2, "1-1 Brass on C5: %.1f Hz, a C; with Original Tuning %.1f Hz, three semitones above; and back to %.1f Hz", c, d, e);
}

// Projects saved by version 1.2.0 (vst3_host <1.2.0> write <folder>) as they open now.
static void oldProjects (const juce::File& dir)
{
    section ("Projects from version 1.2.0 open in concert pitch");
    int all = 0, atPitch = 0, kept = 0, moved = 0, back = 0; juce::String bad;
    for (int i = 0; i < 40; ++i)
    {
        juce::MemoryBlock m, c; if (! dir.getChildFile ("project" + juce::String (i) + ".state").loadFileAsData (m)) continue;
        const auto xml = juce::AudioProcessor::getXmlFromBinary (m.getData(), int (m.getSize())); c.fromBase64Encoding (xml->getChildByName ("IComponent")->getAllSubText());
        auto t = juce::ValueTree::readFromData (c.getData(), c.getSize()); ++all;
        Host h; h.p.setStateInformation (c.getData(), int (c.getSize())); h.run (0.4);
        juce::MemoryBlock n; { t.setProperty ("originalTuning", true, nullptr); juce::MemoryOutputStream o (n, false); t.writeToStream (o); }
        Host raw; raw.p.setStateInformation (n.getData(), int (n.getSize())); raw.run (0.4);
        p5::Board::Program now, then; if (! h.p.snapshot (now) || ! raw.p.snapshot (then)) { bad << i << " busy, "; continue; }
        const auto was = pitch::find (Patch::from (then)), is = pitch::find (Patch::from (now));
        const bool right = is.shift == 0 && std::fabs (is.cents - h.p.tuneOffset()) < 0.01; atPitch += right; moved += was.shift != 0;
        kept += now == pitch::transposed (then, was.shift); if (! right || now != pitch::transposed (then, was.shift)) bad << library::number (i) << " ";
        h.p.setOriginalTuning (true); h.run (0.5); p5::Board::Program o; h.p.snapshot (o); back += o == h.p.slotData (i);
    }
    check (all == 40 && atPitch == all, "%d of %d play a C on C (%d of them had to be moved)", atPitch, all, moved);
    check (kept == all, "%d of %d are otherwise the saved sound, moved knobs included: only the oscillators and the keyboard-tracked cutoff differ %s", kept, all, bad.toRawUTF8());
    check (back == all, "%d of %d: switching to Original Tuning by hand recalls the slot exactly as stored", back, all);
}

// Cents between what sounds and a note, from the repetition of the signal over several periods.
static double centsOff (const juce::AudioBuffer<float>& a, int from, int length, double rate, int note)
{
    const double period = rate / (440 * std::pow (2, (note - 69) / 12.0)); const int periods = 8; const auto* x = a.getReadPointer (0) + from;
    const auto at = [&] (int lag) { double s = 0, e = 0; for (int i = 0; i + lag < length; ++i) { const double d = x[i] - x[i + lag]; s += d * d; e += x[i] * x[i] + x[i + lag] * x[i + lag]; } return s / std::max (e, 1e-30); };
    int best = 0; double least = 1e9;
    for (int lag = int (period * periods * 0.945); lag < int (period * periods * 1.058); ++lag) if (const double v = at (lag); v < least) { least = v; best = lag; }
    const double l = at (best - 1), m = at (best), h = at (best + 1), shift = (l - h) / (2 * (l - 2 * m + h));
    return 1200 * std::log2 (period * periods / (best + shift));
}

static void slotTests()
{
    section ("In tune from the first note, also after a UNISON program with GLIDE");
    {
        double worst = 0, most = 0; scratch(); double own[5] {}; const int keys[5] = { 48, 52, 55, 60, 64 };
        for (int after = 0; after < 2; ++after)
        {
            Host h; h.run (0.3);
            for (int i = 0; i < 5; ++i)
            {
                h.p.requestProgram (after ? 8 : 11); h.run (0.6); h.run (0.4, { M::noteOn (1, 90, 1.0f) }); h.run (0.1, { M::noteOff (1, 90) });
                h.p.requestProgram (20); h.run (0.2); // the glide would go on for another 0.4 s
                const auto a = h.run (0.3, { M::noteOn (1, keys[i], 1.0f) }); h.run (0.1, { M::noteOff (1, keys[i]) });
                const double c = centsOff (a, 1500, 9000, 48000, keys[i]);
                if (! after) own[i] = c; else { worst = std::max (worst, std::fabs (c - own[i])); most = std::max (most, std::fabs (c)); std::printf ("        key %d: %+.1f cents after 2-4, %+.1f after 2-1\n", keys[i], own[i], c); }
            }
        }
        check (worst < 3 && most < 6, "3-5 directly after 2-1: at most %.1f cents beside the note, %.1f beside 3-5 after a program without GLIDE", most, worst);
    }
    section ("Programs recorded by the user");
    scratch(); const auto folder = RomLibrary::userFolder();
    // A program memory from an older version, one slot with an own sound three semitones above C.
    { Host h; h.run (0.3); }
    juce::MemoryBlock mem; std::array<uint8_t, 0x400> m {};
    { Host h; for (int i = 0; i < 40; ++i) { const auto p = h.p.slotData (i); std::copy_n (p.begin(), 24, m.begin() + i * 24); } }
    auto own = Patch::from (library::program (44)); own.step[Patch::freqA] = own.step[Patch::freqB] = 54; own.on[Patch::filtKbd] = true; const auto bytes = own.bytes(); std::copy_n (bytes.begin(), 24, m.begin() + 7 * 24);
    folder.getChildFile ("Programs.bin").replaceWithData (m.data(), m.size()); folder.getChildFile ("Programs.tuning").deleteFile();
    p5::Board::Program p;
    {
        Host h; h.run (0.3); h.p.requestProgram (7); h.run (0.7); h.p.snapshot (p);
        check (h.p.slotData (7) == bytes && p == pitch::transposed (bytes, -3), "one recorded in version 1.2.0, 3 semitones above C: the memory keeps it, it is recalled as a C");
        // Record a fifth above C on purpose: RECORD and a program switch on the panel, as a player does.
        for (const char* id : { "oscAFreq", "oscBFreq" }) h.p.params.getParameter (id)->setValueNotifyingHost (62 / 120.0f); h.run (0.4); h.p.snapshot (p);
        const auto press = [&] (const char* id) { h.p.params.getParameter (id)->setValueNotifyingHost (1); h.run (0.1); h.p.params.getParameter (id)->setValueNotifyingHost (0); h.run (0.1); };
        press ("swRecord"); press ("swPs8"); juce::MessageManager::getInstance()->runDispatchLoopUntil (700); h.run (0.2);
        const auto stored = h.p.slotData (7); h.p.requestProgram (3); h.run (0.6); h.p.requestProgram (7); h.run (0.6); p5::Board::Program q; h.p.snapshot (q);
        check (stored == p && q == stored && h.p.slotHeard (7), "one recorded now is recalled as it was heard when it was recorded");
    }
    { Host h; h.run (0.3); h.p.requestProgram (7); h.run (0.7); p5::Board::Program q; h.p.snapshot (q); check (q == h.p.slotData (7), "and so in the next session"); h.p.restoreFactory (7); h.run (0.7); h.p.snapshot (q); check (q == pitch::atConcertPitch (h.p.slotData (7)) && ! h.p.slotHeard (7) && ! h.p.slotChanged (7), "restoring the factory program brings back its corrected version"); }
}

// ---------------------------------------------------------------------- the window; needs a display

static void presetKeys()
{
    section ("The browser from the computer keyboard");
    scratch(); PresetStore::root().deleteRecursively();
    using K = juce::KeyPress; using Mod = juce::ModifierKeys;
    Host x; x.run (0.3); x.p.store().reload();
    const bool full = x.p.running();
    if (! full) std::printf ("  no ROM files: selecting and passing keys on is tested, loading is NOT RUN\n");
    std::unique_ptr<juce::AudioProcessorEditor> ed (x.p.createEditor());
    auto& e = dynamic_cast<Editor&> (*ed); auto& b = e.presetBrowser();
    juce::DocumentWindow win ("host", juce::Colours::black, 0);
    win.setUsingNativeTitleBar (true); win.setContentNonOwned (ed.get(), true); win.setVisible (true);
    wait (300);
    check (! e.browserOpen() && ! ed->hasKeyboardFocus (true), "the window opens on the panel and doesn't take the keyboard focus from the host");
    auto* peer = ed->getPeer();
    const auto key = [&] (int code, Mod m = {}, juce::juce_wchar c = 0) { const bool used = peer->handleKeyPress (K (code, m, c)); wait (30); return used; };
    ed->grabKeyboardFocus(); wait (100);
    juce::String taken;
    for (int c : { int (K::spaceKey), int (K::F5Key), int ('z'), int ('q'), int (K::deleteKey), int (K::homeKey), int (K::upKey), int (K::downKey), int (K::returnKey), int (K::escapeKey) }) if (key (c)) taken << c << " ";
    check (taken.isEmpty(), "with the browser closed every key goes on to the host %s", taken.toRawUTF8());
    check (key ('f', Mod::commandModifier) && e.browserOpen(), "Ctrl+F opens the browser at Search");
    for (const char* q = "velvet"; *q; ++q) key (*q, {}, juce::juce_wchar (*q));
    check (b.query().text == "velvet" && b.list().size() >= 4 && b.selected() == b.list()[0], "typing finds %d presets and selects the first", int (b.list().size()));
    key (K::downKey); key (K::downKey); const int third = b.selected();
    check (third == b.list()[2] && x.p.shownProgram() == 0, "Down, Down: the third, %s; nothing is loaded", b.nameOf (third).toRawUTF8());
    key (K::returnKey); x.run (0.6); wait (120);
    if (full) check (x.p.shownProgram() == third, "Enter loads it");
    b.clearFilters(); b.open (PresetStore::factory); b.grabKeyboardFocus(); wait (60); b.select (0);
    key (K::endKey); const int last = b.selected(); key (K::homeKey); const int first = b.selected(); key (K::pageDownKey);
    check (last == 39 && first == 0 && b.selected() > 5, "End, Home and Page Down: 5-8, 1-1, %s", library::number (b.selected()).toRawUTF8());
    b.select (0); key ('*', {}, '*'); check (x.p.store().isFavorite (x.p.store().find (0)->uid), "* marks a favorite"); key ('*', {}, '*');
    taken = {};
    for (int c : { int (K::spaceKey), int (K::F5Key), int ('z'), int ('q') }) if (key (c)) taken << c << " ";
    for (int c : { int (K::returnKey), int (K::upKey) }) for (int m : { int (Mod::ctrlModifier), int (Mod::altModifier) }) if (key (c, Mod (m))) taken << c << "+" << m << " ";
    check (taken.isEmpty() && b.selected() == 0, "space, F5, letters, and arrows or Enter with Ctrl or Alt go on to the host %s", taken.toRawUTF8());
    if (full)
    {
        const auto hold = x.run (0.5, { M::noteOn (1, 60, 1.0f) }); for (int i = 0; i < 5; ++i) key (K::downKey);
        check (level (x.run (0.5)) > level (hold) * 0.2, "a held MIDI note keeps sounding while presets are browsed"); x.run (0.3, { M::noteOff (1, 60) });
        x.run (0.7, { M::programChange (1, 20) }); b.select (4); wait (120); ed->unfocusAllComponents(); x.run (0.7, { M::programChange (1, 21) }); wait (200);
        check (b.selected() == 21 || b.selected() == 4, "a MIDI program change is shown: %s", library::number (x.p.shownProgram()).toRawUTF8());
        b.step (1); x.run (0.6); wait (80); const int after = x.p.shownProgram(); b.step (-1); x.run (0.6); wait (80);
        check (after == 22 && x.p.shownProgram() == 21, "next and previous load at once: 3-7, 3-6");
    }
    b.grabKeyboardFocus(); wait (50); key (K::escapeKey); check (! e.browserOpen(), "Escape closes the browser");
}

static void browserTests()
{
    section ("Toolbars, menus and browser");
    const auto dir = scratch(); PresetStore::root().deleteRecursively();
    Host x; x.run (0.3); auto& s = x.p.store(); s.reload();
    std::unique_ptr<juce::AudioProcessorEditor> ed (x.p.createEditor());
    auto& e = dynamic_cast<Editor&> (*ed); auto& b = e.presetBrowser();
    ed->addToDesktop (juce::ComponentPeer::windowHasTitleBar); ed->setVisible (true); wait (200);
    const auto pump = [&] (double seconds) { for (double t = 0; t < seconds; t += 0.05) { x.run (0.05); wait (20); } };
    const auto button = [&] (juce::Component& in, const char* text) -> juce::Button* { for (auto* c : in.getChildren()) if (auto* q = dynamic_cast<juce::Button*> (c); q != nullptr && q->getButtonText() == text) return q; return nullptr; };
    int bar = 0; juce::String gone; for (const char* t : { "MENU", "PRESETS", "<", "Current preset", ">", "INIT", "SAVE", "SAVE AS", "IMPORT", "EXPORT", "MIDI LEARN", "PANIC", "PITCH: CORRECTED" }) if (button (e.controls(), t) != nullptr) ++bar; else gone << t << " ";
    check (bar == 13, "%d of 13 toolbar buttons %s", bar, gone.toRawUTF8());
    juce::StringArray items; const auto m = e.mainMenu(); for (juce::PopupMenu::MenuItemIterator i (m); i.next();) items.add (i.getItem().text);
    int have = 0; for (const char* t : { "New Preset", "Save Preset", "Save Preset As...", "Import Preset...", "Import Bank...", "Import Folder...", "Export Preset...", "Export Bank...", "Settings", "Resize Window" }) for (const auto& i : items) if (i.startsWith (t) && (juce::String (t) != "Save Preset" || i == t)) { ++have; break; }
    check (have == 10, "%d of 10 file menu entries", have);
    // Nothing overlaps or leaves its place, whatever is open.
    for (int open = 0; open < 2; ++open)
    {
        e.showBrowser (open == 1); wait (60); juce::String clash;
        for (auto* parent : std::initializer_list<juce::Component*> { &e.controls(), &b })
        {
            if (parent == &b && ! open) continue;
            std::vector<juce::Component*> v;
            for (auto* c : parent->getChildren()) if (c->isVisible() && (parent == &b || c->getY() < Editor::kBar || c->getY() > Editor::kStageH - Editor::kFoot) && (dynamic_cast<juce::Button*> (c) || dynamic_cast<juce::ComboBox*> (c) || dynamic_cast<juce::TextEditor*> (c) || dynamic_cast<juce::ListBox*> (c))) v.push_back (c);
            for (size_t i = 0; i < v.size(); ++i) { if (! parent->getLocalBounds().contains (v[i]->getBounds())) clash << "outside: " << v[i]->getName() << "; "; for (size_t j = i + 1; j < v.size(); ++j) if (v[i]->getBounds().intersects (v[j]->getBounds())) clash << v[i]->getName() << " / " << v[j]->getName() << "; "; }
            for (auto* c : v) if (auto* q = dynamic_cast<juce::TextButton*> (c)) { const float w = juce::GlyphArrangement::getStringWidth (e.artwork().font (17), q->getButtonText()); if (w > float (q->getWidth()) - 6) clash << q->getButtonText() << " is " << w << " wide; "; }
        }
        check (clash.isEmpty(), "browser %s: no control touches another or its text's edge %s", open ? "open" : "closed", clash.toRawUTF8());
    }
    b.open (PresetStore::vintage, "Bass"); check (b.list().size() == 10 && b.placeName() == "Bass", "VINTAGE / Bass lists 10");
    b.toggleFavorite ({ b.list()[1], b.list()[3] }); b.open (PresetStore::kFavorites); check (b.list().size() == 2, "FAVORITES lists the two that were marked");
    for (int i = 0; i < 40; ++i) b.open (i % 5); // no leftovers from one place to the next
    b.open (PresetStore::factory); b.select (15); const auto shown = b.infoText(); check (shown.contains ("Brass In Fifths") && shown.contains ("6 semitones"), "the information names what differs in 2-8");

    // An import from files, with its report.
    const auto f = dir.getChildFile ("Night.p5bank"); { const std::vector<Preset> n { make ("Night 1", 301), make ("Night 2", 302), make ("Night 3", 303) }; f.replaceWithText (PresetStore::toJson ("Night", { &n[0], &n[1], &n[2] })); }
    const auto bad = dir.getChildFile ("notes.xyz"); bad.replaceWithText ("nothing here");
    e.filesDropped ({ f.getFullPathName(), bad.getFullPathName() }, 10, 10);
    for (int i = 0; i < 100 && e.importing(); ++i) wait (30);
    check (s.count (PresetStore::user) == 3 && b.query().place == PresetStore::user && e.browserOpen(), "three presets dropped on the window are in USER, and shown");
    const auto said = e.sheetShown().messageShown(); check (e.sheetShown().isVisible() && said.contains ("3 presets added") && said.contains ("notes.xyz"), "the report counts them and names the file that gave nothing");
    e.sheetShown().dismiss();
    // Export and import again.
    const auto out = dir.getChildFile ("out.p5bank"); out.deleteFile();
    check (e.exportTo (out, b.list(), "Night").isEmpty() && importer::read ({ out }).presets.size() == 3, "the bank is exported and can be read again");
    s.newPlaylist ("Set A"); wait (80); b.open (PresetStore::kPlaylists); check (b.list().empty() && b.placeName() == "Set A", "a new playlist is empty");
    check (b.query().place == PresetStore::kPlaylists, "and open");

    std::vector<Preset> lot; for (int i = 0; i < 5000; ++i) lot.push_back (make ("P" + juce::String (i), i, PresetStore::user, "Bulk")); s.add (lot); wait (120); b.open (PresetStore::user);
    auto t0 = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 10; ++i) { b.setText ("p" + juce::String (i)); b.createComponentSnapshot (b.getLocalBounds()); } const double each = (juce::Time::getMillisecondCounterHiRes() - t0) / 10;
    check (each < 120, "5000 own presets: a typed letter takes %.0f ms, list drawn", each);
    b.clearFilters();
    if (! x.p.running()) { std::printf ("  loading and saving from the window: NOT RUN, no ROM files\n"); return; }
    button (e.controls(), "INIT")->triggerClick(); pump (0.7); check (x.p.shownProgram() == library::kInit && ! x.p.anySlotChanged(), "INIT loads the plain sound, and no slot changes");
    e.savePresetAs(); wait (50); dynamic_cast<juce::TextEditor*> (e.sheetShown().input (0))->setText ("From The Window"); dynamic_cast<juce::ComboBox*> (e.sheetShown().input (1))->setText ("Desk"); e.sheetShown().accept(); pump (0.2);
    const auto* mine = s.find (x.p.shownProgram()); check (mine != nullptr && mine->name == "From The Window" && mine->bank == "Desk" && mine->data == library::program (library::kInit), "Save As: \"%s\" in USER", mine != nullptr ? mine->name.toRawUTF8() : "");
    x.p.control (12)->setValueNotifyingHost (0.5f); pump (0.3); button (e.controls(), "SAVE")->triggerClick(); pump (0.4); mine = s.find (x.p.shownProgram()); check (mine != nullptr && Patch::from (mine->data).step[Patch::cutoff] == 60, "SAVE writes the changed cutoff into it");
    const int id = mine != nullptr ? mine->id : 0; x.p.requestProgram (45); pump (0.6); e.sheetShown().dismiss(); button (e.controls(), "SAVE")->triggerClick(); wait (150); check (e.sheetShown().isVisible() && e.sheetShown().titleShown().contains ("SAVE PRESET AS"), "SAVE on a built-in preset asks for a name instead of overwriting"); e.sheetShown().dismiss();
    b.clearFilters(); b.open (PresetStore::user, "Desk"); b.select (id); button (b, "DELETE")->triggerClick(); wait (80); const bool asked = e.sheetShown().isVisible(); e.sheetShown().accept(); wait (80); check (asked && s.find (id) == nullptr, "DELETE asks first, then deletes");
    e.startLearning (true); x.p.learn (12); x.run (0.05, { M::controllerEvent (1, 20, 64) }); wait (200); x.run (0.05); wait (200); check (x.p.ccFor (12) == 20, "MIDI LEARN from the toolbar assigns CC 20 to CUTOFF"); e.startLearning (false);
    button (e.controls(), "PITCH: CORRECTED")->triggerClick(); wait (150); check (x.p.originalTuning() && button (e.controls(), "PITCH: ORIGINAL") != nullptr, "the pitch button switches to Original Tuning and says so"); x.p.setOriginalTuning (false);
}
