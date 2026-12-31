#include "app/first_start.h"

#include <algorithm>
#include <string>

#include "app/loader.h"
#include "k2/buttons.h"
#include "objects/keymap_edit.h"
#include "objects/program.h"

namespace k2::app {

namespace {

constexpr uint64_t kMs = 16000;

void press(Machine& m, Button b) {
    m.scanner.button(uint8_t(b), true);
    m.run(100 * kMs);
    m.scanner.button(uint8_t(b), false);
    m.run(200 * kMs);
}

bool shows(const Machine& m, const char* text) { return m.screen().find(text) != std::string::npos; }

prog::Ptr init(int id, const char* name, int algorithm, int block, const char* oscillator) {
    auto p = prog::setAlgorithm(prog::newProgram(id, name), 0, algorithm);
    for (const auto& b : prog::blocks(*p, 0))
        if (b.block == block)
            for (int c : b.choices)
                if (prog::functionName(c) == oscillator) return prog::setFunction(p, 0, block, c);
    return nullptr;
}

}  // namespace

bool setupMissing(const Roms& roms) {
    return std::all_of(roms.setupHi.begin(), roms.setupHi.end(), [](uint8_t v) { return v == 0xFF; });
}

bool samplesMissing(const Roms& roms) {
    return std::all_of(roms.pcm.begin(), roms.pcm.end(), [](const auto& r) { return std::all_of(r.begin(), r.end(), [](uint8_t v) { return v == 0; }); });
}

bool setReceivePage(Machine& m, bool localKeyboard) {
    press(m, Button::Midi);
    press(m, Button::Soft2);  // RECV
    for (Button b : {Button::Right, Button::Down, Button::Digit6, Button::Enter}) press(m, b);
    m.run(300 * kMs);
    bool done = shows(m, "SCSI ID   :6");
    if (!localKeyboard) {  // channel 1 at first, which is where the notes come in: the OS would send each of them back to the DAW
        for (Button b : {Button::Down, Button::Down, Button::Minus}) press(m, b);
        done = done && shows(m, "LocalKbdCh:None");
    }
    press(m, Button::Program);
    return done;
}

bool startWithoutSetup(Machine& m) {
    return setReceivePage(m, false) && Loader(m).write(*keymap::newKeymap(kFirstOwn, "Empty")) && addInitPrograms(m);
}

bool addInitPrograms(Machine& m) {
    Loader to(m);
    const struct { const char* name; int algorithm, block; const char* oscillator; } programs[] = {
        {"Init Saw", 8, 1, "SAW"}, {"Init Square", 8, 1, "SQUARE"}, {"Init Sine", 8, 1, "SINE"}};
    int id = kFirstOwn;
    for (const auto& p : programs) {
        const auto made = init(id++, p.name, p.algorithm, p.block, p.oscillator);
        if (!made || !to.write(*made)) return false;
    }
    // The OS looks up its directory of keymaps once, when it starts.
    m.run(500 * kMs);
    m.powerOn();
    for (int i = 0; i < 100 && !shows(m, "ProgramMode"); ++i) m.run(100 * kMs);
    m.run(1000 * kMs);
    const auto select = sysex::selectProgram(0, kFirstOwn);
    m.midi(select.data(), int(select.size()));
    m.run(1000 * kMs);
    for (uint8_t b; m.midiOut(b);) {}
    return shows(m, "ProgramMode");
}

}  // namespace k2::app
