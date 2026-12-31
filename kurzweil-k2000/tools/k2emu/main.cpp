// k2emu: runs the K2000 without a window. Options are carried out in the order given.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include "app/image.h"
#include "disk_host.h"
#include "k2/buttons.h"
#include "k2/output.h"
#include "k2_firmware.h"

namespace {

constexpr uint64_t kMs = 16000;

const char* const kUsage =
    "usage: k2emu [options, carried out in order]\n"
    "  --roms DIR      ROM folder (default roms)\n"
    "  --os VERSION    3.87C (default) or 1.0C\n"
    "  --ram-in FILE   load battery RAM, then power on\n"
    "  --ram-out FILE  save battery RAM\n"
    "  --run MS        run for MS milliseconds of machine time\n"
    "  --press BUTTON  press for 100 ms, then run 200 ms: a name (enter, plus, edit, 1, ...) or a two-digit hex code\n"
    "  --wheel N       turn the wheel by N clicks, then run 200 ms\n"
    "  --key NOTE VEL  key message (hex; velocity 0 = up), then run 200 ms\n"
    "  --midi HEX      bytes for MIDI In, such as 903C64 (note on); they arrive during the next --run\n"
    "  --wav FILE      record everything from here on: 48 kHz stereo, 32-bit float\n"
    "  --floppy FILE   put in a floppy image, or K2000 files (FILE+FILE...), or \"new\"; what the OS writes stays in memory\n"
    "  --scsi0, --scsi1 FILE  the same for a hard disk; --cd0, --cd1 FILE  a CD image, 2048 or 2352 bytes a sector\n"
    "  --floppy-out, --scsi0-out, --scsi1-out FILE  save the disk as it is now\n"
    "  --dry           leave the effects unit out of what is recorded\n"
    "  --no-sleep      work out finished voices too, to check that nobody hears them\n"
    "  --screen        print the screen\n"
    "  --log FILE      write every device access from here on to FILE\n"
    "  --where         the ten most-run addresses of the last second\n"
    "  --sent          the bytes the OS sent to the panel processor\n";

int fail(const std::string& why) {
    std::fprintf(stderr, "k2emu: %s\n", why.c_str());
    return 1;
}

// Stereo float WAV; the sizes are filled in at the end.
class Wav {
public:
    bool open(const char* path) {
        file_ = std::fopen(path, "wb");
        header();
        return file_ != nullptr;
    }
    bool isOpen() const { return file_ != nullptr; }
    void add(const double (*in)[8], int frames) {
        for (int i = 0; i < frames; ++i) {
            float v[2];
            output_.process(in[i], v);
            for (float x : v) {
                uint32_t bits;
                std::memcpy(&bits, &x, 4);
                put(bits, 4);
                peak_ = std::max(peak_, std::fabs(x));
            }
        }
        frames_ += uint32_t(frames);
    }
    bool close() {  // false when the disk was full
        std::rewind(file_);
        header();
        const bool good = !std::ferror(file_);
        std::printf("%.2f s, peak %.3f\n", frames_ / 48000., double(peak_));
        return std::fclose(file_) == 0 && good;
    }

private:
    void put(uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) std::fputc(int(v >> 8 * i & 255), file_);
    }
    void header() {
        if (!file_) return;
        const uint32_t size = frames_ * 8;
        std::fputs("RIFF", file_);
        put(36 + size, 4);
        std::fputs("WAVEfmt ", file_);
        put(16, 4);
        put(3, 2);  // float
        put(2, 2);
        put(48000, 4);
        put(48000 * 8, 4);
        put(8, 2);
        put(32, 2);
        std::fputs("data", file_);
        put(size, 4);
    }
    std::FILE* file_ = nullptr;
    k2::Output output_;
    uint32_t frames_ = 0;
    float peak_ = 0;
};

