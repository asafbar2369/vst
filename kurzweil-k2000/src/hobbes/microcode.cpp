#include "hobbes/microcode.h"

namespace k2 {

Step decodeStep(uint32_t w) {
    Step s;
    s.alu = w >> 20 & 3;    // A+B, A+B wrapping, A-B, B-A
    s.other = w >> 19 & 1;
    s.mem = w >> 16 & 7;    // 4, 5 read; 1, 5, 7 start a write; 2, 3, 6, 7 finish one
    s.y = w >> 14 & 3;
    s.x = w >> 12 & 3;
    s.c = w >> 10 & 3;
    s.b = w >> 8 & 3;
    s.a = w >> 6 & 3;
    s.scale = w >> 4 & 3;
    s.src = w & 15;
    s.doubles = (w & 0xFFFF) == 4;  // fitted to the manual's levels, see NOTES.md
    return s;
}

int64_t coefficient(int32_t code, int64_t x) {
    const int exponent = code >> 11;
    const int64_t product = x * (2048 + (code & 2047));
    return exponent <= 11 ? product >> (11 - exponent) : product * (int64_t(1) << (exponent - 11));
}

bool runRow(const Step prog[8], RowRegs& r, int64_t in0, int64_t in1, int64_t& own, int64_t& partner,
            int32_t code, int64_t& out) {
    bool wrote = false, twice = false;
    for (int i = 0; i < 8; ++i) {
        const Step& s = prog[i];
        int64_t& state = s.other ? partner : own;
        if (s.mem == 4 || s.mem == 5 || (s.other && s.mem < 2)) r.md = state;
        const int64_t v = s.alu == 2 ? r.a - r.b : s.alu == 3 ? r.b - r.a : r.a + r.b;
        const int64_t alu = s.alu == 1 ? int64_t(uint64_t(v + kOne) & uint64_t(2 * kOne - 1)) - kOne : saturate(v);
        if ((s.mem & 2) && r.hasPending) {  // the second half of a write picks the address
            state = r.pending;
            r.hasPending = false;
        }
        if (s.mem & 1) {
            r.pending = alu;
            r.hasPending = true;
        }
        const int64_t product = r.pipe[0];  // begun two steps ago
        if (s.x) r.x = s.x == 2 && alu < 0 ? -alu : alu;
        if (s.y) {
            r.y = s.y == 1 ? alu : code;
            r.yIsCoef = s.y == 2;
        }
        r.pipe[0] = r.pipe[1];
        r.pipe[1] = r.yIsCoef ? saturate(coefficient(int32_t(r.y), r.x)) : (r.x * r.y) >> 31;

        const int64_t sources[4] = {in0, r.r, in1, product};
        int64_t base = sources[(s.src >> 2 & 1) | (s.src >> 3 & 1) << 1];
        if ((s.c & 1) && s.b != 3 && !(s.src & 12)) base = (kOne - 1) << s.scale;  // the constant 1.0
        const int size = s.src & 3;  // x1, x2, /4, /2
        const auto scaled = [size](int64_t q) { return size == 1 ? q * 2 : size == 2 ? q >> 2 : size == 3 ? q >> 1 : q; };
        int64_t source = size == 1 ? saturate(base * 2) : scaled(base);
        const bool up = s.c == 3 && s.b == 3 && s.src == 2;  // one instruction, in PARA MID; fitted, see NOTES.md
        if (up) source = base >> 1;

        int64_t a = r.a, b = r.b;
        if (s.a) a = s.a == 1 ? source : s.a == 2 ? r.md : scaled(alu);
        if (s.b && !(s.c == 3 && s.b == 2))
            b = s.b == 1 ? source : s.b == 2 ? 0 : (s.c & 1) ? saturate(up ? alu * 2 : alu) : r.md;
        else if (s.a == 3 && !s.b)
            b = 0;
        if (s.a == 3 && s.b > 1 && !s.c) a = source;  // the result goes out and the source moves on
        if (s.c & 2) r.r = alu;
        if (s.doubles) twice = true;
        if (s.a == 3) {
            out = saturate(twice ? alu * 2 : alu);
            wrote = true;
        }
        r.a = a;
        r.b = b;
    }
    return wrote;
}

}  // namespace k2
