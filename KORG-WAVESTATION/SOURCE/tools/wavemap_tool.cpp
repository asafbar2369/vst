// ws_wavemap <folder with your SR ROM files> [--write]     works the wave map out of the ROMs; --write saves wavemap.csv there if every check passes
#include "WaveScan.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
int main(int argc, char** argv) {
    namespace fs = std::filesystem; if (argc < 2) { std::printf("usage: ws_wavemap <folder with the 2 SR firmware ROMs and the 4 SR wave ROMs> [--write]\n"); return 2; }
    ws::RomManager m; std::error_code e; for (auto& f : fs::directory_iterator(argv[1], e)) if (f.is_regular_file() && f.file_size() <= (8u << 20)) { const auto x = f.path().extension(); if (x == ".csv" || x == ".txt" || x == ".md") continue; std::ifstream i(f.path(), std::ios::binary); std::printf("%s\n", m.add(f.path().filename().string(), { std::istreambuf_iterator<char>(i), {} }).message.c_str()); }
    const auto o = ws::scanWaves(m, "SR", "SR waves"); std::printf("\n%s", o.report().c_str()); if (o.verdict != ws::WaveScan::Verdict::Verified) return 1;
    if (argc > 2 && std::string(argv[2]) == "--write") { const auto p = fs::path(argv[1]) / "wavemap.csv"; if (fs::exists(p)) { std::printf("wavemap.csv exists already and was left alone\n"); return 1; } std::ofstream(p) << o.csv(); std::printf("%s written\n", p.string().c_str()); }
    return 0;
}
