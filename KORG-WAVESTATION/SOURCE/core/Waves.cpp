#include "WaveScan.h"
#include <algorithm>
#include <cmath>
namespace ws {
void Sample::finish(int start, int end, bool looped, bool alternating) {
    const int n = int(d.size()); loop = looped && end > start && start >= 0 && end <= n;
    if (!loop) { d.insert(d.end(), 8, 0.0f); loopStart = loopEnd = n; return; }
    std::vector<float> body(d.begin() + start, d.begin() + end);
    if (alternating) for (int i = end - 1; i >= start; --i) body.push_back(d[size_t(i)]);
    const size_t one = body.size();
    while (body.size() < 16) body.insert(body.end(), body.begin(), body.begin() + long(one));
    const int len = int(body.size());
    d.resize(size_t(start));
    d.insert(d.end(), body.begin(), body.end());
    for (int i = 0; i < 16; ++i) d.push_back(body[size_t(i % len)]);
    loopStart = start + 8; loopEnd = start + 8 + len;   // the pass before the loop start equals the pass before its end
}

// ---------------------------------------------------------------------------------------------- hashes
uint32_t crc32(const uint8_t* p, size_t n) {
    static const auto t = [] { std::array<uint32_t, 256> a{}; for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; a[i] = c; } return a; }();
    uint32_t c = ~0u; while (n--) c = t[(c ^ *p++) & 255] ^ (c >> 8); return ~c;
}
static uint32_t rol(uint32_t x, int n) { return x << n | x >> (32 - n); }
static uint32_t ror(uint32_t x, int n) { return x >> n | x << (32 - n); }
static std::vector<uint8_t> padded(const uint8_t* p, size_t n) {
    std::vector<uint8_t> v(p, p + n); v.push_back(0x80); while (v.size() % 64 != 56) v.push_back(0);
    for (int i = 7; i >= 0; --i) v.push_back(uint8_t(uint64_t(n) * 8 >> (8 * i)));
    return v;
}
static std::string hex(const uint32_t* h, int n) { static const char* d = "0123456789abcdef"; std::string s; for (int i = 0; i < n; ++i) for (int k = 28; k >= 0; k -= 4) s += d[(h[i] >> k) & 15]; return s; }
static uint32_t be(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
std::string sha1Hex(const uint8_t* p, size_t n) {
    uint32_t h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 }; const auto v = padded(p, n);
    for (size_t o = 0; o < v.size(); o += 64) {
        uint32_t w[80]; for (int i = 0; i < 16; ++i) w[i] = be(&v[o + size_t(4 * i)]); for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            const uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d, k = i < 20 ? 0x5A827999 : i < 40 ? 0x6ED9EBA1 : i < 60 ? 0x8F1BBCDC : 0xCA62C1D6;
            const uint32_t t = rol(a, 5) + f + e + k + w[i]; e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    return hex(h, 5);
}
std::string sha256Hex(const uint8_t* p, size_t n) {
    static const uint32_t K[64] = { 0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
    uint32_t h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 }; const auto v = padded(p, n);
    for (size_t o = 0; o < v.size(); o += 64) {
        uint32_t w[64]; for (int i = 0; i < 16; ++i) w[i] = be(&v[o + size_t(4 * i)]);
        for (int i = 16; i < 64; ++i) w[i] = w[i - 16] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10));
        uint32_t a[8]; std::copy(h, h + 8, a);
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = a[7] + (ror(a[4], 6) ^ ror(a[4], 11) ^ ror(a[4], 25)) + ((a[4] & a[5]) ^ (~a[4] & a[6])) + K[i] + w[i], t2 = (ror(a[0], 2) ^ ror(a[0], 13) ^ ror(a[0], 22)) + ((a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]));
            for (int k = 7; k > 0; --k) a[k] = a[k - 1];
            a[4] += t1; a[0] = t1 + t2;
        }
        for (int i = 0; i < 8; ++i) h[i] += a[i];
    }
    return hex(h, 8);
}

