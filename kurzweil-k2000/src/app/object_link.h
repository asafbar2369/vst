#pragma once
// Asks the K2000 that is playing for its objects, and gives it new ones, over its own SysEx: for the browser and the editors.
// One question at a time. The client is one thread; the audio thread carries the bytes and allocates, locks and waits for nothing.
// What the OS answers does not go to the host's MIDI output while a question is open; everything else does.
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <vector>

#include "k2/machine.h"

namespace k2::app {

class ObjectLink {
public:
    static constexpr size_t kMost = 1 << 18;  // bytes of a question, and of all its answers
    static constexpr uint64_t kQuick = 1280;  // clocks a byte while asking: four times the speed of a MIDI line
    enum State { Idle, Asked, Sending, Waiting, Answered };

    ObjectLink() : question_(kMost), answer_(kMost) {}

    // Client. last: the messages (opcodes, K2000 manual, chapter "MIDI System Exclusive") that end the answer; none: it is over
    // when the K2000 has the question. false: one is open.
    bool ask(const std::vector<uint8_t>& question, const std::vector<int>& last) {
        if (state_.load(std::memory_order_acquire) != Idle || question.empty() || question.size() > kMost) return false;
        std::copy(question.begin(), question.end(), question_.begin());
        size_ = question.size();
        last_ = 0;
        for (int m : last) last_ |= 1u << m;
        state_.store(Asked, std::memory_order_release);
        return true;
    }
    bool busy() const { return state_.load(std::memory_order_acquire) != Idle; }
    // The messages of the answer, one after another. false: not yet.
    bool take(std::vector<uint8_t>& answer) {
        if (state_.load(std::memory_order_acquire) != Answered) return false;
        answer.assign(answer_.begin(), answer_.begin() + std::ptrdiff_t(whole_));
        state_.store(Idle, std::memory_order_release);
        return true;
    }
    void giveUp() { forget_.store(true, std::memory_order_release); }  // no answer came: the audio thread closes the question

    // Audio thread, often:
    void pump(Machine& m) {
        if (forget_.exchange(false, std::memory_order_acq_rel)) {
            const int s = state_.load(std::memory_order_acquire);
            // In the middle of a message the rest still goes, or the OS would wait for its end.
            if (s == Waiting || s == Asked) state_.store(Idle, std::memory_order_release);
        }
        const int s = state_.load(std::memory_order_acquire);
        if (s == Asked) {
            sent_ = whole_ = got_ = 0;
            inside_ = false;
            state_.store(Sending, std::memory_order_relaxed);
        }
        if (state_.load(std::memory_order_relaxed) == Sending) {
            while (sent_ < size_) {
                const size_t n = std::min(size_ - sent_, size_t(256));
                if (m.midiWaiting() > 1024 || !m.midi(&question_[sent_], int(n))) break;
                sent_ += n;
            }
            if (sent_ == size_) state_.store(last_ ? Waiting : Answered, std::memory_order_release);
        }
        m.midiGap = state_.load(std::memory_order_relaxed) == Idle ? 5120 : kQuick;
    }
    bool sending() const { return state_.load(std::memory_order_relaxed) == Sending; }  // other messages must not come between

    // A byte of MIDI Out. true: it is part of an answer.
    bool hear(uint8_t b) {
        const int s = state_.load(std::memory_order_relaxed);
        if (s != Waiting && s != Sending) return false;
        if (b >= 0xF8) return false;
        if (b == 0xF0) inside_ = true, got_ = whole_;
        if (!inside_) return false;
        if (got_ < kMost) answer_[got_] = b;
        ++got_;
        if (b != 0xF7) return true;
        inside_ = false;
        if (got_ > kMost) return got_ = whole_, true;
        const uint8_t* x = &answer_[whole_];
        const bool own = got_ - whole_ > 5 && x[1] == 7 && x[3] == 0x78;
        if (!own) return got_ = whole_, true;
        const int message = x[4];
        whole_ = got_;
        if (message < 32 && last_ >> message & 1 && s == Waiting) state_.store(Answered, std::memory_order_release);
        return true;
    }

private:
    std::vector<uint8_t> question_, answer_;
    size_t size_ = 0;
    uint32_t last_ = 0;
    std::atomic<int> state_{Idle};
    std::atomic<bool> forget_{false};
    // The audio thread's:
    size_t sent_ = 0, got_ = 0, whole_ = 0;
    bool inside_ = false;
};

}  // namespace k2::app
