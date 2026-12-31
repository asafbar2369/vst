#pragma once
// Disk images: what a file is by its size, and DOS disks made in memory from loose files.
#include <cstdint>
#include <string>
#include <vector>

namespace k2::app {

// Where the data is in the file: blocks of `stride` bytes, each with `skip` bytes in front of its 512 (CD: 2048) bytes of data.
struct Layout {
    uint32_t sectors = 0, stride = 0, skip = 0;  // sectors of 512 bytes, for CDs too
};
bool imageLayout(uint64_t bytes, bool cd, const uint8_t head[16], Layout& out, std::string& err);  // head: how the file begins

struct DosFile {
    std::string name;  // UTF-8
    std::vector<uint8_t> data;
};
// minSectors 1440 or 2880: a FAT12 floppy; else a FAT16 disk of at least that size. Empty, with err, when the files don't fit.
std::vector<uint8_t> dosDisk(const std::vector<DosFile>& files, uint32_t minSectors, std::string& err);

}  // namespace k2::app
