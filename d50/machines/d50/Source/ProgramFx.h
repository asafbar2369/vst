#pragma once
#include "DspCommon.h"
#include <array>

namespace dc {
// Program numbers and nominal delays from Roland D-50 Software Synthesizer
// p. 5 and VC-1 XT pp. 22-23. Gate 16 and 26 use the VC-1 values.
// Feedback, tap gains, gate density, room and slap parameters are estimates.
struct ProgramFx {
    enum Kind { room, delay, cross, gated, reverse, slap };
    struct Program { const char* name; Kind kind; int leftMs, rightMs; };
    inline static constexpr Program table[] = {
        {"Small Hall",room,0,0},{"Medium Hall",room,0,0},{"Large Hall",room,0,0},{"Chapel",room,0,0},
        {"Box",room,0,0},{"Metal Room",room,0,0},{"Small Room",room,0,0},{"Medium Room",room,0,0},
        {"Med-Large Room",room,0,0},{"Large Room",room,0,0},
        {"Delay 102",delay,102,102},{"Cross 180",cross,180,180},{"Cross 224",cross,224,224},{"Cross 148/296",cross,148,296},
        {"Short Gate",gated,200,200},{"Long Gate",gated,480,480},
        {"Bright Hall",room,0,0},{"Large Cave",room,0,0},{"Steel Pan",room,0,0},
        {"Delay 248",delay,248,248},{"Delay 338",delay,338,338},{"Cross 157",cross,157,157},
        {"Cross 252",cross,252,252},{"Cross 274/137",cross,274,137},{"Gate",gated,320,320},
        {"Rev Gate 360",reverse,360,360},{"Rev Gate 480",reverse,480,480},
        {"Slap S",slap,60,60},{"Slap M",slap,95,95},{"Slap L",slap,130,130},
        {"Twisted Space",room,0,0},{"Space",room,0,0}
    };
    static_assert(std::size(table)==32);
    DelayLine left,right;
    Reverb space;
    float rate = 48000.f;
    int last = -1;
    static constexpr int taps = 32;
    std::array<float,taps> offsets {}, weights {};
    void prepare(float sr) {
        rate=sr;
        left.prepare(int(sr*.51f)+8);
        right.prepare(int(sr*.51f)+8);
        space.prepare(sr);
        reset();
    }
    void reset() noexcept { last=-1; left.reset(); right.reset(); space.reset(); }
    void process(int index,const float* l,const float* r,float* ol,float* oright,int n) noexcept {
        const auto& p=table[std::clamp(index,0,31)];
        if(index!=last) {
            if(last>=0) { left.reset(); right.reset(); space.reset(); }
            last=index;
            if(p.kind==gated || p.kind==reverse) {
                for(int k=0;k<taps;++k) {
                    float pos=(float(k)+.5f+.31f*std::sin(float(k)*53.f))/float(taps);
                    offsets[size_t(k)]=std::max(1.f,std::round(rate*float(p.leftMs)*.001f*pos));
                    weights[size_t(k)]=(k%3==0 ? -.19f : .15f)*(p.kind==reverse ? pos : 1.f-.45f*pos);
                }
            }
        }
        if(p.kind==room) {
            // Estimated size, RT60 in seconds, damping in Hz and predelay in ms.
            struct Room { float size, decay, damp, pre; };
            static constexpr Room rooms[]={
                {.48f,1.3f,5400,14},{.65f,1.9f,5200,20},{.83f,2.6f,4900,27},{.98f,3.5f,4550,32},
                {.06f,.28f,4200,1},{.12f,.63f,9300,3},{.21f,.55f,5700,4},{.33f,.81f,5100,6},
                {.43f,1.05f,4900,8},{.58f,1.28f,4600,11},{.81f,2.5f,9200,24},{1,4.4f,2800,60},
                {.15f,1.22f,11300,3},{.75f,3.1f,6000,53},{1,4.9f,5500,71}};
            const auto& s=rooms[index<10?index:index<19?index-6:index-17];
            space.process(l,r,ol,oright,n,s.size,s.decay,s.damp,s.pre);
            return;
        }
        const auto dl=std::round(rate*float(p.leftMs)*.001f), dr=std::round(rate*float(p.rightMs)*.001f);
        for(int i=0;i<n;++i) {
            if(p.kind==gated || p.kind==reverse) {
                float a=0,b=0;
                for(int k=0;k<taps;++k) {
                    const auto j=size_t(k);
                    a+=left.read(offsets[j])*weights[j];
                    b+=right.read(offsets[j])*(k%2 ? -weights[j] : weights[j]);
                }
                ol[i]=a; oright[i]=b;
                left.push(l[i]); right.push(r[i]);
            } else {
                const float a=left.read(dl), b=right.read(dr);
                const float feedback=p.kind==slap ? 0.f : .34f;
                left.push(l[i]+feedback*(p.kind==cross ? b:a));
                right.push(r[i]+feedback*(p.kind==cross ? a:b));
                ol[i]=a; oright[i]=b;
            }
        }
    }
};
}
