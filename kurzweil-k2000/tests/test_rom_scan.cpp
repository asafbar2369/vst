// Recognizing ROM files in other forms.
#include "app/rom_scan.h"

#include "app/rom_id.h"
#include "check.h"
#include "k2_firmware.h"

namespace {

using Bytes = std::vector<uint8_t>;

Bytes interleaved(const Bytes& hi, const Bytes& lo) {
    Bytes v;
    for (size_t i = 0; i < hi.size(); ++i) v.push_back(hi[i]), v.push_back(lo[i]);
    return v;
}

std::pair<Bytes, Bytes> engine(const std::string& text) {  // halves of an image that starts well and says this
    Bytes hi(0x80000), lo(0x80000);
    const auto put = [&](size_t i, int v) { (i & 1 ? lo : hi)[i / 2] = uint8_t(v); };
    put(1, 0x02);             // stack $20000
    put(6, 0x04);             // start $400
    for (size_t i = 0; i < text.size(); ++i) put(0x5001 + i, text[i]);
    return {hi, lo};
}

}  // namespace

TEST(rom_scan_reads_the_version) {
    const auto version = [](const std::string& text) {
        const auto [hi, lo] = engine(text);
        const auto info = k2::app::engineInfo(hi, lo);
        CHECK(info.engine);
        return info.version;
    };
    CHECK(version("K2000 v3.87J") == "3.87J");
    CHECK(version("Version 3.54J (c)") == "3.54J");
    CHECK(version("V 3.87") == "3.87");
    CHECK(version("13.875 no version, 2.50") == "");
    CHECK(version("x3.14A then v3.01") == "3.01");
    const auto [hi, lo] = engine("v3.87J");
    CHECK(k2::app::engineInfo(hi, lo).janis());
    CHECK(!k2::app::engineInfo(lo, hi).engine);  // the halves the wrong way round
    CHECK(!k2::app::engineInfo(Bytes(0x80000), Bytes(0x80000)).engine && !k2::app::engineInfo(Bytes(0x80000, 0xFF), Bytes(0x80000, 0xFF)).engine);
    CHECK(!k2::app::engineInfo(hi, Bytes(5)).engine);
}

TEST(rom_scan_leaves_others_alone) {
    CHECK(k2::app::scanRom({}).empty() && k2::app::scanRom(Bytes(1000)).empty() && k2::app::scanRom(Bytes(0x80000, 0xFF)).empty());
    Bytes other(0x100000);
    uint32_t x = 1;
    for (uint8_t& b : other) b = uint8_t((x = x * 1664525 + 1013904223) >> 24);
    CHECK(k2::app::scanRom(other).empty());
}

TEST(rom_scan_all_forms) {  // as it is, bytes swapped, together with the other half, several in one file, read as a larger chip
    static const auto made = [](uint32_t seed) {
        Bytes v(0x20000);
        for (uint8_t& b : v) b = uint8_t((seed = seed * 1664525 + 1013904223) >> 24);
        return v;
    };
    static const Bytes known[4] = {made(1), made(2), made(3), made(4)};
    const auto names = [](const Bytes& file) {
        std::string all;
        for (const auto& r : k2::app::scanRom(file, [](const Bytes& b) -> const char* {
                 static const char* const name[] = {"a", "b", "c", "d"};
                 for (int i = 0; i < 4; ++i)
                     if (b == known[i]) return name[i];
                 return nullptr;
             })) {
            CHECK(r.data == known[r.name[0] - 'a']);
            all += r.name;
        }
        return all;
    };
    const auto swapped = [](Bytes v) {
        for (size_t i = 0; i < v.size(); i += 2) std::swap(v[i], v[i + 1]);
        return v;
    };
    const auto after = [](Bytes v, const Bytes& w) {
        v.insert(v.end(), w.begin(), w.end());
        return v;
    };
    CHECK(names(known[0]) == "a" && names(swapped(known[0])) == "a");
    CHECK(names(interleaved(known[0], known[1])) == "ab" && names(swapped(interleaved(known[0], known[1]))) == "ba");
    CHECK(names(after(known[2], known[3])) == "cd");
    CHECK(names(after(after(known[0], known[1]), after(known[2], swapped(known[3])))) == "abcd");
    CHECK(names(after(known[1], known[1])) == "b" && names(after(Bytes(0x20000, 0xFF), known[1])) == "b");
    CHECK(names(after(known[0], made(9))) == "a");
    Bytes changed = known[0];
    changed[100] ^= 1;  // one bit: not that ROM
    CHECK(names(changed).empty());
}
