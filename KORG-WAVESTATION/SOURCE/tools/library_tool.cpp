// ws_library <file.syx, SR firmware ROM or folder>... [--names] [--manifest out.json]     checks a factory library that you supply; writes nothing else
#include "LibraryCheck.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
int main(int argc, char** argv) {
    std::vector<ws::NamedData> v; ws::Control c; bool names = false; std::string manifest; namespace fs = std::filesystem;
    auto add = [&](const fs::path& p) { std::ifstream i(p, std::ios::binary); std::vector<uint8_t> d{ std::istreambuf_iterator<char>(i), {} }; std::printf("%s: %zu bytes, SHA-256 %s\n", p.filename().string().c_str(), d.size(), ws::sha256Hex(d.data(), d.size()).c_str()); const std::string n = p.filename().string(); if ((d.size() == 0x40000 || d.size() == 0x20000 || d.size() == 0x80000) && c.roms.add(n, d).status == ws::RomStatus::Verified) return; v.push_back({ n, std::move(d) }); };
    for (int i = 1; i < argc; ++i) { const std::string a = argv[i]; if (a == "--names") names = true; else if (a == "--manifest" && i + 1 < argc) manifest = argv[++i]; else if (fs::is_directory(a)) { std::set<fs::path> s; for (auto& f : fs::recursive_directory_iterator(a)) if (f.is_regular_file() && (f.path().extension() == ".syx" || f.path().extension() == ".SYX" || f.file_size() == 0x40000 || f.file_size() == 0x20000 || f.file_size() == 0x80000)) s.insert(f.path()); for (auto& p : s) add(p); } else if (fs::is_regular_file(a)) add(a); else { std::printf("%s: not found\n", a.c_str()); return 2; } }
    if (v.empty() && c.roms.loaded().empty()) { std::printf("usage: ws_library <file.syx, SR firmware ROM or folder>... [--names] [--manifest out.json]\n"); return 2; }
    if (const auto o = c.loadExpansion(); o.verdict == ws::WaveScan::Verdict::Verified) std::printf("%d expansion waves loaded\n", c.waveSet()->loaded);
    const auto r = ws::checkLibrary(c, v, c.waveSet()->loaded ? c.waveSet() : nullptr); std::printf("%s", r.report(names, c).c_str());
    std::printf("Complete SR factory library (550 performances in RAM1-3 and ROM4-11): %s\n", [&] { for (int b = 0; b < ws::kCardBank; ++b) if (!c.library().bank[b].present) return false; return true; }() ? "yes" : "no");
    if (!manifest.empty()) { std::ofstream(manifest) << c.manifestJson(); std::printf("%s written\n", manifest.c_str()); }
    return r.import.badChecksum || r.import.malformed ? 1 : 0;
}
