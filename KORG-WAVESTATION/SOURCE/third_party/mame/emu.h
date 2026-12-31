// Not MAME's emu.h. The small part of MAME's utilities that h16dasm needs, written for this project.
#pragma once
#include <cstdint>
#include <cstdio>
#include <memory>
#include <ostream>
#include <span>
#include <sstream>
#include <string>
#include <utility>
using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using s8 = int8_t; using s16 = int16_t; using s32 = int32_t; using offs_t = uint32_t;
template <class T> constexpr T BIT(T x, int n) { return T((x >> n) & 1); }
template <class T> constexpr T BIT(T x, int n, int width) { return T((x >> n) & ((T(1) << width) - 1)); }
namespace util {
inline const char* arg(const std::string& s) { return s.c_str(); }
template <class T> T arg(const T& v) { return v; }
template <class... A> std::string string_format(const char* f, const A&... a) {
    char b[256];
    if constexpr (sizeof...(a) == 0) std::snprintf(b, sizeof b, "%s", f); else std::snprintf(b, sizeof b, f, arg(a)...);
    return b;
}
template <class... A> void stream_format(std::ostream& o, const char* f, const A&... a) { o << string_format(f, a...); }
class disasm_interface {
public:
    static constexpr u32 SUPPORTED = 0x80000000, STEP_OUT = 0x40000000, STEP_OVER = 0x20000000, STEP_COND = 0x10000000, LENGTHMASK = 0x0000ffff;
    class data_buffer {   // big-endian view of a memory region; reads outside it give 0xFF
    public:
        data_buffer(std::span<const u8> d, offs_t b) : data(d), base(b) {}
        u8 r8(offs_t a) const { const offs_t i = a - base; return i < data.size() ? data[i] : u8(0xFF); }
        u16 r16(offs_t a) const { return u16(r8(a) << 8 | r8(a + 1)); }
        u32 r32(offs_t a) const { return u32(r16(a)) << 16 | r16(a + 2); }
    private:
        std::span<const u8> data; offs_t base;
    };
    virtual ~disasm_interface() = default;
    virtual u32 opcode_alignment() const = 0;
    virtual offs_t disassemble(std::ostream&, offs_t pc, const data_buffer& opcodes, const data_buffer& params) = 0;
};
}
using util::string_format;
