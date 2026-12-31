#include "RomFolder.h"

#include "app/rom_id.h"
#include "app/rom_scan.h"

namespace {

constexpr juce::int64 kMost = 0x1000000;  // 16 MB: all sample ROMs in one file
constexpr int kMostInZip = 200;

using Bytes = RomFolder::Bytes;

Bytes read(juce::InputStream& in) {
    juce::MemoryBlock data;
    in.readIntoMemoryBlock(data, juce::pointer_sized_int(kMost + 1));  // a wrong size in a .zip's list must not fill the memory
    const auto* p = static_cast<const uint8_t*>(data.getData());
    return {p, p + data.getSize()};
}

bool possible(juce::int64 size) { return size >= 1024 && size <= kMost && juce::isPowerOfTwo(size); }

}  // namespace

RomFolder RomFolder::scan(const juce::File& folder) {
    RomFolder r;
    if (!folder.isDirectory()) return r;
    std::map<size_t, Bytes> hi, lo;  // of su, which comes in two sizes
    std::map<size_t, juce::String> hiFrom, loFrom;
    std::vector<Bytes> engines;  // files of an engine ROM's size that are none of ours
    const auto add = [&](Bytes data, const juce::String& file) {
        auto roms = k2::app::scanRom(data);
        if (roms.empty() && data.size() == 0x100000) {  // perhaps both halves of another engine ROM
            Bytes even, odd;
            for (size_t i = 0; i < data.size(); i += 2) even.push_back(data[i]), odd.push_back(data[i + 1]);
            engines.push_back(std::move(even));
            engines.push_back(std::move(odd));
        } else if (roms.empty() && data.size() == 0x80000) {
            engines.push_back(std::move(data));
        }
        for (auto& rom : roms) {
            const juce::String n(rom.name), how = file + (rom.how.empty() ? juce::String() : " (" + juce::String(rom.how) + ")");
            if (n == "su_hi" || n == "su_lo") {
                const auto size = rom.data.size();
                (n == "su_hi" ? hiFrom : loFrom).emplace(size, how);
                (n == "su_hi" ? hi : lo).emplace(size, std::move(rom.data));
            } else {
                r.from.emplace(n, how);
                r.found.emplace(n, std::move(rom.data));
            }
        }
    };
    auto files = folder.findChildFiles(juce::File::findFiles, false);
    for (const auto& below : folder.findChildFiles(juce::File::findDirectories, false))
        files.addArray(below.findChildFiles(juce::File::findFiles, false));
    files.sort();
    for (const auto& f : files) {
        if (f.hasFileExtension("zip")) {
            juce::ZipFile zip(f);
            for (int i = 0; i < juce::jmin(zip.getNumEntries(), kMostInZip); ++i) {
                const auto* entry = zip.getEntry(i);
                if (!entry || !possible(entry->uncompressedSize)) continue;
                if (const std::unique_ptr<juce::InputStream> in(zip.createStreamForEntry(i)); in) add(read(*in), f.getFileName() + ": " + entry->filename);
            }
        } else if (possible(f.getSize())) {
            juce::FileInputStream in(f);
            if (in.openedOk()) add(read(in), f.getFileName());
        }
    }
    if (const auto size = k2::app::setupPair(hi, lo)) {
        r.found.emplace("su_hi", std::move(hi[size]));
        r.found.emplace("su_lo", std::move(lo[size]));
        r.from.emplace("su_hi", hiFrom[size]);
        r.from.emplace("su_lo", loFrom[size]);
    } else if (!hi.empty()) {  // one half, so that the other one is asked for
        r.found.emplace("su_hi", std::move(hi.begin()->second));
        r.from.emplace("su_hi", hiFrom.begin()->second);
    } else if (!lo.empty()) {
        r.found.emplace("su_lo", std::move(lo.begin()->second));
        r.from.emplace("su_lo", loFrom.begin()->second);
    }
    if (engines.size() <= 16)
        for (const auto& a : engines)
            for (const auto& b : engines)
                if (const auto info = &a == &b ? k2::app::EngineInfo{} : k2::app::engineInfo(a, b); !info.version.empty())
                    r.others.addIfNotAlreadyThere("v" + juce::String(info.version));
    return r;
}

juce::String RomFolder::hint() const {
    if (others.isEmpty()) return {};
    juce::String s = ". Found an engine ROM of OS " + others.joinIntoString(", ") + ", which can't be used";
    for (const auto& v : others)
        if (v.endsWith("J")) return s + ": the J versions are for the K2000's other engine board (Janis), and this emulates the first one (Calvin)";
    return s;
}
