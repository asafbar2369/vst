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
struct Band {
    float b0=1,b1=0,b2=0,a1=0,a2=0,z=0,w=0;
    void tune(float hz,float q,float db,float sr,int shelf=0){
        float t=2*pi*std::min(.45f,hz/sr),cs=std::cos(t),s=std::sin(t);
        float A=std::exp2(limit(db,-18,18)/12.0412f),alpha=.5f*s/q;
        float d=1+alpha/A;
        if(!shelf){
            b0=(1+alpha*A)/d;b1=a1=-2*cs/d;b2=(1-alpha*A)/d;a2=(1-alpha/A)/d;
        }else{
            float c=cs*shelf,u=A+1,v=A-1,h=std::sqrt(2*A)*s;
            d=u-v*c+h;
            b0=A*(u+v*c+h)/d;b1=-2*shelf*A*(v+u*c)/d;b2=A*(u+v*c-h)/d;
            a1=2*shelf*(v-u*c)/d;a2=(u-v*c-h)/d;
        }
    }
    float run(float x){float y=x*b0+z;z=x*b1-y*a1+w;w=x*b2-y*a2;return y;}
};
struct FX {
    float sr=44100,ph=0,chor=0;
    int refresh=0;
    struct Lane {
        Band bands[9];
        float all[6]{},previous=0,low=0,damp[4]{};
        Delay echo,mod,pre,room[4],gate;
    } lr[2];
    void prepare(float rate){
        sr=rate;refresh=0;ph=chor=0;
        for(auto& s:lr){
            s=Lane{};
            s.echo.prepare(int(sr*1.2f));s.mod.prepare(int(sr*.06f));s.pre.prepare(int(sr*.15f));
            s.gate.prepare(int(sr*.55f));
            for(auto& d:s.room)d.prepare(int(sr*.11f));
        }
    }
    void clear(){
        for(auto& s:lr){
            for(auto& f:s.bands)f.z=f.w=0;
            for(float& a:s.all)a=0;
            for(float& a:s.damp)a=0;
            s.low=s.previous=0;
            s.echo.valid=s.mod.valid=s.pre.valid=s.gate.valid=0;
            for(auto& d:s.room)d.valid=0;
        }
        refresh=0;
    }
    void setup(const Patch& p){
        constexpr float q[]={.5f,1,2,4,9};
        for(auto& s:lr){
            s.bands[0].tune(p[35]?400.f:200.f,1,p[36]-15.f,sr,-1);
            s.bands[1].tune(200*std::exp2(p[37]/3.f),q[std::min(4,int(p[38]))],p[39]-15.f,sr);
            s.bands[2].tune(p[40]?8000.f:4000.f,1,p[41]-15.f,sr,1);
            for(int i=0;i<6;++i)s.bands[i+3].tune(125.f*(1<<i),.6f+.5f*p[74],p[68+i]-15.f,sr);
        }
    }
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
    float room(Lane& s,float x,const Patch& p,int side){
        s.pre.push(x);
        float early=s.pre.tap(1+sr*.001f*p[90]);
        float u[4],sum=0;
        constexpr float length[]={.0307f,.0371f,.0411f,.0473f};
        float size=.55f+.14f*(p[89]%8),rt=decay(p[93],p[89]);
        float pole=p[92]>=16?1.f:1.f-std::exp(-2*pi*500*std::exp2(p[92]/3.f)/sr);
        if(p[89]>=6){
            s.gate.push(early);
            float bloom=0;
            for(int k=1;k<=16;++k){
                float a=(k-.2f*side)/16.f;
                float shape=p[89]==6?1.f-.45f*a:p[89]==7?a:((side==0)==(p[89]==8)?a:1-a);
                bloom+=s.gate.tap(a*a*rt*sr)*shape*((k%3)==0?-.26f:.26f);
            }
            s.damp[0]+=pole*(bloom-s.damp[0]);
            return x+norm(p[94])*(s.damp[0]+norm(p[91])*early*.45f);
        }
        for(int i=0;i<4;++i){
            float time=length[i]*size+.00083f*side;
            float a=s.room[i].tap(time*sr);
            s.damp[i]+=pole*(a-s.damp[i]);
            u[i]=s.damp[i]*std::exp(-6.90776f*time/rt);sum+=u[i];
        }
        for(int i=0;i<4;++i)s.room[i].push(early*.34f+u[i]-.5f*sum);
        return x+norm(p[94])*(sum*.55f+norm(p[91])*s.pre.tap(1+sr*(.011f+.001f*p[90])));
    }
    float insert(Lane& s,float x,char effect,const Patch& p){
        switch(effect){
          case 'D': {
            float drive=1+norm(p[61])*(4+3*p[60]);
            return norm(p[62])*std::tanh(x*drive);
          }
          case 'P': {
            float a=limit(.93f-.6f*norm(p[63])-.32f*norm(p[65])*std::sin(2*pi*ph),-.95f,.96f);
            float y=x+.82f*norm(p[66])*s.previous;
            for(auto& z:s.all){float tmp=z-a*y;z=y+a*tmp;y=tmp;}
            s.previous=y;return x+norm(p[67])*y;
          }
          case 'S':for(int i=3;i<9;++i)x=s.bands[i].run(x);return x;
          default:s.low+=std::min(.9f,15000/sr)*(x-s.low);
            return x+.3f*norm(p[76])*std::tanh((x-s.low)*(1+8*norm(p[75])));
        }
    }
    void tick(float& left,float& right,const Patch& p){
        static constexpr const char* A[]={"DPSE","DPES","DSEP","DSPE","DEPS","DESP",
            "PDSE","PDES","PSED","PSDE","PEDS","PESD","SPDE","SPED","SDEP","SDPE","SEPD","SEDP",
            "EPSD","EPDS","ESDP","ESPD","EDPS","EDSP"};
        static constexpr const char* B[]={"CDR","CRD","DCR","DRC","RCD","RDC"};
        if(refresh++%64==0){refresh=1;setup(p);}
        ph+=(.1f+.1f*p[64])/sr;if(ph>=1)--ph;
        chor+=(.1f+.1f*p[84])/sr;if(chor>=1)--chor;
        float wet[2]{};
        for(int side=0;side<2;++side){
            auto& s=lr[side];float& y=side?right:left;
            float x=y;
            for(int i=0;i<3;++i)x=s.bands[i].run(x);
            for(int i=0;i<4;++i)if(p[52+i])x=insert(s,x,A[p[50]%24][i],p);
            float dry=x;
            for(int i=0;i<3;++i)if(p[56+i]){
                switch(B[p[51]%6][i]){
                  case 'C': {
                    float lfo=std::sin(2*pi*chor+side*pi*.5f);
                    float d=s.mod.tap(sr*(tapTime(std::min(99,int(p[86])))+.0035f*norm(p[85])*(1+lfo)));
                    s.mod.push(x+limit((p[87]-49)*.02f,-.98f,.98f)*d);x+=norm(p[88])*d;break;
                  }
                  case 'D': {
                    float a=s.echo.tap(sr*tapTime(p[77])),b=s.echo.tap(sr*tapTime(p[79+side*2]));
                    s.echo.push(x+limit((p[83]-49)*.02f,-.98f,.98f)*a);
                    x+=a*norm(p[78])+b*norm(p[80+side*2]);break;
                  }
                  default:x=room(s,x,p,side);
                }
            }
            float mix=norm(p[59]);
            wet[side]=(x-dry)*mix*.72f;
            y=dry*(1-mix);
        }
        // Estimated stereo crossfeed on effect returns only.
        left=limit(left+.92f*wet[0]+.08f*wet[1],-1,1);
        right=limit(right+.92f*wet[1]+.08f*wet[0],-1,1);
    }
};
}
