// Forty copies of the INIT program (presets/init.json: one plain sawtooth oscillator, the filter open, no
// modulation), written by tools/make_vintage.py. Used for the INIT button, and as the program memory where no
// other is available; these are not factory programs.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>
#include <cstdint>

inline std::array<uint8_t, 0x400> initPrograms()
{
    constexpr uint8_t init[24] = { 0x00, 0x80, 0x78, 0x00, 0x00, 0x00, 0xf8, 0x06, 0x78, 0x00, 0x00, 0x3c, 0xc8, 0x3c, 0x80, 0x00, 0x00, 0x37, 0x00, 0x00, 0x00, 0x30, 0x30, 0x00 };
    std::array<uint8_t, 0x400> m {};
    for (size_t p = 0; p < 40; ++p)
        for (size_t i = 0; i < 24; ++i) m[p * 24 + i] = init[i];
    return m;
}
