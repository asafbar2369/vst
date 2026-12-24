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
    p[59]=40; p[62]=60; p[63]=40; p[64]=20; p[65]=40; p[67]=50;
    for(int i=68;i<=73;++i)p[i]=15;
    p[75]=p[76]=40;
    p[77]=42; p[79]=37; p[81]=45; p[78]=p[80]=p[82]=55; p[83]=32;
    p[84]=27;p[85]=40;p[86]=25;p[87]=50;p[88]=60;p[91]=32;p[92]=50;p[93]=45;p[94]=50;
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
// Only complete, checksum-correct DT1 patch records are committed.
inline bool importDT1(const Byte* bytes,size_t size,Bank& out,int slot){
    if(!bytes || !size || size>2097152 || unsigned(slot)>63)return false;
    Bank tmp{}; std::array<bool,24576> seen{};
    bool any=false;
    for(size_t i=0;i<size;){
        if(size-i<11 || bytes[i]!=0xf0 || bytes[i+1]!=0x41 || bytes[i+2]>127
           || bytes[i+3]!=0x3d || bytes[i+4]!=0x12)return false;
        size_t j=i+5;
        unsigned sum=0;
        while(j<size && bytes[j]<128)sum+=bytes[j++];
        if(j==size || j<i+10 || bytes[j]!=0xf7 || (sum&127))return false;
        size_t addr=(bytes[i+5]<<14)+(bytes[i+6]<<7)+bytes[i+7],count=j-i-9;
        if(addr<384 && count<=384-addr)addr+=384*size_t(slot);
        else if(addr>=bankBase && addr<bankBase+seen.size())addr-=bankBase;
        else return false;
        if(count>seen.size()-addr)return false;
        for(size_t a=0;a<count;++a,++addr){
            if(seen[addr])return false;
            seen[addr]=true;tmp[addr/384][addr%384]=bytes[i+8+a];
        }
        i=j+1;
    }
    Bank result=out;
    for(size_t i=0;i<64;++i){
        auto it=seen.begin()+384*i;
        auto n=std::count(it,it+384,true);
        if(n==384){result[i]=tmp[i];any=true;}
        else if(n!=0)return false;
    }
    if(any)out=result;
    return any;
}
inline std::vector<Byte> exportDT1(const Bank& bank,int only=-1){
    std::vector<Byte> v;
    for(int p=0;p<64;++p)if(only<0 || p==only)
        for(int off=0;off<384;off+=128){
            int a=(only<0?bankBase+384*p:0)+off;
            v.insert(v.end(),{0xf0,0x41,0x10,0x3d,0x12,Byte(a>>14),Byte((a>>7)&127),Byte(a&127)});
            unsigned sum=(a>>14)+((a>>7)&127)+(a&127);
            for(int i=0;i<128;++i){auto b=bank[p][off+i];v.push_back(b);sum+=b;}
            v.push_back(Byte((-sum)&127));v.push_back(247);
        }
    return v;
}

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
    // Logical address and data lines in physical pin order, 8-bit PCM parts.
    template<size_t N> static unsigned perm(unsigned x,const int (&order)[N]){
        unsigned y=0;for(size_t i=0;i<N;++i)y|=((x>>order[i])&1u)<<i;return y;
    }
    bool add(const Byte* raw,size_t size){
        if(!raw || size!=1048576)return false;
        constexpr int ad[]={2,0,3,4,1,9,13,10,18,17,6,15,11,16,8,5,12,7,14,19};
        constexpr int db[]={2,0,4,5,7,6,3,1};
        std::vector<Byte> b(size);
        for(unsigned i=0;i<size;++i)b[perm(i,ad)]=Byte(perm(raw[i],db));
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
                acc+=delta*(1<<shift);
                acc=((acc+65536)&131071)-65536;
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

