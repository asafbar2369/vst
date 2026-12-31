#include "app/image.h"

#include <algorithm>
#include <cstdio>
#include <set>

namespace k2::app {

namespace {

// "My song.krz" -> "MYSONG  KRZ"
std::string dosName(const std::string& name) {
    const size_t dot = name.rfind('.');
    const auto part = [](const std::string& s, size_t length) {
        std::string out;
        for (char ch : s) {
            const auto c = uint8_t(ch);
            if (c == ' ' || (c & 0xC0) == 0x80) continue;  // the rest of a UTF-8 letter
            const bool plain = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '~';
            out += !plain ? '_' : c >= 'a' && c <= 'z' ? char(c - 32) : ch;
        }
        out.resize(length, ' ');
        return out;
    };
    std::string base = part(name.substr(0, dot), 8);
    if (base[0] == ' ') base[0] = '_';
    return base + part(dot == std::string::npos ? "" : name.substr(dot + 1), 3);
}

std::string megabytes(uint64_t bytes) {
    char s[32];
    std::snprintf(s, sizeof s, "%.1f MB", double(bytes) / 1e6);
    return s;
}

}  // namespace

bool imageLayout(uint64_t bytes, bool cd, const uint8_t head[16], Layout& out, std::string& err) {
    bool raw = cd && head[0] == 0 && head[11] == 0;
    for (int i = 1; i < 11; ++i) raw = raw && head[i] == 0xFF;
    const uint32_t stride = !cd ? 512 : raw ? 2352 : 2048;
    const uint64_t sectors = bytes / stride * (cd ? 4 : 1);
    if (!bytes || bytes % stride || sectors > 0xFFFFFFFF) {
        err = "not a disk image: " + std::to_string(bytes) + " bytes";
        return false;
    }
    out = {uint32_t(sectors), stride, !raw ? 0u : head[15] == 2 ? 24u : 16u};
    return true;
}

std::vector<uint8_t> dosDisk(const std::vector<DosFile>& files, uint32_t minSectors, std::string& err) {
    const bool floppy = minSectors == 1440 || minSectors == 2880;
    const uint32_t entries = !floppy ? 512 : minSectors == 1440 ? 112 : 224, root = entries / 16;
    uint64_t total = 0;
    for (const auto& f : files) total += f.data.size();
    if (files.size() > entries) {
        err = std::to_string(files.size()) + " files, but a disk holds " + std::to_string(entries);
        return {};
    }
    uint32_t perCluster = minSectors == 2880 ? 1 : floppy ? 2 : 4, fat = 0, sectors = 0;
    for (;; perCluster *= 2) {
        uint64_t used = 0;
        for (const auto& f : files) used += (f.data.size() + perCluster * 512 - 1) / (perCluster * 512);
        if (floppy) {
            fat = minSectors == 1440 ? 3 : 9;
            sectors = minSectors;
            if (used > (sectors - 1 - 2 * fat - root) / perCluster) {
                err = megabytes(total) + " of files don't fit on a floppy of " + megabytes(uint64_t(sectors) * 512);
                return {};
            }
            break;
        }
        if (perCluster > 64) {
            err = megabytes(total) + " of files are too much for one disk";
            return {};
        }
        const uint64_t want = std::max<uint64_t>(used, 4200);  // DOS takes a disk with fewer than 4085 for FAT12
        const uint64_t size = std::max<uint64_t>(minSectors, 1 + 2 * 256 + root + want * perCluster);
        if (size / perCluster > 65400) continue;
        sectors = uint32_t(size);
        fat = (sectors / perCluster + 2 + 255) / 256;
        break;
    }

    std::vector<uint8_t> d(size_t(sectors) * 512);
    const auto put = [&](size_t at, uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) d[at + size_t(i)] = uint8_t(v >> 8 * i);
    };
    const uint8_t media = !floppy ? 0xF8 : minSectors == 1440 ? 0xF9 : 0xF0;
    put(0, 0x0000E9, 3);
    const std::string oem = "KMSI    ";
    std::copy(oem.begin(), oem.end(), d.begin() + 3);
    put(11, 512, 2);
    put(13, perCluster, 1);
    put(14, 1, 2);
    put(16, 2, 1);
    put(17, entries, 2);
    if (sectors < 65536) put(19, sectors, 2);
    else put(32, sectors, 4);
    put(21, media, 1);
    put(22, fat, 2);
    put(24, floppy ? minSectors / 160 : 32, 2);
    put(26, floppy ? 2 : 64, 2);
    put(510, 0xAA55, 2);

    const size_t fatAt = 512, rootAt = 512 * (1 + 2 * size_t(fat)), dataAt = rootAt + size_t(root) * 512;
    const auto link = [&](uint32_t c, uint32_t v) {
        if (!floppy) return put(fatAt + c * 2, v, 2);
        const size_t at = fatAt + c * 3 / 2;
        const uint32_t old = uint32_t(d[at] | d[at + 1] << 8);
        put(at, c & 1 ? (old & 0xF) | (v & 0xFFF) << 4 : (old & 0xF000) | (v & 0xFFF), 2);
    };
    link(0, 0xFF00 | media);
    link(1, 0xFFFF);
    uint32_t next = 2;
    std::set<std::string> names;
    size_t entry = rootAt;
    for (const auto& f : files) {
        std::string name = dosName(f.name);
        const std::string first = name;
        for (int n = 1; !names.insert(name).second; ++n) {
            const std::string tail = "~" + std::to_string(n);
            const size_t length = std::min(first.substr(0, 8).find_last_not_of(' ') + 1, 8 - tail.size());
            std::string base = first.substr(0, length) + tail;
            base.resize(8, ' ');
            name = base + first.substr(8);
        }
        std::copy(name.begin(), name.end(), d.begin() + std::ptrdiff_t(entry));
        put(entry + 11, 0x20, 1);
        if (!f.data.empty()) put(entry + 26, next, 2);
        put(entry + 28, uint32_t(f.data.size()), 4);
        entry += 32;
        std::copy(f.data.begin(), f.data.end(), d.begin() + std::ptrdiff_t(dataAt + size_t(next - 2) * perCluster * 512));
        for (size_t left = f.data.size(); left;) {
            const size_t part = std::min<size_t>(left, perCluster * 512);
            left -= part;
            link(next, left ? next + 1 : 0xFFFF);
            ++next;
        }
    }
    std::copy_n(d.begin() + 512, size_t(fat) * 512, d.begin() + std::ptrdiff_t(512 + size_t(fat) * 512));
    return d;
}

}  // namespace k2::app
