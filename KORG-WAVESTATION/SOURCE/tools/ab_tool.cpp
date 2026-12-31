// ws_ab: compares this engine with a recording of another WAVESTATION. See AB_TESTING.md.
#include "AbTest.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
using namespace ws; namespace fs = std::filesystem;
static void assets(Control& c, const char* folder) {
    std::error_code e; for (auto& f : fs::recursive_directory_iterator(folder, e)) if (f.is_regular_file() && (f.file_size() == 0x40000 || f.file_size() == 0x80000)) { std::ifstream i(f.path(), std::ios::binary); c.roms.add(f.path().filename().string(), { std::istreambuf_iterator<char>(i), {} }); }
    const auto o = c.loadExpansion(); const int banks = c.importRomBanks(false); std::printf("%d waves, %d factory banks\n", o.verdict == WaveScan::Verdict::Verified ? c.waveSet()->loaded : 0, banks);
}
static void put(const fs::path& p, const void* d, size_t n) { std::ofstream f(p, std::ios::binary); f.write(static_cast<const char*>(d), std::streamsize(n)); std::printf("%s\n", p.string().c_str()); }
int main(int argc, char** argv) {
    std::vector<std::string> a; bool factory = false; for (int i = 1; i < argc; ++i) if (std::string(argv[i]) == "--factory") factory = true; else a.push_back(argv[i]);
    if (a.empty() || !((a[0] == "suite" && a.size() >= (factory ? 3u : 2u)) || (a[0] == "render" && a.size() >= 3) || (a[0] == "compare" && a.size() >= 4))) { std::printf("ws_ab suite <folder> [ROM folder] [--factory]\nws_ab render <ROM folder> <out.wav> [rate] [--factory]\nws_ab compare <reference.wav> <ROM folder> <report.md> [--factory]\n--factory: factory performances from your SR firmware, instead of the diagnostic bank\n"); return 2; }
    Control c; if (a[0] == "suite" ? a.size() > 2 : true) assets(c, a[0] == "render" ? a[1].c_str() : a[2].c_str()); const AbSuite s = factory ? factorySuite(c) : diagnosticSuite(c.library()); if (s.tests.empty()) { std::printf("no performance has all its waves\n"); return 1; }
    if (a[0] == "suite") {
        const fs::path d = a[1]; fs::create_directories(d); const std::string n = factory ? "WS-AB-FACTORY" : "WS-AB-SUITE"; if (!factory) { const auto x = dumpBank(c.library(), 0); put(d / (n + ".syx"), x.data(), x.size()); } const auto m = s.midiFile(); put(d / (n + ".mid"), m.data(), m.size()); const auto t = s.manifest(); put(d / (n + ".csv"), t.data(), t.size()); std::printf("%zu tests, %.0f seconds\n", s.tests.size(), s.length); return 0;
    }
    if (!c.waveSet()->loaded) { std::printf("No PCM waves: the four EX expansion ROMs are needed for this side of the comparison.\n"); return 1; }
    if (a[0] == "render") { const bool ok = writeWav(a[2], renderSuite(c, s, a.size() > 3 ? std::stod(a[3]) : 48000)); std::printf(ok ? "%s written\n" : "%s: cannot write\n", a[2].c_str()); return ok ? 0 : 1; }
    AbAudio ref; std::string e; if (!readWav(a[1], ref, e)) { std::printf("%s\n", e.c_str()); return 1; } const auto r = compare(s, ref, renderSuite(c, s, ref.rate)); const auto md = r.markdown(fs::path(a[1]).filename().string()), csv = r.csv(); put(a[3], md.data(), md.size()); put(fs::path(a[3]).replace_extension(".csv"), csv.data(), csv.size());
    std::printf("match %d, near %d, differ %d, not measured %d; offset %.1f ms, gain %+.2f dB\n", r.count(0), r.count(1), r.count(2), r.count(3) + r.count(4), r.offset * 1000, r.gainDb); return 0;
}
