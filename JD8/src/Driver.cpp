// SPDX-License-Identifier: AGPL-3.0-only
#include "machines/drivers.h"
#include <juce_audio_utils/juce_audio_utils.h>
#ifdef J8_BUILTIN
#include <J8Data.h>
#endif
#include "Output.h"
namespace j8 {
using namespace juce;
static constexpr const char* commonNames[]={
 "Patch level","Low A","High A","Low B","High B","Low C","High C","Low D","High D",
 "Bend down","Bend up","AT bend","Solo","Legato","Portamento","Port mode","Port time","Layer","Active",
 "Low Hz","Low gain","Mid Hz","Mid Q","Mid gain","High Hz","High gain",
 "","","","","","","","",
 "Sequence A","Sequence B","A1","A2","A3","A4","B1","B2","B3","Mix B",
 "Dist type","Drive","Dist level","PH manual","PH rate","PH depth","PH res","PH mix",
 "SP 1","SP 2","SP 3","SP 4","SP 5","SP 6","SP width","EN sens","EN mix",
 "C delay","C level","L delay","L level","R delay","R level","Feedback",
 "CH rate","CH depth","CH delay","CH feed","CH level","RV type","Pre delay","Early","Damp","RV time","RV level",""
};
static constexpr const char* toneNames[]={
 "Velocity","Hold","Rate 1","Delay 1","Fade 1","Wave 1","Offset 1","Trigger 1",
 "Rate 2","Delay 2","Fade 2","Wave 2","Offset 2","Trigger 2",
 "","","Waveform","Coarse","Fine","Random","Key follow","Bender","AT bend","LFO 1","LFO 2","Lever","AT mod",
 "P velo","P time","P key","P L0","P T1","P L1","P T2","P T3","P L2",
 "Mode","Cutoff","Resonance","F key","F touch","F LFO","F depth","F env",
 "FE velo","FE time","FE key","FE T1","FE L1","FE T2","FE L2","FE T3","FE sus","FE T4","FE L4",
 "Bias dir","Bias pt","Bias","Level","A touch","A LFO","A depth",
 "AE velo","AE time","AE key","AE T1","AE L1","AE T2","AE L2","AE T3","AE sus","AE T4"
};
static_assert(std::size(commonNames)==80 && std::size(toneNames)==72);
static int maximum(int i){
    if(i==385)return 200;
    if(i==386)return 100;
    if(i==384)return 63;
    if(i>=96){
        switch((i-96)%72){
          case 0:return 3;
          case 1:case 7:case 13:case 21:case 22:case 41:case 60:return 1;
          case 5:case 11:return 4;
          case 6:case 12:case 36:case 55:return 2;
          case 3:case 9:return 101;
          case 16:return 107;
          case 17:return 96;
          case 20:return 16;
          case 29:case 46:case 57:case 64:return 20;
          case 39:return 40;
          case 56:return 127;
          default:return 100;
        }
    }
    if(i>=17 && i<=24)return 127;
    if((i>=28 && i<=31) || (i>=52 && i<=58) || i==35 || i==40)return 1;
    if(i>=68 && i<=73)return 30;
    switch(i){
      case 25:return 48;case 26:return 12;case 27:return 28;
      case 33:case 34:return 15;
      case 36:case 39:case 41:return 30;
      case 37:case 92:return 16;case 38:return 4;
      case 50:return 23;case 51:return 5;case 60:return 6;case 74:return 2;
      case 64:case 84:case 86:case 93:return 99;
      case 83:case 87:return 98;
      case 77:case 79:case 81:return 125;case 89:return 9;case 90:return 120;
      default:return 100;
    }
}
static String label(int i){
    if(i==385)return "Master tune";
    if(i==386)return "Master volume";
    if(i==384)return "Patch slot";
    if(i<96)return commonNames[i-16];
    int a=(i-96)%72;
    return *toneNames[a]?String::charToString(juce_wchar('A'+(i-96)/72))+" "+toneNames[a]:String();
}
struct Store {
    std::atomic<int> slot{0};
    std::atomic<int> tune{100},volume{100};
    std::atomic<Byte> cells[64][384]{};
    std::atomic<unsigned> resetID{0};
    void put(int n,const Patch& data){
        for(int i=0;i<384;++i)cells[n][i].store(data[i],std::memory_order_relaxed);
    }
    void get(int n,Patch& data)const{
        for(int i=0;i<384;++i)data[i]=cells[n][i].load(std::memory_order_relaxed);
    }
    Bank snapshot()const{Bank b{};for(int n=0;n<64;++n)get(n,b[n]);return b;}
    void load(const Bank& b){for(int n=0;n<64;++n)put(n,b[n]);++resetID;}
    int read(int i)const{return i==386?volume.load():i==385?tune.load():i==384?slot.load():int(cells[slot.load()][i].load());}
    String name(int n)const{
        Patch p;get(n,p);return String::fromUTF8((const char*)p.data(),16).trim();
    }
};
struct Param final: AudioProcessorParameterWithID {
    Store& store;int index,top;
    Param(Store& s,int i):AudioProcessorParameterWithID(ParameterID{"j8_"+String(i),1},j8::label(i)),store(s),index(i),top(maximum(i)){}
    float getValue()const override{return normed(store.read(index));}
    float normed(int x)const{return jlimit(0,top,x)/float(top);}
    void setValue(float v)override{
        if(!std::isfinite(v))return;
        int x=roundToInt(jlimit(0.f,1.f,v)*top);
        if(index==386)store.volume=x;
        else if(index==385)store.tune=x;
        else if(index==384)store.slot=x;
        else {
            auto& row=store.cells[store.slot.load()];
            if(index>=96 && index<384 && (index-96)%72==16)row[index-2]=row[index-1]=0;
            row[index]=Byte(x);
        }
    }
    float getDefaultValue()const override{return index>384?normed(100):index==384?0:normed(initial()[index]);}
    int getNumSteps()const override{return top+1;}
    bool isDiscrete()const override{return true;}
    String getText(float v,int)const override{return String(roundToInt(v*top));}
    float getValueForText(const String& s)const override{return normed(s.getIntValue());}
};
class Instrument final:public AudioProcessor {
public:
    Engine e;
    Output out;
    double hostRate=44100;
    Store store;
    Bank factory{};
    Patch beforeReset{};
    int undoSlot=-1;
    void replacePatch(const Patch& p){
        const int n=store.slot.load();
        store.get(n,beforeReset);undoSlot=n;
        store.put(n,p);++store.resetID;
        updateHostDisplay(AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    }
    void initPatch(){replacePatch(initial());}
    void restoreFactory(){replacePatch(factory[store.slot.load()]);}
    void undoReset(){
        if(undoSlot==store.slot.load()){
            store.put(undoSlot,beforeReset);undoSlot=-1;++store.resetID;
            updateHostDisplay(AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
        }
    }
    std::array<Param*,387> par{};
    std::atomic<float> peakL{0},peakR{0};
    float gain=1;
    MidiKeyboardState keys;
    std::atomic<int> leverX{0},leverY{0};
    bool ready=false;
    int last=-1;
    unsigned version=0;
    explicit Instrument(const lemus::RomSet& rom):
      AudioProcessor(BusesProperties().withOutput("Main",AudioChannelSet::stereo(),true)){
        Bank b;b.fill(initial());
#ifdef J8_BUILTIN
        ignoreUnused(rom);
        for(auto* s:{JDData::a_bin,JDData::b_bin,JDData::c_bin})
            if(!e.waves.add((const Byte*)s,1048576))return;
        if(!e.fx.load((const Byte*)JDData::fx_bin,size_t(JDData::fx_binSize)))return;
        ready=importDT1((const Byte*)JDData::bank_syx,JDData::bank_syxSize,b,0) && e.waves.ready();
#else
        for(auto id:{"ic25","ic26","ic1"}){
            auto* block=rom.find(id);if(!block || !e.waves.add((const Byte*)block->getData(),block->getSize()))return;
        }
        ready=e.waves.ready();
#endif
        factory=b;store.load(b);
        for(int i=16;i<=386;++i)if(label(i).isNotEmpty())addParameter(par[i]=new Param(store,i));
    }
    const String getName()const override{return "Roland JD-800";}
    bool acceptsMidi()const override{return true;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    double getTailLengthSeconds()const override{return 20;}
    bool hasEditor()const override{return true;}
    AudioProcessorEditor* createEditor()override;
    int getNumPrograms()override{return 64;}
    int getCurrentProgram()override{return store.slot;}
    void setCurrentProgram(int n)override{if(unsigned(n)<64)store.slot=n;}
    const String getProgramName(int n)override{return unsigned(n)<64?store.name(n):String();}
    void changeProgramName(int n,const String& s)override{
        if(unsigned(n)>=64)return;
        auto a=s.paddedRight(' ',16);
        for(int i=0;i<16;++i)store.cells[n][i]=Byte(jlimit(32,126,int(a[i])));
    }
    void prepareToPlay(double sr,int)override{hostRate=sr;e.prepare(float(Output::native));out.prepare(sr);setLatencySamples(out.latency(sr));last=-1;keys.reset();gain=store.volume.load()*.01f;}
    void releaseResources()override{e.reset();out.clear();}
    void sync(){
        int n=store.slot;unsigned ver=store.resetID;
        if(last!=n || version!=ver){e.reset();last=n;version=ver;}
        store.get(n,e.patch);
    }
    void processBlock(AudioBuffer<float>& b,MidiBuffer& midi)override{
        ScopedNoDenormals quiet;
        b.clear();if(!ready || !b.getNumChannels()){midi.clear();return;}
        keys.processNextMidiBuffer(midi,0,b.getNumSamples(),true);
        sync();int j=0;
        e.bender=leverX.load()/8192.f;
        e.wheel=leverY.load()/127.f;
        const float target=store.volume.load()*.01f;
        e.tuning=(store.tune.load()-100)*.01f;
        const float smoothing=1-std::exp(-1.f/(.006f*float(hostRate)));
        auto fill=[&](int end){
            for(;j<end;++j){
                float a,d;out.tick(e,a,d);
                gain+=(target-gain)*smoothing;
                a*=gain;d*=gain;
                if(b.getNumChannels()>1){b.setSample(0,j,a);b.setSample(1,j,d);}
                else b.setSample(0,j,(a+d)*.5f);
            }
        };
        for(const auto meta:midi){
            if(meta.numBytes<2 || meta.data[0]>=240)continue;
            fill(jlimit(0,b.getNumSamples(),meta.samplePosition));
            int c=meta.data[0]&15,k=meta.data[1]&127,v=meta.numBytes>=3?meta.data[2]&127:0;
            switch(meta.data[0]&240){
             case 0x80:e.off(c,k);break;
             case 0x90:if(v)e.on(c,k,v/127.f);else e.off(c,k);break;
             case 0xb0:e.cc(c,k,v);break;
             case 0xc0:if(k<64){store.slot=k;sync();}break;
             case 0xd0:e.channel[c].pressure=k/127.f;break;
             case 0xe0:e.channel[c].bend=(128*v+k-8192)/8192.f;break;
            }
        }
        fill(b.getNumSamples());midi.clear();
        const float decay=std::exp(-float(b.getNumSamples())/(float(hostRate)*.22f));
        peakL=std::max(peakL.load()*decay,b.getMagnitude(0,0,b.getNumSamples()));
        peakR=std::max(peakR.load()*decay,b.getMagnitude(b.getNumChannels()-1,0,b.getNumSamples()));
    }
    void getStateInformation(MemoryBlock& state)override{
        auto b=store.snapshot();
        Byte h[]={'J','D','8',2,Byte(store.slot.load()),Byte(store.tune.load()),Byte(store.volume.load())};
        state.replaceAll(h,sizeof h);state.append(b.data(),sizeof b);
    }
    void setStateInformation(const void* ptr,int n)override{
        auto* p=(const Byte*)ptr;
        if(!p || n<5 || std::memcmp(p,"JD8",3) || (p[3]!=1 && p[3]!=2) || p[4]>63)return;
        int size=p[3]==1?5:7;
        if(n!=size+int(sizeof(Bank)) || (size==7 && (p[5]>200 || p[6]>100)))return;
        Bank b{};std::memcpy(b.data(),p+size,sizeof b);
        for(auto& patch:b)for(auto v:patch)if(v>127)return;
        store.tune=size==7?p[5]:100;store.volume=size==7?p[6]:100;
        store.slot=p[4];store.load(b);
    }
};
#include "Design.h"
#include "Panel.h"
AudioProcessorEditor* Instrument::createEditor(){return new Panel(*this);}
}
namespace lemus::drivers {
const MachineInfo& jd800(){
    static const MachineInfo info{"jd800","Roland JD-800","Independent Single mode study",Kind::Instrument,
#ifdef J8_BUILTIN
        {},
#else
        {{"ic25",1048576,"7ac9943f1769913d7bbf95c5cca76ca711179641","d743cec8"},
         {"ic26",1048576,"5c364e3b9c1b206fe94fbaa190caa17b01189937","06098658"},
         {"ic1",1048576,"2861baa9a6f42a1257c241927815ed366becd7dc","5c83e539"}},
#endif
        {},[](const RomSet& r){return std::make_unique<j8::Instrument>(r);}};
    return info;
}
}
