#pragma once
#include "Bank.h"
#include "WaveRom.h"
#include "PitchCurves.h"
#include "DownsampleKernel.h"
#include "third_party/Gearmulator/tvf/tvf_emulator.h"
namespace jd {
constexpr double tau=6.283185307179586;
inline double duration(int t) { return .0015 * std::exp2(t*.125); }
// JDTools supplies control coordinates. Conversion to seconds and cents
// is an instrument model, not a measurement of the JD-800 firmware.
enum class EnvKind { Pitch, Filter, Amp };
inline double envelopeDuration(int t,int stage,EnvKind kind){
    static constexpr const uint16_t* tvf[]={curve::TVFEnvTime1,curve::TVFEnvTime2,curve::TVFEnvTime3,curve::TVFEnvTime4};
    static constexpr const uint16_t* tva[]={curve::TVAEnvTime1,curve::TVAEnvTime2,curve::TVAEnvTime34,curve::TVAEnvTime34};
    int val=std::clamp(t,0,100);
    auto coordinate=kind==EnvKind::Pitch?curve::PitchEnvTime[val]:kind==EnvKind::Filter?tvf[stage][val]:tva[stage][val];
    // The three manual graphs end at about 30 s. Retain the stage-specific
    // shapes and short-time resolution, smoothly stretch the upper range.
    double x=coordinate/1023.;
    return .0001+.047*std::expm1(coordinate*.00575)*(1.+.785*x*x*x);
}
// Approximate the four graphs in the JD-800 manual, I-17, at MIDI breakpoints.
// Values start at 1. Curve 1 is a switch with plateaus at 64 and 105.
inline float velocityCurve(float vel,int curveIndex){
    static constexpr int keys[]={1,16,32,48,64,72,80,88,96,100,105,112,120,127};
    static constexpr int values[][14]={
        {1,1,1,1,1,5,19,60,106,120,127,127,127,127},
        {1,10,19,28,43,55,67,83,101,108,117,127,127,127},
        {1,6,12,19,28,35,42,51,61,67,74,89,109,127},
        {1,1,1,2,6,9,13,18,25,30,36,55,94,127}};
    const auto& y=values[std::clamp(curveIndex,0,3)];
    float k=std::clamp(vel*127.f,1.f,127.f);
    int n=1;while(n<13 && k>keys[n])++n;
    float a=(k-keys[n-1])/(keys[n]-keys[n-1]);
    return (y[n-1]+a*(y[n]-y[n-1]))/127.f;
}
inline double timeScale(double velocity,int sensitivity,int key,int tracking,int stage){
    return std::exp2(stage==0?(velocity-1./127)*(sensitivity-50)*.06:(key-60)*(tracking-10)*.003);
}
inline double pitchModulation(int depth,bool lever=false){
    int u=std::min(50,std::abs(depth));
    double d=lever?curve::LeverSens[u]:curve::PitchToLFOSens[u];
    // At full square depth, move between octaves. Keep lower depths
    // useful for vibrato, with a separate, more responsive lever.
    double h=d/51.;
    return std::copysign(lever?.05*d:.017*d+11.133*std::pow(h,6.),depth);
}
inline double velocityScale(float v,int encoded){
    double amount=(std::clamp(encoded,0,100)-50)*.02;
    return 1.+(amount>=0?(v-1.)*amount:v*amount);
}
// I-30. Preserve nonzero per-strike variation below the first whole-cent
// coordinate. The sub-cent interpolation is an estimate, not ROM data.
inline double pitchSpreadCents(int amount) {
    int n=std::clamp(amount,0,100);
    return n<20 ? n/20. : double(curve::PitchRandom[n]);
}
// I-68..72. The -10 crossfade example spans A3 to E4. Intermediate
// slopes approximate the former near-pivot response, tapering up to
// this endpoint. Bias is applied to the Tone level, before modulation.
inline float biasedLevel(int key,int direction,int point,int encoded,int level){
    const int delta=key-point;
    const int distance=direction==0?std::max(0,delta):direction==1?std::max(0,-delta):std::abs(delta);
    const int amount=std::clamp(encoded-10,-10,10);
    const float x=std::max(0,-amount)*.1f;
    const float x4=x*x*x*x;
    const float slope=.00485f*amount-(1.f/7.f-.0485f)*x4*x4;
    return std::clamp(level*.01f*(1.f+distance*slope),0.f,1.f);
}
inline float pressureLevel(float level,float pressure,int encoded){
    return std::clamp(level*(1+pressure*(encoded-50)*.02f),0.f,1.f);
}
struct Envelope {
    float value=0, start=0; int stage=0; double progress=0;
    static float pitchLevel(int level){
        int v=std::clamp(level-50,-50,50);
        if(v < -46)return -12.f+6.f*(v+46);
        int magnitude=v<0?(-v*50+23)/46:v;
        return curve::PitchEnvLevels[magnitude]*(v<0?-12.f:12.f)/511.f;
    }
    void release() { if(stage<4) {stage=4;start=value;progress=0;} }
    void advance(const Byte* times,const Byte* levels,double dt,EnvKind kind) {
        if(stage==3 || stage==5) return;
        int i=std::min(3,stage);
        int v=std::min<int>(100,levels[i]);
        float target=kind==EnvKind::Pitch?pitchLevel(v):
                     (kind==EnvKind::Amp?curve::TVAEnvLevels[v]:curve::TVFEnvLevels[v])/1023.f;
        progress+=dt/envelopeDuration(times[i],i,kind);
        value=start+(target-start)*float(std::min(1.,progress));
        if(progress>=1) {start=target;progress=0;++stage;}
    }
};
struct Channel {float bend=0, mod=0, pressure=0, volume=1, expression=1, pan=.5f; bool pedal=false;};
struct Voice {
    int key=-1,channel=0,tone=0,part=-1,program=0,group=0;bool oneShot=false;float keyPan=0; uint64_t serial=0; bool held=true;
    float velocity=0,amp=0,ampStep=0,g=0,k=1;
    tvfLib::ToneLane lane;
    float coeff=0,coeffStep=0;
    bool chipStarted=false, wideShift=false;
    double fraction=0;
    double releaseTime=0,detune=0, glide=0, pos=0,step=0,time=0,lfoPhase[2]{};
    Envelope pitch,filter,gain;
    const Zone* zone=nullptr; bool looped=false;int downsampleBand=-1;
    void release(){if(gain.stage<4)releaseTime=time;held=false;pitch.release();filter.release();gain.release();}
    static float modulation(double phase,int shape) {
        double p=phase-std::floor(phase);
        switch(shape){
          case 0:return float(1.-4.*std::abs((p<.75?p+.25:p-.75)-.5));
          case 1:return float(2*p-1);
          case 2:return p<.5?1.f:-1.f;
          default: { auto a=std::sin(std::floor(phase)*78.233+1)*43758.5453;
                     float x=float((a-std::floor(a))*2-1);
                     if(shape==3)return x;
                     double next=std::sin((std::floor(phase)+1)*78.233+1)*43758.5453;
                     return x+float(p*(2*(next-std::floor(next))-1-x)); }
        }
    }
    void control(const Byte* b,const Patch& patch,const Channel& ch,double sr,int quantum,int tuneCents,const double* sharedPhase) {
        double dt=quantum/sr;time+=dt;
        float lfo[2]{},ampLfo[2]{};
        for(int j=0;j<2;j++){
            auto* v=b+2+j*6;
            if(!v[5])lfoPhase[j]=sharedPhase[j];
            const bool negativeFade=v[2]<50;
            bool active=negativeFade || (v[1]==101? !held : (v[1]==0 || time>duration(v[1])));
            double fadeTime=duration(std::abs(v[2]-50)*2);
            double delay=v[1]==101?(held?time:releaseTime):(v[1]?duration(v[1]):0.);
            double fade=std::clamp((time-delay)/fadeTime,0.,1.);
            // I-23 to I-26: negative fade starts at full depth, and offset
            // moves the centre of WG/TVF by a full peak. TVA ignores offset.
            float depth=active?float(v[2]==50?1:v[2]>50?fade:1-fade):0.f;
            ampLfo[j]=modulation(lfoPhase[j],v[3])*depth;
            lfo[j]=ampLfo[j]+(v[4]==0?depth:v[4]==2?-depth:0.f);
            if(v[5] && active)lfoPhase[j]+=dt*std::exp2(curve::LFORates[std::min<int>(100,v[0])]/80.)/80.;
        }
        Byte pt[]={b[31],b[33],0,b[34]},pl[]={b[32],50,50,b[35]};
        Byte ft[]={b[47],b[49],b[51],b[53]},fl[]={b[48],b[50],b[52],b[54]};
        Byte at[]={b[65],b[67],b[69],b[71]},al[]={b[66],b[68],b[70],0};
        auto rateScale=[&](int vel,int tracking,int stage){
            return timeScale(velocity,vel,key,tracking,stage);
        };
        pitch.advance(pt,pl,dt*rateScale(b[28],b[29],pitch.stage),EnvKind::Pitch);
        filter.advance(ft,fl,dt*rateScale(b[45],b[46],filter.stage),EnvKind::Filter);
        gain.advance(at,al,dt*rateScale(b[63],b[64],gain.stage),EnvKind::Amp);
        static constexpr double follow[]={-1,-.5,-.2,-.1,-.05,0,.05,.1,.2,.5,.98,.99,1,1.01,1.02,1.5,2};
        double note=60+(key-60)*follow[std::min<int>(16,b[20])]+int(b[17])-48+(int(b[18])-50)*.01;
        note+=detune+glide+tuneCents*.01;glide*=std::exp(-dt/duration(patch[32]));
        note+=pitch.value*velocityScale(velocity,b[27])+(b[21]?ch.bend*(ch.bend>=0?patch[26]:patch[25]):0);
        for(int j=0;j<2;++j){
            int depth=std::clamp(int(b[23+j])-50,-50,50);
            note+=lfo[j]*pitchModulation(depth);
        }
        note+=ch.mod*lfo[b[25]<50?1:0]*pitchModulation(std::abs(int(b[25])-50),true);

        note+=ch.pressure*lfo[b[26]<50?1:0]*pitchModulation(std::abs(int(b[26])-50),true);
        if(b[22])note+=ch.pressure*(patch[27]<=1?(patch[27]==0?-36:-24):int(patch[27])-14);
        step=std::min(65536.,zone->rate/sr*std::exp2((note-zone->root)/12));
        double increment=step*(looped?zone->loopRatio:1.);
        downsampleBand=increment>1.04?std::clamp(int(std::ceil(8*std::log2(increment))),0,DownsampleKernel::bands-1):-1;
        auto signedIndex=[](int value,const int8_t* table){
            int d=std::clamp(value-50,-50,50);return std::copysign(double(table[std::abs(d)]),d);
        };
        double cutoff=curve::Cutoff[std::min<int>(100,b[37])]/10.23
           +(b[43]-50)*filter.value*1.45*velocityScale(velocity,b[44])
           +signedIndex(b[42],curve::TVFToLFOSens)*.48*lfo[b[41]&1]
           +ch.pressure*signedIndex(b[40],curve::AtouchSensTVF)*.8;
        int tracking=int(b[39])-10;
        double octaves=(key-60)/12.*tracking*(tracking<0?.10:.05);
        // Let high cutoff values open up fully while keeping bandpass centres lower.
        double warp=std::clamp((cutoff-55.)/35.,0.,1.);
        // Approximate LPF calibration in the middle of the sweep.
        // The extremes and HPF and BPF responses remain unchanged.
        double u=std::clamp(cutoff*.01,0.,1.);
        double lift=b[36]==2?2.*u*(1.-u):0.;
        double hz=std::clamp((b[36]==1?17.:26.)*std::exp2(cutoff*.098+octaves+warp*.95+lift),15.,std::min(19600.,sr*.43));
        g=float(std::tan(3.14159265*hz/sr));
        float newCoeff=float(32768.*std::sin(3.14159265*hz/(sr*4)));
        if(!coeff)coeff=newCoeff;
        coeffStep=(newCoeff-coeff)/quantum;
        k=float(1.51-1.42*curve::Resonance[std::min<int>(100,b[38])]/1023.);
        float velocityGain=float(velocityScale(velocity,b[62]));
        const float level=biasedLevel(key,b[55],b[56],b[57],b[58]);
        float target=pressureLevel(level*gain.value*velocityGain,ch.pressure,b[59])
                   *float(1+ampLfo[b[60]&1]*signedIndex(b[61],curve::TVAToLFOSens)*.01);
        ampStep=(target-amp)/quantum;
    }
    float sample(const Byte* b,epLib::EPEmulator* ep,unsigned slot) {
        float x=0;
        if(zone){
            const size_t size=zone->samples.size();
            double readPos=pos;
            if(pos>=size || (zone->pingPong && zone->loop>=0 && pos>size-1)){
                if(zone->loop<0){key=-1;return 0;}
                looped=true;
                if(zone->pingPong && size>size_t(zone->loop+1)){
                    double span=double(size-1)-zone->loop;
                    double offset=std::fmod(pos-zone->loop,2*span);
                    readPos=zone->loop+(offset<=span?offset:2*span-offset);
                    pos=zone->loop+offset+2*span;
                }else{
                    readPos=zone->loop+std::fmod(pos-zone->loop,double(size-zone->loop));
                    pos=readPos;
                }
            }
            double increment=step*(looped?zone->loopRatio:1.);
            // Bound worst-case work on extreme transpositions. For mapped
            // ROMs and very large intervals use the band-limited float path.
            if(increment>4.)wideShift=true;
            if(ep && zone->chip>=0 && !wideShift){
                if(!chipStarted){
                    ep->startSlot(slot,zone->chip,zone->address,zone->address+unsigned(size)-1,
                           zone->address+(zone->loop<0?int(size)-1:zone->loop),zone->pingPong);
                    chipStarted=true;
                }
                int sub=increment<=1.04?1:increment<=2.08?2:4;
                int sum=0;
                for(int phase=0;phase<sub;++phase){
                    double q=increment*16384./sub+fraction;
                    unsigned delta=unsigned(q);
                    fraction=q-delta;
                    sum+=ep->nextSlot(slot,delta);
                }
                x=zone->level*float(sum)/(131072.f*sub);
            }else{
                size_t i=size_t(readPos);
                size_t next=i+1<size?i+1:(zone->loop>=0 && !zone->pingPong?size_t(zone->loop):i);
                x=zone->level*(downsampleBand<0?zone->samples[i]+float(readPos-i)*(zone->samples[next]-zone->samples[i]):
                             DownsampleKernel::get().read(*zone,readPos,downsampleBand,looped));
            }
            pos+=increment;
        }
        amp+=ampStep;coeff+=coeffStep;
        if(gain.stage==5 && amp<1e-5f){key=-1;return 0;}
        float limited=std::clamp(amp,0.f,1.999f);
        return lane.process(x,b[36],int(coeff+.5f),int(k*16384+.5f),int(limited*16384.f));
    }
};
}
