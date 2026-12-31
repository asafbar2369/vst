#include "k2/scsi.h"

#include <algorithm>
#include <cstring>

namespace k2 {

namespace {
constexpr uint8_t kDrive = 1, kAttention = 2, kSelect = 4, kBusy = 8, kAcknowledge = 16, kReset = 128;  // initiator command
constexpr uint8_t kArbitrate = 1, kDma = 2;                                                              // mode

uint32_t big(const uint8_t* p, int n) {
    uint32_t v = 0;
    while (n--) v = v << 8 | *p++;
    return v;
}
}  // namespace

void Scsi::powerOn() {
    data_ = initiator_ = mode_ = target_ = own_ = 0;
    phase_ = Free;
    for (auto& d : disks_) {
        d.key = d.code = 0;
        d.used = d.strange = d.stale = false;
    }
}

void Scsi::insert(int id, const Medium& m) {
    Disk& d = disks_[id];
    d.medium = m;
    d.changed = true;
    d.broken = false;
    d.strange = d.used;  // the OS would write the last disk's directory on it when it changes during a save
    if (id == id_ && (phase_ == DataIn || phase_ == DataOut)) {
        d.changed = false;
        finish(6, 0x28);
    }
}

uint8_t Scsi::read(int reg) {
    switch (reg) {
        case 0: return phase_ != Free && phase_ != Selected && (phase_ & 1) ? give() : data_;
        case 1: return uint8_t(initiator_ | (mode_ & kArbitrate ? 0x40 : 0));  // never lost
        case 2: return mode_;
        case 3: return target_;
        case 4: {
            const bool req = request();
            return uint8_t((initiator_ & kReset) | (phase_ != Free || initiator_ & kBusy ? 0x40 : 0) | (req ? 0x20 : 0) |
                           (phase_ < Free ? phase_ << 2 : 0) | (initiator_ & kSelect ? 2 : 0));
        }
        case 5: {
            const bool req = request(), match = (target_ & 7) == (phase_ < Free ? phase_ : 0);
            return uint8_t((mode_ & kDma && req && match ? 0x40 : 0) | (match ? 8 : 0) | (initiator_ & kAttention ? 2 : 0) |
                           (initiator_ & kAcknowledge ? 1 : 0));
        }
        case 6: return data_;
        default: return 0;
    }
}

void Scsi::write(int reg, uint8_t v) {
    if (reg == 0) data_ = v;
    if (reg == 2) {
        if (v & ~mode_ & kArbitrate) own_ = data_;
        mode_ = v;
    }
    if (reg == 3) target_ = v;
    if (reg != 1) return;
    const uint8_t before = initiator_;
    if ((v & ~before & kAcknowledge) && request()) {
        if (phase_ & 1) given();
        else take(data_);
    }
    initiator_ = v & 0x9F;
    if (v & kReset) {
        phase_ = Free;
    } else if (phase_ == Free && (v & (kSelect | kBusy | kDrive)) == (kSelect | kDrive)) {
        for (int id = 0; id < 2; ++id)  // the K2000's own ID, a setting of its OS, is on the bus as well
            if ((data_ & ~own_) >> id & 1 && disks_[id].medium.id) {
                id_ = id;
                phase_ = Selected;
                break;
            }
    } else if (phase_ == Selected && !(v & kSelect)) {
        phase_ = v & kAttention ? MessageOut : Command;
        commandAt_ = 0;
    }
}

uint8_t Scsi::dmaRead() {
    if (!(mode_ & kDma) || phase_ != DataIn || !request()) return 0xFF;
    const uint8_t v = give();
    given();
    return v;
}

void Scsi::dmaWrite(uint8_t v) {
    if (mode_ & kDma && phase_ == DataOut && request()) take(v);
}

bool Scsi::request() { return phase_ < Free && !(initiator_ & kAcknowledge) && ready() && phase_ < Free; }

bool Scsi::ready() {
    SectorPort& port = disk().port;
    if (phase_ == DataIn && source_ == Data::Read && !loaded_) {
        if (const uint8_t* d = port.data(disk().medium.id, sector_)) {
            std::copy(d, d + SectorPort::kSector, buffer_);
            loaded_ = disk().used = true;
            if (!sector_) disk().strange = false;
        } else if (!asked_) {
            asked_ = port.read(disk().medium.id, sector_);
        } else if (port.state() != SectorPort::State::Waiting) {
            finish(3, 0x11);  // read error; REQ comes with the status
        }
        return phase_ != DataIn || loaded_;
    }
    if (phase_ == DataOut && source_ == Data::Write && at_ == SectorPort::kSector) {
        if (!asked_) {
            asked_ = port.write(disk().medium.id, sector_, buffer_);
        } else if (port.state() == SectorPort::State::Failed) {
            disk().broken = true;
            finish(3, 0x0C);
        } else if (port.state() == SectorPort::State::Done) {
            asked_ = false;
            at_ = 0;
            ++sector_;
            if (!--left_) finish();
        }
        return phase_ != DataOut || at_ == 0;
    }
    return true;
}

uint8_t Scsi::give() const { return phase_ == DataIn ? buffer_[at_] : phase_ == Status ? status_ : 0; }  // message 0: complete

void Scsi::given() {
    if (phase_ == Status) {
        phase_ = MessageIn;
    } else if (phase_ == MessageIn) {
        phase_ = Free;
    } else if (source_ == Data::Buffer) {
        ++at_;
        if (!--left_) finish();
    } else if (++at_ == SectorPort::kSector) {
        at_ = 0;
        asked_ = loaded_ = false;
        ++sector_;
        if (!--left_) finish();
    }
}

void Scsi::take(uint8_t v) {
    if (phase_ == Command) {
        command_[commandAt_++] = v;
        const int group = command_[0] >> 5;
        if (commandAt_ == (group == 1 || group == 2 || group == 6 ? 10 : group == 5 ? 12 : 6)) execute();
    } else if (phase_ == MessageOut) {
        if (v == 0x06 || v == 0x0C) phase_ = Free;                  // abort, device reset
        else if (!(initiator_ & kAttention)) phase_ = Command;      // the last byte
    } else if (source_ == Data::Write) {
        buffer_[at_++] = v;
    } else if (!--left_) {
        finish();
    }
}

void Scsi::finish(uint8_t key, uint8_t code) {
    disk().key = key;
    disk().code = code;
    status_ = key ? 2 : 0;
    phase_ = Status;
}

void Scsi::answer(int bytes, int allowed) {
    source_ = Data::Buffer;
    at_ = 0;
    left_ = uint32_t(std::min(bytes, allowed));
    phase_ = left_ ? DataIn : Status;
}

void Scsi::transfer(Data d, uint32_t sector, uint32_t count) {
    const Medium& m = disk().medium;
    if (sector > m.sectors || count > m.sectors - sector) return finish(5, 0x21);
    // The OS shows an error only when the data phase doesn't come; one reported after the data it ignores (v3.87C $13DAC).
    if (d == Data::Write && (m.readOnly || m.cd)) return finish(7, 0x27);
    if (d == Data::Write && disk().broken) return finish(3, 0x0C);
    // It keeps the last disk's directory even after the error, and would write it with the next file: then only power off helps.
    if (d == Data::Write && (disk().stale = disk().stale || disk().strange)) return finish(6, 0x28);
    if (!count) return finish();
    source_ = d;
    sector_ = sector;
    left_ = count;
    at_ = 0;
    asked_ = loaded_ = false;
    phase_ = d == Data::Read ? DataIn : DataOut;
}

void Scsi::execute() {
    const uint8_t* c = command_;
    Disk& d = disk();
    const uint8_t key = d.changed ? 6 : d.key, code = d.changed ? 0x28 : d.code;
    status_ = 0;
    std::memset(buffer_, 0, 36);
    if (c[0] == 0x12) {  // inquiry
        const bool fixed = d.medium.cd || d.medium.readOnly;  // as a CD: then the OS says that it is write-protected
        const uint8_t head[8] = {uint8_t(c[1] >> 5 ? 0x7F : fixed ? 5 : 0), uint8_t(fixed ? 0x80 : 0), 2, 2, 31, 0, 0, 0};
        std::memcpy(buffer_, head, 8);
        std::memcpy(buffer_ + 8, d.medium.cd ? "K2REBORNCD-ROM          1.0 " : "K2REBORNHARD DISK       1.0 ", 28);
        return answer(36, c[4]);
    }
    if (c[0] == 0x03) {  // request sense
        buffer_[0] = 0x70;
        buffer_[2] = key;
        buffer_[7] = 10;
        buffer_[12] = code;
        d.key = d.code = 0;
        d.changed = false;
        return answer(18, c[4] ? c[4] : 4);
    }
    if (c[1] >> 5) return finish(5, 0x25);  // one unit at each ID
    if (d.changed) {
        d.changed = false;
        return finish(6, 0x28);
    }
    d.key = d.code = 0;
    const auto ignore = [&](uint32_t bytes) {
        source_ = Data::Ignore;
        left_ = bytes;
        phase_ = DataOut;
        if (!bytes) finish();
    };
    switch (c[0]) {
        case 0x00: case 0x1B: case 0x1E: return finish();      // test unit ready, start or stop, lock the door
        case 0x04: d.strange = false; return ignore(c[1] & 0x10 ? 4 : 0);         // format unit: an image needs none
        case 0x15: return ignore(c[4]);                        // mode select
        case 0x08: return transfer(Data::Read, big(c + 1, 3) & 0x1FFFFF, c[4] ? c[4] : 256);
        case 0x0A: return transfer(Data::Write, big(c + 1, 3) & 0x1FFFFF, c[4] ? c[4] : 256);
        case 0x28: return transfer(Data::Read, big(c + 2, 4), big(c + 7, 2));
        case 0x2A: return transfer(Data::Write, big(c + 2, 4), big(c + 7, 2));
        case 0x1A:  // mode sense: a header and one block descriptor
            buffer_[0] = 11;
            buffer_[2] = d.medium.readOnly || d.medium.cd ? 0x80 : 0;
            buffer_[3] = 8;
            buffer_[10] = SectorPort::kSector >> 8;
            return answer(12, c[4]);
        case 0x25: {  // read capacity
            const uint32_t last = d.medium.sectors - 1;
            const uint8_t a[8] = {uint8_t(last >> 24), uint8_t(last >> 16), uint8_t(last >> 8), uint8_t(last), 0, 0, SectorPort::kSector >> 8, 0};
            std::memcpy(buffer_, a, 8);
            return answer(8, 8);
        }
        default: return finish(5, 0x20);
    }
}

}  // namespace k2
