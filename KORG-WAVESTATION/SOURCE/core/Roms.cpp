#include "Roms.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
namespace ws {
Model modelOfRomSet(const std::string& s) { return s.rfind("SR", 0) == 0 ? Model::SR : s.rfind("A/D", 0) == 0 ? Model::AD : Model::EX; }

RomCheck RomManager::add(std::string name, std::vector<uint8_t> data) {
    auto f = identifyRom(std::move(name), std::move(data)); RomCheck r; char b[64];
    std::snprintf(b, sizeof b, "%zu bytes, CRC32 %08x", f.data.size(), f.crc);
    if (f.info) r = { RomStatus::Verified, std::string(f.info->set) + " / " + f.info->part + ": verified (" + b + ")" };
    else {
        const RomInfo* named = nullptr; for (const auto& k : kKnownRoms) if (f.name.find(k.part) != std::string::npos) named = &k;
        const bool undumped = f.name.find("m37450m4") != std::string::npos;
        if (named) r = { RomStatus::WrongContents, f.name + ": named like " + named->part + " but " + (named->size != f.data.size() ? "the size differs (expected " + std::to_string(named->size) + ")" : "its checksum differs") + "; " + b };
        else if (undumped) r = { RomStatus::Unknown, f.name + ": panel processor ROM; no reference checksum exists, stored unverified (" + b + ")" };
        else r = { RomStatus::Unknown, f.name + ": not a known Wavestation ROM (" + b + ")" };
    }
    std::erase_if(files, [&](const RomFile& o) { return (f.info && o.info == f.info) || (!f.info && o.name == f.name); });
    files.push_back(std::move(f)); return r;
}
std::vector<RomManager::SetStatus> RomManager::status() const {
    std::vector<SetStatus> v;
    for (const auto& k : kKnownRoms) {
        auto it = std::find_if(v.begin(), v.end(), [&](auto& s) { return s.set == k.set; });
        if (it == v.end()) { v.push_back({ k.set, modelOfRomSet(k.set), k.kind, 0, 0, {} }); it = v.end() - 1; }
        ++it->parts; const bool have = std::any_of(files.begin(), files.end(), [&](auto& f) { return f.info == &k; }); if (have) ++it->present; else it->missing.push_back(k.part);
    }
    return v;
}
std::vector<Model> RomManager::detectedModels() const { std::vector<Model> v; for (const auto& s : status()) if (s.kind == RomKind::System && s.complete()) v.push_back(s.model); return v; }
MemoryRegion RomManager::image(const std::string& set) const {
    MemoryRegion r; r.name = set; size_t size = 0;
    for (const auto& k : kKnownRoms) if (set == k.set) { size = std::max(size, size_t(k.offset) + size_t(k.size - 1) * size_t(k.step) + 1); if (k.kind == RomKind::System) r.base = 0xC00000; }
    r.data.assign(size, 0xFF);
    for (const auto& k : kKnownRoms) if (set == k.set) {
        const auto it = std::find_if(files.begin(), files.end(), [&](auto& f) { return f.info == &k; }); r.loaded.push_back(it != files.end());
        if (it != files.end()) for (size_t i = 0; i < it->data.size(); ++i) r.data[size_t(k.offset) + i * size_t(k.step)] = it->data[i];
    }
    return r;
}
RomManager::Firmware RomManager::inspectFirmware(const std::string& set) const { return inspectImage(image(set)); }
RomManager::Firmware RomManager::inspectImage(const MemoryRegion& m) {
    Firmware f; f.set = m.name; if (m.data.size() < 8 || m.base == 0) { f.notes.push_back("not a system ROM set"); return f; }
    if (std::find(m.loaded.begin(), m.loaded.end(), false) != m.loaded.end()) { f.notes.push_back("system ROM parts missing"); return f; }
    // The H16 starts by reading two 32-bit words, stack pointer then program counter, of which 24 bits are used (MAME, hd641016.cpp).
    auto l = [&](size_t a) { return uint32_t(m.data[a]) << 24 | uint32_t(m.data[a + 1]) << 16 | uint32_t(m.data[a + 2]) << 8 | m.data[a + 3]; };
    f.initialSp = l(0); f.initialPc = l(4);
    if (const auto first = m.data[0]; std::all_of(m.data.begin(), m.data.end(), [&](uint8_t b) { return b == first; })) { f.notes.push_back("blank image"); return f; }
    const uint32_t pc = f.initialPc & 0xFFFFFF; if (pc >= 8 && (pc < m.base || pc - m.base >= m.data.size())) { f.notes.push_back("the start address lies outside the ROM"); return f; }
    f.valid = true; return f;
}
std::string RomManager::report() const {
    std::ostringstream o; o << "ROM sets\n";
    for (const auto& s : status()) { o << "  " << s.set << (s.kind == RomKind::System ? " (firmware)" : " (PCM)") << ": " << s.present << "/" << s.parts; if (!s.complete()) { o << "  missing:"; for (auto& m : s.missing) o << " " << m; } o << "\n"; }
    for (auto* u : kUndumpedParts) o << "  " << u << ": panel processor, no verified dump is known; not needed\n";
    o << "Loaded files\n"; if (files.empty()) o << "  none\n";
    for (const auto& f : files) { char b[24]; std::snprintf(b, sizeof b, "%08x", f.crc); o << "  " << f.name << "\n    size " << f.data.size() << "  crc32 " << b << "\n    sha1 " << f.sha1 << "\n    sha256 " << f.sha256 << "\n    " << (f.info ? std::string("verified: ") + f.info->set + " / " + f.info->part : "unverified") << "\n"; }
    return o.str();
}

static std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> v(1); bool q = false; for (char c : line) { if (c == '"') q = !q; else if (c == ',' && !q) v.emplace_back(); else if (c != '\r') v.back() += c; }
    for (auto& s : v) { const auto a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t"); s = a == std::string::npos ? "" : s.substr(a, b - a + 1); } return v;
}
WaveMapFile parseWaveMap(const std::string& csv) {
    WaveMapFile r; std::istringstream in(csv); std::string line; std::vector<std::string> head; int no = 0;
    while (std::getline(in, line)) {
        ++no; if (line.empty() || line[0] == '#' || line == "\r") continue; auto c = splitCsv(line); if (head.empty()) { head = c; if (std::find(head.begin(), head.end(), "wave") == head.end()) { r.errors.push_back("line 1: no 'wave' column"); return r; } continue; }
        MapEntry e; bool ok = true;
        for (size_t i = 0; i < std::min(c.size(), head.size()); ++i) {
            const auto& h = head[i]; const auto& s = c[i]; if (s.empty()) continue; char* end = nullptr;
            auto integer = [&](int& d) { const long v = std::strtol(s.c_str(), &end, 0); if (*end) { ok = false; r.errors.push_back("line " + std::to_string(no) + ": bad number '" + s + "' in " + h); } else d = int(v); };
            auto real = [&](double& d) { const double v = std::strtod(s.c_str(), &end); if (*end || !std::isfinite(v)) { ok = false; r.errors.push_back("line " + std::to_string(no) + ": bad number '" + s + "' in " + h); } else d = v; };
            if (h == "wave") integer(e.wave); else if (h == "rom") e.rom = s; else if (h == "offset") integer(e.offset); else if (h == "length") integer(e.length); else if (h == "loopStart") integer(e.loopStart); else if (h == "loopEnd") integer(e.loopEnd);
            else if (h == "format") e.format = s; else if (h == "rate") real(e.rate); else if (h == "root") real(e.root); else if (h == "hiKey") integer(e.hiKey); else if (h == "alternating") e.alternating = s == "1" || s == "true"; else if (h == "fixed") e.fixed = s == "1"; else if (h == "level" || h == "cutoff") { double g = 0; real(g); (h == "level" ? e.level : e.cutoff) = float(g); } else if (h == "gain") { double g = 1; real(g); e.gain = float(g); } else if (h == "name") r.names[e.wave] = s;
        }
        if (e.rate < 1000 || e.rate > 400000) { ok = false; r.errors.push_back("line " + std::to_string(no) + ": rate out of range"); }
        if (ok) r.entries.push_back(e);
    }
    return r;
}

WavData parseWav(std::span<const uint8_t> d) {
    WavData r; auto u32 = [&](size_t i) { return uint32_t(d[i] | d[i + 1] << 8 | d[i + 2] << 16) | uint32_t(d[i + 3]) << 24; }; auto u16 = [&](size_t i) { return d[i] | d[i + 1] << 8; }; auto tag = [&](size_t i, const char* t) { return std::equal(t, t + 4, d.begin() + long(i)); };
    if (d.size() < 44 || !tag(0, "RIFF") || !tag(8, "WAVE")) { r.error = "not a WAV file"; return r; }
    int fmt = 0, ch = 0, bits = 0; size_t dataAt = 0, dataLen = 0;
    for (size_t i = 12; i + 8 <= d.size();) {
        const size_t len = u32(i + 4), at = i + 8; if (len > d.size() - at) { if (tag(i, "data")) { dataAt = at; dataLen = d.size() - at; } break; }
        if (tag(i, "fmt ") && len >= 16) { fmt = u16(at); ch = u16(at + 2); r.rate = u32(at + 4); bits = u16(at + 14); if (fmt == 0xFFFE && len >= 26) fmt = u16(at + 24); }
        else if (tag(i, "data")) { dataAt = at; dataLen = len; }
        else if (tag(i, "smpl") && len >= 36) { r.root = u32(at + 12) - double(u32(at + 16)) / 4294967296.0; if (u32(at + 28) > 0 && len >= 60) { r.alternating = u32(at + 40) == 1; r.loopStart = int(u32(at + 44)); r.loopEnd = int(u32(at + 48)) + 1; } }
        i = at + len + (len & 1);
    }
    const bool fl = fmt == 3 && bits == 32, pcm = fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32);
    if (!(fl || pcm) || ch < 1 || ch > 8 || r.rate < 1000 || r.rate > 400000 || !dataLen) { r.error = "unsupported WAV format"; return r; }
    const size_t bytes = size_t(bits / 8), frame = bytes * size_t(ch), n = dataLen / frame; r.samples.resize(n);
    for (size_t k = 0; k < n; ++k) { const size_t p = dataAt + k * frame; float x; if (fl) { const uint32_t v = u32(p); std::memcpy(&x, &v, 4); if (!std::isfinite(x)) x = 0; } else if (bits == 8) x = float(d[p] - 128) / 128; else { uint32_t v = 0; for (size_t b = 0; b < bytes; ++b) v |= uint32_t(d[p + b]) << (32 - bits + int(8 * b)); x = float(int32_t(v)) / 2147483648.0f; } r.samples[k] = x; }
    if (r.loopStart < 0 || r.loopEnd > int(n) || r.loopEnd <= r.loopStart) r.loopStart = r.loopEnd = -1;
    return r;
}
bool parseWaveFileName(const std::string& s, int& wave, int& hi) {
    size_t i = 0; int n = 0; while (i < s.size() && i < 4 && s[i] >= '0' && s[i] <= '9') n = n * 10 + (s[i++] - '0');
    if (i == 0 || n < kFirstWave || n >= kInput1Wave) return false;
    wave = n; hi = 127; if (i + 2 < s.size() && s[i] == '_' && (s[i + 1] == 'k' || s[i + 1] == 'K')) hi = std::clamp(std::atoi(s.c_str() + i + 2), 0, 127); return true;
}
std::shared_ptr<const WaveSet> buildFromWavs(std::vector<NamedWav> files, std::vector<std::string>& errors) {
    auto set = std::make_shared<WaveSet>(); set->label = "USER WAVE SET"; set->waves.resize(size_t(kInput2Wave + 1));
    for (auto& f : files) {
        int w = 0, hi = 127; if (!parseWaveFileName(f.name, w, hi)) { errors.push_back(f.name + ": file name does not start with a wave number (32-515)"); continue; }
        if (!f.data.error.empty()) { errors.push_back(f.name + ": " + f.data.error); continue; }
        Sample s; s.d = std::move(f.data.samples); s.rate = f.data.rate; s.root = f.data.root; s.finish(f.data.loopStart, f.data.loopEnd, f.data.loopStart >= 0, f.data.alternating);
        auto& q = set->waves[size_t(w)]; if (q.zones.empty()) ++set->loaded;
        set->samples.push_back(std::move(s)); q.zones.push_back({ hi, int(set->samples.size()) - 1 });
    }
    for (auto& w : set->waves) std::sort(w.zones.begin(), w.zones.end(), [](auto& a, auto& b) { return a.hiKey < b.hiKey; });
    return set;
}
}
