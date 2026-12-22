#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_cryptography/juce_cryptography.h>
#include "InternalPCM.h"
#include "third_party/Gearmulator/ep/ep_emulator.h"
namespace jd {
struct Zone {
    int chip=-1, address=0;
    int wave, source, low, high, root, loop;
    double rate,loopRatio=1; float level=1; bool pingPong=false;
    std::vector<float> samples;
    int smoothLoop(){
        const int end=int(samples.size());
        if(loop<4 || pingPong || loop>=end-8)return 0;
        const int width=std::min({int(rate*.0015),loop,(end-loop)/8});
        if(width<4)return 0;
        // Pre-loop audio is the original continuation into the loop head.
        const float jump=std::abs(samples.back()-samples[loop]);
        double energy=0;
        for(int i=1;i<=width;++i){
            double d=samples[end-i]-samples[end-i-1];energy+=d*d;
            d=samples[loop+i]-samples[loop+i-1];energy+=d*d;
        }
        if(jump<std::max(.0005,3.*std::sqrt(energy/(2*width))))return 0;
        if(std::abs(samples[loop-1]-samples[loop])>=jump*.75)return 0;
        for(int i=0;i<width;++i){
            double t=double(i)/(width-1);float mix=float(t*t*(3-2*t));
            auto& a=samples[end-width+i];a+=mix*(samples[loop-width+i]-a);
        }
        return width;
    }
};
struct WaveRom {
    juce::MemoryBlock raw;
    juce::String map;
    std::vector<Zone> zones;
    std::vector<uint8_t> chipData;
    epLib::EPEmulator ep,extra;
    const Zone* find(int source,int wave,int key) const {
        for(auto& z:zones) if(z.wave==wave && z.source==source && key>=z.low && key<=z.high) return &z;
        return nullptr;
    }
    // The map binds each documented zone to one exact dump. Never infer boundaries from silence.
    bool decode(juce::String& error) {
        if(map=="INTERNAL-JD800-v1"){
            if(!pcm::decode(raw,zones,error,chipData))return false;
            ep.setROM(chipData.data(),chipData.size());extra.setROM(chipData.data(),chipData.size());
            return true;
        }
        auto fail=[&](const char* s){error=s;return false;};
        if(raw.getSize()<0x80000 || raw.getSize()>0x800000 || raw.getSize()%0x80000)
            return fail("Unsupported ROM chip image size.");
                if(map.isEmpty()){
            auto checksum=[](const juce::MemoryBlock& b){
                uint32_t crc=0xffffffffu;
                auto* bytes=static_cast<const uint8_t*>(b.getData());
                for(size_t i=0;i<b.getSize();++i){crc^=bytes[i];for(int bit=0;bit<8;++bit)crc=(crc>>1)^(0xedb88320u&uint32_t(-int(crc&1)));}
                return ~crc;
            };
            if(raw.getSize()==0x100000){
                switch(checksum(raw)){
                    case 0xd743cec8:return fail("JD-800 PCM-A / IC25 identified. Verified zone map required.");
                    case 0x06098658:return fail("JD-800 PCM-B / IC26 identified. Verified zone map required.");
                    case 0x5c83e539:return fail("JD-800 PCM-C / IC1 identified. Verified zone map required.");
                }
            }
            return fail("ROM needs a matching .jdmap file with verified wave zones.");
        }
        auto info=juce::XmlDocument::parse(map);
        if(!info || !info->hasTagName("JD800ROM") || !info->getStringAttribute("sha256").equalsIgnoreCase(juce::SHA256(raw).toHexString()))
            return fail("Wave map or ROM checksum mismatch.");
        auto wiring=info->getStringAttribute("layout");
        if(wiring!="logical" && wiring!="scrambled8") return fail("Unsupported ROM wiring.");
        const auto* src=static_cast<const uint8_t*>(raw.getData());
        std::vector<uint8_t> logical(raw.getSize());
        if(wiring=="logical") std::copy_n(src,raw.getSize(),logical.begin());
        else {
            constexpr int addr[]={1,4,0,2,3,15,10,17,14,5,7,12,16,6,18,11,13,9,8};
            constexpr int data[]={1,7,0,6,2,3,5,4};
            for(unsigned i=0;i<logical.size();++i) {
                unsigned a=i&~0x7ffffu,d=0;
                for(int b=0;b<19;++b) a|=((i>>b)&1)<<addr[b];
                for(int b=0;b<8;++b) d|=((src[i]>>b)&1)<<data[b];
                logical[a]=uint8_t(d);
            }
        }
        size_t total=0;
        for(auto* n:info->getChildIterator()) {
            if(!n->hasTagName("zone") || zones.size()>=2048) return fail("Invalid wave zone.");
            Zone z{};z.wave=n->getIntAttribute("wave",0)-1;z.source=n->getIntAttribute("source",0);
            z.low=n->getIntAttribute("low",0);z.high=n->getIntAttribute("high",127);
            z.root=n->getIntAttribute("root",-1);z.rate=n->getDoubleAttribute("rate",32000);
            int start=n->getIntAttribute("start",-1), end=n->getIntAttribute("end",-1);
            int loop=n->getIntAttribute("loop",-1);
            if(z.wave<0||z.wave>255||z.source<0||z.source>1||z.low<0||z.high>127||z.high<z.low||z.root<0||z.root>127||!(z.rate>=8000 && z.rate<=96000)
                || start<0 || end<=start+1 || end>int(logical.size()) || (loop!=-1&&(loop<start||loop>=end)))
                return fail("Invalid sample boundary, pitch or loop.");
            for(auto& old:zones) if(z.wave==old.wave&&z.source==old.source&&z.low<=old.high&&z.high>=old.low) return fail("Overlapping wave zones.");
            total+=end-start;if(total>16*1024*1024) return fail("Wave map exceeds sample limit.");
            z.loop=loop<0?-1:loop-start;z.samples.reserve(end-start);
            uint32_t sum=0;
            for(int a=start;a<end;++a) {
                int ex=logical[(a&0xf00000)|((a&0xfffff)>>5)];
                int shift=(ex>>((a&16)?4:0))&15;
                sum+=uint32_t(int8_t(logical[a]))<<(shift+14);
                z.samples.push_back(float(int32_t(sum)/2147483648.0));
            }
            z.smoothLoop();zones.push_back(std::move(z));
        }
        return !zones.empty() || fail("No zones in ROM map.");
    }
};
}



