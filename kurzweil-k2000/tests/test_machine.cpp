#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "check.h"
#include "k2_firmware.h"

namespace {

constexpr uint64_t kSecond = 16'000'000;

k2::Roms blankRoms() {
    k2::Roms r{std::vector<uint8_t>(0x80000), std::vector<uint8_t>(0x80000), std::vector<uint8_t>(0x20000),
               std::vector<uint8_t>(0x20000), std::vector<uint8_t>(1024), {}, std::vector<uint8_t>(0x10000), {}, {}};
    for (auto& v : r.pcm) v.resize(0x100000);
    return r;
}

uint32_t read32(k2::Machine& m, uint32_t a) { return uint32_t(m.read16(a)) << 16 | m.read16(a + 2); }

}  // namespace

TEST(machine_rejects_short_rom) {
    std::string err;
    CHECK(k2::Machine::create(blankRoms(), err) != nullptr);
    k2::Roms r = blankRoms();
    r.engLo.pop_back();
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("eng_lo") != std::string::npos);
    r = blankRoms();
    r.font.clear();
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("lcd_font") != std::string::npos);
}

TEST(machine_map_and_swap) {
    auto m = firmwareMachine();
    if (!m) return;
    CHECK_EQ(read32(*m, 0), 0x00020000u);
    m->write16(0x100000, 0x1234);
    m->write16(0, 0xFFFF);  // ROM: ignored
    CHECK_EQ(m->read16(0), 0x0002);
    m->write8(0x7E0001, 0x30);
    CHECK_EQ(m->read16(0), 0x1234);
    CHECK_EQ(m->read8(1), 0x34);
    CHECK_EQ(read32(*m, 0x100000), 0x00020000u);
    m->write8(0x7E0001, 0x20);  // only power-on takes the swap back
    CHECK_EQ(m->read16(0), 0x1234);
    m->powerOn();
    CHECK_EQ(m->read16(0), 0x0002);
}

TEST(machine_setup_rom) {
    auto m = firmwareMachine(testOs(), Setup);
    if (!m) return;
    CHECK_EQ(read32(*m, 0x280000), 0x53524F4Du);  // "SROM"
    const uint32_t last = read32(*m, 0x2BFFFC);
    for (uint32_t a = 0x200000; a < 0x300000; a += 0x40000)
        CHECK(read32(*m, a) == 0x53524F4Du && read32(*m, a + 0x3FFFC) == last);
}

TEST(machine_setup_rom_sizes) {  // 128, 256 or 512 KB a chip, repeating through the block; both of one size
    std::string err;
    for (size_t half : {0x20000u, 0x40000u, 0x80000u}) {
        auto r = blankRoms();
        r.setupHi.assign(half, 0x11);
        r.setupLo.assign(half, 0x22);
        r.setupLo.back() = 0x33;
        auto m = k2::Machine::create(r, err);
        CHECK(m != nullptr);
        if (!m) continue;
        m->powerOn();
        for (uint32_t a = 0x200000; a < 0x300000; a += uint32_t(2 * half))
            CHECK(m->read16(a) == 0x1122 && m->read16(a + uint32_t(2 * half) - 2) == 0x1133);
        r.setupLo.resize(half / 2);
        CHECK(!k2::Machine::create(r, err));
    }
}

TEST(machine_devices) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    std::vector<k2::BusEvent> seen;
    m->onDevice = [&](const k2::BusEvent& e) { seen.push_back(e); };
    CHECK_EQ(m->read8(0x700003), 0x0B);          // LCD ready
    m->write16(0x5F0402, 0);
    CHECK_EQ(m->read16(0x5F0402), 0x0040);       // sound chips ready
    m->write16(0x600012, 0xBEEF);
    CHECK_EQ(m->read16(0x600012), 0xBEEF);
    CHECK_EQ(m->read16(0x680012), 0);
    CHECK_EQ(m->read8(0x720001), 0x80);          // floppy controller ready
    CHECK_EQ(m->read8(0x780009), 0);
    CHECK_EQ(m->read8(0x7C0003), 0xFF);          // no sampling option
    CHECK_EQ(m->read16(0xA00000), 0xFFFF);
    CHECK_EQ(seen.size(), 10u);
    CHECK(seen[3].write && seen[3].addr == 0x600012 && seen[3].value == 0xBEEF && seen[3].size == 2);
}

