#include "app/rom_id.h"

#include <algorithm>

namespace k2::app {

const char* romName(const std::vector<uint8_t>& file) {
    static const struct {
        const char* name;
        size_t size;
        uint64_t hash;  // FNV-1a
    } known[] = {
        {"eng_hi", 0x80000, 0x825615BBF620FFB7u},
        {"eng_lo", 0x80000, 0x4F9ECFA6E43C46C5u},
        {"eng387_hi", 0x80000, 0xFA1F1AB7CB24FAB8u},
        {"eng387_lo", 0x80000, 0xD637CD2A662A62D3u},
        // Setup ROMs: v1.2TS (base programs), v1.0 (Orchestral), v6.0 (other base programs), K2VX v5.00 (Contemporary and Orchestral)
        {"su_hi", 0x20000, 0x36B8C74E720C1D6Eu},
        {"su_lo", 0x20000, 0x86087D19DC1C99B5u},
        // "K2000 + ROM": v1.2TS plus the 600-999 of K2VX v5.00 (tools/build_k2000_plus_rom.py)
        {"su_hi", 0x80000, 0xC2198F143ED8B581u},
        {"su_lo", 0x80000, 0xD36765479576CDB4u},
        {"su1_hi", 0x40000, 0x617C53099D03C771u},
        {"su1_lo", 0x40000, 0x864B9FE8C0C72D38u},
        {"su6_hi", 0x40000, 0x53D1159EE3F2C3F4u},
        {"su6_lo", 0x40000, 0xBF5907DBB11376A8u},
        {"suvx_hi", 0x80000, 0x4D2419E8DC96E93Eu},
        {"suvx_lo", 0x80000, 0x584F49A3A09B1F26u},
        {"lcd_font", 0x400, 0xD6892BF6D227E4D1u},
        {"pcm1h", 0x100000, 0x7EA011B6A3952A8Fu},
        {"pcm1l", 0x100000, 0xC78E8224560284DFu},
        {"pcm2h", 0x100000, 0x1AB5AE09A7A79A3Du},
        {"pcm2l", 0x100000, 0xC123D272068EE01Cu},
        {"pcm3h", 0x100000, 0x083DC5B33F5D08E4u},
        {"pcm3l", 0x100000, 0x977A60AC6B8896C5u},
        {"pcm4h", 0x100000, 0xDCD6507A4361D27Au},
        {"pcm4l", 0x100000, 0x71A8FE3281E9554Eu},
        {"fx", 0x10000, 0xD71224D7D4619104u},
        {"rm1_1", 0x200000, 0xD927D607793686C0u},
        {"rm1_2", 0x200000, 0x55FBD170596F0508u},
        {"rm1_3", 0x200000, 0xFDC1CF9C8CB406C5u},
        {"rm1_4", 0x200000, 0x8CC92CFCCE2D8266u},
        {"rm2_1", 0x200000, 0x9EA15FACE3549D1Eu},
        {"rm2_2", 0x200000, 0x77196D38F45BA125u},
        {"rm2_3", 0x200000, 0xF5CE0E32164DCD0Du},
        {"rm2_4", 0x200000, 0x499E613528893D1Au},
    };
    uint64_t h = 0;
    for (const auto& k : known) {
        if (file.size() != k.size) continue;
        if (!h) {
            h = 0xCBF29CE484222325u;
            for (uint8_t b : file) h = (h ^ b) * 0x100000001B3u;
        }
        if (h == k.hash) return k.name;
    }
    return nullptr;
}

bool halveDump(std::vector<uint8_t>& dump) {
    const auto middle = dump.begin() + std::ptrdiff_t(dump.size() / 2);
    if (dump.size() < 2 || dump.size() % 2) return false;
    if (!std::equal(dump.begin(), middle, middle) && !std::all_of(dump.begin(), middle, [](uint8_t b) { return b == 0xFF; })) return false;
    dump.erase(dump.begin(), middle);
    return true;
}

size_t setupPair(const std::map<size_t, std::vector<uint8_t>>& hi, const std::map<size_t, std::vector<uint8_t>>& lo) {
    for (auto it = hi.rbegin(); it != hi.rend(); ++it)
        if (lo.count(it->first)) return it->first;
    return 0;
}

std::vector<uint8_t>* romSlot(Roms& roms, const std::string& name, const std::string& os) {
    const std::string eng = os == "1.0C" ? "eng" : "eng387";
    const std::string setup = os == "3.87C-VX" ? "suvx" : os == "3.87C-1.0" ? "su1" : os == "3.87C-6.0" ? "su6" : "su";
    if (name == eng + "_hi") return &roms.engHi;
    if (name == eng + "_lo") return &roms.engLo;
    if (name == setup + "_hi") return &roms.setupHi;
    if (name == setup + "_lo") return &roms.setupLo;
    if (name == "lcd_font") return &roms.font;
    if (name == "fx") return &roms.fx;
    for (size_t i = 0; i < 8; ++i)
        if (name == std::string("pcm") + char('1' + i / 2) + (i & 1 ? 'l' : 'h')) return &roms.pcm[i];
    if (name.size() == 5 && name.compare(0, 4, "rm1_") == 0 && name[4] >= '1' && name[4] <= '4')
        return &roms.rm1[size_t(name[4] - '1')];
    if (name.size() == 5 && name.compare(0, 4, "rm2_") == 0 && name[4] >= '1' && name[4] <= '4')
        return &roms.rm2[size_t(name[4] - '1')];
    return nullptr;
}

bool romNeeded(const std::string& name, const std::string& os) {
    Roms roms;
    if (name.compare(0, 4, "rm1_") == 0 || name.compare(0, 4, "rm2_") == 0) return false;
    return romSlot(roms, name, os) && !(os == "1.0C" && (name == "su_hi" || name == "su_lo"));
}

EmptySockets emptySockets(Roms& roms) {
    EmptySockets e;
    if (e.setup = roms.setupHi.empty() || roms.setupLo.empty(); e.setup)
        for (auto* r : {&roms.setupHi, &roms.setupLo}) r->assign(0x20000, 0xFF);
    for (size_t i = 0; i < roms.pcm.size(); i += 2)  // a half alone would be noise
        if (roms.pcm[i].empty() || roms.pcm[i + 1].empty()) {
            e.pcm = true;
            for (size_t k = i; k < i + 2; ++k) roms.pcm[k].assign(0x100000, 0);
        }
    if (e.fx = roms.fx.empty(); e.fx) roms.fx.assign(0x10000, 0xFF);  // Machine sees that it is not the effects unit's firmware
    if (e.font = roms.font.empty(); e.font) roms.font.assign(0x400, 0);
    return e;
}

}  // namespace k2::app
