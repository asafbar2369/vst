#pragma once
// Hitachi HD6303R, the effects unit's processor, with its timer (output compare only) and serial receiver.
#include <cstdint>
#include <functional>

namespace k2 {

class Hd6303 {
public:
    std::function<uint8_t(uint16_t)> read;  // everything outside its own registers $00-$1F
    std::function<void(uint16_t, uint8_t)> write;
    std::function<void(uint8_t)> port;      // port 1's outputs changed
    struct Regs {
        uint8_t a, b, cc;
        uint16_t x, sp, pc;
    } regs{};

    void reset();
    int step();              // one instruction or interrupt entry -> clock cycles
    void irq(bool level) { irq_ = level; }
    bool receive(uint8_t byte);  // false while the last byte hasn't been read
    bool listening() const { return (own_[0x11] & 0x18) == 0x18; }  // receiver and its interrupt on

private:
    uint8_t rd(uint16_t a);
    void wr(uint16_t a, uint8_t v);
    uint16_t rd16(uint16_t a);
    void wr16(uint16_t a, uint16_t v);
    void push(uint8_t v) { wr(regs.sp--, v); }
    uint8_t pull() { return rd(++regs.sp); }
    void pushAll();
    int vector();            // of the most urgent waiting interrupt, 0 if none
    uint8_t fetch() { return rd(regs.pc++); }
    uint16_t fetch16();
    int execute();
    void flags(int mask, int v) { regs.cc = uint8_t((regs.cc & ~mask) | (v & mask)); }
    uint8_t nzv(int r, int v = 0);          // sets N, Z and V
    uint16_t nzv16(int r, int v = 0);
    uint8_t add(int x, int y, int carry);
    uint8_t sub(int x, int y, int carry);
    uint8_t modify(int op, uint8_t x);      // NEG, COM, LSR...: the low digit of the opcode
    void accumulator(uint8_t op);           // $80-$FF
    void jump(uint16_t to);                 // JSR, BSR

    uint8_t own_[0x20] = {};
    uint8_t received_ = 0, low_ = 0;
    bool irq_ = false, full_ = false, compare_ = false, asleep_ = false, stacked_ = false;
    uint16_t counter_ = 0;
};

}  // namespace k2
