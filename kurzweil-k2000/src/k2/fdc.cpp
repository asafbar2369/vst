#include "k2/fdc.h"

#include <algorithm>
#include <utility>

namespace k2 {

namespace {
constexpr int kCylinders = 80;
constexpr uint8_t kNoAddressMark = 0x01, kWriteProtected = 0x02, kNoData = 0x04, kDataError = 0x20, kEndOfTrack = 0x80;
}  // namespace

int Fdc::length(uint8_t c) {
    if (c == 0x36 || c == 0x4F || c == 0x5F) return 1;  // the 72064's own
    switch (c & 0x1F) {
        case 0x03: case 0x0F: return 3;             // specify, seek
        case 0x04: case 0x07: case 0x0A: return 2;  // sense drive, recalibrate, read ID
        case 0x0D: return 6;                        // format
        case 0x02: case 0x05: case 0x06: case 0x09: case 0x0C: return 9;
        default: return 1;
    }
}

void Fdc::reset() {
    phase_ = Phase::Command;
    commandAt_ = resultCount_ = 0;
    irq_ = sense_ = asked_ = false;
    pause_ = 0;
}

void Fdc::powerOn() {
    reset();
    control_ = 0x0C;
    rate_ = 0;
    changed_ = true;
    used_ = strange_ = false;
    seek_ = 0;
}

void Fdc::insert(const Medium& m) {
    if (phase_ == Phase::Read || phase_ == Phase::Write || phase_ == Phase::Format) finish(0x48, 0);  // not ready
    medium_ = m;
    changed_ = true;
    strange_ = used_;  // the OS would write the last disk's directory on it when it changes during a save
}

void Fdc::control(uint8_t v) {
    if (!(v & 4)) reset();
    control_ = v;
}

void Fdc::finish(uint8_t st0, uint8_t st1) {
    const uint8_t r[7] = {uint8_t(st0 | (command_[1] & 7)), st1, 0, uint8_t(cylinder_), uint8_t(head_), uint8_t(sector_), 2};
    std::copy(r, r + 7, result_);
    resultAt_ = 0;
    resultCount_ = 7;
    phase_ = Phase::Result;
    const int c = command_[0] & 0x1F;
    if (c == 0x05 || c == 0x09 || c == 0x0D) pause_ = 0x30;  // the OS waits for bit 5 after these before it looks for an error
}

void Fdc::begin(Phase p, int sector) {
    sector_ = sector;
    const bool readable = medium_.id && !(control_ & 3) && !(command_[1] & 3) && (medium_.sectors == 1440) == (rate_ == 2);
    if (!readable) return finish(0x40, kNoAddressMark);
    if (p != Phase::Read && medium_.readOnly) return finish(0x40, kWriteProtected);
    if (cylinder_ >= kCylinders || head_ > 1 || sector_ < 1 || sector_ > last_ || (p != Phase::Format && command_[5] != 2))
        return finish(0x40, kNoData);
    if (p == Phase::Format) strange_ = false;
    if (p == Phase::Write && strange_) return finish(0x48, 0);  // not ready
    phase_ = p;
    at_ = 0;
    asked_ = loaded_ = false;
}

void Fdc::advance() {
    const bool full = at_ == SectorPort::kSector;
    if (phase_ == Phase::Read) {
        if (full) {
            if (sector_++ == last_) {
                pause_ = 0x10;
                return finish(0x40, kEndOfTrack);
            }
            at_ = 0;
            asked_ = loaded_ = false;
        }
        if (loaded_) return;
        if (const uint8_t* d = port_.data(medium_.id, place())) {
            std::copy(d, d + SectorPort::kSector, buffer_);
            loaded_ = used_ = true;
            if (!place()) strange_ = false;
        } else if (!asked_) {
            asked_ = port_.read(medium_.id, place());
        } else if (port_.state() != SectorPort::State::Waiting) {
            finish(0x40, kDataError);
        }
    } else if ((phase_ == Phase::Write && full) || (phase_ == Phase::Format && !ids_)) {
        if (!asked_) {
            asked_ = port_.write(medium_.id, place(), buffer_);
        } else if (port_.state() == SectorPort::State::Failed) {
            finish(0x40, kDataError);
        } else if (port_.state() == SectorPort::State::Done) {
            asked_ = false;
            if (sector_++ == last_) return phase_ == Phase::Write ? finish(0x40, kEndOfTrack) : finish(0, 0);
            if (phase_ == Phase::Write) at_ = 0;
        }
    }
}

uint8_t Fdc::status() {
    advance();
    if (pause_) return std::exchange(pause_, uint8_t(0));
    switch (phase_) {
        case Phase::Read: return loaded_ ? 0xF0 : 0x70;
        case Phase::Write: return at_ < SectorPort::kSector ? 0xB0 : 0x30;
        case Phase::Format: return ids_ ? 0xB0 : 0x30;
        case Phase::Result: return 0xD0;
        default: return commandAt_ ? 0x90 : 0x80;
    }
}

uint8_t Fdc::read() {
    if (phase_ == Phase::Read) return loaded_ && at_ < SectorPort::kSector ? buffer_[at_++] : 0;
    if (phase_ != Phase::Result) return 0;
    const uint8_t v = result_[resultAt_++];
    if (resultAt_ == resultCount_) phase_ = Phase::Command;
    return v;
}

void Fdc::write(uint8_t v) {
    if (phase_ == Phase::Write) {
        if (at_ < SectorPort::kSector) buffer_[at_++] = v;
    } else if (phase_ == Phase::Format) {
        if (ids_) --ids_;  // the sectors of an image have fixed numbers
    } else if (phase_ == Phase::Command) {
        command_[commandAt_++] = v;
        if (commandAt_ < length(command_[0])) return;
        commandAt_ = 0;
        execute();
    }
}

void Fdc::execute() {
    const auto answer = [&](std::initializer_list<int> bytes) {
        std::transform(bytes.begin(), bytes.end(), result_, [](int b) { return uint8_t(b); });
        resultAt_ = 0;
        resultCount_ = int(bytes.size());
        phase_ = Phase::Result;
    };
    const bool present = !(command_[1] & 3);  // drive 0
    const uint8_t c = command_[0];
    if (c == 0x36) return reset();
    if (c == 0x4F || c == 0x5F) return answer({0});
    head_ = command_[1] >> 2 & 1;
    cylinder_ = seek_;
    switch (c & 0x1F) {
        case 0x03: return;
        case 0x04:
            return answer({(command_[1] & 7) | (present ? 0x28 | (seek_ ? 0 : 0x10) | (medium_.id && medium_.readOnly ? 0x40 : 0) : 0)});
        case 0x07: case 0x0F:
            if (present) {
                seek_ = (c & 0x1F) == 7 ? 0 : std::min<int>(command_[2], kCylinders - 1);
                if (medium_.id) changed_ = false;
            }
            senseSt0_ = uint8_t((present || (c & 0x1F) == 0x0F ? 0x20 : 0x70) | (command_[1] & 7));  // without a drive track 0 never comes
            sense_ = irq_ = true;
            return;
        case 0x08:
            irq_ = false;
            if (!sense_) return answer({0x80});
            sense_ = false;
            return answer({senseSt0_, seek_});
        case 0x10: return answer({0x90});
        case 0x0A:
            last_ = 1;
            command_[5] = 2;  // it names no size; this was the last command's
            begin(Phase::Read, 1);
            if (phase_ == Phase::Read) finish(0, 0);
            return;
        case 0x0D:
            last_ = std::min<int>(command_[3], track());
            begin(Phase::Format, 1);
            ids_ = command_[3] * 4;
            std::fill(buffer_, buffer_ + SectorPort::kSector, command_[5]);
            return;
        case 0x02: case 0x05: case 0x06:
            cylinder_ = command_[2];
            head_ = command_[3];
            last_ = std::min<int>(command_[6], track());
            return begin((c & 0x1F) == 5 ? Phase::Write : Phase::Read, (c & 0x1F) == 2 ? 1 : command_[4]);  // 2 reads the track from its start
        case 0x09: case 0x0C: return finish(0x40, kNoAddressMark);  // deleted sectors: an image has none
        default: return answer({0x80});
    }
}

}  // namespace k2