// ---------------------------------------------------------------------------------------------- ROMs
const std::vector<RomInfo> kKnownRoms = {
    { "EX v3.19", "wsex_319_u18.bin", RomKind::System, 0x20000, 0x623eba63, "5c5e0842d74a9fefbdea01817325a3349f6f9dd6", 0, 2 },
    { "EX v3.19", "wsex_319_u19.bin", RomKind::System, 0x20000, 0xc7b00f02, "196e4e403cbae728ec21d27d7b5762963e559028", 1, 2 },
    { "EX expansion waves", "ws3p7.bin", RomKind::Waves, 0x80000, 0xac2e21e3, "57cd4701a5ca91a74536d7f7ead4074cfe605607", 0, 1 },
    { "EX expansion waves", "ws3p8.bin", RomKind::Waves, 0x80000, 0x7480bacf, "8d6e61c11ba909767413df2cae09259e6d8b1476", 0x80000, 1 },
    { "EX expansion waves", "ws3p9.bin", RomKind::Waves, 0x80000, 0x80a23b7b, "10b1831b1c2d5d63dd9f4e74cfcfb73c2862f59e", 0x100000, 2 },
    { "EX expansion waves", "ws4p0.bin", RomKind::Waves, 0x80000, 0xadf239cf, "a2236f1b0f63c3f854f8ec8751aeb9e167ea0f47", 0x100001, 2 },
    { "A/D v1.25", "wsad_1p25_910205l.ic41", RomKind::System, 0x20000, 0x22e5631e, "ea51e2f2e9effc3985d547d60b109c40e93d4d33", 0, 2 },
    { "A/D v1.25", "wsad_1p25_910305r.ic40", RomKind::System, 0x20000, 0x6a201cbe, "ee4194baec787d112795b2f34fb21d752c592179", 1, 2 },
    { "A/D v1.18", "wsad_118_ic204", RomKind::System, 0x20000, 0xee3fd19e, "726c7c3cc201d3360d6274118c13871f8aa46fbd", 0, 2 },
    { "A/D v1.18", "wsad_118_ic304", RomKind::System, 0x20000, 0x4ad559a6, "f0db05586e7c7be0ce93edd1e07e83d27b69b661", 1, 2 },
    { "SR", "920305.ic22", RomKind::System, 0x40000, 0x8307a5da, "31ce491afb74ac1dfa20ae7320b8d1370fa93698", 0, 2 },
    { "SR", "920405.ic23", RomKind::System, 0x40000, 0x2d367253, "c0f8a104a036dd39d220491cc15713158ab3d62a", 1, 2 },
    { "SR waves", "814.ic1", RomKind::Waves, 0x100000, 0xb41506f3, "89647e5f9eb08079853aa549e5cb5ccb3d5a9ea4", 0, 1 },
    { "SR waves", "815.ic2", RomKind::Waves, 0x100000, 0x9acf8ed1, "d4bc613cf2c9a7b2405b224622ab6309a88a867f", 0x100000, 1 },
    { "SR waves", "816.ic3", RomKind::Waves, 0x100000, 0x6c5987b3, "6f530860253cfbc37ed04196f11089945f0d56fe", 0x200000, 1 },
    { "SR waves", "817.ic4", RomKind::Waves, 0x100000, 0x78765e22, "ee40823175a58d14f33ec16c5029bab670154ccb", 0x300000, 1 },
};
RomFile identifyRom(std::string name, std::vector<uint8_t> data) {
    RomFile f; f.name = std::move(name); f.data = std::move(data);
    f.crc = crc32(f.data.data(), f.data.size()); f.sha1 = sha1Hex(f.data.data(), f.data.size()); f.sha256 = sha256Hex(f.data.data(), f.data.size());
    for (const auto& r : kKnownRoms) if (r.size == f.data.size() && r.crc == f.crc && f.sha1 == r.sha1) f.info = &r;
    return f;
}
std::vector<float> decodePcm(const std::vector<uint8_t>& rom, const MapEntry& e, std::string& error) {
    const bool s8 = e.format == "s8", u8 = e.format == "u8", b16 = e.format == "s16be", l16 = e.format == "s16le", s12 = e.format == "s12be";
    if (!(s8 || u8 || b16 || l16 || s12)) { error = "unknown format " + e.format; return {}; }
    const int64_t bytes = s12 ? (int64_t(e.length) * 3 + 1) / 2 : int64_t(e.length) * (b16 || l16 ? 2 : 1);
    if (e.offset < 0 || e.length <= 0 || e.offset + bytes > int64_t(rom.size())) { error = "wave " + std::to_string(e.wave) + ": outside the ROM"; return {}; }
    std::vector<float> v(size_t(e.length)); const uint8_t* p = rom.data() + e.offset;
    for (int i = 0; i < e.length; ++i) {
        int x;
        if (s8) x = int8_t(p[i]) * 256; else if (u8) x = (p[i] - 128) * 256;
        else if (b16) x = int16_t(p[2 * i] << 8 | p[2 * i + 1]); else if (l16) x = int16_t(p[2 * i + 1] << 8 | p[2 * i]);
        else { const uint8_t* q = p + i / 2 * 3; x = int16_t(i % 2 ? (q[1] & 15) << 12 | q[2] << 4 : q[0] << 8 | (q[1] & 0xF0)); }
        v[size_t(i)] = float(x) / 32768.0f;
    }
    return v;
}
std::shared_ptr<const WaveSet> buildFromMap(const std::vector<RomFile>& roms, const std::vector<MapEntry>& map, std::vector<std::string>& errors) {
    auto set = std::make_shared<WaveSet>(); set->label = "USER ROM"; set->waves.resize(size_t(kInput2Wave + 1)); std::map<std::string, std::vector<uint8_t>> images;
    for (const auto& e : map) {
        if (e.wave < kFirstWave || e.wave >= kInput1Wave) { errors.push_back("wave number " + std::to_string(e.wave) + " out of range"); continue; }
        auto it = images.find(e.rom); std::string err;
        if (it == images.end()) { std::vector<uint8_t> d; if (!assembleRom(roms, e.rom, d, err)) { errors.push_back("wave " + std::to_string(e.wave) + ": " + err); continue; } it = images.emplace(e.rom, std::move(d)).first; }
        Sample s; s.d = decodePcm(it->second, e, err); if (!err.empty()) { errors.push_back(err); continue; }
        s.rate = e.rate; s.root = e.root; s.finish(e.loopStart, e.loopEnd < 0 ? e.length : e.loopEnd, e.loopStart >= 0, e.alternating);
        auto& w = set->waves[size_t(e.wave)]; if (w.zones.empty()) ++set->loaded;
        w.gain = e.gain; set->samples.push_back(std::move(s)); w.zones.push_back({ e.hiKey, int(set->samples.size()) - 1, e.fixed, e.level, e.cutoff });
    }
    for (auto& w : set->waves) std::sort(w.zones.begin(), w.zones.end(), [](auto& a, auto& b) { return a.hiKey < b.hiKey; });
    return set;
}
}
