// SPDX-License-Identifier: AGPL-3.0-only
#include "Output.h"
#include "JackBoard.h"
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
        auto coefficients=readAll(std::string(argv[1])+"/fx.bin");
        CHECK(!engine.fx.load(coefficients.data(),100));
        CHECK(engine.fx.load(coefficients.data(),coefficients.size()));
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
    // v0.5 baseline: new envelope and LFO laws, so the value moved from 3892.61 on purpose.
    if(argc>1) CHECK(std::abs(aggregate-3596.86)<3.0);
    // Envelope and LFO rules from the owner's manual; page numbers are in Voice.h.
    {
        CHECK(pitchLevel(50)==0 && std::abs(pitchLevel(100)-12)<1.e-4f && std::abs(pitchLevel(0)+36)<1.e-4f);
        for(int i=1;i<=100;++i)CHECK(pitchLevel(i)>=pitchLevel(i-1) && lfoHz(i)>=lfoHz(i-1));
        CHECK(std::abs(unitSeconds(1021)-40.6f)<.1f && unitSeconds(0)==0);
        // Frames until the attack ends, for a time sensitivity, a key follow setting, a key and a velocity.
        auto attack=[](int sense,int follow,float key,float velocity){
            Byte p[10]={50,Byte(sense),Byte(follow),50,100,50,50,50,50,50};
            Envelope e;int n=0;while(e.stage==0 && n<4000000){e.step(p,44100,key,velocity);++n;}return n;};
        const int plain=attack(50,10,0,1);
        CHECK(attack(100,10,0,0)==plain && attack(100,10,0,1)<plain && attack(0,10,0,1)>plain && attack(50,20,48,1)==plain);
        auto lfo=[](int delay,int fade,int offset,float age,float off,int frames,bool plainOnly=false){
            Byte p[6]={74,Byte(delay),Byte(fade+50),0,Byte(offset),1};Lfo l;Random n;float y=0;
            for(int i=0;i<frames;++i)y=l.step(p,44100,age,off,n);return plainOnly?l.plain:y;};
        const int quarter=int(44100/lfoHz(74)/4);
        CHECK(std::abs(lfo(0,0,1,1,-1,1))<.01f && lfo(0,0,1,1,-1,quarter)>.99f);          // starts at the centre, rises
        CHECK(lfo(80,30,1,0,-1,quarter)==0 && lfo(80,-30,1,0,-1,quarter)>.99f);          // during the delay
        CHECK(lfo(80,-30,1,1000,-1,quarter)==0 && lfo(80,30,1,1000,-1,quarter)>.99f);    // after the fade
        CHECK(lfo(101,0,1,5,-1,quarter)==0 && lfo(101,0,1,5,0,quarter)>.99f && lfo(101,-30,1,5,-1,quarter)>.99f);
        CHECK(lfo(0,0,0,1,-1,quarter)>1.98f && lfo(0,0,0,1,-1,quarter,true)<1.001f);     // offset, but not for the TVA
        std::cout<<"Envelope and LFO rules OK\n";
    }
    for(auto pt:std::array<std::pair<int,float>,6>{{{0,.0001f},{49,.005f},{59,.010f},{89,.040f},{105,.2f},{125,.6f}}})
        CHECK(std::abs(FX::tapTime(pt.first)-pt.second)<1.e-6f);
    // Velocity curves: rising, 1 stays 1, 127 stays 127.
    for(int curve=0;curve<4;++curve){
        CHECK(velocityCurve(1/127.f,curve)<1.e-6f && std::abs(velocityCurve(1,curve)-1)<1.e-6f);
        for(int i=2;i<=127;++i)CHECK(velocityCurve(i/127.f,curve)>=velocityCurve((i-1)/127.f,curve));
    }
    CHECK(velocityCurve(40/127.f,0)<.01f && velocityCurve(112/127.f,1)==1);
    // Level measurements of the Roland Cloud plug-in: times in ms, and 10 ms is their resolution.
    // Release: time to 6, 20 and 40 dB below the level just before note off, from the curves averaged
    // over 90 ms. The measured notes had decayed to envelope position 97 by then.
    {
        auto gain=[](const Envelope& e){return 20*std::log10(std::max(1.e-9f,table(measured::amplitude,e.y)));};
        auto time=[&](bool release,int value,float level){
            Byte e[]{50,50,10,Byte(release?0:value),100,0,100,0,Byte(release?97:100),Byte(value)};
            Envelope a;a.isAmp=true;
            if(release){for(int i=0;i<200;++i)a.step(e,1000,0,1);a.release();}
            const float from=release?gain(a):0;
            int ms=0;for(;ms<60000;++ms){a.step(e,1000,0,1);if(release?gain(a)<=from+level:gain(a)>=level)break;}
            return float(ms);
        };
        float worst=0;
        const auto near=[&](float ours,float ref){const float d=std::max(0.f,std::abs(ours-ref)-15)/ref;worst=std::max(worst,d);};
        static constexpr int release[][4]={{75,398,1290,2724},{85,923,3015,6361},{90,1422,4642,9795},{95,2182,7149,15054},{98,2860,9323,19663},{100,3410,11105,23453}};
        for(auto& r:release){near(time(true,r[0],-6),r[1]);near(time(true,r[0],-20),r[2]);near(time(true,r[0],-40),r[3]);}
        static constexpr int attack[][3]={{75,150,540},{85,330,1220},{90,540,1900},{95,800,2950},{98,1040,3760},{100,1220,4360}};
        for(auto& r:attack){near(time(false,r[0],-20),r[1]);near(time(false,r[0],-6),r[2]);}
        std::cout<<"Measured TVA times, worst error "<<100*worst<<"%\n";CHECK(worst<.1f);
        // Corner of the TVF at resonance 0 for cutoff 40, 60 and 80.
        static constexpr float corner[][2]={{40,144},{60,648},{80,2867}};
        for(auto& c:corner)CHECK(std::abs(Filter::cutoff(Filter::octaves*.01f*c[0])*44100/(2*pi)/c[1]-1)<.05f);
    }
    // TVF: open and undamped it is a wire, LPF passes DC, HPF blocks it, no setting blows up.
    {
        Filter wire;float worst=0,in=0;Random noise;
        for(int i=0;i<4000;++i){const float previous=in;in=.5f*noise.next();
            worst=std::max(worst,std::abs(wire.run(in,std::min(Filter::ceiling(1),Filter::cutoff(Filter::octaves)),Filter::damping(0),2)-(i?previous:0)));}
        std::cout<<"Open TVF error "<<worst<<"\n";CHECK(worst<1.e-5f);
        int settled=0;
        for(int res:{0,50,100})for(int cut=0;cut<=100;cut+=10){
            Filter lp,hp;float a=0,b=0;
            const float d=Filter::damping(res),f=std::min(Filter::ceiling(d),Filter::cutoff(Filter::octaves*.01f*cut));
            float peak=0;const int n=2000000;
            for(int i=0;i<n;++i){a=lp.run(.2f,f,d,2);b=hp.run(.2f,f,d,0);peak=std::max({peak,std::abs(a),std::abs(b)});}
            // A resonant step response stays below 2.5 times the step at every setting. Low cutoff at extreme resonance rings for
            // longer than this run, so only the bound applies there.
            CHECK(peak<.51f);
            if(n*f*d<24)continue;
            ++settled;
            CHECK(std::abs(a-.2f)<1.e-3f && std::abs(b)<1.e-3f);
        }
        std::cout<<"TVF bounded at 33 settings, DC exact at "<<settled<<"\n";CHECK(settled>=26);
    }
    // Rate converter: level and pitch kept, images and aliases far down, silent wire at 44.1 kHz.
    if(argc>1)for(double host:{44100.,48000.,88200.,96000.}){
        Output o;o.prepare(host);engine.prepare(44100);engine.patch=initial();engine.patch[112]=11;engine.on(0,69,1);
        CHECK((host==44100)==(o.latency(host)==0));
        double first=0,last=0,energy=0;int crosses=0;float prev=0;
        for(int i=0;i<int(host);++i){
            o.tick(engine,x,y);energy+=x*x;
            if(i>host/5 && prev<0 && x>=0){last=i-x/(x-prev);if(!crosses)first=last;++crosses;}
            prev=x;
        }
        std::cout<<"Host "<<host<<" Hz: "<<(crosses-1)*host/(last-first)<<" Hz, mean square "<<energy/host<<"\n";
        CHECK(std::abs((crosses-1)*host/(last-first)-440)<.2);
        static double level=0;if(host==44100)level=energy/host;
        CHECK(std::abs(energy/host/level-1)<.01);
    }
    engine.prepare(44100);
    // Panel scales confirmed by the firmware tables.
    CHECK(FX::manual(0)==50 && FX::manual(48)==980 && FX::manual(49)==1000 && FX::manual(99)==15000);
    CHECK(FX::level(0)==0 && FX::level(100)==1 && std::abs(FX::level(50)-.4142f)<1.e-4f);
    engine.prepare(44100);
    CHECK(engine.fx.damping(16)==0);
    for(int high=0;high<2;++high)for(int g=-15;g<=15;++g){
        Band f;f.shelf(high?4186.f:233.f,float(g),44100,high);
        float dc=(f.b0+f.b1)/(1+f.a1),top=(f.b0-f.b1)/(1-f.a1);
        CHECK(std::abs(20*std::log10(high?top:dc)-g)<.01f && std::abs((high?dc:top)-1)<1.e-3f);
    }
    // All ten reverb types: audible, stereo, finite and decaying.
    for(int type=0;type<10;++type){
        FX& f=engine.fx;f.prepare(48000);
        Patch p=initial();std::fill_n(p.begin()+52,7,Byte(0));
        p[51]=5;p[56]=1;p[59]=100;p[89]=Byte(type);p[93]=9;p[94]=100;p[91]=0;p[92]=16;
        double first=0,late=0,side=0;
        for(int i=0;i<48000*8;++i){
            float l=i==0?1.f:0.f,r=l;f.tick(l,r,p);CHECK(std::isfinite(l+r));
            if(i<48000){first+=l*l+r*r;side+=(l-r)*(l-r);}
            else if(i>=48000*7)late+=l*l+r*r;
        }
        CHECK(first>1.e-4);CHECK(side>first*.05);CHECK(late<first*1.e-6);
    }
    engine.prepare(48000);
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
    // JD-800 only: a negative TVF depth turns the wave over, the offset keeps its direction.
    {
        Lfo l;Random n;Byte p[6]={74,0,50,0,0,1};
        l.step(p,44100,1,-1,n);
        CHECK(l.shift==1 && std::abs(l.filter(.5f)-.5f*(l.plain+1))<1.e-6f && std::abs(l.filter(-.5f)-.5f*(1-l.plain))<1.e-6f);
        p[4]=2;l.step(p,44100,1,-1,n);
        CHECK(l.shift==-1 && std::abs(l.filter(-.5f)-.5f*(-1-l.plain))<1.e-6f);
        p[4]=1;l.step(p,44100,1,-1,n);
        CHECK(l.shift==0 && l.filter(-.5f)==-.5f*l.plain);
        std::cout<<"LFO offset with a negative TVF depth OK\n";
    }
    // The whole memory as DT1, and a Multi patch, which has no effect block.
    {
        Memory m;m.bank=bank;m.system={50,5,6,4,1,0,1};m.parts[0]=77;m.parts[31]=9;m.special[keyAt(3)+10]=2;
        auto all=exportMemory(m);Memory back;
        CHECK(importMemory(all.data(),all.size(),back,0)==15 && back.bank==m.bank && back.special==m.special && back.system==m.system && back.parts==m.parts);
        std::vector<Byte> cut;appendDT1(cut,specialBase,m.special.data(),specialBytes-1);
        CHECK(!importMemory(cut.data(),cut.size(),back,0));
        std::vector<Byte> one(bank[1].begin(),bank[1].begin()+50),out;
        one.insert(one.end(),bank[1].begin()+firstTone,bank[1].end());
        appendDT1(out,multiBase+2*multiPatch,one.data(),multiPatch);
        CHECK(importMemory(out.data(),out.size(),back,7)==loadedPatches);
        CHECK(std::equal(back.bank[7].begin()+50,back.bank[7].begin()+96,bank[7].begin()+50) && std::equal(back.bank[7].begin()+96,back.bank[7].end(),bank[1].begin()+96));
        for(int a=0;a<specialBytes;++a)CHECK(initialSpecial()[a]<=specialMaximum(a));
        std::cout<<"Full memory DT1 OK\n";
    }
    // Multi mode, Special Part, solo return.
    {
        engine.prepare(44100);
        auto& m=engine.multi;
        auto parts=[&]{
            m.parts={};
            for(int i=0;i<5;++i){m.parts[6*i]=100;m.parts[6*i+1]=30;m.parts[6*i+2]=Byte(i);}
            m.parts[30]=100;m.parts[31]=9;
        };
        auto fresh=[&]{engine.reset();m.on=true;m.current=0;m.patch.fill(initial());m.special=initialSpecial();parts();
            engine.system={50,5,5,5,1,1,1};std::copy_n(initial().data()+77,18,engine.system.data()+7);};
        auto count=[&](int part){int n=0;for(auto& v:engine.voices)n+=v.wave && v.part==part;return n;};
        auto level=[&](int frames,float* direct=nullptr){
            std::array<double,4> e{};float a,b,d[2]{};
            for(int i=0;i<frames;++i){engine.step(a,b,direct?d:nullptr);e[0]+=a*a;e[1]+=b*b;e[2]+=d[0]*d[0];e[3]+=d[1]*d[1];}
            return e;};
        fresh();engine.on(2,60,1);CHECK(count(2)==1 && count(0)==0);
        engine.on(7,60,1);CHECK(count(2)==1);
        engine.on(localChannel,64,1);CHECK(count(0)==1);                 // the keyboard plays the current Part
        m.current=1;engine.off(localChannel,64);                         // and lets go of what it started
        for(auto& v:engine.voices)if(v.part==0)CHECK(!v.down);
        fresh();m.parts[1]=0;engine.on(0,60,1);auto e=level(4000);CHECK(e[0]>0 && e[1]==0);
        fresh();m.parts[1]=60;engine.on(0,60,1);e=level(4000);CHECK(e[1]>0 && e[0]==0);
        fresh();m.parts[0]=0;engine.on(0,60,1);e=level(4000);CHECK(e[0]==0);
        float plug=0;
        fresh();m.parts[3]=1;m.parts[4]=1;m.parts[5]=100;engine.on(0,60,1);e=level(9000,&plug);CHECK(e[0]==0 && e[2]>0 && e[3]>0);
        fresh();m.parts[3]=1;engine.on(0,60,1);e=level(4000);CHECK(e[0]>0);     // nothing plugged in
        if(argc>1)for(int mode=1;mode<4;++mode){
            // A send, and nothing left of it once its master switches are off.
            auto wet=[&](bool on){
                fresh();m.parts[4]=Byte(mode);m.parts[5]=100;engine.system[24]=80;engine.system[8]=80;engine.system[18]=80;
                if(!on)engine.system[4]=engine.system[5]=engine.system[6]=0;
                engine.on(0,60,1);return level(20000)[0];};
            const double dry=wet(false),with=wet(true);
            fresh();engine.on(0,60,1);CHECK(dry==level(20000)[0] && std::abs(with-dry)>dry*1.e-4);
        }
        // Special Part: one Tone for each key C2 to C7, mute groups, NO SUSTAIN.
        fresh();engine.on(9,35,1);engine.on(9,97,1);CHECK(count(5)==0);
        engine.on(9,40,1);CHECK(count(5)==1 && engine.voices[0].k==4);
        fresh();for(int k:{6,8})m.special[keyAt(k)+10]=1;
        engine.on(9,42,1);engine.on(9,44,1);engine.on(9,45,1);CHECK(count(5)==3);
        level(int(.004*44100));CHECK(count(5)==2);
        for(auto& v:engine.voices)if(v.wave)CHECK(v.k!=6);
        fresh();
        Byte* tone=m.special.data()+keyAt(4)+keyHead;
        tone[65]=20;tone[66]=100;tone[67]=20;tone[68]=100;tone[69]=20;tone[70]=30;tone[71]=20;
        engine.on(9,40,1);level(44100);CHECK(count(5)==1);               // SUSTAIN holds
        fresh();tone[65]=20;tone[66]=100;tone[67]=20;tone[68]=100;tone[69]=20;tone[70]=30;m.special[keyAt(4)+11]=1;
        engine.on(9,40,1);level(2*44100);CHECK(count(5)==0);             // NO SUSTAIN ends by itself
        fresh();m.special[keyAt(4)+12]=0;engine.on(9,40,1);e=level(4000);CHECK(e[0]>0 && e[1]==0);
        fresh();m.parts[2]=16;m.current=1;engine.on(0,60,1);CHECK(count(0)==0);
        fresh();for(int i=0;i<30;++i)engine.on(i%5,40+i,1);
        int n=0;for(auto& v:engine.voices)n+=v.wave!=nullptr;CHECK(n==24);
        // Solo: back to the last key still held.
        m.on=false;engine.reset();engine.patch=initial();engine.patch[28]=1;
        engine.on(0,60,.5f);engine.on(0,64,1);engine.on(0,67,1);
        auto sounding=[&]{int key=-1;for(auto& v:engine.voices)if(v.wave && v.down)key=v.key;return key;};
        CHECK(sounding()==67);engine.off(0,67);CHECK(sounding()==64);
        engine.off(0,60);CHECK(sounding()==64);engine.off(0,64);CHECK(sounding()==-1);
        std::cout<<"Multi mode, Special Part, sends, Direct out, mute groups and solo return OK\n";
    }
    // MIX OUT filter: a wire at 0, five steps of 1 dB each way.
    {
        auto gain=[&](Byte treble,Byte mid,Byte bass,float hz){
            FX fx;fx.prepare(44100);const Byte t[]={treble,mid,bass};double in=0,out=0;
            for(int i=0;i<88200;++i){float l=std::sin(6.2831853f*hz*i/44100.f),r=l;const float x=l;fx.mixOut(l,r,t);
                if(i>44100){in+=x*x;out+=l*l;}}
            return 10*std::log10(out/in);};
        CHECK(gain(5,5,5,1000)==0);
        CHECK(std::abs(gain(5,5,10,30)-5)<.1 && std::abs(gain(5,10,5,1000)-5)<.1 && std::abs(gain(0,5,5,16000)+5)<.4);
        std::cout<<"MIX OUT filter OK\n";
    }
    // Jack board: the filters follow the circuit, and the equations agree with the SPICE run of 0.5.9.
    {
        auto rel=[](JackBoard::Path p,double hz){return 20*std::log10(std::abs(JackBoard::analog(p,hz))/std::abs(JackBoard::analog(p,1000.)));};
        CHECK(std::abs(rel(JackBoard::mixOut,20)-5.284)<.03 && std::abs(rel(JackBoard::mixOut,20000)-.665)<.03);
        CHECK(std::abs(rel(JackBoard::directOut,20000)-3.277)<.03);
        for(double sr:{44100.,48000.,96000.,192000.})for(auto path:{JackBoard::mixOut,JackBoard::directOut}){
            JackBoardFilter f;f.prepare(sr,path);
            const double one=std::abs(JackBoard::response(path,1000,JackBoardFilter::defaultWindow));
            double worst=0;
            for(double hz=10;hz<20000 && hz<sr*.45;hz*=1.2)worst=std::max(worst,std::abs(20*std::log10(std::abs(f.response(hz))*one/std::abs(JackBoard::response(path,hz,JackBoardFilter::defaultWindow)))));
            std::cout<<"Jack board "<<sr<<" Hz worst error "<<worst<<" dB, latency "<<f.latency()<<"\n";CHECK(worst<.05);
        }
    }
    std::cout<<"PASS\n";
}
