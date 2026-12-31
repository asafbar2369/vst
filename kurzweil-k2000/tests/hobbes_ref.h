#pragma once
// Reads data/hobbes_ref.txt and fx_ref.txt (made by decode/hobbes_ref.py and fx_ref.py) and repeats its inputs and hashes.
#include <fstream>
#include <string>
#include <vector>

#include "k2_firmware.h"

struct RefCase {
    std::string kind;
    uint32_t a, b, code;
    uint64_t hash;
};

inline std::vector<RefCase> refCases(const std::string& kind, const std::string& file = "hobbes_ref.txt") {
    std::ifstream f(ENS_TEST_DATA_DIR "/" + file);
    std::vector<RefCase> out;
    for (RefCase c; f >> c.kind >> std::hex >> c.a >> c.b >> c.code >> c.hash;)
        if (c.kind == kind) out.push_back(c);
    return out;
}

struct Draws {
    uint32_t s = 1;
    int32_t next() { return int32_t(s = s * 1103515245u + 12345u); }
};

struct Fnv {
    uint64_t h = 0xcbf29ce484222325u;
    void add(int64_t v) {
        for (int i = 0; i < 8; ++i) h = (h ^ (uint64_t(v) >> 8 * i & 0xFF)) * 0x100000001b3u;
    }
};

// The ROMs for a chip test; false (and "skip") without any.
inline bool haveRoms(k2::Roms& roms) {
    roms = loadRoms(K2_ROM_DIR);
    if (roms.engHi.size() == 0x80000 && roms.engLo.size() == 0x80000) return true;
    SKIP("no engine ROM in %s", K2_ROM_DIR);
    return false;
}
