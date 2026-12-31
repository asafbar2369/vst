// T6963C, driven as OS v1.0C drives it (ROM $237E-$24E0).
#include <string>

#include "check.h"
#include "k2/lcd.h"

using k2::Lcd;

namespace {

std::array<uint8_t, 1024> font() {
    std::array<uint8_t, 1024> f{};
    f[0x28 * 8] = 0x11;  // top row of 'H'
    return f;
}

void operand(Lcd& l, uint16_t v, uint8_t cmd) {
    l.writeData(uint8_t(v));
    l.writeData(uint8_t(v >> 8));
    l.command(cmd);
}

void osSetup(Lcd& l) {
    operand(l, 0x1000, 0x40);
    operand(l, 40, 0x41);
    operand(l, 0, 0x42);
    operand(l, 40, 0x43);
    l.command(0x80);
    l.command(0x9C);
}

void print(Lcd& l, uint16_t addr, const char* s) {
    operand(l, addr, 0x24);
    l.command(0xB0);
    for (; *s; ++s) l.writeData(uint8_t(*s - 0x20));
    l.command(0xB2);
}

}  // namespace

TEST(lcd_text) {
    Lcd l(font());
    osSetup(l);
    CHECK_EQ(l.status(), 0x0B);
    l.command(0xB1);  // automatic read: bit 2, on which the K2000's diagnostic waits
    CHECK_EQ(l.status(), 0x0F);
    l.command(0xB2);
    CHECK_EQ(l.status(), 0x0B);
    print(l, 0x1000, "HARD");
    CHECK(l.line(0) == "HARD" + std::string(36, ' '));
    CHECK(l.pixel(1, 0) && !l.pixel(2, 0) && l.pixel(5, 0) && !l.pixel(1, 1));  // $11 in a 6-pixel cell
}

TEST(lcd_row_two) {
    Lcd l(font());
    osSetup(l);
    print(l, 0x1028, "RESET");
    CHECK(l.line(1).substr(0, 5) == "RESET");
    CHECK(l.line(0) == std::string(40, ' '));
}

TEST(lcd_read_back) {
    Lcd l(font());
    operand(l, 0x0123, 0x24);
    l.writeData(0x5A);
    l.command(0xC0);
    l.writeData(0xA5);
    l.command(0xC4);  // no address change
    operand(l, 0x0123, 0x24);
    l.command(0xC1);
    CHECK_EQ(l.readData(), 0x5A);
    l.command(0xC5);
    CHECK_EQ(l.readData(), 0xA5);
    operand(l, 0x0123, 0x24);
    l.command(0xB1);
    CHECK_EQ(l.readData(), 0x5A);
    CHECK_EQ(l.readData(), 0xA5);
}

TEST(lcd_graphics) {
    Lcd l(font());
    osSetup(l);
    operand(l, 0, 0x24);
    l.writeData(0x20);
    l.command(0xC0);
    CHECK(l.pixel(0, 0));
    CHECK(!l.pixel(1, 0));
}

TEST(lcd_mode) {
    Lcd l(font());
    osSetup(l);
    print(l, 0x1000, "H");
    operand(l, 0, 0x24);
    l.writeData(0x30);  // pixels 0 and 1; the 'H' has pixel 1
    l.command(0xC0);
    l.command(0x94);
    CHECK(!l.pixel(0, 0) && l.pixel(1, 0));
    l.command(0x9C);
    CHECK(l.pixel(0, 0) && l.pixel(1, 0));
    l.command(0x81);  // exclusive or
    CHECK(l.pixel(0, 0) && !l.pixel(1, 0));
    l.command(0x83);  // and
    CHECK(!l.pixel(0, 0) && l.pixel(1, 0));
    l.command(0x98);  // text off
    CHECK(l.pixel(0, 0) && l.pixel(1, 0));
}

TEST(lcd_wraps) {
    Lcd l(font());
    osSetup(l);
    operand(l, 0xFFFF, 0x24);
    l.command(0xB0);
    for (int i = 0; i < 10000; ++i) l.writeData(uint8_t(i));
    l.command(0xB2);
    operand(l, 0xFFFF, 0x24);
    l.command(0xC5);
    CHECK_EQ(l.readData(), 8192 & 0xFF);  // the second lap wrote byte 8192 there
    operand(l, 0xFFFF, 0x40);             // text home at the very end: reading the screen stays inside
    CHECK_EQ(l.line(7).size(), 40u);
    l.pixel(239, 63);
}
