#pragma once
#include "WaveNames.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace jd::pcm {
constexpr size_t chipSize=1u<<20;
inline constexpr const char* fingerprints[]={
    "af9680468fba25e5b6bda7cd39a74f1142f0848c9bf8867f34ad243ec3cb08b4",
    "40215b6392c539035e36475cb56adab0d4a3f5b85b7904adb2b6d713124a0868",
    "4f6e72990add720510530d6107814d62104b85d0b7c22fb1304377b40d062603"};
inline int chipIndex(const void* bytes){
    auto hash=juce::SHA256(bytes,chipSize).toHexString();
    for(int i=0;i<3;++i)if(hash==fingerprints[i])return i;
    return -1;
}
inline bool unpack(const juce::MemoryBlock& zipped,juce::MemoryBlock& result,juce::String& error){
    juce::MemoryInputStream stream(zipped,false);
    juce::ZipFile zip(stream);
    if(zip.getNumEntries()>64){error="Unexpected ROM archive.";return false;}
    std::array<bool,3> seen{};
    juce::MemoryBlock assembled(3*chipSize);
    for(int i=0;i<zip.getNumEntries();++i){
        if(zip.getEntry(i)->uncompressedSize!=chipSize)continue;
        auto input=std::unique_ptr<juce::InputStream>(zip.createStreamForEntry(i));
        juce::MemoryBlock bytes;
        if(!input || input->readIntoMemoryBlock(bytes,chipSize)!=chipSize)continue;
        int chip=chipIndex(bytes.getData());
        if(chip<0)continue;
        if(seen[chip]){error="Duplicate JD-800 PCM chip.";return false;}
        seen[chip]=true;
        assembled.copyFrom(bytes.getData(),chip*chipSize,chipSize);
    }
    if(!std::all_of(seen.begin(),seen.end(),[](bool present){return present;})){
        error="Expected original JD-800 PCM chips A, B and C in one ZIP.";return false;
    }
    result=std::move(assembled);return true;
}
// The program ROM keeps the 64 factory patches for the JD-800's factory reset:
// 382-byte records, the 384-byte SysEx layout without its two unused bytes.
// They are accepted only when the result is the verified factory bank.
inline constexpr const char* factoryFingerprint="ddb9602d41b7825e2237f5613750f5a39d473c880bfea340cf941b36fde0dd5a";
using FactoryBank=std::array<std::array<uint8_t,384>,64>;
inline bool factoryPatches(const void* image,size_t size,FactoryBank& bank){
    constexpr size_t record=382;
    static constexpr char first[]="Millennium      ";
    const auto* bytes=static_cast<const uint8_t*>(image);
    for(size_t at=0;at+64*record<=size;++at){
        if(std::memcmp(bytes+at,first,16)!=0)continue;
        juce::MemoryBlock payload(64*384,true);
        auto* out=static_cast<uint8_t*>(payload.getData());
        for(size_t k=0;k<64;++k){
            const auto* r=bytes+at+k*record;auto* p=out+k*384;
            std::copy_n(r,49,p);std::copy_n(r+49,45,p+50);std::copy_n(r+94,288,p+96);
        }
        if(juce::SHA256(payload).toHexString()!=factoryFingerprint)continue;
        for(size_t k=0;k<64;++k)std::copy_n(out+k*384,384,bank[k].begin());
        return true;
    }
    return false;
}
inline bool factoryBank(const juce::MemoryBlock& zipped,FactoryBank& bank){
    juce::MemoryInputStream stream(zipped,false);
    juce::ZipFile zip(stream);
    if(zip.getNumEntries()>64)return false;
    for(int i=0;i<zip.getNumEntries();++i){
        const auto size=zip.getEntry(i)->uncompressedSize;
        if(size==juce::int64(chipSize)||size<juce::int64(64*382)||size>juce::int64(4*chipSize))continue;
        auto input=std::unique_ptr<juce::InputStream>(zip.createStreamForEntry(i));
        juce::MemoryBlock bytes;
        if(input && input->readIntoMemoryBlock(bytes,(juce::pointer_sized_int)size)==size_t(size)
           && factoryPatches(bytes.getData(),bytes.getSize(),bank))return true;
    }
    return false;
}
// One wave chip or the program ROM, as found in an extracted archive.
inline bool verifiedImage(const juce::MemoryBlock& data){
    FactoryBank unused;
    if(data.getSize()==chipSize)return chipIndex(data.getData())>=0;
    return data.getSize()<=4*chipSize && factoryPatches(data.getData(),data.getSize(),unused);
}
inline unsigned be(const uint8_t* p,int width){
    unsigned x=0;while(width--)x=(x<<8)|*p++;return x;
}
inline std::vector<uint8_t> unwire(const uint8_t* raw){
    constexpr int addr[]={1,4,0,2,3,15,10,17,14,5,7,12,16,6,18,11,13,9,8};
    constexpr int data[]={1,7,0,6,2,3,5,4};
    std::array<uint8_t,256> lut{};
    for(unsigned i=0;i<256;++i)for(int bit=0;bit<8;++bit)lut[i]|=((i>>bit)&1)<<data[bit];
    std::vector<uint8_t> bytes(chipSize);
    for(unsigned i=0;i<chipSize;++i){
        unsigned address=i&0x80000;
        for(int bit=0;bit<19;++bit)address|=((i>>bit)&1)<<addr[bit];
        bytes[address]=lut[raw[i]];
    }
    return bytes;
}
template<class Zone>
bool decode(const juce::MemoryBlock& raw,std::vector<Zone>& destination,juce::String& error,std::vector<uint8_t>& chipData){
    chipData.assign(4*chipSize,0);
    auto fail=[&](const char* reason){error=reason;return false;};
    if(raw.getSize()!=3*chipSize)return fail("Incomplete internal PCM set.");
    std::array<bool,108> covered{};
    std::vector<Zone> zones;
    for(int chip=0;chip<3;++chip){
        auto* image=static_cast<const uint8_t*>(raw.getData())+chipSize*chip;
        if(chipIndex(image)!=chip)return fail("Internal PCM fingerprint mismatch.");
        auto b=unwire(image);
        std::copy(b.begin(),b.end(),chipData.begin()+chipSize*chip);
        unsigned samples=be(&b[0x60],2),waves=be(&b[0x62],2);
        unsigned desc=be(&b[0x80],4),directory=be(&b[0x84],4);
        if(desc+size_t(samples)*16>b.size()||directory+size_t(waves)*60>b.size())return fail("Invalid internal directories.");
        for(unsigned w=0;w<waves;++w){
            const auto* row=&b[directory+60*w];
            auto name=juce::String::fromUTF8((const char*)row,12).trimEnd();
            int wave=0;while(wave<108&&name!=waveName[wave])++wave;
            if(wave==108||covered[wave])return fail("Unexpected internal waveform name.");
            covered[wave]=true;
            int low=0;
            for(int keyZone=0;keyZone<16&&low<128;++keyZone){
                int high=row[12+keyZone];unsigned id=be(row+28+2*keyZone,2);
                if(id>=samples||high<low||high>127)return fail("Invalid internal keyboard zone.");
                const auto* d=&b[desc+16*id];
                unsigned start=be(d+1,3),last=be(d+4,4),loopSpan=be(d+8,2);
                if(start<0x8000||size_t(start)+last>=directory||loopSpan>last||d[10]>2)return fail("Invalid internal sample bounds.");
                Zone z{};z.chip=chip;z.address=int(start);z.source=0;z.wave=wave;z.low=low;z.high=high;z.root=d[11];
                z.loop=d[10]==2?-1:int(last-loopSpan);
                z.pingPong=d[10]==1;
                z.rate=44100.*std::exp2((int(be(d+12,2))-1024)/12000.);
                z.loopRatio=std::exp2((int(be(d+14,2))-1024)/12000.);
                z.level=d[0]/127.f;
                z.samples.reserve(last+1);
                uint32_t sum=0;
                for(unsigned a=start;a<=start+last;++a){
                    unsigned shift=(b[a>>5]>>((a&16)?4:0))&15;
                    sum+=uint32_t(int8_t(b[a]))<<(shift+14);
                    z.samples.push_back(float(int32_t(sum)/2147483648.));
                }
                z.smoothLoop();zones.push_back(std::move(z));low=high+1;
            }
            if(low!=128)return fail("Incomplete internal keyboard range.");
        }
    }
    if(std::count(covered.begin(),covered.end(),true)!=108)return fail("Missing JD-800 waveform.");
    destination=std::move(zones);return true;
}
}
