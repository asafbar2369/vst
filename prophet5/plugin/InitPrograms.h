// Forty copies of this project's own INIT program (a plain two-octave-up sawtooth voice with the LFO
// on the mod wheel), recorded from the panel by the firmware itself. Used only where no program
// memory is available; these are not factory programs.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>
#include <cstdint>

inline std::array<uint8_t, 0x400> initPrograms()
{
    constexpr uint8_t init[24] = { 0x0c, 0xbc, 0x78, 0xa4, 0x0c, 0x3c, 0xf8, 0x24, 0x54, 0x00, 0x00, 0x3c,
                                   0xe0, 0x3c, 0x80, 0x80, 0x80, 0xc8, 0x00, 0x00, 0x00, 0x30, 0x30, 0x00 };
    std::array<uint8_t, 0x400> m {};
    for (size_t p = 0; p < 40; ++p)
        for (size_t i = 0; i < 24; ++i) m[p * 24 + i] = init[i];
    return m;
}
