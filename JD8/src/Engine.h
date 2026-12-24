// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Effects.h"
namespace j8 {
struct Engine {
    Waves waves;
    Patch patch=initial();
    std::array<Channel,16> channel{};
    std::array<Voice,24> voices{};
    Random rng;
    FX fx;
    float rate=44100;
    float bender=0,wheel=0,tuning=0;
    uint64_t sequence=0,samples=0;
    void prepare(float sr){
        rate=sr;fx.prepare(sr);reset();
    }
    void reset(){
        voices={};channel={};fx.clear();sequence=samples=0;rng={};
    }
    Voice& allocate(){
        for(auto& v:voices)if(!v.wave)return v;
        return *std::min_element(voices.begin(),voices.end(),[](auto& a,auto& b){
            return (a.off>=0)!=(b.off>=0)?a.off>=0:a.id<b.id;
        });
    }
    void on(int c,int key,float vel){
        auto& ch=channel[c];
        ++sequence;
        bool held=false;
        for(auto& v:voices)if(v.wave && v.ch==c && v.down)held=true;
        if(patch[28])for(auto& v:voices)if(v.ch==c && v.wave){
            if(held && patch[29] && v.down && key>=patch[17+2*v.k] && key<=patch[18+2*v.k]){
                int old=v.key;
                v.key=key;v.id=sequence;
                if(patch[30])v.glide+=old-key;
            }else v.wave=nullptr;
        }
        for(int k=0;k<4;++k){
            if(!(patch[33]&(1<<k)) || key<patch[17+k*2] || key>patch[18+k*2])continue;
            const Byte* t=patch.data()+96+k*72;
            if(t[14] || t[15] || t[16]>=108)continue;
            auto* w=waves.map[t[16]][key];
            if(!w)continue;
            bool reused=false;
            for(auto& v:voices)if(v.wave && v.id==sequence && v.k==k)reused=true;
            if(reused)continue;
            auto& v=allocate();v=Voice{};
            v.wave=w;v.vel=vel;v.key=key;v.k=k;v.ch=c;v.id=sequence;
            v.pe.y=v.pe.from=pitchLevel(t[30]);v.ae.isAmp=true;
            v.detune=rng.next()*12*std::pow(norm(t[19]),4.f);
            if(patch[30] && (!patch[31] || held) && ch.previous>=0)v.glide=float(ch.previous-key);
            for(int i=0;i<2;++i){
                auto& l=v.lfo[i];l.last=rng.next();l.next=rng.next();
                if(!t[7+6*i])l.phase=float(std::fmod(double(samples)*.045*std::exp2(.09*t[2+i*6])/rate,1.));
            }
        }
        ch.previous=key;
    }
    void up(Voice& v){
        v.down=false;
        if(!channel[v.ch].hold || !patch[97+v.k*72])v.release();
    }
    void off(int c,int key){
        uint64_t oldest=UINT64_MAX;
        for(auto& v:voices)if(v.wave && v.ch==c && v.down && v.key==key)oldest=std::min(oldest,v.id);
        for(auto& v:voices)if(v.wave && v.id==oldest)up(v);
    }
    void cc(int c,int number,int value){
        auto& ch=channel[c];
        float f=value/127.f;
        switch(number){
            case 1:ch.mod=f;break;
            case 7:ch.gain=f;break;
            case 10:ch.pan=f;break;
            case 11:ch.expression=f;break;
            case 64:ch.hold=value>=64;break;
            case 120:for(auto& v:voices)if(v.ch==c)v.wave=nullptr;fx.clear();break;
            case 121:ch=Channel{};break;
            case 123:for(auto& v:voices)if(v.wave && v.ch==c)up(v);break;
        }
        if(!ch.hold)for(auto& v:voices)if(v.wave && v.ch==c && !v.down)v.release();
    }
    void step(float& left,float& right){
        left=right=0;
        for(auto& v:voices)if(v.wave){
            auto ch=channel[v.ch];
            ch.tuning=tuning;
            ch.bend=limit(ch.bend+bender,-1,1);
            ch.mod=std::max(ch.mod,wheel);
            float a=v.tick(patch,ch,rate,rng)*.16f*norm(patch[16]);
            left+=a*std::min(1.f,2-2*ch.pan);right+=a*std::min(1.f,2*ch.pan);
        }
        fx.tick(left,right,patch);++samples;
    }
};
}
