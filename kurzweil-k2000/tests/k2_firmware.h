#pragma once
// Reading the ROM folder (made by tools/get_roms.py), for the tests and k2emu.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "k2/machine.h"

inline std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

// os: "1.0C" or "3.87C"
inline k2::Roms loadRoms(const std::string& dir, const std::string& os = "1.0C") {
    const std::string eng = dir + (os == "3.87C" ? "/eng387" : "/eng");
    k2::Roms r{readFile(eng + "_hi.bin"), readFile(eng + "_lo.bin"), readFile(dir + "/su_hi.bin"),
               readFile(dir + "/su_lo.bin"), readFile(dir + "/lcd_font.bin"), {}, readFile(dir + "/fx.bin"), {}, {}};
    for (size_t i = 0; i < 8; ++i) r.pcm[i] = readFile(dir + "/pcm" + char('1' + i / 2) + (i & 1 ? "l" : "h") + ".bin");
    for (size_t i = 0; i < 4; ++i) {
        r.rm1[i] = readFile(dir + "/rm1_" + char('1' + i) + ".bin");
        r.rm2[i] = readFile(dir + "/rm2_" + char('1' + i) + ".bin");
    }
    return r;
}

inline std::vector<uint8_t> engineImage(const k2::Roms& r) {
    std::vector<uint8_t> v(r.engHi.size() + r.engLo.size());
    for (size_t i = 0; i < v.size() / 2; ++i) {
        v[2 * i] = r.engHi[i];
        v[2 * i + 1] = r.engLo[i];
    }
    return v;
}

inline uint32_t be16(const std::vector<uint8_t>& v, size_t p) { return uint32_t(v[p] << 8 | v[p + 1]); }

// Where the DSP program is: 64 records of chip, routine and eight words. v1.0C: $43716, v3.87C: $91F60.
inline size_t microcodeAt(const std::vector<uint8_t>& d) {
    for (size_t p : {size_t(0x43716), size_t(0x91F60)})
        if (d.size() > p + 64 * 36 + 2 && be16(d, p) == 1 && be16(d, p + 2) < 32 && be16(d, p + 64 * 36) == 0xFFFF) return p;
    std::abort();
}

// The DSP program that the OS loads at boot: [chip * 32 + routine].
inline std::vector<std::array<uint32_t, 8>> romMicrocode(const k2::Roms& roms) {
    const std::vector<uint8_t> d = engineImage(roms);
    std::vector<std::array<uint32_t, 8>> out(64);
    for (size_t p = microcodeAt(d); be16(d, p) != 0xFFFF; p += 36)
        for (size_t i = 0; i < 8; ++i)
            out[(be16(d, p) - 1) * 32 + be16(d, p + 2)][i] = be16(d, p + 4 + 4 * i) << 16 | be16(d, p + 6 + 4 * i);
    return out;
}

// How the four rows of a voice are wired: [algorithm 1..31][row] = {input bus, output bus}; input 6 = the row before.
inline std::vector<std::array<std::array<int, 2>, 4>> romAlgorithms(const k2::Roms& roms) {
    const std::vector<uint8_t> d = engineImage(roms);
    std::vector<std::array<std::array<int, 2>, 4>> out(32);
    size_t o = microcodeAt(d) + 0x904;
    for (int n = 0; n < 31; ++n, o += be16(d, o + 2)) {
        const size_t p = o + 4 + be16(d, o + 4) + 2;
        for (size_t q = p + 6; q < p + 30; q += 6) {
            const uint32_t slot = be16(d, q) / 8 - 1, bits = be16(d, q + 4);
            out[be16(d, o) & 255][slot] = {int(bits >> 4 & 7), int(bits >> 1 & 7)};
        }
    }
    return out;
}

#ifdef K2_ROM_DIR
#include "check.h"
#include "disk_host.h"
#include "app/rom_id.h"
#include "k2/buttons.h"
#include "own_bank.h"

// What a test needs besides an engine ROM. V1: OS v1.0C, whose engine ROMs hold factory programs. V3: v3.87C.
enum Need { Any = 0, Setup = 1, Pcm = 2, Effects = 4, Font = 8, V1 = 16, V3 = 32, Factory = Setup | Pcm };

// The version the general tests run on: v1.0C when all its ROMs are there, as in every version before 1.5.0, else v3.87C.
inline std::string testOs() {
    static const std::string os = [] {
        const k2::Roms r = loadRoms(K2_ROM_DIR);
        return std::string(!r.engHi.empty() && !r.engLo.empty() ? "1.0C" : "3.87C");
    }();
    return os;
}

// True when all of it is there; else the test is blocked, and says for want of what.
inline bool need(int what, const std::string& os = testOs()) {
    k2::Roms r = loadRoms(K2_ROM_DIR, os);
    std::vector<std::string> missing;
    if (r.engHi.empty() || r.engLo.empty() || ((what & V1) && os != "1.0C") || ((what & V3) && os != "3.87C"))
        missing.push_back(what & V1 ? "engine ROM v1.0C" : what & V3 || os == "3.87C" ? "engine ROM v3.87C" : "an engine ROM");
    const auto e = k2::app::emptySockets(r);
    if ((what & Setup) && e.setup && os != "1.0C") missing.push_back("setup ROM");
    if ((what & Pcm) && e.pcm) missing.push_back("sample ROMs");
    if ((what & Effects) && e.fx) missing.push_back("effects ROM");
    if ((what & Font) && e.font) missing.push_back("LCD font ROM");
    if (missing.empty()) return true;
    std::string text;
    for (const auto& m : missing) text += (text.empty() ? "" : ", ") + m;
    BLOCKED(text);
    return false;
}

