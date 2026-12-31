// The OS running on the whole machine.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <string>

#include "check.h"
#include "app/engine.h"
#include "app/image.h"
#include "disk_host.h"
#include "hobbes_ref.h"
#include "k2_firmware.h"
#include "app/loader.h"
#include "objects/sysex.h"
#include "sample_file.h"

namespace {

// The program list on the page: the name shown next to a program number, or "".
std::string listedName(const k2::Machine& m, int number) {
    for (int row = 1; row < 7; ++row) {
        const std::string l = m.lcd.line(row);
        if (std::atoi(l.substr(20, 4).c_str()) != number) continue;
        const std::string name = l.substr(24);
        return name.substr(0, name.find_last_not_of(' ') + 1);
    }
    return "";
}

// OS v1.0C has its own 199 programs in the engine ROM at $C608C. They come after the setup ROM's in the OS's table
// (ROM $3F250), and programs with the same number replace them.
bool inFactoryBank(k2::Machine& m, const std::string& text) {
    if (text.empty()) return false;
    std::string rom;
    for (uint32_t a = 0x1C608C; a < 0x200000; ++a) rom += char(m.read8(a));
    return rom.find(text) != std::string::npos;
}

// The selected program is on the fourth line of the page.
int selected(const k2::Machine& m) { return std::atoi(m.lcd.line(3).substr(20, 4).c_str()); }

}  // namespace

