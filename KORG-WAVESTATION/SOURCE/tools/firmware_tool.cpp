// ws_firmware <folder with ROM files> [set] [start address, hex] [lines]      identification, wave names, disassembly
// ws_firmware <folder with ROM files> [set] --run [steps] [address=value ...]    executes the firmware from reset on the H16 interpreter and lists what
//     it touches outside ROM; address=value (hex) makes reads of a missing chip's status register give that value
#include "H16.h"
#include <algorithm>
#include <cstring>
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
    if (argc > 3 && !std::strcmp(argv[3], "--run")) {
        ws::H16 cpu(image); cpu.reset(); const uint64_t n = argc > 4 ? std::strtoull(argv[4], nullptr, 10) : 1000000; for (int i = 5; i < argc; ++i) if (const char* q = std::strchr(argv[i], '=')) cpu.force[uint32_t(std::strtoul(argv[i], nullptr, 16))] = uint32_t(std::strtoul(q + 1, nullptr, 16));
        const auto r = cpu.run(n); static const char* const why[] = { "running", "step limit", "sleep", "illegal instruction", "instruction not covered", "endless loop" };
        std::printf("%llu instructions, stopped at %06X: %s %s\n", static_cast<unsigned long long>(cpu.steps), cpu.pc, why[int(r)], cpu.message.c_str());
        // neighbouring addresses with the same kind of use are one line; RAM shows up as long runs that are written and read
        uint32_t from = 0, last = 0, rd = 0, wr = 0, pc = 0; bool open = false; auto flush = [&] { if (open) std::printf("%06X-%06X  %8u reads %8u writes  first from %06X\n", from, last, rd, wr, pc); open = false; };
        for (auto& [at, x] : cpu.io) { if (open && at > last + 16) flush(); if (!open) { from = at; rd = wr = 0; pc = x.firstPc; open = true; } last = at + uint32_t(std::max(x.size, 1)) - 1; rd += x.reads; wr += x.writes; } flush(); return 0;
    }
    const auto code = ws::disassemble(image, argc > 3 ? uint32_t(std::strtoul(argv[3], nullptr, 16)) : fw.initialPc & 0xFFFFFF, argc > 4 ? std::atoi(argv[4]) : 200);
    for (auto& l : code) std::printf("%06X  %s\n", l.address, l.text.c_str());
    std::printf("\nAddresses used outside the ROM\n"); for (auto& [a, n] : ws::outsideReferences(image, code)) std::printf("%06X  %d\n", a, n);
    return 0;
}
