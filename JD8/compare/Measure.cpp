// SPDX-License-Identifier: AGPL-3.0-only
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <fstream>
#include <iostream>
#include <cmath>
using namespace juce;
constexpr int N=4096;
struct Frame {double sum=0,top=0,centroid=0,diff=0,mid=0;};
struct Analyzer {
    dsp::FFT fft{12};
    std::array<float,2*N> buf{};
    std::array<float,N> win{};
    Analyzer(){for(int i=0;i<N;++i)win[i]=float(.5-.5*std::cos(2.*MathConstants<double>::pi*i/(N-1)));}
    std::vector<Frame> analyze(AudioBuffer<float>& data,double rate){
        std::vector<Frame> v;
        for(int n=0;n+N<=data.getNumSamples();n+=N){
            Frame f;
            for(int c=0;c<2;++c){
                auto* a=data.getReadPointer(c,n);
                for(int j=0;j<N;++j)buf[j]=a[j]*win[j];
                fft.performRealOnlyForwardTransform(buf.data(),true);
                for(int i=0;i<=N/2;++i){
                    auto power=double(buf[i*2])*buf[i*2]+double(buf[i*2+1])*buf[i*2+1];
                    double hz=rate*i/N;
                    if(hz>=4000)f.top+=power;
                    f.sum+=power;f.centroid+=hz*power;
                }
            }
            for(int j=0;j<N;++j){
                double l=data.getSample(0,n+j),r=data.getSample(1,n+j);
                f.diff+=(l-r)*(l-r);f.mid+=(l+r)*(l+r);
            }
            v.push_back(f);
        }
        return v;
    }
    static void stats(std::ostream& o,const std::vector<Frame>& v,int a,int b){
        Frame f;double peak=0;
        for(int i=a;i<b;++i)peak=std::max(peak,v[i].sum);
        for(int i=a;i<b;++i){
            if(v[i].sum>peak*.01){f.top+=v[i].top;f.sum+=v[i].sum;f.centroid+=v[i].centroid;}
            f.diff+=v[i].diff;f.mid+=v[i].mid;
        }
        if(f.sum<1.e-12){o<<",,,,0\n";return;}
        o<<","<<100*f.top/f.sum<<","<<10*std::log10(std::max(1.e-12,f.diff/std::max(1.e-20,f.mid)))<<","<<f.centroid/f.sum<<","<<f.sum<<"\n";
    }
};
int main(int argc,char** argv){
    ScopedJuceInitialiser_GUI init;
    if(argc!=4)return 1;
    std::ofstream o(argv[3]);
    if(!o)return 2;
    o<<"slot,kind,key,velocity,above4k,sideMid,centroid,energy\n";
    Analyzer met;
    if(String(argv[1])=="ref"){
        MP3AudioFormat codec;
        for(int n=0;n<64;++n){
            int slot=(n/8+1)*10+1+n%8;
            auto file=File(argv[2]).getChildFile(String(slot)+".mp3");
            std::unique_ptr<AudioFormatReader> r(codec.createReaderFor(file.createInputStream().release(),true));
            if(!r || r->numChannels!=2 || r->lengthInSamples>12000000){std::cerr<<slot<<" bad format";return 3;}
            AudioBuffer<float> x(2,int(r->lengthInSamples));
            if(!r->read(&x,0,x.getNumSamples(),0,true,true))return 4;
            auto v=met.analyze(x,r->sampleRate);
            o<<slot<<",full,0,0";met.stats(o,v,0,int(v.size()));
            int w=int(std::round(3.*r->sampleRate/N));
            double peak=0;for(auto& f:v)peak=std::max(peak,f.sum);
            for(int i=0;i+w<=int(v.size());i+=std::max(1,int(std::round(.25*r->sampleRate/N)))){
                double e=0;for(int j=0;j<w;++j)e+=v[i+j].sum;
                if(e/w<peak*.01)continue;
                o<<slot<<",win,"<<i<<",0";met.stats(o,v,i,i+w);
            }
        }
        return 0;
    }
    VST3PluginFormat format;OwnedArray<PluginDescription> desc;
    format.findAllTypesForFile(desc,argv[2]);
    if(desc.size()!=1)return 5;
    String error;auto synth=format.createInstanceFromDescription(*desc[0],48000,256,error);
    if(!synth)return 6;
    synth->setPlayConfigDetails(0,2,48000,256);
    synth->prepareToPlay(48000,256);
    auto find=[&](const String& field)->AudioProcessorParameter*{
        for(auto* p:synth->getParameters())if(p->getName(120)==field)return p;
        return nullptr;
    };
    auto* pg=find("Patch slot");if(!pg)return 7;
    MidiBuffer m;AudioBuffer<float> block(2,256),data(2,N*35);
    auto tick=[&](){block.clear();synth->processBlock(block,m);m.clear();};
    for(int n=0;n<64;++n){
        const int slot=(n/8+1)*10+1+n%8;
        for(int key:{48,55,60,64,69})for(int vel:{64,96,120}){
            pg->setValueNotifyingHost(((n+1)%64)/63.f);tick();
            pg->setValueNotifyingHost(n/63.f);tick();
            if(std::abs(pg->getValue()-n/63.f)>.01f)return 8;
            if(String(argv[1])=="dry"){
                for(auto id:{"A1","A2","A3","A4","B1","B2","B3"})if(auto* p=find(id))p->setValueNotifyingHost(0);
            }
            m.addEvent(MidiMessage::noteOn(1,key,uint8(vel)),0);
            for(int j=0;j<data.getNumSamples();j+=256){
                if(j==96256)m.addEvent(MidiMessage::noteOff(1,key),0);
                tick();
                for(int c=0;c<2;++c)data.copyFrom(c,j,block,c,0,256);
            }
            auto v=met.analyze(data,48000);
            o<<slot<<",test,"<<key<<","<<vel;met.stats(o,v,0,int(v.size()));
        }
        if(n%8==7)std::cout<<n+1<<std::endl;
    }
    synth->releaseResources();return 0;
}
