#include "app/rom_scan.h"

#include <algorithm>
#include <utility>

namespace k2::app {

namespace {

using Bytes = std::vector<uint8_t>;

constexpr size_t kLeast = 1024, kMost = 0x1000000;

bool isPowerOfTwo(size_t n) { return n && !(n & (n - 1)); }

Bytes swapped(Bytes v) {
    for (size_t i = 0; i + 1 < v.size(); i += 2) std::swap(v[i], v[i + 1]);
    return v;
}

bool known(Bytes data, const std::string& how, std::vector<ScannedRom>& out, RomNamer namer) {
    if (data.size() > 0x200000 && !isPowerOfTwo(data.size())) return false;
    std::string also;
    const char* name = namer(data);
    while (!name && halveDump(data)) {
        name = namer(data);
        also = "read as a larger chip";
    }
    if (!name) return false;
    out.push_back({name, std::move(data), how.empty() || also.empty() ? how + also : how + ", " + also});
    return true;
}

// A file that is several ROMs one after the other.
void split(const Bytes& data, std::vector<ScannedRom>& out, RomNamer namer) {
    if (data.size() < 2 * kLeast || data.size() % 2) return;
    const auto middle = data.begin() + std::ptrdiff_t(data.size() / 2);
    for (const Bytes& part : {Bytes(data.begin(), middle), Bytes(middle, data.end())})
        if (!known(part, "from a file with several ROMs", out, namer) && !known(swapped(part), "from a file with several ROMs, bytes swapped", out, namer)) split(part, out, namer);
}

bool digit(uint8_t c) { return c >= '0' && c <= '9'; }

}  // namespace

std::vector<ScannedRom> scanRom(const Bytes& file, RomNamer namer) {
    std::vector<ScannedRom> out;
    if (file.size() < kLeast || file.size() > kMost || !isPowerOfTwo(file.size())) return out;
    if (known(file, "", out, namer) || known(swapped(file), "bytes swapped", out, namer)) return out;
    Bytes even(file.size() / 2), odd(file.size() / 2);
    for (size_t i = 0; i < even.size(); ++i) even[i] = file[2 * i], odd[i] = file[2 * i + 1];
    known(even, "from a file with both halves", out, namer);
    known(odd, "from a file with both halves", out, namer);
    if (out.empty()) split(file, out, namer);
    return out;
}

EngineInfo engineInfo(const Bytes& hi, const Bytes& lo) {
    EngineInfo info;
    if (hi.size() != 0x80000 || lo.size() != hi.size()) return info;
    const auto at = [&](size_t i) { return i & 1 ? lo[i / 2] : hi[i / 2]; };
    const auto word = [&](size_t i) { return uint32_t(at(i)) << 24 | uint32_t(at(i + 1)) << 16 | uint32_t(at(i + 2)) << 8 | at(i + 3); };
    // The stack below 1 MB or in the RAM at $100000, and the start inside the ROM, both even.
    const uint32_t stack = word(0), start = word(4);
    info.engine = stack && !(stack & 1) && stack < 0x200000 && start >= 0x400 && start < 0x100000 && !(start & 1) && start != stack;
    if (!info.engine) return info;
    // "3.87J": a digit, a point, two digits, and perhaps a letter; not in the middle of a longer number.
    std::vector<std::pair<std::string, int>> seen;
    for (size_t i = 1; i + 6 < 2 * hi.size(); ++i) {
        if (at(i) < '1' || at(i) > '3' || at(i + 1) != '.' || !digit(at(i + 2)) || !digit(at(i + 3)) || digit(at(i + 4)) || digit(at(i - 1))) continue;
        const bool marked = at(i - 1) == 'v' || at(i - 1) == 'V' || (i > 1 && at(i - 1) == ' ' && (at(i - 2) | 32) == 'v');
        const char letter = char(at(i + 4));
        std::string v{char(at(i)), '.', char(at(i + 2)), char(at(i + 3))};
        if (letter >= 'A' && letter <= 'Z' && !(at(i + 5) >= 'A' && at(i + 5) <= 'Z') && !(at(i + 5) >= 'a' && at(i + 5) <= 'z')) v += letter;
        const int worth = marked ? 2 : v.size() == 5 ? 1 : 0;
        if (worth) seen.emplace_back(v, worth);
    }
    int best = 0;
    for (const auto& [v, worth] : seen)
        if (worth > best) best = worth, info.version = v;
    return info;
}

}  // namespace k2::app
