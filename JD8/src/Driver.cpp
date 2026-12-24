// SPDX-License-Identifier: AGPL-3.0-only
#include "machines/drivers.h"
#include <juce_audio_utils/juce_audio_utils.h>
#ifdef J8_BUILTIN
#include <J8Data.h>
#endif
#include "Output.h"
#include "JackBoard.h"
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
// Settings outside the patches, after the 64 patches, slot, tune and volume. They follow the unit's
// own system and part areas (manual V-60 and V-61). Special Setup bytes start at setupID: they are
// edited in the windows and by SysEx, and are not host parameters.
enum ID {
    modeID=387,partID,analogID,systemID,partsID=systemID+systemBytes-1,programID=partsID+partBytes-1,
    endID=programID+5,setupID=1000
};
inline int extraMaximum(int i){
    if(i==modeID || i==analogID)return 1;
    if(i==partID)return 5;
    if(i<partsID)return systemMaximum(i-systemID+1);
    if(i<programID)return partMaximum(i-partsID);
    return 63;
}
inline int extraDefault(int i){
    if(i<systemID)return 0;
    if(i<partsID){
        const int a=i-systemID+1;
        return a<4?5:a<7?1:initial()[a-7+77];
    }
    if(i<programID){
        // Factory channels, manual II-8: Parts 1 to 5 on 1 to 5 and the Special Part on 10.
        // Level, pan and sends are this program's own starting point.
        const int a=i-partsID;
        if(a>=30)return a==30?100:a==31?9:0;
        static constexpr int m[]={100,30,0,0,1,50};
        return a%6==2?a/6:m[a%6];
    }
    return i-programID;
}
static String noteName(int key){return MidiMessage::getMidiNoteName(key,true,true,4);}
static String extraLabel(int i){
    if(i==modeID)return "Multi mode";
    if(i==partID)return "Current part";
    if(i==analogID)return "Analog output";
    if(i<partsID)return StringArray{"MIX treble","MIX mid","MIX bass","Chorus master","Delay master","Reverb master",
        "Multi C delay","Multi C level","Multi L delay","Multi L level","Multi R delay","Multi R level","Multi feedback",
        "Multi CH rate","Multi CH depth","Multi CH delay","Multi CH feed","Multi CH level",
        "Multi RV type","Multi pre delay","Multi early","Multi damp","Multi RV time","Multi RV level"}[i-systemID];
    if(i<programID){
        const int a=i-partsID;
        if(a>=30)return StringArray{"Special level","Special channel","Special output"}[a-30];
        return "Part "+String(a/6+1)+" "+StringArray{"level","pan","channel","output","FX mode","FX level"}[a%6];
    }
    return "Part "+String(i-programID+1)+" patch";
}
static int maximum(int i){
    if(i>=setupID)return specialMaximum(i-setupID);
    if(i>=modeID)return extraMaximum(i);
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
    if(i>=setupID){
        const int a=i-setupID;
        if(a<specialHead)return "Setup "+StringArray{"low Hz","low gain","mid Hz","mid Q","mid gain","high Hz","high gain","bend down","bend up","AT bend"}[a];
        const int k=(a-specialHead)/keyStride,b=(a-specialHead)%keyStride;
        const String key=noteName(36+k)+" ";
        if(b>=keyHead)return key+toneNames[b-keyHead];
        return key+(b<10?String("name"):StringArray{"mute group","no sustain","pan","FX mode","FX level",""}[b-10]);
    }
    if(i>=modeID)return extraLabel(i);
    if(i==385)return "Master tune";
    if(i==386)return "Master volume";
    if(i==384)return "Patch slot";
    if(i<96)return commonNames[i-16];
    int a=(i-96)%72;
    return *toneNames[a]?String::charToString(juce_wchar('A'+(i-96)/72))+" "+toneNames[a]:String();
}
// The value of a setting outside the patches, as the unit names it.
static String valueText(int id,int v){
    static const StringArray sends{"DRY","REV","CHO+REV","DLY+REV"};
    auto pan=[](int x){return x==30?String("00"):x<30?"L"+String(30-x):String(x-30)+"R";};
    if(id>=setupID){
        const int a=id-setupID;
        if(a<specialHead){
            if(a==1 || a==4 || a==6)return String(v-15)+" dB";
            if(a==9)return String(v>1?v-14:v?-24:-36);
            if(a==0)return v?"400 Hz":"200 Hz";
            if(a==5)return v?"8 kHz":"4 kHz";
            return String(v);
        }
        switch((a-specialHead)%keyStride){
            case 10:return v?String::charToString(juce_wchar('A'+v-1)):String("OFF");
            case 11:return v?"NO SUSTAIN":"SUSTAIN";
            case 12:return pan(v);
            case 13:return sends[v&3];
            default:return String(v);
        }
    }
    if(id==partID)return v==5?String("Special"):String(v+1);
    if(id>=programID)return String(11+10*(v/8)+v%8);
    if(id>=partsID){
        const int a=id-partsID,b=a<30?a%6:a==30?0:a==31?2:3;
        return b==1?pan(v):b==2?(v>15?String("OFF"):String(v+1)):b==3?String(v?"DIR":"MIX"):b==4?sends[v&3]:String(v);
    }
    if(id<systemID+3 && id>=systemID)return String(v-5);
    if(id<systemID+6)return v?"ON":"OFF";
    return String(v);
}
struct Store {
    std::atomic<int> slot{0};
    std::atomic<int> tune{100},volume{100};
    std::atomic<Byte> cells[64][384]{};
    std::atomic<Byte> extra[endID-modeID]{};
    std::atomic<Byte> setup[specialBytes]{};
    std::atomic<unsigned> resetID{0};
    // The key whose Special Setup is on the panel, C2 to C7.
    std::atomic<int> key{0};
    Store(){for(int i=modeID;i<endID;++i)extra[i-modeID]=Byte(extraDefault(i));putSetup(initialSpecial());}
    void put(int n,const Patch& data){
        for(int i=0;i<384;++i)cells[n][i].store(data[i],std::memory_order_relaxed);
    }
    void get(int n,Patch& data)const{
        for(int i=0;i<384;++i)data[i]=cells[n][i].load(std::memory_order_relaxed);
    }
    void putSetup(const Special& s){for(int i=0;i<specialBytes;++i)setup[i].store(s[i],std::memory_order_relaxed);}
    void getSetup(Special& s)const{for(int i=0;i<specialBytes;++i)s[i]=setup[i].load(std::memory_order_relaxed);}
    int ex(int i)const{return extra[i-modeID].load(std::memory_order_relaxed);}
    bool multi()const{return ex(modeID)!=0;}
    // The panel edits the tone of a key while the Special Part is the current Part.
    bool special()const{return multi() && ex(partID)==specialPart;}
    Bank snapshot()const{Bank b{};for(int n=0;n<64;++n)get(n,b[n]);return b;}
    void load(const Bank& b){for(int n=0;n<64;++n)put(n,b[n]);++resetID;}
    Memory memory()const{
        Memory m;m.bank=snapshot();getSetup(m.special);
        m.system[0]=Byte(std::clamp(tune.load()-50,0,100));
        for(int i=1;i<systemBytes;++i)m.system[i]=Byte(ex(systemID+i-1));
        for(int i=0;i<partBytes-1;++i)m.parts[i]=Byte(ex(partsID+i));
        return m;
    }
    void load(const Memory& m,int what){
        if(what&loadedSetup)putSetup(m.special);
        if(what&loadedSystem){
            tune=50+m.system[0];
            for(int i=1;i<systemBytes;++i)extra[systemID+i-1-modeID]=m.system[i];
        }
        if(what&loadedParts)for(int i=0;i<partBytes-1;++i)extra[partsID+i-modeID]=m.parts[i];
        if(what&loadedPatches)load(m.bank);else ++resetID;
    }
    int read(int i)const{
        if(i>=setupID)return setup[i-setupID].load();
        if(i>=modeID)return ex(i);
        return i==386?volume.load():i==385?tune.load():i==384?slot.load():int(cells[slot.load()][i].load());
    }
    // The current Part and the slot being edited always hold the same patch.
    void write(int i,int x){
        if(i>=setupID){
            const int a=i-setupID,b=(a-specialHead)%keyStride;
            if(a>=specialHead && b==keyHead+16)setup[a-2]=setup[a-1]=0;
            setup[a]=Byte(x);
        }
        else if(i>=modeID){
            extra[i-modeID]=Byte(x);
            const int part=ex(partID);
            if(multi() && part<5){
                if(i==modeID || i==partID)slot=ex(programID+part);
                else if(i==programID+part)slot=x;
            }
        }
        else if(i==386)volume=x;
        else if(i==385)tune=x;
        else if(i==384){
            slot=x;
            if(multi() && ex(partID)<5)extra[programID+ex(partID)-modeID]=Byte(x);
        }
        else {
            auto& row=cells[slot.load()];
            if(i>=96 && (i-96)%72==16)row[i-2]=row[i-1]=0;
            row[i]=Byte(x);
        }
    }
    String name(int n)const{
        Patch p;get(n,p);return String::fromUTF8((const char*)p.data(),16).trim();
    }
    String keyName(int k)const{
        char c[11]{};for(int i=0;i<10;++i)c[i]=char(setup[keyAt(k)+i].load());
        return String::fromUTF8(c).trim();
    }
};
struct Param final: AudioProcessorParameterWithID {
    Store& store;int index,top;
    Param(Store& s,int i):AudioProcessorParameterWithID(ParameterID{"j8_"+String(i),1},j8::label(i)),store(s),index(i),top(maximum(i)){}
    float getValue()const override{return normed(store.read(index));}
    float normed(int x)const{return jlimit(0,top,x)/float(top);}
    void setValue(float v)override{
        if(!std::isfinite(v))return;
        store.write(index,roundToInt(jlimit(0.f,1.f,v)*top));
    }
    float getDefaultValue()const override{return index>=modeID?normed(extraDefault(index)):index>384?normed(100):index==384?0:normed(initial()[index]);}
    int getNumSteps()const override{return top+1;}
    bool isDiscrete()const override{return true;}
    String getText(float v,int)const override{
        const int x=roundToInt(v*top);return index>=modeID?valueText(index,x):String(x);
    }
    float getValueForText(const String& s)const override{
        if(index>=modeID)for(int x=0;x<=top;++x)if(valueText(index,x).equalsIgnoreCase(s.trim()))return normed(x);
        return normed(s.getIntValue());
    }
};
class Instrument final:public AudioProcessor,private AsyncUpdater {
public:
    Engine e;
    Output out;
    double hostRate=44100;
    Store store;
    Bank factory{};
    Memory beginning;
    Patch beforeReset{};
    std::array<Byte,keyStride> beforeKey{};
    int undoSlot=-1,undoKey=-1;
    // The text a DT1 to the display area shows (manual V-64), and how often one arrived.
    std::atomic<char> display[45]{};
    std::atomic<unsigned> displayed{0};
    void changed(){updateHostDisplay(AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));}
    void replacePatch(const Patch& p){
        const int n=store.slot.load();
        store.get(n,beforeReset);undoSlot=n;undoKey=-1;
        store.put(n,p);++store.resetID;changed();
    }
    // With the Special Part on the panel, INIT, UNDO and FACTORY act on the key instead.
    void replaceKey(const Special& from){
        const int k=store.key.load(),at=keyAt(k);
        for(int i=0;i<keyStride;++i){beforeKey[i]=store.setup[at+i];store.setup[at+i]=from[at+i];}
        undoKey=k;undoSlot=-1;changed();
    }
    void initPatch(){if(store.special())replaceKey(initialSpecial());else replacePatch(initial());}
    void restoreFactory(){if(store.special())replaceKey(beginning.special);else replacePatch(factory[store.slot.load()]);}
    bool canUndo()const{return store.special()?undoKey==store.key.load():undoSlot==store.slot.load();}
    void nameKey(int k,const String& text){
        for(int i=0;i<10;++i){
            const auto c=i<text.length()?text[i]:juce_wchar(' ');
            store.setup[keyAt(k)+i]=Byte(c>=32 && c<127?c:' ');
        }
        changed();
    }
    void undoReset(){
        if(!canUndo())return;
        if(store.special()){
            for(int i=0;i<keyStride;++i)store.setup[keyAt(undoKey)+i]=beforeKey[i];
            undoKey=-1;changed();return;
        }
        store.put(undoSlot,beforeReset);undoSlot=-1;++store.resetID;changed();
    }
    std::array<Param*,endID> par{};
    // What a control of the panel really edits. The Special Part has one Tone for each key, its own
    // equalizer and bender, and Multi mode has one set of chorus, delay and reverb for all Parts.
    int target(int id)const{
        if(!store.multi())return id;
        if(id>=77 && id<=94)return systemID+id-77+6;
        if(!store.special())return id;
        if(id>=96 && id<384)return setupID+keyAt(store.key.load())+keyHead+(id-96)%72;
        if(id>=35 && id<=41)return setupID+id-35;
        if(id>=25 && id<=27)return setupID+id-25+7;
        return id;
    }
    int read(int id)const{return store.read(target(id));}
    void gesture(int id,bool begin){
        if(!applies(id))return;
        id=target(id);if(id>=endID || !par[id])return;
        if(begin)par[id]->beginChangeGesture();else par[id]->endChangeGesture();
    }
    // The Special Part has no patch: key ranges, solo, portamento, layers and group A do nothing there.
    bool applies(int id)const{return !store.special() || id>76 || (id>=25 && id<=27) || (id>=35 && id<=41);}
    void write(int id,int x){
        if(!applies(id))return;
        id=target(id);x=jlimit(0,maximum(id),x);
        if(id>=setupID){if(store.read(id)!=x){store.write(id,x);changed();}return;}
        if(par[id])par[id]->setValueNotifyingHost(par[id]->normed(x));
    }
    std::atomic<float> peakL{0},peakR{0};
    float gain=1;
    MidiKeyboardState keys;
    std::atomic<int> leverX{0},leverY{0};
    bool ready=false,effects=false;
    int last=-1;
    unsigned version=0;
    explicit Instrument(const lemus::RomSet& rom):
      AudioProcessor(BusesProperties().withOutput("Main",AudioChannelSet::stereo(),true)
        .withOutput("Direct",AudioChannelSet::stereo(),false)){
        Bank b;b.fill(initial());
        auto program=[&](const Byte* fx,size_t size,const Byte* setup){
            effects=e.fx.load(fx,size);
            if(!effects)return false;
            Memory m=store.memory();
            for(int i=0;i<specialBytes;++i){if(setup[i]>specialMaximum(i))return false;m.special[i]=setup[i];}
            // The 18 bytes after it are the Multi mode delay, chorus and reverb.
            for(int i=0;i<18;++i){if(setup[specialBytes+i]>systemMaximum(7+i))return false;m.system[7+i]=setup[specialBytes+i];}
            store.load(m,loadedSetup|loadedSystem);
            return true;
        };
#ifdef J8_BUILTIN
        ignoreUnused(rom);
        for(auto* s:{JDData::a_bin,JDData::b_bin,JDData::c_bin})
            if(!e.waves.add((const Byte*)s,1048576))return;
        if(JDData::special_binSize!=specialBytes+18 || !program((const Byte*)JDData::fx_bin,size_t(JDData::fx_binSize),(const Byte*)JDData::special_bin))return;
        ready=importDT1((const Byte*)JDData::bank_syx,JDData::bank_syxSize,b,0) && e.waves.ready();
#else
        for(auto id:{"ic25","ic26","ic1"}){
            auto* block=rom.find(id);if(!block || !e.waves.add((const Byte*)block->getData(),block->getSize()))return;
        }
        ready=e.waves.ready();
        // The program ROM is optional. It holds the factory memory and the effect coefficients.
        if(auto* block=rom.find("ic31"))if(block->getSize()==FactoryRom::size){
            const auto* p=(const Byte*)block->getData();
            Bank inside{};
            if(FactoryRom::bank(p,inside) && program(p+FactoryRom::effects,Firmware::bytes,p+FactoryRom::setup))b=inside;
        }
#endif
        factory=b;store.load(b);beginning=store.memory();
        for(int i=16;i<endID;++i)if(label(i).isNotEmpty())addParameter(par[i]=new Param(store,i));
    }
    ~Instrument()override{cancelPendingUpdate();}
    const String getName()const override{return "Roland JD-800";}
    bool acceptsMidi()const override{return true;}
    bool producesMidi()const override{return true;}
    bool isMidiEffect()const override{return false;}
    double getTailLengthSeconds()const override{return 20;}
    bool hasEditor()const override{return true;}
    AudioProcessorEditor* createEditor()override;
    int getNumPrograms()override{return 64;}
    int getCurrentProgram()override{return store.slot;}
    void setCurrentProgram(int n)override{if(unsigned(n)<64)store.write(384,n);}
    const String getProgramName(int n)override{return unsigned(n)<64?store.name(n):String();}
    void changeProgramName(int n,const String& s)override{
        if(unsigned(n)>=64)return;
        auto a=s.paddedRight(' ',16);
        for(int i=0;i<16;++i)store.cells[n][i]=Byte(jlimit(32,126,int(a[i])));
    }
    void prepareToPlay(double sr,int)override{
        hostRate=sr;e.prepare(float(Output::native));out.prepare(sr);
        for(int i=0;i<4;++i)jack[i].prepare(sr,i<2?JackBoard::mixOut:JackBoard::directOut);
        analog=wanted=store.ex(analogID)!=0;blend=analog?1.f:0.f;
        setLatencySamples(latency());
        local.ensureSize(4096);replies.ensureSize(8192);
        last=-1;keys.reset();gain=store.volume.load()*.01f;
    }
    void releaseResources()override{e.reset();out.clear();}
    // The jack board model delays the sound only while it is on, so the host is told of each change.
    int latency()const{return out.latency(hostRate)+(analog?jack[0].latency():0);}
    void handleAsyncUpdate()override{analog=wanted.load();setLatencySamples(latency());}
    void sync(){
        const int n=store.slot;const unsigned ver=store.resetID;const bool multi=store.multi();
        if(version!=ver || multi!=e.multi.on || (!multi && last!=n)){
            e.reset();version=ver;e.multi.on=multi;
            for(int i=0;i<5;++i)playing[i]=store.ex(programID+i);
        }
        last=n;
        if(!multi)store.get(n,e.patch);
        else{
            for(int i=0;i<5;++i){
                const int program=store.ex(programID+i);
                if(program!=playing[i]){e.silence(i);playing[i]=program;}
                store.get(program,e.multi.patch[i]);
            }
            e.multi.current=store.ex(partID);
            store.getSetup(e.multi.special);
            for(int i=0;i<partBytes-1;++i)e.multi.parts[i]=Byte(store.ex(partsID+i));
        }
        for(int i=1;i<systemBytes;++i)e.system[i]=Byte(store.ex(systemID+i-1));
    }
    // Channel messages, manual V-53 to V-56. c is 0 to 15, or the channel of the local keyboard.
    void control(int c,int number,int value){
        auto each=[&](auto f){
            if(!store.multi()){f(store.slot.load(),-1);return;}
            e.eachPart(c,[&](int part){f(part<5?store.ex(programID+part):-1,part);});
        };
        switch(number){
            case 5:each([&](int p,int){if(p>=0)store.cells[p][32]=Byte((value*100+63)/127);});break;
            case 65:each([&](int p,int){if(p>=0)store.cells[p][30]=Byte(value>=64);});break;
            case 7:each([&](int,int part){
                if(part>=0)store.write(partsID+6*part,(value*100+63)/127);});break;
            case 10:each([&](int,int part){
                if(part>=0 && part<5)store.write(partsID+6*part+1,(value*60+63)/127);});break;
            case 100:rpn[c][1]=value;break;
            case 101:rpn[c][0]=value;break;
            case 38:fine[c]=value;break;
            case 6:
                if(rpn[c][0]==0 && rpn[c][1]==0)each([&](int p,int part){
                    const Byte range=Byte(std::min(12,value));
                    if(p>=0)store.cells[p][25]=store.cells[p][26]=range;
                    else if(part==specialPart)store.setup[7]=store.setup[8]=range;});
                else if(rpn[c][0]==0 && rpn[c][1]==1)
                    store.tune=100+jlimit(-50,50,roundToInt((value*128+fine[c]-8192)*50/4096.f));
                break;
            case 121:rpn[c][0]=rpn[c][1]=127;break;
        }
        sync();e.cc(c,number,value);
    }
    void event(const Byte* d,int size,bool panel){
        const int status=d[0]&240,k=d[1]&127,v=size>=3?d[2]&127:0;
        const int c=panel && store.multi()?localChannel:d[0]&15;
        switch(status){
            case 0x80:e.off(c,k,panel?0:v/127.f);break;
            case 0x90:
                if(v && panel && store.special() && k>=36 && k<=96)store.key=k-36;
                if(v)e.on(c,k,v/127.f);else e.off(c,k);
                break;
            case 0xb0:control(c,k,v);break;
            case 0xc0:
                if(k>63)break;
                if(!store.multi())store.write(384,k);
                else e.eachPart(c,[&](int part){if(part<5)store.write(programID+part,k);});
                sync();break;
            case 0xd0:e.channel[c].pressure=k/127.f;break;
            case 0xe0:e.channel[c].bend=(128*v+k-8192)/8192.f;break;
        }
    }
    // Live DT1 and RQ1, manual V-58. A wrong checksum, address or value changes nothing.
    int locate(int address,int count)const{
        // Returns the first ID of a store range laid out as the unit's memory, or -1.
        auto inside=[&](int base,int length){return address>=base && address+count<=base+length;};
        if(inside(0,384))return 0;
        if(inside(bankBase,24576))return 1;
        for(int i=0;i<5;++i)if(inside(multiBase+multiPatch*i,multiPatch))return 2+i;
        if(inside(specialTemp,specialBytes) || inside(specialBase,specialBytes))return 7;
        if(inside(systemBase,systemBytes))return 8;
        if(inside(partBase,partBytes))return 9;
        return -1;
    }
    // One byte of the unit's memory. x below 0 only reads.
    int byteAt(int area,int address,int x){
        auto cell=[&](int slot,int i){
            if(x>=0)store.cells[slot][i]=Byte(x);
            return int(store.cells[slot][i].load());
        };
        auto other=[&](int id){if(x>=0)store.write(id,x);return store.read(id);};
        switch(area){
            case 0:return cell(store.slot,address);
            case 1:return cell((address-bankBase)/384,(address-bankBase)%384);
            case 7:{
                const int a=(address-specialTemp)%(3<<14);
                if(x>=0)store.setup[a]=Byte(x);
                return store.setup[a];
            }
            case 8:
                if(address!=systemBase)return other(systemID+address-systemBase-1);
                if(x>=0)store.tune=50+x;
                return jlimit(0,100,store.tune.load()-50);
            case 9:return address-partBase>=partBytes-1?0:other(partsID+address-partBase);
            default:{
                const int a=(address-multiBase)%multiPatch;
                return cell(store.ex(programID+area-2),a<50?a:a+46);
            }
        }
    }
    int highest(int area,int address)const{
        if(area==7)return specialMaximum((address-specialTemp)%(3<<14));
        if(area==8)return systemMaximum(address-systemBase);
        if(area==9)return partMaximum(address-partBase);
        const int a=area==0?address:area==1?(address-bankBase)%384:(address-multiBase)%multiPatch;
        const int i=area<2 || a<50?a:a+46;
        return i<16?127:label(i).isEmpty()?127:maximum(i);
    }
    void sysEx(const Byte* d,int size,int frame){
        // F0 41 dev 3D cmd aa aa aa ... sum F7
        if(size<11 || d[0]!=0xf0 || d[size-1]!=0xf7 || d[1]!=0x41 || d[3]!=0x3d || size>4096)return;
        unsigned sum=0;
        for(int i=5;i<size-1;++i){if(d[i]>127)return;sum+=d[i];}
        if(sum&127)return;
        const int address=(d[5]<<14)+(d[6]<<7)+d[7];
        if(d[4]==0x12){
            const int count=size-10;
            if(address>=displayBase && address+count<=displayBase+44){
                for(int i=0;i<44;++i)display[i]=i>=address-displayBase && i<address-displayBase+count?char(d[8+i-address+displayBase]):' ';
                ++displayed;return;
            }
            const int area=locate(address,count);
            if(area<0)return;
            for(int i=0;i<count;++i)if(d[8+i]>highest(area,address+i))return;
            for(int i=0;i<count;++i)byteAt(area,address+i,d[8+i]);
            sync();
        }else if(d[4]==0x11 && size==13){
            const int count=(d[8]<<14)+(d[9]<<7)+d[10],area=count>0?locate(address,count):-1;
            if(area<0)return;
            for(int sent=0;sent<count;sent+=128){
                Byte r[138]={0xf0,0x41,d[2],0x3d,0x12};
                const int a=address+sent,n=std::min(128,count-sent);
                r[5]=Byte(a>>14);r[6]=Byte((a>>7)&127);r[7]=Byte(a&127);
                unsigned total=r[5]+r[6]+r[7];
                for(int i=0;i<n;++i){r[8+i]=Byte(byteAt(area,a+i,-1));total+=r[8+i];}
                r[8+n]=Byte((0u-total)&127);r[9+n]=0xf7;
                replies.addEvent(r,10+n,frame);
            }
        }
    }
    void processBlock(AudioBuffer<float>& b,MidiBuffer& midi)override{
        ScopedNoDenormals quiet;
        b.clear();if(!ready || !b.getNumChannels()){midi.clear();return;}
        // The panel's keyboard plays the current Part, whatever its channel (manual II-8), so its notes
        // are kept apart from the notes that arrive.
        const int size=b.getNumSamples();
        local.clear();replies.clear();
        keys.processNextMidiBuffer(local,0,size,true);
        sync();int j=0;
        e.bender=leverX.load()/8192.f;
        e.wheel=leverY.load()/127.f;
        const float target=store.volume.load()*.01f;
        e.tuning=(store.tune.load()-100)*.01f;
        const float smoothing=1-std::exp(-1.f/(.006f*float(hostRate)));
        const bool on=store.ex(analogID)!=0;
        if(on!=wanted){wanted=on;triggerAsyncUpdate();}
        const float slope=float(1/(.005*hostRate)),goal=on?1.f:0.f;
        const int first=getBusCount(false)>1 && getBus(false,1)->isEnabled()?getChannelIndexInProcessBlockBuffer(false,1,0):-1;
        const int pair=first>=0 && first<b.getNumChannels()?std::min(2,getBus(false,1)->getNumberOfChannels()):0;
        const int mains=pair?std::max(1,first):b.getNumChannels();
        auto stage=[&](int i,float x){
            if(blend<=0)return x;
            const float y=jack[i].process(x);
            return blend>=1?y:x+(y-x)*blend;
        };
        auto fill=[&](int end){
            for(;j<end;++j){
                float a,d,plug[2]{};out.tick(e,a,d,pair?plug:nullptr);
                gain+=(target-gain)*smoothing;
                if(blend!=goal){
                    if(blend<=0)for(auto& f:jack)f.reset();
                    blend=goal>blend?std::min(goal,blend+slope):std::max(goal,blend-slope);
                }
                a=stage(0,a*gain);d=stage(1,d*gain);
                if(mains>1){b.setSample(0,j,a);b.setSample(1,j,d);}
                else b.setSample(0,j,(a+d)*.5f);
                // DIRECT OUT leaves the jack board before the VOLUME slider (Service Notes, page 25).
                if(pair){
                    plug[0]=stage(2,plug[0]);plug[1]=stage(3,plug[1]);
                    if(pair==2)b.setSample(first+1,j,plug[1]);else plug[0]=.5f*(plug[0]+plug[1]);
                    b.setSample(first,j,plug[0]);
                }
            }
        };
        auto panel=local.cbegin();
        auto played=[&](int until){
            for(;panel!=local.cend() && (*panel).samplePosition<=until;++panel){
                fill(jlimit(0,size,(*panel).samplePosition));event((*panel).data,(*panel).numBytes,true);
            }
        };
        for(const auto meta:midi){
            const int at=jlimit(0,size,meta.samplePosition);
            played(at);
            if(meta.numBytes>=11 && meta.data[0]==0xf0){fill(at);sysEx(meta.data,meta.numBytes,at);continue;}
            if(meta.numBytes<2 || meta.data[0]>=240)continue;
            fill(at);event(meta.data,meta.numBytes,false);
            keys.processNextMidiEvent(meta.getMessage());
        }
        played(size);
        fill(size);midi.clear();
        if(!replies.isEmpty())midi.addEvents(replies,0,-1,0);
        const float decay=std::exp(-float(size)/(float(hostRate)*.22f));
        peakL=std::max(peakL.load()*decay,b.getMagnitude(0,0,size));
        peakR=std::max(peakR.load()*decay,b.getMagnitude(mains>1?1:0,0,size));
    }
