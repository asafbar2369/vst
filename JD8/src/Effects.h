// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Voice.h"

namespace j8 {
struct Delay {
    std::vector<float> cells;
    int pos=0,valid=0;
    void prepare(int n){cells.assign(n+4,0);pos=valid=0;}
    float tap(float t) const{
        int n=int(cells.size());t=limit(t,1,float(n-2));
        int k=int(t),a=pos-k;if(a<0)a+=n;
        if(k>valid)return 0;
        float b=k==valid?0:cells[a?a-1:n-1];
        return cells[a]+(t-k)*(b-cells[a]);
    }
    void push(float x){
        cells[pos]=x;if(++pos==int(cells.size()))pos=0;
        if(valid<int(cells.size()))++valid;
    }
};
// Shapes recovered from the IC31 coefficient sets: first order shelves whose cut is the
// exact inverse of the boost, and peaks that keep the bandwidth of the boosted resonance.
struct Band {
    float b0=1,b1=0,b2=0,a1=0,a2=0,z=0,w=0;
    void raw(float x0,float x1,float pole){b0=x0;b1=x1;a1=-pole;b2=a2=0;}
    void shelf(float hz,float db,float sr,bool high){
        const float p=std::exp(-2*pi*std::min(.45f,hz/sr));
        const float g=std::pow(10.f,-std::abs(db)*.05f),k=high?-1.f:1.f;
        // Cut: unity on the far side, g on the near side, pole p.
        const float far=.5f*(1+p*k),near=.5f*(1-p*k)*g;
        const float n0=far+near,n1=k*(near-far);
        if(db<=0){b0=n0;b1=n1;a1=-p;}
        else{b0=1/n0;b1=-p/n0;a1=n1/n0;}
        b2=a2=0;
    }
    void peak(float hz,float q,float db,float sr){
        const float t=2*pi*std::min(.45f,hz/sr),cs=std::cos(t),alpha=.5f*std::sin(t)/q;
        const float g=std::pow(10.f,std::abs(db)*.05f);
        const float n0=1+alpha*g,n2=1-alpha*g,d0=1+alpha,d2=1-alpha;
        if(db>=0){b0=n0/d0;b2=n2/d0;b1=a1=-2*cs/d0;a2=d2/d0;}
        else{b0=d0/n0;b2=d2/n0;b1=a1=-2*cs/n0;a2=n2/n0;}
    }
    float run(float x){float y=x*b0+z;z=x*b1-y*a1+w;w=x*b2-y*a2;return y;}
};
// Optional coefficient block of the user's own IC31 (0x35F24..0x37CB3). It is never part
// of the source tree. Without it the reverb and distortion fall back to generic models.
struct Firmware {
    static constexpr size_t bytes=0x37CB4-0x35F24;
    std::vector<Byte> rom;
    int word(int a) const{const int i=a-0x5F24;return rom[i]*256+rom[i+1];}
    // 12 bit signed mantissa, 3 bit range.
    static float value(int x){
        static constexpr float range[]={1,2,4,16,1,1,1,1/128.f};
        int m=x&0xfff;if(m&0x800)m-=4096;
        return m/2048.f*range[(x>>12)&7];
    }
    bool load(const Byte* p,size_t n){
        rom.clear();
        if(!p || n!=bytes)return false;
        rom.assign(p,p+n);
        bool ok=true;
        for(int t=0;t<6;++t)ok=ok && word(0x5F24+10*t)==0x5F88+110*t;
        for(int t=0;t<4;++t)ok=ok && word(0x5F24+60+10*t)==0xFFF0+t;
        for(int t=0;t<7;++t){int a=word(0x67BC+2*t);ok=ok && a>=0x67CA && a<=0x68AE;}
        if(!ok)rom.clear();
        return ok;
    }
};
inline float eqWidth(int v){static constexpr float q[]={.514f,1.01f,2.01f,4.f,9.f};return q[std::clamp(v,0,4)];}
// Patch and Special Setup equalizer: low Hz, low gain, mid Hz, Q, mid gain, high Hz, high gain.
inline void equalizer(Band* b,const Byte* e,float sr){
    b[0].shelf(e[0]?434.f:233.f,e[1]-15.f,sr,false);
    b[1].peak(200*std::exp2(e[2]/3.f),eqWidth(e[3]),e[4]-15.f,sr);
    // Firmware 1.01 stores flat coefficients for 8 kHz cuts of 1 to 9 dB.
    const bool flat=e[5] && e[6]>=6 && e[6]<15;
    b[2].shelf(e[5]?10541.f:4186.f,flat?0:e[6]-15.f,sr,true);
}
struct FX {
    float sr=44100,ph=0,chor=0;
    int refresh=0;
    Firmware rom;
    struct Lane {
        Band bands[9],shape[6];
        float all[8]{},previous=0,low=0;
    } lr[2];
    // Group B is a mono chain with a stereo sum of its returns.
    Delay echo,mod,pre,room[8],gate;
    float damp[8]{},inLow=0,inLast=0,feedback=0;
    struct Setup {
        int type=-1,time=-1;
        int length[8]{},tapLine[8]{},tap[8]{},early[2]{},gateTap[24]{};
        float g[8]{},out[8]{},gateGain[24]{},in=0,x0=1,x1=0,y1=0,loop=0;
    } hall;
    bool load(const Byte* p,size_t n){hall=Setup{};return rom.load(p,n);}
    void prepare(float rate){
        sr=rate;refresh=0;ph=chor=0;hall=Setup{};tone={5,5,5};
        for(auto& s:lr)s=Lane{};
        echo.prepare(int(sr*.65f));mod.prepare(int(sr*.07f));pre.prepare(int(sr*.13f));
        gate.prepare(int(sr*.55f));
        for(auto& d:room)d.prepare(int(sr*.13f));
        for(auto& d:thin)d.prepare(int(sr*.03f));
        clear();
    }
    void clear(){
        for(auto& s:lr){
            for(auto& f:s.bands)f.z=f.w=0;
            for(auto& f:s.shape)f.z=f.w=0;
            for(float& a:s.all)a=0;
            s.low=s.previous=0;
        }
        for(float& a:damp)a=0;
        inLow=inLast=feedback=0;
        echo.valid=mod.valid=pre.valid=gate.valid=0;
        for(auto& d:room)d.valid=0;
        for(auto& d:thin)d.valid=0;
        for(auto& side:mixFilter)for(auto& f:side)f.z=f.w=0;
        refresh=0;
    }
    // Effect levels follow 2^(v/100)-1 in the firmware, not a straight line.
    static float level(int v){return std::exp2(norm(v))-1;}
    static float depth(int v){return .922f*level(v);}
    // Manual of the phaser in Hz, and the corner of its eight equal stages.
    static float manual(int v){
        v=std::clamp(v,0,99);
        return v<26?50.f+10*v:v<49?320.f+30*(v-26):v==49?1000.f:v<86?1100.f+200*(v-50):8500.f+500*(v-86);
    }
    void setup(const Patch& p){
        for(auto& s:lr){
            equalizer(s.bands,p.data()+35,sr);
            for(int i=0;i<6;++i)s.bands[i+3].peak(250.f*(1<<i),eqWidth(p[74]),p[68+i]-15.f,sr);
            for(int i=0;i<6;++i){
                auto& f=s.shape[i];
                if(rom.rom.empty()){f.raw(1,0,0);continue;}
                int a=rom.word(0x67BC+2*std::min(6,int(p[60])))+6*i;
                section(f,Firmware::value(rom.word(a)),Firmware::value(rom.word(a+2)),Firmware::value(rom.word(a+4)));
            }
        }
        prepareHall(p[89]%10,std::min(99,int(p[93])));
    }
    // Move a 44.1 kHz first order section to the host rate, keeping its DC and top gains.
    void section(Band& f,float b0,float b1,float a) const{
        if(sr==44100 || a==0){f.raw(b0,b1,a);return;}
        const float dc=(b0+b1)/(1-a),top=(b0-b1)/(1+a),q=std::pow(std::max(a,1.e-4f),44100/sr);
        const float u=dc*(1-q),v=top*(1+q);
        f.raw(.5f*(u+v),.5f*(u-v),q);
    }
    int samples(int n) const{return std::max(1,int(std::lround(n*sr/44100)));}
    // Delay lines are recovered from the write and read addresses of the reverb microcode.
    void prepareHall(int type,int time){
        if(rom.rom.empty() || (hall.type==type && hall.time==time))return;
        const bool clearLines=hall.type!=type;
        Setup h;h.type=type;h.time=time;
        if(type>=6){
            for(int i=0;i<24;++i){
                h.gateTap[i]=samples(rom.word(0x6934+48*time+2*i)-37888);
                h.gateGain[i]=Firmware::value(rom.word(0x7BF4+48*(type-6)+2*i));
            }
            static constexpr int n[]={317,189,45,129};
            for(int i=0;i<4;++i)h.length[i]=samples(n[i]);
        }else{
            const int list=rom.word(0x5F24+10*type);
            auto at=[&](int i){return rom.word(list+2*i);};
            // Write and read positions, in signal order: three diffusers, loop A, loop B.
            static constexpr int wr[]={2,4,6,8,10,14,16,20,22,26,28},rd[]={3,5,7,9,13,15,19,21,25,27,31};
            static constexpr int order[]={3,4,5,6,7,8,9,10};
            for(int i=0;i<8;++i)h.length[i]=samples(at(rd[order[i]])-at(wr[order[i]]));
            for(int i=0;i<3;++i)diffuser[i]=samples(at(rd[i])-at(wr[i]));
            static constexpr int taps[]={11,17,23,29,12,18,24,30};
            for(int i=0;i<8;++i){
                int line=0;
                for(int k=0;k<8;++k)if(at(wr[order[k]])<=at(taps[i]))line=k;
                h.tapLine[i]=line;h.tap[i]=samples(at(taps[i])-at(wr[order[line]]));
            }
            h.early[0]=samples(at(0)-0x7800);h.early[1]=samples(at(1)-0x7800);
            auto gain=[&](int i){return Firmware::value(at(32+i));};
            h.in=gain(0);
            h.g[0]=gain(2);h.g[1]=gain(4);h.g[2]=gain(6);
            h.g[3]=gain(8);h.g[4]=gain(10);h.g[5]=gain(12);h.g[6]=gain(14);
            static constexpr int outs[]={15,17,19,21,16,18,20,22};
            // Left uses 95, 96, A1, A2. Right uses B5, B6, C6, C7.
            for(int i=0;i<8;++i)h.out[i]=gain(outs[i]);
            static constexpr int timeBase[]={0x621C,0x62E4,0x63AC,0x6474,0x653C,0x6604};
            h.loop=Firmware::value(rom.word(timeBase[type]+2*time));
            h.x0=Firmware::value(rom.word(0x5F24+10*type+2));
            h.x1=Firmware::value(rom.word(0x5F24+10*type+4));
            h.y1=Firmware::value(rom.word(0x5F24+10*type+6));
        }
        if(clearLines){for(auto& d:room)d.valid=0;for(auto& d:thin)d.valid=0;for(float& a:damp)a=0;gate.valid=0;}
        hall=h;
    }
    Delay thin[4];
    int diffuser[4]{};
    // JD-800 owner manual I-108. Continuous numbering across step changes.
    static float tapTime(int v){
        v=std::clamp(v,0,125);
        return .001f*(v<50?.1f*(v+1):v<60?5+.5f*(v-49):v<90?10.f+(v-59):
                       v<106?40.f+10*(v-89):200.f+20*(v-105));
    }
    static float decay(int v,int type){
        v=std::clamp(v,0,99);
        if(type>5)return .005f*(1+v);
        return v<80?.1f*(v+1):v<96?8.f+.5f*(v-79):16.f+(v-95);
    }
    // One pole low-pass with -3 dB exactly at the panel frequency, as in the IC31 table.
    float damping(int v) const{
        if(v>=16)return 0;
        const float c=2-std::cos(2*pi*std::min(.49f,500*std::exp2(v/3.f)/sr));
        return c-std::sqrt(c*c-1);
    }
    static float allpass(Delay& d,int n,float g,float x){
        const float y=d.tap(float(n)),v=x-g*y;d.push(v);return y+g*v;
    }
    void reverb(float x,const Patch& p,float& l,float& r){
        const int type=p[89]%10;
        const float wet=level(p[94]),early=level(p[91]),a=damping(p[92]);
        const float wait=1+sr*.001f*p[90];
        if(rom.rom.empty()){model(x,p,l,r);return;}
        if(type>=6){
            pre.push(x);
            float s=pre.tap(wait);
            for(int i=0;i<4;++i)s=allpass(thin[i],hall.length[i],.6f,s);
            gate.push(s);
            l=r=0;
            for(int i=0;i<12;++i){
                l+=gate.tap(float(hall.gateTap[i]))*hall.gateGain[i];
                r+=gate.tap(float(hall.gateTap[i+12]))*hall.gateGain[i+12];
            }
            l*=.5f*wet;r*=.5f*wet;return;
        }
        inLow=hall.x0*x+hall.x1*inLast+hall.y1*inLow;inLast=x;
        pre.push(inLow);
        float s=pre.tap(wait)*hall.in;
        for(int i=0;i<3;++i)s=allpass(thin[i],diffuser[i],hall.g[i],s);
        for(int k=0;k<2;++k){
            const int n=4*k;
            damp[k]=(1-a)*room[n+3].tap(float(hall.length[n+3]))+a*damp[k];
            float y=allpass(room[n],hall.length[n],hall.g[3+2*k],s+hall.loop*damp[k]);
            // The next lines read the previous pass before they are written.
            const float d=room[n+1].tap(float(hall.length[n+1]));
            room[n+1].push(y);
            y=allpass(room[n+2],hall.length[n+2],hall.g[4+2*k],d);
            room[n+3].push(y);
        }
        l=r=0;
        for(int i=0;i<4;++i){
            l+=room[hall.tapLine[i]].tap(float(hall.tap[i]))*hall.out[i];
            r+=room[hall.tapLine[i+4]].tap(float(hall.tap[i+4]))*hall.out[i+4];
        }
        l=l*wet+early*pre.tap(float(hall.early[0]));
        r=r*wet+early*pre.tap(float(hall.early[1]));
    }
    // Generic four line network for builds without IC31.
    void model(float x,const Patch& p,float& l,float& r){
        pre.push(x);
        const float s=pre.tap(1+sr*.001f*p[90]),wet=level(p[94]),a=damping(p[92]);
        const int type=p[89]%10;
        const float rt=decay(p[93],type);
        if(type>=6){
            gate.push(s);
            float out[2]{};
            for(int side=0;side<2;++side)for(int k=1;k<=16;++k){
                float t=(k-.2f*side)/16.f;
                float shape=type==6?1.f:type==7?t*t:((side==0)==(type==8)?t:1-t);
                out[side]+=gate.tap(t*rt*sr)*shape*((k%3)==0?-.26f:.26f);
            }
            l=out[0]*wet;r=out[1]*wet;return;
        }
        constexpr float length[]={.0307f,.0371f,.0411f,.0473f};
        const float size=.7f+.18f*(type/2);
        float u[4],sum=0;
        for(int i=0;i<4;++i){
            const float time=length[i]*size;
            damp[i]=(1-a)*room[i].tap(time*sr)+a*damp[i];
            u[i]=damp[i]*std::exp(-6.90776f*time/rt);sum+=u[i];
        }
        for(int i=0;i<4;++i)room[i].push(s*.34f+u[i]-.5f*sum);
        const float early=level(p[91]);
        l=wet*.8f*(u[0]-u[1]+u[2])+early*pre.tap(sr*.05f);
        r=wet*.8f*(u[0]+u[1]-u[3])+early*pre.tap(sr*.08f);
    }
    static float triangle(float p){return 1-4*std::abs(p-.5f);}
    float insert(Lane& s,float x,char effect,const Patch& p){
        switch(effect){
          case 'D': {
            for(int i=0;i<3;++i)x=s.shape[i].run(x);
            // The drive word spans 0.1 to 1. The input gain fits three distorted presets of the
            // Roland Cloud plug-in, the clip curve is an estimate.
            x*=250*(.1f+.9f*norm(p[61]));
            x=p[60]<3?std::tanh(x):limit(x,-1,1);
            for(int i=3;i<6;++i)x=s.shape[i].run(x);
            return x*level(p[62])*(1/9.f);
          }
          case 'P': {
            const float c=std::tan(pi*std::min(.45f,phaserHz/sr))/.19891f;
            const float a=limit((1-c)/(1+c)-.5f*depth(p[65])*(1+triangle(ph)),-.95f,.99f);
            float y=x+.9f*level(p[66])*s.previous;
            for(auto& z:s.all){float tmp=z-a*y;z=y+a*tmp;y=tmp;}
            s.previous=y;return x+level(p[67])*y;
          }
          case 'S':for(int i=3;i<9;++i)x=s.bands[i].run(x);return x;
          default:s.low+=(1-std::exp(-2*pi*3000/sr))*(x-s.low);
            return x+.6f*level(p[76])*std::tanh((x-s.low)*(1+8*level(p[75])));
        }
    }
    float phaserHz=500;
    void chorus(float in,const Patch& p,float& l,float& r){
        const float lfo=triangle(chor),wait=tapTime(std::min(99,int(p[86]))),swing=.0035f*depth(p[85]);
        const float a=mod.tap(sr*(wait+swing*(1+lfo))),b=mod.tap(sr*(wait+swing*(1-lfo)));
        mod.push(in+limit((p[87]-49)*.02f,-.98f,.98f)*b);
        // .53 fits the stereo width and spectrum of the Roland Cloud presets.
        l=.53f*level(p[88])*a;r=.53f*level(p[88])*b;
    }
    void delay(float in,const Patch& p,float& l,float& r){
        const float a=echo.tap(sr*tapTime(p[77]));
        l=a*level(p[78])+echo.tap(sr*tapTime(p[79]))*level(p[80]);
        r=a*level(p[78])+echo.tap(sr*tapTime(p[81]))*level(p[82]);
        echo.push(in+limit((p[83]-49)*.02f,-.98f,.98f)*a);
    }
    // The constant .71 on the returns of group B is an estimate from the stereo width of 64
    // public hardware recordings.
    static constexpr float returns=.71f;
    // MIX OUT filter, manual III-8: bass about 400 Hz, mid about 1 kHz, treble about 4 kHz.
    // Both shelves follow the coefficient tables of firmware 1.01 within one bit, 1 dB a step.
    // The table of the mid band was not found: its width and its step are estimates.
    Band mixFilter[2][3];
    std::array<Byte,3> tone{5,5,5};
    void mixOut(float& l,float& r,const Byte* t){
        if(t[0]==5 && t[1]==5 && t[2]==5 && tone[0]==5 && tone[1]==5 && tone[2]==5)return;
        if(t[0]!=tone[0] || t[1]!=tone[1] || t[2]!=tone[2]){
            std::copy_n(t,3,tone.begin());
            for(auto& f:mixFilter){
                f[0].shelf(434,t[2]-5.f,sr,false);f[1].peak(1000,1.01f,t[1]-5.f,sr);f[2].shelf(4186,t[0]-5.f,sr,true);
            }
        }
        for(auto& f:mixFilter[0])l=f.run(l);
        for(auto& f:mixFilter[1])r=f.run(r);
    }
    // sw: the unit's master switches for chorus, delay and reverb (manual III-9).
    void tick(float& left,float& right,const Patch& p,const Byte* sw=nullptr){
        static constexpr const char* A[]={"DPSE","DPES","DSEP","DSPE","DEPS","DESP",
            "PDSE","PDES","PSED","PSDE","PEDS","PESD","SPDE","SPED","SDEP","SDPE","SEPD","SEDP",
            "EPSD","EPDS","ESDP","ESPD","EDPS","EDSP"};
        static constexpr const char* B[]={"CDR","CRD","DCR","DRC","RCD","RDC"};
        if(refresh++%64==0){refresh=1;phaserHz=manual(p[63]);setup(p);}
        ph+=(.1f+.1f*p[64])/sr;if(ph>=1)--ph;
        chor+=(.1f+.1f*p[84])/sr;if(chor>=1)--chor;
        for(int side=0;side<2;++side){
            auto& s=lr[side];float& x=side?right:left;
            for(int i=0;i<3;++i)x=s.bands[i].run(x);
            for(int i=0;i<4;++i)if(p[52+i])x=insert(s,x,A[p[50]%24][i],p);
        }
        float chain=.5f*(left+right),wet[2]{};
        for(int i=0;i<3;++i)if(p[56+i]){
            const char kind=B[p[51]%6][i];
            if(sw && !sw[kind=='C'?0:kind=='D'?1:2])continue;
            float l=0,r=0;
            if(kind=='C')chorus(chain,p,l,r);
            else if(kind=='D')delay(chain,p,l,r);
            else reverb(chain,p,l,r);
            wet[0]+=l;wet[1]+=r;chain+=.5f*(l+r);
        }
        // Balance: both sides stay at full level in the middle.
        const float mix=norm(p[59]),dry=std::min(1.f,2-2*mix),fx=returns*std::min(1.f,2*mix);
        left=limit(left*dry+wet[0]*fx,-1,1);
        right=limit(right*dry+wet[1]*fx,-1,1);
    }
    // Multi mode, manual II-31: one chorus, one delay and one reverb shared by all Parts, fed by
    // the sends REV, CHO+REV and DLY+REV. The reverb hears a send together with its chorus or
    // delay, in the order group B uses in Single mode.
    void shared(const float* send,const Patch& p,const Byte* sw,float& l,float& r){
        if(refresh++%64==0){refresh=1;prepareHall(p[89]%10,std::min(99,int(p[93])));}
        chor+=(.1f+.1f*p[84])/sr;if(chor>=1)--chor;
        float hall=send[0]+send[1]+send[2],a=0,b=0;
        l=r=0;
        if(sw[0]){chorus(send[1],p,a,b);l+=a;r+=b;hall+=.5f*(a+b);}
        if(sw[1]){delay(send[2],p,a,b);l+=a;r+=b;hall+=.5f*(a+b);}
        if(sw[2]){reverb(hall,p,a,b);l+=a;r+=b;}
        l*=returns;r*=returns;
    }
};
}
