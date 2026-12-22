#include "Instrument.h"
#include <BinaryData.h>
#include "PatchBridge.h"
#include "Companion.h"
namespace {
// Reserve intersample headroom when many correlated voices coincide.
// Linear up to -1.41 dBFS. Match slope at the knee on both channels.
inline void protectStereo(float& l,float& r){
    constexpr float knee=.85f, headroom=.11f;
    float peak=std::max(std::abs(l),std::abs(r));
    if(peak<=knee)return;
    float gain=(knee+headroom*std::tanh((peak-knee)/headroom))/peak;
    l*=gain;r*=gain;
}
// The verified archive the user imported last. Later instances and versions start with it.
File rememberedPCM(){
    return File::getSpecialLocation(File::userApplicationDataDirectory)
        .getChildFile("Independent Instruments").getChildFile("JD-800").getChildFile("jd800.zip");
}
File bundledPCM(){
    // Resources shipped beside this instrument first, then the one remembered archive.
    // No other user folder is searched. JD800_IGNORE_USER_PCM keeps QA runs isolated.
    auto module=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
    auto pcmFile=module.getChildFile("jd800.zip");
    if(!pcmFile.existsAsFile() && module.getFileName()=="x86_64-win")pcmFile=module.getSiblingFile("Resources").getChildFile("jd800.zip");
    if(!pcmFile.existsAsFile() && SystemStats::getEnvironmentVariable("JD800_IGNORE_USER_PCM",{}).isEmpty()
       && rememberedPCM().existsAsFile())pcmFile=rememberedPCM();
    return pcmFile;
}
void rememberPCM(const File& file,const MemoryBlock& archive){
    auto target=rememberedPCM();
    if(file==target || !target.getParentDirectory().createDirectory().wasOk())return;
    TemporaryFile temporary(target);
    if(temporary.getFile().replaceWithData(archive.getData(),archive.getSize()))temporary.overwriteTargetFileWithTemporary();
}
// Loose files picked from an extracted archive: every verified wave chip and the
// program ROM in that folder, packed as one archive.
bool gatherPCM(const File& picked,MemoryBlock& archive){
    ZipFile::Builder builder;int found=0;
    for(const auto& f:picked.getParentDirectory().findChildFiles(File::findFiles,false)){
        const auto size=f.getSize();
        if(size!=int64(jd::pcm::chipSize) && (size<int64(64*382) || size>int64(4*jd::pcm::chipSize)))continue;
        MemoryBlock data;
        if(!f.loadFileAsData(data) || !jd::pcm::verifiedImage(data))continue;
        builder.addFile(f,6,f.getFileName());
        if(++found==8)break;
    }
    MemoryOutputStream out(archive,false);
    return found && builder.writeToStream(out,nullptr);
}
// SHA-256 prefixes of the 64 presets of the independent library that 0.5.5 and
// earlier started with. A saved project that still holds one unchanged gets the
// factory patch of that slot instead.
constexpr const char* retiredLibrary[]={
    "af1d3251174ab02e","7b47740a9601a432","40189c9be95a07d3","5e337d56008607b8",
    "4ac1f62bd4dc4819","3c9f9d53cf95a0ca","1015029883ba233a","fbdc94e978393f02",
    "1d5fc74989411e58","7285f8a7a2584687","e7e01962b817d181","89fcd898336ee633",
    "c829595dc42a49bf","96c6760427343925","67aa40a9a0153df4","edeecec026875748",
    "feeebab899ec4cd0","aa00f97aead326d3","6f992f570893628c","6fcff12b40c260e4",
    "674ec62843a9bdba","0aa630dba0052819","efc06c7f0f6302bb","4cbce057d56a524a",
    "c7106a73fc1c8c49","76ac1434d221281a","0577d2cb227c1909","c44a56614e6e9a18",
    "d1ae2085bad83da8","08731d0ee2e00866","46fd9ce67dc3df77","d7fa885e4d6df800",
    "30a75a993be307e7","5c1c3a59518e59aa","644e894b318c9119","c5ce537b5ab8daa1",
    "d6ccfd5cf8b08279","ef6a6f806c9a9b82","6c30ffc571a6597d","9c06992835e9b2d7",
    "ecce1554c1c75146","c0d6cc534d20b88f","bf74728f00600a90","4334a098a06d6e33",
    "6c0bbe73c37beca1","a1186097bfa303f6","e3dd7a24b9953873","eb01e9a19aa799cd",
    "1af64652341a51ec","efc33b8a08c8a61e","7867a866ecd4eed0","ceed9d301d5f3726",
    "90234b07ed8a1a4f","905d35f49d8268ed","38c1092d7e3bbebb","dc50acf4cd0669c6",
    "d410cba0a58a4cac","5d22fc718f7e28e4","f22003d77474dc72","5cafafcdaabbd2ca",
    "e602118dfadbc7c1","5e31a8973fc82ce4","a9b78fbf551e12b5","e1d27b7909d2bccb"};
bool retired(const jd::Patch& p){
    const auto hash=SHA256(p.data(),p.size()).toHexString().substring(0,16);
    return std::any_of(std::begin(retiredLibrary),std::end(retiredLibrary),[&](const char* h){return hash==h;});
}
constexpr const char* toneNames[]={"Velocity curve","Hold","LFO1 rate","LFO1 delay","LFO1 fade","LFO1 wave","LFO1 offset","LFO1 trigger","LFO2 rate","LFO2 delay","LFO2 fade","LFO2 wave","LFO2 offset","LFO2 trigger","Wave source","Wave MSB","Wave number","Pitch coarse","Pitch fine","Pitch random","Pitch tracking","Bender","Pressure bend","Pitch LFO1","Pitch LFO2","Lever depth","Pressure mod","Pitch env velocity","Pitch time velocity","Pitch time tracking","Pitch L0","Pitch T1","Pitch L1","Pitch T2","Pitch T3","Pitch L2","Filter mode","Cutoff","Resonance","Filter tracking","Filter pressure","Filter LFO select","Filter LFO depth","Filter env depth","Filter env velocity","Filter time velocity","Filter time tracking","Filter T1","Filter L1","Filter T2","Filter L2","Filter T3","Filter sustain","Filter T4","Filter L4","Bias direction","Bias point","Bias level","Level","Amp pressure","Amp LFO select","Amp LFO depth","Amp velocity","Amp time velocity","Amp time tracking","Amp T1","Amp L1","Amp T2","Amp L2","Amp T3","Amp sustain","Amp T4"};
constexpr int maxima[]={3,1,100,101,100,4,2,1,100,101,100,4,2,1,1,1,127,96,100,100,16,1,1,100,100,100,100,100,100,20,100,100,100,100,100,100,2,100,100,40,100,1,100,100,100,100,20,100,100,100,100,100,100,100,100,2,127,20,100,100,1,100,100,100,20,100,100,100,100,100,100,100};
const char* fxNames[]={"A order","B order","A block 1","A block 2","A block 3","A block 4","B block 1","B block 2","B block 3","B balance","Drive type","Drive","Drive level","Phaser manual","Phaser rate","Phaser depth","Phaser resonance","Phaser mix","Spectrum 1","Spectrum 2","Spectrum 3","Spectrum 4","Spectrum 5","Spectrum 6","Spectrum width","Enhancer sensitivity","Enhancer mix","Delay C","Delay C level","Delay L","Delay L level","Delay R","Delay R level","Delay feedback","Chorus rate","Chorus depth","Chorus delay","Chorus feedback","Chorus level","Reverb type","Pre delay","Early level","HF damp","Reverb time","Reverb level"};
}
Instrument::Instrument():AudioProcessor(BusesProperties().withOutput("Stereo",AudioChannelSet::stereo(),true).withOutput("Direct",AudioChannelSet::stereo(),false)){
    (void)jd::DownsampleKernel::get();
    auto p=jd::initial();p[36]=p[39]=p[41]=15;bank.fill(p);live=p;
    auto bind=[&](int id,const String& name,int hi){
        auto* param=new AudioParameterInt(ParameterID{"p"+String(id),1},name,0,hi,p[id]);
        addParameter(param);controls[id]=param;
    };
    bind(16,"Patch level",100);
    for(int t=0;t<4;++t){
        String prefix=String::charToString(char('A'+t))+" ";
        bind(17+2*t,prefix+"key low",127);bind(18+2*t,prefix+"key high",127);
        for(int i=0;i<72;++i)bind(96+72*t+i,prefix+toneNames[i],maxima[i]);
    }
    bind(25,"Bend down",48);bind(26,"Bend up",12);bind(28,"Solo",1);bind(29,"Solo legato",1);bind(31,"Portamento mode",1);
    bind(30,"Portamento",1);bind(32,"Portamento time",100);bind(33,"Tone switches",15);bind(34,"Active tones",15);
    bind(27,"Pressure bend",26);
    bind(35,"EQ low frequency",1);bind(36,"EQ low gain",30);
    bind(37,"EQ mid frequency",16);bind(38,"EQ mid Q",4);bind(39,"EQ mid gain",30);
    bind(40,"EQ high frequency",1);bind(41,"EQ high gain",30);
    for(int i=0;i<45;++i){
        int hi=100;
        if(i==0)hi=23;if(i==1)hi=5;if(i>=2&&i<=8)hi=1;
        if(i==10)hi=6;if(i>=18&&i<=23)hi=30;if(i==24)hi=4;
        if(i==27||i==29||i==31)hi=125;if(i==39)hi=9;if(i==40)hi=120;if(i==42)hi=16;
        bind(50+i,fxNames[i],hi);
    }
    panelBend=new AudioParameterFloat(ParameterID{"bend",1},"Pitch Bend",-1.f,1.f,0.f);
    panelMod=new AudioParameterFloat(ParameterID{"mod",1},"Mod Wheel",0.f,1.f,0.f);
    addParameter(panelBend);addParameter(panelMod);
    auto parameter=[&](String code,String title,int lo,int hi,int initial){
        auto* a=new AudioParameterInt(ParameterID{code,1},title,lo,hi,initial);
        addParameter(a);extra.push_back(a);return a;
    };
    multi=parameter("multi","Multi mode",0,1,0);
    extended=parameter("expanded","48 Tone voices",0,1,0);
    mixFilter=parameter("mixFilter","Mix output LP",0,100,100);
    int i=0;
    for(auto& part:parts){
        String id="part"+String(i),name=i==5?"Special ":"Part "+String(i+1)+" ";
        part.channel=parameter(id+"ch",name+"channel",0,16,i==5?10:i+1);
        part.program=parameter(id+"pg",name+(i==5?"map offset":"program"),0,63,i==5?0:i);
        part.level=parameter(id+"level",name+"level",0,100,80);
        part.pan=parameter(id+"pan",name+"pan",0,100,50);
        part.low=parameter(id+"lo",name+"low",0,127,0);
        part.high=parameter(id+"hi",name+"high",0,127,127);
        part.out=parameter(id+"route",name+"route",0,4,0);
        part.send=parameter(id+"send",name+"FX send",0,100,35);++i;
    }
    // Appended last and stored outside the legacy Multi block, so existing
    // projects keep their parameter order and recall with the stage off.
    analogOutput=new AudioParameterInt(ParameterID{"analogOut",1},"Analog output",0,1,0);
    addParameter(analogOutput);
    (void)jd::companion();
    // Only the 64 factory patches. They come from the program ROM inside the wave
    // archive. Without it every slot starts as INIT.
    loadDefaultPCM();
    if(!factoryLoaded){
        bank.fill(cleanPatch());
        String error;int first=0,bytes=0;
        if(auto* ptr=BinaryData::getNamedResource("Internal_syx",bytes))jd::readDump(MemoryBlock(ptr,size_t(bytes)),bank,0,first,error);
        slot=0;live=bank[0];recall();comparisonBank=bank;
    }
    if(rom && rom->map=="INTERNAL-JD800-v1"){
        auto syx=bundledPCM().getSiblingFile("Internal.syx");
        if(syx.existsAsFile())importFile(syx,false);
    }
    startupBank=bank;
}
void Instrument::loadDefaultPCM(){
    int length=0;auto binary=BinaryData::getNamedResource("PCM_zip",length);
    auto wave=std::make_unique<jd::WaveRom>();
    wave->map="INTERNAL-JD800-v1";
    String error;
    if(binary && jd::pcm::unpack(MemoryBlock(binary,size_t(length)),wave->raw,error)
            && wave->decode(error)){
        jd::Bank factory{};
        const bool withFactory=jd::pcm::factoryBank(MemoryBlock(binary,size_t(length)),factory);
        const ScopedLock lock(getCallbackLock());
        panic();rom.swap(wave);
        if(withFactory)adoptFactory(factory);
        return;
    }
    auto pcmFile=bundledPCM();
    if(pcmFile.existsAsFile())importFile(pcmFile,false);
}
const jd::Zone* Instrument::findZone(int source,int wave,int key)const{
    if(source==1 && wave>=128 && wave<140)return jd::companion().find(source,wave,key);
    if(source==1 && wave==127 && userSample)return userSample->find(source,wave,key);
    return rom?rom->find(source,wave,key):nullptr;
}
String Instrument::missingPCM(const jd::Patch& p)const{
    for(int t=0;t<4;++t)if(p[33]&(1<<t)){
        const auto* b=p.data()+96+72*t;
        int key=std::clamp(60,int(p[17+2*t]),std::max<int>(p[17+2*t],p[18+2*t]));
        if(!findZone(b[14],b[15]*128+b[16],key))
            return "Missing PCM for Tone "+String::charToString('A'+t)+(b[14]?" - import matching sample":" - import jd800.zip");
    }
    return {};
}
jd::Patch Instrument::cleanPatch()const{
    auto patch=jd::initial();
    if(!findZone(0,11,69))for(int t=0;t<4;++t){
        auto b=patch.data()+96+t*72;b[14]=1;b[15]=1;b[16]=0;
    }
    return patch;
}
void Instrument::changeTone(int source,int target){
    if(target<0||target>3||source>3)return;
    const ScopedLock lock(getCallbackLock());capture();
    auto& p=bank[slot];auto clean=cleanPatch();auto& from=source<0?clean:p;
    source=std::max(0,source);
    if(&from==&p && source==target)return;
    std::copy_n(from.data()+96+source*72,72,p.data()+96+target*72);
    std::copy_n(from.data()+17+source*2,2,p.data()+17+target*2);
    comparing=false;panic();recall();
}
// Caller holds the callback lock. Slot 11 is selected, as after a factory reset.
void Instrument::adoptFactory(const jd::Bank& factory){
    bank=comparisonBank=startupBank=factory;slot=0;live=bank[0];comparing=false;factoryLoaded=true;recall();
}
void Instrument::toggleFavorite(){const ScopedLock lock(getCallbackLock());favorites[slot]=!favorites[slot];}
void Instrument::nextFavorite(){
    const ScopedLock lock(getCallbackLock());
    for(int i=1;i<=64;++i)if(favorites[(slot+i)%64]){setCurrentProgram((slot+i)%64);break;}
}
bool Instrument::exportConverted(const File& file){
    jd::Bank temp;
    {const ScopedLock lock(getCallbackLock());capture();temp=bank;}
    return jd::exportModel(file,temp,file.hasFileExtension("bin"));
}
void Instrument::compare(bool enabled){
    const ScopedLock lock(getCallbackLock());if(comparing.exchange(enabled)!=enabled)panic();
}
bool Instrument::restoreFactoryPatch(){
    const ScopedLock lock(getCallbackLock());comparing=false;bank[slot]=comparisonBank[slot]=startupBank[slot];recall();panic();return true;
}
void Instrument::capture(){for(int i=0;i<384;++i)if(controls[i])bank[slot][i]=uint8_t(controls[i]->get());}
void Instrument::recall(){for(int i=0;i<384;++i)if(auto* p=controls[i])p->setValueNotifyingHost(p->convertTo0to1(bank[slot][i]));}
void Instrument::beginPatchTransition(){
    const int length=transition.getNumSamples();
    if(!played || length<2){panic();return;}
    decltype(sharedPhase) originalPhase;
    std::memcpy(originalPhase,sharedPhase,sizeof sharedPhase);
    render(transition,0,length);samplePosition-=length;
    std::memcpy(sharedPhase,originalPhase,sizeof sharedPhase);
    panic();transitionRead=0;
}
void Instrument::setCurrentProgram(int n){
    if(!isPositiveAndBelow(n,64))return;
    const ScopedLock lock(getCallbackLock());capture();beginPatchTransition();comparing=false;slot=n;recall();
}
const String Instrument::getProgramName(int n){
    const ScopedLock lock(getCallbackLock());if(!isPositiveAndBelow(n,64))return {};
    return String::fromUTF8((const char*)bank[n].data(),16).trimEnd();
}
void Instrument::changeProgramName(int n,const String& name){
    const ScopedLock lock(getCallbackLock());if(!isPositiveAndBelow(n,64))return;
    for(int i=0;i<16;++i)bank[n][i]=i<name.length()?uint8_t(jlimit(32,126,int(name[i]))):32;
}
void Instrument::panic(){
    dc={};
    for(auto& a:analog)a.reset();
    analogMix=analogOutput&&analogOutput->get()?1.f:0.f;
    mixL=mixR=0;outputGain=-1;
    for(auto& s:sends)s.clearTail();
    for(auto& e:partEQ)e.clearTail();
    played=false;transitionRead=transition.getNumSamples();effects.clearTail();for(auto& v:voices)v.key=-1;for(auto& h:held)h.fill(0);for(auto& d:down)d=0;lastKey.fill(-1);channels.fill({});lastMidiBend=0;lastMidiMod=0;clock=0;}
