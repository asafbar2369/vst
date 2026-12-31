#include "H16.h"
#include <cstdio>
namespace ws {
static constexpr uint32_t kA = 0xFFFFFF; enum { C = 1, V = 2, Z = 4, N = 8, X = 16, S = 0x2000 };
static uint32_t mask(int s) { return s == 4 ? 0xFFFFFFFFu : s == 2 ? 0xFFFFu : 0xFFu; }
static uint32_t top(int s) { return 1u << (8 * s - 1); }
static uint32_t sx(uint32_t v, int s) { return s == 1 ? uint32_t(int32_t(int8_t(v))) : s == 2 ? uint32_t(int32_t(int16_t(v))) : v; }

H16::H16(const MemoryRegion& r) : mem(1u << 24), romBase(r.base), romEnd(r.base + uint32_t(r.data.size())) { std::copy(r.data.begin(), r.data.end(), mem.begin() + r.base); reset(); }
void H16::reset() { sr = 0x2700; gbnr = 0; bmr = 0xA4; rbr = 0xFFF800; ibr = 0xFF0000; ebr = romBase; ssp = read(romBase, 4); pc = read(romBase + 4, 4) & kA; pending = -1; steps = 0; }
uint32_t H16::read(uint32_t a, int s) const { uint32_t v = 0; for (int i = 0; i < s; ++i) v = v << 8 | mem[(a + uint32_t(i)) & kA]; return v; }
void H16::write(uint32_t a, uint32_t v, int s) { for (int i = 0; i < s; ++i) if (const uint32_t p = (a + uint32_t(i)) & kA; p < romBase || p >= romEnd) mem[p] = uint8_t(v >> 8 * (s - 1 - i)); }
uint32_t H16::fetch(int s) { const uint32_t v = read(pc, s); pc = (pc + uint32_t(s)) & kA; return v; }
uint32_t H16::load(uint32_t a, int s) {
    a &= kA; if (a >= romBase && a < romEnd) return read(a, s); if (!force.empty() && (trace || (a >= 0x100000 && a < 0x200000) || a >= 0xFFFF00)) for (int i = 0; i < s; ++i) if (const auto f = force.find((a + uint32_t(i)) & kA); f != force.end()) mem[f->first] = uint8_t(f->second);
    const uint32_t v = read(a, s); if (!trace) return v; auto& x = io[a]; if (!x.reads && !x.writes) x.firstPc = instruction; ++x.reads; x.last = v; x.size = s; return v;
}
void H16::store(uint32_t a, uint32_t v, int s) { a &= kA; v &= mask(s); write(a, v, s); if (trace) { auto& x = io[a]; if (!x.reads && !x.writes) x.firstPc = instruction; ++x.writes; x.last = v; x.size = s; } if (a >= logFrom && a <= logTo) log.push_back({ steps, instruction, a, v, s }); }

// Global register banks lie in the internal RAM, bank 0 at the top; the bank mode sets how many bits of the bank number count.
uint32_t H16::regAddress(int n) const { const int bits = bmr & 16 ? 3 : (bmr & 3) + 1, g = gbnr & ((1 << bits) - 1); return rbr + 4u * uint32_t(0xF0 - (g << 4) + n); }
uint32_t H16::reg(int n) const { return n == 15 && sr & S ? ssp : read(regAddress(n), 4); }   // the user stack pointer is R15 of the global bank
void H16::setReg(int n, uint32_t v) { if (n == 15 && sr & S) ssp = v; else write(regAddress(n), v, 4); }

H16::Ea H16::ea(uint8_t b, int size) {
    b &= 0x7F; Ea e; auto disp = [&](int k) { return k == 0 ? 0u : sx(fetch(k == 3 ? 4 : k), k == 3 ? 4 : k); }; const int n = b & 15; e.n = n; const uint32_t inc = uint32_t(n == 15 && size == 1 ? 2 : size);
    if (b < 0x40) { const uint32_t d = disp(b >> 4); e.a = reg(n) + d; return e; }
    if (b < 0x50) { e.kind = 1; return e; }
    if (b < 0x60) { e.a = reg(n); setReg(n, e.a + inc); return e; }
    if (b < 0x70) { e.a = reg(n) - inc; setReg(n, e.a); return e; }
    switch (b) {
        case 0x71: case 0x72: case 0x73: { const int s = b == 0x73 ? 4 : b - 0x70; e.kind = 2; e.a = sx(fetch(s), s); return e; }
        case 0x75: case 0x76: case 0x77: { const int s = b == 0x77 ? 4 : b - 0x74; e.a = sx(fetch(s), s); return e; }
        case 0x78: case 0x79: case 0x7A: case 0x7B: { const uint8_t x = uint8_t(fetch(1)); const uint32_t d = disp(b & 3); e.a = (reg(x & 15) << ((x >> 4) & 3)) + d; return e; }
        case 0x7C: case 0x7D: {
            const uint8_t x = uint8_t(fetch(1)); if (x >= 0x80) { if (b == 0x7C || x >= 0xC0) break; const uint32_t d = disp((x >> 4) & 3); e.a = pc + d; return e; }
            const uint8_t y = uint8_t(fetch(1)); const uint32_t d = disp((x >> 4) & 3), ix = (x & 0x40 ? reg(y & 15) : sx(reg(y & 15), 2)) << ((y >> 4) & 3); e.a = d + ix + (b == 0x7C ? reg(x & 15) : pc); return e; }
        case 0x7E: { const uint8_t x = uint8_t(fetch(1)); if ((x & 0x50) != 0x50) break; const uint32_t d1 = x & 0x20 ? fetch(4) : sx(fetch(1), 1), d2 = x & 0x80 ? fetch(4) : sx(fetch(1), 1); e.a = load(reg(x & 15) + d1, 4) + d2; return e; }
        default: break;
    }
    e.kind = 3; return e;                                                                        // reserved, or the bank prefixes of the ring mode
}
uint32_t H16::get(const Ea& e, int s) { return (e.kind == 1 ? reg(e.n) : e.kind == 2 ? e.a : load(e.a, s)) & mask(s); }
void H16::put(const Ea& e, uint32_t v, int s) { if (e.kind == 1) setReg(e.n, (reg(e.n) & ~mask(s)) | (v & mask(s))); else if (e.kind == 0) store(e.a, v, s); }
bool H16::cond(int c) const {
    const bool cf = sr & C, vf = sr & V, zf = sr & Z, nf = sr & N; bool r = true;
    switch (c >> 1) { case 0: r = true; break; case 1: r = !cf && !zf; break; case 2: r = !cf; break; case 3: r = !zf; break; case 4: r = !vf; break; case 5: r = !nf; break; case 6: r = nf == vf; break; default: r = !zf && nf == vf; }
    return r != bool(c & 1);
}
void H16::nz(uint32_t v, int s) { v &= mask(s); sr = uint16_t((sr & ~(N | Z | V | C)) | (v & top(s) ? N : 0) | (v ? 0 : Z)); }
// op 0 add, 1 subtract, 2 compare; x: with the extend flag, whose Z only ever clears
uint32_t H16::alu(int op, uint32_t d, uint32_t b, int s, bool x) {
    const uint64_t m = mask(s), a = d & m, q = b & m, cin = x && (sr & X) ? 1 : 0, r = op == 0 ? a + q + cin : a - q - cin; const uint32_t v = uint32_t(r & m), t = top(s); const bool carry = r > m, zero = v == 0 && (!x || (sr & Z));
    const bool over = op == 0 ? (~(a ^ q) & (a ^ v) & t) != 0 : ((a ^ q) & (a ^ v) & t) != 0; sr = uint16_t((sr & ~(N | Z | V | C | (op == 2 ? 0 : X))) | (v & t ? N : 0) | (zero ? Z : 0) | (over ? V : 0) | (carry ? C | (op == 2 ? 0 : X) : 0)); return v;
}
uint32_t H16::shift(int type, uint32_t v, int count, int s) {                                    // 0 SHAR 1 SHLR 2 ROTR 3 ROTXR 4 SHAL 5 SHLL 6 ROTL 7 ROTXL
    const uint32_t m = mask(s), t = top(s); v &= m; bool c = false, x = sr & X, changed = false; const bool left = type & 4; const int k = type & 3;
    for (int i = 0; i < count; ++i) { const bool out = left ? v & t : v & 1, in = k == 2 ? out : k == 3 ? x : k == 0 && !left ? v & t : false; const bool was = v & t; v = left ? (v << 1 | uint32_t(in)) & m : v >> 1 | (in ? t : 0); changed |= was != bool(v & t); c = out; if (k != 2) x = out; }
    nz(v, s); sr = uint16_t((sr & ~X) | (x ? X : 0) | (c || (!count && k == 3 && x) ? C : 0) | (type == 4 && changed ? V : 0)); return v;
}
void H16::push(uint32_t v, int s) { const uint32_t a = reg(15) - uint32_t(s); setReg(15, a); store(a, v, s); }
uint32_t H16::pop(int s) { const uint32_t a = reg(15); setReg(15, a + uint32_t(s)); return load(a, s); }
void H16::trap(int v) { const uint16_t old = sr; sr = uint16_t((sr | S) & 0x7FFF); push(pc, 4); push(old, 2); pc = load(ebr + 4u * uint32_t(v), 4) & kA; }
void H16::interrupt(int v, int level) { pending = v; pendingLevel = level; }
H16::Stop H16::fail(Stop s, const std::string& what) { char b[160]; std::snprintf(b, sizeof b, "%s at %06X (opcode %02X)", what.c_str(), unsigned(instruction), unsigned(read(instruction, 1))); message = b; pc = instruction; return s; }
uint32_t H16::branch(int size) { const uint32_t d = sx(fetch(size), size); return (pc + d) & kA; }
H16::Stop H16::run(uint64_t n) { for (uint64_t i = 0; i < n; ++i) if (const Stop s = step(); s != Stop::None) return s; return Stop::Steps; }

H16::Stop H16::step() {
    if (pending >= 0 && (pendingLevel > ((sr >> 8) & 7) || pendingLevel == 7)) { trap(pending); sr = uint16_t((sr & 0xF8FF) | (pendingLevel << 8)); pending = -1; }
    instruction = pc; ++steps; lastPc = pc; const uint8_t op = uint8_t(fetch(1)); const int k = op & 3, s = 1 << k; auto bad = [&] { return fail(Stop::Illegal, "illegal or unknown instruction"); }; auto no = [&](const char* w) { return fail(Stop::Unsupported, w); };
    auto pair = [&](int ss, int sd, Ea& a, uint32_t& v, Ea& d, bool compare = false) { const uint8_t b = uint8_t(fetch(1)); a = ea(b, ss); if (a.kind == 3) return false; v = get(a, ss); d = ea(b & 0x80 ? 0x40 : uint8_t(fetch(1)), sd); return d.kind != 3 && (d.kind != 2 || compare); };
    auto one = [&](int sz, Ea& d) { d = ea(uint8_t(fetch(1)), sz); return d.kind != 3; }; Ea a, d; uint32_t v = 0;
    auto basic = [&](int o, uint32_t q, const Ea& to, int sz) { if (o == 3) { nz(q, sz); put(to, q, sz); return; } const uint32_t r = alu(o, get(to, sz), q, sz); if (o != 2) put(to, r, sz); };
    auto list = [&](const Ea&, uint8_t mode, uint16_t regs, bool toMemory, int sz) {
        const int n = mode & 15; const bool dec = (mode & 0x70) == 0x60, inc = (mode & 0x70) == 0x50; const Ea e = dec || inc ? Ea{ 0, n, reg(n) } : ea(mode, sz); if (e.kind != 0) return false; uint32_t p = e.a;
        for (int i = 0; i < 16; ++i) { const int r = dec ? 15 - i : i; if (!((regs >> r) & 1)) continue; if (dec) p -= uint32_t(sz); if (toMemory) store(p, reg(r), sz); else put({ 1, r, 0 }, load(p, sz), sz); if (!dec) p += uint32_t(sz); }
        if (dec || inc) setReg(n, p); return true; };
    const int group = op >> 4;
    if (group <= 7 && k == 3) return bad();
    if (group == 0) { if (!pair(s, s, a, v, d, (op & 12) == 8)) return bad(); basic((op >> 2) & 3, v, d, s); return Stop::None; }
    if (group == 1) { const int o = (op >> 2) & 3; if (o == 1) { if (!one(s, d)) return bad(); put(d, 0, s); sr = uint16_t((sr & ~(N | V | C)) | Z); return Stop::None; } v = sx(fetch(1), 1); if (!one(s, d)) return bad(); basic(o, v, d, s); return Stop::None; }
    if (group == 2) { const uint8_t b = uint8_t(fetch(1)); basic((op >> 2) & 3, reg(b >> 4) & mask(s), { 1, b & 15, 0 }, s); return Stop::None; }
    if (group == 3) { const uint8_t b = uint8_t(fetch(1)); const int o = (op >> 2) & 3; basic(o, o >= 2 && b & 8 ? uint32_t((b & 15) - 16) : b & 15u, { 1, b >> 4, 0 }, s); return Stop::None; }
    if (group == 4) {                                                                            // the source is extended to 32 bits; only CMPS sets flags
        if (!pair(s, 4, a, v, d, (op & 12) == 8)) return bad(); v = sx(v, s); const int o = (op >> 2) & 3; const uint16_t keep = sr; if (o == 3) put(d, v, 4); else { const uint32_t r = alu(o, get(d, 4), v, 4); if (o != 2) { put(d, r, 4); sr = keep; } } return Stop::None; }
    if (group == 5) {
        if (op < 0x58) { if (!pair(s, s, a, v, d)) return bad(); put(d, alu(op & 4 ? 1 : 0, get(d, s), v, s, true), s); return Stop::None; }
        if (!one(s, d)) return bad(); if (op < 0x5C) nz(get(d, s), s); else { nz(reg(0), s); put(d, reg(0), s); } return Stop::None; }
    if (group == 6) {
        const uint8_t b = uint8_t(fetch(1)); const int count = op & 4 ? b & 31 : int(reg(b & 15) & 255); if (!one(s, d)) return bad(); v = get(d, s); if (!(op & 8)) { put(d, shift(b >> 5, v, count, s), s); return Stop::None; }
        const uint32_t bit = 1u << (count & (8 * s - 1)); sr = uint16_t((sr & ~Z) | (v & bit ? 0 : Z)); const int t = (b >> 5) & 3; if (t != 3) put(d, t == 0 ? v | bit : t == 1 ? v ^ bit : v & ~bit, s); return Stop::None; }
    if (group == 7) {
        if (op < 0x78) { const uint8_t m = uint8_t(fetch(1)) & 0x7F; const bool st = op < 0x74; const uint32_t after = pc; if (m < 0x50 || m >= 0x70) { const Ea e = ea(m, s); (void) e; } const auto regs = uint16_t(fetch(2)); const uint32_t next = pc; pc = after; const bool ok = list({}, m, regs, st, s); pc = next; return ok ? Stop::None : bad(); }
        if (!pair(s, s, a, v, d)) return bad(); put(d, v, s); return Stop::None; }
    switch (op) {
        case 0x80: case 0x81: case 0x82: case 0x84: case 0x85: case 0x86: case 0x88: case 0x89: case 0x8A: { if (!pair(s, s, a, v, d)) return bad(); const uint32_t q = get(d, s), r = op < 0x84 ? q & v : op < 0x88 ? q ^ v : q | v; nz(r, s); put(d, r, s); break; }
        case 0x8C: case 0x8D: case 0x8E: case 0x9C: case 0x9D: case 0x9E: if (!one(s, d)) return bad(); put(d, alu(1, 0, get(d, s), s, op > 0x90), s); break;
        case 0x90: case 0x91: case 0x92: if (!one(s, d)) return bad(); v = ~get(d, s); nz(v, s); put(d, v, s); break;
        case 0x94: case 0x95: {
            const uint8_t b1 = uint8_t(fetch(1)), b2 = uint8_t(fetch(1)), b3 = b1 & 0x80 ? uint8_t(fetch(1)) : uint8_t(0); const bool back = b1 & 0x40, two = (b1 & 0x20) || (b1 & 0x70) == 0x50; const int rs = b2 >> 4, rd = b2 & 15; const uint32_t by = back ? uint32_t(-s) : uint32_t(s); uint32_t left = reg(b1 & 15) & 0xFFFF;
            while (left) { --left; uint32_t q; if (two) { if (back) setReg(rs, reg(rs) + by); q = load(reg(rs), s); if (!back) setReg(rs, reg(rs) + by); } else q = reg(rs) & mask(s);
                if (back) setReg(rd, reg(rd) + by); const uint32_t p = reg(rd); if (!back) setReg(rd, p + by); if (!(b1 & 0x80)) store(p, q, s); else { alu(2, load(p, s), q, s); if (cond(b3 & 15)) break; } }
            if (b1 & 0x80) setReg(b3 >> 4, left); break; }
        case 0x98: case 0x99: case 0x9A: { pc = branch(s); if (pc == instruction && pending < 0) { message = "endless loop"; return Stop::Loop; } break; }
        case 0x9B: { if (!one(4, d) || d.kind != 0) return bad(); pc = d.a & kA; break; }
        case 0xA0: case 0xA1: case 0xA2: case 0xB0: case 0xB1: case 0xB2: { const uint32_t t = branch(s); if (cond(op < 0xB0 ? 7 : 6)) pc = t; break; }
        case 0xA3: case 0xA7: return no("decimal arithmetic is not supported");
        case 0xA4: case 0xA5: case 0xA6: { const int c = int(fetch(1)) & 15; const uint32_t t = branch(s); if (cond(c)) pc = t; break; }
        case 0xA8: case 0xA9: case 0xAA: { const uint32_t t = branch(s); push(pc, 4); pc = t; break; }
        case 0xAB: { if (!one(4, d) || d.kind != 0) return bad(); push(pc, 4); pc = d.a & kA; break; }
        case 0xAC: case 0xAD: case 0xAE: case 0xBC: case 0xBD: case 0xBE: { const int n = int(fetch(1)) & 15, from = k == 1 ? 2 : 1, to = k == 0 ? 2 : 4; v = reg(n) & mask(from); if (op >= 0xBC) v = sx(v, from); nz(v, to); put({ 1, n, 0 }, v, to); break; }
        case 0xB3: { const uint8_t b = uint8_t(fetch(1)); v = reg(b >> 4); setReg(b >> 4, reg(b & 15)); setReg(b & 15, v); break; }
        case 0xB4: case 0xB5: case 0xB6: { const uint8_t b = uint8_t(fetch(1)); const uint32_t t = branch(s); if (!cond(b & 15)) { const Ea r{ 1, b >> 4, 0 }; v = (get(r, 2) - 1) & 0xFFFF; put(r, v, 2); if (v != 0xFFFF) pc = t; } break; }
        case 0xB7: { const int c = int(fetch(1)) & 15; if (!one(1, d)) return bad(); put(d, cond(c) ? 0xFF : 0, 1); break; }
        case 0xB8: case 0xB9: case 0xBA: { v = sx(fetch(s), s); pc = pop(4) & kA; setReg(15, reg(15) + v); break; }
        case 0xBB: pc = pop(4) & kA; break;
        case 0xBF: { const uint8_t b = uint8_t(fetch(1)); a = ea(b, 4); d = ea(b & 0x80 ? 0x40 : uint8_t(fetch(1)), 4); if (a.kind != 0 || d.kind > 1) return bad(); put(d, a.a, 4); break; }
        case 0xD0: case 0xD1: case 0xD2: { const int n = int(fetch(1)) & 15; v = sx(fetch(s), s); push(reg(n), 4); setReg(n, reg(15)); setReg(15, reg(15) + v); break; }
        case 0xD3: { const int n = int(fetch(1)) & 15; setReg(15, reg(n)); v = pop(4); setReg(n, v); break; }
        case 0xD4: {                                                                             // BFEXT: bits are counted from the most significant one
            const uint8_t b = uint8_t(fetch(1)); const int at = int(reg(b >> 4) & 31); int n = int(reg(b & 15) & 15); if (!n) n = 16; if (!pair(4, 2, a, v, d)) return bad(); if (at + n > 32) return no("a bit field that leaves its long word is not supported"); v = v << at >> (32 - n); sr = uint16_t((sr & ~(N | Z | V | C)) | (v >> (n - 1) & 1 ? N : 0) | (v ? 0 : Z)); put(d, v, 2); break; }
        case 0xD5: {                                                                             // BFINS: a right-aligned word goes into the field
            const uint8_t b = uint8_t(fetch(1)); const int at = int(reg(b >> 4) & 31); int n = int(reg(b & 15) & 15); if (!n) n = 16; if (!pair(2, 4, a, v, d)) return bad(); if (at + n > 32) return no("a bit field that leaves its long word is not supported");
            const uint32_t field = ((1u << n) - 1) << (32 - at - n), x = v << (32 - at - n) & field; sr = uint16_t((sr & ~(N | Z | V | C)) | (v >> (n - 1) & 1 ? N : 0) | (x ? 0 : Z)); put(d, (get(d, 4) & ~field) | x, 4); break; }
        case 0xD6: case 0xD7: return no("this bit field instruction is not supported");
        case 0xE0: case 0xE1: { const int sz = op & 1 ? 4 : 2; if (!pair(sz, sz, a, v, d) || d.kind != 0) return bad(); for (int i = 0; i < sz; ++i) store(d.a + uint32_t(2 * i), v >> 8 * (sz - 1 - i), 1); break; }
        case 0xE2: case 0xE3: { const int sz = op & 1 ? 4 : 2; const uint8_t b = uint8_t(fetch(1)); a = ea(b, sz); if (a.kind != 0) return bad(); v = 0; for (int i = 0; i < sz; ++i) v = v << 8 | load(a.a + uint32_t(2 * i), 1); d = ea(b & 0x80 ? 0x40 : uint8_t(fetch(1)), sz); if (d.kind > 1) return bad(); put(d, v, sz); break; }
        case 0xE4: case 0xE5: case 0xE6: case 0xE7: case 0xE8: case 0xE9: {
            uint8_t to = 0; if (op < 0xE8) { v = fetch(1); to = uint8_t(op & 2 ? v : reg(int(v) & 15)); } const uint16_t regs = op & 1 ? uint16_t(fetch(2)) : uint16_t(0); uint32_t r[16]; for (int i = 0; i < 16; ++i) r[i] = read(regAddress(i), 4);
            if (op < 0xE8) { setReg(15, reg(15) - 2); store(reg(15), gbnr, 1); gbnr = to; } else { gbnr = uint8_t(load(reg(15), 1)); setReg(15, reg(15) + 2); } for (int i = 0; i < 16; ++i) if ((regs >> i) & 1) write(regAddress(i), r[i], 4); break; }
        case 0xEA: case 0xEB: { const int sz = op & 1 ? 4 : 2; if (!one(sz, d)) return bad(); v = get(d, sz); v = (v << 4 * sz | v >> 4 * sz) & mask(sz); nz(v, sz); put(d, v, sz); break; }
        case 0xEC: if (!one(1, d)) return bad(); v = get(d, 1); nz(v, 1); put(d, v | 0x80, 1); break;
        case 0xEE: case 0xEF: {
            const uint8_t b = uint8_t(fetch(1)); if (b & 0xA0) return bad(); const int from = b & 16 ? 2 : 1; const bool sg = !(b & 0x40); if (!pair(from, 2 * from, a, v, d)) return bad(); const uint32_t w = get(d, 2 * from);
            if (op == 0xEE) { const uint32_t q = w & mask(from), r = sg ? uint32_t(int32_t(sx(q, from)) * int32_t(sx(v, from))) : q * v; nz(r, 2 * from); put(d, r, 2 * from); break; }
            if (!v) { sr = uint16_t((sr & ~(N | V | C)) | Z); trap(6); break; } int64_t q, r; if (sg) { const int64_t n = int32_t(sx(w, 2 * from)), m = int32_t(sx(v, from)); q = n / m; r = n % m; } else { q = w / v; r = w % v; }
            const int64_t hi = sg ? int64_t(mask(from) >> 1) : int64_t(mask(from)), lo = sg ? -hi - 1 : 0; if (q > hi || q < lo) { sr = uint16_t((sr & ~C) | V); break; } nz(uint32_t(q), from); put(d, (uint32_t(r) & mask(from)) << 8 * from | (uint32_t(q) & mask(from)), 2 * from); break; }
        case 0xF0: case 0xFF: break;
        case 0xF1: { const auto n = uint16_t(pop(2)); const uint32_t to = pop(4) & kA; sr = n; pc = to; break; }
        case 0xF2: trap(32 + (int(fetch(1)) & 15)); break;
        case 0xF3: if (cond(int(fetch(1)) & 15)) trap(7); break;
        case 0xF4: { const uint32_t c = pop(2); pc = pop(4) & kA; sr = uint16_t((sr & 0xFF00) | (c & 0xFF)); break; }
        case 0xF5: if (pending < 0) { message = "SLEEP"; return Stop::Sleep; } break;
        case 0xF8: case 0xF9: case 0xFA: case 0xFB: case 0xFC: {
            const int c = int(fetch(1)), sz = c == 0x01 || c == 0x80 || c == 0x81 ? 1 : c == 0x20 || c == 0xA0 ? 2 : 4; const int word = c == 0x20 ? 1 : sz; if (!one(word, d)) return bad();
            auto value = [&]() -> uint32_t { switch (c) { case 0x01: return vbnr; case 0x20: return sr & 0xFF; case 0x40: return cbnr; case 0x41: return bsp; case 0x80: return bmr; case 0x81: return gbnr; case 0xA0: return sr; case 0xC0: return ebr; case 0xC1: return rbr; case 0xC2: return read(regAddress(15), 4); case 0xC3: return ibr; default: return 0; } };
            if (op == 0xFC) { put(d, value(), word); break; } v = get(d, word); if (op != 0xFB) { const uint32_t w = value(); v = op == 0xF8 ? w & v : op == 0xF9 ? w | v : w ^ v; }
            switch (c) { case 0x01: vbnr = uint8_t(v); break; case 0x20: sr = uint16_t((sr & 0xFF00) | (v & 0xFF)); break; case 0x40: cbnr = v; break; case 0x41: bsp = v; break; case 0x80: bmr = uint8_t(v); break; case 0x81: gbnr = uint8_t(v); break; case 0xA0: sr = uint16_t(v); break;
                case 0xC0: ebr = v & kA; break; case 0xC1: rbr = v & kA; break; case 0xC2: write(regAddress(15), v, 4); break; case 0xC3: ibr = v & kA; break; default: return bad(); }
            break; }
        case 0xFD: case 0xFE: return no("ring register banks are not supported");
        default: return bad();
    }
    return Stop::None;
}
}
