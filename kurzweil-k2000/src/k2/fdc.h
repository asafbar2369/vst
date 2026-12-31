#pragma once
// The floppy controller (uPD72064, PC style) with one 3.5" drive. No timing: a byte is ready as soon as its sector is there.
#include <cstdint>

#include "k2/sector_port.h"

namespace k2 {

class Fdc {
public:
    explicit Fdc(SectorPort& port) : port_(port) {}
    void insert(const Medium& m);  // ends a running transfer
    void powerOn();                // the disk stays in
    uint8_t status();              // $720001
    uint8_t read();                // $720003
    void write(uint8_t v);         // $720003
    void control(uint8_t v);       // $760001: bits 1-0 drive, 2 = run, 0 = reset
    void rate(uint8_t v) { rate_ = v & 3; }                   // $740001: 0 = 1.44M, 2 = 720K
    bool changed() const { return changed_ || (control_ & 3); }  // no disk, or no step since it came; drive 1 is not fitted
    bool irq() const { return irq_; }

private:
    enum class Phase { Command, Read, Write, Format, Result };
    static int length(uint8_t command);
    void reset();
    void execute();
    void begin(Phase p, int sector);
    void advance();  // takes what the port has, asks it for what is missing
    void finish(uint8_t st0, uint8_t st1);
    int track() const { return medium_.sectors == 1440 ? 9 : 18; }
    uint32_t place() const { return uint32_t((cylinder_ * 2 + head_) * track() + sector_ - 1); }

    SectorPort& port_;
    Medium medium_;
    Phase phase_ = Phase::Command;
    uint8_t control_ = 0x0C, rate_ = 0, senseSt0_ = 0;
    bool used_ = false, strange_ = false;         // strange: came after a used one, and its first sector is still unread
    bool changed_ = true, irq_ = false, sense_ = false;
    int seek_ = 0;                                // where the head is
    uint8_t command_[9] = {}, result_[7] = {};
    int commandAt_ = 0, resultAt_ = 0, resultCount_ = 0;
    int cylinder_ = 0, head_ = 0, sector_ = 0, last_ = 0;  // of the transfer
    uint8_t buffer_[SectorPort::kSector] = {};
    int at_ = 0;                                  // in buffer_
    int ids_ = 0;                                 // format: ID bytes still to come
    bool asked_ = false, loaded_ = false;
    uint8_t pause_ = 0;                           // shown once before the result
};

}  // namespace k2
