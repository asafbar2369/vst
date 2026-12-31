// The panel processor's serial messages (OS v1.0C ROM $B2E2-$B332, $1CF66-$1CF9A).
#include <vector>

#include "check.h"
#include "k2/scanner.h"

using Bytes = std::vector<uint8_t>;

namespace {

Bytes drain(k2::Scanner& s) {
    Bytes out;
    for (uint8_t b; s.next(b);) out.push_back(b);
    return out;
}

}  // namespace

TEST(scanner_power_up) {
    k2::Scanner s;
    CHECK(drain(s) == (Bytes{0xB1, 0x14, 0x45, 0xB1, 0x15, 0x14}));
}

TEST(scanner_button) {  // the third byte is $7F for both: the HARD RESET menu drops a release without it (ROM $770AA)
    k2::Scanner s;
    drain(s);
    s.button(0x0D, true);
    s.button(0x0D, false);
    CHECK(drain(s) == (Bytes{0x91, 0x0D, 0x7F, 0x81, 0x0D, 0x7F}));
}

TEST(scanner_wheel) {  // two bytes: $40 + clicks (ROM $1D310)
    k2::Scanner s;
    drain(s);
    s.wheel(-2);
    s.wheel(1);
    s.wheel(100);  // more than one message holds
    CHECK(drain(s) == (Bytes{0xD1, 0x3E, 0xD1, 0x41, 0xD1, 0x7F, 0xD1, 0x65}));
}

TEST(scanner_key) {
    k2::Scanner s;
    drain(s);
    s.key(0x3C, 0x64);
    s.key(0x3C, 0);
    CHECK(drain(s) == (Bytes{0x90, 0x3C, 0x64, 0x80, 0x3C, 0x40}));
}

TEST(scanner_full) {
    k2::Scanner s;
    drain(s);
    for (int i = 0; i < 400; ++i) s.button(uint8_t(i & 31), true);
    const Bytes b = drain(s);
    CHECK_EQ(b.size(), 341u * 3);
    for (size_t i = 0; i < b.size(); i += 3) CHECK(b[i] == 0x91 && b[i + 1] == ((i / 3) & 31) && b[i + 2] == 0x7F);
}

TEST(scanner_hears) {
    k2::Scanner s;
    for (int i = 0; i < 5000; ++i) s.fromOs(uint8_t(i * 7));
    const Bytes h = s.heard();
    CHECK_EQ(h.size(), 4096u);
    CHECK_EQ(h.front(), (904 * 7) & 0xFF);
    CHECK_EQ(h.back(), (4999 * 7) & 0xFF);
}

TEST(scanner_answers) {  // the OS repeats D2 00, B1 03 00, B1 03 7F every second until a B1 message comes (ROM $1556-$1586)
    k2::Scanner s;
    drain(s);
    for (uint8_t b : Bytes{0xD2, 0x00, 0xB1, 0x03, 0x00, 0x03, 0x7F}) s.fromOs(b);
    CHECK(drain(s) == (Bytes{0xB1, 0x14, 0x45, 0xB1, 0x15, 0x14}));
}

TEST(scanner_controls) {  // ROM $B2E2, $D8FC
    using k2::Control;
    k2::Scanner s;
    const struct { Control c; int value; Bytes sent; } cases[] = {
        {Control::PitchWheel, 8192, {0xE0, 0x00, 0x40}}, {Control::PitchWheel, 16383, {0xE0, 0x7F, 0x7F}},
        {Control::ModWheel, 85, {0xB0, 0x01, 0x55}},     {Control::Pressure, 80, {0xD0, 0x50}},
        {Control::ControlPedal, 3, {0xB0, 0x04, 0x03}},  {Control::DataSlider, 127, {0xB0, 0x06, 0x7F}},
        {Control::FootSwitch1, 127, {0xB0, 0x42, 0x7F}}, {Control::FootSwitch1, 0, {0xB0, 0x42, 0x00}},
        {Control::FootSwitch1, 63, {0xB0, 0x42, 0x00}},  {Control::FootSwitch2, 64, {0xB0, 0x40, 0x7F}},
        {Control::ModWheel, 500, {0xB0, 0x01, 0x7F}},    {Control::PitchWheel, -1, {0xE0, 0x00, 0x00}}};
    drain(s);
    CHECK_EQ(s.room(), 1024);
    for (const auto& c : cases) {
        s.control(c.c, c.value);
        CHECK_EQ(s.room(), 1024 - int(c.sent.size()));
        CHECK(drain(s) == c.sent);
    }
}

TEST(scanner_leds_and_contrast) {
    k2::Scanner s;
    CHECK_EQ(s.leds(), 0);
    CHECK_EQ(s.contrast(), 0x40);
    for (uint8_t b : Bytes{0x91, 0x40, 0x7F, 0x41, 0x00, 0x46, 0x7F}) s.fromOs(b);
    CHECK_EQ(s.leds(), 0x41);
    for (uint8_t b : Bytes{0x91, 0x40, 0x00, 0x20, 0x7F, 0x48, 0x7F}) s.fromOs(b);  // the last two are no LEDs
    CHECK_EQ(s.leds(), 0x40);
    for (uint8_t b : Bytes{0xB1, 0x00, 0x50, 0x01, 0x22, 0x02, 0x33}) s.fromOs(b);
    CHECK_EQ(s.contrast(), 0x50);
    CHECK_EQ(s.effect(), 0x22);
    CHECK_EQ(s.dry(), 0x33);
    s.reset();
    CHECK_EQ(s.leds(), 0);
    CHECK_EQ(s.contrast(), 0x40);
}
