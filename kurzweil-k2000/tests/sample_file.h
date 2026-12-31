#pragma once
// A K2000 file with a sound of its own, for the tests of sample RAM.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include "k2_firmware.h"

// NEWFILE.KRZ: a second of a sine as sample 200, on every key of keymap 200, played by program 200, a
// copy of the ROM's Default Program.
inline std::vector<uint8_t> sampleFile(int words = 40000, double period = 100) {
    using Bytes = std::vector<uint8_t>;
    const auto put = [](Bytes& b, std::initializer_list<int> v) { for (int x : v) b.push_back(uint8_t(x >> 8)), b.push_back(uint8_t(x)); };
    Bytes file{'P', 'R', 'A', 'M'};
    file.resize(32);
    file[19] = 0xD0;
    file[20] = 3;
    file[21] = 0x10;
    const auto object = [&](const Bytes& o) {
        const int size = int(o.size() + 4 + 3) & ~3;
        put(file, {-size >> 16, -size});
        file.insert(file.end(), o.begin(), o.end());
        file.resize(file.size() + size_t(size) - 4 - o.size());
    };
    const auto head = [&](int type, const char* name, int body) {  // type and ID, size, offset of the body, name
        Bytes o;
        const std::string n(name);
        const int field = int(n.size() + 2) / 2 * 2;
        put(o, {type << 10 | 200, 6 + field + body, 2 + field});
        for (size_t i = 0; i < size_t(field); ++i) o.push_back(i < n.size() ? uint8_t(n[i]) : 0);
        return o;
    };
    const auto finish = [&] {
        file.resize(file.size() + 4);
        for (int i = 0; i < 4; ++i) file[size_t(4 + i)] = uint8_t(file.size() >> (24 - 8 * i));
        for (int i = 0; i < words; ++i) put(file, {int(std::lround(12000 * std::sin(i * 6.283185307179586 / period)))});
        return file;
    };
    const int last = words - 1;
    Bytes o = head(38, "TESTSINE", 68);
    put(o, {1, 0, 8, 0, 0, 0, 0x4570, 0, 0x1B74, 0, 0, 0, 0, 0, 0, 0, last >> 16, last, 8, 18, 0, 0x5795, -1, 1, 0, 0, -0x640, 0, -1, 1, 0, 0, -0x640, 0});
    object(o);
    o = head(37, "TESTMAP", 156);
    put(o, {200, 1, 0, 100, 127, 1, 16, 14, 12, 10, 8, 6, 4, 2});
    for (int i = 0; i < 64; ++i) put(o, {0x0101});
    object(o);
    const k2::Roms roms = loadRoms(K2_ROM_DIR);
    Bytes setup;
    for (size_t i = 0; i < roms.setupHi.size(); ++i) setup.push_back(roms.setupHi[i]), setup.push_back(roms.setupLo[i]);
    const std::string name = "Default Program";
    if (setup.empty()) {  // without the setup ROM: a plain program instead
        const auto p = vast::with(vast::plainEnvelope(kv::prog::newProgram(200, name)), 0, "keymap", "keymap", 200);
        const Bytes body = p->body();
        o = head(36, name.c_str(), int(body.size()));
        o.insert(o.end(), body.begin(), body.end());
        object(o);
        return finish();
    }
    const auto at = std::search(setup.begin(), setup.end(), name.begin(), name.end()) - 6;
    o.assign(at, at + (at[2] << 8 | at[3]));
    o[1] = 200;
    const Bytes keymapPage{0x40, 0x7F, 0, 0, 0x2B};
    std::search(o.begin(), o.end(), keymapPage.begin(), keymapPage.end())[13] = 200;
    object(o);
    return finish();
}
