// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <memory>
#include "romDescramble.h"

namespace j8 {
using Byte = uint8_t;
using Patch = std::array<Byte,384>;
using Bank = std::array<Patch,64>;
constexpr int firstTone=96, stride=72, capacity=24;
constexpr int bankBase=5<<14;
inline Patch initial(){
    Patch p{};
    std::memcpy(p.data(),"INIT            ",16);
    p[16]=80; p[25]=p[26]=2; p[27]=14; p[33]=p[34]=1;
    p[36]=p[39]=p[41]=15; p[37]=7;
    p[59]=0; p[62]=60; p[63]=40; p[64]=20; p[65]=40; p[67]=50;
    for(int i=68;i<=73;++i)p[i]=15;
    p[75]=p[76]=40;
    p[77]=42; p[79]=37; p[81]=45; p[78]=p[80]=p[82]=55; p[83]=32;
    p[84]=27;p[85]=40;p[86]=25;p[87]=50;p[88]=60;p[91]=32;p[92]=16;p[93]=45;p[94]=50;
    for(int k=0;k<4;++k){
        p[18+2*k]=127;
        Byte* t=p.data()+firstTone+stride*k;
        t[1]=1;t[2]=63;t[8]=48;t[6]=t[12]=1;t[17]=48;t[20]=12;t[21]=1;
        for(int i:{4,10,18,23,24,25,26,27,28,30,32,35,40,42,43,44,45,59,61,63})t[i]=50;
        for(int i:{29,39,46,57,64})t[i]=10;
        t[36]=2; t[37]=96; t[48]=t[50]=t[52]=100;t[56]=60;t[58]=80;
        t[62]=85;t[65]=2;t[66]=100;t[67]=35;t[68]=t[70]=85;t[71]=30;
    }
    return p;
}
// Memory areas of the owner's manual, V-58 to V-64. Addresses are three 7 bit digits.
constexpr int specialBytes=5378,systemBytes=25,partBytes=34,multiPatch=338;
constexpr int multiBase=0x10<<7,specialTemp=1<<14,systemBase=2<<14,partBase=3<<14,specialBase=4<<14,displayBase=7<<14;
using Special = std::array<Byte,specialBytes>;
// Special Setup: 10 common bytes (EQ, bender, pressure), then 88 bytes for each key from C2 to C7.
constexpr int specialKeys=61,specialHead=10,keyStride=88,keyHead=16;
constexpr int keyAt(int key){return specialHead+keyStride*key;}
inline int specialMaximum(int a){
    static constexpr Byte common[]={1,30,16,4,30,1,30,48,12,26};
    static constexpr Byte head[]={127,127,127,127,127,127,127,127,127,127,8,1,60,3,100,127};
    static constexpr Byte tone[]={3,1,100,101,100,4,2,1,100,101,100,4,2,1,1,1,127,96,100,100,16,1,1,100,100,100,100,
        100,100,20,100,100,100,100,100,100,2,100,100,40,100,1,100,100,100,100,20,100,100,100,100,100,100,100,100,
        2,127,20,100,100,1,100,100,100,20,100,100,100,100,100,100,100};
    static_assert(sizeof tone==72);
    if(a<specialHead)return common[a];
    a=(a-specialHead)%keyStride;
    return a<keyHead?head[a]:tone[a-keyHead];
}
inline Special initialSpecial(){
    Special s{};
    const Patch p=initial();
    std::copy_n(p.data()+35,7,s.data());s[7]=s[8]=2;s[9]=14;
    for(int k=0;k<specialKeys;++k){
        Byte* b=s.data()+keyAt(k);
        std::memcpy(b,"INIT      ",10);b[12]=30;
        std::copy_n(p.data()+firstTone,stride,b+keyHead);
    }
    return s;
}
// Everything the unit keeps: patches, Special Setup, system and part settings.
struct Memory {
    Bank bank{};
    Special special=initialSpecial();
    std::array<Byte,systemBytes> system{};
    std::array<Byte,partBytes> parts{};
};
inline int systemMaximum(int a){
    static constexpr Byte m[]={100,10,10,10,1,1,1,125,100,125,100,125,100,98,99,100,99,98,100,9,120,100,16,100,100};
    static_assert(sizeof m==systemBytes);
    return m[a];
}
inline int partMaximum(int a){
    static constexpr Byte m[]={100,60,16,1,3,100};
    return a<30?m[a%6]:a==30?100:a==31?16:a==32?1:0;
}
enum Loaded {loadedPatches=1,loadedSetup=2,loadedSystem=4,loadedParts=8};
// Complete, checksum-correct DT1 records only. Nothing is committed unless the whole file is good,
// and every patch and Special Setup in it is complete. Returns what was loaded, or 0.
inline int importMemory(const Byte* bytes,size_t size,Memory& out,int slot){
    if(!bytes || !size || size>2097152 || unsigned(slot)>63)return 0;
    Memory tmp=out;
    std::vector<Byte> bank(24576),part(multiPatch);
    std::array<bool,24576> seen{};
    std::array<bool,specialBytes> keys{};
    std::array<bool,multiPatch> single{};
    int found=0,which=-1;
    for(size_t i=0;i<size;){
        if(size-i<11 || bytes[i]!=0xf0 || bytes[i+1]!=0x41 || bytes[i+2]>127
           || bytes[i+3]!=0x3d || bytes[i+4]!=0x12)return 0;
        size_t j=i+5;
        unsigned sum=0;
        while(j<size && bytes[j]<128)sum+=bytes[j++];
        if(j==size || j<i+10 || bytes[j]!=0xf7 || (sum&127))return 0;
        const int addr=(bytes[i+5]<<14)+(bytes[i+6]<<7)+bytes[i+7],count=int(j-i)-9;
        const Byte* data=bytes+i+8;
        auto inside=[&](int base,int length){return addr>=base && addr+count<=base+length;};
        auto take=[&](int at,Byte* to,bool* mark){
            for(int a=0;a<count;++a){
                if(mark[at+a])return false;
                mark[at+a]=true;to[at+a]=data[a];
            }
            return true;
        };
        if(inside(0,384)){if(!take(384*slot+addr,bank.data(),seen.data()))return 0;}
        else if(inside(bankBase,24576)){if(!take(addr-bankBase,bank.data(),seen.data()))return 0;}
        else if(inside(multiBase,5*multiPatch)){
            const int n=(addr-multiBase)/multiPatch,at=(addr-multiBase)%multiPatch;
            if((which>=0 && which!=n) || at+count>multiPatch || !take(at,part.data(),single.data()))return 0;
            which=n;
        }
        else if(inside(specialTemp,specialBytes) || inside(specialBase,specialBytes)){
            const int at=addr-(addr<specialBase?specialTemp:specialBase);
            for(int a=0;a<count;++a)if(data[a]>specialMaximum(at+a))return 0;
            if(!take(at,tmp.special.data(),keys.data()))return 0;
            found|=loadedSetup;
        }
        else if(inside(systemBase,systemBytes)){
            for(int a=0;a<count;++a)if(data[a]>systemMaximum(addr-systemBase+a))return 0;
            std::copy_n(data,count,tmp.system.data()+addr-systemBase);found|=loadedSystem;
        }
        else if(inside(partBase,partBytes)){
            for(int a=0;a<count;++a)if(data[a]>partMaximum(addr-partBase+a))return 0;
            std::copy_n(data,count,tmp.parts.data()+addr-partBase);found|=loadedParts;
        }
        else return 0;
        i=j+1;
    }
    for(size_t i=0;i<64;++i){
        auto it=seen.begin()+384*i;
        auto n=std::count(it,it+384,true);
        if(n==384){std::copy_n(bank.data()+384*i,384,tmp.bank[i].begin());found|=loadedPatches;}
        else if(n!=0)return 0;
    }
    if((found&loadedSetup) && std::count(keys.begin(),keys.end(),true)!=specialBytes)return 0;
    if(which>=0){
        // A Multi patch has no effect block (V-59). The slot keeps the one it has.
        if(found&loadedPatches || std::count(single.begin(),single.end(),true)!=multiPatch)return 0;
        std::copy_n(part.data(),50,tmp.bank[slot].begin());
        std::copy_n(part.data()+50,288,tmp.bank[slot].begin()+firstTone);
        found|=loadedPatches;
    }
    if(found)out=tmp;
    return found;
}
inline bool importDT1(const Byte* bytes,size_t size,Bank& out,int slot){
    Memory m;m.bank=out;
    if(!(importMemory(bytes,size,m,slot)&loadedPatches))return false;
    out=m.bank;return true;
}
inline void appendDT1(std::vector<Byte>& v,int address,const Byte* data,int count){
    for(int off=0;off<count;off+=128){
        const int a=address+off,n=std::min(128,count-off);
        v.insert(v.end(),{0xf0,0x41,0x10,0x3d,0x12,Byte(a>>14),Byte((a>>7)&127),Byte(a&127)});
        unsigned sum=(a>>14)+((a>>7)&127)+(a&127);
        for(int i=0;i<n;++i){v.push_back(data[off+i]);sum+=data[off+i];}
        v.push_back(Byte((-sum)&127));v.push_back(247);
    }
}
inline std::vector<Byte> exportDT1(const Bank& bank,int only=-1){
    std::vector<Byte> v;
    for(int p=0;p<64;++p)if(only<0 || p==only)appendDT1(v,only<0?bankBase+384*p:0,bank[p].data(),384);
    return v;
}
// The unit's own bulk dump of ALL blocks (V-58): system, Special Setup and patches. The part
// settings are added so that a whole Multi setup is kept.
inline std::vector<Byte> exportMemory(const Memory& m){
    std::vector<Byte> v;
    appendDT1(v,systemBase,m.system.data(),systemBytes);
    appendDT1(v,partBase,m.parts.data(),partBytes);
    appendDT1(v,specialBase,m.special.data(),specialBytes);
    for(int p=0;p<64;++p)appendDT1(v,bankBase+384*p,m.bank[p].data(),384);
    return v;
}

// Where the user's own IC31 (version 1.01) keeps the factory memory. The data is read, never shipped.
struct FactoryRom {
    static constexpr size_t size=262144;
    static constexpr int patches=136828,setup=0x20168,effects=0x35F24;
    static bool bank(const Byte* rom,Bank& out){
        Bank b{};
        const Byte* p=rom+patches;
        // 382 bytes for each patch: the two reserved DT1 bytes are not stored.
        for(auto& patch:b)for(int i=0;i<384;++i){
            if(i==49 || i==95)continue;
            if(*p>127)return false;
            patch[i]=*p++;
        }
        out=b;return true;
    }
};
struct Region {
    std::vector<float> data;
    int root=0,loop=-1;
    bool reverseLoop=false;
    double hz=0,loopTune=1;
    float gain=0;
};
struct Waves {
    std::array<std::array<const Region*,128>,108> map{};
    std::array<std::string,108> names{};
    std::vector<std::unique_ptr<Region>> storage;
    int zones=0;
    static unsigned number(const Byte* p,int n){
        unsigned v=0; for(int i=0;i<n;++i)v=v*256+p[i];return v;
    }
    bool add(const Byte* raw,size_t size){
        if(!raw || size!=1048576)return false;
        std::vector<Byte> b(size);
        // The same PCM8 pin mapping used by JADE's WaveRom.
        rLib::rom::Pcm8::descramble(raw,size,b.data(),size);
        auto count=number(&b[96],2),nw=number(&b[98],2);
        size_t desc=number(&b[128],4),dir=number(&b[132],4);
        if(!count || count>1000 || !nw || nw>108 || desc+count*16>size || dir+60*nw>size)return false;
        std::vector<Region*> pool;
        for(unsigned i=0;i<count;++i){
            auto d=&b[desc+16*i];
            unsigned start=number(d+1,3),len=number(d+4,4),span=number(d+8,2);
            if(start<32768 || size_t(start)+len>=dir || span>len || d[10]>2 || d[11]>127)return false;
            auto r=std::make_unique<Region>();
            r->root=d[11];r->gain=d[0]/127.f;
            r->loop=d[10]==2?-1:int(len-span);r->reverseLoop=d[10]==1;
            r->hz=44100*std::exp2((number(d+12,2)-1024.)/12000.);
            r->loopTune=std::exp2((number(d+14,2)-1024.)/12000.);
            int64_t acc=0;
            r->data.resize(len+1);
            for(unsigned k=0;k<=len;++k){
                unsigned a=start+k;
                unsigned shift=(b[a/32]>>((a/16%2)*4))&15;
                int delta=int(b[a])-(b[a]>=128?256:0);
                // EP-style signed delta and saturating 17 bit accumulator.
                int amount=(10-int(shift))&15;
                int q=(delta*2048)>>amount;
                acc=std::clamp<int64_t>(acc+(q>>1)+(q&1),-65536,65535);
                r->data[k]=float(acc)/65536.f;
            }
            pool.push_back(r.get());storage.push_back(std::move(r));
        }
        // WG order follows the manual. Match names, independent of chip order.
        static constexpr const char* wg[]={
"Syn Saw 1", "Syn Saw 2", "FAT Saw", "FAT Square", "Syn Pulse1", "Syn Pulse2", "Syn Pulse3", "Syn Pulse4", "Syn Pulse5", "Pulse Mod", "Triangle", "Syn Sine", "Soft Pad", "Wire Str", "MIDI Clav", "Spark Vox1", "Spark Vox2", "Syn Sax", "Clav Wave", "Cello Wave", "BrightDigi", "Cutters", "Syn Bass", "Rad Hose", "Vocal Wave", "Wally Wave", "Brusky lp", "Digiwave", "Can Wave 1", "Can Wave 2", "EML 5th", "Wave Scan", "Nasty", "Wave Table", "Fine Wine", "Funk Bass1", "Funk Bass2", "Strat Sust", "Harp Harm", "Full Organ", "Full Draw", "Doo", "ZZZ Vox", "Org Vox", "Male Vox", "Kalimba", "Xylo", "Marim Wave", "Log Drum", "AgogoBells", "Bottle Hit", "Gamelan 1", "Gamelan 2", "Gamelan 3", "Tabla", "Pole lp", "Pluck Harp", "Nylon Str", "Hooky", "Muters", "Klack Wave", "Crystal", "Digi Bell", "FingerBell", "Digi Chime", "Bell Wave", "Org Bell", "Scrape Gut", "Strat Atk", "Hellow Bs", "Piano Atk", "EP Hard", "Clear Keys", "EP Distone", "Flute Push", "Shami", "Wood Crak", "Klmba Atk", "Block", "Org Atk 1", "Org Atk 2", "Cowbell", "Sm Metal", "StrikePole", "Pizz", "Switch", "Tuba Slap", "Plink", "Plunk", "EP Atk", "TVF_Trig", "Flute Tone", "Pan Pipe", "BottleBlow", "Shaku Atk", "FlugelWave", "French", "WhiteNoise", "Pink Noise", "Pitch Wind", "Vox Noise1", "Vox Noise2", "CrunchWind", "ThroatWind", "Metal Wind", "Windago", "Anklungs", "Wind Chime"
        };
        static_assert(std::size(wg)==108);
        for(unsigned k=0;k<nw;++k){
            auto w=&b[dir+k*60];
            std::string name(reinterpret_cast<const char*>(w),12);
            while(!name.empty() && (name.back()==0 || name.back()==' '))name.pop_back();
            auto ix=std::find(std::begin(wg),std::end(wg),name)-std::begin(wg);
            if(ix>=108 || !names[ix].empty())return false;
            names[ix]=name;
            int key=0;
            for(int j=0;j<16 && key<128;++j){
                int hi=w[12+j];auto id=number(w+28+2*j,2);
                if(hi<key || hi>127 || id>=count)return false;
                while(key<=hi)map[ix][key++]=pool[id];
                ++zones;
            }
            if(key!=128)return false;
        }
        return true;
    }
    bool ready() const {
        for(auto& row:map)for(auto* r:row)if(!r)return false;
        return true;
    }
};
}
