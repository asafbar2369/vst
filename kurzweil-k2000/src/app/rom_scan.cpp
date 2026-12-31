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

}  // namespace k2::app
