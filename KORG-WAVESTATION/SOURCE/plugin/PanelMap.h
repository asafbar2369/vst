// Coordinate map of the front panel, in the units of the supplied mock-up (2000 x 672). Positions come from that image; labels were
// corrected against the photograph of the real keyboard and Korg's guides (see GUI_SPECIFICATION.md for each deviation).
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>
namespace map {
using R = juce::Rectangle<float>; using P = juce::Point<float>;
inline constexpr float W = 2000, H = 672;
inline R ctr(float x, float y, float w, float h) { return { x - w / 2, y - h / 2, w, h }; }
enum Id { None, Soft1, Soft2, Soft3, Soft4, Soft5, Soft6, CurUp, CurDown, CurLeft, CurRight, Inc, Dec, Exit, Compare, Jump, Enter, Minus, N0, N1, N2, N3, N4, N5, N6, N7, N8, N9,   // same order as ws::Key
    Stick, Volume, Dial, Lcd, Pitch, Mod, Keys, Prev, Next, Name, Load, Save, Bank, Settings };
struct Button { Id id; R r; const char* tip; };
struct Label { const char* text; R r; float size; juce::Justification just; };
inline const std::vector<Button>& buttons() {
    static const std::vector<Button> b = [] {
        std::vector<Button> v; static const char* st[6] = { "Soft key 1", "Soft key 2", "Soft key 3", "Soft key 4", "Soft key 5", "Soft key 6" };
        for (int i = 0; i < 6; ++i) v.push_back({ Id(Soft1 + i), ctr(851.0f + 46.2f * float(i), 294, 40, 17), st[i] });
        v.push_back({ CurUp, ctr(623, 171, 42, 17), "Cursor up" }); v.push_back({ CurDown, ctr(623, 237, 42, 17), "Cursor down" }); v.push_back({ CurLeft, ctr(592, 204, 42, 17), "Cursor left" }); v.push_back({ CurRight, ctr(654, 204, 42, 17), "Cursor right" });
        v.push_back({ Inc, ctr(757, 176, 44, 16), "Increase value / next performance" }); v.push_back({ Dec, ctr(757, 225, 44, 16), "Decrease value / previous performance" }); v.push_back({ Compare, ctr(1172, 176, 46, 16), "Compare the edit with the stored version" }); v.push_back({ Exit, ctr(1172, 225, 46, 16), "Back" });
        v.push_back({ Jump, ctr(1603, 243, 42, 17), "Click: jump to a marked page. Double-click: mark this page" });
        static const Id k[4][3] = { { N7, N8, N9 }, { N4, N5, N6 }, { N1, N2, N3 }, { Minus, N0, Enter } }; static const char* t[4][3] = { { "7", "8", "9" }, { "4", "5", "6" }, { "1", "2", "3" }, { "Minus", "0", "Enter" } };
        for (int r = 0; r < 4; ++r) for (int c = 0; c < 3; ++c) v.push_back({ k[r][c], ctr(1401.0f + 49 * float(c), 153.0f + 36 * float(r), 42, 17), t[r][c] });
        return v;
    }(); return b;
}
inline const std::vector<Label>& labels() {
    static const std::vector<Label> l = [] {
        const auto C = juce::Justification::centred, L = juce::Justification::centredLeft, Ri = juce::Justification::centredRight; std::vector<Label> v;
        v.push_back({ "B", ctr(241, 128, 20, 14), 15, C }); v.push_back({ "A", ctr(165, 205, 20, 14), 15, C }); v.push_back({ "C", ctr(317, 205, 20, 14), 15, C }); v.push_back({ "D", ctr(241, 284, 20, 14), 15, C });
        v.push_back({ "VECTOR POSITION", ctr(245, 306, 140, 14), 14, C }); v.push_back({ "MASTER VOLUME", ctr(476, 284, 130, 14), 14, C }); v.push_back({ "CURSOR", ctr(623, 284, 80, 14), 14, C }); v.push_back({ "VALUE", ctr(757, 284, 60, 14), 14, C });
        v.push_back({ "INC", ctr(757, 194, 40, 13), 13.5f, C }); v.push_back({ "DEC", ctr(757, 243, 40, 13), 13.5f, C }); v.push_back({ "COMPARE", ctr(1172, 194, 70, 13), 13.5f, C }); v.push_back({ "EXIT", ctr(1172, 243, 50, 13), 13.5f, C });
        static const char* t[4][3] = { { "7", "8", "9" }, { "4", "5", "6" }, { "1", "2", "3" }, { "\xe2\x80\x93", "0", "ENTER" } };
        for (int r = 0; r < 4; ++r) for (int c = 0; c < 3; ++c) v.push_back({ t[r][c], ctr(1401.0f + 49 * float(c), 135.0f + 36 * float(r), 48, 14), r == 3 && c == 2 ? 15.0f : 17.5f, C });
        v.push_back({ "PITCH", ctr(87.5f, 612, 60, 15), 15, C }); v.push_back({ "MODULATION", ctr(172, 612, 100, 15), 15, C });
        v.push_back({ "JUMP", R(1587, 256, 50, 13), 13.5f, L }); v.push_back({ "MARK", R(1587, 270, 50, 13), 13.5f, L });
        v.push_back({ "ADVANCED VECTOR SYNTHESIS", R(1720, 239, 210, 14), 13.6f, Ri }); v.push_back({ "WAVE SEQUENCING", R(1760, 256, 170, 14), 13.6f, Ri }); return v;
    }(); return l;
}
inline const R bezel{ 713, 138, 507, 132 }, lcdGlass{ 820, 156, 293, 92 }, lcdDots{ 827.9f, 162, 277.2f, 80 }, slot{ 468, 143, 24, 124 }, led = ctr(1172, 158, 10, 10), keyBed{ 249, 372, 1641, 280 }, lower{ 29, 366, 209, 294 };
inline const R wheelL{ 74, 454, 27, 141 }, wheelR{ 155, 454, 27, 141 }, korg{ 1810, 143, 119, 39 }, word{ 1667, 210, 262, 15 };
inline const P stickC{ 241, 205 }, dialC{ 1290, 202 }; // The dots are as wide as the soft keys are apart (40 dots to a key), so each caption stands over its key.
inline constexpr float stickR = 62, dialR = 42;
// top bar
inline const R bar{ 0, 0, 2000, 40 }, prev{ 762, 6, 24, 27 }, name{ 802, 6, 312, 27 }, next{ 1120, 6, 24, 27 }, load{ 1174, 7, 60, 25 }, save{ 1241, 7, 60, 25 }, bank{ 1309, 7, 62, 25 }, gear{ 1844, 6, 28, 28 };
// keyboard: 61 keys, C2 to C7
inline constexpr int firstNote = 36, numKeys = 61, numWhite = 36;
inline bool black(int n) { const int p = n % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }
inline R key(int note) {
    int w = 0; for (int n = firstNote; n < note; ++n) w += !black(n); const float ww = keyBed.getWidth() / numWhite; const float x = keyBed.getX() + ww * float(w);
    if (!black(note)) return { x, keyBed.getY(), ww, keyBed.getHeight() };
    static const float shift[12] = { 0, -4.5f, 0, 4.5f, 0, 0, -6, 0, 0, 0, 6, 0 }; return { x - 14.5f + shift[note % 12], keyBed.getY(), 29, 181 };
}
}
