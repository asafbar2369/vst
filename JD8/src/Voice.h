// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Memory.h"
#include "Curves.h"
#include "pcmInterpolation.h"

namespace j8 {
constexpr float pi=3.14159265f;
inline float limit(float x,float a,float b){return std::clamp(x,a,b);}
inline float sec(float v){return .001f*std::expm1(std::min(100.f,v)*.1031f);}
inline float norm(int v){return limit(v*.01f,0,1);}
inline float bipolar(int v){return limit((v-50)*.02f,-1,1);}
// Envelope, LFO delay and LFO fade times. Panel value to 10-bit unit is the Roland Cloud table.
// Unit to seconds is an estimate: exponential, 30 s at the top (manual I-49, I-65, I-80), with
// the steepness that best followed the decays in Roland's factory preset recordings.
inline float unitSeconds(int unit){
    static const auto table=[]{std::array<float,1024> t{};for(int i=0;i<1024;++i)t[i]=30*std::expm1(6.5f*i/1021)/std::expm1(6.5f);return t;}();
    return table[std::clamp(unit,0,1023)];
}
// Six LFO rates measured in those recordings lie within 2% of this law over the same table.
inline float lfoHz(int rate){
    static const auto table=[]{std::array<float,101> t{};for(int i=0;i<101;++i)t[i]=std::exp2(curve::LFORates[i]/80.f)/83.3f;return t;}();
    return table[std::clamp(rate,0,100)];
}
// Manual I-48: +50 is one octave up, -50 is three octaves down and only the last steps are steep.
inline float pitchLevel(int n){
    if(n<4)return -12-6.f*(4-n);
    const int d=std::min(50,std::abs(n-50));
    return std::copysign(12*curve::PitchEnvLevels[d]/511.f,float(n-50));
}
// The four VELOCITY CURVE graphs of the JD-800 owner's manual, page I-17, digitised from
// the printed page (about 3% reading error). Input and output run from 1 to 127.
inline float velocityCurve(float velocity,int curve){
    static constexpr float x[]={1,16,32,48,64,72,80,88,96,100,105,112,120,127};
    static constexpr float y[4][14]={
        {1,1,1,1,2,6,19,56,105,120,127,127,127,127},
        {1,8,15,25,40,50,62,78,97,105,115,127,127,127},
        {1,3,10,17,27,33,40,49,60,66,74,87,108,127},
        {1,1,1,2,6,9,12,17,23,28,35,53,88,127}};
    const auto& c=y[std::clamp(curve,0,3)];
    const float v=limit(velocity*127,1,127);
    int i=1;while(i<13 && v>x[i])++i;
    return (c[i-1]+(c[i]-c[i-1])*(v-x[i-1])/(x[i]-x[i-1])-1)/126;
}
struct Random {
    uint32_t state=51779;
    float next(){state=1664525u*state+1013904223u;return float(state>>8)/8388608.f-1;}
};
struct Envelope {
    float y=0,from=0,frac=0;
    int stage=0;
    void release(){if(stage<4){stage=4;from=y;frac=0;}}
    float step(const Byte* e,float rate,float key,float velocity,bool pitch=false){
        if(stage==5)return y;
        if(stage==3){
            if(!through)return y=pitch?0:norm(e[8]);
            y=from=pitch?0:norm(e[8]);frac=0;stage=4;
        }
        int i=stage==4?(pitch?7:9):(pitch?4:3)+2*stage;
        float dest=pitch?(stage==1?0:pitchLevel(e[i+1])):(stage==4 && i==9 && isAmp?0:norm(e[i+1]));
        static constexpr const int16_t* fe[]={curve::TVFEnvTime1,curve::TVFEnvTime2,curve::TVFEnvTime3,curve::TVFEnvTime4};
        static constexpr const int16_t* ae[]={curve::TVAEnvTime1,curve::TVAEnvTime2,curve::TVAEnvTime34,curve::TVAEnvTime34};
        const int16_t* units=pitch?curve::PitchEnvTime:(isAmp?ae:fe)[stage==4?3:stage];
        // Manual I-46 and I-47: velocity moves T1 only, from no change at velocity 1 to the full
        // amount at 127, and key follow moves the later times only. The amounts are estimates.
        const float shift=stage==0?-2*bipolar(e[1])*velocity:(10-e[2])*key/120.f;
        float time=unitSeconds(units[std::min(100,int(e[i]))])*std::exp2(limit(shift,-6,6));
        frac+=1/std::max(1.f,time*rate);
        if(frac>=1){
            y=from=dest;frac=0;
            stage=stage==4?5:stage+1;
            if(pitch && stage==2)stage=3;
        }else y=from+(dest-from)*frac;
        return y;
    }
    // NO SUSTAIN of a Special Setup key: T4 follows T3 without waiting for the key (manual II-19).
    bool isAmp=false,through=false;
};
struct Lfo {
    // plain is the wave without the offset switch, which does not act on the TVA (manual I-25, I-74).
    float phase=0,last=0,next=0,plain=0,shift=0;
    float step(const Byte* p,float sr,float age,float sinceOff,Random& rng){
        phase+=lfoHz(p[0])/sr;
        if(phase>=1){phase-=1;last=next;next=rng.next();}
        // Manual I-21 to I-23. Delay 101 is REL: it runs until the key is released. A positive fade
        // is silent during the delay and then fades in, a negative one is full and then fades out.
        const float t=p[1]>=101?sinceOff:age-unitSeconds(curve::LFODelay[p[1]]);
        const int f=int(p[2])-50;
        const float fade=t<0?0:f==0?1:std::min(1.f,t/(.001f+unitSeconds(curve::LFOFade[std::min(50,std::abs(f))])));
        float x=0;
        switch(p[3]){
          case 0:x=phase<.25f?4*phase:phase<.75f?2-4*phase:4*phase-4;break;
          case 1:x=2*phase-1;break;
          case 2:x=phase<.5f?1.f:-1.f;break;
          case 3:x=last;break;
          default:x=last+phase*(next-last);
        }
        const float level=f<0?1-fade:fade;
        plain=x*level;shift=(1-int(p[4]))*level;
        return (x+1-int(p[4]))*level;
    }
    // On the TVF of the JD-800 a negative depth turns the wave over but leaves the offset switch
    // alone, unlike the JD-990 and the Roland Cloud version. Reported by JDTools (Convert800toVST).
    float filter(float depth) const{return depth<0?-depth*(shift-plain):depth*(plain+shift);}
};
// The TVF of the JD-800 is a Fujitsu MB87424A (IC22). Its arithmetic follows the MB87424
// emulation in Gearmulator, custom_chips/tvf, GPLv3: one pass per 44.1 kHz frame, every state
// saturating at 24 bits. Coefficients are linear, f is Q14 and damping Q12, and
// f = damping = 1 passes the input through unchanged. The chip gives the structure only.
// Estimates: how panel values map to f and damping, and 6 dB of room above a full-scale
// sample. Manual I-54 expects distortion at extreme resonance only.
struct Filter {
    static constexpr float octaves=7,full=2;
    float low=0,band=0;
    static float cutoff(float value,float octave){return std::exp2(limit(octaves*(.01f*value-1)+octave,-13,0));}
    static float damping(int resonance){return std::exp2(-4.2f*norm(resonance));}
    float run(float x,float f,float damp,int mode){
        auto word=[](float v){return limit(v,-full,full);};
        low=word(low+f*band);
        const float high=word(x-(low+damp*band));
        band=word(band+f*high);
        return mode==2?low:mode==1?band:high;
    }
};
struct Channel {
    float bend=0,mod=0,pressure=0,gain=1,expression=1,tuning=0;
    bool hold=false;
    int previous=-1;
};
// Where a voice reads its settings: the Tone, the bender block (down, up, pressure), and more.
struct Source {
    const Byte* tone;
    const Byte* bend;
    int glideTime;
    bool on;
};
struct Voice {
    const Region* wave=nullptr;
    // part: -1 Single mode, 0 to 4 the synth Parts, 5 the Special Part.
    int ch=0,key=0,k=0,part=-1;
    // Mute group fade. Its 3 ms are an estimate, there only to avoid a click.
    float cut=1;
    bool cutting=false,through=false;
    uint64_t id=0;
    bool down=true,back=false,wrapped=false;
    double pos=0;
    float vel=0,detune=0,age=0,off=-1,glide=0;
    Envelope pe,fe,ae;
    Filter tvf;
    Lfo lfo[2];
    void release(){
        down=false;if(off>=0)return;off=0;
        if(!through){pe.release();fe.release();ae.release();}
    }
    float sample(double step){
        auto& w=*wave;
        int size=int(w.data.size()),i=int(pos);
        // Apply JADE's 3 delta weights to reconstructed samples. At the
        // loop seam, use the next region sample, never a neighbouring wave.
        const auto& coeff=pcmInterpolation::interpolationCoefficients;
        const int phase=std::min(127,int((pos-i)*128));
        const int lo=w.loop<0?0:w.loop;
        auto read=[&](int at){
            if(at<0)return 0.f;
            if(at<lo && wrapped && !w.reverseLoop)at=size-1;
            if(at>=size){
                if(w.loop<0)return w.data.back();
                if(w.reverseLoop)at=std::max(lo,2*size-2-at);
                else at=lo+(at-size)%(size-lo);
            }
            return w.data[at];
        };
        float y=read(i-1),lastSample=y;
        for(int tap=0;tap<3;++tap){
            float z=read(i+tap);
            y=limit(y+(z-lastSample)*(coeff[tap][phase]/4096.f),-1.f,.99998474f);
            lastSample=z;
        }
        pos+=(back?-1:1)*step*(wrapped?w.loopTune:1);
        if(w.loop<0){if(pos>=size)wave=nullptr;}
        else if(w.reverseLoop && size-1>w.loop){
            if(pos>size-1 || (back && pos<w.loop)){
                double span=size-1-w.loop;
                double d=std::fmod(pos-w.loop,2*span);
                if(d<0)d+=2*span;
                if(d>span){d=2*span-d;back=!back;}
                pos=w.loop+d;wrapped=true;
            }
        }else if(pos>=size){pos=w.loop+std::fmod(pos-w.loop,size-w.loop);wrapped=true;}
        return y*w.gain;
    }
    float tick(const Source& p,const Channel& c,float sr,Random& r){
        const Byte* t=p.tone;
        if(!p.on || (off<0 && !down && (!t[1] || !c.hold)))release();
        float xkey=float(key-60);
        const float v=velocityCurve(vel,t[0]);
        auto sens=[&](int i){return limit(1.f-std::abs(bipolar(t[i]))*(t[i]>=50?1.f-v:v),0,1);};
        float pitch=pe.step(t+27,sr,xkey,v,true)*sens(27);
        float cutoff=fe.step(t+44,sr,xkey,v)*sens(44);
        float amp=ae.step(t+62,sr,xkey,v)*sens(62);
        if(ae.stage==5){wave=nullptr;return 0;}
        float l[2]={lfo[0].step(t+2,sr,age,off,r),lfo[1].step(t+8,sr,age,off,r)};
        age+=1/sr;if(off>=0)off+=1/sr;
        auto routed=[&](int a){return l[t[a]<50]*std::abs(bipolar(t[a]));};
        pitch+=2*(bipolar(t[23])*l[0]+bipolar(t[24])*l[1]+c.mod*routed(25)+c.pressure*routed(26));
        if(t[21])pitch+=c.bend*(c.bend<0?p.bend[0]:p.bend[1]);
        if(t[22])pitch+=c.pressure*(int(p.bend[2])-14);
        static constexpr int tracking[]={-100,-50,-20,-10,-5,0,5,10,20,50,98,99,100,101,102,150,200};
        pitch+=xkey*(tracking[std::min(16,int(t[20]))]*.01f-1)+int(t[17])-48+(int(t[18])-50)*.01f+detune;
        pitch+=glide+c.tuning;
        glide*=1-std::min(1.f,4/(sr*std::max(.001f,sec(float(p.glideTime)))));
        double speed=wave->hz/sr*std::exp2(limit((key-wave->root+pitch)/12.f,-12,12));
        float s=sample(speed);
        float kf=(t[39]-10)*(t[39]<=10?.1f:.05f);
        float mod=4*bipolar(t[40])*c.pressure+4*lfo[t[41]&1].filter(bipolar(t[42]));
        // Manual I-55 and I-59: neither the envelope nor pressure takes the cutoff past setting 100,
        // where the filter is open. The envelope depth of 9 octaves is an estimate.
        const float swept=limit(Filter::octaves*.01f*t[37]+9*bipolar(t[43])*cutoff,0,Filter::octaves);
        // Off the native rate, which only the tests use, f keeps the cutoff in Hz.
        const float f=std::min(1.f,Filter::cutoff(0,swept+kf*xkey/12+mod)*44100/sr);
        float y=tvf.run(s,f,Filter::damping(t[38]),t[36]);
        int delta=key-t[56];
        float dist=float(t[55]==0?std::max(delta,0):t[55]==1?std::max(-delta,0):std::abs(delta));
        float bias=std::exp2(limit(dist*(t[57]-10)/120.f,-8,2));
        // Manual I-71 and I-72: neither the bias nor pressure takes the level past 100.
        const float level=limit(bias*norm(t[58])*std::max(0.f,1+bipolar(t[59])*c.pressure),0,1);
        const float am=limit(1+bipolar(t[61])*lfo[t[60]&1].plain,0,2);
        return y*amp*amp*level*am*c.gain*c.expression;
    }
};
}
