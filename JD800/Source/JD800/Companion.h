#pragma once
#include "WaveRom.h"

namespace jd {
// A separate, explicitly identified source, never used as an internal PCM substitute.
inline constexpr const char* companionNames[]={"Round","Hollow","Reed","Bow","Tine","Glass",
    "Air","Bell","Pulse","Sub","Choir","Chime"};
inline const WaveRom& companion(){
    static const auto bank=[]{
        auto r=std::make_unique<WaveRom>();r->map="ORIGINAL-1";
        for(int wave=0;wave<12;++wave)for(int octave=0;octave<11;++octave){
            Zone z{};z.source=1;z.wave=128+wave;z.low=octave*12;z.high=std::min(127,z.low+11);
            z.root=69;z.loop=0;z.rate=440*2048.;z.level=.65f;
            // Multiple band limits share one period at the correct root pitch.
            int harmonics=std::clamp(int(18400/(440*std::exp2((z.high-69)/12.))),1,48);
            int cycles=(wave==7||wave==11)?8:1;
            z.rate=440.*2048./cycles;
            float peak=0;
            for(int i=0;i<2048;++i){
                double t=6.28318530718*i/2048*cycles;
                double value=std::sin(t);
                for(int h=2;h<=harmonics;++h){
                    double k=h,a=0,phi=0;
                    switch(wave){
                      case 0:break;
                      case 1:a=(h&1)?1./(h*h):0;break;
                      case 2:a=(h&1)?.93/h:.36/h;break;
                      case 3:a=1./h;phi=h*.23;break;
                      case 4:a=h==2?.36:h==3?.13:h==5?.08:0;break;
                      case 5:a=h==3?.32:h==7?.14:h==9?.12:0;break;
                      case 6:a=.24*std::exp(-std::abs(h-10)*.32);phi=h*h*.41;break;
                      case 7:a=h==2?.44:h==3?.27:h==5?.17:h==8?.1:0;k+=h>2?.125:0;break;
                      case 8:a=std::sin(h*1.1)/h;break;
                      case 9:a=h==2?.68:h==3?.33:h==4?.19:0;break;
                      case 10:a=.46*std::exp(-std::abs(h-3)*.92)+.1*std::exp(-std::abs(h-9));break;
                      case 11:a=h==3?.42:h==4?.29:h==7?.15:0;k-=.125;break;
                    }
                    if(a!=0)value+=a*std::sin(k*t+phi);
                }
                z.samples.push_back(float(value));peak=std::max(peak,std::abs(float(value)));
            }
            for(auto& x:z.samples)x*=.60f/peak;
            r->zones.push_back(std::move(z));
        }
        return r;
    }();
    return *bank;
}
inline bool readWav(WaveRom& card,juce::String& error){
    juce::WavAudioFormat wav;
    auto reader=std::unique_ptr<juce::AudioFormatReader>(wav.createReaderFor(new juce::MemoryInputStream(card.raw,false),true));
    auto fail=[&](const char* s){error=s;return false;};
    if(!reader||reader->lengthInSamples<2||reader->lengthInSamples>4194304||
       reader->sampleRate<8000||reader->sampleRate>384000||reader->numChannels<1||reader->numChannels>2)
        return fail("Expected mono or stereo WAV, up to 4194304 frames.");
    auto& meta=reader->metadataValues;
    int frames=int(reader->lengthInSamples);
    Zone z{};z.source=1;z.wave=127;z.low=0;z.high=127;z.loop=-1;z.level=1;
    z.rate=reader->sampleRate;z.root=meta.getValue("MidiUnityNote","60").getIntValue();
    if(z.root<0||z.root>127)return fail("Invalid WAV root key.");
    if(meta.getValue("NumSampleLoops","0").getIntValue()>0){
        int start=meta.getValue("Loop0Start","-1").getIntValue(),end=meta.getValue("Loop0End","-1").getIntValue();
        int type=meta.getValue("Loop0Type","0").getIntValue();
        if(start<0||start>=end||end>=frames||(type!=0&&type!=1))return fail("Invalid or unsupported WAV loop.");
        z.loop=start;z.pingPong=type==1;frames=end+1;
    }
    juce::AudioBuffer<float> data(int(reader->numChannels),frames);
    if(!reader->read(&data,0,frames,0,true,true))return fail("WAV decode failed.");
    z.samples.resize(frames);
    for(int i=0;i<frames;++i){
        float x=.5f*(data.getSample(0,i)+data.getSample(int(reader->numChannels)-1,i));
        if(!std::isfinite(x))return fail("Invalid floating point WAV.");
        z.samples[i]=std::clamp(x,-1.f,1.f);
    }
    z.smoothLoop();card.zones.push_back(std::move(z));card.map="USER-WAV-1";return true;
}
}