TEST(machine_fx_rom_missing) {
    std::string err;
    k2::Roms r = blankRoms();
    r.fx.clear();
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("fx.bin") != std::string::npos);
}

TEST(machine_ram_size) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    m->write16(0x100000, 0x1234);
    const std::vector<uint8_t> before = m->ram();
    CHECK_EQ(before.size(), 0x42000);
    std::vector<uint8_t> ram(before.size() - 1, 0x55);
    CHECK(!m->setRam(ram));
    CHECK(!m->setRam(std::vector<uint8_t>(0x40000)));  // saved before the effects unit was built
    CHECK(m->ram() == before);
    ram.push_back(0x55);
    CHECK(m->setRam(ram));
    CHECK(m->ram() == ram);
    m->powerOn();
    const std::vector<uint8_t> after = m->ram();
    CHECK(std::equal(ram.begin(), ram.begin() + 0x40000, after.begin()));  // battery RAM survives power-on
}

TEST(machine_pram) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();  // the CPU's registers are at $FFFC00
    CHECK_EQ(m->ram().size(), 0x42000u);
    m->write8(0x400000, 0x12);
    m->write16(0x4BFFFE, 0x3456);
    m->write16(0x4C0000, 0x789A);
    CHECK_EQ(m->read8(0x400000), 0x12);
    CHECK_EQ(m->read16(0x4BFFFE), 0x3456);
    CHECK_EQ(m->read16(0x4C0000), 0xFFFF);
    const std::vector<uint8_t> ram = m->ram();
    CHECK_EQ(ram.size(), 0x42000u + 0xC0000u);
    CHECK(ram[0x42000] == 0x12 && ram.back() == 0x56);
    m->write16(0xFFFC0C, 0x4000);  // the registers move over it
    m->write16(0x400004, 0x0707);
    CHECK_EQ(m->ram()[0x42004], 0);
    CHECK(m->setRam(std::vector<uint8_t>(0x42000)));
    CHECK_EQ(m->ram().size(), 0x42000u);
    CHECK(m->setRam(ram));
    CHECK(m->ram() == ram);
}

TEST(machine_optional_expansion_roms) {
    std::string err;
    k2::Roms r = blankRoms();
    r.pcm[0][0] = 0x43;
    r.pcm[1][0] = 0x21;
    for (auto& chip : r.rm1) chip.resize(0x200000);
    for (auto& chip : r.rm2) chip.resize(0x200000);
    for (size_t i = 0; i < 512; i += 2) {
        r.rm1[0][i] = 0x34; r.rm1[0][i + 1] = 0x12;  // chips hold little-endian words
        r.rm2[0][i] = 0xBC; r.rm2[0][i + 1] = 0x9A;
    }
    r.rm1[1][0] = 0x78; r.rm1[1][1] = 0x56;
    auto m = k2::Machine::create(r, err);
    CHECK(m != nullptr);
    if (!m) return;
    m->powerOn();
    const auto bank = [&](int b) { m->write8(0x7E0001, uint8_t(0xE0 | b)); };
    bank(4);  // base PCM, logical slot 0
    CHECK_EQ(m->read16(0x800000), 0x4321);
    bank(5);  // not populated
    CHECK_EQ(m->read16(0x800000), 0xFFFF);
    bank(6);  // RM-1 Orchestral, logical slot 4
    CHECK_EQ(m->read16(0x800000), 0x1234);
    CHECK_EQ(m->read16(0xA00000), 0x5678);  // second 2 MB chip
    bank(7);  // RM-2 Contemporary, logical slot 5
    CHECK_EQ(m->read16(0x800000), 0x9ABC);
    bank(0);  // not populated either
    CHECK_EQ(m->read16(0x800000), 0xFFFF);

    // Calvin's voice address space is the OS's logical word layout: slot 4 at $1000000 words,
    // slot 5 at $1400000 (the engine at $8024 selects latch bank 6 for slot 4 and 7 for slot 5).
    CHECK_EQ(m->calvin.rom(0x3FFFFF), 0x0000);  // last word of the base PCM ROM
    CHECK_EQ(m->calvin.rom(0x400000), 0xFFFF);  // unused logical slot 1
    CHECK_EQ(m->calvin.rom(0x1000000), 0x1234);
    CHECK_EQ(m->calvin.rom(0x1100000), 0x5678);  // second chip follows at 1M words
    CHECK_EQ(m->calvin.rom(0x1400000), 0x9ABC);
    const auto startVoice = [&](int voice, uint32_t start) {
        const uint32_t base = uint32_t(voice * 32);
        const auto address = [&](int offset, uint32_t value) {
            m->calvin.write(base + uint32_t(offset), uint16_t(value >> 16));
            m->calvin.write(base + uint32_t(offset + 2), uint16_t(value));
        };
        m->calvin.write(base + 0x16, 0);
        m->calvin.write(base + 0x12, 0x8000);
        address(0, start);
        address(4, start + 255);
        address(8, start);
        m->calvin.write(base + 0x16, 1);
    };
    startVoice(0, 0x1000000);  // first word of RM-1, logical slot 4
    startVoice(1, 0x1400000);  // first word of RM-2, logical slot 5
    int32_t out[k2::Calvin::kVoices]{};
    m->calvin.sample(out);
    CHECK(std::abs(double(out[0]) / 32768. - 0x1234) < 1.0);
    CHECK(std::abs(double(out[1]) / 32768. - int16_t(0x9ABC - 0x10000)) < 1.0);
}

