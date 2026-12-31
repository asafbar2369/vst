#pragma once
// A disk in memory behind a SectorPort, for the tests: what the app's worker thread does with files.
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "check.h"
#include "k2/sector_port.h"

struct DiskHost {
    std::vector<uint8_t> image;
    k2::Medium medium;
    bool broken = false;  // every request fails
    int writes = 0, reads = 0;

    void insert(std::vector<uint8_t> v, bool readOnly = false, bool cd = false) {
        image = std::move(v);
        medium = {medium.id + 1, uint32_t(image.size() / 512), readOnly, cd};
    }
    bool serve(k2::SectorPort& port) {
        k2::SectorPort::Request r;
        if (!port.pending(r)) return false;
        const int n = r.medium == medium.id && r.sector < medium.sectors
                          ? int(std::min<uint32_t>(r.write ? 1 : k2::SectorPort::kRun, medium.sectors - r.sector)) : 0;
        if (broken || !n) {
            port.reply(false);
        } else if (r.write) {
            std::copy(r.data, r.data + 512, image.begin() + std::ptrdiff_t(r.sector) * 512);
            ++writes;
            port.reply(true);
        } else {
            ++reads;
            port.reply(true, &image[size_t(r.sector) * 512], n);
        }
        return true;
    }
};

// The files of a DOS disk, read independently of what wrote it.
inline std::map<std::string, std::vector<uint8_t>> dosFiles(const std::vector<uint8_t>& d) {
    const auto le = [&](size_t p, int n) { uint32_t v = 0; while (n--) v = v << 8 | d[p + size_t(n)]; return v; };
    const uint32_t cluster = d[13] * 512u, fat = le(14, 2) * 512, root = fat + d[16] * le(22, 2) * 512, entries = le(17, 2), data = root + entries * 32;
    const uint32_t sectors = le(19, 2) ? le(19, 2) : le(32, 4), clusters = (sectors - data / 512) / d[13];
    std::map<std::string, std::vector<uint8_t>> files;
    CHECK_EQ(size_t(sectors) * 512, d.size());
    for (uint32_t s = 1; s < d[16]; ++s) CHECK(std::equal(&d[fat], &d[fat] + le(22, 2) * 512, &d[fat + s * le(22, 2) * 512]));
    for (uint32_t e = root; e < data && d[e]; e += 32) {
        std::string name(d.begin() + e, d.begin() + e + 11);
        std::vector<uint8_t> v;
        const uint32_t size = le(e + 28, 4);
        uint32_t c = le(e + 26, 2);
        while (v.size() < size && c >= 2 && c < clusters + 2) {
            const size_t at = data + size_t(c - 2) * cluster;
            v.insert(v.end(), d.begin() + std::ptrdiff_t(at), d.begin() + std::ptrdiff_t(at + cluster));
            c = clusters < 4085 ? le(fat + c * 3 / 2, 2) >> (c & 1 ? 4 : 0) & 0xFFF : le(fat + c * 2, 2);
        }
        CHECK(v.size() >= size);
        CHECK(!size || c >= (clusters < 4085 ? 0xFF8u : 0xFFF8u));
        v.resize(size);
        CHECK(files.emplace(name, v).second);
    }
    return files;
}
