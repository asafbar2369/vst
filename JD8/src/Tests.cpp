// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include <iostream>
#include <fstream>
#include <chrono>
using namespace j8;
std::vector<Byte> readAll(const std::string& path){
    std::ifstream f(path,std::ios::binary);
    return std::vector<Byte>(std::istreambuf_iterator<char>(f),{});
}
#define CHECK(e) do {if(!(e)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#e<<std::endl;return 1;}}while(0)
int main(int argc,char** argv){
    Bank bank{}; bank.fill(initial());
    Engine engine; auto& w=engine.waves;
    float x=0,y=0;
    engine.prepare(44100);engine.on(0,60,1);
    engine.step(x,y);CHECK(x==0 && y==0);
    if(argc>1){
        for(auto n:{"a.bin","b.bin","c.bin"}){
            auto raw=readAll(std::string(argv[1])+"/"+n);
            CHECK(w.add(raw.data(),raw.size()));
        }
        CHECK(w.ready() && w.storage.size()==659 && w.zones==669);
        auto syx=readAll(std::string(argv[1])+"/bank.syx");
        CHECK(importDT1(syx.data(),syx.size(),bank,0));
        CHECK(std::memcmp(bank[0].data(),"Millennium",10)==0);
        std::cout<<"PCM 659 samples, 669 regions, 108 x 128 keys. Factory DT1 OK\n";
    }else{
        auto test=std::make_unique<Region>();
        test->root=60;test->gain=1;test->loop=0;test->hz=44100;test->data={0,.5f,0,-.5f};
        for(auto& row:w.map)row.fill(test.get());w.storage.push_back(std::move(test));
    }
    auto bytes=exportDT1(bank);Bank b{};
    CHECK(importDT1(bytes.data(),bytes.size(),b,0) && b==bank);
    bytes[10]^=1;
    CHECK(!importDT1(bytes.data(),bytes.size(),b,0) && b==bank);
    CHECK(!importDT1(bytes.data(),9,b,0));
    CHECK(!importDT1(bytes.data(),0,b,0));
    for(int i=0;i<64;++i){
        auto one=exportDT1(bank,i);
        CHECK(importDT1(one.data(),one.size(),b,9) && b[9]==bank[i]);
    }
    engine.patch=initial();engine.patch[33]=15;
    for(int i=0;i<7;++i)engine.on(0,60+i,.8f);
    for(auto& v:engine.voices)CHECK(v.wave && v.key!=60);
    engine.cc(0,64,127);engine.off(0,66);
    for(auto& v:engine.voices)if(v.key==66)CHECK(!v.down && v.off<0);
    engine.cc(0,64,0);
    for(auto& v:engine.voices)if(v.key==66)CHECK(v.off>=0);
    engine.cc(0,120,0);
    for(auto& v:engine.voices)CHECK(!v.wave);
    std::cout<<"DT1, partial and invalid records, polyphony, sustain and panic OK\n";
    if(argc>1){
        engine.prepare(48000);
        int ok=0;
        for(int wave=0;wave<108;++wave){
            engine.reset();engine.patch=initial();engine.patch[112]=Byte(wave);
            engine.on(0,60,1);
            float peak=0;
            for(int j=0;j<24000;++j){engine.step(x,y);CHECK(std::isfinite(x+y));peak=std::max(peak,std::abs(x));}
            if(peak>1.e-7f)++ok;else std::cerr<<"Silent internal wave "<<wave+1<<std::endl;
        }
        std::cout<<ok<<" / 108 internal waves audible from INIT at C4"<<std::endl;
        CHECK(ok==108);
        for(int rate:{44100,48000,96000}){
            engine.prepare(float(rate));engine.patch=initial();
            engine.patch[112]=11;engine.on(0,69,1);
            double first=0,last=0;int crosses=0;float prev=0;
            for(int i=0;i<rate;++i){
                engine.step(x,y);
                if(i>rate/5 && prev<0 && x>=0){
                    last=i-x/(x-prev);if(!crosses)first=last;++crosses;
                }
                prev=x;
            }
            double freq=(crosses-1)*double(rate)/(last-first);
            std::cout<<rate<<" Hz, Syn Sine A4 "<<freq<<" Hz\n";
            CHECK(std::abs(freq-440)<.2);
        }
        engine.prepare(48000);engine.patch=initial();engine.patch[112]=11;
        engine.patch[26]=12;engine.channel[0].bend=1;engine.on(0,69,1);
        int n=0;
        for(int j=0;j<48000;++j){
            float prev=x;engine.step(x,y);
            if(j>=24000 && prev<0 && x>=0)++n;
        }
        CHECK(std::abs(n-440)<=1);
        std::cout<<"Pitch bend test "<<2*n<<" Hz over half a second\n";
    }
    engine.prepare(48000);
    auto start=std::chrono::steady_clock::now();
    double aggregate=0;int sounding=0;
    for(int i=0;i<64;++i){
        engine.reset();engine.patch=bank[i];
        engine.on(0,60,.85f);double energy=0;
        for(int j=0;j<48000;++j){
            if(j==36000)engine.off(0,60);
            engine.step(x,y);
            CHECK(std::isfinite(x) && std::isfinite(y));
            energy+=x*x+y*y;
        }
        if(energy>1.e-8)++sounding;else std::cerr<<"Silent "<<i<<"\n";
        aggregate+=energy;
    }
    std::cout<<"Audible patches "<<sounding<<" / 64, sum of squares "<<aggregate<<", elapsed "
             <<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<" s\n";
    CHECK(sounding==64);
    // v0.2 baseline includes the EP-style PCM kernel and calibrated TVF and FX returns.
    if(argc>1) CHECK(std::abs(aggregate-5415.72)<3.0);
    for(auto pt:std::array<std::pair<int,float>,6>{{{0,.0001f},{49,.005f},{59,.010f},{89,.040f},{105,.2f},{125,.6f}}})
        CHECK(std::abs(FX::tapTime(pt.first)-pt.second)<1.e-6f);
    engine.reset();engine.patch=initial();engine.patch[59]=100;
    engine.on(0,60,.9f);
    for(int i=0;i<1000;++i){engine.step(x,y);CHECK(x==0 && y==0);}
    for(int i=0;i<24;++i){
        engine.reset();engine.patch=initial();engine.patch[50]=Byte(i);engine.patch[51]=Byte(i%6);
        std::fill_n(engine.patch.begin()+52,7,1);engine.patch[59]=50;
        engine.patch[89]=Byte(i%10);
        engine.on(0,60,1);
        for(int j=0;j<10000;++j){engine.step(x,y);CHECK(std::isfinite(x+y));}
    }
    for(int k=0;k<3;++k){
        engine.prepare(k==0?44100.f:k==1?48000.f:96000.f);
        engine.patch=initial();
        engine.patch[33]=15;
        for(int a=0;a<4;++a)engine.patch[112+72*a]=11;
        for(int v=0;v<6;++v)engine.on(0,58+v,.8f);
        auto t0=std::chrono::steady_clock::now();
        float peak=0;
        for(int j=0;j<48000;++j){engine.step(x,y);CHECK(std::isfinite(x+y));peak=std::max(peak,std::abs(x));}
        CHECK(peak>0);
        std::cout<<"24 partials at "<<engine.rate<<" Hz, 48000 frames in "
                 <<std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()<<" s\n";
    }
    std::cout<<"PASS\n";
}
