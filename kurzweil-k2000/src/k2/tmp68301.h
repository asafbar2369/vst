#pragma once
// The TMP68301's on-chip peripherals: interrupt controller, 3 timers, 3 serial channels, parallel port.
// Register meanings come from how OS v1.0C uses them (docs/, "Known facts"), not from a datasheet.
#include <cstdint>

namespace k2 {

class Tmp68301 {
public:
    Tmp68301() { reset(); }
    void reset();
    uint32_t base() const { return base_; }
    uint8_t read8(uint32_t offset);  // offset 0..0x3FF from base()
    void write8(uint32_t offset, uint8_t v);
    uint16_t read16(uint32_t offset);
    void write16(uint32_t offset, uint16_t v);
    void advance(int clocks) {
        lag_ += clocks;
        if (lag_ >= next_) sync();
    }
    int clocksToEvent() const { return next_ - lag_; }
    int ipl() const { return ipl_; }                // highest enabled pending level, 0..7
    int acknowledge(int level);                     // the vector; clears that source's pending bit
    void setExternal(int n, bool active);           // n 0..2; becoming active makes it pending
    bool receive(int channel, uint8_t byte);        // false while the last byte is unread
    bool transmitted(int& channel, uint8_t& byte);  // takes one finished byte
    uint16_t portIn = 0xFFFF;                       // parallel inputs

private:
    static constexpr int kIdle = 1 << 30;
    // Interrupt sources, in vector order from the vector base.
    static constexpr int kTimer = 4, kSerial = 8, kSources = 20;
    struct Timer {
        uint32_t phase, count;  // clocks into the current tick; ticks
    };
    struct Serial {
        uint8_t rx, hold, shift;
        bool rxFull, holdFull;
        int left;        // clocks until the shifting byte is out; 0 = idle
        uint8_t out[4];  // finished bytes not yet taken
        int outCount;
    };

    uint16_t word(uint32_t o) const { return uint16_t(regs_[o] << 8 | regs_[o + 1]); }
    void wrote(uint32_t wordOffset, bool lowByte);
    void sync();
    void update();  // ipl_ and next_
    void load(int channel);
    int levelOf(int source) const;
    uint16_t pendingBits() const;
    static int maskBit(int source);
    int byteClocks(int channel) const;
    bool running(int t) const { return (word(0x200 + 0x20 * t) & 3) == 1; }
    uint32_t limit(int t) const {
        const uint32_t v = word(0x204 + 0x20 * t);
        return v ? v : 0x10000;
    }
    int prescale(int t) const { return (word(0x200 + 0x20 * t) >> 10) & 15; }

    uint8_t regs_[0x400];
    uint32_t base_;
    uint32_t pending_;  // one bit per source
    Timer timer_[3];
    Serial serial_[3];
    bool external_[3];
    int lag_, next_, ipl_;
};

}  // namespace k2
