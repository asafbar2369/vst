#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <bitset>
namespace jd {
using Byte = uint8_t;
using Patch = std::array<Byte,384>;
using Bank = std::array<Patch,64>;
constexpr int memoryBase = 5 << 14;
inline bool readDump(const juce::MemoryBlock& input, Bank& bank, int current, int& first, juce::String& error) {
    auto fail = [&](const char* message) { error = message; return false; };
    error.clear();bool skipped=false;Bank staged = bank;
    std::array<std::bitset<384>,64> received{};
    const auto* bytes = static_cast<const Byte*>(input.getData());
    size_t i = 0;
    first = -1;
    while (i < input.getSize()) {
        const auto* p = bytes+i;
        if (input.getSize()-i < 11 || p[0]!=0xf0 || p[1]!=0x41 || p[2]>0x1f || p[3]!=0x3d || p[4]!=0x12)
            return fail("Expected an original JD-800 DT1 patch dump.");
        size_t end = 5;
        unsigned sum = 0;
        while (i+end < input.getSize() && p[end]<128) sum += p[end++];
        if(i+end<input.getSize() && p[end]!=0xf7)return fail("Non-7-bit value inside SysEx message.");
        if (i+end>=input.getSize() || p[end]!=0xf7 || end<10 || (sum&127)!=0)
            return fail("Truncated message or incorrect Roland checksum.");
        int address=(p[5]<<14)|(p[6]<<7)|p[7];
                // Full hardware backups can contain system, part and special setup memory
        // before the 64 patches. Their checksums are validated above.
        if(address>=(2<<14) && address+(int)end-9<=memoryBase){
            skipped=true;i+=end+1;continue;
        }
        bool temporary = address<384;
        if (!temporary) address-=memoryBase;
        int limit = temporary ? 384 : 384*64;
        if (address<0 || address+int(end-9)>limit) return fail("Address outside patch memory.");
        for (size_t j=8;j<end-1;++j,++address) {
            int slot=temporary?current:address/384, offset=address%384;
            if (first<0) first=slot;
            if (received[slot][offset] && staged[slot][offset]!=p[j]) return fail("Conflicting patch fragments.");
            received[slot].set(offset);
            staged[slot][offset]=p[j];
        }
        i+=end+1;
    }
    if(first<0) return fail("Empty dump.");
    for(auto& seen:received) if(seen.any()&&!seen.all()) return fail("Incomplete 384-byte patch.");
    if(skipped)error="Patches loaded; system and special setup skipped.";bank=staged;
    return true;
}
inline bool readMidiDump(const juce::MemoryBlock& data,Bank& bank,int slot,int& first,juce::String& err){
    juce::MemoryInputStream stream(data,false);
    juce::MidiFile midi;
    if(!midi.readFrom(stream)){err="Invalid standard MIDI file.";return false;}
    juce::MemoryBlock messages;
    for(int t=0;t<midi.getNumTracks();++t)for(auto* entry:*midi.getTrack(t)){
        auto& m=entry->message;
        if(m.isSysEx())messages.append(m.getRawData(),size_t(m.getRawDataSize()));
    }
    return readDump(messages,bank,slot,first,err);
}
inline juce::MemoryBlock dump(const Bank& bank, int first, int count, bool temporary = false) {
    juce::MemoryOutputStream out;
    for(int slot=first;slot<first+count;++slot) for(int off=0;off<384;off+=128) {
        int a=temporary ? off : memoryBase+slot*384+off;
        Byte head[]={0xf0,0x41,0x10,0x3d,0x12,Byte(a>>14),Byte((a>>7)&127),Byte(a&127)};
        out.write(head,sizeof head);
        int sum=head[5]+head[6]+head[7];
        for(int j=0;j<128;++j) {auto b=bank[slot][off+j]; sum+=b;out.writeByte(char(b));}
        out.writeByte(char((-sum)&127));out.writeByte(char(0xf7));
    }
    return out.getMemoryBlock();
}
inline Patch initial() {
    Patch p{}; std::fill_n(p.begin(),16,32);
    std::memcpy(p.data(),"INIT",4);
    p[36]=p[39]=p[41]=15;p[27]=14;p[16]=85;p[25]=2;p[26]=2;p[33]=1;p[34]=1;
    for(int t=0;t<4;++t) {
        p[18+t*2]=127;auto* b=p.data()+96+t*72;
        b[6]=1;b[12]=1;b[29]=10;b[46]=10;b[64]=10;b[57]=10;b[1]=1;b[2]=38;b[8]=45;b[17]=48;b[18]=50;b[20]=12;b[21]=1;
        for(int index:{4,10,23,24,25,26,27,28,30,32,35,40,42,43,44,45,59,61,62,63}) b[index]=50;
        b[16]=11;b[2]=73;b[25]=59;b[36]=2;b[37]=85;b[39]=10;b[48]=100;b[50]=80;b[52]=65;
        b[58]=85;b[65]=4;b[66]=100;b[67]=25;b[68]=85;b[69]=40;b[70]=75;b[71]=26;
    }
    return p;
}
}





