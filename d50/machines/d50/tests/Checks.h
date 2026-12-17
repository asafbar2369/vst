#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PcmRom.h"

static void testD50(int argc, char** argv)
{
    using namespace juce;
    using lemus::test::check;
    std::puts("IA LA D50 - machine checks");
    auto p=std::make_unique<La50Processor>();
    check(p->getParameters().size()==123,"123 mapped parameters fit the 128 Lemus slots");
    check(p->apvts.getParameter("d50_lp1_cutoff") && p->apvts.getParameter("d50_lc_balance"),"lower tone automation");
    {
        auto e=std::make_unique<La50Editor>(*p);
        auto& panel=e->getPhotoPanel();
        check(panel.artworkLoaded() && panel.controlCount()>=29 && e->getNumTabs()==6,"private photo loaded, active controls and six pages");
        e->setUiScale(75); check(e->getWidth()==840 && e->getHeight()==570,"75 percent layout");
        e->setUiScale(100);
        panel.playKey(60);
        check(p->keyboardState.isNoteOn(1,60),"panel key press");
        panel.stopKey();
        check(!p->keyboardState.isNoteOn(1,60),"panel key release");
        for(int page=0;page<e->getNumTabs();++page) e->showTab(page);
    }
    for(int mode:{0,1}) {
        auto engine=std::make_unique<dc::D50Engine>();
        dc::D50Params params;
        params.patch.keyMode=mode;
        engine->prepare(48000,128);
        engine->setParams(params);
        for(int i=0;i<32;++i) engine->noteOn(40+i,.8f);
        check(engine->activeVoiceCount()==(mode?8:16),mode?"dual limited to 8 voices":"whole limited to 16 voices");
    }
    MemoryBlock bad(524288,true);
    check(!la50pcm::load(&bad) && !la50pcm::load(nullptr),"reject empty and wrong hash PCM");
    check(la50pcm::decodeWord(0x7fff)==1.f && la50pcm::decodeWord(0xffff)==-1.f &&
          la50pcm::decodeWord(0)>0 && la50pcm::decodeWord(0)<.00002f,"log PCM decoder vectors");
    {
        auto bank=std::make_unique<dc::UserWaveSet>();
        bank->d50[0].data={.8f,.8f,.8f,.8f}; bank->d50[0].loop=true;
        auto custom=std::make_unique<La50Processor>(std::move(bank));
        custom->prepareToPlay(48000,64);
        custom->setD50ByteFromUi(138,5);
        custom->setD50ByteFromUi(7,0); custom->setD50ByteFromUi(71,0);
        AudioBuffer<float> b(2,1024); MidiBuffer m;
        m.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),7);
        custom->processBlock(b,m);
        check(custom->hasPcmRom() && b.getMagnitude(0,1024)>0.00001f,"synthetic PCM fixture routed through both PCM partials");
    }
    for(int rate:{44100,48000,96000}) {
        dc::ProgramFx fx;
        fx.prepare(float(rate));
        std::vector<float> l(size_t(rate),0.f), r(l), a(l), b(l);
        l[0]=1; r[0]=.8f;
        bool valid=true, exact=true;
        for(int j=0;j<32;++j) {
            fx.process(j,l.data(),r.data(),a.data(),b.data(),rate);
            const auto& spec=dc::ProgramFx::table[j];
            float peak=0;
            for(size_t i=0;i<a.size();++i) {
                valid=valid && std::isfinite(a[i]) && std::isfinite(b[i]);
                peak=std::max(peak,std::abs(a[i]));
            }
            valid=valid && peak>1.e-7f;
            if(spec.kind==dc::ProgramFx::delay || spec.kind==dc::ProgramFx::cross) {
                auto first=[](const auto& v) {return std::find_if(v.begin(),v.end(),[](float x){return std::abs(x)>1.e-6f;})-v.begin();};
                exact=exact && first(a)==std::lround(double(spec.leftMs)*rate/1000.) && first(b)==std::lround(double(spec.rightMs)*rate/1000.);
            }
        }
        check(valid,String(rate)+" Hz, finite non-silent impulse responses for all 32 FX slots");
        check(exact,String(rate)+" Hz, nine delay programs start at nominal sample on both channels");
        p->prepareToPlay(rate,64);
        AudioBuffer<float> out(2,2048); MidiBuffer m;
        m.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),37);
        m.addEvent(MidiMessage::controllerEvent(1,11,0),937);
        m.addEvent(MidiMessage::controllerEvent(1,11,127),1234);
        m.addEvent(MidiMessage::controllerEvent(1,120,0),1800);
        p->processBlock(out,m);
        check(out.getMagnitude(0,37)==0 && out.getMagnitude(37,900)>.0001f &&
              out.getMagnitude(937,297)==0 && out.getMagnitude(1234,566)>.0001f &&
              out.getMagnitude(1800,248)==0,String(rate)+" Hz, MIDI offsets and immediate panic in oversized block");
    }
    for(int program=0;program<La50Processor::firstLibraryProgram;++program) {
        p->setCurrentProgram(program);
        auto play=[&] {
            p->prepareToPlay(48000,128);
            AudioBuffer<float> b(2,24000); MidiBuffer m;
            m.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
            p->processBlock(b,m);
            return b;
        };
        auto a=play(),b=play();
        check(a.getMagnitude(0,24000)>.0001f && std::memcmp(a.getReadPointer(0),b.getReadPointer(0),24000*sizeof(float))==0 &&
              std::memcmp(a.getReadPointer(1),b.getReadPointer(1),24000*sizeof(float))==0,"reproducible note after prepare: "+p->getProgramName(program));
    }
    auto temp=p->exportD50TempAsSysEx();
    check(p->importSysExData(temp.getData(),temp.getSize())==2 && temp==p->exportD50TempAsSysEx(),"temporary area DT1 round trip");
    auto corrupt=temp;
    corrupt[8]^=1;
    check(p->importSysExData(corrupt.getData(),corrupt.getSize())==0 && temp==p->exportD50TempAsSysEx(),"checksum rejection, state intact");
    check(p->getNumPrograms()==133 && p->getProgramName(5).contains("Fantasia") && p->getProgramName(69).containsIgnoreCase("Anapad"), "two private banks plus five development patches");
    p->setCurrentProgram(5);
    check(p->getD50PatchName().contains("Fantasia"),"embedded bank A recall");
    p->prepareToPlay(48000,128);
    AudioBuffer<float> tmp(2,128); MidiBuffer pc; pc.addEvent(MidiMessage::programChange(1,64),18);
    p->processBlock(tmp,pc); p->syncParametersFromD50Temp();
    check(p->getD50PatchName().containsIgnoreCase("Anapad"), "MIDI program change into embedded bank B");
    if(argc<4) return;
    auto q=std::make_unique<La50Processor>();
    MemoryBlock syx,mid;
    check(File(argv[2]).loadFileAsData(syx) && File(argv[3]).loadFileAsData(mid),"read both private test fixtures");
    const auto n=p->importSysExData(syx.getData(),syx.getSize());
    const auto m=q->importSysExData(mid.getData(),mid.getSize());
    std::printf("DT1 counts %d / %d\n",n,m);
    check(n==136 && m==136,"raw and MIDI-wrapped bank including user effect data");
    const auto bank=p->exportCompleteBanksAsSysEx();
    check(bank.getSize()>30000 && bank==q->exportCompleteBanksAsSysEx(),"identical exported banks from SYX and MID");
    int mismatches=0;
    for(size_t i=0;i+266<=syx.getSize() && i/266<112;i+=266)
        for(int k=0;k<256;++k) {
            const int at=int(i/266)*256+k;
            if(p->getUserBankByte(at/448,at%448)!=syx[i+8+size_t(k)]) ++mismatches;
        }
    std::printf("Changed patch bytes %d / 28672\n",mismatches);
    check(mismatches==0,"preserve raw factory patch data");
    check(p->getD50PatchName().containsIgnoreCase("Fantasia"),"first complete bank slot recalled");
    int complete=0,sounding=0,finite=0;
    float maximum=0;
    for(int s=0;s<64;++s) {
        if(!p->isImportedBankSlotComplete(s)||!p->loadImportedBankSlot(s)) continue;
        ++complete;
        p->prepareToPlay(48000,256);
        AudioBuffer<float> b(2,48000); MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
        midi.addEvent(MidiMessage::noteOff(1,60),36000);
        p->processBlock(b,midi);
        const float peak=b.getMagnitude(0,48000);
        bool sane=true;
        for(int i=0;i<48000;++i) sane=sane&&std::isfinite(b.getSample(0,i))&&std::isfinite(b.getSample(1,i));
        finite+=sane;
        sounding+=peak>1.e-6f;
        maximum=std::max(peak,maximum);
        if(peak<=1.e-6f) std::printf("Silent slot %d\n",s+1);
    }
    std::printf("Complete %d, finite %d, audible %d, max peak %.5f\n",complete,finite,sounding,maximum);
    check(complete==64 && finite==64 && sounding==64,"64 synthetic-PCM slot renders");
    MemoryBlock state;
    p->getStateInformation(state);
    auto restored=std::make_unique<La50Processor>();
    restored->setStateInformation(state.getData(),int(state.getSize()));
    check(restored->exportCompleteBanksAsSysEx()==bank && restored->exportD50TempAsSysEx()==p->exportD50TempAsSysEx(),"bank, effects and current sound restored");
    if (argc >= 5) {
        MemoryBlock other;
        check(File(argv[4]).loadFileAsData(other) && q->importSysExData(other.getData(),other.getSize())==136,"second bank accepted");
        check(q->getD50PatchName().containsIgnoreCase("Anapad") && bank!=q->exportCompleteBanksAsSysEx(),"bank B has distinct presets");
        int match=0,audible=0;
        lemus::test::RomFolder emptyFolder;
        LemusProcessor personal;
        auto* actual=dynamic_cast<La50Processor*>(personal.machineProcessor());
        if (!actual) { check(false,"private machine instance"); return; }
        check(actual->hasPcmRom(),"private machine resolves the supplied PCM without external files");
        auto roms=lemus::romfolder::load(emptyFolder.dir,personal.machine()->roms,nullptr);
        auto decoded=la50pcm::load(roms.find(la50pcm::image));
        check(decoded && decoded->countD50()==100,"all 100 ROM map entries decoded");
        bool changed=false;
        float high=0;
        for(int slot=0;slot<128;++slot) {
            auto& ref=slot<64?*p:*q;
            if(!ref.loadImportedBankSlot(slot%64)) continue;
            actual->setCurrentProgram(5+slot);
            if(actual->exportD50TempAsSysEx()==ref.exportD50TempAsSysEx()) ++match;
            actual->prepareToPlay(48000,256);
            AudioBuffer<float> audio(2,48000); MidiBuffer notes;
            notes.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
            notes.addEvent(MidiMessage::noteOff(1,60),36000);
            actual->processBlock(audio,notes);
            if(slot==0) {
                La50Processor fallback;
                fallback.setCurrentProgram(5); fallback.prepareToPlay(48000,256);
                AudioBuffer<float> comparison(2,48000); MidiBuffer otherNotes;
                otherNotes.addEvent(MidiMessage::noteOn(1,60,uint8_t(100)),0);
                otherNotes.addEvent(MidiMessage::noteOff(1,60),36000);
                fallback.processBlock(comparison,otherNotes);
                comparison.addFrom(0,0,audio,0,0,48000,-1.f);
                const float rms=comparison.getRMSLevel(0,0,48000);
                std::printf("Fantasia ROM vs synthetic left difference RMS %.6f\n",rms);
                changed=rms>.00001f;
            }
            bool ok=true;
            for(int i=0;i<48000;++i) ok=ok && std::isfinite(audio.getSample(0,i)) && std::isfinite(audio.getSample(1,i));
            const auto level=audio.getMagnitude(0,48000);
            high=std::max(high,level);
            audible+=ok && level>1.e-6f;
        }
        std::printf("Embedded matches %d /128, finite audible %d /128, maximum peak %.6f\n",match,audible,high);
        check(changed,"Fantasia uses the real PCM signal path");
        check(match==128 && audible==128 && high<1,"128 integrated bank recalls and one-second renders");
    }
    if(argc>=6) {
        lemus::test::RomFolder noRoms;
        LemusProcessor a;
        auto* live=dynamic_cast<La50Processor*>(a.machineProcessor());
        check(live && live->getD50PatchName().contains("Fantasia"),"new machine opens Fantasia");
        check(live && live->importSysExData(syx.getData(),syx.getSize())==136 && a.saveStateTo(File(argv[5])).isEmpty(),"write optional personal state");
        LemusProcessor readBack;
        auto result=readBack.loadStateFrom(File(argv[5]));
        auto* loaded=dynamic_cast<La50Processor*>(readBack.machineProcessor());
        check(result.isEmpty() && loaded && loaded->bankSlot()==0 && loaded->getD50PatchName().contains("Fantasia") && loaded->exportCompleteBanksAsSysEx()==bank,"personal file reopens with all 64 patches and Fantasia");
    }
    syx[syx.getSize()-2]^=1;
    check(p->importSysExData(syx.getData(),syx.getSize())==0 && p->exportCompleteBanksAsSysEx()==bank,"late corruption rejects whole bank");
}


