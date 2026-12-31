#pragma once
// Hands 512-byte sectors between a drive on the audio thread, which never waits, and one worker thread that owns the image.
// One request at a time: the buffer belongs to the worker while state() is Waiting, and to the drive otherwise.
#include <algorithm>
#include <atomic>
#include <cstdint>

namespace k2 {

struct Medium {
    uint32_t id = 0, sectors = 0;  // id 0: empty; every insert takes a new one
    bool readOnly = false, cd = false;
};

class SectorPort {
public:
    static constexpr int kSector = 512, kRun = 64;
    enum class State { Waiting, Done, Failed };

    // The drive. Both requests are refused, false, while the last one is out.
    bool read(uint32_t medium, uint32_t sector) { return ask({false, medium, sector, buffer_}); }  // the run that starts there
    bool write(uint32_t medium, uint32_t sector, const uint8_t* data) {                           // one sector
        if (state() == State::Waiting) return false;
        std::copy(data, data + kSector, buffer_);
        return ask({true, medium, sector, buffer_});
    }
    State state() const {  // of the last request
        if (done_.load(std::memory_order_acquire) != asked_.load(std::memory_order_relaxed)) return State::Waiting;
        return good_ ? State::Done : State::Failed;
    }
    const uint8_t* data(uint32_t medium, uint32_t sector) const {  // null when the last request didn't read it
        if (state() != State::Done || request_.write || request_.medium != medium || sector - request_.sector >= count_) return nullptr;
        return buffer_ + (sector - request_.sector) * kSector;
    }

    // The worker.
    struct Request {
        bool write;
        uint32_t medium, sector;
        const uint8_t* data;
    };
    bool pending(Request& r) const {
        if (asked_.load(std::memory_order_acquire) == done_.load(std::memory_order_relaxed)) return false;
        r = request_;
        return true;
    }
    void reply(bool good, const uint8_t* data = nullptr, int sectors = 0) {
        const uint32_t asked = asked_.load(std::memory_order_acquire);
        if (asked == done_.load(std::memory_order_relaxed)) return;  // nobody asked
        count_ = uint32_t(std::clamp(sectors, 0, kRun));
        if (data) std::copy(data, data + count_ * kSector, buffer_);
        good_ = good;
        done_.store(asked, std::memory_order_release);
    }

private:
    bool ask(const Request& r) {
        if (state() == State::Waiting) return false;
        request_ = r;
        asked_.store(asked_.load(std::memory_order_relaxed) + 1, std::memory_order_release);
        return true;
    }
    std::atomic<uint32_t> asked_{0}, done_{0};
    Request request_{false, 0, 0, nullptr};
    uint32_t count_ = 0;
    bool good_ = false;
    uint8_t buffer_[kSector * kRun] = {};
};

}  // namespace k2
