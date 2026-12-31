#pragma once
// Imitation of the panel processor (Mitsubishi M37450, its program is not dumped): what it sends to the OS.
#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace k2 {

enum class Control : uint8_t { PitchWheel, ModWheel, DataSlider, Pressure, ControlPedal, FootSwitch1, FootSwitch2 };
constexpr int kControls = 7;

class Scanner {
public:
    Scanner() { reset(); }
    void reset();                          // queues the power-up messages
    void button(uint8_t code, bool down);
    void wheel(int clicks);                // positive = clockwise
    void key(uint8_t note, uint8_t vel);   // velocity 0 = key up
    void control(Control c, int value);    // pitch wheel 0..16383, centre 8192; the others 0..127, switches on from 64
    bool waiting() const { return in_ != out_; }  // the OS has not taken everything yet
    int room() const { return int(queue_.size() - (in_ - out_)); }  // free bytes of what waits for the OS
    bool next(uint8_t& byte);              // next byte for the OS
    void fromOs(uint8_t byte);
    int dry() const { return volume_[1]; }     // of pair A, 0 to 127, half a dB a step
    int effect() const { return volume_[0]; }  // of what the effects unit returns
    uint8_t leds() const { return leds_; }          // bit n: the light of button $40 + n
    uint8_t contrast() const { return contrast_; }  // of the screen, 0 to 127, $40 normal (inferred)
    std::vector<uint8_t> heard() const;    // the last 4096 bytes from the OS, effects SysEx included

private:
    void report();  // battery and version
    void send(std::initializer_list<uint8_t> message);  // a message that doesn't fit is dropped whole

    std::array<uint8_t, 1024> queue_{};
    std::array<uint8_t, 4096> heard_{};
    uint32_t in_, out_, heardCount_;
    uint8_t last_;              // the previous byte from the OS
    uint8_t status_, number_;  // of the message from the OS; number_ $FF: a message's first data byte is next
    uint8_t volume_[2], leds_, contrast_;
};

}  // namespace k2
