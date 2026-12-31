#pragma once
// Without the setup and sample ROMs there is no factory program to play. The tests then use this bank: 199 plain programs of
// their own, made of one sine sample and the K2000's oscillators. It is not Kurzweil's content and does not stand in for it: what
// checks the factory programs themselves is BLOCKED without their ROMs.
#include "app/first_start.h"
#include "vast_host.h"

namespace vast {

constexpr int kOwnKeymap = 199;  // and sample; 200 and up are the user's, which the disk tests load and save

inline int sourceNumber(const char* name) {
    for (int v = 0; v < 256; ++v)
        if (prog::sourceName(v) == name) return v;
    return 0;
}

// 98: the sample, in the middle, with a release of about 1 s. 84: the sample, moved from side to side by LFO1. Others: every
// algorithm in turn, with an oscillator where it takes one.
inline prog::Ptr ownProgram(int id) {
    const int algorithm = id == 84 ? 2 : id == 98 || id == 31 || id == 1 ? 1 : 1 + id % 31;
    auto p = plainEnvelope(prog::setAlgorithm(prog::newProgram(id, "Test " + std::to_string(id)), 0, algorithm), 0, id == 98 ? 40 : 10 + id % 20);
    if (prog::usesKeymap(algorithm)) p = with(p, 0, "keymap", "keymap", kOwnKeymap);
    if (algorithm >= 8)
        for (const auto& b : prog::blocks(*p, 0))
            if (b.block == 1)
                for (int c : {27, 29, 23})  // SAW, SQUARE, SINE
                    if (id % 2 && std::find(b.choices.begin(), b.choices.end(), c) != b.choices.end()) {
                        p = prog::setFunction(p, 0, 1, c);
                        break;
                    }
    if (id == 84) {  // its two wires go to the two sides
        for (int block : {3, 4})
            for (const auto& x : prog::outputFields(block))
                if (x.id == "pan") p = prog::set(p, 0, x, block == 3 ? -7 : 7);
        p = page(p, 0, 3, "POS", 0, 0);
        const auto f = prog::inputFields(3, "POS");
        for (const auto& x : f) {
            if (x.id == "src1") p = prog::set(p, 0, x, sourceNumber("LFO1"));
            if (x.id == "depth") p = prog::set(p, 0, x, x.max);
        }
        for (const auto& m : prog::modulators(false))
            if (m.name == "LFO1")
                for (const auto& x : m.fields) {
                    if (x.id == "minRate" || x.id == "maxRate") p = prog::set(p, 0, x, *x.parse("2"));
                    if (x.id == "shape") p = prog::set(p, 0, x, 1);
                }
    }
    return p;
}

inline bool loadOwnBank(k2::Machine& m) {
    if (!k2::app::setReceivePage(m, true)) return false;
    Loader l(m);
    audio::Info info;
    info.root = 69;
    info.loop = {4800, 9599};  // whole periods
    if (!l.writeSample(*wave(kOwnKeymap, {sine(440, 9600)}, 48000, info), 2)) return false;  // the OS keeps two words of its own, a test for RAM, before it
    if (!l.write(*keymap::assign(keymap::newKeymap(kOwnKeymap, "Test sine"), 0, 0, 127, kOwnKeymap, 1))) return false;
    for (int id = 1; id < 200; ++id)
        if (!l.write(*ownProgram(id))) return false;
    // The OS looks up its directory of keymaps once, when it starts. Without a setup ROM there was none yet, and a note would make
    // it follow a null pointer.
    m.run(500 * kMilli);
    m.powerOn();
    m.run(5000 * kMilli);
    uint8_t b;
    while (m.midiOut(b)) {}
    return true;
}

}  // namespace vast
