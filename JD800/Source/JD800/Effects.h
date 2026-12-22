#pragma once
#include "Bank.h"
namespace jd {
struct Effects {
    struct Pole {float y=0; float low(float x,float alpha){return y+=alpha*(x-y);} };
    struct Side {
        std::vector<float> echo,chorus,predelay;float phase[4]{},phFeedback=0,lastDrive=0;Pole low,high,enh,driveTone,cabinet;
    } side[2];
    juce::Reverb verb;
    bool verbReady=false;
    std::array<Byte,6> lastVerb{};
    juce::SingleThreadedIIRFilter eq[2][3];
    std::array<Byte,7> eqSettings{};
    bool eqReady=false;
    juce::SingleThreadedIIRFilter spectrum[2][6];
    std::array<Byte,7> spectrumSettings{};
    bool spectrumReady=false;
    void updateSpectrum(const Byte* settings){
        if(spectrumReady && std::equal(spectrumSettings.begin(),spectrumSettings.end(),settings))return;
        std::copy_n(settings,7,spectrumSettings.begin());
        spectrumReady=true;
        // The hardware exposes five widths. Increasing width broadens the bell.
        constexpr double qByWidth[]={3.0,2.0,1.4142,1.0,.7071};
        double q=qByWidth[std::min<int>(settings[6],4)];
        for(int band=0;band<6;++band){
            double hz=std::min(double(250<<band),sr*.45);
            float gain=juce::Decibels::decibelsToGain(float(int(settings[band])-15));
            auto coefficients=juce::IIRCoefficients::makePeakFilter(sr,hz,q,gain);
            for(auto& channel:spectrum)channel[band].setCoefficients(coefficients);
        }
    }
    static double phaserHz(int value){
        if(value<=25)return 50+10*value;
        if(value==26)return 320;
        if(value<=49)return 350+30*(value-27);
        if(value<=85)return 1100+200*(value-50);
        return 8500+500*(std::min(value,99)-86);
    }
    static double chorusDelayMs(int value){
        if(value<50)return .1*(value+1);
        if(value<60)return 5+.5*(value-49);
        return 10+std::min(value,99)-59;
    }
    void updateEQ(const Patch& p){
        if(eqReady && std::equal(eqSettings.begin(),eqSettings.end(),p.begin()+35))return;
        std::copy_n(p.begin()+35,7,eqSettings.begin());eqReady=true;
        constexpr int midHz[]={200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000};
        constexpr double q[]={.5,1,2,4,9};
        auto gain=[&](int id){return juce::Decibels::decibelsToGain(float(int(p[id])-15));};
        auto freq=[&](double hz){return std::min(hz,sr*.45);};
        auto low=juce::IIRCoefficients::makeLowShelf(sr,freq(p[35]?400:200),.7071,gain(36));
        auto mid=juce::IIRCoefficients::makePeakFilter(sr,freq(midHz[std::min<int>(16,p[37])]),q[std::min<int>(4,p[38])],gain(39));
        auto high=juce::IIRCoefficients::makeHighShelf(sr,freq(p[40]?8000:4000),.7071,gain(41));
        for(auto& channel:eq){channel[0].setCoefficients(low);channel[1].setCoefficients(mid);channel[2].setCoefficients(high);}
    }
    double sr=48000, phase=0,chorusPhase=0;int cursor=0;
    void prepare(double rate) {
        verbReady=false;eqReady=false;spectrumReady=false;for(auto& channel:spectrum)for(auto& band:channel)band.reset();sr=rate;phase=chorusPhase=0;cursor=0;verb.setSampleRate(sr);verb.reset();
        for(auto& s:side){s=Side{};s.echo.resize(int(sr*.65)+8);s.chorus.resize(s.echo.size());s.predelay.resize(s.echo.size());}
    }
    void clearTail(){
        cursor=0;phase=chorusPhase=0;verb.reset();for(auto& channel:spectrum)for(auto& band:channel)band.reset();
        for(auto& channel:eq)for(auto& band:channel)band.reset();
        for(auto& s:side){
            std::fill(s.predelay.begin(),s.predelay.end(),0.f);
            std::fill(s.echo.begin(),s.echo.end(),0.f);std::fill(s.chorus.begin(),s.chorus.end(),0.f);
            std::fill(std::begin(s.phase),std::end(s.phase),0.f);s.phFeedback=0;
            
            s.lastDrive=s.low.y=s.high.y=s.enh.y=s.driveTone.y=s.cabinet.y=0;
        }
    }
    static float tap(const std::vector<float>& line,int index,double back){
        double p=index-std::clamp(back,1.,double(line.size()-2));
        if(p<0)p+=line.size();
        size_t i=size_t(p);
        return line[i]+float(p-i)*(line[(i+1)%line.size()]-line[i]);
    }
    static double delayMs(int v){if(v<50)return .1*(v+1);if(v<60)return 5+.5*(v-49);if(v<90)return 10+(v-59);if(v<106)return 40+10*(v-89);return 200+20*(v-105);}
    void eqOnly(float& l,float& r,const Patch& p){
        updateEQ(p);
        for(auto& band:eq[0])l=band.processSingleSampleRaw(l);
        for(auto& band:eq[1])r=band.processSingleSampleRaw(r);
    }
    void process(float& l,float& r,const Patch& patch) {
        const auto* e=patch.data()+50;
        static const char* orderA[]={"0123","0132","0231","0213","0312","0321","1023","1032","1230","1203","1302","1320","2103","2130","2031","2013","2310","2301","3120","3102","3201","3210","3012","3021"};
        static const char* orderB[]={"012","021","102","120","201","210"};
        // JD-800 I-88. EQ precedes Group A and therefore affects drive.
        eqOnly(l,r,patch);
        float lr[]={l,r};
        phase+= (.1+e[14]*.1)/sr;phase-=std::floor(phase);
        chorusPhase+=(.1+e[34]*.1)/sr;chorusPhase-=std::floor(chorusPhase);
        for(int ch=0;ch<2;++ch){
            auto& s=side[ch];auto& x=lr[ch];
            for(int i=0;i<4;++i) if(e[2+i]) switch(orderA[std::min<int>(23,e[0])][i]){
            case '0':{
                // Approximate the documented dark, bright and fuzz voicings.
                static constexpr float drive[]={8,12,14,16,12,24,36};
                static constexpr float cutoff[]={2600,4500,3200,2800,6400,3500,4800};
                int type=std::min<int>(6,e[10]);
                if(type==5){
                    // FAT DIST (I-96) emphasizes both ends. Use a 4x shaper
                    // with a low shelf and presence boost, not a second dark drive.
                    float bass=s.low.low(x,float(-std::expm1(-6.2831853*240./sr)));
                    float edge=x-s.high.low(x,float(-std::expm1(-6.2831853*1800./sr)));
                    float input=(x+.45f*bass+1.1f*edge)*(1.f+e[11]*.28f);
                    float delta=(input-s.lastDrive)*.25f;
                    float a=float(-std::expm1(-6.2831853*7400./(4*sr)));
                    float total=0;
                    for(int j=1;j<=4;++j){
                        float z=std::tanh(s.lastDrive+delta*j);
                        total+=s.cabinet.low(s.driveTone.low(z,a),a);
                    }
                    s.lastDrive=input;x=total*.25f*e[12]*.005f;
                }else{
                    float saturated=std::tanh(x*(1+drive[type]*e[11]*.03f));
                    float a=float(-std::expm1(-6.2831853*cutoff[type]/sr));
                    x=s.cabinet.low(s.driveTone.low(saturated,a),a)*e[12]*.006f;
                }
                break;}
            case '1':{
                double hz=phaserHz(e[13])*std::exp2(2.*std::sin(6.2831853*phase)*e[15]*.01);
                double tangent=std::tan(3.14159265*std::clamp(hz,20.,sr*.45)/sr);
                float f=float((1.-tangent)/(1.+tangent));
                float wet=x+s.phFeedback*e[16]*.008f;
                for(auto& z:s.phase){float v=z-f*wet;z=wet+f*v;wet=v;}
                s.phFeedback=wet;x+=(wet-x)*e[17]*.01f;break;}
            case '2':{
                updateSpectrum(e+18);for(auto& band:spectrum[ch])x=band.processSingleSampleRaw(x);break;}
            case '3':{auto high=x-s.enh.low(x,float(-std::expm1(-7250./sr)));x+=std::tanh(high*(1+e[25]*.05f))*e[26]*.01f;break;}
            }
        }
        // I-88 and I-94: the first enabled effect sees the mono send.
        // The next receives the summed stereo returns, not another dry copy.
        float dry[]={lr[0],lr[1]};
        float wetBus[2]{};
        float send=.5f*(lr[0]+lr[1]);
        for(int i=0;i<3;++i) if(e[6+i]){
            char fx=orderB[std::min<int>(5,e[1])][i];
            if(fx=='2'){
                // Distinct early/late balance and stereo diffusion per program family.
                constexpr float sizes[]={.46f,.56f,.66f,.79f,.9f,.98f,.71f,.82f,.54f,.4f};
                constexpr float widths[]={.59f,.67f,.82f,.88f,.93f,1,.72f,.91f,.74f,.45f};
                auto type=std::min<int>(9,e[39]);
                juce::Reverb::Parameters v;v.roomSize=std::min(.96f,.1f+.0087f*e[43]*sizes[type]);
                v.width=widths[type];v.damping=1.f-std::min<int>(16,e[42])/16.f;
                float delayed[2],early[2];
                for(int ch=0;ch<2;++ch){
                    auto& line=side[ch].predelay;line[cursor]=send;
                    early[ch]=e[40]?tap(line,cursor,sr*.001*e[40]):send;
                    delayed[ch]=early[ch];
                }
                if(!verbReady||!std::equal(lastVerb.begin(),lastVerb.end(),e+39)){
                    std::copy_n(e+39,6,lastVerb.begin());verbReady=true;
                    v.wetLevel=e[44]/300.f;v.dryLevel=0;verb.setParameters(v);
                }
                verb.processStereo(delayed,delayed+1,1);
                for(int ch=0;ch<2;++ch){
                    wetBus[ch]+=delayed[ch]+early[ch]*e[41]*e[44]*.0001f;
                }
            }else if(fx=='0'){
                float taps[2];
                for(int ch=0;ch<2;++ch){
                    auto& s=side[ch];
                    taps[ch]=tap(s.chorus,cursor,sr*(chorusDelayMs(e[36])*.001+(1+std::sin(chorusPhase*6.283+ch*1.57))*e[35]*.00004));
                    s.chorus[cursor]=send+taps[ch]*std::clamp((int(e[37])-49)*.02f,-.98f,.98f);
                }
                // Approximate chorus crossfeed preserves the mono sum
                // and leaves the independent stereo delay taps intact.
                for(int ch=0;ch<2;++ch)
                    wetBus[ch]+=(.84f*taps[ch]+.16f*taps[1-ch])*e[38]*.01f;
            }else for(int ch=0;ch<2;++ch){
                auto& s=side[ch];
                float center=tap(s.echo,cursor,delayMs(e[27])*sr*.001);
                float edge=tap(s.echo,cursor,delayMs(e[29+2*ch])*sr*.001);
                s.echo[cursor]=send+center*std::clamp((int(e[33])-49)*.02f,-.98f,.98f);
                wetBus[ch]+=center*e[28]*.01f+edge*e[30+2*ch]*.01f;
            }
            send=.5f*(wetBus[0]+wetBus[1]);
        }
        for(int ch=0;ch<2;++ch) {
            float x=dry[ch]+(wetBus[ch]-dry[ch])*std::min<int>(100,e[9])*.01f;
            lr[ch]=x;
        }
        cursor=(cursor+1)%int(side[0].echo.size());l=lr[0];r=lr[1];
    }
};
}

