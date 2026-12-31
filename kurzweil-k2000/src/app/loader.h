#pragma once
// Objects into and out of a K2000 that nobody plays yet, over its own SysEx: the original OS takes them in as from an owner's
// computer. The exchange follows K2VAST's player (NOTICE.md). For a machine that runs with the audio there is ObjectLink.
#include <algorithm>
#include <initializer_list>
#include <optional>

#include "k2/machine.h"
#include "objects/sysex.h"

namespace k2::app {

using namespace kv;

class Loader {
    static constexpr uint64_t kMs = 16000;

public:
    explicit Loader(k2::Machine& m) : m_(m), gap_(m.midiGap) { m_.midiGap = 1200; }  // about four times the line's speed
    ~Loader() { m_.midiGap = gap_; }

    std::optional<sysex::Answer> ask(const Bytes& message, std::initializer_list<int> answers) {
        uint8_t b;
        while (m_.midiOut(b)) {}
        if (!m_.midi(message.data(), int(message.size()))) return {};
        Bytes in;
        for (int ms = 0; ms < 20000; ++ms) {
            m_.run(kMs);
            while (m_.midiOut(b)) {
                if (b == 0xF0) in.clear();
                in.push_back(b);
                if (b != 0xF7) continue;
                if (auto a = sysex::parse(in); a && std::find(answers.begin(), answers.end(), a->msg) != answers.end()) return a;
            }
        }
        return {};
    }
    bool write(const Object& o, int64_t address = 0) {
        const auto a = ask(sysex::write(0, o.hash, o.name, sysex::objectBytes(o, address)), {sysex::Info, sysex::Dack, sysex::Dnak});
        return a && a->msg != sysex::Dnak;
    }
    // Its sound goes into sample RAM at that word, which the OS sees from $2000000 on.
    bool writeSample(const Sample& s, size_t at) {
        size_t to = at;
        for (const auto& h : s.headers) {
            if (!h.needsLoad()) continue;
            const size_t n = h.sound.size / 2;
            int16_t* room = m_.sampleRoom(to, n);
            if (!room) return false;
            for (size_t i = 0; i < n; ++i) room[i] = int16_t(h.sound.at(int(i)));
            to += n;
        }
        return write(s, int64_t(0x2000000 + at));
    }
    std::optional<sysex::Answer> info(int hash) { return ask(sysex::dir(0, hash), {sysex::Info}); }
    Bytes read(int hash) {
        Bytes d;
        const auto i = info(hash);
        while (i && int(d.size()) < i->size) {
            const auto part = ask(sysex::dump(0, hash, int(d.size()), std::min(256, i->size - int(d.size()))), {sysex::Load, sysex::Dnak});
            if (!part || part->msg != sysex::Load || !part->ok || part->data.empty()) return {};
            d.insert(d.end(), part->data.begin(), part->data.end());
        }
        return d;
    }

private:
    k2::Machine& m_;
    uint64_t gap_;
};

}  // namespace k2::app
