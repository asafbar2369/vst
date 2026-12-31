// m68k_dis <hi> <lo> <start> <end>: disassembles a range of an interleaved ROM pair (hex offsets, hi = even bytes).
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

#include "m68k/m68k_dis.h"

static std::vector<uint8_t> load(const char* path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        std::fprintf(stderr, "cannot read %s\n", path);
        std::exit(1);
    }
    return {std::istreambuf_iterator<char>(f), {}};
}

int main(int argc, char** argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: m68k_dis <hi> <lo> <start> <end>\n");
        return 2;
    }
    const auto hi = load(argv[1]), lo = load(argv[2]);
    const auto read16 = [&](uint32_t a) -> uint16_t {
        const size_t i = a / 2;
        return i < hi.size() && i < lo.size() ? uint16_t(hi[i] << 8 | lo[i]) : uint16_t(0xFFFF);
    };
    const uint32_t end = std::strtoul(argv[4], nullptr, 16);
    for (uint32_t a = std::strtoul(argv[3], nullptr, 16) & ~1u; a < end;) {
        const auto line = ens::m68k::disassemble(read16, a);
        std::printf("%06x  %s\n", unsigned(a), line.text.c_str());
        a += line.length;
    }
}
