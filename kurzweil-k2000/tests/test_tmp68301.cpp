// 68301 peripherals, set up exactly as OS v1.0C does it (ROM $11B0-$13B0).
#include "check.h"
#include "k2/tmp68301.h"

using k2::Tmp68301;

namespace {

void osSetup(Tmp68301& t) {
    t.reset();
    t.write8(0x8F, 0x80);
    t.write8(0x91, 0x01);   // timer 1: level 1
    t.write8(0x87, 0x05);   // serial 0 and 1: level 5
    t.write8(0x89, 0x05);
    t.write8(0x81, 0x18);
    t.write8(0x85, 0x0F);   // external 2: level 7
    t.write8(0x9B, 0x40);
    t.write16(0x94, 0xFCCB);
    t.write8(0x18D, 0x10);
    for (int ch = 0; ch < 2; ++ch) {
        t.write8(0x181 + 0x10 * ch, 0x0D);
        t.write8(0x185 + 0x10 * ch, 0x04);
        t.write8(0x183 + 0x10 * ch, 0x14);
    }
}

void startTimer1(Tmp68301& t, uint16_t control = 0x1095) {
    t.write16(0x224, 1000);
    t.write16(0x220, control);
}

}  // namespace

TEST(t301_base_moves) {
    Tmp68301 t;
    t.reset();
    CHECK_EQ(t.base(), 0xFFFC00u);
    t.write16(0x0C, 0x4000);
    CHECK_EQ(t.base(), 0x400000u);
}

TEST(t301_timer1_is_1ms) {
    Tmp68301 t;
    osSetup(t);
    startTimer1(t);
    for (int i = 0; i < 2; ++i) {
        t.advance(15999);
        CHECK_EQ(t.ipl(), 0);
        t.advance(1);
        CHECK_EQ(t.ipl(), 1);
        CHECK_EQ(t.acknowledge(1), 0x45);
        CHECK_EQ(t.ipl(), 0);
    }
}

TEST(t301_timer_polled) {
    Tmp68301 t;
    osSetup(t);
    startTimer1(t, 0x1091);
    t.advance(100000);
    CHECK_EQ(t.ipl(), 0);
}

TEST(t301_masked_pending) {
    Tmp68301 t;
    osSetup(t);
    t.write16(0x94, 0xFFFF);
    startTimer1(t);
    t.advance(16000);
    CHECK_EQ(t.ipl(), 0);
    t.write16(0x94, 0xFCCB);
    CHECK_EQ(t.ipl(), 1);
}

TEST(t301_priority) {
    Tmp68301 t;
    osSetup(t);
    startTimer1(t);
    t.advance(16000);
    CHECK(t.receive(1, 0x91));
    CHECK_EQ(t.ipl(), 5);
    CHECK_EQ(t.acknowledge(5), 0x4D);
    CHECK_EQ(t.ipl(), 1);
}

TEST(t301_receive) {
    Tmp68301 t;
    osSetup(t);
    CHECK_EQ(t.read8(0x197) & 2, 0);
    CHECK(t.receive(1, 0x91));
    CHECK_EQ(t.read8(0x197) & 2, 2);
    CHECK(!t.receive(1, 0x0D));
    CHECK_EQ(t.read8(0x199), 0x91);
    CHECK_EQ(t.read8(0x197) & 2, 0);
}

TEST(t301_transmit) {
    Tmp68301 t;
    osSetup(t);
    int ch = -1;
    uint8_t b = 0;
    CHECK_EQ(t.ipl(), 0);
    t.write8(0x193, 0x15);
    CHECK_EQ(t.ipl(), 5);
    CHECK_EQ(t.acknowledge(5), 0x4E);
    CHECK_EQ(t.ipl(), 0);
    t.write8(0x199, 0xD2);              // goes straight to the shifter: the holding byte is free again
    CHECK_EQ(t.acknowledge(5), 0x4E);
    CHECK_EQ(t.read8(0x197) & 5, 1);
    t.write8(0x199, 0x00);              // held
    CHECK_EQ(t.read8(0x197) & 5, 0);
    CHECK_EQ(t.ipl(), 0);
    t.advance(5119);
    CHECK(!t.transmitted(ch, b));
    t.advance(1);
    CHECK(t.transmitted(ch, b));
    CHECK_EQ(ch, 1);
    CHECK_EQ(b, 0xD2);
    CHECK_EQ(t.ipl(), 5);
    t.write8(0x193, 0x14);              // transmit off: no more interrupts, the byte in the shifter still goes out
    CHECK_EQ(t.ipl(), 0);
    t.advance(5120);
    CHECK(t.transmitted(ch, b));
    CHECK_EQ(b, 0x00);
    CHECK_EQ(t.read8(0x197) & 4, 4);
}

TEST(t301_external_polled) {            // the floppy code masks external 0 and polls its pending bit (ROM $F4AA)
    Tmp68301 t;
    osSetup(t);
    t.setExternal(0, true);
    CHECK_EQ(t.ipl(), 0);
    CHECK_EQ(t.read16(0x96) & 1, 1);
    t.write16(0x96, 0xFFFE);
    CHECK_EQ(t.read16(0x96) & 1, 0);
    t.setExternal(2, true);
    CHECK_EQ(t.ipl(), 7);
    CHECK_EQ(t.acknowledge(7), 0x42);
}

TEST(t301_advance_split) {
    Tmp68301 a, b;
    for (Tmp68301* t : {&a, &b}) {
        osSetup(*t);
        startTimer1(*t);
        t->write16(0x204, 0xFFFF);
        t->write16(0x200, 0x1095);
    }
    a.advance(100000);
    for (int i = 0; i < 100; ++i) b.advance(1000);
    CHECK_EQ(a.ipl(), b.ipl());
    CHECK_EQ(a.read16(0x20C), 6250);
    CHECK_EQ(a.read16(0x20C), b.read16(0x20C));
    CHECK_EQ(a.read16(0x22C), 250);
    CHECK_EQ(a.read16(0x22C), b.read16(0x22C));
}
