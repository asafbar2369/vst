// SPDX-License-Identifier: AGPL-3.0-only
#include "ProgramFile.h"
#include "PresetStore.h"
#include "RomLibrary.h"

namespace {
juce::File file (const char* name) { return RomLibrary::userFolder().getChildFile (name); }

// Nobody else between reading and writing: no other process, and no other thread of this one.
struct Alone
{
    explicit Alone (int waitMs) : held (lock.enter (waitMs)) {}
    static juce::CriticalSection& here() { static juce::CriticalSection c; return c; }
    const juce::ScopedLock thread { here() };
    juce::InterProcessLock lock { "Prophet-5 programs " + juce::String::toHexString (RomLibrary::userFolder().getFullPathName().hashCode64()) };
    const bool held;
};

constexpr char kMagic[9] = "P5SAVE01";
constexpr size_t kSize = 8 + 0x400 + 8 + 8;     // magic, programs, mask, check sum

uint64_t sum (const uint8_t* d, size_t n) { uint64_t h = 14695981039346656037ull; while (n-- > 0) h = (h ^ *d++) * 1099511628211ull; return h; }
void put (uint8_t* d, uint64_t v) { for (int i = 0; i < 8; ++i) d[i] = uint8_t (v >> 8 * i); }
uint64_t get (const uint8_t* d)   { uint64_t v = 0; for (int i = 0; i < 8; ++i) v |= uint64_t (d[i]) << 8 * i; return v; }

// The two files as they should be; the last step of a save, also of one that somebody else began.
bool finish (const ProgramFile::Bank& b)
{
    const auto mask = juce::String::toHexString (juce::int64 (b.heard));
    return PresetStore::writeWhole (file ("Programs.bin"), b.data.data(), b.data.size())
        && PresetStore::writeWhole (file ("Programs.tuning"), mask.toRawUTF8(), mask.getNumBytesAsUTF8())
        && file ("Programs.save").deleteFile();
}

ProgramFile::State load (ProgramFile::Bank& b, bool alone)
{
    ProgramFile::Bank x;
    juce::MemoryBlock m;
    if (const auto f = file ("Programs.save"); f.existsAsFile())
    {
        if (! PresetStore::readWhole (f, m)) { if (f.existsAsFile()) return ProgramFile::unreadable; }
        else if (const auto* d = static_cast<const uint8_t*> (m.getData()); m.getSize() == kSize && std::memcmp (d, kMagic, 8) == 0 && get (d + kSize - 8) == sum (d, kSize - 8))
        {
            std::copy_n (d + 8, x.data.size(), x.data.begin());
            x.heard = get (d + 8 + x.data.size());
            if (alone) finish (x);              // if that fails the file stays, and is what counts
            b = x;
            return ProgramFile::good;
        }
        else if (alone) f.deleteFile();         // never complete: the save did not happen
    }
    const auto bin = file ("Programs.bin"), tuning = file ("Programs.tuning");
    if (! bin.existsAsFile()) return ProgramFile::none;
    m.reset();
    if (! PresetStore::readWhole (bin, m)) return bin.existsAsFile() ? ProgramFile::unreadable : ProgramFile::none;
    if (m.getSize() != x.data.size()) return ProgramFile::damaged;
    std::memcpy (x.data.data(), m.getData(), x.data.size());
    m.reset();
    if (tuning.existsAsFile())
    {
        if (! PresetStore::readWhole (tuning, m)) return ProgramFile::unreadable;
        x.heard = uint64_t (m.toString().getHexValue64()) & ProgramFile::kAllSlots;
    }
    b = x;
    return ProgramFile::good;
}
}

void ProgramFile::Bank::take (const Bank& from, uint64_t slots)
{
    for (size_t p = 0; p < 40; ++p)
        if (slots >> p & 1) std::copy_n (from.data.begin() + long (p) * 24, 24, data.begin() + long (p) * 24);
    if (slots & kRest) std::copy (from.data.begin() + 960, from.data.end(), data.begin() + 960);
    slots &= kAllSlots;
    heard = (heard & ~slots) | (from.heard & slots);
}

ProgramFile::State ProgramFile::read (Bank& b)
{
    const Alone alone (2000);
    return load (b, alone.held);
}

juce::String ProgramFile::merge (const Bank& mine, uint64_t slots, const Bank& start, int waitMs)
{
    const auto folder = RomLibrary::userFolder();
    folder.createDirectory();
    const Alone alone (waitMs);
    if (! alone.held) return "Another instance is saving programs at the moment.";
    Bank b = start;
    const auto state = load (b, true);
    if (state == unreadable) return "Your stored programs in " + folder.getFullPathName() + " can't be read at the moment, so nothing was written.";
    if (state == damaged && ! file ("Programs.bin").moveFileTo (folder.getNonexistentChildFile ("Programs kept", ".bin")))
        return folder.getChildFile ("Programs.bin").getFullPathName() + " is damaged and can't be set aside.";
    const Bank before = b;
    b.take (mine, slots);
    if (state == good && b.data == before.data && b.heard == before.heard) return {};
    std::array<uint8_t, kSize> d;
    std::memcpy (d.data(), kMagic, 8);
    std::copy (b.data.begin(), b.data.end(), d.begin() + 8);
    put (d.data() + 8 + b.data.size(), b.heard);
    put (d.data() + kSize - 8, sum (d.data(), kSize - 8));
    if (! PresetStore::writeWhole (file ("Programs.save"), d.data(), d.size())) return "Can't write to " + folder.getFullPathName() + ".";
    finish (b);                                 // or whoever reads next does it
    return {};
}
