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

// Our own plain 5 x 7 letters, column by column, bit 0 above: ASCII from the space on.
std::vector<uint8_t> plainLettering() {
    static constexpr uint8_t kColumns[95][5] = {
        {0, 0, 0, 0, 0}, {0, 0, 0x5F, 0, 0}, {0, 7, 0, 7, 0}, {0x14, 0x7F, 0x14, 0x7F, 0x14}, {0x24, 0x2A, 0x7F, 0x2A, 0x12},
        {0x23, 0x13, 8, 0x64, 0x62}, {0x36, 0x49, 0x55, 0x22, 0x50}, {0, 5, 3, 0, 0}, {0, 0x1C, 0x22, 0x41, 0}, {0, 0x41, 0x22, 0x1C, 0},
        {0x14, 8, 0x3E, 8, 0x14}, {8, 8, 0x3E, 8, 8}, {0, 0x50, 0x30, 0, 0}, {8, 8, 8, 8, 8}, {0, 0x60, 0x60, 0, 0}, {0x20, 0x10, 8, 4, 2},
        {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0, 0x42, 0x7F, 0x40, 0}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
        {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {1, 0x71, 9, 5, 3},
        {0x36, 0x49, 0x49, 0x49, 0x36}, {6, 0x49, 0x49, 0x29, 0x1E}, {0, 0x36, 0x36, 0, 0}, {0, 0x56, 0x36, 0, 0}, {8, 0x14, 0x22, 0x41, 0},
        {0x14, 0x14, 0x14, 0x14, 0x14}, {0, 0x41, 0x22, 0x14, 8}, {2, 1, 0x51, 9, 6}, {0x32, 0x49, 0x79, 0x41, 0x3E},
        {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C},
        {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 9, 9, 9, 1}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 8, 8, 8, 0x7F}, {0, 0x41, 0x7F, 0x41, 0},
        {0x20, 0x40, 0x41, 0x3F, 1}, {0x7F, 8, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 2, 0x0C, 2, 0x7F},
        {0x7F, 4, 8, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 9, 9, 9, 6}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 9, 0x19, 0x29, 0x46},
        {0x46, 0x49, 0x49, 0x49, 0x31}, {1, 1, 0x7F, 1, 1}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F},
        {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 8, 0x14, 0x63}, {7, 8, 0x70, 8, 7}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0, 0x7F, 0x41, 0x41, 0},
        {2, 4, 8, 0x10, 0x20}, {0, 0x41, 0x41, 0x7F, 0}, {4, 2, 1, 2, 4}, {0x40, 0x40, 0x40, 0x40, 0x40}, {0, 1, 2, 4, 0},
        {0x20, 0x54, 0x54, 0x54, 0x78}, {0x7F, 0x48, 0x44, 0x44, 0x38}, {0x38, 0x44, 0x44, 0x44, 0x20}, {0x38, 0x44, 0x44, 0x48, 0x7F},
        {0x38, 0x54, 0x54, 0x54, 0x18}, {8, 0x7E, 9, 1, 2}, {0x0C, 0x52, 0x52, 0x52, 0x3E}, {0x7F, 8, 4, 4, 0x78}, {0, 0x44, 0x7D, 0x40, 0},
        {0x20, 0x40, 0x44, 0x3D, 0}, {0x7F, 0x10, 0x28, 0x44, 0}, {0, 0x41, 0x7F, 0x40, 0}, {0x7C, 4, 0x18, 4, 0x78}, {0x7C, 8, 4, 4, 0x78},
        {0x38, 0x44, 0x44, 0x44, 0x38}, {0x7C, 0x14, 0x14, 0x14, 8}, {8, 0x14, 0x14, 0x18, 0x7C}, {0x7C, 8, 4, 4, 8}, {0x48, 0x54, 0x54, 0x54, 0x20},
        {4, 0x3F, 0x44, 0x40, 0x20}, {0x3C, 0x40, 0x40, 0x20, 0x7C}, {0x1C, 0x20, 0x40, 0x20, 0x1C}, {0x3C, 0x40, 0x30, 0x40, 0x3C},
        {0x44, 0x28, 0x10, 0x28, 0x44}, {0x0C, 0x50, 0x50, 0x50, 0x3C}, {0x44, 0x64, 0x54, 0x4C, 0x44}, {0, 8, 0x36, 0x41, 0}, {0, 0, 0x7F, 0, 0},
        {0, 0x41, 0x36, 8, 0}, {8, 4, 8, 0x10, 8}};
    std::vector<uint8_t> font(0x400, 0);
    for (size_t c = 0; c < 95; ++c)
        for (size_t y = 0; y < 7; ++y)
            for (size_t x = 0; x < 5; ++x) font[c * 8 + y] |= uint8_t((kColumns[c][x] >> y & 1) << (4 - x));
    return font;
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
    if (e.font = roms.font.empty(); e.font) roms.font = plainLettering();
    return e;
}

}  // namespace k2::app
