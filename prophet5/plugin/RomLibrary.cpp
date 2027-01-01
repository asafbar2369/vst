// SPDX-License-Identifier: AGPL-3.0-only
#include "RomLibrary.h"

juce::File RomLibrary::userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (P5_PRODUCT);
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
    a.add (F::getSpecialLocation (F::commonApplicationDataDirectory).getChildFile (P5_PRODUCT).getChildFile ("ROMs"));
    a.add (userFolder().getChildFile ("ROMs"));
    a.add (F::getSpecialLocation (F::userDocumentsDirectory).getChildFile (P5_PRODUCT).getChildFile ("ROMs"));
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

p5::RomCollection RomLibrary::find (juce::String* log)
{
    p5::RomCollection roms;
    for (const auto& f : searchFolders())
    {
        if (! (roms.complete() && roms.have[3])) scanFolder (f, roms);
        if (log != nullptr) *log << "  " << f.getFullPathName() << (f.isDirectory() ? "" : "  (no such folder)") << "\n";
    }
    return roms;
}
