#pragma once
// Whole MIDI messages from a stream of bytes: running status written out, real-time bytes alone, also from inside others.
#include <cstdint>
#include <vector>

namespace k2::app {

class MidiSplit {
public:
    static constexpr size_t kLongest = 65536;  // a longer SysEx is dropped whole
    MidiSplit() : sysex_(kLongest) {}

    template <class F> void feed(uint8_t byte, F&& message) {  // message(const uint8_t*, int)
        if (byte >= 0xF8) return message(&byte, 1);
        if (inSysex_ && (byte < 0x80 || byte == 0xF7)) {
            if (length_ < kLongest) sysex_[length_] = byte;
            ++length_;
            if (byte == 0xF7) {
                inSysex_ = false;
                if (length_ <= kLongest) message(sysex_.data(), int(length_));
            }
            return;
        }
        if (byte & 0x80) {
            inSysex_ = byte == 0xF0;
            sysex_[0] = byte;
            length_ = 1;
            have_ = 0;
            status_ = uint8_t(byte < 0xF0 || byte == 0xF1 || byte == 0xF2 || byte == 0xF3 ? byte : 0);
            if (byte == 0xF6) message(&byte, 1);
            return;
        }
        if (!status_) return;
        data_[have_++] = byte;
        const int kind = status_ >> 4;
        if (have_ < (kind == 0xC || kind == 0xD || status_ == 0xF1 || status_ == 0xF3 ? 1 : 2)) return;
        const uint8_t whole[3] = {status_, data_[0], data_[1]};
        message(whole, 1 + have_);
        have_ = 0;
        if (status_ >= 0xF0) status_ = 0;
    }

private:
    std::vector<uint8_t> sysex_;
    size_t length_ = 0;
    bool inSysex_ = false;
    uint8_t status_ = 0, data_[2] = {};
    int have_ = 0;
};

}  // namespace k2::app
