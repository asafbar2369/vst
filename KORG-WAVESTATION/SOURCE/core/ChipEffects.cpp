#include "ChipEffects.h"
#include <algorithm>
#include <cstring>
#include <mutex>
namespace ws {
// Addresses of the SR's operating system v1.15 and of its board
static constexpr uint32_t kChipPort = 0x280001, kIdle = 0xC23099, kFxTask = 0xC25396, kChanged = 0x3908, kSources = 0x390A, kFactory = 0x20060;
static constexpr int kTickVector = 66, kMidiVector = 83, kMaxSteps = 4000, kLoadTicks = 140, kSettleTicks = 800; static constexpr double kFramesPerTick = 31.25;       // 1 ms at 31.25 kHz

ChipEffects::ChipEffects(const MemoryRegion& rom) : cpu(rom) {
    cpu.logFrom = kChipPort - 1; cpu.logTo = kChipPort + 14; cpu.log.reserve(size_t(kMaxSteps) * 2);
    cpu.force = { { 0xFFFF58, 0 }, { 0xFFFF59, 2 }, { 0x100000, 0 }, { 0x100001, 0 }, { 0x1803C0, 0 }, { 0x1803C1, 0 } };                          // status bits of the MIDI port and of the chips that are not here
    source[7] = source[8] = 127; source[13] = source[14] = 64;
}
std::unique_ptr<ChipEffects> ChipEffects::create(const RomManager& roms, std::string& why) {
    static std::mutex lock; static std::unique_ptr<ChipEffects> started; const std::lock_guard g(lock); why.clear();
    const auto rom = roms.image("SR"); if (rom.data.empty()) { why = "both SR firmware ROMs are needed"; return {}; }
    if (!started) started = start(rom, why);
    if (!started) return {};
    std::unique_ptr<ChipEffects> e(new ChipEffects(*started)); e->cpu.log.clear(); e->cpu.log.reserve(size_t(kMaxSteps) * 2); return e;
}
std::unique_ptr<ChipEffects> ChipEffects::start(const MemoryRegion& rom, std::string& why) {
    std::unique_ptr<ChipEffects> e(new ChipEffects(rom)); auto fail = [&](const std::string& s) { why = s; return std::unique_ptr<ChipEffects>(); };
    if (e->cpu.run(6000000) != H16::Stop::Steps) return fail("the operating system did not start: " + e->cpu.message);
    e->cpu.log.clear(); e->cpu.log.shrink_to_fit(); e->cpu.log.reserve(size_t(kMaxSteps) * 2); e->cpu.trace = false; e->cpu.io.clear();
    for (int i = 0; i < 7000 && e->good; ++i) e->tick();
    const uint8_t bank[] = { 0xB0, 0, 0, 0xB0, 32, 2 }; std::copy_n(bank, 6, e->midi); e->midiCount = 6; for (int i = 0; i < 20 && e->good; ++i) e->tick();
    // The first program change takes half a second. The router's program is only sent when the routing changes, and after a cold start the memory
    // already says "parallel": one series program first, so that both parts are sure to be complete.
    FxConfig c; setFxType(c.fx[0], 1); setFxType(c.fx[1], 21); uint8_t b[kFxBlockSize]{}; e->words = 0;
    for (bool series : { true, false }) { c.series = series; encodeFx(c, b); e->load(b); for (int i = 0; i < (series ? 700 : kSettleTicks) && e->good; ++i) e->tick(); }
    if (!e->good) return fail("the operating system stopped: " + e->cpu.message);
    if (e->type(0) != 1 || e->type(1) != 21 || e->words < 128) return fail("the operating system did not load the test effects");
    e->silence(); return e;
}
void ChipEffects::load(const uint8_t* b) { if (std::memcmp(waiting ? next : current, b, kFxBlockSize) == 0) return; std::copy_n(b, kFxBlockSize, next); waiting = true; if (sinceLoad >= kLoadTicks) send(); }
// The block goes into one of two factory performances, which a program change then selects
void ChipEffects::send() {
    waiting = false; std::copy_n(next, kFxBlockSize, current); half ^= 1;
    for (int i = 0; i < kFxBlockSize; ++i) cpu.patchRom(uint32_t(2 * (kFactory + half * kPerfSize + kFxOffset + i)), current[i]);                  // the first bank is every other byte
    midi[midiCount++] = 0xC0; midi[midiCount++] = uint8_t(50 + half); sinceLoad = 0;
}
void ChipEffects::settle() { for (int i = 0; i < 2 * kSettleTicks && good && (waiting || sinceLoad < kSettleTicks); ++i) tick(); silence(); }
void ChipEffects::setSources(const FxMods& m) { for (size_t i = 1; i < source.size(); ++i) source[i] = uint8_t(std::clamp(int(m[i] * 127 + 0.5f), 0, 127)); }

void ChipEffects::tick() {
    if (waiting && sinceLoad >= kLoadTicks) send(); 
    ++sinceLoad; cpu.log.clear(); cpu.interrupt(kTickVector, 5); int given = 0;
    for (int k = 0; k < kMaxSteps; ++k) {
        const auto r = cpu.run(1); if (r != H16::Stop::Steps && r != H16::Stop::Sleep) { good = false; return; }
        if (cpu.pc == kFxTask) { uint32_t bits = cpu.read(kChanged, 2); for (uint32_t i = 1; i < 15; ++i) if (cpu.read(kSources + i, 1) != source[i]) { cpu.write(kSources + i, source[i], 1); bits |= 1u << i; } cpu.write(kChanged, bits, 2); }
        if (cpu.pc == kIdle) {                                      // nothing left to do in this millisecond, except to take a MIDI byte (two fit)
            if (!midiCount || given == 2) break;
            cpu.force[0xFFFF58] = midi[0]; std::copy(midi + 1, midi + 8, midi); --midiCount; ++given; cpu.interrupt(kMidiVector, 5);
        }
    }
    for (const auto& w : cpu.log) for (int i = 0; i < w.size; ++i) {
        const uint32_t a = w.address + uint32_t(i); if (!(a & 1) || a < kChipPort || a > kChipPort + 12) continue;
        const uint32_t reg = (a - kChipPort) / 2; port[reg] = uint8_t(w.value >> 8 * (w.size - 1 - i)); chip.portWrite(int(reg), port[reg]); if (reg == 6) { std::copy_n(port, 6, prog[port[6] & 127]); ++words; }
    }
}
void ChipEffects::process(const float* const* bus, const FxMods& m, float* const* out, int n, bool bypass) {
    setSources(m); static constexpr int kQuiet = int(3 * kFs);      // longer than the chip's memory
    for (int i = 0; i < n; ++i) {
        if ((clock += 1) >= kFramesPerTick) { clock -= kFramesPerTick; tick(); }
        const float in[4] = { bus[0][i], bus[2][i], bus[1][i], bus[3][i] };                                    // the buses A, B, C, D are wired to the chip's inputs 1, 3, 2, 4
        const bool still = in[0] == 0 && in[1] == 0 && in[2] == 0 && in[3] == 0; float o[4] = {};
        if (!still || quiet < kQuiet) { chip.sample(in, o); if (still && std::abs(o[0]) + std::abs(o[1]) + std::abs(o[2]) + std::abs(o[3]) < 1e-6f) { if (++quiet == kQuiet) chip.silence(); } else quiet = 0; }
        for (int c = 0; c < 4; ++c) out[c][i] = bypass ? bus[c][i] : o[c];
    }
}
}
