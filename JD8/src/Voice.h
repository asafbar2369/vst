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
inline float square(float x){return x*x;}
inline float bipolar(int v){return limit((v-50)*.02f,-1,1);}
// Three laws read from level measurements of the Roland Cloud JD-800 plug-in (software, not the
// hardware). docs/ROLAND-CLOUD.md gives the method and the fit.
// amplitude: gain against the TVA envelope position, 0 to 100.
// attack: envelope position against the fourth root of the part of T1 that has passed.
// velocity: VELOCITY CURVE 1 against velocity 1 to 127.
namespace measured {
inline constexpr float amplitude[]={
    0,2.376e-06f,8.954e-06f,1.904e-05f,3.233e-05f,4.928e-05f,6.957e-05f,9.374e-05f,.000122f,
    .000156f,.0001951f,.0002411f,.0002925f,.0003516f,.0004205f,.000495f,.000581f,.0006734f,
    .0007775f,.0008942f,.001017f,.001153f,.001296f,.00146f,.001633f,.001814f,.002015f,.002225f,
    .002465f,.002706f,.002964f,.003253f,.003562f,.003902f,.004238f,.004613f,.00503f,.005483f,
    .005973f,.006454f,.007006f,.007618f,.008267f,.008958f,.009678f,.01052f,.01142f,.01233f,
    .01331f,.01441f,.01564f,.01689f,.01825f,.01974f,.02133f,.02311f,.02487f,.02692f,.0291f,
    .03154f,.03406f,.03669f,.03985f,.04314f,.04663f,.05053f,.05464f,.05929f,.06437f,.06961f,
    .0756f,.08254f,.08954f,.0976f,.1064f,.1157f,.1268f,.1378f,.151f,.1646f,.1801f,.1976f,
    .2156f,.2378f,.2594f,.2841f,.312f,.34f,.3742f,.4079f,.4467f,.4878f,.5313f,.5811f,.6287f,
    .6814f,.7366f,.796f,.8596f,.9271f,1};
inline constexpr float attack[]={
    0,4.016e-06f,6.426e-05f,.0003253f,.001028f,.00251f,.005205f,.009643f,.01645f,.02635f,
    .04016f,.0588f,.08328f,.1147f,.1564f,.1938f,.2468f,.3023f,.3588f,.4133f,.4652f,.5152f,
    .5611f,.6042f,.6435f,.6792f,.7117f,.7407f,.767f,.791f,.812f,.8315f,.849f,.865f,.8791f,
    .8922f,.9035f,.914f,.9232f,.9311f,.9387f,.9455f,.9512f,.9565f,.9614f,.9659f,.9697f,
    .973f,.976f,.9789f,.9814f,.9835f,.9855f,.9872f,.9888f,.9903f,.9919f,.993f,.9941f,.9951f,
    .9959f,.9968f,.9979f,.9989f,1};
inline constexpr float velocity[]={
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,.0117f,.0117f,.0117f,.0117f,.032f,.032f,.032f,.032f,
    .0515f,.0515f,.0515f,.0515f,.0699f,.0699f,.087f,.087f,.105f,.105f,.105f,.123f,.123f,
    .138f,.138f,.138f,.155f,.168f,.168f,.168f,.182f,.198f,.198f,.212f,.212f,.226f,.226f,
    .238f,.238f,.238f,.251f,.264f,.287f,.287f,.3f,.309f,.309f,.322f,.331f,.342f,.354f,
    .365f,.374f,.394f,.421f,.437f,.447f,.453f,.469f,.486f,.503f,.509f,.516f,.54f,.551f,
    .558f,.572f,.602f,.624f,.635f,.647f,.662f,.682f,.698f,.714f,.735f,.756f,.772f,.794f,
    .811f,.838f,.897f,1};
}
template<int N> float table(const float(&t)[N],float x){
    x=limit(x,0,1)*(N-1);
    const int i=std::min(N-2,int(x));
    return t[i]+(t[i+1]-t[i])*(x-i);
}
// Signed panel depth through one of the plug-in's tables, 1 at full depth.
inline float depth(const int16_t(&t)[51],int v){
    return std::copysign(float(t[std::min(50,std::abs(v-50))])/t[50],float(v-50));
}
// Envelope, LFO delay and LFO fade times. Panel value to 10-bit unit is the Roland Cloud table.
// Unit to seconds is exponential with 41 s at the top. It follows the T1 and T4 times measured on
// the Roland Cloud plug-in.
inline float unitSeconds(int unit){
    static const auto table=[]{std::array<float,1024> t{};for(int i=0;i<1024;++i)t[i]=.2475f*std::expm1(.005f*i);return t;}();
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
// the printed page (about 3% reading error). Input and output run from 1 to 127. Curve 1 is
// replaced by the measured one, which rises later than the printed graph.
inline float velocityCurve(float velocity,int curve){
    static constexpr float x[]={1,16,32,48,64,72,80,88,96,100,105,112,120,127};
    static constexpr float y[4][14]={
        {1,1,1,1,2,6,19,56,105,120,127,127,127,127},
        {1,8,15,25,40,50,62,78,97,105,115,127,127,127},
        {1,3,10,17,27,33,40,49,60,66,74,87,108,127},
        {1,1,1,2,6,9,12,17,23,28,35,53,88,127}};
    const float v=limit(velocity*127,1,127);
    if(curve<=0)return table(measured::velocity,(v-1)/126);
    const auto& c=y[std::clamp(curve,0,3)];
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
        }else y=from+(dest-from)*(!pitch && stage==0?table(measured::attack,std::sqrt(std::sqrt(frac))):frac);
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
// How panel values map to f and damping, and the ceiling of f, are fitted to the filter
// measurements of the Roland Cloud plug-in. The 6 dB of room above a full-scale sample is an
// estimate. Manual I-54 expects distortion at extreme resonance only.
struct Filter {
    static constexpr float octaves=10.78f,full=2;
    float low=0,band=0;
    // swept is in octaves above cutoff 0.
    static float cutoff(float swept){return std::exp2(limit(swept-9.914f,-13,2));}
    static float ceiling(float damp){return 1.5f-.5f*damp;}
    static float damping(int resonance){
        static constexpr float d[]={0,.6f,1.2f,1.8f,2.4f,3,3.6f,4.2f,4.8f,6,10};
        return std::exp2(-table(d,resonance*.01f));
    }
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
        // The .91 and the exponent follow from the 18 dB range measured at VELOCITY SENS +37.
        float amp=table(measured::amplitude,ae.step(t+62,sr,xkey,v))*std::pow(1-.91f*(1-sens(62)),1.73f);
        if(ae.stage==5){wave=nullptr;return 0;}
        float l[2]={lfo[0].step(t+2,sr,age,off,r),lfo[1].step(t+8,sr,age,off,r)};
        age+=1/sr;if(off>=0)off+=1/sr;
        auto routed=[&](int a){return l[t[a]<50]*std::abs(bipolar(t[a]));};
        pitch+=2*(depth(curve::PitchToLFOSens,t[23])*l[0]+depth(curve::PitchToLFOSens,t[24])*l[1]+c.mod*routed(25)+c.pressure*routed(26));
        if(t[21])pitch+=c.bend*(c.bend<0?p.bend[0]:p.bend[1]);
        if(t[22])pitch+=c.pressure*(int(p.bend[2])-14);
        static constexpr int tracking[]={-100,-50,-20,-10,-5,0,5,10,20,50,98,99,100,101,102,150,200};
        pitch+=xkey*(tracking[std::min(16,int(t[20]))]*.01f-1)+int(t[17])-48+(int(t[18])-50)*.01f+detune;
        pitch+=glide+c.tuning;
        glide*=1-std::min(1.f,4/(sr*std::max(.001f,sec(float(p.glideTime)))));
        double speed=wave->hz/sr*std::exp2(limit((key-wave->root+pitch)/12.f,-12,12));
        float s=sample(speed);
        float kf=(t[39]-10)*(t[39]<=10?.1f:.05f);
        float mod=4*bipolar(t[40])*c.pressure+7.84f*lfo[t[41]&1].filter(depth(curve::TVFToLFOSens,t[42]));
        // Manual I-55 and I-59: neither the envelope nor pressure takes the cutoff past setting 100,
        // where the filter is open. The 11.8 octaves of full envelope depth and the 7.84 of
        // LFO depth fit the 64 presets of the Roland Cloud plug-in best, with the settings it shows.
        const float swept=limit(Filter::octaves*.01f*t[37]+11.8f*bipolar(t[43])*cutoff,0,Filter::octaves);
        // Off the native rate, which only the tests use, f keeps the cutoff in Hz.
        const float damp=Filter::damping(t[38]);
        const float f=std::min(Filter::ceiling(damp),Filter::cutoff(swept+kf*xkey/12+mod)*44100/sr);
        float y=tvf.run(s,f,damp,t[36]);
        int delta=key-t[56];
        float dist=float(t[55]==0?std::max(delta,0):t[55]==1?std::max(-delta,0):std::abs(delta));
        float bias=std::exp2(limit(dist*(t[57]-10)/120.f,-8,2));
        // Manual I-71 and I-72: neither the bias nor pressure takes the level past 100.
        const float full=norm(t[58]),level=limit(bias*full*std::sqrt(full)*std::max(0.f,1+bipolar(t[59])*c.pressure),0,1);
        const float am=limit(1+depth(curve::TVAToLFOSens,t[61])*lfo[t[60]&1].plain,0,2);
        return y*amp*level*am*c.gain*c.expression;
    }
};
}
