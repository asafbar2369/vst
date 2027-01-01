// ROM manifest, identification and validation. No ROM data is part of this project.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Board.h"
#include <cstddef>
#include <string>

namespace p5 {

struct RomEntry { const char* name; const char* where; uint16_t address; uint32_t size, crc32; const char* sha1; bool required; };

// Prophet-5 Rev 3.0, firmware V8.1: three 2708 EPROMs on PCB 3, and MAME's program memory image.
constexpr RomEntry kRomManifest[4] = {
    { "0.v8.1.u312", "U312", 0x0000, 1024, 0x6337d2ae, "bad79f6475dc0a8bb139ea0a12258cb3e5bfa0be", true },
    { "1.v8.1.u313", "U313", 0x0400, 1024, 0x1e334fd3, "276b7abf4a13fbae0d09e869f786b3073ee82504", true },
    { "2.v8.1.u314", "U314", 0x0800, 1024, 0xffafaa95, "9d119fb22270d45e34c1f16899453ae7469d7d20", true },
    { "nvram.bin",   "U301-U308 program memory", 0x0c00, 1024, 0x42f0ebe4, "65be6b2d649cbbb0d41f62063322dff5678a6ff0", false },
};

uint32_t    crc32 (const uint8_t*, size_t);
std::string sha1 (const uint8_t*, size_t);

struct RomCollection
{
    std::array<uint8_t, 1024> part[4] {};
    bool have[4] {};
    // Offers a file's contents, whatever it is called: identified by size, CRC32 and SHA-1. Also
    // takes the three EPROMs joined into one 3 KB image. Returns whether anything was recognised.
    bool offer (const uint8_t* data, size_t size);
    bool complete() const { return have[0] && have[1] && have[2]; }
    RomSet firmware() const;
    std::string report() const; // one line per entry
};

// Structural check of a 1 KB program memory image: 40 programs of 24 bytes.
struct NvramReport { int used = 0, blank = 0, suspicious = 0; bool trailerClear = true; };
NvramReport inspectNvram (const std::array<uint8_t, 0x400>&);

} // namespace p5
