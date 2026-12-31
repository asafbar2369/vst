#pragma once
// The SCSI chip (5380) with hard disks and CDs at IDs 0 and 1; the K2000 is ID 6 unless its OS is set to another. Everything goes at once,
// except that a sector has to come through the port first: until then REQ and DRQ stay low.
#include <cstdint>

#include "k2/sector_port.h"

namespace k2 {

class Scsi {
public:
    Scsi(SectorPort& id0, SectorPort& id1) : disks_{{id0}, {id1}} {}
    void insert(int id, const Medium& m);  // an ID without a disk doesn't answer
    void powerOn();                        // the disks stay in
    uint8_t read(int reg);                 // registers 0..7 at $780001, 3, ... F
    void write(int reg, uint8_t v);
    uint8_t dmaRead();                     // $7A000D; the OS looks at DRQ once every 512 bytes
    void dmaWrite(uint8_t v);              // $7A0001

private:
    // The value is what the phase puts on the lines MSG, C/D and I/O.
    enum Phase { DataOut = 0, DataIn = 1, Command = 2, Status = 3, MessageOut = 6, MessageIn = 7, Free = 8, Selected = 16 };
    enum class Data { Buffer, Read, Write, Ignore };
    struct Disk {
        SectorPort& port;
        Medium medium{};
        bool changed = false, broken = false;  // broken: a write has failed
        bool used = false, strange = false;    // strange: came after a used one, and its first sector is still unread
        bool stale = false;                    // the OS has tried to write on a strange one
        uint8_t key = 0, code = 0;  // sense
    };
    bool request();       // REQ
    bool ready();         // the port has done what the next byte needs
    void take(uint8_t v);
    uint8_t give() const;
    void given();         // the byte is taken; on to the next
    void execute();
    void answer(int bytes, int allowed);
    void transfer(Data d, uint32_t sector, uint32_t count);
    void finish(uint8_t key = 0, uint8_t code = 0);
    Disk& disk() { return disks_[id_]; }

    Disk disks_[2];
    uint8_t data_ = 0, initiator_ = 0, mode_ = 0, target_ = 0;  // as written
    uint8_t own_ = 0;  // the bit of the K2000's ID, which it shows in the arbitration
    int phase_ = Free, id_ = 0;
    uint8_t command_[12] = {}, status_ = 0;
    int commandAt_ = 0;
    Data source_ = Data::Buffer;
    uint8_t buffer_[SectorPort::kSector] = {};
    int at_ = 0;                        // in buffer_
    uint32_t sector_ = 0, left_ = 0;    // left_: bytes of Buffer and Ignore, sectors of Read and Write
    bool asked_ = false, loaded_ = false;
};

}  // namespace k2
