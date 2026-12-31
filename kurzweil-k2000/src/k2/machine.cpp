#include "k2/machine.h"

#include <algorithm>
#include <cmath>

namespace k2 {

namespace {

constexpr size_t kEngineHalf = 0x80000, kSetupHalf = 0x20000, kFont = 1024, kPcm = 0x100000, kFx = 0x10000;
constexpr size_t kExpansionChip = 0x200000, kSampleBankWords = 0x400000;
constexpr size_t kRamSize = 0x40000;         // 256 KB, repeating within its block
constexpr size_t kPramSize = 0xC0000;        // at $400000
constexpr uint64_t kSerialByte = 5120;       // clocks per byte at 31,250 baud
constexpr int kMidiChannel = 0, kScannerChannel = 1;

std::vector<uint8_t> interleave(const std::vector<uint8_t>& hi, const std::vector<uint8_t>& lo) {
    std::vector<uint8_t> v(hi.size() * 2);
    for (size_t i = 0; i < hi.size(); ++i) {
        v[2 * i] = hi[i];
        v[2 * i + 1] = lo[i];
    }
    return v;
}

// The four expansion chips are 16-bit word-mode devices, each dump holding little-endian words
// (the high byte is the smooth one). Each module is 4M words of the sample ROM. The OS
// addresses the modules in logical 26-bit word space: the base PCM ROM is slot 0, RM-1
// Orchestral slot 4 and RM-2 Contemporary slot 5 (engine $8024 maps those to latch banks
// 4, 6 and 7). The sound chip sees the same logical word addresses.
constexpr size_t kRm1Slot = 4, kRm2Slot = 5;

std::vector<int16_t> words(const std::array<std::vector<uint8_t>, 8>& pcm, const std::array<std::vector<uint8_t>, 4>& rm1,
                           const std::array<std::vector<uint8_t>, 4>& rm2) {
    const bool hasRm1 = !rm1[0].empty(), hasRm2 = !rm2[0].empty();
    const size_t slots = hasRm2 ? kRm2Slot + 1 : hasRm1 ? kRm1Slot + 1 : 1;
    std::vector<int16_t> v(slots * kSampleBankWords, int16_t(-1));
    for (size_t chip = 0; chip < 8; chip += 2)
        for (size_t i = 0; i < kPcm; ++i)
            v[(chip / 2) * kPcm + i] = int16_t(pcm[chip][i] << 8 | pcm[chip + 1][i]);
    const auto put = [&v](const std::array<std::vector<uint8_t>, 4>& chips, size_t slot) {
        size_t w = slot * kSampleBankWords;
        for (const auto& chip : chips)
            for (size_t i = 0; i < chip.size(); i += 2)
                v[w++] = int16_t(uint16_t(chip[i + 1]) << 8 | chip[i]);
    };
    if (hasRm1) put(rm1, kRm1Slot);
    if (hasRm2) put(rm2, kRm2Slot);
    return v;
}

std::array<uint8_t, 1024> fontArray(const std::vector<uint8_t>& v) {
    std::array<uint8_t, 1024> a{};
    std::copy(v.begin(), v.end(), a.begin());
    return a;
}

}  // namespace

bool knownFxRom(const Roms& roms) {
    uint64_t h = 0xCBF29CE484222325u;  // FNV-1a
    for (uint8_t b : roms.fx) h = (h ^ b) * 0x100000001B3u;
    return h == 0xD71224D7D4619104u;
}

std::unique_ptr<Machine> Machine::create(const Roms& r, std::string& err) {
    const struct { const char* name; const std::vector<uint8_t>& data; size_t size; } files[] = {
        {"eng_hi.bin", r.engHi, kEngineHalf}, {"eng_lo.bin", r.engLo, kEngineHalf},
        {"lcd_font.bin", r.font, kFont},
        {"pcm1h.bin", r.pcm[0], kPcm}, {"pcm1l.bin", r.pcm[1], kPcm}, {"pcm2h.bin", r.pcm[2], kPcm},
        {"pcm2l.bin", r.pcm[3], kPcm}, {"pcm3h.bin", r.pcm[4], kPcm}, {"pcm3l.bin", r.pcm[5], kPcm},
        {"pcm4h.bin", r.pcm[6], kPcm}, {"pcm4l.bin", r.pcm[7], kPcm}, {"fx.bin", r.fx, kFx}};
    for (const auto& f : files)
        if (f.data.size() != f.size) {
            err = std::string(f.name) + ": " + (f.data.empty() ? "missing or empty" : std::to_string(f.data.size()) + " bytes") +
                  ", expected " + std::to_string(f.size) + " bytes";
            return nullptr;
        }
    const size_t setupHalf = r.setupHi.size();
    if (setupHalf != r.setupLo.size() || (setupHalf != kSetupHalf && setupHalf != 2 * kSetupHalf && setupHalf != 4 * kSetupHalf)) {
        err = "su_hi.bin/su_lo.bin: expected two equal-size 128 KB, 256 KB or 512 KB Setup ROMs";
        return nullptr;
    }
    const auto checkExpansion = [&err](const std::array<std::vector<uint8_t>, 4>& chips, const char* label) {
        const bool present = std::any_of(chips.begin(), chips.end(), [](const auto& chip) { return !chip.empty(); });
        if (!present) return true;
        for (size_t i = 0; i < chips.size(); ++i)
            if (chips[i].size() != kExpansionChip) {
                err = std::string(label) + " is incomplete: " + label + " chip " + char('1' + i) +
                      (chips[i].empty() ? " is missing" : " has " + std::to_string(chips[i].size()) + " bytes; expected 2097152");
                return false;
            }
        return true;
    };
    if (!checkExpansion(r.rm1, "RM-1 Orchestral") || !checkExpansion(r.rm2, "RM-2 Contemporary")) return nullptr;
    Samples samples(static_cast<int16_t*>(std::calloc(kSampleWords, 2)));  // the pages come when they are used
    if (!samples) {
        err = "not enough memory";
        return nullptr;
    }
    return std::unique_ptr<Machine>(new Machine(r, std::move(samples)));
}

Machine::Machine(const Roms& r, Samples samples)
    : samples_(std::move(samples)), hasRm1_(!r.rm1[0].empty()), hasRm2_(!r.rm2[0].empty()), lcd(fontArray(r.font)),
      calvin(words(r.pcm, r.rm1, r.rm2), samples_.get(), kSampleWords), fx(r.fx), cpu(*this), engine_(interleave(r.engHi, r.engLo)),
      setup_(interleave(r.setupHi, r.setupLo)), ram_(kRamSize), pram_(kPramSize), midi_(kMidiQueue) {}

void Machine::powerOn() {
    io_.reset();
    lcd.reset();
    scanner.reset();
    calvin.reset();
    hobbes.reset();
    fx.reset();
    fdc_.powerOn();
    scsi_.powerOn();
    for (auto& frame : others_) std::fill(frame, frame + 8, 0.);
    latch_ = 0;
    clock_ = target_ = nextScannerByte_ = nextMidiByte_ = made_ = 0;
    midiIn_ = midiOut_ = sentIn_ = sentOut_ = 0;
    scannerHas_ = false;
    cpu.reset();
}

void Machine::insert(Drive d, const Medium& m) {
    if (d == Drive::Floppy) fdc_.insert(m);
    else scsi_.insert(int(d) - int(Drive::Scsi0), m);
}

bool Machine::setRam(const std::vector<uint8_t>& ram) {
    const size_t small = kRamSize + fx.ram().size();
    if (ram.size() != small && ram.size() != small + kPramSize) return false;
    std::copy(ram.begin(), ram.begin() + kRamSize, ram_.begin());
    std::copy(ram.begin() + kRamSize, ram.begin() + std::ptrdiff_t(small), fx.ram().begin());
    std::fill(std::copy(ram.begin() + std::ptrdiff_t(small), ram.end(), pram_.begin()), pram_.end(), uint8_t(0));
    return true;
}

std::vector<int16_t> Machine::samples() const {
    size_t end = 0;
    for (size_t i = 0; i < kPieces; ++i)
        if (used_ >> i & 1) end = (i + 1) * kPieceWords;
    while (end && !samples_[end - 1]) --end;
    return {samples_.get(), samples_.get() + end};
}

bool Machine::setSamples(const std::vector<int16_t>& samples) {
    if (samples.size() > kSampleWords) return false;
    for (size_t i = 0; i < kPieces; ++i) {
        if (used_ >> i & 1) std::fill_n(&samples_[i * kPieceWords], kPieceWords, int16_t(0));
        used_ = (used_ & ~(uint64_t(1) << i)) | uint64_t(i * kPieceWords < samples.size()) << i;
    }
    std::copy(samples.begin(), samples.end(), samples_.get());
    return true;
}

bool Machine::samplePiece(size_t piece, int16_t* out) const {
    if (!(used_ >> piece & 1)) return false;
    std::copy_n(&samples_[piece * kPieceWords], kPieceWords, out);
    return true;
}

std::vector<uint8_t> Machine::ram() const {
    std::vector<uint8_t> v;
    v.reserve(kRamBytes);
    copyRam(v);
    return v;
}

void Machine::copyRam(std::vector<uint8_t>& to) const {
    to.assign(ram_.begin(), ram_.end());
    to.insert(to.end(), fx.ram().begin(), fx.ram().end());
    if (std::any_of(pram_.begin(), pram_.end(), [](uint8_t b) { return b != 0; })) to.insert(to.end(), pram_.begin(), pram_.end());
}

std::string Machine::screen() const {
    std::string s;
    for (int row = 0; row < 8; ++row) s += lcd.line(row) + "\n";
    return s;
}

void Machine::run(uint64_t clocks) {
    target_ += clocks;
    double unheard[8];
    while (clock_ < target_) {
        while (sampleDue()) makeSample(unheard);
        step();
    }
}

void Machine::render(double (*out)[8], int frames, double (*dryA)[2]) {
    for (int i = 0; i < frames; ++i) {
        while (!sampleDue()) step();
        makeSample(out[i], dryA ? dryA[i] : nullptr);
    }
    target_ = std::max(target_, clock_);
}

void Machine::step() {
    cpu.setIpl(io_.ipl());
    const int used = cpu.step();
    clock_ += uint64_t(used);
    io_.advance(used);
    serve();
}

double Machine::convert(double v) {
    constexpr double kStep = Fx::kVoices / 131072;
    return std::clamp(std::floor(v / kStep + .5), -131072., 131071.) * kStep;
}

void Machine::makeSample(double out[8], double* dryA) {
    int32_t voices[Calvin::kVoices];
    bool skip[Calvin::kVoices];
    for (int n = 0; n < Calvin::kVoices; ++n) skip[n] = !hobbes.needsInput(n) || hobbes.asleep(n);
    calvin.sample(voices, skip);  // still advances positions, pitch ramps and noise
    int64_t mixed[8];
    hobbes.sample(voices, mixed);
    for (int i = 0; i < 8; ++i) out[i] = double(mixed[i]) / 2147483648.;
    if (converters)
        for (int i = 0; i < 8; ++i) out[i] = convert(out[i]);
    double a[2];
    fx.sample(out, a);
    double* others = others_[made_++ % Fx::kDelay];
    if (effects) {
        double dry[2] = {out[0], out[1]};
        std::swap_ranges(others + 6, others + 8, dry);
        if (dryA) std::copy(dry, dry + 2, dryA);
        std::copy(a, a + 2, out);
        std::swap_ranges(others, others + 6, out + 2);
    } else if (dryA) {
        std::copy(out, out + 2, dryA);
    }
}

bool Machine::midi(const uint8_t* bytes, int count) {
    if (midiIn_ - midiOut_ + uint32_t(count) > midi_.size()) return false;
    for (int i = 0; i < count; ++i) midi_[midiIn_++ % midi_.size()] = bytes[i];
    return true;
}

bool Machine::midiOut(uint8_t& byte) {
    if (sentIn_ == sentOut_) return false;
    byte = sent_[sentOut_++ % sent_.size()];
    return true;
}

void Machine::serve() {
    int channel;
    uint8_t byte;
    while (io_.transmitted(channel, byte))
        if (channel == kScannerChannel) {  // the panel and the effects unit are on the same line
            scanner.fromOs(byte);
            fx.levels(scanner.dry(), scanner.effect());
            fx.hear(byte);
        } else if (channel == kMidiChannel) {
            if (sentIn_ - sentOut_ == sent_.size()) ++sentOut_;
            sent_[sentIn_++ % sent_.size()] = byte;
        }
    if (midiIn_ != midiOut_ && clock_ >= nextMidiByte_ && io_.receive(kMidiChannel, midi_[midiOut_ % midi_.size()])) {
        ++midiOut_;
        nextMidiByte_ = clock_ + midiGap;
    }
    if (clock_ < nextScannerByte_) return;
    if (!scannerHas_) scannerHas_ = scanner.next(scannerByte_);
    if (scannerHas_ && io_.receive(kScannerChannel, scannerByte_)) {
        scannerHas_ = false;
        nextScannerByte_ = clock_ + kSerialByte;
    }
}

uint8_t* Machine::memory(uint32_t addr, bool write) {
    if (addr < 0x200000) {
        const bool block1 = addr >= 0x100000, swapped = (latch_ & 0x10) != 0;
        if (block1 != swapped) return &ram_[addr & (kRamSize - 1)];
        return write ? nullptr : &engine_[addr & 0xFFFFF];
    }
    if (addr < 0x300000) return write ? nullptr : &setup_[addr & (setup_.size() - 1)];
    if (addr - 0x400000 < kPramSize && addr - io_.base() >= 0x400) return &pram_[addr - 0x400000];
    return nullptr;
}

uint8_t Machine::read8(uint32_t addr) {
    if (const uint8_t* p = memory(addr, false)) return *p;
    return uint8_t(access(addr, 1, false, 0));
}

uint16_t Machine::read16(uint32_t addr) {
    if (const uint8_t* p = memory(addr, false)) return uint16_t(p[0] << 8 | p[1]);
    return access(addr, 2, false, 0);
}

void Machine::write8(uint32_t addr, uint8_t v) {
    if (uint8_t* p = memory(addr, true)) *p = v;
    else access(addr, 1, true, v);
}

void Machine::write16(uint32_t addr, uint16_t v) {
    if (uint8_t* p = memory(addr, true)) {
        p[0] = uint8_t(v >> 8);
        p[1] = uint8_t(v);
    } else {
        access(addr, 2, true, v);
    }
}

uint16_t Machine::access(uint32_t addr, int size, bool write, uint16_t v) {
    if (addr >= 0x800000 && addr - io_.base() >= 0x400 && sampleMemory(addr, size, write, v)) return v;
    const uint16_t result = device(addr, size, write, v);
    if (onDevice) onDevice({clock_, cpu.instructionAddress(), addr, write ? v : result, uint8_t(size), write});
    return result;
}

// 4M words of sample memory at $800000. The low 4 latch bits are word-address bits 25 to 22:
// banks 8 to 15 are the RAM; banks 4, 6 and 7 are the ROMs, holding logical slots 0 (base
// PCM), 4 (RM-1 Orchestral) and 5 (RM-2 Contemporary). A bank whose module is not fitted,
// and banks 0 to 3 and 5, read as open bus.
bool Machine::sampleMemory(uint32_t addr, int size, bool write, uint16_t& v) {
    const uint32_t bank = latch_ & 7, offset = (addr & 0x7FFFFF) >> 1;
    const uint32_t at = bank << 22 | offset;
    if (!(latch_ & 8)) {
        const size_t slot = bank == 4 ? 0 : bank == 6 && hasRm1_ ? kRm1Slot : bank == 7 && hasRm2_ ? kRm2Slot : 8;
        if (slot > kRm2Slot) return false;
        if (!write) v = calvin.rom(uint32_t(slot * kSampleBankWords) + offset);
    } else if (!write) {
        v = uint16_t(samples_[at]);
    } else {
        const uint16_t old = uint16_t(samples_[at]);
        samples_[at] = int16_t(size == 2 ? v : addr & 1 ? (old & 0xFF00) | (v & 0xFF) : (old & 0xFF) | v << 8);
        used_ |= uint64_t(1) << at / kPieceWords;
        sampleWrites_.fetch_add(1, std::memory_order_relaxed);
    }
    if (!write && size == 1) v = addr & 1 ? v & 0xFF : v >> 8;
    return true;
}

// Reads return the value; writes return 0.
uint16_t Machine::device(uint32_t addr, int size, bool write, uint16_t v) {
    if (addr - io_.base() < 0x400) {
        const uint32_t o = addr - io_.base();
        if (!write) return size == 1 ? io_.read8(o) : io_.read16(o);
        if (size == 1) io_.write8(o, uint8_t(v));
        else io_.write16(o, v);
        return 0;
    }
    const int hobbesChip = addr - 0x600000 < 0x600 ? 0 : addr - 0x680000 < 0x600 ? 1 : -1;
    if (hobbesChip >= 0 || addr >> 16 == 0x5F) {
        const uint32_t o = addr & 0xFFFE;
        const uint16_t old = hobbesChip < 0 ? calvin.read(o) : hobbes.read(hobbesChip, o);
        if (!write) return size == 2 ? old : addr & 1 ? old & 0xFF : old >> 8;
        if (size == 1) v = addr & 1 ? uint16_t((old & 0xFF00) | (v & 0xFF)) : uint16_t((old & 0xFF) | v << 8);
        if (const int voice = int(o >> 5); voice < Hobbes::kVoices) {
            if (hobbes.asleep(voice)) {
                if (hobbes.needsInput(voice)) {
                    int32_t past[Hobbes::kCatchUp];
                    calvin.past(voice, past, Hobbes::kCatchUp);
                    hobbes.catchUp(voice, past);
                } else {
                    hobbes.catchUp(voice, nullptr);
                }
            }
            hobbes.stayAwake(voice);
        }
        if (hobbesChip < 0) calvin.write(o, v);
        else hobbes.write(hobbesChip, o, v);
        return 0;
    }
    // The rest are byte devices on the odd addresses.
    switch (size == 2 ? addr | 1 : addr) {
        case 0x700001:
            if (!write) return lcd.readData();
            lcd.writeData(uint8_t(v));
            return 0;
        case 0x700003:
            if (!write) return lcd.status();
            lcd.command(uint8_t(v));
            return 0;
        case 0x7E0001:
            if (write) latch_ = uint8_t((v & 0xFF) | (latch_ & 0x10));
            return latch_;
        case 0x720001: return write ? uint16_t(0) : fdc_.status();
        case 0x720003:
            if (write) fdc_.write(uint8_t(v));
            else v = fdc_.read();
            io_.setExternal(0, fdc_.irq());
            return write ? uint16_t(0) : v;
        case 0x740001:
            if (write) fdc_.rate(uint8_t(v));
            return write || !fdc_.changed() ? 0 : 0x80;
        case 0x760001:
            if (write) fdc_.control(uint8_t(v));
            io_.setExternal(0, fdc_.irq());
            return 0;
    }
    if (addr >> 4 == 0x78000) {
        if (!write) return scsi_.read(int(addr & 15) >> 1);
        scsi_.write(int(addr & 15) >> 1, uint8_t(v));
        return 0;
    }
    if (!write && addr == 0x7A000D) return scsi_.dmaRead();
    if (write && addr == 0x7A0001) {
        scsi_.dmaWrite(uint8_t(v));
        return 0;
    }
    if (addr >= 0x7C0000 && addr < 0x7E0000) return size == 2 ? 0xFFFF : 0xFF;  // no sampling option
    if (addr >= 0x720000 && addr < 0x7E0000) return 0;
    return size == 2 ? 0xFFFF : 0xFF;
}

}  // namespace k2
