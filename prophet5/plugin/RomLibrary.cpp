// SPDX-License-Identifier: AGPL-3.0-only
#include "RomLibrary.h"

static constexpr const char* kFolder = "Prophet-5 Rev 3.0"; // programs, settings and ROMs

juce::File RomLibrary::userFolder()
{
    // Tests point P5_DATA_DIR at a temporary folder, so that they can't touch anybody's programs.
    static const juce::File folder = []
    {
        if (const auto own = juce::SystemStats::getEnvironmentVariable ("P5_DATA_DIR", {}); own.isNotEmpty()) return juce::File (own);
        const auto data = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
        const auto now = data.getChildFile (kFolder), before = data.getChildFile ("P5 Rev 3"); // up to version 1.1.0
        if (! now.exists() && before.isDirectory()) before.copyDirectoryTo (now);              // the old folder stays as it is
        return now;
    }();
    return folder;
}

juce::Array<juce::File> RomLibrary::searchFolders()
{
    using F = juce::File;
    juce::Array<F> a;
    const auto module = F::getSpecialLocation (F::currentExecutableFile);
    a.add (module.getSiblingFile ("ROMs"));
    // ...P5.vst3/Contents/x86_64-win/P5.vst3: the bundle's Resources, and a ROMs folder beside the bundle
    const auto contents = module.getParentDirectory().getParentDirectory();
    if (contents.getFileName() == "Contents")
    {
        a.add (contents.getChildFile ("Resources").getChildFile ("ROMs"));
        a.add (contents.getParentDirectory().getSiblingFile ("ROMs"));
    }
    a.add (F::getSpecialLocation (F::commonApplicationDataDirectory).getChildFile (kFolder).getChildFile ("ROMs"));
    a.add (F::getSpecialLocation (F::commonApplicationDataDirectory).getChildFile ("P5 Rev 3").getChildFile ("ROMs"));
    a.add (userFolder().getChildFile ("ROMs"));
    a.add (F::getSpecialLocation (F::userDocumentsDirectory).getChildFile (kFolder).getChildFile ("ROMs"));
    return a;
}

void RomLibrary::scanFolder (const juce::File& folder, p5::RomCollection& roms)
{
    if (! folder.isDirectory()) return;
    int seen = 0;
    for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*", juce::File::findFiles))
    {
        if (++seen > 200) return;
        const auto f = entry.getFile();
        const auto size = f.getSize();
        if (size == 1024 || size == 3072)
        {
            juce::MemoryBlock m;
            if (f.loadFileAsData (m)) roms.offer (static_cast<const uint8_t*> (m.getData()), m.getSize());
        }
        else if (f.hasFileExtension ("zip") && size < 4 * 1024 * 1024)
        {
            juce::ZipFile zip (f);
            for (int i = 0; i < juce::jmin (64, zip.getNumEntries()); ++i)
            {
                const auto* e = zip.getEntry (i);
                if (e == nullptr || (e->uncompressedSize != 1024 && e->uncompressedSize != 3072)) continue;
                if (std::unique_ptr<juce::InputStream> in { zip.createStreamForEntry (i) })
                {
                    juce::MemoryBlock m;
                    in->readIntoMemoryBlock (m, 4096);
                    roms.offer (static_cast<const uint8_t*> (m.getData()), m.getSize());
                }
            }
        }
    }
}

// A private build carries the owner's ROM files behind the end of the program file:
// 1024-byte parts, then "P5R3-ROM-SET" and their total length (32 bits, little endian).
bool RomLibrary::embedded (p5::RomCollection& roms)
{
    constexpr int kTrailer = 16;
    juce::FileInputStream in (juce::File::getSpecialLocation (juce::File::currentExecutableFile));
    if (! in.openedOk() || in.getTotalLength() < kTrailer) return false;
    char t[12];
    in.setPosition (in.getTotalLength() - kTrailer);
    if (in.read (t, 12) != 12 || std::memcmp (t, "P5R3-ROM-SET", 12) != 0) return false;
    const int size = in.readInt();
    if (size <= 0 || size > 4096 || size % 1024 != 0 || in.getTotalLength() < kTrailer + size) return false;
    in.setPosition (in.getTotalLength() - kTrailer - size);
    for (int i = 0; i < size; i += 1024)
    {
        uint8_t part[1024];
        if (in.read (part, 1024) != 1024) return false;
        roms.offer (part, 1024); // checked like any other file
    }
    return roms.complete();
}

p5::RomCollection RomLibrary::find (juce::String* log)
{
    p5::RomCollection roms;
    const bool own = embedded (roms);
    if (log != nullptr) *log << "  " << (own ? "inside this program" : "inside this program  (none: a build without ROM files)") << "\n";
    for (const auto& f : searchFolders())
    {
        if (! (roms.complete() && roms.have[3])) scanFolder (f, roms);
        if (log != nullptr) *log << "  " << f.getFullPathName() << (f.isDirectory() ? "" : "  (no such folder)") << "\n";
    }
    return roms;
}
