#include "k2/tmp68301.h"

#include <algorithm>
#include <cstring>

namespace k2 {

void Tmp68301::reset() {
    std::memset(regs_, 0, sizeof regs_);
    regs_[0x94] = regs_[0x95] = 0xFF;  // everything masked
    base_ = 0xFFFC00;
    pending_ = 0;
    for (auto& t : timer_) t = {};
    for (auto& s : serial_) s = {};
    for (auto& e : external_) e = false;
    lag_ = 0;
    update();
}

// Source numbers are vector numbers less the vector base: 0-2 external, 4-6 timers, 8 + 4n serial n error,
// + 1 receive, + 2 transmit.
int Tmp68301::levelOf(int s) const {
    const int reg = s < kTimer ? 0x81 + 2 * s : s < kSerial ? 0x8F + 2 * (s - kTimer) : 0x87 + 2 * ((s - kSerial) / 4);
    return regs_[reg] & 7;
}

int Tmp68301::maskBit(int s) { return s < kTimer ? s : s < kSerial ? 8 + (s - kTimer) : 4 + (s - kSerial) / 4; }

uint16_t Tmp68301::pendingBits() const {
    uint16_t v = 0;
    for (int s = 0; s < kSources; ++s)
        if (pending_ >> s & 1) v |= uint16_t(1 << maskBit(s));
    return v;
}

void Tmp68301::update() {
    ipl_ = 0;
    if (pending_) {
        const uint16_t mask = word(0x94);
        for (int s = 0; s < kSources; ++s)
            if ((pending_ >> s & 1) && !(mask >> maskBit(s) & 1)) ipl_ = std::max(ipl_, levelOf(s));
    }
    int64_t next = kIdle;
    for (int t = 0; t < 3; ++t)
        if (running(t))
            next = std::min(next, (int64_t(limit(t) - std::min(timer_[t].count, limit(t) - 1)) << prescale(t)) -
                                      timer_[t].phase);
    for (const auto& s : serial_)
        if (s.left) next = std::min<int64_t>(next, s.left);
    next_ = int(next);
}

int Tmp68301::acknowledge(int level) {
    const uint16_t mask = word(0x94);
    for (int s = 0; s < kSources; ++s)
        if ((pending_ >> s & 1) && !(mask >> maskBit(s) & 1) && levelOf(s) == level) {
            pending_ &= ~(1u << s);
            update();
            return (regs_[0x9B] & 0xE0) | s;
        }
    return regs_[0x9B] | 0x1F;  // spurious
}

void Tmp68301::setExternal(int n, bool active) {
    if (active && !external_[n]) pending_ |= 1u << n;
    external_[n] = active;
    update();
}

// Baud divisor 4 with prescaler $10 is 31,250 baud, 512 clocks a bit; 10 bits a byte.
int Tmp68301::byteClocks(int ch) const {
    const int prescaler = regs_[0x18D] ? regs_[0x18D] : 256, divisor = regs_[0x185 + 0x10 * ch] ? regs_[0x185 + 0x10 * ch] : 256;
    return prescaler * divisor * 8 * 10;
}

void Tmp68301::load(int ch) {
    Serial& s = serial_[ch];
    if (s.left || !s.holdFull) return;
    s.shift = s.hold;
    s.holdFull = false;
    s.left = byteClocks(ch);
    if (regs_[0x183 + 0x10 * ch] & 1) pending_ |= 1u << (kSerial + 4 * ch + 2);
}

void Tmp68301::sync() {
    const int clocks = lag_;
    lag_ = 0;
    for (int i = 0; i < 3; ++i) {
        if (!running(i)) continue;
        Timer& t = timer_[i];
        const uint64_t total = uint64_t(t.phase) + uint64_t(clocks);
        t.phase = uint32_t(total & ((1u << prescale(i)) - 1));
        const uint64_t count = t.count + (total >> prescale(i));
        if (count >= limit(i) && (word(0x200 + 0x20 * i) & 4)) pending_ |= 1u << (kTimer + i);
        t.count = uint32_t(count % limit(i));
    }
    for (int ch = 0; ch < 3; ++ch) {
        Serial& s = serial_[ch];
        for (int left = clocks; s.left; load(ch)) {
            if (s.left > left) {
                s.left -= left;
                break;
            }
            left -= s.left;
            s.left = 0;
            if (s.outCount < 4) s.out[s.outCount++] = s.shift;
        }
    }
    update();
}

bool Tmp68301::receive(int ch, uint8_t byte) {
    Serial& s = serial_[ch];
    if (s.rxFull || !(regs_[0x183 + 0x10 * ch] & 4)) return false;
    s.rx = byte;
    s.rxFull = true;
    pending_ |= 1u << (kSerial + 4 * ch + 1);
    update();
    return true;
}

bool Tmp68301::transmitted(int& channel, uint8_t& byte) {
    for (int ch = 0; ch < 3; ++ch) {
        Serial& s = serial_[ch];
        if (!s.outCount) continue;
        channel = ch;
        byte = s.out[0];
        --s.outCount;
        std::memmove(s.out, s.out + 1, sizeof s.out - 1);
        return true;
    }
    return false;
}

uint8_t Tmp68301::read8(uint32_t o) {
    o &= 0x3FF;
    if (o >= 0x180 && o < 0x1B0) {
        Serial& s = serial_[(o - 0x180) >> 4];
        if ((o & 15) == 7) return uint8_t((s.holdFull ? 0 : 1) | (s.rxFull ? 2 : 0) | (s.holdFull || s.left ? 0 : 4));
        if ((o & 15) == 9) {
            s.rxFull = false;
            return s.rx;
        }
    }
    const uint16_t w = read16(o & ~1u);
    return uint8_t(o & 1 ? w : w >> 8);
}

uint16_t Tmp68301::read16(uint32_t o) {
    o &= 0x3FE;
    if (o == 0x96) return pendingBits();
    if (o == 0x10A) {  // data: outputs read back, inputs come from the pins
        const uint16_t out = word(0x100);
        return uint16_t((word(o) & out) | (portIn & ~out));
    }
    if (o >= 0x180 && o < 0x1B0 && ((o & 14) == 6 || (o & 14) == 8)) return read8(o | 1);
    if (o >= 0x200 && o < 0x260 && (o & 31) == 12) {
        sync();
        return uint16_t(timer_[(o - 0x200) >> 5].count);
    }
    return word(o);
}

void Tmp68301::write8(uint32_t o, uint8_t v) {
    o &= 0x3FF;
    if ((o & ~1u) == 0x96) return write16(o & ~1u, uint16_t(o & 1 ? 0xFF00 | v : v << 8 | 0xFF));
    sync();
    regs_[o] = v;
    wrote(o & ~1u, o & 1);
}

void Tmp68301::write16(uint32_t o, uint16_t v) {
    o &= 0x3FE;
    sync();
    if (o == 0x96) {  // writing 0 clears a pending bit
        for (int s = 0; s < kSources; ++s)
            if (!(v >> maskBit(s) & 1)) pending_ &= ~(1u << s);
        return update();
    }
    regs_[o] = uint8_t(v >> 8);
    regs_[o + 1] = uint8_t(v);
    wrote(o, true);
}

void Tmp68301::wrote(uint32_t o, bool lowByte) {
    if (o == 0x0C) base_ = uint32_t(word(o)) << 8;
    if (o >= 0x180 && o < 0x1B0 && lowByte) {
        const int ch = int(o - 0x180) >> 4;
        Serial& s = serial_[ch];
        const uint32_t transmit = 1u << (kSerial + 4 * ch + 2);
        if ((o & 15) == 2) {
            if (!(regs_[o + 1] & 1)) pending_ &= ~transmit;
            else if (!s.holdFull) pending_ |= transmit;
        }
        if ((o & 15) == 8) {
            s.hold = regs_[o + 1];
            s.holdFull = true;
            pending_ &= ~transmit;
            load(ch);
        }
    }
    if (o >= 0x200 && o < 0x260 && (o & 31) == 0) timer_[(o - 0x200) >> 5] = {};
    update();
}

}  // namespace k2
