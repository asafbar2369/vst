// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Engine.h"
namespace j8 {
// The JD-800 runs its PCM, TVF and effects chips at 44.1 kHz. The engine keeps that rate and
// this windowed sinc converts to the host. At 44.1 kHz it passes samples through untouched.
struct Output {
    static constexpr int taps=64,phases=512;
    static constexpr double native=44100;
    std::vector<float> table;
    float l[2*taps]{},r[2*taps]{},plug[2][2*taps]{};
    double step=1,phase=0;
    int at=0;
    bool direct=true;
    static double bessel(double x){double s=1,t=1;for(int k=1;k<40;++k){t*=(x/(2*k))*(x/(2*k));s+=t;}return s;}
    void prepare(double host){
        direct=std::abs(host-native)<.5;step=native/host;
        table.assign(size_t(taps)*(phases+1),0);
        const double edge=std::min(1.,host/native);
        for(int p=0;p<=phases;++p){
            float* row=table.data()+size_t(p)*taps;
            double sum=0;
            for(int i=0;i<taps;++i){
                const double x=i-(taps/2-1)-double(p)/phases,u=x/(taps/2);
                const double s=std::abs(x)<1.e-9?1:std::sin(pi*edge*x)/(pi*edge*x);
                const double v=std::abs(u)>=1?0:s*bessel(8*std::sqrt(1-u*u));
                row[i]=float(v);sum+=v;
            }
            for(int i=0;i<taps;++i)row[i]=float(row[i]/sum);
        }
        clear();
    }
    void clear(){std::fill_n(l,2*taps,0.f);std::fill_n(r,2*taps,0.f);std::fill_n(plug[0],4*taps,0.f);phase=1;at=0;}
    int latency(double host) const{return direct?0:int(std::lround(taps/2*host/native));}
    // pair: the DIRECT OUT pair, or null while nothing is plugged into it.
    void tick(Engine& e,float& left,float& right,float* pair=nullptr){
        if(direct){e.step(left,right,pair);return;}
        for(;phase>=1;phase-=1){
            float a,b,d[2]{};e.step(a,b,pair?d:nullptr);
            l[at]=l[at+taps]=a;r[at]=r[at+taps]=b;
            for(int i=0;i<2;++i)plug[i][at]=plug[i][at+taps]=d[i];
            at=(at+1)%taps;
        }
        const float f=float(phase*phases);
        const int p=std::min(phases-1,int(f));
        const float* k=table.data()+size_t(p)*taps;
        const float* n=k+taps;
        const float t=f-p;
        left=right=0;
        for(int i=0;i<taps;++i){
            const float c=k[i]+t*(n[i]-k[i]);
            left+=c*l[at+i];right+=c*r[at+i];
        }
        if(pair)for(int side=0;side<2;++side){
            pair[side]=0;
            for(int i=0;i<taps;++i)pair[side]+=(k[i]+t*(n[i]-k[i]))*plug[side][at+i];
        }
        phase+=step;
    }
};
}
