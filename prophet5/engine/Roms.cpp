// SPDX-License-Identifier: AGPL-3.0-only
#include "Roms.h"
#include <cstdio>
#include <cstring>
#include <vector>

namespace p5 {

uint32_t crc32 (const uint8_t* d, size_t n)
{
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < n; ++i)
    {
        c ^= d[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1)));
    }
    return ~c;
}

std::string sha1 (const uint8_t* d, size_t n)
{
    uint32_t h[5] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u };
    std::vector<uint8_t> m (d, d + n);
    m.push_back (0x80);
    while (m.size() % 64 != 56) m.push_back (0);
    const uint64_t bits = uint64_t (n) * 8;
    for (int i = 7; i >= 0; --i) m.push_back (uint8_t (bits >> (8 * i)));
    const auto rol = [] (uint32_t x, int s) { return (x << s) | (x >> (32 - s)); };
    for (size_t o = 0; o < m.size(); o += 64)
    {
        uint32_t w[80];
        for (size_t i = 0; i < 16; ++i) w[i] = uint32_t (m[o + 4 * i] << 24) | uint32_t (m[o + 4 * i + 1] << 16) | uint32_t (m[o + 4 * i + 2] << 8) | m[o + 4 * i + 3];
        for (size_t i = 16; i < 80; ++i) w[i] = rol (w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], e = h[4], dd = h[3];
        for (int i = 0; i < 80; ++i)
        {
            uint32_t f, k;
            if (i < 20)      { f = (b & c) | (~b & dd);           k = 0x5a827999u; }
            else if (i < 40) { f = b ^ c ^ dd;                    k = 0x6ed9eba1u; }
            else if (i < 60) { f = (b & c) | (b & dd) | (c & dd); k = 0x8f1bbcdcu; }
            else             { f = b ^ c ^ dd;                    k = 0xca62c1d6u; }
            const uint32_t t = rol (a, 5) + f + e + k + w[i];
            e = dd; dd = c; c = rol (b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += dd; h[4] += e;
    }
    char out[41];
    std::snprintf (out, sizeof out, "%08x%08x%08x%08x%08x", h[0], h[1], h[2], h[3], h[4]);
    return out;
}

bool RomCollection::offer (const uint8_t* data, size_t size)
{
    if (size == 3072)
    {
        bool any = false;
        for (size_t i = 0; i < 3; ++i) any |= offer (data + 1024 * i, 1024);
        return any;
    }
    if (size != 1024) return false;
    const uint32_t c = crc32 (data, size);
    for (int i = 0; i < 4; ++i)
        if (c == kRomManifest[i].crc32 && sha1 (data, size) == kRomManifest[i].sha1)
        {
            std::memcpy (part[i].data(), data, 1024);
            have[i] = true;
            return true;
        }
    return false;
}

RomSet RomCollection::firmware() const
{
    RomSet r;
    for (size_t i = 0; i < 3; ++i) std::memcpy (r.data.data() + 1024 * i, part[i].data(), 1024);
    r.valid = complete();
    return r;
}

std::string RomCollection::report() const
{
    std::string s;
    for (int i = 0; i < 4; ++i)
    {
        const auto& e = kRomManifest[i];
        char line[200];
        std::snprintf (line, sizeof line, "%-12s %u bytes  CRC32 %08x  %s\n", e.name, unsigned (e.size), unsigned (e.crc32),
                       have[i] ? "verified" : e.required ? "MISSING (required)" : "not present (optional)");
        s += line;
    }
    return s;
}

NvramReport inspectNvram (const std::array<uint8_t, 0x400>& n)
{
    NvramReport r;
    for (size_t p = 0; p < 40; ++p)
    {
        bool zero = true, ones = true;
        for (size_t i = 0; i < 24; ++i) { const uint8_t b = n[p * 24 + i]; zero &= b == 0; ones &= b == 0xff; }
        if (zero) ++r.blank; else if (ones) ++r.suspicious; else ++r.used;
    }
    for (size_t i = 960; i < 1024; ++i) r.trailerClear &= n[i] == 0;
    return r;
}

} // namespace p5