// "903C64" -> 3 bytes; empty when it isn't pairs of hex digits.
std::vector<uint8_t> hexBytes(const std::string& s) {
    std::vector<uint8_t> v;
    if (s.size() % 2 || s.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return v;
    for (size_t i = 0; i < s.size(); i += 2) v.push_back(uint8_t(std::strtoul(s.substr(i, 2).c_str(), nullptr, 16)));
    return v;
}

// A disk image, or a disk made of loose files; empty with err.
std::vector<uint8_t> loadDisk(const std::string& spec, bool floppy, bool cd, std::string& err) {
    std::vector<k2::app::DosFile> files;
    for (size_t at = 0; spec != "new" && at < spec.size();) {
        const size_t end = std::min(spec.find('+', at), spec.size());
        const std::string path = spec.substr(at, end - at), ext = path.size() > 4 ? path.substr(path.size() - 4) : "";
        at = end + 1;
        auto data = readFile(path);
        if (data.empty()) {
            err = "cannot read " + path;
            return {};
        }
        if (cd || ext == ".img" || ext == ".IMG" || ext == ".hda") {
            k2::app::Layout l;
            data.resize(std::max<size_t>(data.size(), 16));
            if (!k2::app::imageLayout(data.size(), cd, data.data(), l, err)) return {};
            const size_t block = cd ? 2048 : 512;
            for (size_t i = 0; i * l.stride < data.size(); ++i)
                std::copy_n(data.begin() + std::ptrdiff_t(i * l.stride + l.skip), block, data.begin() + std::ptrdiff_t(i * block));
            data.resize(size_t(l.sectors) * 512);
            return data;
        }
        files.push_back({path.substr(path.find_last_of("/\\") + 1), std::move(data)});
    }
    return k2::app::dosDisk(files, floppy ? 2880 : 0, err);
}

}  // namespace

