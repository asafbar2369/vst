#include "hobbes/translate.h"

#include <cstddef>

namespace k2 {

namespace {

constexpr int kLeaves = 9, kNodes = 768;

inline int64_t perform(int kind, int shift, int64_t a, int64_t b) {
    switch (kind) {
        case Op::Add: return saturate(a + b);
        case Op::Sub: return saturate(a - b);
        case Op::Wrap: return int64_t(uint64_t(a + b + kOne) & uint64_t(2 * kOne - 1)) - kOne;
        case Op::Double: return saturate(a * 2);
        case Op::Twice: return a * 2;
        case Op::Shift: return a >> shift;
        case Op::Abs: return a < 0 ? -a : a;
        case Op::Coef: return saturate(coefficient(int32_t(b), a));
        default: return (a * b) >> 31;  // Mul
    }
}

// Collects the operations; a value that is known, or was worked out before, costs nothing.
class Builder {
public:
    struct Node {
        uint8_t kind, shift;
        bool constant, small;  // small: within full scale
        int a, b;
        int64_t value;
    };
    Builder() {
        for (int i = 0; i < kLeaves; ++i) node[count++] = {0, 0, false, true, -1, -1, 0};
    }
    int number(int64_t v) {
        for (int i = kLeaves; i < count; ++i)
            if (node[i].constant && node[i].value == v) return i;
        return put({0, 0, true, saturate(v) == v, -1, -1, v});
    }
    int make(int kind, int a, int b = -1, int shift = 0) {
        const Node x = node[a], y = b < 0 ? Node{0, 0, true, true, -1, -1, 0} : node[b];
        const auto zero = [](const Node& n) { return n.constant && !n.value; };
        if (x.constant && y.constant) return number(perform(kind, shift, x.value, y.value));
        if (kind == Op::Add && a > b) return make(kind, b, a);
        if ((kind == Op::Add || kind == Op::Wrap) && zero(x) && y.small) return b;
        if ((kind == Op::Add || kind == Op::Wrap || kind == Op::Sub) && zero(y) && x.small) return a;
        if ((kind == Op::Mul || kind == Op::Coef) && (zero(x) || zero(y))) {
            if (kind == Op::Mul || zero(x)) return number(0);
        }
        if (kind == Op::Shift && !shift) return a;
        for (int i = kLeaves; i < count; ++i) {
            const Node& n = node[i];
            if (!n.constant && n.kind == kind && n.shift == shift && n.a == a && n.b == b) return i;
        }
        const bool small = kind == Op::Shift ? x.small : kind != Op::Twice && kind != Op::Abs && kind != Op::Mul;
        return put({uint8_t(kind), uint8_t(shift), false, small, a, b, 0});
    }

