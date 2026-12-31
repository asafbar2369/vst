#include "fx/hd6303.h"

namespace k2 {

namespace {

enum { C = 1, V = 2, Z = 4, N = 8, I = 16, H = 32 };

// Clock cycles, from the HD6303 instruction list at jaapsch.net/psion/mcmnemal.htm. Not there: opcode 00 and the undefined ones (they
// trap) and the entry into an interrupt, taken as long as SWI; JMP indexed is given as 6, taken as 3 like JMP extended.
constexpr uint8_t kCycles[256] = {
    12, 1, 12, 12, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   1, 1, 12, 12, 12, 12, 1, 1, 2, 2, 4, 1, 12, 12, 12, 12,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,      1, 1, 3, 3, 1, 1, 3, 3, 4, 5, 1, 10, 5, 7, 9, 12,
    1, 12, 12, 1, 1, 12, 1, 1, 1, 1, 1, 12, 1, 1, 12, 1, 1, 12, 12, 1, 1, 12, 1, 1, 1, 1, 1, 12, 1, 1, 12, 1,
    6, 7, 7, 6, 6, 7, 6, 6, 6, 6, 6, 5, 6, 4, 3, 5,      6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 4, 6, 4, 3, 5,
    2, 2, 2, 3, 2, 2, 2, 12, 2, 2, 2, 2, 3, 5, 3, 12,    3, 3, 3, 4, 3, 3, 3, 3, 3, 3, 3, 3, 4, 5, 4, 4,
    4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,      4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 4, 4, 5, 6, 5, 5,
    2, 2, 2, 3, 2, 2, 2, 12, 2, 2, 2, 2, 3, 12, 3, 12,   3, 3, 3, 4, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4,
    4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,      4, 4, 4, 5, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5};
constexpr int kEntry = 12, kTrap = 0xFFEE;

}  // namespace

void Hd6303::reset() {
    for (uint8_t& v : own_) v = 0;
    regs = {};
    regs.cc = 0xC0 | I;
    irq_ = full_ = compare_ = asleep_ = stacked_ = false;
    counter_ = 0;
    regs.pc = rd16(0xFFFE);
}

// ponytail: of the timer only what the firmware uses: counter, output compare. No input capture, overflow or sending.
uint8_t Hd6303::rd(uint16_t a) {
    if (a >= 0x20) return read(a);
    switch (a) {
        case 0x08: return uint8_t((own_[8] & 0x1F) | (compare_ ? 0x40 : 0));
        case 0x09: low_ = uint8_t(counter_); return uint8_t(counter_ >> 8);
        case 0x0A: return low_;
        case 0x11: return uint8_t((own_[0x11] & 0x1F) | 0x20 | (full_ ? 0x80 : 0));
        case 0x12: full_ = false; return received_;
        default: return own_[a];
    }
}

void Hd6303::wr(uint16_t a, uint8_t v) {
    if (a >= 0x20) return write(a, v);
    own_[a] = v;
    if (a == 0x02 && port) port(v);
    if (a == 0x0B || a == 0x0C) compare_ = false;
}

uint16_t Hd6303::rd16(uint16_t a) {
    const int high = rd(a);
    return uint16_t(high << 8 | rd(uint16_t(a + 1)));
}

void Hd6303::wr16(uint16_t a, uint16_t v) {
    wr(a, uint8_t(v >> 8));
    wr(uint16_t(a + 1), uint8_t(v));
}

uint16_t Hd6303::fetch16() {
    const uint16_t v = rd16(regs.pc);
    regs.pc = uint16_t(regs.pc + 2);
    return v;
}

bool Hd6303::receive(uint8_t byte) {
    if (full_) return false;
    received_ = byte;
    return full_ = true;
}

int Hd6303::vector() {
    if (irq_) return 0xFFF8;
    if (compare_ && own_[8] & 8) return 0xFFF4;
    if (full_ && listening()) return 0xFFF0;
    return 0;
}

int Hd6303::step() {
    int cycles = 1;
    const int v = vector();
    if (v) asleep_ = false;
    if (v && !(regs.cc & I)) {
        if (!stacked_) pushAll();
        stacked_ = false;
        regs.cc |= I;
        regs.pc = rd16(uint16_t(v));
        cycles = kEntry;
    } else if (!asleep_ && !stacked_) {
        cycles = execute();
    }
    const uint16_t compare = uint16_t(own_[0x0B] << 8 | own_[0x0C]);
    counter_ = uint16_t(counter_ + cycles);
    if (uint16_t(counter_ - compare) < cycles) compare_ = true;
    return cycles;
}

void Hd6303::pushAll() {
    push(uint8_t(regs.pc));
    push(uint8_t(regs.pc >> 8));
    push(uint8_t(regs.x));
    push(uint8_t(regs.x >> 8));
    push(regs.a);
    push(regs.b);
    push(regs.cc);
}

uint8_t Hd6303::nzv(int r, int v) {
    flags(N | Z | V, (r & 0x80 ? N : 0) | (r & 0xFF ? 0 : Z) | (v ? V : 0));
    return uint8_t(r);
}

uint16_t Hd6303::nzv16(int r, int v) {
    flags(N | Z | V, (r & 0x8000 ? N : 0) | (r & 0xFFFF ? 0 : Z) | (v ? V : 0));
    return uint16_t(r);
}

uint8_t Hd6303::add(int x, int y, int carry) {
    const int r = x + y + carry;
    flags(H | C, ((x & 15) + (y & 15) + carry > 15 ? H : 0) | (r >> 8));
    return nzv(r, ~(x ^ y) & (x ^ r) & 0x80);
}

uint8_t Hd6303::sub(int x, int y, int carry) {
    const int r = x - y - carry;
    flags(C, r < 0);
    return nzv(r, (x ^ y) & (x ^ r) & 0x80);
}

uint8_t Hd6303::modify(int op, uint8_t x) {
    int r = 0, carry = 0;
    switch (op) {
        case 0x0: flags(C, x != 0); return nzv(-x, x == 0x80);             // NEG
        case 0x3: flags(C, 1); return nzv(~x);                              // COM
        case 0xA: return nzv(x - 1, x == 0x80);                             // DEC
        case 0xC: return nzv(x + 1, x == 0x7F);                             // INC
        case 0xD: flags(C, 0); return nzv(x);                               // TST
        case 0xF: flags(C, 0); return nzv(0);                               // CLR
        case 0x4: r = x >> 1; carry = x & 1; break;                         // LSR
        case 0x6: r = x >> 1 | (regs.cc & C) << 7; carry = x & 1; break;    // ROR
        case 0x7: r = x >> 1 | (x & 0x80); carry = x & 1; break;            // ASR
        case 0x8: r = x << 1; carry = x >> 7; break;                        // ASL
        default: r = x << 1 | (regs.cc & C); carry = x >> 7;                // ROL
    }
    flags(C, carry);
    return nzv(r, (r >> 7 & 1) ^ carry);
}

void Hd6303::jump(uint16_t to) {
    push(uint8_t(regs.pc));
    push(uint8_t(regs.pc >> 8));
    regs.pc = to;
}

void Hd6303::accumulator(uint8_t op) {
    const int low = op & 15, mode = op >> 4 & 3;
    const bool second = op & 0x40, wide = low == 3 || low == 0xC || low == 0xE;
    if (op == 0x8D) {
        const int8_t d = int8_t(fetch());
        return jump(uint16_t(regs.pc + d));
    }
    uint16_t at = regs.pc;
    if (mode == 0) regs.pc = uint16_t(at + (wide ? 2 : 1));
    else if (mode == 1) at = fetch();
    else if (mode == 2) at = uint16_t(regs.x + fetch());
    else at = fetch16();
    uint8_t& acc = second ? regs.b : regs.a;
    const int d = regs.a << 8 | regs.b;
    const auto put = [this](int v) {
        regs.a = uint8_t(v >> 8);
        regs.b = uint8_t(v);
    };
    const auto less = [this](int x, int y) {
        const int r = x - y;
        flags(C, r < 0);
        return nzv16(r, (x ^ y) & (x ^ r) & 0x8000);
    };
    switch (low) {
        case 0x0: acc = sub(acc, rd(at), 0); break;
        case 0x1: sub(acc, rd(at), 0); break;
        case 0x2: acc = sub(acc, rd(at), regs.cc & C); break;
        case 0x3: {
            const int m = rd16(at);
            if (!second) {
                put(less(d, m));
            } else {
                flags(C, (d + m) >> 16);
                put(nzv16(d + m, ~(d ^ m) & (d ^ (d + m)) & 0x8000));
            }
            break;
        }
        case 0x4: acc = nzv(acc & rd(at)); break;
        case 0x5: nzv(acc & rd(at)); break;
        case 0x6: acc = nzv(rd(at)); break;
        case 0x7: wr(at, nzv(acc)); break;
        case 0x8: acc = nzv(acc ^ rd(at)); break;
        case 0x9: acc = add(acc, rd(at), regs.cc & C); break;
        case 0xA: acc = nzv(acc | rd(at)); break;
        case 0xB: acc = add(acc, rd(at), 0); break;
        case 0xC:
            if (second) put(nzv16(rd16(at)));
            else less(regs.x, rd16(at));
            break;
        case 0xD:
            if (second) wr16(at, nzv16(d));
            else jump(at);
            break;
        case 0xE: (second ? regs.x : regs.sp) = nzv16(rd16(at)); break;
        default: wr16(at, nzv16(second ? regs.x : regs.sp));
    }
}

int Hd6303::execute() {
    const uint8_t op = fetch();
    const int high = op >> 4, low = op & 15, cycles = kCycles[op];
    auto& r = regs;
    const int d = r.a << 8 | r.b;
    const auto put = [&r](int v) {
        r.a = uint8_t(v >> 8);
        r.b = uint8_t(v);
    };
    const auto shifted = [&](int v, int carry) {
        flags(C, carry);
        put(nzv16(v, (v >> 15 & 1) ^ carry));
    };
    const auto pull16 = [this] {
        const int h = pull();
        return uint16_t(h << 8 | pull());
    };
    // Opcode 0 and the undefined ones: the processor traps them.
    if (cycles == kEntry && op != 0x3F) {
        pushAll();
        r.cc |= I;
        r.pc = rd16(kTrap);
        return cycles;
    }
    if (high >= 8) {
        accumulator(op);
    } else if (high == 2) {
        const int8_t to = int8_t(fetch());
        const bool n = r.cc & N, z = r.cc & Z, v = r.cc & V, c = r.cc & C;
        const bool test[8] = {true, !c && !z, !c, !z, !v, !n, n == v, !z && n == v};
        if (test[low >> 1] != bool(low & 1)) r.pc = uint16_t(r.pc + to);
    } else if (high == 4 || high == 5) {
        uint8_t& acc = high == 5 ? r.b : r.a;
        acc = modify(low, acc);
    } else if (high >= 6) {
        if (low == 1 || low == 2 || low == 5 || low == 11) {  // AIM, OIM, EIM, TIM
            const uint8_t mask = fetch();
            const uint16_t at = uint16_t(fetch() + (high == 6 ? r.x : 0));
            const uint8_t m = rd(at), v = nzv(low == 2 ? m | mask : low == 5 ? m ^ mask : m & mask);
            if (low != 11) wr(at, v);
            return cycles;
        }
        const uint16_t at = high == 6 ? uint16_t(r.x + fetch()) : fetch16();
        if (low == 14) {
            r.pc = at;
            return cycles;
        }
        const uint8_t v = modify(low, low == 15 ? uint8_t(0) : rd(at));
        if (low != 13) wr(at, v);
    } else {
        switch (op) {
            case 0x01: break;
            case 0x04: shifted(d >> 1, d & 1); break;
            case 0x05: shifted(d << 1 & 0xFFFF, d >> 15); break;
            case 0x06: r.cc = uint8_t(r.a | 0xC0); break;
            case 0x07: r.a = r.cc; break;
            case 0x08: flags(Z, ++r.x ? 0 : Z); break;
            case 0x09: flags(Z, --r.x ? 0 : Z); break;
            case 0x0A: flags(V, 0); break;
            case 0x0B: flags(V, V); break;
            case 0x0C: flags(C, 0); break;
            case 0x0D: flags(C, C); break;
            case 0x0E: flags(I, 0); break;
            case 0x0F: flags(I, I); break;
            case 0x10: r.a = sub(r.a, r.b, 0); break;
            case 0x11: sub(r.a, r.b, 0); break;
            case 0x16: r.b = nzv(r.a); break;
            case 0x17: r.a = nzv(r.b); break;
            case 0x18: put(r.x); r.x = uint16_t(d); break;
            case 0x19: {  // DAA; V, which Hitachi leaves undefined, stays
                const int h = r.a >> 4, l = r.a & 15, v = r.cc & V;
                int add = l > 9 || r.cc & H ? 6 : 0;
                if (r.cc & C || h > 9 || (h > 8 && l > 9)) {
                    add |= 0x60;
                    flags(C, C);
                }
                r.a = nzv(r.a + add, v);
                break;
            }
            case 0x1A: asleep_ = true; break;
            case 0x1B: r.a = add(r.a, r.b, 0); break;
            case 0x30: r.x = uint16_t(r.sp + 1); break;
            case 0x31: ++r.sp; break;
            case 0x32: r.a = pull(); break;
            case 0x33: r.b = pull(); break;
            case 0x34: --r.sp; break;
            case 0x35: r.sp = uint16_t(r.x - 1); break;
            case 0x36: push(r.a); break;
            case 0x37: push(r.b); break;
            case 0x38: r.x = pull16(); break;
            case 0x39: r.pc = pull16(); break;
            case 0x3A: r.x = uint16_t(r.x + r.b); break;
            case 0x3B:
                r.cc = uint8_t(pull() | 0xC0);
                r.b = pull();
                r.a = pull();
                r.x = pull16();
                r.pc = pull16();
                break;
            case 0x3C: push(uint8_t(r.x)); push(uint8_t(r.x >> 8)); break;
            case 0x3D: put(r.a * r.b); flags(C, r.b >> 7); break;
            case 0x3E: pushAll(); stacked_ = true; break;
            default: pushAll(); r.cc |= I; r.pc = rd16(0xFFFA);  // SWI
        }
    }
    return cycles;
}

}  // namespace k2
