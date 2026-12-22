#pragma once
#include "WaveRom.h"

namespace jd {
// Polyphase low-pass interpolation for PCM played above its recorded rate.
// The kernel is prepared off the audio thread; the loop address follows the ROM mode.
struct DownsampleKernel {
    static constexpr int taps=24, phases=64, bands=49;
    float weight[bands][phases][taps]{};
    DownsampleKernel(){
        for(int band=0;band<bands;++band){
            double cutoff=.94*std::exp2(-band/8.);
            for(int phase=0;phase<phases;++phase){
                double total=0;
                for(int t=0;t<taps;++t){
                    double x=t-(taps/2-1)-double(phase)/phases;
                    double window=.5+.5*std::cos(3.141592653589793*x/(taps/2));
                    double c=std::abs(x)<1e-12?cutoff:std::sin(3.141592653589793*cutoff*x)/(3.141592653589793*x);
                    weight[band][phase][t]=float(c*window);total+=c*window;
                }
                for(float& w:weight[band][phase])w=float(w/total);
            }
        }
    }
    static const DownsampleKernel& get(){static const DownsampleKernel table;return table;}
    static int index(int n,const Zone& z,bool looped){
        const int size=int(z.samples.size());
        if(n<0 && !looped)return 0;
        if(n<size && (n>=z.loop || !looped))return std::max(0,n);
        if(z.loop<0)return std::clamp(n,0,size-1);
        int span=size-z.loop;
        int period=z.pingPong?std::max(1,2*(span-1)):span;
        int v=(n-z.loop)%period;if(v<0)v+=period;
        return z.loop+((z.pingPong && v>=span)?period-v:v);
    }
    float read(const Zone& zone,double pos,int band,bool looped)const{
        int centre=int(pos),phase=std::clamp(int((pos-centre)*phases),0,phases-1);
        int start=centre-(taps/2-1);const auto& w=weight[band][phase];float result=0;
        if(start>=(looped?std::max(0,zone.loop):0) && start+taps<=int(zone.samples.size())){
            for(int t=0;t<taps;++t)result+=zone.samples[size_t(start+t)]*w[t];
        }else for(int t=0;t<taps;++t)result+=zone.samples[size_t(index(start+t,zone,looped))]*w[t];
        return result;
    }
};
}