TEST(machine_rm2_can_be_installed_without_rm1) {
    std::string err;
    k2::Roms r = blankRoms();
    for (auto& chip : r.rm2) chip.resize(0x200000);
    r.rm2[0][0] = 0xCD; r.rm2[0][1] = 0xAB;  // little-endian word $ABCD
    auto m = k2::Machine::create(r, err);
    CHECK(m != nullptr);
    if (!m) return;
    m->powerOn();
    m->write8(0x7E0001, 0xE6);  // RM-1 bank is empty
    CHECK_EQ(m->read16(0x800000), 0xFFFF);
    m->write8(0x7E0001, 0xE7);  // RM-2 is still at physical bank 7, logical slot 5
    CHECK_EQ(m->read16(0x800000), 0xABCD);
    CHECK_EQ(m->calvin.rom(0x1000000), 0xFFFF);  // slot 4 is the absent RM-1
    CHECK_EQ(m->calvin.rom(0x1400000), 0xABCD);
}

TEST(machine_rejects_partial_expansion_rom) {
    std::string err;
    k2::Roms r = blankRoms();
    r.rm1[0].resize(0x200000);
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("RM-1 Orchestral") != std::string::npos);
    r = blankRoms();
    r.rm2[0].resize(0x200000);
    r.rm2[1].resize(0x1FFFFF);
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("RM-2 Contemporary") != std::string::npos);
}

TEST(machine_sample_ram) {
    std::string err;
    k2::Roms r = blankRoms();
    r.pcm[0][0] = 0x43;
    r.pcm[1][0] = 0x21;
    auto m = k2::Machine::create(r, err);
    m->powerOn();
    const auto ram = [&](size_t i) { return m->samples().at(i); };
    const auto bank = [&](int b) { m->write8(0x7E0001, uint8_t(0xE0 | b)); };
    const uint32_t before = m->sampleWrites();
    bank(8);
    m->write16(0x800000, 0x1234);
    CHECK_EQ(ram(0), 0x1234);
    CHECK_EQ(m->read16(0x800000), 0x1234);
    CHECK_EQ(m->read8(0x800001), 0x34);
    m->write8(0x800001, 0x99);
    m->write8(0x800002, 0x77);
    CHECK_EQ(ram(0), 0x1299);
    CHECK_EQ(ram(1), 0x7700);
    CHECK_EQ(m->sampleWrites() - before, 3u);
    bank(9);
    CHECK_EQ(m->read16(0x800000), 0);
    bank(15);
    m->write16(0xFFFBFE, 0x5678);
    CHECK_EQ(ram((32u << 20) - 0x201), 0x5678);
    bank(4);  // the sample ROM
    CHECK_EQ(m->read16(0x800000), 0x4321);
    m->write16(0x800000, 0x1111);
    CHECK_EQ(m->read16(0x800000), 0x4321);
    bank(6);  // an expansion ROM, not fitted
    CHECK_EQ(m->read16(0x800000), 0xFFFF);
    CHECK_EQ(m->sampleWrites() - before, 4u);
    CHECK(m->setSamples({1, 2, 0}));
    CHECK(m->samples() == (std::vector<int16_t>{1, 2}));
    CHECK(!m->setSamples(std::vector<int16_t>((32u << 20) + 1)));
}

