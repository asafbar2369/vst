#pragma once
// The K2000 around the CPU: memory map, clocking and wiring. No file access and no allocation while running.
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "calvin/calvin.h"
#include "fx/fx.h"
#include "hobbes/hobbes.h"
#include "k2/fdc.h"
#include "k2/lcd.h"
#include "k2/scanner.h"
#include "k2/scsi.h"
#include "k2/tmp68301.h"
#include "m68k/m68k.h"

namespace k2 {

struct Roms {
    std::vector<uint8_t> engHi, engLo, setupHi, setupLo, font;
    std::array<std::vector<uint8_t>, 8> pcm;  // sample ROMs: 1 high, 1 low, 2 high, ... 4 low
    std::vector<uint8_t> fx;                  // the effects unit's firmware
    std::array<std::vector<uint8_t>, 4> rm1;   // optional RM-1 Orchestral ROM, four 2 MB word-mode chips
    std::array<std::vector<uint8_t>, 4> rm2;   // optional RM-2 Contemporary ROM, four 2 MB word-mode chips
};

struct BusEvent {
    uint64_t cycle;
    uint32_t pc, addr;
    uint16_t value;
    uint8_t size;
    bool write;
};

enum class Drive { Floppy, Scsi0, Scsi1 };

bool knownFxRom(const Roms& roms);  // the effects firmware this emulator was made for; with another image the unit stays mute

class Machine : public ens::m68k::Bus {
public:
    static std::unique_ptr<Machine> create(const Roms& roms, std::string& err);  // null: err names the wrong file
    void powerOn();             // battery RAM is kept
    void run(uint64_t clocks);  // whole instructions; the overshoot counts toward the next call; no sound
    // Runs until that many 48 kHz samples are made: output pairs A to D, left and right, 1 = full scale of one voice.
    // Pair A has the effect in it, as in the K2000's MIX outputs. dryA, if given, gets it without, as at the separate outputs:
    // "The audio output to the separate outputs is always dry" (service manual, 2.11). Both are late by Fx::kDelay.
    void render(double (*out)[8], int frames, double (*dryA)[2] = nullptr);
    bool midi(const uint8_t* bytes, int count);  // for MIDI In; queued whole, or false and nothing
    static constexpr int kMidiQueue = 1 << 19;   // its length: a dump of the whole memory fits
    bool midiOut(uint8_t& byte);  // the next byte of MIDI Out; the oldest are lost when 4096 wait
    uint64_t clocks() const { return clock_; }
    std::string screen() const;  // 8 lines of 40 characters
    // Battery RAM: 256 KB, then the effects unit's 8 KB, then the 768 KB of the P/RAM option if anything is in it.
    std::vector<uint8_t> ram() const;
    static constexpr size_t kRamBytes = 0x40000 + 0x2000 + 0xC0000;  // the most there is of it
    void copyRam(std::vector<uint8_t>& to) const;  // allocates nothing when `to` has room for kRamBytes
    bool setRam(const std::vector<uint8_t>& ram);  // false, and nothing changes, on a wrong size
    static constexpr size_t kSampleWords = 32u << 20;
    // Sample RAM, 64 MB, without the empty end. Kept at power-on. The OS drops samples it finds gone when it starts, so what was
    // saved goes back before powerOn(). Not for the audio thread.
    std::vector<int16_t> samples() const;
    bool setSamples(const std::vector<int16_t>& samples);  // false when too long
    // Words of sample RAM to write straight, between two calls of run() or render(); null past its end. For loading a sample whose
    // object then goes in over MIDI: the K2000 takes sounds by SCSI, disk or MIDI only.
    int16_t* sampleRoom(size_t at, size_t words) {
        if (!words || at > kSampleWords || words > kSampleWords - at) return nullptr;
        for (size_t i = at / kPieceWords; i <= (at + words - 1) / kPieceWords; ++i) used_ |= uint64_t(1) << i;
        sampleWrites_.fetch_add(1, std::memory_order_relaxed);
        return samples_.get() + at;
    }
    uint32_t midiWaiting() const { return midiIn_ - midiOut_; }  // bytes that MIDI In has not taken yet
    uint64_t midiGap = 5120;  // clocks from one byte of MIDI In to the next: 5120 is the line's real speed, 31250 baud
    static constexpr size_t kPieces = 64, kPieceWords = kSampleWords / kPieces;
    bool samplePiece(size_t piece, int16_t* out) const;  // the same in pieces of 1 MB; false: nothing was ever in it
    void insert(Drive d, const Medium& m);  // between two calls of run() or render(); Medium{} takes the disk out
    SectorPort& port(Drive d) { return ports_[size_t(d)]; }  // for the worker thread that has the image
    uint32_t sampleWrites() const { return sampleWrites_.load(std::memory_order_relaxed); }  // by the OS so far

private:
    std::array<SectorPort, 3> ports_;
    struct Free { void operator()(int16_t* p) const { std::free(p); } };
    using Samples = std::unique_ptr<int16_t[], Free>;
    Samples samples_;  // before calvin, which reads it
    bool hasRm1_ = false, hasRm2_ = false;

public:
    Scanner scanner;
    Lcd lcd;
    Calvin calvin;
    Hobbes hobbes;
    Fx fx;
    bool effects = true;  // false: pair A as it leaves the DSP chips
    // true: every side of every pair passes a converter of 18 bits (service manual 5.1.3.2: "dual 18-bit D/A converters", one
    // for each channel) before the effects unit and the outputs. Where its full scale lies is inferred, see Fx::kVoices, and the
    // manual's two "very slightly different words" for each sample are not modelled, so this is not on by itself.
    bool converters = false;
    static double convert(double v);  // one of them
    ens::m68k::Cpu cpu;
    // The scanner's own line to the CPU: a turn of the alpha wheel. In the first moments after power on it starts the diagnostic in
    // the engine ROM (v3.87C: $46 to $EE).
    void wheelLine(bool on) { io_.setExternal(2, on); }
    bool midiCable = false;  // from MIDI Out to MIDI In, for the diagnostic
    std::function<void(const BusEvent&)> onDevice;  // every access outside ROM and RAM

