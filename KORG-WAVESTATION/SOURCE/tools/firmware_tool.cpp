// ws_firmware <folder with ROM files> [set] [start address, hex] [lines]
#include "FirmwareAnalysis.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: ws_firmware <folder> [set, default SR] [start address, hex] [lines]\n"); return 2; }
    ws::RomManager m; std::error_code e;
    for (auto& f : std::filesystem::recursive_directory_iterator(argv[1], e)) if (f.is_regular_file() && f.file_size() <= (4u << 20)) {
        std::ifstream i(f.path(), std::ios::binary); std::printf("%s\n", m.add(f.path().filename().string(), { std::istreambuf_iterator<char>(i), {} }).message.c_str());
    }
    std::printf("\n%s\n", m.report().c_str()); const std::string set = argc > 2 ? argv[2] : "SR";
    for (const auto& s : m.status()) if (s.complete()) {
        const auto r = m.image(s.set); const auto t = ws::findWaveNames(r.data); std::printf("%s: %zu wave names found", s.set.c_str(), t.hits.size());
        if (t.votes) std::printf(", most common distance %d bytes (%d pairs)", t.stride, t.votes); if (!t.hits.empty()) std::printf(", first at %06zx (wave %d)", t.hits[0].offset, t.hits[0].wave); std::printf("\n");
    }
    const auto fw = m.inspectFirmware(set); for (auto& n : fw.notes) std::printf("%s: %s\n", set.c_str(), n.c_str()); if (!fw.valid) return 1;
    const auto image = m.image(set); std::printf("\n%s: SSP %08x, PC %08x\n", set.c_str(), fw.initialSp, fw.initialPc);
    const auto code = ws::disassemble(image, argc > 3 ? uint32_t(std::strtoul(argv[3], nullptr, 16)) : fw.initialPc & 0xFFFFFF, argc > 4 ? std::atoi(argv[4]) : 200);
    for (auto& l : code) std::printf("%06X  %s\n", l.address, l.text.c_str());
    std::printf("\nAddresses used outside the ROM\n"); for (auto& [a, n] : ws::outsideReferences(image, code)) std::printf("%06X  %d\n", a, n);
    return 0;
}
