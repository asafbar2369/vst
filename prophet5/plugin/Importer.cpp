// SPDX-License-Identifier: AGPL-3.0-only
#include "Importer.h"
#include "../engine/Engine.h"
#include "Tuning.h"
#include <juce_data_structures/juce_data_structures.h>

using juce::String;
using juce::StringArray;

namespace importer {

const char* const kPatterns = "*.p5preset;*.p5bank;*.bin;*.vstpreset;*.zip";

namespace {

constexpr size_t kMaxFile = size_t (512) << 20, kMaxEntry = size_t (64) << 20;
constexpr int kMaxEntries = 20000;

// Kept apart from the data, so that Original Tuning plays them as they came.
void concertPitch (Preset& p)
{
    const auto r = pitch::find (Patch::from (p.data));
    p.transpose = r.shift;
    p.transposeCents = std::round (r.cents * 10) / 10;
}

struct Context { Result& out; String file, bank; int depth = 0; };

bool nativeState (const uint8_t* d, size_t size, const Context& c, const String& name)
{
    // The plugin's own state, as a host keeps it in a .vstpreset.
    const auto t = juce::ValueTree::readFromData (d, size);
    if (! t.hasType ("P5")) return false;
    Preset p;
    p.folder = PresetStore::user; p.bank = "Imported"; p.name = name; p.source = c.file;
    if (const auto* lent = t["presetData"].getBinaryData(); lent != nullptr && lent->getSize() == 24)
    {
        std::memcpy (p.data.data(), lent->getData(), 24);
        if (t["preset"].toString().isNotEmpty()) p.name = t["preset"].toString();
        p.filterCv = juce::jlimit (-2.0, 2.0, double (t["presetFilterCv"]));
        p.tuneCents = juce::jlimit (-100.0, 100.0, double (t["presetTuneCents"]));
    }
    else
    {
        const auto* m = t["machine"].getBinaryData();
        if (m == nullptr || m->getSize() != sizeof (p5::Engine::Saved)) { c.out.problems.add (c.file + ": saved without a running instrument, it holds no program"); return true; }
        p5::Engine::Saved s;
        std::memcpy (&s, m->getData(), sizeof s);
        const size_t slot = std::min<size_t> (s.board.ram[0x90], 4) * 8 + (s.board.ram[0x91] & 7);
        std::copy_n (s.board.nvram.begin() + long (slot) * 24, 24, p.data.begin());
        if (! (uint64_t (juce::int64 (t["slotsAsHeard"])) >> slot & 1)) concertPitch (p);
    }
    c.out.presets.push_back (std::move (p));
    return true;
}

void readBytes (const uint8_t* d, size_t size, Context c, const String& name);

bool readZip (const uint8_t* d, size_t size, const Context& c)
{
    juce::MemoryInputStream in (d, size, false);
    juce::ZipFile zip (in);
    const int n = zip.getNumEntries();
    if (n == 0) return false;
    if (n > kMaxEntries) { c.out.problems.add (c.file + ": more than " + String (kMaxEntries) + " entries"); return true; }
    size_t total = 0;
    for (int i = 0; i < n; ++i)
    {
        const auto* e = zip.getEntry (i);
        if (e == nullptr || e->filename.endsWithChar ('/') || e->uncompressedSize <= 0) continue;
        const auto path = StringArray::fromTokens (e->filename.replaceCharacter ('\\', '/'), "/", "");
        const auto leaf = path[path.size() - 1];
        if (leaf.startsWithChar ('.') || path[0] == "__MACOSX") continue;
        const auto ext = leaf.fromLastOccurrenceOf (".", false, false).toLowerCase();
        if (leaf.containsChar ('.') && StringArray { "png", "jpg", "jpeg", "gif", "xml", "txt", "md", "pdf", "json", "csv", "wav", "aif", "aiff", "ogg", "flac", "html" }.contains (ext)) continue;
        total += size_t (e->uncompressedSize);
        if (size_t (e->uncompressedSize) > kMaxEntry || total > kMaxFile * 2) { c.out.problems.add (c.file + ": " + leaf + " is too large"); continue; }
        std::unique_ptr<juce::InputStream> s (zip.createStreamForEntry (i));
        juce::MemoryBlock m;
        if (s != nullptr) s->readIntoMemoryBlock (m, juce::pointer_sized_int (e->uncompressedSize));
        if (m.getSize() != size_t (e->uncompressedSize)) { c.out.problems.add (c.file + ": " + leaf + " can't be unpacked (damaged or protected)"); continue; }
        Context inner = c;
        ++inner.depth;
        inner.file = c.file + "/" + leaf;
        if (path.size() >= 2) inner.bank = path[path.size() - 2];
        readBytes (static_cast<const uint8_t*> (m.getData()), m.getSize(), inner, leaf);
    }
    return true;
}

// .vstpreset (Steinberg's documented layout): "VST3", version, 32 characters of class ID, offset of the list
// of chunks; the list: "List", count, and for each chunk its ID, offset and size. All little endian.
bool readVstPreset (const uint8_t* d, size_t size, const Context& c, const String& name)
{
    const auto i32 = [d] (size_t at) { return size_t (juce::ByteOrder::littleEndianInt (d + at)); };
    const auto i64 = [d] (size_t at) { return size_t (juce::ByteOrder::littleEndianInt64 (d + at)); };
    if (size < 48 || std::memcmp (d, "VST3", 4) != 0) return false;
    const size_t list = i64 (40);
    if (list > size || size - list < 8 || std::memcmp (d + list, "List", 4) != 0) { c.out.problems.add (c.file + ": damaged .vstpreset file"); return true; }
    const size_t n = std::min<size_t> (i32 (list + 4), 64), before = c.out.presets.size() + size_t (c.out.problems.size());
    for (size_t i = 0; i < n && list + 8 + (i + 1) * 20 <= size; ++i)
    {
        const size_t e = list + 8 + i * 20, from = i64 (e + 4), len = i64 (e + 12);
        if (std::memcmp (d + e, "Comp", 4) != 0 || from > size || len > size - from) continue;
        if (nativeState (d + from, len, c, name)) return true;
    }
    if (c.out.presets.size() + size_t (c.out.problems.size()) == before) c.out.problems.add (c.file + ": a VST3 preset of another plugin");
    return true;
}

void readBytes (const uint8_t* d, size_t size, Context c, const String& name)
{
    const auto clean = name.upToLastOccurrenceOf (".", false, false).isNotEmpty() && c.depth == 0 ? name.upToLastOccurrenceOf (".", false, false) : name;
    if (c.depth > 3) return;
    if (size > 4 && std::memcmp (d, "PK\3\4", 4) == 0)
    {
        const bool locked = size > 8 && (d[6] & 1) != 0;
        if (locked) { c.out.problems.add (c.file + ": encrypted. It is left alone"); return; }
        if (readZip (d, size, c)) return;
    }
    if (readVstPreset (d, size, c, clean)) return;
    if (size == 1024 && c.depth == 0)
    {
        for (int i = 0; i < 40; ++i)
        {
            Preset p; p.folder = PresetStore::user; p.bank = clean; p.name = library::number (i); p.source = c.file;
            std::copy_n (d + i * 24, 24, p.data.begin());
            concertPitch (p);
            c.out.presets.push_back (std::move (p));
        }
        return;
    }
    if (size > 2 && (d[0] == '{' || (d[0] == 0xef && size > 4 && d[3] == '{')))
    {
        String bank; std::vector<Preset> in;
        if (PresetStore::fromJson (String::fromUTF8 (reinterpret_cast<const char*> (d), int (size)), bank, in))
        {
            for (auto& p : in) { p.folder = PresetStore::user; if (p.bank.isEmpty()) p.bank = c.bank.isNotEmpty() ? c.bank : clean; c.out.presets.push_back (std::move (p)); }
            if (in.empty()) c.out.problems.add (c.file + ": no presets in it");
            return;
        }
    }
    c.out.problems.add (c.file + ": not a preset or bank of this instrument");
}

} // namespace

Result readData (const void* data, size_t size, const String& fileName)
{
    Result r;
    r.files = 1;
    readBytes (static_cast<const uint8_t*> (data), size, { r, fileName, {} }, fileName);
    return r;
}

Result read (const juce::Array<juce::File>& chosen, std::function<void (float)> progress, const std::atomic<bool>* cancel)
{
    Result r;
    juce::Array<std::pair<juce::File, String>> files; // with the folder's name as the bank
    for (const auto& f : chosen)
    {
        if (! f.isDirectory()) { files.add ({ f, {} }); continue; }
        for (const auto& x : f.findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles, true))
            if (! x.hasFileExtension ("png;jpg;jpeg;xml;txt;md;pdf;wav;db;db3;ini")) files.add ({ x, x.getParentDirectory().getFileName() });
    }
    for (int i = 0; i < files.size(); ++i)
    {
        if (cancel != nullptr && cancel->load()) { r.problems.add ("Stopped after " + String (i) + " of " + String (files.size()) + " files"); break; }
        if (progress) progress (float (i) / float (files.size()));
        const auto& [f, bank] = files.getReference (i);
        ++r.files;
        juce::MemoryBlock m;
        if (f.getSize() > juce::int64 (kMaxFile)) { r.problems.add (f.getFileName() + ": too large"); continue; }
        if (! f.loadFileAsData (m) || m.getSize() == 0) { r.problems.add (f.getFileName() + ": can't be read"); continue; }
        readBytes (static_cast<const uint8_t*> (m.getData()), m.getSize(), { r, f.getFileName(), bank }, f.getFileName());
    }
    return r;
}

} // namespace importer
