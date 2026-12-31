#pragma once
// The 38 panel buttons with the codes the panel processor sends. Found by pressing every code $00-$7F on OS v1.0C.
#include <cstdint>

namespace k2 {

enum class Button : uint8_t {
    Digit0 = 0x00, Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9,
    PlusMinus = 0x0A, Clear, Cancel, Enter,
    Up = 0x10, Down, Left, Right, ChanDown = 0x15, ChanUp = 0x14, Plus = 0x16, Minus,
    Edit = 0x20, Exit, Soft1, Soft2, Soft3, Soft4, Soft5, Soft6,
    Program = 0x40, Setup, QuickAccess, Master, Midi, Disk, Song, Effects,
};

// What the panel processor sends when a button is pressed together with its neighbour, for either of the two; -1: no pair.
constexpr int pairCode(Button b) {
    switch (b) {
        case Button::Up: case Button::Down: return 0x18;
        case Button::Left: case Button::Right: return 0x1A;
        case Button::ChanUp: case Button::ChanDown: return 0x1C;
        case Button::Plus: case Button::Minus: return 0x1E;
        case Button::Soft1: case Button::Soft2: return 0x28;
        case Button::Soft3: case Button::Soft4: return 0x29;
        case Button::Soft5: case Button::Soft6: return 0x2A;
        default: return -1;
    }
}

struct ButtonName {
    const char* name;
    Button code;
};

inline constexpr ButtonName kButtons[] = {
    {"0", Button::Digit0}, {"1", Button::Digit1}, {"2", Button::Digit2}, {"3", Button::Digit3}, {"4", Button::Digit4},
    {"5", Button::Digit5}, {"6", Button::Digit6}, {"7", Button::Digit7}, {"8", Button::Digit8}, {"9", Button::Digit9},
    {"plusminus", Button::PlusMinus}, {"clear", Button::Clear}, {"cancel", Button::Cancel}, {"enter", Button::Enter},
    {"up", Button::Up}, {"down", Button::Down}, {"left", Button::Left}, {"right", Button::Right},
    {"chan-", Button::ChanDown}, {"chan+", Button::ChanUp}, {"plus", Button::Plus}, {"minus", Button::Minus},
    {"edit", Button::Edit}, {"exit", Button::Exit}, {"soft1", Button::Soft1}, {"soft2", Button::Soft2},
    {"soft3", Button::Soft3}, {"soft4", Button::Soft4}, {"soft5", Button::Soft5}, {"soft6", Button::Soft6},
    {"program", Button::Program}, {"setup", Button::Setup}, {"quickaccess", Button::QuickAccess},
    {"master", Button::Master}, {"midi", Button::Midi}, {"disk", Button::Disk}, {"song", Button::Song},
    {"effects", Button::Effects},
};
static_assert(sizeof kButtons / sizeof kButtons[0] == 38);  // the number on the panel, service manual 5.1.1.4

}  // namespace k2
