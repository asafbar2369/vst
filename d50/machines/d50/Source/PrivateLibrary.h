#pragma once
#include <BinaryData.h>
#include "D50SysEx.h"
#include <array>

// Private read-only patch library. Validate once at construction. No MIDI-triggered
// disk I/O, program-name formatting or dynamic allocation on the render thread.
struct PrivateLibrary {
    using Patch = std::array<uint8_t,d50::kTempSize>;
    std::array<Patch,128> patches {};
    bool valid=false;
    bool read(const char* src, int size, int first) {
        const auto* data=reinterpret_cast<const uint8_t*>(src);
        int total=0;
        for(int off=0;off<size;) {
            const int start=off;
            if(data[off++]!=0xf0) return false;
            while(off<size && data[off]<128) ++off;
            if(off==size || data[off++]!=0xf7) return false;
            d50::Message m;
            if(d50::parse(data+start,size_t(off-start),m)!=d50::ParseResult::Ok ||
               m.command!=d50::kDT1 || m.address!=d50::kPatchMemoryBase+uint32_t(total)) return false;
            for(int i=0;i<m.dataLength;++i,++total)
                if(total<64*d50::kTempSize)
                    patches[size_t(first+total/d50::kTempSize)][size_t(total%d50::kTempSize)]=m.data[i];
        }
        return uint32_t(total)==d50::kMemoryEnd-d50::kPatchMemoryBase;
    }
    PrivateLibrary() {
        valid=read(BinaryData::BankA_syx,BinaryData::BankA_syxSize,0) &&
              read(BinaryData::BankB_syx,BinaryData::BankB_syxSize,64);
    }
    static const PrivateLibrary& get() { static const PrivateLibrary lib; return lib; }
};