private:
    JackBoardFilter jack[4];
    std::atomic<bool> wanted{false};
    bool analog=false;
    float blend=0;
    int playing[5]{},rpn[17][2]{},fine[17]{};
    MidiBuffer local,replies;
public:
    void getStateInformation(MemoryBlock& state)override{
        auto b=store.snapshot();
        Byte h[]={'J','D','8',3,Byte(store.slot.load()),Byte(store.tune.load()),Byte(store.volume.load())};
        state.replaceAll(h,sizeof h);state.append(b.data(),sizeof b);
        for(auto& v:store.extra){const Byte x=v;state.append(&x,1);}
        Special s;store.getSetup(s);state.append(s.data(),sizeof s);
    }
    // Versions 1 and 2 end after the bank: they open in Single mode with everything else as it starts.
    void setStateInformation(const void* ptr,int n)override{
        auto* p=(const Byte*)ptr;
        if(!p || n<5 || std::memcmp(p,"JD8",3) || p[3]<1 || p[3]>3 || p[4]>63)return;
        constexpr int extras=endID-modeID;
        const int size=p[3]==1?5:7,more=p[3]==3?extras+specialBytes:0;
        if(n!=size+int(sizeof(Bank))+more || (size==7 && (p[5]>200 || p[6]>100)))return;
        Bank b{};std::memcpy(b.data(),p+size,sizeof b);
        for(auto& patch:b)for(auto v:patch)if(v>127)return;
        const Byte* x=p+size+sizeof b;
        if(more){
            for(int i=0;i<extras;++i)if(x[i]>extraMaximum(modeID+i))return;
            for(int i=0;i<specialBytes;++i)if(x[extras+i]>specialMaximum(i))return;
            for(int i=0;i<extras;++i)store.extra[i]=x[i];
            for(int i=0;i<specialBytes;++i)store.setup[i]=x[extras+i];
        }else{
            for(int i=modeID;i<endID;++i)store.extra[i-modeID]=Byte(extraDefault(i));
            store.load(beginning,loadedSetup|loadedSystem);
        }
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
    static const MachineInfo info{"jd800","Roland JD-800","Independent JD-800 study",Kind::Instrument,
#ifdef J8_BUILTIN
        {},
#else
        {{"ic25",1048576,"7ac9943f1769913d7bbf95c5cca76ca711179641","d743cec8"},
         {"ic26",1048576,"5c364e3b9c1b206fe94fbaa190caa17b01189937","06098658"},
         {"ic1",1048576,"2861baa9a6f42a1257c241927815ed366becd7dc","5c83e539"},
         {"ic31",262144,"08c0fdc79e6d8d1b5cd3261c977da0244428057c","04565c05",true,
          "the 64 factory patches, the factory Special Setup and the original reverb and distortion coefficients",
          "Program ROM","INIT bank",
          "The JD-800 program ROM, version 1.01. It holds the factory memory and the effect coefficients.",
          {"All 108 waveforms","Patches from your own SysEx files"},
          {"The factory patches and Special Setup","The original reverb and distortion coefficients"}}},
#endif
        {},[](const RomSet& r){return std::make_unique<j8::Instrument>(r);},
        {"Direct"},true};
    return info;
}
}
