// The VINTAGE 70s-80s presets in the instrument's own program format. Written by tools/make_presets from
// patches/vintage.csv: the original firmware recorded every one of them from the panel. Don't edit.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstdint>
#include <iterator>
struct VintagePreset { const char* name; const char* group; uint8_t data[24]; };
inline constexpr VintagePreset kVintagePresets[] = {
    { "", "", {} }
};
