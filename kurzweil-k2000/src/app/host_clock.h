#pragma once
// A DAW's position as MIDI clock: 24 a quarter note, with start, stop, continue and song position.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace k2::app {

class HostClock {
public:
    // ppq: quarter notes at the block's start. message(frame, const uint8_t* data, int size)
    template <class F> void run(bool playing, double ppq, double ppqPerFrame, int frames, F&& message) {
        const uint8_t start = 0xFA, on = 0xFB, stop = 0xFC, tick = 0xF8;
        // A count-in is not part of the song; the limits also stop infinite and undefined numbers.
        playing = playing && ppq > -1e-6 && ppq < 1e9 && ppqPerFrame > 0 && ppqPerFrame < 1 / 24.;
        const bool jumped = running_ && std::abs(ppq - expected_) > 1 / 24.;
        if (running_ && (!playing || jumped)) message(0, &stop, 1);
        if (playing && (!running_ || jumped)) {
            next_ = int64_t(std::ceil(ppq * 4 - 1e-6)) * 6;
            const int64_t sixteenth = std::min<int64_t>(0x3FFF, next_ / 6);  // as far as the message goes
            if (sixteenth) {
                const uint8_t position[] = {0xF2, uint8_t(sixteenth & 127), uint8_t(sixteenth >> 7)};
                message(0, position, 3);
                message(0, &on, 1);
            } else {
                message(0, &start, 1);
            }
        }
        running_ = playing;
        if (!playing) return;
        for (;; ++next_) {
            const double frame = std::ceil((double(next_) / 24 - ppq) / ppqPerFrame - 1e-3);
            if (frame >= frames) break;
            message(int(std::max(0., frame)), &tick, 1);
        }
        expected_ = ppq + ppqPerFrame * frames;
    }

private:
    bool running_ = false;
    double expected_ = 0;
    int64_t next_ = 0;  // the next clock, counted from the song's start
};

}  // namespace k2::app
