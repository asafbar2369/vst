#include "FirmwareAnalysis.h"
#include "../third_party/mame/emu.h"
#include "../third_party/mame/h16dasm.h"
#include "Model.h"
#include <cstdlib>
#include <sstream>
#include <string_view>
namespace ws {
std::vector<AsmLine> disassemble(const MemoryRegion& m, uint32_t from, int lines) {
    std::vector<AsmLine> v; h16_disassembler d; const util::disasm_interface::data_buffer b(m.data, m.base);
    for (uint32_t pc = from; lines-- > 0 && pc >= m.base && pc - m.base < m.data.size();) {
        std::ostringstream o; const int n = std::max(1, int(d.disassemble(o, pc, b, b) & util::disasm_interface::LENGTHMASK)); v.push_back({ pc, n, o.str() }); pc += uint32_t(n);
    }
    return v;
}
std::map<uint32_t, int> outsideReferences(const MemoryRegion& m, const std::vector<AsmLine>& lines) {
    std::map<uint32_t, int> r;
    for (const auto& l : lines) for (size_t p = l.text.find("@H'"); p != std::string::npos; p = l.text.find("@H'", p + 1)) {
        const auto a = uint32_t(std::strtoul(l.text.c_str() + p + 3, nullptr, 16)) & 0xFFFFFF; if (a >= 8 && (a < m.base || a - m.base >= m.data.size())) ++r[a];
    }
    return r;
}
NameTable findWaveNames(const std::vector<uint8_t>& d) {
    NameTable t; const std::string_view all(reinterpret_cast<const char*>(d.data()), d.size()); std::map<int, size_t> at;
    for (int w = kFirstWave; w < kInput1Wave; ++w) {
        const std::string n = waveName(w); if (n.size() < 4) continue;   // shorter names occur by chance
        for (size_t p = all.find(n); p != std::string_view::npos; p = all.find(n, p + 1)) { t.hits.push_back({ w, p }); at.try_emplace(w, p); }
    }
    std::map<int, int> votes; for (auto& [w, p] : at) if (auto q = at.find(w + 1); q != at.end() && q->second > p && q->second - p <= 256) ++votes[int(q->second - p)];
    for (auto& [s, n] : votes) if (n > t.votes) { t.stride = s; t.votes = n; }
    return t;
}
}