    Node node[kNodes];
    int count = 0;
    bool full = false;

private:
    int put(const Node& n) {
        if (count == kNodes) {
            full = true;
            return 0;
        }
        node[count] = n;
        return count++;
    }
};

// RowRegs with the numbers of values in place of the values.
struct Regs {
    int a, b, r, md, x, y, pipe[2], pending;
    bool hasPending = false, yIsCoef = false;
};

// runRow(), line by line.
bool follow(Builder& m, const Step prog[8], Regs& r, int in0, int in1, int& own, int& partner, int code, int& out) {
    bool wrote = false, twice = false;
    for (int i = 0; i < 8; ++i) {
        const Step& s = prog[i];
        int& state = s.other ? partner : own;
        if (s.mem == 4 || s.mem == 5 || (s.other && s.mem < 2)) r.md = state;
        const int alu = s.alu == 2 ? m.make(Op::Sub, r.a, r.b) : s.alu == 3 ? m.make(Op::Sub, r.b, r.a)
                        : m.make(s.alu ? Op::Wrap : Op::Add, r.a, r.b);
        if ((s.mem & 2) && r.hasPending) {
            state = r.pending;
            r.hasPending = false;
        }
        if (s.mem & 1) {
            r.pending = alu;
            r.hasPending = true;
        }
        const int product = r.pipe[0];
        if (s.x) r.x = s.x == 2 ? m.make(Op::Abs, alu) : alu;
        if (s.y) {
            r.y = s.y == 1 ? alu : code;
            r.yIsCoef = s.y == 2;
        }
        r.pipe[0] = r.pipe[1];
        r.pipe[1] = m.make(r.yIsCoef ? Op::Coef : Op::Mul, r.x, r.y);

        const int sources[4] = {in0, r.r, in1, product};
        int base = sources[(s.src >> 2 & 1) | (s.src >> 3 & 1) << 1];
        if ((s.c & 1) && s.b != 3 && !(s.src & 12)) base = m.number((kOne - 1) << s.scale);
        const int size = s.src & 3;
        const auto scaled = [&](int q) { return size == 1 ? m.make(Op::Twice, q) : m.make(Op::Shift, q, -1, size == 2 ? 2 : size == 3 ? 1 : 0); };
        const bool up = s.c == 3 && s.b == 3 && s.src == 2;
        const int source = up ? m.make(Op::Shift, base, -1, 1) : size == 1 ? m.make(Op::Double, base) : scaled(base);

        int a = r.a, b = r.b;
        if (s.a) a = s.a == 1 ? source : s.a == 2 ? r.md : scaled(alu);
        if (s.b && !(s.c == 3 && s.b == 2))
            b = s.b == 1 ? source : s.b == 2 ? m.number(0) : (s.c & 1) ? (up ? m.make(Op::Double, alu) : alu) : r.md;
        else if (s.a == 3 && !s.b)
            b = m.number(0);
        if (s.a == 3 && s.b > 1 && !s.c) a = source;
        if (s.c & 2) r.r = alu;
        if (s.doubles) twice = true;
        if (s.a == 3) {
            out = twice ? m.make(Op::Double, alu) : alu;
            wrote = true;
        }
        r.a = a;
        r.b = b;
    }
    return wrote;
}

}  // namespace

bool translate(const Step program[2][32][8], const uint16_t config[4], const bool connected[2], int voice, VoiceProgram& to) {
    Builder m;
    struct { bool valid; int bus, value; } wrote[4];
    int state[4] = {5, 6, 7, 8}, previous = m.number(0);
    Regs regs;
    for (int k = 0; k < 4; ++k) {  // the wiring of Hobbes::interpret()
        const int bus = config[k] >> 4 & 7;
        int main = bus == voice % 3 * 2 ? 0 : m.number(0);
        if (bus == 6) main = previous;
        else
            for (int j = 0; j < k; ++j)
                if (wrote[j].valid && wrote[j].bus == bus && (j < k - 1 || j >> 1 < k >> 1)) main = wrote[j].value;
        if (!(k & 1)) {
            const int zero = m.number(0);
            regs = {zero, zero, zero, zero, zero, zero, {zero, zero}, zero};
        }
        int y = m.number(0);
        const bool valid = follow(m, program[k >> 1][config[k] >> 10 & 31], regs, m.make(Op::Shift, main, -1, config[k] >> 8 & 3),
                                  previous, state[k], state[k ^ 1], 1 + k, y);
        wrote[k] = {valid, config[k] >> 1 & 7, y};
        if (valid) previous = y;
    }
    if (m.full) return false;

    bool needed[kNodes] = {};
    for (int s : state) needed[s] = true;
    for (int k = 0; k < 2; ++k) {
        to.hasOut[k] = connected[k] && wrote[2 + k].valid;
        if (to.hasOut[k]) needed[wrote[2 + k].value] = true;
    }
    for (int i = m.count - 1; i >= kLeaves; --i)
        if (needed[i] && !m.node[i].constant) {
            needed[m.node[i].a] = true;
            if (m.node[i].b >= 0) needed[m.node[i].b] = true;
        }
    to.usesInput = needed[0];
    uint8_t place[kNodes];
    int places = 0;
    to.count = 0;
    for (int i = 0; i < m.count; ++i) {
        if (i >= kLeaves && !needed[i]) continue;
        if (places == VoiceProgram::kValues) return false;
        const Builder::Node& n = m.node[i];
        place[i] = uint8_t(places++);
        if (n.constant) to.value[place[i]] = n.value;
        else if (i >= kLeaves) to.ops[std::size_t(to.count++)] = {n.kind, n.shift, place[i], place[n.a], n.b < 0 ? place[n.a] : place[n.b]};
    }
    for (int k = 0; k < 4; ++k) to.state[k] = place[state[k]];
    for (int k = 0; k < 2; ++k) to.out[k] = to.hasOut[k] ? place[wrote[2 + k].value] : uint8_t(0);
    return true;
}

void runVoice(VoiceProgram& p, int64_t in, const int32_t code[4], int64_t state[4], int64_t out[2]) {
    int64_t* v = p.value.data();
    v[0] = in;
    for (int k = 0; k < 4; ++k) {
        v[1 + k] = code[k];
        v[5 + k] = state[k];
    }
    for (const Op *o = p.ops.data(), *end = o + p.count; o != end; ++o) v[o->to] = perform(o->kind, o->shift, v[o->a], v[o->b]);
    for (int k = 0; k < 4; ++k) state[k] = v[p.state[k]];
    for (int k = 0; k < 2; ++k) out[k] = v[p.out[k]];
}

}  // namespace k2