void Instrument::prepareToPlay(double rate,int){sampleRate=rate;samplePosition=0;transition.setSize(2,jlimit(2,8192,roundToInt(rate*.012)));replies.ensureSize(4096);panic();effects.prepare(rate);
    dcRate=-std::expm1(-jd::tau*5./rate);
    for(size_t c=0;c<analog.size();++c)analog[c].prepare(rate,c<2?jd::JackBoard::mixOut:jd::JackBoard::directOut);
    analogFade=float(1./(.005*rate));analogLatency=-1;updateAnalogLatency();
    for(auto& e:partEQ){e.sr=rate;e.eqReady=false;}
    for(int i=0;i<3;++i){
        sends[i].prepare(rate);auto& p=sendPatch[i];p=jd::initial();
        p[56]=i==1;p[57]=i==2;p[58]=1;p[59]=100;p[77]=113;p[78]=48;p[79]=111;p[80]=36;
        p[81]=116;p[82]=42;p[83]=67;p[84]=3;p[85]=48;p[86]=66;p[87]=52;p[88]=63;
        p[89]=4;p[90]=12;p[92]=12;p[93]=55;p[94]=65;
    }
}
int Instrument::partFor(int ch)const{
    for(int i=0;i<6;++i)if(parts[i].channel->get()==ch+1)return i;
    return -1;
}
void Instrument::partEvent(const MidiMessage& m){
    if(!multiActive){event(m);return;}
    int ch=m.getChannel()-1;if(!isPositiveAndBelow(ch,16))return;
    int i=partFor(ch);if(i<0)return;
    auto& part=parts[i];
    if(m.isProgramChange()){
        if(i!=5 && m.getProgramChangeNumber()<64){
            resetChannel(ch,true);lastKey[ch]=-1;static_cast<AudioProcessorParameter*>(part.program)->setValue(part.program->convertTo0to1(m.getProgramChangeNumber()));
        }return;
    }
    int key=m.getNoteNumber();
    if(m.isNoteOn() && (key<part.low->get()||key>part.high->get()))return;
    if(i==5 && (m.isNoteOn()||m.isNoteOff()) && (key<36||key>96))return;
    int idx=part.program->get();
    if(i==5)idx=(idx+special[std::clamp(key-36,0,60)].program)%64;
    auto saved=live;currentPart=i;
    if(idx!=slot)live=bank[idx];
    if(i==5){live[28]=0;live[33]=1<<special[std::clamp(key-36,0,60)].tone;}
    event(m);currentPart=-1;live=saved;
}
void Instrument::note(int ch,int key,float vel){
    int previous=key;uint64_t newest=0;for(auto& v:voices)if(v.channel==ch&&v.key>=0&&v.held&&v.serial>newest){previous=v.key;newest=v.serial;}
    bool legato=live[28] && live[29] && newest!=0;
    bool glide=live[28] && live[30] && lastKey[ch]>=0 && (!live[31] || newest!=0);
    if(!newest && lastKey[ch]>=0)previous=lastKey[ch];
    lastKey[ch]=key;
    std::array<jd::Voice*,4> reuse{};
    if(live[28])for(auto& v:voices)if(v.channel==ch && v.key>=0){
        if(legato && v.held && v.serial==newest && key>=live[17+2*v.tone] && key<=live[18+2*v.tone])reuse[v.tone]=&v;
        else v.key=-1;
    }
    if(currentPart==5 && special[key-36].group)
        for(auto& v:voices)if(v.part==5 && v.group==special[key-36].group)v.key=-1;
    ++held[ch][key];++down[key];++sequence;pressOrder[ch][key]=sequence;keyVelocity[ch][key]=vel;
    for(int t=0;t<4;++t){
        if(!(live[33]&(1<<t))||key<live[17+2*t]||key>live[18+2*t])continue;
        auto* b=live.data()+96+t*72;
        auto* zone=findZone(b[14],b[15]*128+b[16],key);
        if(!zone){if(reuse[t])reuse[t]->key=-1;continue;}
        if(auto* old=reuse[t]){
            old->key=key;old->serial=sequence;old->velocity=jd::velocityCurve(vel,b[0]);
            old->glide=glide?old->glide+previous-key:0;
            if(old->zone!=zone){old->zone=zone;old->pos=old->fraction=0;old->looped=old->chipStarted=old->wideShift=false;}continue;
        }
        auto* v=&voices.front();
        for(int i=0;i<voicesInUse;++i){
            auto& candidate=voices[i];
            if(candidate.key<0){v=&candidate;break;}
            if((candidate.gain.stage>=4 && v->gain.stage<4) ||
               ((candidate.gain.stage>=4)==(v->gain.stage>=4) && candidate.serial<v->serial))v=&candidate;
        }
        *v={};v->key=key;v->channel=ch;v->tone=t;v->serial=sequence;v->velocity=jd::velocityCurve(vel,b[0]);v->zone=zone;v->glide=glide?(previous-key):0;
        v->detune=(std::fmod(sequence*.61803398875+t*.41421356,1.)-.5)*.02*jd::pitchSpreadCents(b[19]);
        v->part=currentPart;
        if(currentPart>=0)v->program=parts[currentPart].program->get();
        if(currentPart==5){
            const auto& k=special[key-36];v->program=(v->program+k.program)%64;
            v->group=k.group;v->oneShot=k.oneShot!=0;v->keyPan=(int(k.pan)-50)*.01f;
        }
        v->pitch.value=v->pitch.start=jd::Envelope::pitchLevel(b[30]);

    }
    clock=0;
}
void Instrument::resetChannel(int ch,bool cut){
    if(cut)dc={};
    for(int k=0;k<128;++k){down[k]-=held[ch][k];held[ch][k]=0;}
    for(auto& v:voices)if(v.channel==ch && v.key>=0){
        if(cut){v.key=-1;continue;}
        v.held=false;
        const auto& playing=(v.part<0||v.program==slot)?live:bank[v.program];
        if(!v.oneShot && (!channels[ch].pedal||!playing[97+72*v.tone]))v.release();
    }
}
void Instrument::event(const MidiMessage& m){
    int ch=m.getChannel()-1;if(!isPositiveAndBelow(ch,16))return;
    auto& c=channels[ch];int key=m.getNoteNumber();
    if(m.isNoteOn())note(ch,key,m.getFloatVelocity());
    else if(m.isNoteOff()){
        if(held[ch][key]>0){--held[ch][key];--down[key];}
        uint64_t oldest=UINT64_MAX;
        for(auto& v:voices)if(v.channel==ch&&v.key==key&&v.held)oldest=std::min(oldest,v.serial);
        if(live[28] && oldest!=UINT64_MAX && held[ch][key]==0){
            int next=-1;
            for(int k=0;k<128;++k)if(held[ch][k] && (next<0||pressOrder[ch][k]>pressOrder[ch][next]))next=k;
            if(next>=0){--held[ch][next];--down[next];note(ch,next,keyVelocity[ch][next]);return;}
        }
        for(auto& v:voices)if(v.channel==ch&&v.key==key&&v.serial==oldest){
            v.held=false;
            const auto& playing=(v.part<0||v.program==slot)?live:bank[v.program];
            if(!v.oneShot && (!c.pedal||!playing[97+72*v.tone]))v.release();
        }
    }else if(m.isPitchWheel()){c.bend=(m.getPitchWheelValue()-8192)/8192.f;lastMidiBend=c.bend;}
    else if(m.isChannelPressure())c.pressure=m.getChannelPressureValue()/127.f;
    else if(m.isProgramChange()&&m.getProgramChangeNumber()<64){setCurrentProgram(m.getProgramChangeNumber());live=bank[slot];}
    else if(m.isController()){
        int cc=m.getControllerNumber();float val=m.getControllerValue()/127.f;
        if(cc==1){c.mod=val;lastMidiMod=val;}if(cc==7)c.volume=val;if(cc==10)c.pan=val;if(cc==11)c.expression=val;
        if(cc==64||cc==121){c.pedal=cc==64&&val>=.5f;if(!c.pedal)for(auto& v:voices)if(v.channel==ch&&!v.held&&!v.oneShot)v.release();}
        if(cc==121){c={};lastMidiBend=0;lastMidiMod=0;}if(cc==120||cc==123)resetChannel(ch,cc==120);
    }
}
// JD-800 jack board (JackBoard.h): Mix model on outputs 1-2, Direct on 3-4. When the
// parameter is off and the fade has finished, samples pass through unchanged.
float Instrument::analogStage(int channel,float x){
    if(analogMix<=0.f)return x;
    float y=analog[size_t(channel)].process(x);
    return analogMix>=1.f?y:x+(y-x)*analogMix;
}
void Instrument::updateAnalogLatency(){
    const int wanted=analogOutput&&analogOutput->get()?analog[0].latency():0;
    if(wanted!=analogLatency){analogLatency=wanted;setLatencySamples(wanted);}
}
void Instrument::render(AudioBuffer<float>& out,int start,int end){
    if(start==end)return;
    const float analogTarget=analogOutput->get()?1.f:0.f;
    double advance[4][2]{};
    for(int t=0;t<4;++t)for(int j=0;j<2;++j){
        int rate=std::min<int>(100,live[96+72*t+2+6*j]);advance[t][j]=std::exp2(jd::curve::LFORates[rate]/80.)/(80.*sampleRate);
    }
    float alpha=mixFilter->get()==100?1.f:float(-std::expm1(-jd::tau*90.*std::exp2(mixFilter->get()*.078)/sampleRate));
    for(int i=start;i<end;++i){
        float l=0,r=0,pl[6]{},pr[6]{},dl=0,dr=0;
        if(analogMix!=analogTarget){
            if(analogMix<=0.f)for(auto& a:analog)a.reset();
            analogMix=analogTarget>analogMix?std::min(analogTarget,analogMix+analogFade):std::max(analogTarget,analogMix-analogFade);
        }
        for(auto& v:voices)if(v.key>=0){
            auto& ch=channels[v.channel];
            const auto& patch=(v.part<0||v.program==slot)?live:bank[v.program];
            auto* b=patch.data()+96+v.tone*72;
            if(clock==0){
                if(v.part<0 && !(patch[33]&(1<<v.tone))){v.key=-1;continue;}
                auto performance=ch;performance.bend=jlimit(-1.f,1.f,ch.bend+panelBend->get());
                performance.mod=jlimit(0.f,1.f,ch.mod+panelMod->get());
                double partPhase[2]{};
                if(v.part>=0)for(int j=0;j<2;++j){
                    int speed=std::min<int>(100,b[2+j*6]);
                    partPhase[j]=double(samplePosition+i-start)*std::exp2(jd::curve::LFORates[speed]/80.)/(80.*sampleRate);
                }
                v.control(b,patch,performance,sampleRate,16,masterTune.load(std::memory_order_relaxed),v.part>=0?partPhase:sharedPhase[v.tone]);
            }
            unsigned lane=unsigned(&v-voices.data());
            auto* chip=rom?(lane<24?&rom->ep:&rom->extra):nullptr;
            float x=v.sample(b,chip,lane%24)*.44f*ch.volume*ch.expression;
            if(v.oneShot && (v.time>=12. || (v.gain.stage==3 && v.gain.value<=.0001)))v.release();
            if(v.part>=0){
                auto& part=parts[v.part];float pan=std::clamp(ch.pan+v.keyPan+(part.pan->get()-50)*.01f,0.f,1.f);
                x*=patch[16]*part.level->get()*.0001f;
                pl[v.part]+=x*std::sqrt(1-pan);pr[v.part]+=x*std::sqrt(pan);
            }else{l+=x*std::sqrt(1-ch.pan);r+=x*std::sqrt(ch.pan);}
        }
        for(int t=0;t<4;++t)for(int j=0;j<2;++j)sharedPhase[t][j]+=advance[t][j];
        if(multiActive){
            float sl[3]{},sr[3]{};
            for(int t=0;t<6;++t){
                auto& p=parts[t];int idx=p.program->get(),mode=p.out->get();
                if(t<5)partEQ[t].eqOnly(pl[t],pr[t],idx==slot?live:bank[idx]);
                if(mode==4 && out.getNumChannels()>=4){dl+=pl[t];dr+=pr[t];continue;}
                l+=pl[t];r+=pr[t];
                if(mode>=1&&mode<=3){float amount=p.send->get()*.01f;sl[mode-1]+=pl[t]*amount;sr[mode-1]+=pr[t]*amount;}
            }
            for(int j=0;j<3;++j){
                float wetL=sl[j],wetR=sr[j];sends[j].process(wetL,wetR,sendPatch[j]);
                l+=wetL;r+=wetR;
            }
            if(out.getNumChannels()>=4){dl=analogStage(2,dc[2].process(dl*.62f,dcRate));dr=analogStage(3,dc[3].process(dr*.62f,dcRate));protectStereo(dl,dr);out.setSample(2,i,dl);out.setSample(3,i,dr);}
        }else effects.process(l,r,live);
        float level=multiActive?.62f:live[16]*.0062f;
        if(outputGain<0)outputGain=level;
        outputGain+=(level-outputGain)*float(1./(.003*sampleRate));
        mixL+=alpha*(l-mixL);mixR+=alpha*(r-mixR);
        l=analogStage(0,dc[0].process(mixL*outputGain,dcRate));r=analogStage(1,dc[1].process(mixR*outputGain,dcRate));protectStereo(l,r);
        if(transitionRead<transition.getNumSamples()){
            float t=float(transitionRead)/float(transition.getNumSamples()-1);float blend=t*t*(3-2*t);
            l=transition.getSample(0,transitionRead)*(1-blend)+l*blend;
            r=transition.getSample(1,transitionRead)*(1-blend)+r*blend;++transitionRead;
        }
        played|=(std::abs(l)+std::abs(r)>1e-7f);
        out.setSample(0,i,l);out.setSample(1,i,r);clock=(clock+1)%16;
    }
    samplePosition+=end-start;
}
#include "LiveSysEx.inc"
void Instrument::processBlock(AudioBuffer<float>& out,MidiBuffer& midi){
    ScopedNoDenormals guard;out.clear();if(out.getNumChannels()<2)return;
    updateAnalogLatency();
    if(multiActive!=(multi->get()!=0)||voicesInUse!=(extended->get()?48:24)){
        panic();multiActive=multi->get()!=0;voicesInUse=extended->get()?48:24;
    }
    live=bank[slot];for(int i=0;i<384;++i)if(controls[i])live[i]=uint8_t(controls[i]->get());
    if(comparing.load())live=comparisonBank[slot];
    mouseKeys.processNextMidiBuffer(midi,0,out.getNumSamples(),true);
    int pos=0;
    for(auto meta:midi){
        int next=jlimit(pos,out.getNumSamples(),meta.samplePosition);
        render(out,pos,next);
        if(meta.numBytes>=2 && meta.data[0]==0xf0 && meta.data[meta.numBytes-1]==0xf7)
            sysEx(meta.data+1,meta.numBytes-2,next);
        else if(meta.numBytes>0 && meta.numBytes<=3 && meta.data[0]<0xf0)
            partEvent(meta.getMessage());
        pos=next;
    }
    render(out,pos,out.getNumSamples());midi.clear();midi.addEvents(replies,0,-1,0);replies.clear();
}
String Instrument::importFile(const File& file,bool remember){
    MemoryBlock data;if(file.getSize()>8*1024*1024 || !file.loadFileAsData(data))return "Cannot read this file (8 MB limit).";
    String error;
    if(file.hasFileExtension("jdkeys")){
        jd::SpecialMap map;if(!jd::parseKeys(data.toString(),map))return "Invalid Special Part map.";
        const ScopedLock lock(getCallbackLock());panic();special=map;return "Special Part map loaded";
    }
    if(file.hasFileExtension("wav;wave")){
        auto wav=std::make_unique<jd::WaveRom>();wav->raw=std::move(data);
        if(!jd::readWav(*wav,error))return error;
        const ScopedLock lock(getCallbackLock());capture();panic();userSample.swap(wav);comparing=false;
        auto& p=bank[slot];
        int mask=p[34]?p[34]:1;
        for(int t=0;t<4;++t)if(mask&(1<<t)){
            auto b=p.data()+96+t*72;b[14]=1;b[15]=0;b[16]=127;
        }
        p[33]|=mask;recall();
        return "WAV loaded, root MIDI "+String(userSample->zones.front().root);
    }
    bool model=file.hasFileExtension("bin;svz")&&data.getSize()>=4&&std::memcmp(data.getData(),"SVZa",4)==0;
    if(file.hasFileExtension("syx;mid;midi;svz")||model){
        const ScopedLock lock(getCallbackLock());capture();const auto previous=bank;int first;
        auto read=model||file.hasFileExtension("svz")?jd::importModel:file.hasFileExtension("syx")?jd::readDump:jd::readMidiDump;if(!read(data,bank,slot,first,error))return error;
        for(int i=0;i<64;++i)if(i==first || bank[i]!=previous[i])comparisonBank[i]=bank[i];
        beginPatchTransition();comparing=false;slot=first;recall();auto warning=missingPCM(bank[slot]);if(warning.isNotEmpty())return warning;return error.isEmpty()?"Patch dump loaded":error;
    }
    auto next=std::make_unique<jd::WaveRom>();next->raw=std::move(data);
    auto map=file.withFileExtension(".jdmap");
    MemoryBlock archive;
    if(file.hasFileExtension("zip"))archive=next->raw;
    else if(!map.existsAsFile() && jd::pcm::verifiedImage(next->raw) && !gatherPCM(file,archive))
        return "Could not read the ROM files in this folder.";
    jd::Bank factory{};bool withFactory=false;
    if(!archive.isEmpty()){
        withFactory=jd::pcm::factoryBank(archive,factory);
        MemoryBlock assembled;
        if(!jd::pcm::unpack(archive,assembled,error))return file.hasFileExtension("zip")?error:String("Expected wave chips IC25, IC26 and IC1 together in this folder.");
        next->raw=std::move(assembled);next->map="INTERNAL-JD800-v1";
    }
    if(next->map.isEmpty() && map.getSize()<1024*1024)next->map=map.loadFileAsString();
    if(!next->decode(error))return error;
    // A first import, or one over the untouched factory bank, also loads the 64 factory patches.
    bool adopt=withFactory && (!factoryLoaded || bank==startupBank);
    {const ScopedLock lock(getCallbackLock());panic();rom.swap(next);if(adopt)adoptFactory(factory);}
    if(remember && !archive.isEmpty())rememberPCM(file,archive);
    if(archive.isEmpty())return "Mapped ROM loaded";
    if(adopt)return "JD-800 PCM and 64 factory patches loaded";
    return withFactory?"JD-800 PCM loaded. Factory patches: Presets, Restore factory slot":"JD-800 internal PCM loaded: 108 waves";
}
bool Instrument::exportWav(const File& file){
    // Keep the live voices and the host sample rate untouched during export.
    MemoryBlock state;getStateInformation(state);
    auto offline=std::make_unique<Instrument>();
    offline->setStateInformation(state.getData(),int(state.getSize()));
    if(offline->missingPCM(offline->bank[offline->slot]).isNotEmpty())return false;
    *offline->multi=0;
    offline->prepareToPlay(48000,256);
    TemporaryFile tmp(file);
    std::unique_ptr<OutputStream> stream=tmp.getFile().createOutputStream();
    if(!stream)return false;
    WavAudioFormat wav;
    auto writer=wav.createWriterFor(stream,AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(2).withBitsPerSample(24));
    if(!writer)return false;
    MidiBuffer midi;AudioBuffer<float> buffer(2,256);
    float peak=0;
    for(int n=0;n<1500;++n){
        if(n==0)midi.addEvent(MidiMessage::noteOn(1,60,uint8(100)),0);
        if(n==750)midi.addEvent(MidiMessage::noteOff(1,60),0);
        offline->processBlock(buffer,midi);
        peak=std::max(peak,buffer.getMagnitude(0,256));
        if(!writer->writeFromAudioSampleBuffer(buffer,0,256))return false;
    }
    writer.reset();
    return peak>0 && tmp.overwriteTargetFileWithTemporary();
}
bool Instrument::exportFile(const File& file,bool all){
    MemoryBlock data;{const ScopedLock lock(getCallbackLock());capture();data=jd::dump(bank,all?0:slot.load(),all?64:1);}
    return file.replaceWithData(data.getData(),data.getSize());
}
void Instrument::getStateInformation(MemoryBlock& out){
    MemoryOutputStream s(out,false);const ScopedLock lock(getCallbackLock());capture();
    s.writeInt(0x4a443831);s.writeInt(slot);s.write(bank.data(),sizeof bank);
    s.writeInt(rom?int(rom->raw.getSize()):0);if(rom){s.write(rom->raw.getData(),rom->raw.getSize());s.writeString(rom->map);}s.writeInt(masterTune.load());s.write(comparisonBank.data(),sizeof comparisonBank);s.writeFloat(panelMod->get());
    for(bool f:favorites)s.writeBool(f);
    s.writeInt(userSample?int(userSample->raw.getSize()):0);
    if(userSample)s.write(userSample->raw.getData(),userSample->raw.getSize());
    s.writeInt(0x4d554c31);for(auto* a:extra)s.writeInt(a->get());s.write(special.data(),sizeof special);
    s.writeInt(0x414e4131);s.writeInt(analogOutput->get());
}
void Instrument::setStateInformation(const void* bytes,int len){
    if(len<12+int(sizeof bank)||len>19*1024*1024)return;
    MemoryInputStream s(bytes,size_t(len),false);if(s.readInt()!=0x4a443831)return;
    int n=s.readInt();if(!isPositiveAndBelow(n,64))return;
    jd::Bank next;if(s.read(next.data(),sizeof next)!=sizeof next)return;
    for(auto& p:next)for(auto b:p)if(b>127)return;
    int size=s.readInt();if(size<0||size>8*1024*1024||size>s.getNumBytesRemaining())return;
    std::unique_ptr<jd::WaveRom> wave;
    if(size){wave=std::make_unique<jd::WaveRom>();s.readIntoMemoryBlock(wave->raw,size);wave->map=s.readString();String error;if(!wave->decode(error))return;}
    if(!size){
        // Keep external-resource state deterministic on legacy recall.
        {const ScopedLock lock(getCallbackLock());panic();rom.reset();}
        loadDefaultPCM();
    }
    const ScopedLock lock(getCallbackLock());panic();bank=next;slot=n;
    if(size)rom.swap(wave);masterTune=s.getNumBytesRemaining()>=4?jlimit(-100,100,s.readInt()):0;
    comparisonBank=next;comparing=false;
    if(s.getNumBytesRemaining()>=int(sizeof comparisonBank)){
        s.read(comparisonBank.data(),sizeof comparisonBank);
        for(const auto& patch:comparisonBank)if(std::any_of(patch.begin(),patch.end(),[](auto v){return v>127;})){comparisonBank=next;break;}
    }
    if(factoryLoaded)for(int i=0;i<64;++i){
        if(retired(bank[i]))bank[i]=startupBank[i];
        if(retired(comparisonBank[i]))comparisonBank[i]=startupBank[i];
    }
    float mod=s.getNumBytesRemaining()>=4?s.readFloat():0;
    favorites.fill(false);userSample.reset();
    if(s.getNumBytesRemaining()>=68){
        for(auto& f:favorites)f=s.readBool();
        int length=s.readInt();
        if(length>0&&length<=8388608&&s.getNumBytesRemaining()>=length){
            auto sample=std::make_unique<jd::WaveRom>();s.readIntoMemoryBlock(sample->raw,length);
            String error;if(jd::readWav(*sample,error))userSample.swap(sample);
        }
    }
    special=jd::defaultKeys();
    bool hasPartData=s.getNumBytesRemaining()>=int(4+4*extra.size()+sizeof special)&&s.readInt()==0x4d554c31;
    for(auto* a:extra)a->setValueNotifyingHost(hasPartData?a->convertTo0to1(float(s.readInt())):static_cast<AudioProcessorParameter*>(a)->getDefaultValue());
    if(hasPartData){
        s.read(special.data(),sizeof special);
        for(auto& k:special)if(k.program>=64||k.tone>=4||k.pan>100||k.group>31||k.oneShot>1)k={};
    }
    // 0.5.3 and earlier states end before this block and recall with the stage off.
    int analogState=0;
    if(hasPartData && s.getNumBytesRemaining()>=8 && s.readInt()==0x414e4131)analogState=jlimit(0,1,s.readInt());
    analogOutput->setValueNotifyingHost(analogOutput->convertTo0to1(float(analogState)));
    panelMod->setValueNotifyingHost(std::isfinite(mod)?jlimit(0.f,1.f,mod):0.f);recall();
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Instrument();}








