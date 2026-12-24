// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Effects.h"
namespace j8 {
constexpr int specialPart=5,localChannel=16;
struct Engine {
    Waves waves;
    Patch patch=initial();
    // Multi mode, manual section II: five Parts with a patch each, and the Special Part.
    struct Multi {
        bool on=false;
        int current=0;
        std::array<Patch,5> patch{};
        Special special=initialSpecial();
        std::array<Byte,partBytes> parts{};
    } multi;
    std::array<Byte,systemBytes> system{50,5,5,5,1,1,1};
    // The local keyboard and lever have a channel of their own, for the current Part.
    std::array<Channel,17> channel{};
    std::array<Voice,24> voices{};
    // Keys held on each channel, in order, with their velocity. Solo returns to the latest.
    struct Keys {std::array<uint32_t,128> order{};std::array<float,128> velocity{};} keys[17];
    uint32_t pressed=0;
    Random rng;
    FX fx;
    Band partBand[5][3],specialBand[2][3],sendBand[3][3];
    int refresh=0;
    float rate=44100;
    float bender=0,wheel=0,tuning=0;
    uint64_t sequence=0,samples=0;
    void prepare(float sr){
        rate=sr;fx.prepare(sr);reset();
    }
    void reset(){
        voices={};channel={};fx.clear();sequence=samples=0;rng={};
        for(auto& k:keys)k=Keys{};
        for(auto& row:partBand)for(auto& b:row)b=Band{};
        for(auto& row:specialBand)for(auto& b:row)b=Band{};
        for(auto& row:sendBand)for(auto& b:row)b=Band{};
        pressed=0;refresh=0;
    }
    const Patch& patchOf(int part) const{return part<0?patch:multi.patch[std::min(part,4)];}
    Source source(const Voice& v) const{
        if(v.part==specialPart){
            const Byte* s=multi.special.data();
            return {s+keyAt(v.k)+keyHead,s+7,0,true};
        }
        const Patch& p=patchOf(v.part);
        return {p.data()+firstTone+stride*v.k,p.data()+25,p[32],(p[33]&(1<<v.k))!=0};
    }
    bool listens(int part,int c) const{
        if(!multi.on)return part<0;
        if(part<0)return false;
        if(c==localChannel)return part==multi.current;
        return multi.parts[part==specialPart?31:6*part+2]==c;
    }
    template<class F> void eachPart(int c,F f){for(int part=-1;part<=specialPart;++part)if(listens(part,c))f(part);}
    Voice& allocate(){
        for(auto& v:voices)if(!v.wave)return v;
        return *std::min_element(voices.begin(),voices.end(),[](auto& a,auto& b){
            return (a.off>=0)!=(b.off>=0)?a.off>=0:a.id<b.id;
        });
    }
    Voice& begin(const Byte* t,const Region* w,int part,int c,int key,int k,float vel){
        auto& v=allocate();v=Voice{};
        v.wave=w;v.vel=vel;v.key=key;v.k=k;v.ch=c;v.part=part;v.id=sequence;
        v.pe.y=v.pe.from=pitchLevel(t[30]);v.ae.isAmp=true;
        v.detune=rng.next()*12*std::pow(norm(t[19]),4.f);
        return v;
    }
    void start(Voice& v,const Byte* t){
        for(int i=0;i<2;++i){
            auto& l=v.lfo[i];l.last=rng.next();l.next=rng.next();
            if(!t[7+6*i])l.phase=float(std::fmod(double(samples)*lfoHz(t[2+i*6])/rate,1.));
        }
    }
    void play(int part,int c,int key,float vel){
        auto& ch=channel[c];
        const Patch& p=patchOf(part);
        ++sequence;
        bool held=false;
        for(auto& v:voices)if(v.wave && v.ch==c && v.part==part && v.down)held=true;
        if(p[28])for(auto& v:voices)if(v.ch==c && v.part==part && v.wave){
            if(held && p[29] && v.down && key>=p[17+2*v.k] && key<=p[18+2*v.k]){
                int old=v.key;
                v.key=key;v.id=sequence;
                if(p[30])v.glide+=old-key;
            }else v.wave=nullptr;
        }
        for(int k=0;k<4;++k){
            if(!(p[33]&(1<<k)) || key<p[17+k*2] || key>p[18+k*2])continue;
            const Byte* t=p.data()+firstTone+k*stride;
            if(t[14] || t[15] || t[16]>=108)continue;
            auto* w=waves.map[t[16]][key];
            if(!w)continue;
            bool reused=false;
            for(auto& v:voices)if(v.wave && v.id==sequence && v.k==k)reused=true;
            if(reused)continue;
            auto& v=begin(t,w,part,c,key,k,vel);
            if(p[30] && (!p[31] || held) && ch.previous>=0)v.glide=float(ch.previous-key);
            start(v,t);
        }
    }
    // One Tone for each key from C2 to C7, last-note priority within a mute group (II-17).
    void drum(int c,int key,float vel){
        if(key<36 || key>96)return;
        const int k=key-36;
        const Byte* b=multi.special.data()+keyAt(k);
        const Byte* t=b+keyHead;
        ++sequence;
        if(b[10])for(auto& v:voices)
            if(v.wave && v.part==specialPart && multi.special[keyAt(v.k)+10]==b[10])v.cutting=true;
        if(t[14] || t[15] || t[16]>=108)return;
        auto* w=waves.map[t[16]][key];
        if(!w)return;
        auto& v=begin(t,w,specialPart,c,key,k,vel);
        v.through=v.pe.through=v.fe.through=v.ae.through=b[11]!=0;
        start(v,t);
    }
    void on(int c,int key,float vel){
        keys[c].order[key]=++pressed;keys[c].velocity[key]=vel;
        eachPart(c,[&](int part){if(part==specialPart)drum(c,key,vel);else play(part,c,key,vel);});
        channel[c].previous=key;
    }
    void up(Voice& v){
        v.down=false;
        if(!channel[v.ch].hold || !source(v).tone[1])v.release();
    }
    // The manual, V-53: in solo the release velocity becomes the velocity of the key returned to.
    void off(int c,int key,float velocity=0){
        auto& held=keys[c];
        held.order[key]=0;
        int next=-1;
        for(int k=0;k<128;++k)if(held.order[k] && (next<0 || held.order[k]>held.order[next]))next=k;
        // Every part, not only those listening now: the current Part or a channel may have changed.
        for(int part=-1;part<=specialPart;++part)[&]{
            uint64_t oldest=UINT64_MAX;
            for(auto& v:voices)if(v.wave && v.ch==c && v.part==part && v.down && v.key==key)oldest=std::min(oldest,v.id);
            if(oldest==UINT64_MAX)return;
            if(part!=specialPart && patchOf(part)[28] && next>=0){
                play(part,c,next,velocity>0?velocity:held.velocity[next]);
                for(auto& v:voices)if(v.wave && v.ch==c && v.part==part && v.key==key && v.down)up(v);
                return;
            }
            for(auto& v:voices)if(v.wave && v.id==oldest)up(v);
        }();
        if(next>=0)channel[c].previous=next;
    }
    void silence(int part){for(auto& v:voices)if(v.part==part)v.wave=nullptr;}
    void releaseAll(int c){
        keys[c]=Keys{};
        for(auto& v:voices)if(v.wave && v.ch==c && v.down)up(v);
    }
    // Pan is left out on purpose: a Single mode JD-800 ignores it (V-53), and Multi mode has it
    // as a Part setting, which the driver writes.
    void cc(int c,int number,int value){
        auto& ch=channel[c];
        float f=value/127.f;
        switch(number){
            case 1:ch.mod=f;break;
            case 7:ch.gain=multi.on?1:f;break;
            case 11:ch.expression=f;break;
            case 64:ch.hold=value>=64;break;
            case 120:keys[c]=Keys{};for(auto& v:voices)if(v.ch==c)v.wave=nullptr;fx.clear();break;
            case 121:ch=Channel{};break;
            case 123:case 124:case 125:case 126:case 127:releaseAll(c);break;
        }
        if(!ch.hold)for(auto& v:voices)if(v.wave && v.ch==c && !v.down)v.release();
    }
    float voice(Voice& v){
        auto ch=channel[v.ch];
        ch.tuning=tuning;
        if(!multi.on || v.part==multi.current){
            ch.bend=limit(ch.bend+bender,-1,1);
            ch.mod=std::max(ch.mod,wheel);
        }
        return v.tick(source(v),ch,rate,rng)*.26f;
    }
    // direct: the DIRECT OUT pair, if something is plugged into it.
    void step(float& left,float& right,float* direct=nullptr){
        left=right=0;
        if(direct)direct[0]=direct[1]=0;
        if(multi.on)mix(left,right,direct);
        else{
            for(auto& v:voices)if(v.wave)left+=voice(v)*square(norm(patch[16]));
            right=left;
            fx.tick(left,right,patch,system.data()+4);
        }
        fx.mixOut(left,right,system.data()+1);
        ++samples;
    }
    void mix(float& left,float& right,float* direct){
        if(refresh--<=0){
            refresh=63;
            for(int i=0;i<5;++i)equalizer(partBand[i],multi.patch[i].data()+35,rate);
            for(auto& b:specialBand)equalizer(b,multi.special.data(),rate);
            for(auto& b:sendBand)equalizer(b,multi.special.data(),rate);
            std::copy_n(system.data()+7,18,shared.data()+77);
        }
        const Byte* set=multi.parts.data();
        float synth[5]{},drums[2]{},feed[3]{},send[3]{};
        auto balance=[](float x,int pan,float& l,float& r){
            const float p=pan/60.f;l+=x*std::min(1.f,2-2*p);r+=x*std::min(1.f,2*p);
        };
        for(auto& v:voices)if(v.wave){
            float x=voice(v);
            if(v.part!=specialPart){if(v.part>=0)synth[v.part]+=x;continue;}
            if(v.cutting){v.cut-=1/(.003f*rate);if(v.cut<=0){v.wave=nullptr;continue;}x*=v.cut;}
            const Byte* k=multi.special.data()+keyAt(v.k);
            balance(x,k[12],drums[0],drums[1]);
            if(k[13] && !set[32])feed[k[13]-1]+=x*FX::level(k[14]);
        }
        auto out=[&](float l,float r,bool dir){
            // Without a plug in DIRECT OUT the sound leaves through MIX OUT, still without effects (II-11).
            if(dir && direct){direct[0]+=l;direct[1]+=r;}else{left+=l;right+=r;}
        };
        for(int i=0;i<5;++i){
            const Byte* part=set+6*i;
            float x=synth[i]*square(norm(multi.patch[i][16]))*norm(part[0]);
            for(auto& b:partBand[i])x=b.run(x);
            float l=0,r=0;balance(x,part[1],l,r);out(l,r,part[3]!=0);
            if(part[4] && !part[3])send[part[4]-1]+=x*FX::level(part[5]);
        }
        const float level=norm(set[30]);
        for(int side=0;side<2;++side)for(auto& b:specialBand[side])drums[side]=b.run(drums[side]);
        out(drums[0]*level,drums[1]*level,set[32]!=0);
        for(int i=0;i<3;++i){
            for(auto& b:sendBand[i])feed[i]=b.run(feed[i]);
            send[i]+=feed[i]*level;
        }
        float l,r;fx.shared(send,shared,system.data()+4,l,r);
        left=limit(left+l,-1,1);right=limit(right+r,-1,1);
    }
    Patch shared=initial();
};
}