    uint8_t read8(uint32_t addr) override;
    uint16_t read16(uint32_t addr) override;
    void write8(uint32_t addr, uint8_t v) override;
    void write16(uint32_t addr, uint16_t v) override;
    int interruptAcknowledge(int level) override { return io_.acknowledge(level); }

private:
    Machine(const Roms& roms, Samples samples);
    uint8_t* memory(uint32_t addr, bool write);  // the byte in ROM or RAM, or null
    bool sampleMemory(uint32_t addr, int size, bool write, uint16_t& v);  // false: nothing answers there
    uint16_t device(uint32_t addr, int size, bool write, uint16_t v);
    uint16_t access(uint32_t addr, int size, bool write, uint16_t v);
    void step();   // one instruction
    void serve();  // moves bytes between the 68301, the scanner and MIDI In
    bool sampleDue() const { return (made_ + 1) * 1000 <= clock_ * 3; }  // 16 MHz / 48 kHz
    void makeSample(double out[8], double* dryA = nullptr);

    Tmp68301 io_;
    Fdc fdc_{ports_[0]};
    Scsi scsi_{ports_[1], ports_[2]};
    std::vector<uint8_t> engine_, setup_, ram_, pram_;
    std::atomic<uint32_t> sampleWrites_{0};
    uint64_t used_ = 0;  // the pieces of sample RAM with anything in them, a bit each
    uint8_t latch_ = 0;  // $7E0001; bit 4 swaps ROM and RAM until the next power-on, bits 3 to 0: sample memory seen at $800000
    uint64_t clock_ = 0, target_ = 0, nextScannerByte_ = 0, nextMidiByte_ = 0;
    uint64_t made_ = 0;  // samples since power-on
    double others_[Fx::kDelay][8];  // pairs B to D, and A without its effect, wait as long as A takes through the effects unit
    std::vector<uint8_t> midi_;
    std::array<uint8_t, 4096> sent_{};
    uint32_t midiIn_ = 0, midiOut_ = 0, sentIn_ = 0, sentOut_ = 0;
    uint8_t scannerByte_ = 0;
    bool scannerHas_ = false;
};

}  // namespace k2