// The ROMs for a machine, with empty sockets for what is missing.
inline k2::Roms socketRoms(const std::string& os = testOs()) {
    k2::Roms r = loadRoms(K2_ROM_DIR, os);
    k2::app::emptySockets(r);
    return r;
}

// A powered-on machine, or null and the test is blocked when its ROMs are not there.
inline std::unique_ptr<k2::Machine> firmwareMachine(const std::string& os = testOs(), int what = Any) {
    if (!need(what, os)) return nullptr;
    std::string err;
    auto m = k2::Machine::create(socketRoms(os), err);
    if (m) {
        m->powerOn();
    } else {
        std::printf("  FAIL %s\n", err.c_str());
        ++ens_test::failures();
    }
    return m;
}

using k2::Button;

constexpr uint64_t kMs = 16'000;

inline bool shows(const k2::Machine& m, const char* text) { return m.screen().find(text) != std::string::npos; }

// Runs until the program page has settled, 180 s of machine time at most; false if it never shows.
inline bool toProgramPage(k2::Machine& m) {
    for (int i = 0; i < 180; ++i) {
        m.run(1000 * kMs);
        if (!shows(m, "ProgramMode")) continue;
        m.run(1000 * kMs);
        return true;
    }
    return false;
}

inline void press(k2::Machine& m, k2::Button b) {
    const auto code = uint8_t(b);
    m.scanner.button(code, true);
    m.run(100 * kMs);
    m.scanner.button(code, false);
    m.run(200 * kMs);
}

inline bool hardReset(k2::Machine& m) {
    m.run(3000 * kMs);
    if (shows(m, "HARD RESET")) press(m, Button::Enter);
    return toProgramPage(m);
}

inline bool noFactoryBank(const std::string& os = testOs()) {
    k2::Roms r = loadRoms(K2_ROM_DIR, os);
    return os != "1.0C" && k2::app::emptySockets(r).setup;
}

// Memory right after a hard reset (v3.87C with blank memory does it at once, v1.0C asks first), without factory programs in the
// ROMs with the tests' own bank (own_bank.h). Made once; processes of one test run share it through the file K2_SAVED_RAM.
struct Saved {
    std::vector<uint8_t> ram;
    std::vector<int16_t> samples;
};
inline Saved makeSaved(const std::string& os) {
    const char* shared = std::getenv("K2_SAVED_RAM");
    const std::string file = shared ? shared + os : std::string();
    Saved v;
    if (!file.empty()) v.ram = readFile(file);
    if (!v.ram.empty()) {
        const auto bytes = readFile(file + ".smp");
        for (size_t i = 0; i + 1 < bytes.size(); i += 2) v.samples.push_back(int16_t(bytes[i] | bytes[i + 1] << 8));
        return v;
    }
    auto m = firmwareMachine(os);
    if (m && hardReset(*m)) {
        if (noFactoryBank(os)) CHECK(vast::loadOwnBank(*m));
        v.ram = m->ram();
        v.samples = m->samples();
    }
    if (!file.empty()) {
        std::vector<uint8_t> bytes;
        for (int16_t x : v.samples) bytes.push_back(uint8_t(x)), bytes.push_back(uint8_t(uint16_t(x) >> 8));
        std::ofstream(file + ".smp", std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(v.ram.data()), std::streamsize(v.ram.size()));
    }
    return v;
}
inline const Saved& saved(const std::string& os = testOs()) {
    static std::map<std::string, Saved> all;
    auto i = all.find(os);
    if (i == all.end()) i = all.emplace(os, makeSaved(os)).first;
    return i->second;
}
inline const std::vector<uint8_t>& savedRam() { return saved().ram; }
inline const std::vector<uint8_t>& savedRam387() { return saved("3.87C").ram; }
inline const std::vector<int16_t>& savedSamples() { return saved().samples; }

// A machine on its program page, started from saved battery RAM.
inline std::unique_ptr<k2::Machine> running(const std::string& os = testOs(), int what = Any) {
    auto m = firmwareMachine(os, what);
    if (!m) return m;
    CHECK(m->setRam(saved(os).ram) && m->setSamples(saved(os).samples));
    m->powerOn();
    m->run(4000 * kMs);
    CHECK(shows(*m, "ProgramMode"));
    return m;
}

// A machine with its disks; the answers come within a millisecond.
struct Studio {
    std::unique_ptr<k2::Machine> m;
    DiskHost disks[3];
    explicit Studio(const std::string& os = "3.87C", int what = Any) : m(running(os, what)) {}
    void insert(k2::Drive d, std::vector<uint8_t> image, bool readOnly = false, bool cd = false) {
        disks[int(d)].insert(std::move(image), readOnly, cd);
        m->insert(d, disks[int(d)].medium);
    }
    void run(int ms) {
        for (; ms > 0; --ms) {
            m->run(kMs);
            for (int d = 0; d < 3; ++d) disks[d].serve(m->port(k2::Drive(d)));
        }
    }
    void press(Button b) {
        m->scanner.button(uint8_t(b), true);
        run(100);
        m->scanner.button(uint8_t(b), false);
        run(200);
    }
    bool wait(const char* text, int seconds) {  // until the screen shows it
        for (int i = 0; i < seconds * 10 && !shows(*m, text); ++i) run(100);
        if (shows(*m, text)) return true;
        std::printf("  no \"%s\":\n%s", text, m->screen().c_str());
        return false;
    }
};
#endif