TEST(machine_same_in_any_slices) {
    auto a = firmwareMachine(), b = firmwareMachine();
    if (!a) return;
    a->run(2 * kSecond);
    for (uint64_t i = 0; i < 2 * kSecond / 160; ++i) b->run(160);
    CHECK(a->clocks() >= 2 * kSecond);
    CHECK_EQ(a->clocks(), b->clocks());
    CHECK(a->ram() == b->ram());
    CHECK(a->screen() == b->screen());
}

TEST(machine_names_missing_pcm) {
    std::string err;
    k2::Roms r = blankRoms();
    r.pcm[3].clear();
    CHECK(k2::Machine::create(r, err) == nullptr);
    CHECK(err.find("pcm2l.bin") != std::string::npos);
}

TEST(machine_sample_clock) {
    auto m = firmwareMachine();
    if (!m) return;
    std::vector<double> out(48000 * 8);
    m->render(reinterpret_cast<double(*)[8]>(out.data()), 48000);
    CHECK(m->clocks() >= kSecond && m->clocks() < kSecond + 200);
    m->run(kSecond);  // a render counts as time that has passed
    CHECK(m->clocks() >= 2 * kSecond && m->clocks() < 2 * kSecond + 400);
}

TEST(machine_chip_windows) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    m->write16(0x5F0012, 0x1234);
    CHECK_EQ(m->calvin.read(0x12), 0x1234);
    CHECK_EQ(m->read16(0x5F0012), 0x1234);
    m->write8(0x5F0013, 0x56);
    CHECK_EQ(m->calvin.read(0x12), 0x1256);
    m->write16(0x600302, 3);
    CHECK_EQ(m->hobbes.read(0, 0x302), 3);
    m->write16(0x6805FE, 0xABCD);  // the last word of the microcode
    CHECK_EQ(m->hobbes.read(1, 0x5FE), 0xABCD);
    CHECK_EQ(m->read16(0x6805FE), 0xABCD);
    CHECK_EQ(m->read16(0x680600), 0xFFFF);
}

TEST(machine_midi_whole_messages) {
    std::string err;
    auto m = k2::Machine::create(blankRoms(), err);
    m->powerOn();
    const std::vector<uint8_t> bytes(size_t(k2::Machine::kMidiQueue), 0xFE);
    CHECK(m->midi(bytes.data(), k2::Machine::kMidiQueue - 1));  // a dump of the whole memory fits
    CHECK(!m->midi(bytes.data(), 3));
    CHECK(m->midi(bytes.data(), 1));
    CHECK(!m->midi(bytes.data(), 1));
    m->powerOn();
    CHECK(m->midi(bytes.data(), k2::Machine::kMidiQueue));
}

TEST(machine_power_on_clears) {
    auto m = running();  // the OS has loaded the microcode
    if (!m) return;
    double out[100][8];
    const auto loud = [&] {
        m->render(out, 100);
        double top = 0;
        for (const auto& frame : out) top = std::max(top, std::fabs(frame[0]));
        return top;
    };
    CHECK(loud() == 0);
    int16_t* room = m->sampleRoom(0x1000, 0xE000);  // in sample RAM, so that no sample ROM is needed
    for (int i = 0; i < 0xE000; ++i) room[i] = int16_t(i % 100 * 300 - 15000);
    const uint32_t high = k2::Calvin::kRam >> 16;
    const uint32_t words[][2] = {  // four gains of 1 and a looping sample
        {0x600004, 2}, {0x600014, 0}, {0x680004, 0x80}, {0x680006, 0}, {0x680014, 2}, {0x680016, 0x48}, {0x5F0012, 0x8000},
        {0x5F0004, high}, {0x5F0006, 0xF000}, {0x5F0000, high}, {0x5F0002, 0x1000}, {0x5F0008, high}, {0x5F000A, 0x1000}, {0x5F0016, 1}};
    for (const auto& w : words) m->write16(w[0], uint16_t(w[1]));
    CHECK(loud() > 0);
    m->powerOn();
    CHECK(loud() == 0);
}