int main(int argc, char** argv) {
    std::string romDir = "roms", os = "3.87C";
    std::unique_ptr<k2::Machine> m;
    std::map<uint32_t, int> pcs;
    std::FILE* log = nullptr;

    DiskHost disks[3];  // floppy, SCSI 0, SCSI 1
    Wav wav;
    const auto advance = [&](uint64_t ms) {
        double block[48][8];
        if (!wav.isOpen() && !disks[0].medium.id && !disks[1].medium.id && !disks[2].medium.id) return m->run(ms * kMs);
        for (; ms; --ms) {
            if (wav.isOpen()) {
                m->render(block, 48);
                wav.add(block, 48);
            } else {
                m->run(kMs);
            }
            for (int d = 0; d < 3; ++d) disks[d].serve(m->port(k2::Drive(d)));
        }
    };
    const auto run = [&](uint64_t ms) {
        const uint64_t last = std::min<uint64_t>(ms, 1000);
        advance(ms - last);
        pcs.clear();
        m->cpu.onInstruction = [&](uint32_t pc) { ++pcs[pc]; };
        advance(last);
        m->cpu.onInstruction = nullptr;
    };

    for (int i = 1; i < argc; ++i) {
        const std::string opt = argv[i];
        const bool takes = opt == "--roms" || opt == "--os" || opt == "--ram-in" || opt == "--ram-out" || opt == "--run" ||
                           opt == "--press" || opt == "--wheel" || opt == "--key" || opt == "--log" ||
                           opt == "--midi" || opt == "--wav" || opt == "--floppy" || opt == "--floppy-out" || opt == "--scsi0" || opt == "--scsi1" ||
                           opt == "--cd0" || opt == "--cd1" || opt == "--scsi0-out" || opt == "--scsi1-out";
        if (i + (opt == "--key" ? 2 : takes ? 1 : 0) >= argc) {
            std::fputs(kUsage, stderr);
            return 2;
        }
        if (opt == "--roms") {
            romDir = argv[++i];
            continue;
        }
        if (opt == "--os") {
            os = argv[++i];
            if (os != "1.0C" && os != "3.87C") return fail("--os " + os + ": expected 1.0C or 3.87C");
            if (m) return fail("--os goes before the options that need the machine");
            continue;
        }
        if (!m) {
            std::string err;
            const k2::Roms roms = loadRoms(romDir, os);
            m = k2::Machine::create(roms, err);
            if (!m) return fail(romDir + "/" + err);
            if (!k2::knownFxRom(roms)) return fail(romDir + "/fx.bin: not the K2000's effects ROM");
            m->powerOn();
        }
        if (opt == "--ram-in") {
            const std::string path = argv[++i];
            const auto ram = readFile(path);
            if (ram.size() == 0x40000)
                return fail(path + ": saved by an older version, without the effects unit's memory. It stays as it is. Make a new one:\n"
                                   "k2emu --run 3000 --press enter --run 45000 --ram-out new.nv");
            if (!m->setRam(ram))
                return fail(path + ": " + std::to_string(ram.size()) + " bytes, expected " + std::to_string(m->ram().size()));
            m->powerOn();
        } else if (opt == "--ram-out") {
            std::ofstream f(argv[++i], std::ios::binary);
            const auto ram = m->ram();
            f.write(reinterpret_cast<const char*>(ram.data()), std::streamsize(ram.size()));
            if (!f.flush()) return fail(std::string("cannot write ") + argv[i]);
        } else if (opt == "--run") {
            const std::string ms = argv[++i];
            if (ms.empty() || ms.size() > 9 || ms.find_first_not_of("0123456789") != std::string::npos) {
                std::fprintf(stderr, "k2emu: --run %s: expected milliseconds, up to 999999999\n", ms.c_str());
                return 2;
            }
            run(std::strtoull(ms.c_str(), nullptr, 10));
        } else if (opt == "--press") {
            const std::string name = argv[++i];
            char* end = nullptr;
            unsigned long value = name.size() > 1 ? std::strtoul(name.c_str(), &end, 16) : 256;  // two digits: a code
            if (end && *end) value = 256;
            for (const auto& b : k2::kButtons)
                if (name == b.name) value = unsigned(b.code);
            if (value > 0x7F) return fail("unknown button " + name);
            const auto code = uint8_t(value);
            m->scanner.button(code, true);
            run(100);
            m->scanner.button(code, false);
            run(200);
        } else if (opt == "--wheel") {
            m->scanner.wheel(std::atoi(argv[++i]));
            run(200);
        } else if (opt == "--key") {
            const auto note = uint8_t(std::strtoul(argv[++i], nullptr, 16));
            m->scanner.key(note, uint8_t(std::strtoul(argv[++i], nullptr, 16)));
            run(200);
        } else if (opt == "--midi") {
            const auto bytes = hexBytes(argv[++i]);
            if (bytes.empty()) {
                std::fprintf(stderr, "k2emu: --midi %s: expected pairs of hex digits\n", argv[i]);
                return 2;
            }
            if (!m->midi(bytes.data(), int(bytes.size()))) return fail("--midi: too much is waiting");
        } else if (opt == "--wav") {
            if (wav.isOpen()) return fail("--wav: only one file");
            if (!wav.open(argv[++i])) return fail(std::string("cannot write ") + argv[i]);
        } else if (opt == "--floppy" || opt == "--scsi0" || opt == "--scsi1" || opt == "--cd0" || opt == "--cd1") {
            const int d = opt == "--floppy" ? 0 : opt.back() - '0' + 1;
            const bool cd = opt[2] == 'c';
            std::string err;
            auto image = loadDisk(argv[++i], d == 0, cd, err);
            if (image.empty()) return fail(err);
            disks[d].insert(std::move(image), cd, cd);
            m->insert(k2::Drive(d), disks[d].medium);
        } else if (opt == "--floppy-out" || opt == "--scsi0-out" || opt == "--scsi1-out") {
            const DiskHost& floppy = disks[opt == "--floppy-out" ? 0 : opt[6] - '0' + 1];
            std::ofstream f(argv[++i], std::ios::binary);
            f.write(reinterpret_cast<const char*>(floppy.image.data()), std::streamsize(floppy.image.size()));
            if (!f.flush()) return fail(std::string("cannot write ") + argv[i]);
        } else if (opt == "--dry") {
            m->effects = false;
        } else if (opt == "--no-sleep") {
            m->hobbes.sleeps = false;
        } else if (opt == "--screen") {
            std::printf("%s", m->screen().c_str());
        } else if (opt == "--log") {
            log = std::fopen(argv[++i], "w");
            if (!log) return fail(std::string("cannot write ") + argv[i]);
            m->onDevice = [&log](const k2::BusEvent& e) {
                std::fprintf(log, "%.5f %06x %c%d %06x %0*x\n", double(e.cycle) / double(kMs), unsigned(e.pc),
                             e.write ? 'W' : 'R', e.size, unsigned(e.addr), e.size * 2, unsigned(e.value));
            };
        } else if (opt == "--where") {
            std::vector<std::pair<int, uint32_t>> top;
            for (const auto& p : pcs) top.push_back({p.second, p.first});
            std::sort(top.rbegin(), top.rend());
            for (size_t k = 0; k < top.size() && k < 10; ++k) std::printf("%06x %d\n", unsigned(top[k].second), top[k].first);
        } else if (opt == "--sent") {
            for (uint8_t b : m->scanner.heard()) std::printf("%02X ", b);
            std::printf("\n");
        } else {
            std::fputs(kUsage, stderr);
            return 2;
        }
    }
    if (log) std::fclose(log);
    if (wav.isOpen() && !wav.close()) return fail("the WAV file could not be written");
    if (argc < 2) std::fputs(kUsage, stderr);
    return argc < 2 ? 2 : 0;
}