// OS v1.0C asks before it sets up a blank memory. This emulator is for v3.87C, which does it at once: see the next test.
TEST(fw_blank_ram_shows_hard_reset) {
    if (testOs() != "1.0C") { SKIP("only OS v1.0C does this, and this is for v3.87C"); return; }
    auto m = firmwareMachine();
    if (!m) return;
    m->run(10'000 * kMs);
    CHECK(shows(*m, "HARD RESET") && shows(*m, "CANCEL") && shows(*m, "DIAGNOSTICS"));
}

TEST(fw387_blank_ram_sets_itself_up) {
    auto m = firmwareMachine("3.87C");
    if (!m) return;
    bool version = false, effects = false;
    for (int i = 0; i < 400 && !shows(*m, "ProgramMode"); ++i) {
        m->run(100 * kMs);
        CHECK(!shows(*m, "HARD RESET"));
        version = version || shows(*m, "Version 3.87");
        effects = effects || shows(*m, "effects");
    }
    CHECK(version && effects && shows(*m, "ProgramMode"));
    m->run(1000 * kMs);
    CHECK_EQ(selected(*m), 1);
    std::printf("%s", m->screen().c_str());
}

TEST(fw_boots_to_program_page) {
    auto m = firmwareMachine();
    if (!m) return;
    CHECK(hardReset(*m));
    std::printf("%s", m->screen().c_str());
    for (int n = 1; testOs() == "1.0C" && n <= 4; ++n) CHECK(inFactoryBank(*m, listedName(*m, n)));  // factory programs 1 to 4
}

TEST(fw_two_boots_identical) {
    auto a = firmwareMachine(), b = firmwareMachine();
    if (!a) return;
    CHECK(hardReset(*a) && hardReset(*b));
    CHECK_EQ(a->clocks(), b->clocks());
    CHECK(a->ram() == b->ram());
    CHECK(a->screen() == b->screen());
}

TEST(fw_second_power_on) {
    auto m = firmwareMachine();
    if (!m) return;
    CHECK(m->setRam(savedRam()) && m->setSamples(savedSamples()));
    m->powerOn();
    for (int i = 0; i < 100 && !shows(*m, "ProgramMode"); ++i) {
        CHECK(!shows(*m, "HARD RESET"));
        m->run(100 * kMs);
    }
    CHECK(shows(*m, "ProgramMode"));
}

TEST(fw_early_button) {
    auto m = firmwareMachine();
    if (!m) return;
    m->run(100 * kMs);
    press(*m, Button::Plus);  // harmless in the menu; ENTER here would start the reset by itself
    if (testOs() == "1.0C") {
        m->run(3000 * kMs);
        CHECK(shows(*m, "HARD RESET"));
        press(*m, Button::Enter);
    }
    CHECK(toProgramPage(*m));
}

TEST(fw_plus_changes_program) {
    auto m = running();
    if (!m) return;
    CHECK_EQ(selected(*m), 1);
    press(*m, Button::Plus);
    CHECK_EQ(selected(*m), 2);
    if (testOs() == "1.0C") CHECK(inFactoryBank(*m, listedName(*m, 2)));
    else CHECK(!listedName(*m, 2).empty());
    press(*m, Button::Minus);
    CHECK_EQ(selected(*m), 1);
}

TEST(fw_wheel_changes_program) {
    auto m = running();
    if (!m) return;
    const std::string before = m->screen();
    m->scanner.wheel(1);
    m->run(300 * kMs);
    CHECK_EQ(selected(*m), 2);
    m->scanner.wheel(-1);
    m->run(300 * kMs);
    CHECK(m->screen() == before);
}

TEST(fw_edit_and_exit) {
    auto m = running();
    if (!m) return;
    const std::string before = m->screen();
    press(*m, Button::Edit);
    m->run(300 * kMs);
    CHECK(shows(*m, "EditProg:ALG") || shows(*m, "EditProg*ALG"));  // : for a program in RAM, * for one in the ROM
    press(*m, Button::Exit);
    m->run(300 * kMs);
    CHECK(m->screen() == before);
}

TEST(fw_mode_buttons) {
    auto m = running();
    if (!m) return;
    const struct { Button b; const char* title; } modes[] = {
        {Button::Setup, "SetupMode"}, {Button::QuickAccess, "QuickAccessMode"}, {Button::Master, "MasterMode"},
        {Button::Midi, "MIDIMode"}, {Button::Disk, "DiskMode"}, {Button::Song, "SongMode"},
        {Button::Effects, "EffectsMode"}, {Button::Program, "ProgramMode"}};
    for (const auto& x : modes) {
        press(*m, x.b);
        m->run(300 * kMs);
        CHECK(shows(*m, x.title));
    }
}

namespace {

// The menu of the K2000's own diagnostic, version 2.1.15 in the ROM of v3.87C (service manual, 4.11 to 4.14).
std::unique_ptr<k2::Machine> diagnostic(std::unique_ptr<k2::Machine> m = nullptr) {
    if (m) m->powerOn();
    else m = firmwareMachine("3.87C");
    if (!m) return m;
    m->run(1500);  // the ROM counts for the first 0.5 ms or so
    m->wheelLine(true);
    m->run(20);
    m->wheelLine(false);
    m->run(6000 * kMs);
    CHECK(shows(*m, "HARD RESET") && shows(*m, "DIAGNOSTICS"));
    for (Button b : {Button::Down, Button::Enter}) {
        press(*m, b);
        m->run(2000 * kMs);
    }
    CHECK(shows(*m, "K2000 Diagnostic. Ver (2.1.15)"));
    return m;
}

}  // namespace

TEST(fw_kurzweils_diagnostic) {  // the K2000 tests itself: Kurzweil's judgement of this hardware, not ours
    enum { Lcd, BootRom, SetupRom, Psram, Io, Interrupt, Audio, Midi, Floppy, Scsi, Chips };
    const struct { int item; const char* name; int seconds; } items[] = {
        {Lcd, "LCD", 60}, {BootRom, "Boot EPROM", 60}, {Psram, "PSRAM", 300}, {Io, "I/O Port", 30}, {Interrupt, "Interrupt", 30}, {Midi, "MIDI Uart", 30},
        {Floppy, "Floppy", 120}};
    std::string err;
    const auto blank = k2::app::dosDisk({}, 2880, err);
    for (const auto& x : items) {
        auto m = diagnostic();
        if (!m) return;
        DiskHost disk;
        m->midiCable = x.item == Midi;
        if (x.item == Floppy) {
            disk.insert(blank);
            m->insert(k2::Drive::Floppy, disk.medium);
        }
        for (int i = 0; i < x.item; ++i) press(*m, Button::Down);
        m->run(300 * kMs);
        press(*m, Button::Enter);
        for (int i = 0; i < x.seconds * 200 && !shows(*m, "anykey"); ++i) {
            m->run(5 * kMs);
            disk.serve(m->port(k2::Drive::Floppy));
        }
        std::printf("  %-10s %s\n", x.name, shows(*m, "Success") ? "Success" : m->screen().c_str());
        CHECK(shows(*m, "Success"));
    }
    // Battery memory: written, then read after the power was off.
    auto battery = diagnostic();
    for (int item : {15, 16}) {
        if (item == 16) battery = diagnostic(std::move(battery));
        for (int i = 0; i < item; ++i) press(*battery, Button::Down);
        battery->run(300 * kMs);
        press(*battery, Button::Enter);
        battery->run((item == 15 ? 30000 : 40000) * kMs);
        CHECK(shows(*battery, item == 15 ? "Complete" : "Success"));
    }
    std::printf("  NVRAM      %s\n", shows(*battery, "Success") ? "Success" : battery->screen().c_str());
    // A hard disk with number 0.
    auto scsi = diagnostic();
    DiskHost hard;
    hard.insert(std::vector<uint8_t>(20 << 20));
    scsi->insert(k2::Drive::Scsi0, hard.medium);
    for (int i = 0; i < Scsi; ++i) press(*scsi, Button::Down);
    scsi->run(300 * kMs);
    press(*scsi, Button::Enter);
    for (int i = 0; i < 9000 && !shows(*scsi, "anykey"); ++i) {
        scsi->run(5 * kMs);
        hard.serve(scsi->port(k2::Drive::Scsi0));
    }
    std::printf("  SCSI       %s\n", shows(*scsi, "0   Direct   PASS") ? "PASS" : scsi->screen().c_str());
    CHECK(shows(*scsi, "0   Direct   PASS"));
    // Calvin and Hobbes: the number of the chip and the memory of all three. The other steps add up what the chips make of the first
    // 16384 words of the sample ROM.
    auto m = diagnostic();
    for (int i = 0; i < Chips; ++i) press(*m, Button::Down);
    m->run(300 * kMs);
    press(*m, Button::Enter);
    m->run(10000 * kMs);
    std::printf("%s", m->screen().c_str());
    CHECK(shows(*m, " 1  PASS ") && shows(*m, " 2  PASS PASS PASS"));
}

TEST(fw_factory_programs) {  // of the setup ROMs v1.2TS, K2VX v5.00, v1.0 and v6.0: the OS lists, chooses and starts each one
    if (!need(V3 | Effects, "3.87C")) return;
    int roms = 0;
    for (const char* setup : {"su", "suvx", "su1", "su6"}) {
        k2::Roms r = loadRoms(K2_ROM_DIR, "3.87C");
        r.setupHi = readFile(std::string(K2_ROM_DIR "/") + setup + "_hi.bin");
        r.setupLo = readFile(std::string(K2_ROM_DIR "/") + setup + "_lo.bin");
        if (r.setupHi.empty() || r.setupLo.empty()) continue;
        ++roms;
        const bool samples = !k2::app::emptySockets(r).pcm;
        std::string err;
        auto m = k2::Machine::create(r, err);
        CHECK(m);
        if (!m) continue;
        m->powerOn();
        CHECK(hardReset(*m) && k2::app::setReceivePage(*m, false));
        std::set<std::string> names;
        std::set<uint64_t> effects;
        int right = 0, sound = 0, programs = 0;
        std::string first;
        for (const auto& [id, listed] : k2::app::Loader(*m).list(kv::Program_)) {  // the OS's own directory
            if (id >= 1000) continue;
            const auto b = kv::sysex::selectProgram(0, id);
            CHECK(m->midi(b.data(), int(b.size())));
            m->run(250 * kMs);
            const std::string line = m->lcd.line(3), number = (id < 100 ? id < 10 ? "  " : " " : "") + std::to_string(id);
            const size_t at = line.find(number + ' ');
            ++programs;
            if (first.empty()) first = listed;
            names.insert(listed);
            const bool same = at != std::string::npos && line.compare(at + 4, listed.size(), listed) == 0;
            right += same;
            if (!same) std::printf("  %d %s: the display has \"%s\"\n", id, listed.c_str(), line.c_str());
            const uint8_t on[] = {0x90, 60, 100}, off[] = {0x80, 60, 64};
            m->effects = false;  // no tail of the program before
            m->midi(on, 3);
            static double out[9600][8];
            m->render(out, 9600);
            double most = 0;  // of any output in the last tenth of a second, from the lowest to the highest: a constant is no sound
            for (int c = 0; c < 8; ++c) {
                double low = 1e9, high = -1e9;
                for (int i = 4800; i < 9600; ++i) low = std::min(low, out[i][c]), high = std::max(high, out[i][c]);
                most = std::max(most, high - low);
            }
            sound += most > 2e-3;
            m->midi(off, 3);
            m->effects = true;
            Fnv h;
            for (int k = 0; k < 240; ++k) h.add(m->fx.effect()[k]);
            effects.insert(h.h);
        }
        std::printf("  %-4s %d programs, %d names, first \"%s\"; %d effects; %d sound%s\n", setup, programs, int(names.size()), first.c_str(), int(effects.size()), sound, samples ? "" : " without the sample ROMs");
        CHECK(programs >= 199 && right == programs && int(names.size()) > programs * 9 / 10 && effects.size() > 15);
        CHECK(!samples || sound > programs * 9 / 10);
        m->run(1000 * kMs);
        CHECK(shows(*m, "ProgramMode"));
    }
    if (!roms) BLOCKED("setup ROM");
}

TEST(fw_every_menu) {  // every page that the six buttons below the display open, in every mode and in the program editor: none stops the OS
    auto m = running();
    if (!m) return;
    std::set<std::string> pages;
    const auto faults = [&] {
        uint32_t n = 0;
        for (int vector : {2, 3, 4, 5, 6, 7, 8, 10, 11}) n += m->cpu.exceptionCount(vector);
        return n;
    };
    const uint32_t before = faults();
    const Button modes[] = {Button::Program, Button::Setup, Button::QuickAccess, Button::Effects, Button::Midi, Button::Master, Button::Song, Button::Disk};
    const Button soft[] = {Button::Soft1, Button::Soft2, Button::Soft3, Button::Soft4, Button::Soft5, Button::Soft6};
    const auto open = [&](Button mode, bool edit) {
        for (int i = 0; i < 3; ++i) press(*m, Button::Exit);  // out of what the last page asked
        press(*m, mode);
        if (edit) press(*m, Button::Edit);
        m->run(200 * kMs);
    };
    int opened = 0;
    for (Button mode : modes)
        for (bool edit : {false, true})
            for (int more = 0; more < (edit ? 4 : 1); ++more)  // the editors' pages go on to the right, behind Soft6
                for (Button b : soft) {
                    open(mode, edit);
                    for (int i = 0; i < more; ++i) press(*m, Button::Soft6);
                    press(*m, b);
                    m->run(200 * kMs);
                    const std::string page = m->screen();
                    CHECK(page.find_first_not_of(" \n") != std::string::npos);
                    pages.insert(page.substr(0, 40));  // the title
                    ++opened;
                }
    open(Button::Program, false);
    CHECK_EQ(faults(), before);
    CHECK(shows(*m, "ProgramMode") && pages.size() > 25);
    std::printf("  %d pages opened, %d titles\n", opened, int(pages.size()));
    const uint8_t note[] = {0x90, 60, 100};
    CHECK(m->midi(note, 3));
    std::vector<std::array<double, 8>> sound(24000);
    m->render(reinterpret_cast<double(*)[8]>(sound.data()), 24000);
    double peak = 0;
    for (const auto& f : sound) peak = std::max(peak, std::abs(f[0]));
    if (!noFactoryBank("3.87C") && !need(Pcm, "3.87C")) return;  // program 1 of the factory's plays the ROM's samples
    CHECK(peak > .001);  // and it still plays
}

TEST(fw_button_pairs) {  // manual 3-5
    auto m = running();
    if (!m) return;
    const auto pair = [&](Button b) { press(*m, Button(k2::pairCode(b))); };
    CHECK_EQ(k2::pairCode(Button::Enter), -1);
    CHECK_EQ(k2::pairCode(Button::Up), k2::pairCode(Button::Down));
    pair(Button::Plus);
    CHECK_EQ(selected(*m), 100);
    pair(Button::Soft3);
    CHECK(shows(*m, "Select what to display"));
    press(*m, Button::Exit);
    for (int i = 0; i < 4; ++i) press(*m, Button::ChanUp);
    for (int i = 0; i < 2; ++i) press(*m, Button::Soft2);  // Octav+
    CHECK(shows(*m, "Channel:5") && shows(*m, "Xpose:24ST"));
    pair(Button::Soft1);
    CHECK(shows(*m, "Xpose:0ST"));
    pair(Button::Soft6);
    CHECK(shows(*m, "Channel:1"));
}

TEST(fw_wheels_reach_midi_out) {
    using k2::Control;
    auto m = running();
    if (!m) return;
    uint8_t b;
    while (m->midiOut(b)) {}
    using Bytes = std::vector<uint8_t>;
    // What the switches send is a setting of the OS, so its own page says what to expect.
    press(*m, Button::Midi);
    m->run(400 * kMs);
    const bool swapped = shows(*m, "FtSw1 :SostPd") && shows(*m, "FtSw2 :Sustain");
    CHECK(swapped || (shows(*m, "FtSw1 :Sustain") && shows(*m, "FtSw2 :SostPd")));
    press(*m, Button::Program);
    m->run(400 * kMs);
    while (m->midiOut(b)) {}
    const uint8_t one = swapped ? 66 : 64, two = swapped ? 64 : 66;
    const struct { Control c; int value; Bytes sent; } cases[] = {
        {Control::PitchWheel, 16383, {0xE0, 0x7F, 0x7F}}, {Control::PitchWheel, 8192, {0xE0, 0x00, 0x40}},
        {Control::ModWheel, 85, {0xB0, 1, 85}},           {Control::DataSlider, 100, {0xB0, 6, 100}},
        {Control::Pressure, 80, {0xD0, uint8_t(noFactoryBank() ? 80 : 62)}},  // through the OS's pressure map, which is in the setup ROM
        {Control::ControlPedal, 33, {0xB0, 4, 33}},
        {Control::FootSwitch1, 127, {0xB0, one, 127}},    {Control::FootSwitch2, 127, {0xB0, two, 127}},
        {Control::FootSwitch1, 0, {0xB0, one, 0}},        {Control::FootSwitch2, 0, {0xB0, two, 0}}};
    uint8_t status = 0;
    for (const auto& c : cases) {
        m->scanner.control(c.c, c.value);
        m->run(200 * kMs);
        Bytes sent;
        while (m->midiOut(b)) {
            if (b & 0x80) status = b;
            else if (sent.empty()) sent.push_back(status);
            if (b < 0x80) sent.push_back(b);
        }
        CHECK(sent == c.sent);
    }
}

TEST(fw_leds_follow_mode) {
    auto m = running();
    if (!m) return;
    CHECK_EQ(m->scanner.leds(), 1);
    press(*m, Button::Setup);
    m->run(300 * kMs);
    CHECK_EQ(m->scanner.leds(), 2);
}

TEST(fw387_reaches_program_page) {
    std::vector<uint8_t> ram[2];
    for (auto& r : ram) {
        auto m = firmwareMachine("3.87C");
        if (!m) return;
        CHECK(hardReset(*m));
        CHECK(m->clocks() < 75'000 * kMs);
        if (!noFactoryBank("3.87C")) CHECK(m->lcd.line(3).find("  1 3rd World Order") != std::string::npos);
        else CHECK(m->lcd.line(3).find("  1 Not Found") != std::string::npos);  // as a K2000 without its setup ROM says
        r = m->ram();
    }
    CHECK(ram[0] == ram[1]);
}

TEST(fw387_setup_6) {  // the factory programs of setup ROM v6.0
    k2::Roms roms = loadRoms(K2_ROM_DIR, "3.87C");
    roms.setupHi = readFile(std::string(K2_ROM_DIR) + "/su6_hi.bin");
    roms.setupLo = readFile(std::string(K2_ROM_DIR) + "/su6_lo.bin");
    if (roms.engHi.empty() || roms.setupHi.empty()) { BLOCKED("setup ROM v6.0"); return; }
    k2::app::emptySockets(roms);
    std::string err;
    auto m = k2::Machine::create(roms, err);
    CHECK(m != nullptr);
    if (!m) return;
    m->powerOn();
    CHECK(hardReset(*m));
    CHECK(m->lcd.line(3).find("  1 Acoustic Piano") != std::string::npos);
    CHECK(m->lcd.line(4).find("  2 Stage Piano") != std::string::npos);
}

TEST(fw387_options) {
    auto m = running("3.87C");
    if (!m) return;
    press(*m, Button::Master);
    m->run(300 * kMs);
    CHECK(shows(*m, "Samples:65536K") && shows(*m, noFactoryBank("3.87C") ? "Memory:7" : "Memory:761K"));
}

TEST(fw387_warm_start) {
    auto m = firmwareMachine("3.87C");
    if (!m) return;
    CHECK(m->setRam(savedRam387()) && m->setSamples(saved("3.87C").samples));
    m->powerOn();
    m->run(4000 * kMs);
    CHECK(m->lcd.line(3).find(noFactoryBank("3.87C") ? "  1*Test 1" : "  1 3rd World Order") != std::string::npos);
    if (!noFactoryBank("3.87C") && !need(Pcm, "3.87C")) return;  // it plays the ROM's samples
    const uint8_t note[] = {0x90, 60, 100};
    CHECK(m->midi(note, 3));
    double peak = 0, out[480][8];
    for (int i = 0; i < 100; ++i) {
        m->render(out, 480);
        for (const auto& f : out) peak = std::max({peak, std::fabs(f[0]), std::fabs(f[1])});
    }
    CHECK(peak > .05 && peak < 2);
}

TEST(fw387_floppy_load) {
    Studio s;
    if (!s.m) return;
    std::string err;
    s.insert(k2::Drive::Floppy, k2::app::dosDisk({{"First one.krz", std::vector<uint8_t>(3000, 1)}, {"SECOND.KRZ", std::vector<uint8_t>(70000, 2)},
                                                 {"third.krz", std::vector<uint8_t>(10, 3)}}, 2880, err));
    s.press(Button::Disk);
    CHECK(s.wait("CurrentDisk:Floppy", 1));
    s.press(Button::Soft2);  // Load
    CHECK(s.wait("Sel:0/3", 10));
    CHECK(shows(*s.m, "FIRSTONE .KRZ") && shows(*s.m, "SECOND   .KRZ") && shows(*s.m, "THIRD    .KRZ"));
}

TEST(fw387_floppy_empty) {
    Studio s;
    if (!s.m) return;
    s.press(Button::Disk);
    s.run(1500);
    s.press(Button::Soft2);
    bool said = false;
    for (int i = 0; i < 80 && !said; ++i) s.run(100), said = shows(*s.m, "Disk not inserted") || shows(*s.m, "OK");
    CHECK(said);  // a message, not a hang
    if (shows(*s.m, "OK")) s.press(Button::Soft6);
    CHECK(s.wait("DiskMode", 5));
}

namespace {

void confirm(Studio& s, const char* question, Button b) {
    CHECK(s.wait(question, 40));
    s.press(b);
}

// The first program with another first letter, as 200.
const char* renamed() { return noFactoryBank("3.87C") ? "200*West 1" : "200*6rd World Order"; }
void makeProgram(Studio& s) {
    s.press(Button::Edit);
    s.m->scanner.wheel(1);
    s.run(300);
    s.press(Button::Exit);
    confirm(s, "before exiting?", Button::Soft3);  // Rename
    CHECK(s.wait("Program Name:", 2));
    s.m->scanner.wheel(3);
    s.run(300);
    s.press(Button::Soft5);
    if (noFactoryBank("3.87C")) {  // a program in RAM is offered its own number
        CHECK(s.wait("as: ID#", 10));
        for (Button b : {Button::Digit2, Button::Digit0, Button::Digit0, Button::Enter}) s.press(b), s.run(100);
    }
    confirm(s, "as: ID#200", Button::Soft5);
    CHECK(s.wait(renamed(), 3));
}

// On the page after Save. The OS asks about dependent objects when a program uses a keymap in RAM.
void chooseBank(Studio& s) {
    confirm(s, "Save selection:200...299*", Button::Soft5);
    for (int i = 0; i < 100 && !shows(*s.m, "dependent objects?") && !shows(*s.m, "Save as:"); ++i) s.run(100);
    if (shows(*s.m, "dependent objects?")) s.press(Button::Soft6);  // No
}

// From the Disk page: everything from 200 to 299, as NEWFILE.KRZ
void save(Studio& s) {
    s.press(Button::Soft3);
    chooseBank(s);
    confirm(s, "Save as:", Button::Soft5);
    confirm(s, "Use current directory", Button::Soft5);
    CHECK(s.wait("DiskMode", 10));
}

void load(Studio& s) {
    s.press(Button::Soft2);
    confirm(s, "NEWFILE", Button::Soft5);
    confirm(s, "Load this file as:200...299", Button::Soft5);
    confirm(s, "Append", Button::Soft5);
    CHECK(s.wait("DiskMode", 10));
    s.run(1000);  // it drops buttons for a moment after a load
}

void toScsi(Studio& s, int id) {  // from the floppy, on the Disk page
    s.press(Button::Disk);
    s.m->scanner.wheel(1 + id);
    CHECK(s.wait(id ? "CurrentDisk:SCSI 1" : "CurrentDisk:SCSI 0", 3));
    s.run(1500);
}

}  // namespace

// Rename a program, format a blank disk, save; then load it into a fresh memory, and save it again.
TEST(fw387_floppy_save) {
    Studio s;
    if (!s.m) return;
    makeProgram(s);
    s.insert(k2::Drive::Floppy, std::vector<uint8_t>(1474560));
    s.press(Button::Disk);
    s.press(Button::Soft1);
    s.press(Button::Soft1);
    s.press(Button::Soft5);  // Format
    confirm(s, "Format this floppy disk?", Button::Soft5);
    confirm(s, "Format this floppy as:", Button::Soft5);
    confirm(s, "Continue?", Button::Soft5);
    if (noFactoryBank("3.87C")) {  // Confirm on the Master page is off there, so the OS does not ask this
        for (int i = 0; i < 400 && !shows(*s.m, "really sure") && !shows(*s.m, "Format another"); ++i) s.run(100);
        if (shows(*s.m, "really sure")) s.press(Button::Soft5);
    } else {
        confirm(s, "really sure", Button::Soft5);
    }
    confirm(s, "Format another", Button::Soft6);
    CHECK(s.wait("DiskMode", 3));
    CHECK(dosFiles(s.disks[0].image).empty());
    s.press(Button::Soft1);
    save(s);
    const auto file = dosFiles(s.disks[0].image).at("NEWFILE KRZ");
    CHECK(file.size() > (noFactoryBank("3.87C") ? 250 : 500));

    Studio fresh;
    CHECK(!shows(*fresh.m, "200*"));
    fresh.insert(k2::Drive::Floppy, s.disks[0].image);
    fresh.press(Button::Disk);
    load(fresh);
    CHECK_EQ(fresh.disks[0].writes, 0);  // loading changes nothing on the disk
    fresh.press(Button::Program);
    CHECK(fresh.wait(renamed(), 3));
    std::string err;
    fresh.insert(k2::Drive::Floppy, k2::app::dosDisk({}, 1440, err));
    fresh.press(Button::Disk);
    save(fresh);
    CHECK(dosFiles(fresh.disks[0].image).at("NEWFILE KRZ") == file);
}

TEST(fw387_floppy_pulled_while_saving) {
    std::string err;
    for (int after : {0, 1, 5}) {  // sectors written
        Studio s;
        if (!s.m) return;
        makeProgram(s);
        s.insert(k2::Drive::Floppy, k2::app::dosDisk({}, 2880, err));
        s.press(Button::Disk);
        s.press(Button::Soft3);
        chooseBank(s);
        confirm(s, "Save as:", Button::Soft5);
        CHECK(s.wait("Use current directory", 40));
        s.m->scanner.button(uint8_t(Button::Soft5), true);
        for (int ms = 0; ms < 8000 && s.disks[0].writes < after; ++ms) s.run(1);
        CHECK(s.disks[0].writes >= after);
        s.m->insert(k2::Drive::Floppy, {});
        s.m->scanner.button(uint8_t(Button::Soft5), false);
        s.run(8000);
        for (int i = 0; i < 4; ++i) s.press(Button::Exit);
        s.press(Button::Soft6);  // OK, in the message
        s.press(Button::Program);
        CHECK(s.wait("ProgramMode", 3));
    }
}

// The OS would go on with the directory of the first disk and so wipe the second.
void exchangeWhileSaving(k2::Drive d, int after, bool empty) {
    std::string err;
    Studio s;
    if (!s.m) return;
    makeProgram(s);
    const uint32_t sectors = d == k2::Drive::Floppy ? 2880 : 65536;
    s.insert(d, k2::app::dosDisk({}, sectors, err));
    if (d == k2::Drive::Floppy) s.press(Button::Disk);
    else toScsi(s, 0);
    s.press(Button::Soft3);
    chooseBank(s);
    confirm(s, "Save as:", Button::Soft5);
    s.wait("Use current directory", 40);
    s.m->scanner.button(uint8_t(Button::Soft5), true);
    auto& host = s.disks[int(d)];
    for (int ms = 0; ms < 8000 && host.writes < after; ++ms) s.run(1);
    CHECK(host.writes >= after);
    if (empty) {
        s.m->insert(d, {});
        s.run(1500);
    }
    std::vector<k2::app::DosFile> files;
    for (int i = 0; i < 6; ++i) files.push_back({"KEEP" + std::to_string(i) + ".KRZ", std::vector<uint8_t>(200000, uint8_t(i + 1))});
    const auto second = k2::app::dosDisk(files, sectors, err);
    s.insert(d, second);
    s.m->scanner.button(uint8_t(Button::Soft5), false);
    s.run(3000);
    for (int i = 0; i < 90 && s.m->screen().find("Writing") != std::string::npos; ++i) s.run(1000);  // it tries again for a while
    s.run(3000);
    CHECK(host.image == second);
    for (int i = 0; i < 4; ++i) s.press(Button::Exit);
    s.press(Button::Soft6);  // OK, in the message
    s.press(Button::Program);
    s.press(Button::Disk);
    s.run(1500);
    s.press(Button::Soft3);
    if (d == k2::Drive::Floppy) chooseBank(s);
    else s.run(2000), s.press(Button::Soft5);  // where the OS is differs: it may be at a message
    for (int i = 0; i < 2; ++i) s.run(2000), s.press(Button::Soft5);
    s.run(8000);
    if (d == k2::Drive::Floppy) {  // the OS has read the new disk, and saves on it
        auto now = dosFiles(host.image);
        CHECK_EQ(now.size(), size_t(7));
        for (const auto& [name, data] : dosFiles(second)) CHECK(now[name] == data);
    } else {
        CHECK(host.image == second);
    }
}
TEST(fw387_exchange_while_saving_floppy_1) { exchangeWhileSaving(k2::Drive::Floppy, 1, false); }
TEST(fw387_exchange_while_saving_floppy_5) { exchangeWhileSaving(k2::Drive::Floppy, 5, false); }
TEST(fw387_exchange_while_saving_scsi_1) { exchangeWhileSaving(k2::Drive::Scsi0, 1, false); }
TEST(fw387_exchange_while_saving_scsi_5) { exchangeWhileSaving(k2::Drive::Scsi0, 5, false); }
TEST(fw387_exchange_while_saving_scsi_empty) { exchangeWhileSaving(k2::Drive::Scsi0, 3, true); }

TEST(fw387_exchange_between_saves) {  // in peace: the next save goes on the new disk
    std::string err;
    for (k2::Drive d : {k2::Drive::Floppy, k2::Drive::Scsi0}) {
        Studio s;
        if (!s.m) return;
        makeProgram(s);
        const uint32_t sectors = d == k2::Drive::Floppy ? 2880 : 65536;
        s.insert(d, k2::app::dosDisk({}, sectors, err));
        if (d == k2::Drive::Floppy) s.press(Button::Disk);
        else toScsi(s, 0);
        save(s);
        const auto first = s.disks[int(d)].image;
        s.run(3000);
        s.insert(d, k2::app::dosDisk({{"KEEP.KRZ", std::vector<uint8_t>(200000, 7)}}, sectors, err));
        save(s);
        s.run(3000);
        const auto now = dosFiles(s.disks[int(d)].image);
        CHECK_EQ(now.size(), size_t(2));
        CHECK(now.count("KEEP    KRZ") && now.at("KEEP    KRZ") == std::vector<uint8_t>(200000, 7));
        CHECK(now.count("NEWFILE KRZ") && now.at("NEWFILE KRZ") == dosFiles(first).at("NEWFILE KRZ"));
    }
}

TEST(fw387_floppy_read_only) {
    Studio s;
    if (!s.m) return;
    std::string err;
    makeProgram(s);
    s.insert(k2::Drive::Floppy, k2::app::dosDisk({}, 2880, err), true);
    s.press(Button::Disk);
    s.press(Button::Soft3);
    chooseBank(s);
    confirm(s, "Save as:", Button::Soft5);
    CHECK(s.wait("Disk is write protected", 10));
    CHECK_EQ(s.disks[0].writes, 0);
}

TEST(fw387_scsi_load) {
    Studio s;
    if (!s.m) return;
    std::string err;
    s.insert(k2::Drive::Scsi1, k2::app::dosDisk({{"one.krz", std::vector<uint8_t>(3000, 1)}, {"two.krz", std::vector<uint8_t>(700000, 2)}}, 0, err), true);
    toScsi(s, 1);
    s.press(Button::Soft2);
    CHECK(s.wait("Sel:0/2", 10));
    CHECK(shows(*s.m, "ONE      .KRZ") && shows(*s.m, "TWO      .KRZ"));
}

TEST(fw387_scsi_save) {
    Studio s;
    if (!s.m) return;
    makeProgram(s);
    std::string err;
    s.insert(k2::Drive::Scsi0, k2::app::dosDisk({}, 65536, err));  // what "New hard disk" makes
    toScsi(s, 0);
    save(s);
    CHECK(dosFiles(s.disks[1].image).at("NEWFILE KRZ").size() > (noFactoryBank("3.87C") ? 250 : 500));
    Studio fresh;
    fresh.insert(k2::Drive::Scsi0, s.disks[1].image);
    toScsi(fresh, 0);
    load(fresh);
    CHECK_EQ(fresh.disks[1].writes, 0);
    fresh.press(Button::Program);
    CHECK(fresh.wait(renamed(), 3));
}

TEST(fw387_scsi_read_only) {
    Studio s;
    if (!s.m) return;
    makeProgram(s);
    std::string err;
    s.insert(k2::Drive::Scsi0, k2::app::dosDisk({}, 65536, err), true);
    toScsi(s, 0);
    s.press(Button::Soft3);
    chooseBank(s);
    confirm(s, "Save as:", Button::Soft5);
    confirm(s, "Disk is write protected", Button::Soft6);
    CHECK_EQ(s.disks[1].writes, 0);
    s.run(500);
    s.press(Button::Program);
    CHECK(s.wait("ProgramMode", 5));
}

TEST(fw387_scsi_write_error) {  // the image can't be written
    Studio s;
    if (!s.m) return;
    makeProgram(s);
    std::string err;
    s.insert(k2::Drive::Scsi0, k2::app::dosDisk({}, 65536, err));
    toScsi(s, 0);
    s.press(Button::Soft3);
    chooseBank(s);
    confirm(s, "Save as:", Button::Soft5);
    CHECK(s.wait("Use current directory", 10));
    s.disks[1].broken = true;
    s.press(Button::Soft5);
    CHECK(s.wait("roblem", 60));
    s.press(Button::Soft6);
    s.run(1000);
    s.press(Button::Program);
    CHECK(s.wait("ProgramMode", 20));
}

TEST(fw387_scsi_missing_sectors) {  // the directory is there, the file is not
    Studio s;
    if (!s.m) return;
    std::string err;
    auto image = k2::app::dosDisk({{"NEWFILE.KRZ", std::vector<uint8_t>(3000000, 1)}}, 0, err);
    s.insert(k2::Drive::Scsi0, image);
    s.disks[1].medium.sectors = 200;  // the drive says more than the file has
    toScsi(s, 0);
    s.press(Button::Soft2);
    confirm(s, "NEWFILE", Button::Soft5);
    confirm(s, "Load this file as:200...299", Button::Soft5);
    confirm(s, "Append", Button::Soft5);
    CHECK(s.wait("Problem reading file", 20));
    s.press(Button::Soft6);
    s.run(1000);
    s.press(Button::Program);
    CHECK(s.wait("ProgramMode", 10));
}

namespace {

std::vector<std::array<double, 8>> note(k2::Machine& m, int key, int frames) {
    const uint8_t on[] = {0x90, uint8_t(key), 100};
    m.midi(on, 3);
    std::vector<std::array<double, 8>> x(static_cast<size_t>(frames));
    m.render(reinterpret_cast<double(*)[8]>(x.data()), frames);
    return x;
}

double loudest(const std::vector<std::array<double, 8>>& x) {
    double peak = 0;
    for (const auto& f : x)
        for (double v : f) peak = std::max(peak, std::fabs(v));
    return peak;
}

void loadSamples(Studio& s, const std::vector<uint8_t>& file) {
    std::string err;
    s.insert(k2::Drive::Scsi0, k2::app::dosDisk({{"NEWFILE.KRZ", file}}, 0, err));
    toScsi(s, 0);
    load(s);
    s.press(Button::Program);
    CHECK(s.wait("200*Default Program", 5));
    for (Button b : {Button::Digit2, Button::Digit0, Button::Digit0, Button::Enter}) s.press(b);
    s.run(500);
}

}  // namespace

// The real K2000 forgets its samples when it is switched off, but not at a soft reset. Here they are saved and put back first.
TEST(fw387_samples_survive) {
    Studio s;
    if (!s.m) return;
    loadSamples(s, sampleFile());
    const auto ram = s.m->ram();
    const std::vector<int16_t> samples = s.m->samples();
    std::printf("  %d words kept\n", int(samples.size()));
    CHECK(samples.size() >= 40000 && samples.size() < 50000);
    const double before = loudest(note(*s.m, 60, 24000));
    CHECK(before > .1);

    std::string err;
    const k2::Roms roms = socketRoms("3.87C");
    auto a = k2::app::Engine::create(roms, ram, samples, err);
    CHECK(a->machine().samples() == samples);
    auto b = k2::app::Engine::create(roms, a->ram(), a->samples(), err);
    const auto first = note(a->machine(), 60, 24000), second = note(b->machine(), 60, 24000);
    CHECK(std::fabs(loudest(first) - before) < .02 * before);
    // The same but for the moment of the OS's clock tick, 20 ms at most. How much that alone does, a third machine shows that
    // has the very same memory and plays the note a little later.
    auto c = k2::app::Engine::create(roms, ram, samples, err);
    std::vector<std::array<double, 8>> wait(87);
    c->machine().render(reinterpret_cast<double(*)[8]>(wait.data()), 87);
    const auto later = note(c->machine(), 60, 24000);
    const auto apart = [&](const auto& other) {
        double least = 1;
        for (int lag = -960; lag <= 960 && least > 1e-6; ++lag) {
            double d = 0;
            for (int i = 2000; i < 22000 && d < least; ++i) d = std::max(d, std::fabs(first[size_t(i)][0] - other[size_t(i + lag)][0]));
            least = std::min(least, d);
        }
        return least;
    };
    const double tick = apart(later), kept = apart(second);
    std::printf("  apart by %.2g, and by %.2g from the clock alone\n", kept, tick);
    CHECK(tick < 1e-3 * before && kept <= std::max(1e-6, tick * 1.1));
    auto none = k2::app::Engine::create(roms, ram, {}, err);
    CHECK(none->samples().size() <= 2);  // the OS writes two words to see whether there is RAM
    CHECK(loudest(note(none->machine(), 60, 24000)) < 1e-4);
}

// Notes sound from sample RAM while the OS loads over it, deletes the samples, or loses the disk.
TEST(fw387_samples_while_playing) {
    Studio s;
    if (!s.m) return;
    loadSamples(s, sampleFile());
    double peak = 0;
    const auto play = [&](int ms) {
        for (int i = 0; i < ms; ++i) {
            if (i % 250 == 0) {
                const uint8_t notes[] = {0x90, uint8_t(48 + i / 250 % 24), uint8_t(i / 250 % 2 ? 100 : 0), 0x90, uint8_t(72 - i / 250 % 24), 100};
                s.m->midi(notes, 6);
            }
            double block[48][8];
            s.m->render(block, 48);
            for (auto& f : block)
                for (double v : f) peak = std::isfinite(v) ? std::max(peak, std::fabs(v)) : 1e9;
            for (int d = 0; d < 3; ++d) s.disks[d].serve(s.m->port(k2::Drive(d)));
        }
    };
    const auto tap = [&](Button b, int ms) {
        s.m->scanner.button(uint8_t(b), true);
        play(100);
        s.m->scanner.button(uint8_t(b), false);
        play(ms);
    };
    std::string err;
    s.insert(k2::Drive::Scsi0, k2::app::dosDisk({{"NEWFILE.KRZ", sampleFile(400000, 73)}}, 0, err));
    play(500);
    tap(Button::Disk, 2000);
    tap(Button::Soft2, 3000);
    tap(Button::Soft5, 700);  // the file
    tap(Button::Soft5, 700);  // 200...299
    tap(Button::Soft5, 3000);  // Fill: replaces what plays
    CHECK(s.wait("DiskMode", 20));
    tap(Button::Soft2, 3000);
    tap(Button::Soft5, 700);
    tap(Button::Soft5, 700);
    tap(Button::Soft5, 300);
    s.insert(k2::Drive::Scsi0, {});  // gone in the middle of the load
    s.disks[1].medium = {};
    s.m->insert(k2::Drive::Scsi0, {});
    play(5000);
    CHECK(shows(*s.m, "Problem reading file"));
    tap(Button::Soft6, 1000);
    tap(Button::Program, 1000);
    CHECK(s.wait("ProgramMode", 20));
    CHECK(peak > .1 && peak < 24);
}
